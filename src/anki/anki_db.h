#ifndef _ANKI_DB_H_
#define _ANKI_DB_H_

#include <M5EPD.h>
#include <sqlite3.h>
#include <SD.h>
#include <vector>
#include <map>

// ============================================================
// Data Structures
// ============================================================

struct AnkiCard {
    int64_t id;       // Card ID (creation timestamp ms)
    int64_t nid;      // Note ID
    int64_t did;      // Deck ID
    int32_t ord;      // Ordinal (template number)
    int32_t mod;      // Modification timestamp
    int32_t type;     // 0=new, 1=learning, 2=review, 3=relearn
    int32_t queue;    // -1=suspended, 0=new, 1=learning, 2=review, 3=day-learn
    int32_t due;      // Due value (meaning varies by type)
    int32_t ivl;      // Interval in days (negative = seconds)
    int32_t factor;   // Ease factor (permille, e.g. 2500 = 2.5)
    int32_t reps;     // Number of reviews
    int32_t lapses;   // Number of lapses (forgetting)
    int32_t left;     // Remaining steps for learning cards
};

struct AnkiNote {
    int64_t id;       // Note ID
    int64_t mid;      // Model (note type) ID
    String flds;      // Fields separated by 0x1F
    String tags;      // Space-separated tags
};

struct DeckConfig {
    int64_t id;
    String name;
    // New card settings
    int newPerDay;            // Daily limit for new cards
    std::vector<int> newDelays;  // Learning steps in minutes (e.g. [1, 10])
    int graduatingIvl;        // Graduating interval in days
    int easyIvl;              // Easy interval in days
    int initialFactor;        // Initial ease factor (permille)
    // Review settings
    int revPerDay;            // Daily limit for reviews
    float hardFactor;         // Hard interval multiplier
    float easyBonus;          // Easy bonus multiplier
    int maxIvl;               // Maximum interval in days
    // Lapse settings
    std::vector<int> lapseDelays;  // Relearn steps in minutes
    float lapseMult;          // New interval multiplier on lapse
    int lapseMinIvl;          // Minimum interval after lapse
};

struct DeckInfo {
    int64_t id;
    String name;
    int64_t confId;     // Points to DeckConfig
    int newCount;       // New cards available
    int learnCount;     // Learning cards due
    int reviewCount;    // Review cards due
};

// ============================================================
// AnkiDB Class
// ============================================================

class AnkiDB {
public:
    AnkiDB();
    ~AnkiDB();

    // Open database from SD card path (e.g. "/sd/collection.anki2")
    bool open(const char* dbPath);
    void close();
    bool isOpen() const { return _db != nullptr; }

    // Backup the database file (call before first write)
    bool backupDatabase();

    // Collection info
    int64_t getCollectionCreationTime() const { return _crt; }
    int getDaysSinceCreation();
    int64_t getTodayStartMs();

    // Deck operations
    std::vector<DeckInfo> getDecks();
    DeckConfig getDeckConfig(int64_t confId);

    // Card queries
    std::vector<AnkiCard> getDueCards(int64_t deckId, int newLimit, int revLimit);
    int countNewCardsStudiedToday(int64_t deckId);
    int countReviewsDoneToday(int64_t deckId);

    // Note content
    AnkiNote getNoteForCard(const AnkiCard& card);

    // Field extraction from flds string (0x1F separated)
    static String getField(const String& flds, int index);

    // Update card after review
    bool updateCard(const AnkiCard& card);

    // Insert a review log entry
    bool insertRevlog(int64_t cardId, int32_t usn, int32_t ease,
                      int32_t ivl, int32_t lastIvl, int32_t factor,
                      int32_t timeTaken, int32_t type);

private:
    sqlite3* _db;
    String _dbPath;       // e.g. "/sd/collection.anki2"
    String _sdPath;       // e.g. "/collection.anki2" (SD library path)
    int64_t _crt;         // Collection creation time (epoch seconds)
    bool _backupDone;

    // Cached deck configs
    std::map<int64_t, DeckConfig> _deckConfigs;

    // Parse JSON fields from col table
    bool parseCollectionMeta();
    bool parseDecksJson(const String& json);
    bool parseDconfJson(const String& json);

    // Internal deck info storage
    std::map<int64_t, DeckInfo> _decks;

    // Execute a non-query SQL statement
    bool execSQL(const char* sql);

    // Helper: get current epoch time
    static time_t getCurrentEpoch();
};

#endif // _ANKI_DB_H_
