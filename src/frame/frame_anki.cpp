#include "frame_anki.h"
#include "frame_anki_review.h"
#include "frame_anki_demo.h"

// ============================================================
// Static callback data (needed because callbacks are C-style)
// ============================================================

static AnkiDB* _s_anki_db = nullptr;
static std::vector<DeckInfo> _s_deck_list;

// ============================================================
// Deck Button Callback
// ============================================================

void key_anki_deck_cb(epdgui_args_vector_t &args) {
    if (args.size() < 2) return;

    int deckIndex = (int)(intptr_t)args[1];
    if (deckIndex < 0 || deckIndex >= (int)_s_deck_list.size()) return;

    DeckInfo& info = _s_deck_list[deckIndex];

    // Skip if nothing to review
    if (info.newCount + info.learnCount + info.reviewCount == 0) return;

    // Create review frame
    Frame_AnkiReview* frame = new Frame_AnkiReview();
    frame->setDeck(info.id, _s_anki_db);
    EPDGUI_PushFrame(frame);
    *((int*)(args[0])) = 0;
}

// ============================================================
// Constructor
// ============================================================

Frame_Anki::Frame_Anki(void) : Frame_Base(true) {
    _frame_name = "Frame_Anki";
    _frame_id = 1;  // ID=1 triggers full GC16 refresh on entry

    for (int i = 0; i < ANKI_MAX_DECK_BUTTONS; i++) {
        _key_deck[i] = nullptr;
    }
    _canvas_status = nullptr;
    _canvas_content = nullptr;
    _deckButtonCount = 0;
    _dbAvailable = false;
    _statusUpdateTime = 0;

    // Title bar
    _canvas_title->drawString("ePaperAnki", 270, 34);
}

// ============================================================
// Destructor
// ============================================================

Frame_Anki::~Frame_Anki(void) {
    for (int i = 0; i < ANKI_MAX_DECK_BUTTONS; i++) {
        if (_key_deck[i] != nullptr) {
            delete _key_deck[i];
            _key_deck[i] = nullptr;
        }
    }
    if (_canvas_status) delete _canvas_status;
    if (_canvas_content) delete _canvas_content;
    _db.close();
}

// ============================================================
// Init
// ============================================================

int Frame_Anki::init(epdgui_args_vector_t &args) {
    _is_run = 1;
    M5.EPD.Clear();

    // Create status bar canvas
    if (!_canvas_status) {
        _canvas_status = new M5EPD_Canvas(&M5.EPD);
        _canvas_status->createCanvas(540, 44);
        _canvas_status->setTextSize(26);
    }

    // Create content area canvas
    if (!_canvas_content) {
        _canvas_content = new M5EPD_Canvas(&M5.EPD);
        _canvas_content->createCanvas(540, 200);
        _canvas_content->setTextSize(26);
    }

    // Draw status bar
    drawStatusBar(UPDATE_MODE_NONE);

    // Draw title
    _canvas_title->pushCanvas(0, 44, UPDATE_MODE_NONE);

    // Try to open database
    _dbAvailable = false;
    if (!_db.isOpen()) {
        if (SD.exists("/collection.anki2")) {
            _dbAvailable = _db.open("/sd/collection.anki2");
        }
    } else {
        _dbAvailable = true;
    }

    _s_anki_db = &_db;

    if (_dbAvailable) {
        drawDeckList();
    } else {
        drawNoDBMessage();
    }

    return 9;
}

// ============================================================
// Run (main loop)
// ============================================================

int Frame_Anki::run() {
    Frame_Base::run();

    // Update status bar periodically (every minute)
    if (millis() - _statusUpdateTime > 60000) {
        drawStatusBar(UPDATE_MODE_GL16);
        _statusUpdateTime = millis();
    }

    return 1;
}

// ============================================================
// Draw Deck List
// ============================================================

void Frame_Anki::drawDeckList() {
    _deckList = _db.getDecks();
    _s_deck_list = _deckList;

    // Clean up old buttons
    for (int i = 0; i < ANKI_MAX_DECK_BUTTONS; i++) {
        if (_key_deck[i] != nullptr) {
            delete _key_deck[i];
            _key_deck[i] = nullptr;
        }
    }

    _deckButtonCount = _deckList.size();
    if (_deckButtonCount > ANKI_MAX_DECK_BUTTONS) {
        _deckButtonCount = ANKI_MAX_DECK_BUTTONS;
    }

    int startY = 120;  // Below title bar
    int buttonH = 90;
    int gap = 8;

    for (int i = 0; i < _deckButtonCount; i++) {
        DeckInfo& info = _deckList[i];
        int y = startY + i * (buttonH + gap);

        _key_deck[i] = new EPDGUI_Button(info.name, 10, y, 520, buttonH);

        // Customize button appearance
        M5EPD_Canvas* normal = _key_deck[i]->CanvasNormal();
        normal->fillCanvas(0);
        normal->drawRect(0, 0, 520, buttonH, 15);

        // Deck name (large)
        if (!normal->isRenderExist(28)) {
            normal->createRender(28, 64);
        }
        normal->setTextSize(28);
        normal->setTextDatum(CL_DATUM);
        normal->setTextColor(15);
        normal->drawString(info.name, 15, 30);

        // Statistics line
        if (!normal->isRenderExist(22)) {
            normal->createRender(22, 64);
        }
        normal->setTextSize(22);

        int totalDue = info.newCount + info.learnCount + info.reviewCount;
        char stats[128];
        if (totalDue > 0) {
            snprintf(stats, sizeof(stats), "New: %d   Learn: %d   Review: %d",
                     info.newCount, info.learnCount, info.reviewCount);
        } else {
            snprintf(stats, sizeof(stats), "Congratulations! Nothing to review.");
        }
        normal->drawString(stats, 15, 65);

        // Pressed state
        *((_key_deck[i]->CanvasPressed())) = *normal;
        _key_deck[i]->CanvasPressed()->ReverseColor();

        // Bind callback
        _key_deck[i]->AddArgs(EPDGUI_Button::EVENT_RELEASED, 0, (void*)(&_is_run));
        _key_deck[i]->AddArgs(EPDGUI_Button::EVENT_RELEASED, 1, (void*)(intptr_t)i);
        _key_deck[i]->Bind(EPDGUI_Button::EVENT_RELEASED, key_anki_deck_cb);

        EPDGUI_AddObject(_key_deck[i]);
    }

    if (_deckButtonCount == 0) {
        drawNoDBMessage();
    }
}

// ============================================================
// Draw Status Bar
// ============================================================

void Frame_Anki::drawStatusBar(m5epd_update_mode_t mode) {
    char buf[32];
    _canvas_status->fillCanvas(0);
    _canvas_status->drawFastHLine(0, 43, 540, 15);

    // Title
    _canvas_status->setTextDatum(CL_DATUM);
    _canvas_status->drawString("ePaperAnki", 10, 24);

    // Battery
    _canvas_status->setTextDatum(CR_DATUM);
    _canvas_status->pushImage(498, 8, 32, 32, ImageResource_status_bar_battery_32x32);
    uint32_t vol = M5.getBatteryVoltage();
    if (vol < 3300) vol = 3300;
    if (vol > 4350) vol = 4350;
    float battery = (float)(vol - 3300) / (float)(4350 - 3300);
    if (battery <= 0.01) battery = 0.01;
    if (battery > 1) battery = 1;
    uint8_t px = battery * 25;
    _canvas_status->fillRect(498 + 3, 8 + 10, px, 13, 15);

    // Time
    rtc_time_t time_struct;
    rtc_date_t date_struct;
    M5.RTC.getTime(&time_struct);
    M5.RTC.getDate(&date_struct);
    sprintf(buf, "%2d:%02d", time_struct.hour, time_struct.min);
    _canvas_status->setTextDatum(CC_DATUM);
    _canvas_status->drawString(buf, 270, 24);

    _canvas_status->pushCanvas(0, 0, mode);
    _statusUpdateTime = millis();
}

// ============================================================
// Demo Button Callback
// ============================================================

void key_anki_demo_cb(epdgui_args_vector_t &args) {
    Frame_AnkiDemo* frame = new Frame_AnkiDemo();
    EPDGUI_PushFrame(frame);
    *((int*)(args[0])) = 0;
}

// ============================================================
// No Database Message + Demo Button
// ============================================================

void Frame_Anki::drawNoDBMessage() {
    _canvas_content->createCanvas(540, 400);
    _canvas_content->setTextSize(26);
    _canvas_content->fillCanvas(0);
    _canvas_content->setTextDatum(CC_DATUM);
    _canvas_content->setTextColor(15);

    _canvas_content->drawString("No Anki Database Found", 270, 40);
    _canvas_content->setTextSize(22);
    _canvas_content->drawString("Place collection.anki2 on TF card", 270, 100);
    _canvas_content->drawString("and restart, or try the demo below", 270, 140);

    _canvas_content->pushCanvas(0, 200, UPDATE_MODE_NONE);

    // Create a prominent "Start Demo" button
    EPDGUI_Button* demoBtn = new EPDGUI_Button("", 60, 460, 420, 100);
    M5EPD_Canvas* c = demoBtn->CanvasNormal();
    c->fillCanvas(0);
    c->drawRect(0, 0, 420, 100, 15);
    c->drawRect(1, 1, 418, 98, 15);
    c->setTextSize(26);
    c->setTextDatum(CC_DATUM);
    c->setTextColor(15);
    c->drawString("Start Demo", 210, 52);
    *(demoBtn->CanvasPressed()) = *c;
    demoBtn->CanvasPressed()->ReverseColor();

    demoBtn->AddArgs(EPDGUI_Button::EVENT_RELEASED, 0, (void*)(&_is_run));
    demoBtn->Bind(EPDGUI_Button::EVENT_RELEASED, key_anki_demo_cb);
    EPDGUI_AddObject(demoBtn);
}
