#include "anki_db.h"
#include <ArduinoJson.h>
#include <time.h>

// ============================================================
// Constructor / Destructor
// ============================================================

AnkiDB::AnkiDB() : _db(nullptr), _crt(0), _backupDone(false) {
}

AnkiDB::~AnkiDB() {
    close();
}

// ============================================================
// Open / Close
// ============================================================

bool AnkiDB::open(const char* dbPath) {
    if (_db != nullptr) {
        close();
    }

    _dbPath = dbPath;

    // Derive SD-library path from VFS path
    // VFS path: "/sd/collection.anki2" → SD path: "/collection.anki2"
    _sdPath = String(dbPath);
    if (_sdPath.startsWith("/sd")) {
        _sdPath = _sdPath.substring(3);
    }

    // Check if file exists on SD card
    if (!SD.exists(_sdPath.c_str())) {
        log_e("AnkiDB: Database file not found: %s", _sdPath.c_str());
        return false;
    }

    sqlite3_initialize();

    int rc = sqlite3_open(dbPath, &_db);
    if (rc != SQLITE_OK) {
        log_e("AnkiDB: Failed to open database: %s", sqlite3_errmsg(_db));
        sqlite3_close(_db);
        _db = nullptr;
        return false;
    }

    // Configure SQLite for better performance on ESP32
    execSQL("PRAGMA journal_mode=WAL");
    execSQL("PRAGMA cache_size=64");      // 64 pages in cache
    execSQL("PRAGMA page_size=4096");
    execSQL("PRAGMA synchronous=NORMAL"); // Balance safety vs speed

    // Parse collection metadata (crt, decks, dconf)
    if (!parseCollectionMeta()) {
        log_e("AnkiDB: Failed to parse collection metadata");
        close();
        return false;
    }

    log_d("AnkiDB: Opened successfully. crt=%lld, %d decks, %d configs",
          _crt, _decks.size(), _deckConfigs.size());
    return true;
}

void AnkiDB::close() {
    if (_db != nullptr) {
        sqlite3_close(_db);
        _db = nullptr;
    }
    _decks.clear();
    _deckConfigs.clear();
    _crt = 0;
    _backupDone = false;
}

// ============================================================
// Backup
// ============================================================

bool AnkiDB::backupDatabase() {
    if (_backupDone) return true;

    String bakPath = _sdPath + ".bak";
    log_d("AnkiDB: Creating backup: %s → %s", _sdPath.c_str(), bakPath.c_str());

    File src = SD.open(_sdPath.c_str(), FILE_READ);
    if (!src) {
        log_e("AnkiDB: Failed to open source for backup");
        return false;
    }

    File dst = SD.open(bakPath.c_str(), FILE_WRITE);
    if (!dst) {
        src.close();
        log_e("AnkiDB: Failed to create backup file");
        return false;
    }

    // Copy in 4KB chunks (PSRAM-friendly buffer)
    uint8_t* buf = (uint8_t*)ps_malloc(4096);
    if (!buf) {
        buf = (uint8_t*)malloc(4096);
    }
    if (!buf) {
        src.close();
        dst.close();
        return false;
    }

    bool success = true;
    while (src.available()) {
        size_t len = src.read(buf, 4096);
        if (dst.write(buf, len) != len) {
            success = false;
            break;
        }
    }

    free(buf);
    dst.close();
    src.close();

    if (success) {
        _backupDone = true;
        log_d("AnkiDB: Backup created successfully");
    } else {
        log_e("AnkiDB: Backup failed during copy");
    }

    return success;
}

// ============================================================
// Time Helpers
// ============================================================

time_t AnkiDB::getCurrentEpoch() {
    time_t now = time(NULL);
    // If system time looks invalid (before 2020), try RTC
    if (now < 1577836800) {
        rtc_date_t date;
        rtc_time_t rtctime;
        M5.RTC.getDate(&date);
        M5.RTC.getTime(&rtctime);
        struct tm t = {};
        t.tm_year = date.year - 1900;
        t.tm_mon = date.mon - 1;
        t.tm_mday = date.day;
        t.tm_hour = rtctime.hour;
        t.tm_min = rtctime.min;
        t.tm_sec = rtctime.sec;
        now = mktime(&t);
    }
    return now;
}

int AnkiDB::getDaysSinceCreation() {
    time_t now = getCurrentEpoch();
    if (_crt <= 0 || now <= _crt) return 0;
    return (int)((now - _crt) / 86400);
}

int64_t AnkiDB::getTodayStartMs() {
    time_t now = getCurrentEpoch();
    struct tm t;
    localtime_r(&now, &t);
    t.tm_hour = 0;
    t.tm_min = 0;
    t.tm_sec = 0;
    return (int64_t)mktime(&t) * 1000LL;
}

// ============================================================
// Parse Collection Metadata
// ============================================================

bool AnkiDB::parseCollectionMeta() {
    if (!_db) return false;

    sqlite3_stmt* stmt;
    const char* sql = "SELECT crt, decks, dconf FROM col LIMIT 1";
    int rc = sqlite3_prepare_v2(_db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        log_e("AnkiDB: Failed to prepare col query: %s", sqlite3_errmsg(_db));
        return false;
    }

    bool success = false;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        _crt = sqlite3_column_int64(stmt, 0);

        const char* decksJson = (const char*)sqlite3_column_text(stmt, 1);
        const char* dconfJson = (const char*)sqlite3_column_text(stmt, 2);

        if (decksJson && dconfJson) {
            success = parseDecksJson(String(decksJson)) &&
                      parseDconfJson(String(dconfJson));
        }
    }

    sqlite3_finalize(stmt);
    return success;
}

bool AnkiDB::parseDecksJson(const String& json) {
    // Use PSRAM for JSON parsing
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, json);
    if (err) {
        log_e("AnkiDB: Failed to parse decks JSON: %s", err.c_str());
        return false;
    }

    _decks.clear();
    JsonObject root = doc.as<JsonObject>();
    for (JsonPair kv : root) {
        JsonObject deckObj = kv.value().as<JsonObject>();
        // Skip filtered/dynamic decks
        if (deckObj["dyn"].as<int>() == 1) continue;

        DeckInfo info;
        info.id = deckObj["id"].as<int64_t>();
        info.name = deckObj["name"].as<String>();
        info.confId = deckObj["conf"].as<int64_t>();
        info.newCount = 0;
        info.learnCount = 0;
        info.reviewCount = 0;

        _decks[info.id] = info;
        log_d("AnkiDB: Deck: %s (id=%lld, conf=%lld)",
              info.name.c_str(), info.id, info.confId);
    }

    return true;
}

bool AnkiDB::parseDconfJson(const String& json) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, json);
    if (err) {
        log_e("AnkiDB: Failed to parse dconf JSON: %s", err.c_str());
        return false;
    }

    _deckConfigs.clear();
    JsonObject root = doc.as<JsonObject>();
    for (JsonPair kv : root) {
        JsonObject confObj = kv.value().as<JsonObject>();
        DeckConfig config;
        config.id = confObj["id"].as<int64_t>();
        config.name = confObj["name"].as<String>();

        // New card settings
        JsonObject newObj = confObj["new"].as<JsonObject>();
        config.newPerDay = newObj["perDay"] | 20;
        config.initialFactor = newObj["initialFactor"] | 2500;
        config.graduatingIvl = 1;
        config.easyIvl = 4;

        // Parse ints array [graduating, easy, ...]
        JsonArray ints = newObj["ints"].as<JsonArray>();
        if (ints.size() >= 2) {
            config.graduatingIvl = ints[0] | 1;
            config.easyIvl = ints[1] | 4;
        }

        // Parse learning delays
        config.newDelays.clear();
        JsonArray delays = newObj["delays"].as<JsonArray>();
        for (JsonVariant d : delays) {
            config.newDelays.push_back(d.as<int>());
        }
        if (config.newDelays.empty()) {
            config.newDelays.push_back(1);
            config.newDelays.push_back(10);
        }

        // Review settings
        JsonObject revObj = confObj["rev"].as<JsonObject>();
        config.revPerDay = revObj["perDay"] | 200;
        config.hardFactor = revObj["hardFactor"] | 1.2f;
        config.easyBonus = revObj["ease4"] | 1.3f;
        config.maxIvl = revObj["maxIvl"] | 36500;

        // Lapse settings
        JsonObject lapseObj = confObj["lapse"].as<JsonObject>();
        config.lapseMult = lapseObj["mult"] | 0.0f;
        config.lapseMinIvl = lapseObj["minInt"] | 1;

        config.lapseDelays.clear();
        JsonArray lapseD = lapseObj["delays"].as<JsonArray>();
        for (JsonVariant d : lapseD) {
            config.lapseDelays.push_back(d.as<int>());
        }
        if (config.lapseDelays.empty()) {
            config.lapseDelays.push_back(10);
        }

        _deckConfigs[config.id] = config;
        log_d("AnkiDB: Config '%s': new=%d/day, rev=%d/day",
              config.name.c_str(), config.newPerDay, config.revPerDay);
    }

    return true;
}

// ============================================================
// Deck Operations
// ============================================================

std::vector<DeckInfo> AnkiDB::getDecks() {
    std::vector<DeckInfo> result;
    if (!_db) return result;

    int today = getDaysSinceCreation();
    time_t nowEpoch = getCurrentEpoch();

    for (auto& kv : _decks) {
        DeckInfo& info = kv.second;

        // Count new cards (queue = 0)
        {
            char sql[256];
            snprintf(sql, sizeof(sql),
                "SELECT COUNT(*) FROM cards WHERE did=%lld AND queue=0", info.id);
            sqlite3_stmt* stmt;
            if (sqlite3_prepare_v2(_db, sql, -1, &stmt, NULL) == SQLITE_OK) {
                if (sqlite3_step(stmt) == SQLITE_ROW) {
                    info.newCount = sqlite3_column_int(stmt, 0);
                }
                sqlite3_finalize(stmt);
            }
        }

        // Count learning cards due (queue=1 with due<=now, or queue=3 with due<=today)
        {
            char sql[384];
            snprintf(sql, sizeof(sql),
                "SELECT COUNT(*) FROM cards WHERE did=%lld AND "
                "((queue=1 AND due<=%ld) OR (queue=3 AND due<=%d))",
                info.id, (long)nowEpoch, today);
            sqlite3_stmt* stmt;
            if (sqlite3_prepare_v2(_db, sql, -1, &stmt, NULL) == SQLITE_OK) {
                if (sqlite3_step(stmt) == SQLITE_ROW) {
                    info.learnCount = sqlite3_column_int(stmt, 0);
                }
                sqlite3_finalize(stmt);
            }
        }

        // Count review cards due (queue=2, due<=today)
        {
            char sql[256];
            snprintf(sql, sizeof(sql),
                "SELECT COUNT(*) FROM cards WHERE did=%lld AND queue=2 AND due<=%d",
                info.id, today);
            sqlite3_stmt* stmt;
            if (sqlite3_prepare_v2(_db, sql, -1, &stmt, NULL) == SQLITE_OK) {
                if (sqlite3_step(stmt) == SQLITE_ROW) {
                    info.reviewCount = sqlite3_column_int(stmt, 0);
                }
                sqlite3_finalize(stmt);
            }
        }

        // Apply daily limits to displayed count
        DeckConfig conf = getDeckConfig(info.confId);
        int newStudied = countNewCardsStudiedToday(info.id);
        int revDone = countReviewsDoneToday(info.id);

        int remainingNew = conf.newPerDay - newStudied;
        if (remainingNew < 0) remainingNew = 0;
        if (info.newCount > remainingNew) info.newCount = remainingNew;

        int remainingRev = conf.revPerDay - revDone;
        if (remainingRev < 0) remainingRev = 0;
        if (info.reviewCount > remainingRev) info.reviewCount = remainingRev;

        result.push_back(info);
    }

    return result;
}

DeckConfig AnkiDB::getDeckConfig(int64_t confId) {
    auto it = _deckConfigs.find(confId);
    if (it != _deckConfigs.end()) {
        return it->second;
    }

    // Return default config if not found
    DeckConfig def;
    def.id = 1;
    def.name = "Default";
    def.newPerDay = 20;
    def.newDelays = {1, 10};
    def.graduatingIvl = 1;
    def.easyIvl = 4;
    def.initialFactor = 2500;
    def.revPerDay = 200;
    def.hardFactor = 1.2f;
    def.easyBonus = 1.3f;
    def.maxIvl = 36500;
    def.lapseDelays = {10};
    def.lapseMult = 0.0f;
    def.lapseMinIvl = 1;
    return def;
}

// ============================================================
// Card Queries
// ============================================================

std::vector<AnkiCard> AnkiDB::getDueCards(int64_t deckId, int newLimit, int revLimit) {
    std::vector<AnkiCard> result;
    if (!_db) return result;

    int today = getDaysSinceCreation();
    time_t nowEpoch = getCurrentEpoch();

    // 1. Learning cards (no limit - must be completed)
    {
        char sql[384];
        snprintf(sql, sizeof(sql),
            "SELECT id,nid,did,ord,mod,type,queue,due,ivl,factor,reps,lapses,left "
            "FROM cards WHERE did=%lld AND "
            "((queue=1 AND due<=%ld) OR (queue=3 AND due<=%d)) "
            "ORDER BY due",
            deckId, (long)nowEpoch, today);

        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(_db, sql, -1, &stmt, NULL) == SQLITE_OK) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                AnkiCard card;
                card.id     = sqlite3_column_int64(stmt, 0);
                card.nid    = sqlite3_column_int64(stmt, 1);
                card.did    = sqlite3_column_int64(stmt, 2);
                card.ord    = sqlite3_column_int(stmt, 3);
                card.mod    = sqlite3_column_int(stmt, 4);
                card.type   = sqlite3_column_int(stmt, 5);
                card.queue  = sqlite3_column_int(stmt, 6);
                card.due    = sqlite3_column_int(stmt, 7);
                card.ivl    = sqlite3_column_int(stmt, 8);
                card.factor = sqlite3_column_int(stmt, 9);
                card.reps   = sqlite3_column_int(stmt, 10);
                card.lapses = sqlite3_column_int(stmt, 11);
                card.left   = sqlite3_column_int(stmt, 12);
                result.push_back(card);
            }
            sqlite3_finalize(stmt);
        }
    }

    // 2. Review cards (limited)
    if (revLimit > 0) {
        char sql[384];
        snprintf(sql, sizeof(sql),
            "SELECT id,nid,did,ord,mod,type,queue,due,ivl,factor,reps,lapses,left "
            "FROM cards WHERE did=%lld AND queue=2 AND due<=%d "
            "ORDER BY due LIMIT %d",
            deckId, today, revLimit);

        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(_db, sql, -1, &stmt, NULL) == SQLITE_OK) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                AnkiCard card;
                card.id     = sqlite3_column_int64(stmt, 0);
                card.nid    = sqlite3_column_int64(stmt, 1);
                card.did    = sqlite3_column_int64(stmt, 2);
                card.ord    = sqlite3_column_int(stmt, 3);
                card.mod    = sqlite3_column_int(stmt, 4);
                card.type   = sqlite3_column_int(stmt, 5);
                card.queue  = sqlite3_column_int(stmt, 6);
                card.due    = sqlite3_column_int(stmt, 7);
                card.ivl    = sqlite3_column_int(stmt, 8);
                card.factor = sqlite3_column_int(stmt, 9);
                card.reps   = sqlite3_column_int(stmt, 10);
                card.lapses = sqlite3_column_int(stmt, 11);
                card.left   = sqlite3_column_int(stmt, 12);
                result.push_back(card);
            }
            sqlite3_finalize(stmt);
        }
    }

    // 3. New cards (limited)
    if (newLimit > 0) {
        char sql[384];
        snprintf(sql, sizeof(sql),
            "SELECT id,nid,did,ord,mod,type,queue,due,ivl,factor,reps,lapses,left "
            "FROM cards WHERE did=%lld AND queue=0 "
            "ORDER BY due LIMIT %d",
            deckId, newLimit);

        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(_db, sql, -1, &stmt, NULL) == SQLITE_OK) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                AnkiCard card;
                card.id     = sqlite3_column_int64(stmt, 0);
                card.nid    = sqlite3_column_int64(stmt, 1);
                card.did    = sqlite3_column_int64(stmt, 2);
                card.ord    = sqlite3_column_int(stmt, 3);
                card.mod    = sqlite3_column_int(stmt, 4);
                card.type   = sqlite3_column_int(stmt, 5);
                card.queue  = sqlite3_column_int(stmt, 6);
                card.due    = sqlite3_column_int(stmt, 7);
                card.ivl    = sqlite3_column_int(stmt, 8);
                card.factor = sqlite3_column_int(stmt, 9);
                card.reps   = sqlite3_column_int(stmt, 10);
                card.lapses = sqlite3_column_int(stmt, 11);
                card.left   = sqlite3_column_int(stmt, 12);
                result.push_back(card);
            }
            sqlite3_finalize(stmt);
        }
    }

    log_d("AnkiDB: getDueCards(deck=%lld): %d learn + %d rev(lim %d) + new(lim %d) = %d total",
          deckId, 0, 0, revLimit, newLimit, result.size());
    return result;
}

int AnkiDB::countNewCardsStudiedToday(int64_t deckId) {
    if (!_db) return 0;
    int64_t todayMs = getTodayStartMs();

    char sql[512];
    snprintf(sql, sizeof(sql),
        "SELECT COUNT(DISTINCT r.cid) FROM revlog r "
        "INNER JOIN cards c ON r.cid = c.id "
        "WHERE c.did=%lld AND r.id>=%lld AND r.type=0 AND r.lastIvl=0",
        deckId, todayMs);

    int count = 0;
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(_db, sql, -1, &stmt, NULL) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            count = sqlite3_column_int(stmt, 0);
        }
        sqlite3_finalize(stmt);
    }
    return count;
}

int AnkiDB::countReviewsDoneToday(int64_t deckId) {
    if (!_db) return 0;
    int64_t todayMs = getTodayStartMs();

    char sql[512];
    snprintf(sql, sizeof(sql),
        "SELECT COUNT(DISTINCT r.cid) FROM revlog r "
        "INNER JOIN cards c ON r.cid = c.id "
        "WHERE c.did=%lld AND r.id>=%lld AND r.type=1",
        deckId, todayMs);

    int count = 0;
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(_db, sql, -1, &stmt, NULL) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            count = sqlite3_column_int(stmt, 0);
        }
        sqlite3_finalize(stmt);
    }
    return count;
}

// ============================================================
// Note Content
// ============================================================

AnkiNote AnkiDB::getNoteForCard(const AnkiCard& card) {
    AnkiNote note;
    note.id = 0;
    note.mid = 0;
    if (!_db) return note;

    char sql[256];
    snprintf(sql, sizeof(sql),
        "SELECT id, mid, flds, tags FROM notes WHERE id=%lld LIMIT 1",
        card.nid);

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(_db, sql, -1, &stmt, NULL) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            note.id = sqlite3_column_int64(stmt, 0);
            note.mid = sqlite3_column_int64(stmt, 1);
            const char* flds = (const char*)sqlite3_column_text(stmt, 2);
            const char* tags = (const char*)sqlite3_column_text(stmt, 3);
            note.flds = flds ? String(flds) : "";
            note.tags = tags ? String(tags) : "";
        }
        sqlite3_finalize(stmt);
    }

    return note;
}

String AnkiDB::getField(const String& flds, int index) {
    int currentIdx = 0;
    int startPos = 0;

    for (int i = 0; i <= (int)flds.length(); i++) {
        // 0x1F is the unit separator between fields
        if (i == (int)flds.length() || flds.charAt(i) == '\x1f') {
            if (currentIdx == index) {
                return flds.substring(startPos, i);
            }
            currentIdx++;
            startPos = i + 1;
        }
    }

    return ""; // Field not found
}

// ============================================================
// Card Update
// ============================================================

bool AnkiDB::updateCard(const AnkiCard& card) {
    if (!_db) return false;

    // Ensure backup exists before first write
    if (!_backupDone) {
        // Close DB temporarily for backup (SD SPI access)
        sqlite3_close(_db);
        _db = nullptr;
        backupDatabase();

        // Reopen
        int rc = sqlite3_open(_dbPath.c_str(), &_db);
        if (rc != SQLITE_OK) {
            log_e("AnkiDB: Failed to reopen after backup");
            _db = nullptr;
            return false;
        }
        execSQL("PRAGMA journal_mode=WAL");
        execSQL("PRAGMA synchronous=NORMAL");
    }

    time_t now = getCurrentEpoch();
    char sql[512];
    snprintf(sql, sizeof(sql),
        "UPDATE cards SET mod=%ld, type=%d, queue=%d, due=%d, "
        "ivl=%d, factor=%d, reps=%d, lapses=%d, left=%d, usn=-1 "
        "WHERE id=%lld",
        (long)now, card.type, card.queue, card.due,
        card.ivl, card.factor, card.reps, card.lapses, card.left,
        card.id);

    return execSQL(sql);
}

bool AnkiDB::insertRevlog(int64_t cardId, int32_t usn, int32_t ease,
                           int32_t ivl, int32_t lastIvl, int32_t factor,
                           int32_t timeTaken, int32_t type) {
    if (!_db) return false;

    // revlog.id = review timestamp in milliseconds
    int64_t id = (int64_t)getCurrentEpoch() * 1000LL;

    char sql[512];
    snprintf(sql, sizeof(sql),
        "INSERT INTO revlog (id, cid, usn, ease, ivl, lastIvl, factor, time, type) "
        "VALUES (%lld, %lld, %d, %d, %d, %d, %d, %d, %d)",
        id, cardId, usn, ease, ivl, lastIvl, factor, timeTaken, type);

    return execSQL(sql);
}

// ============================================================
// Helpers
// ============================================================

bool AnkiDB::execSQL(const char* sql) {
    if (!_db) return false;

    char* errMsg = nullptr;
    int rc = sqlite3_exec(_db, sql, NULL, NULL, &errMsg);
    if (rc != SQLITE_OK) {
        log_e("AnkiDB: SQL error: %s (query: %s)", errMsg ? errMsg : "unknown", sql);
        if (errMsg) sqlite3_free(errMsg);
        return false;
    }
    return true;
}
