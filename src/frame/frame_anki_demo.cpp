#include "frame_anki_demo.h"

// ============================================================
// Hardcoded Demo Cards — 高考高频词汇
// ============================================================

const DemoCard Frame_AnkiDemo::_cards[DEMO_CARD_COUNT] = {
    {
        "abandon",
        "[abandon]\n"
        "vt. \xe6\x94\xbe\xe5\xbc\x83\xef\xbc\x9b\xe6\x8a\x9b\xe5\xbc\x83\n\n"  // 放弃；抛弃
        "We had to abandon the car and walk."
    },
    {
        "benefit",
        "[benefit]\n"
        "n. \xe5\x88\xa9\xe7\x9b\x8a\xef\xbc\x9b\xe5\xa5\xbd\xe5\xa4\x84  "  // 利益；好处
        "vt. \xe6\x9c\x89\xe7\x9b\x8a\xe4\xba\x8e\n\n"  // 有益于
        "Regular exercise will benefit\nyour health."
    },
    {
        "challenge",
        "[challenge]\n"
        "n. \xe6\x8c\x91\xe6\x88\x98  "  // 挑战
        "vt. \xe5\x90\x91...\xe6\x8c\x91\xe6\x88\x98\n\n"  // 向...挑战
        "She likes to take on a new\nchallenge."
    },
    {
        "determine",
        "[determine]\n"
        "vt. \xe5\x86\xb3\xe5\xae\x9a\xef\xbc\x9b\xe7\xa1\xae\xe5\xae\x9a\xef\xbc\x9b"  // 决定；确定；
        "\xe4\xb8\x8b\xe5\xae\x9a\xe5\x86\xb3\xe5\xbf\x83\n\n"  // 下定决心
        "Your attitude determines\nyour altitude."
    },
    {
        "essential",
        "[essential]\n"
        "adj. \xe5\xbf\x85\xe4\xb8\x8d\xe5\x8f\xaf\xe5\xb0\x91\xe7\x9a\x84\xef\xbc\x9b"  // 必不可少的；
        "\xe5\x9f\xba\xe6\x9c\xac\xe7\x9a\x84\n\n"  // 基本的
        "Water is essential for\nliving things."
    }
};

// ============================================================
// Static Callbacks
// ============================================================

static Frame_AnkiDemo* _s_demo_frame = nullptr;

void key_demo_show_answer_cb(epdgui_args_vector_t &args) {
    if (_s_demo_frame) _s_demo_frame->showAnswer();
}

void key_demo_rate_cb(epdgui_args_vector_t &args) {
    if (_s_demo_frame) _s_demo_frame->rateAndNext();
}

void key_demo_exit_cb(epdgui_args_vector_t &args) {
    _s_demo_frame = nullptr;
    EPDGUI_PopFrame(true);
    *((int*)(args[0])) = 0;
}

// ============================================================
// Constructor
// ============================================================

Frame_AnkiDemo::Frame_AnkiDemo(void) : Frame_Base(true) {
    _frame_name = "Frame_AnkiDemo";

    _key_show_answer = nullptr;
    _key_again = nullptr;
    _key_hard = nullptr;
    _key_good = nullptr;
    _key_easy = nullptr;
    _canvas_content = nullptr;
    _canvas_progress = nullptr;

    _state = DEMO_QUESTION;
    _currentCard = 0;

    // Title
    _canvas_title->drawString("Demo", 270, 34);

    // Exit button
    exitbtn("Back");
    _key_exit->AddArgs(EPDGUI_Button::EVENT_RELEASED, 0, (void*)(&_is_run));
    _key_exit->Bind(EPDGUI_Button::EVENT_RELEASED, key_demo_exit_cb);
}

// ============================================================
// Destructor
// ============================================================

Frame_AnkiDemo::~Frame_AnkiDemo(void) {
    if (_key_show_answer) delete _key_show_answer;
    if (_key_again) delete _key_again;
    if (_key_hard) delete _key_hard;
    if (_key_good) delete _key_good;
    if (_key_easy) delete _key_easy;
    if (_canvas_content) delete _canvas_content;
    if (_canvas_progress) delete _canvas_progress;
    if (_s_demo_frame == this) _s_demo_frame = nullptr;
}

// ============================================================
// Init
// ============================================================

int Frame_AnkiDemo::init(epdgui_args_vector_t &args) {
    _is_run = 1;
    _s_demo_frame = this;
    _currentCard = 0;
    _state = DEMO_QUESTION;
    M5.EPD.Clear();

    // Content canvas (main card area)
    _canvas_content = new M5EPD_Canvas(&M5.EPD);
    _canvas_content->createCanvas(540, 740);
    if (!_canvas_content->isRenderExist(32)) {
        _canvas_content->createRender(32, 128);
    }
    if (!_canvas_content->isRenderExist(26)) {
        _canvas_content->createRender(26, 128);
    }
    if (!_canvas_content->isRenderExist(48)) {
        _canvas_content->createRender(48, 64);
    }

    // Progress canvas
    _canvas_progress = new M5EPD_Canvas(&M5.EPD);
    _canvas_progress->createCanvas(540, 36);
    if (!_canvas_progress->isRenderExist(22)) {
        _canvas_progress->createRender(22, 64);
    }

    // "Show Answer" button
    _key_show_answer = new EPDGUI_Button("", 10, 854, 520, 96);
    {
        M5EPD_Canvas* c = _key_show_answer->CanvasNormal();
        c->fillCanvas(0);
        c->drawRect(0, 0, 520, 96, 15);
        if (!c->isRenderExist(28)) c->createRender(28, 64);
        c->setTextSize(28);
        c->setTextDatum(CC_DATUM);
        c->setTextColor(15);
        c->drawString("Show Answer", 260, 50);
        *(_key_show_answer->CanvasPressed()) = *c;
        _key_show_answer->CanvasPressed()->ReverseColor();
    }
    _key_show_answer->Bind(EPDGUI_Button::EVENT_RELEASED, key_demo_show_answer_cb);

    // Rating buttons (all trigger same callback — just advance to next)
    int btnW = 124, btnH = 90, btnY = 860, btnGap = 6, btnX = 8;

    _key_again = new EPDGUI_Button("", btnX, btnY, btnW, btnH);
    _key_hard  = new EPDGUI_Button("", btnX + (btnW + btnGap), btnY, btnW, btnH);
    _key_good  = new EPDGUI_Button("", btnX + 2*(btnW + btnGap), btnY, btnW, btnH);
    _key_easy  = new EPDGUI_Button("", btnX + 3*(btnW + btnGap), btnY, btnW, btnH);

    // Configure button labels
    auto setupRatingBtn = [](EPDGUI_Button* btn, const char* label,
                             const char* interval, int w, int h) {
        M5EPD_Canvas* c = btn->CanvasNormal();
        c->fillCanvas(0);
        c->drawRect(0, 0, w, h, 15);
        if (!c->isRenderExist(22)) c->createRender(22, 32);
        c->setTextSize(22);
        c->setTextDatum(CC_DATUM);
        c->setTextColor(15);
        c->drawString(label, w/2, h/2 - 10);
        if (!c->isRenderExist(18)) c->createRender(18, 32);
        c->setTextSize(18);
        c->drawString(interval, w/2, h/2 + 18);
        *(btn->CanvasPressed()) = *c;
        btn->CanvasPressed()->ReverseColor();
    };

    setupRatingBtn(_key_again, "Again", "<1m", btnW, btnH);
    setupRatingBtn(_key_hard,  "Hard",  "6m",  btnW, btnH);
    setupRatingBtn(_key_good,  "Good",  "1d",  btnW, btnH);
    setupRatingBtn(_key_easy,  "Easy",  "4d",  btnW, btnH);

    _key_again->Bind(EPDGUI_Button::EVENT_RELEASED, key_demo_rate_cb);
    _key_hard->Bind(EPDGUI_Button::EVENT_RELEASED, key_demo_rate_cb);
    _key_good->Bind(EPDGUI_Button::EVENT_RELEASED, key_demo_rate_cb);
    _key_easy->Bind(EPDGUI_Button::EVENT_RELEASED, key_demo_rate_cb);

    // Initially hide rating buttons
    _key_again->SetHide(true);
    _key_hard->SetHide(true);
    _key_good->SetHide(true);
    _key_easy->SetHide(true);

    // Register all objects
    EPDGUI_AddObject(_key_exit);
    EPDGUI_AddObject(_key_show_answer);
    EPDGUI_AddObject(_key_again);
    EPDGUI_AddObject(_key_hard);
    EPDGUI_AddObject(_key_good);
    EPDGUI_AddObject(_key_easy);

    // Draw title
    _canvas_title->pushCanvas(0, 8, UPDATE_MODE_NONE);

    // Show first question
    renderQuestion();

    return 3;
}

// ============================================================
// Run
// ============================================================

int Frame_AnkiDemo::run() {
    Frame_Base::run();

    M5.update();
    if (_state == DEMO_QUESTION) {
        if (M5.BtnP.wasReleased()) {
            EPDGUI_UpdateGlobalLastActiveTime();
            showAnswer();
        }
    } else if (_state == DEMO_ANSWER) {
        if (M5.BtnR.wasReleased() || M5.BtnL.wasReleased() || M5.BtnP.wasReleased()) {
            EPDGUI_UpdateGlobalLastActiveTime();
            rateAndNext();
        }
    }

    return 1;
}

// ============================================================
// Exit
// ============================================================

void Frame_AnkiDemo::exit() {
    if (_s_demo_frame == this) _s_demo_frame = nullptr;
}

// ============================================================
// Show Answer
// ============================================================

void Frame_AnkiDemo::showAnswer() {
    if (_state != DEMO_QUESTION) return;
    _state = DEMO_ANSWER;

    _key_show_answer->SetHide(true);
    _key_again->SetHide(false);
    _key_hard->SetHide(false);
    _key_good->SetHide(false);
    _key_easy->SetHide(false);

    renderAnswer();
}

// ============================================================
// Rate and Next
// ============================================================

void Frame_AnkiDemo::rateAndNext() {
    if (_state != DEMO_ANSWER) return;

    _currentCard++;

    if (_currentCard >= DEMO_CARD_COUNT) {
        _state = DEMO_COMPLETE;
        _key_show_answer->SetHide(true);
        _key_again->SetHide(true);
        _key_hard->SetHide(true);
        _key_good->SetHide(true);
        _key_easy->SetHide(true);
        renderComplete();
    } else {
        _state = DEMO_QUESTION;
        _key_show_answer->SetHide(false);
        _key_again->SetHide(true);
        _key_hard->SetHide(true);
        _key_good->SetHide(true);
        _key_easy->SetHide(true);
        renderQuestion();
    }
}

// ============================================================
// Render Question (Front)
// ============================================================

void Frame_AnkiDemo::renderQuestion() {
    _canvas_content->fillCanvas(0);

    // Large centered word
    _canvas_content->setTextSize(48);
    _canvas_content->setTextColor(15);
    _canvas_content->setTextDatum(CC_DATUM);
    _canvas_content->drawString(_cards[_currentCard].front, 270, 300);

    // Subtle hint
    _canvas_content->setTextSize(22);
    _canvas_content->setTextColor(8);  // Gray
    _canvas_content->setTextDatum(CC_DATUM);
    _canvas_content->drawString("Tap screen or press button to reveal", 270, 650);

    // Write all regions to framebuffer without refreshing
    _canvas_content->pushCanvas(0, 110, UPDATE_MODE_NONE);
    updateProgress(UPDATE_MODE_NONE);

    // Clear the action area FIRST (removes rating button ghosts)
    M5EPD_Canvas actionClear(&M5.EPD);
    actionClear.createCanvas(540, 110);
    actionClear.fillCanvas(0);
    actionClear.pushCanvas(0, 850, UPDATE_MODE_NONE);

    // Then draw the show-answer button ON TOP of the cleared area
    _key_show_answer->Draw(UPDATE_MODE_NONE);

    // Single full-screen GC16 refresh — eliminates all ghosting
    M5.EPD.UpdateFull(UPDATE_MODE_GC16);
}

// ============================================================
// Render Answer (Front + Back)
// ============================================================

void Frame_AnkiDemo::renderAnswer() {
    _canvas_content->fillCanvas(0);
    _canvas_content->setTextColor(15);

    // Front word (top area)
    _canvas_content->setTextSize(36);
    _canvas_content->setTextDatum(CC_DATUM);
    _canvas_content->drawString(_cards[_currentCard].front, 270, 80);

    // Divider
    _canvas_content->drawFastHLine(40, 140, 460, 12);
    _canvas_content->drawFastHLine(40, 142, 460, 12);

    // Back content (text area for multi-line wrapping)
    _canvas_content->setTextSize(26);
    _canvas_content->setTextArea(30, 170, 480, 540);
    _canvas_content->print(_cards[_currentCard].back);

    // Write all regions to framebuffer without refreshing
    _canvas_content->pushCanvas(0, 110, UPDATE_MODE_NONE);

    // Clear the show-answer area first, then draw rating buttons
    M5EPD_Canvas actionClear(&M5.EPD);
    actionClear.createCanvas(540, 110);
    actionClear.fillCanvas(0);
    actionClear.pushCanvas(0, 850, UPDATE_MODE_NONE);

    _key_again->Draw(UPDATE_MODE_NONE);
    _key_hard->Draw(UPDATE_MODE_NONE);
    _key_good->Draw(UPDATE_MODE_NONE);
    _key_easy->Draw(UPDATE_MODE_NONE);

    // Single full-screen GC16 refresh
    M5.EPD.UpdateFull(UPDATE_MODE_GC16);
}

// ============================================================
// Render Complete Screen
// ============================================================

void Frame_AnkiDemo::renderComplete() {
    _canvas_content->fillCanvas(0);
    _canvas_content->setTextColor(15);
    _canvas_content->setTextDatum(CC_DATUM);

    _canvas_content->setTextSize(32);
    _canvas_content->drawString("Demo Complete!", 270, 140);

    _canvas_content->setTextSize(26);
    char buf[64];
    snprintf(buf, sizeof(buf), "%d / %d cards reviewed", DEMO_CARD_COUNT, DEMO_CARD_COUNT);
    _canvas_content->drawString(buf, 270, 220);

    // Divider
    _canvas_content->drawFastHLine(60, 280, 420, 8);

    // Guidance text
    _canvas_content->setTextSize(24);
    _canvas_content->setTextArea(30, 310, 480, 380);
    _canvas_content->print(
        "To start using your own cards:\n\n"
        "1. Copy collection.anki2\n"
        "   to TF card root directory\n\n"
        "2. Copy a TTF font file as\n"
        "   /font.ttf for CJK support\n\n"
        "3. Restart the device"
    );

    // Write content and clear action area
    _canvas_content->pushCanvas(0, 110, UPDATE_MODE_NONE);

    M5EPD_Canvas actionClear(&M5.EPD);
    actionClear.createCanvas(540, 110);
    actionClear.fillCanvas(0);
    actionClear.pushCanvas(0, 850, UPDATE_MODE_NONE);

    // Single full-screen GC16 refresh
    M5.EPD.UpdateFull(UPDATE_MODE_GC16);
}

// ============================================================
// Update Progress
// ============================================================

void Frame_AnkiDemo::updateProgress(m5epd_update_mode_t mode) {
    _canvas_progress->fillCanvas(0);
    _canvas_progress->setTextSize(22);
    _canvas_progress->setTextColor(15);
    _canvas_progress->setTextDatum(CR_DATUM);

    char buf[32];
    snprintf(buf, sizeof(buf), "%d / %d", _currentCard + 1, DEMO_CARD_COUNT);
    _canvas_progress->drawString(buf, 530, 18);

    // Progress bar
    _canvas_progress->drawRect(10, 30, 400, 4, 8);
    int fillW = (400 * _currentCard) / DEMO_CARD_COUNT;
    _canvas_progress->fillRect(10, 30, fillW, 4, 15);

    _canvas_progress->pushCanvas(0, 72, mode);
}
