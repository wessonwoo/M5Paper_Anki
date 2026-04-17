#include "frame_anki_review.h"
#include "frame_anki.h"

// ============================================================
// Static callback helpers
// ============================================================

static Frame_AnkiReview* _s_review_frame = nullptr;

void key_anki_show_answer_cb(epdgui_args_vector_t &args) {
    if (_s_review_frame) {
        _s_review_frame->showAnswer();
    }
}

void key_anki_rate_again_cb(epdgui_args_vector_t &args) {
    if (_s_review_frame) {
        _s_review_frame->rateCard(RATING_AGAIN);
    }
}

void key_anki_rate_hard_cb(epdgui_args_vector_t &args) {
    if (_s_review_frame) {
        _s_review_frame->rateCard(RATING_HARD);
    }
}

void key_anki_rate_good_cb(epdgui_args_vector_t &args) {
    if (_s_review_frame) {
        _s_review_frame->rateCard(RATING_GOOD);
    }
}

void key_anki_rate_easy_cb(epdgui_args_vector_t &args) {
    if (_s_review_frame) {
        _s_review_frame->rateCard(RATING_EASY);
    }
}

void key_anki_review_exit_cb(epdgui_args_vector_t &args) {
    _s_review_frame = nullptr;
    EPDGUI_PopFrame(true);
    *((int*)(args[0])) = 0;
}

// ============================================================
// Constructor
// ============================================================

Frame_AnkiReview::Frame_AnkiReview(void) : Frame_Base(true) {
    _frame_name = "Frame_AnkiReview";

    _key_show_answer = nullptr;
    _key_again = nullptr;
    _key_hard = nullptr;
    _key_good = nullptr;
    _key_easy = nullptr;
    _canvas_content = nullptr;
    _canvas_action = nullptr;
    _canvas_progress = nullptr;

    _state = REVIEW_LOADING;
    _db = nullptr;
    _deckId = 0;
    _currentCardIndex = 0;
    _totalCards = 0;
    _reviewedCount = 0;
    _cardStartTime = 0;
}

// ============================================================
// Destructor
// ============================================================

Frame_AnkiReview::~Frame_AnkiReview(void) {
    if (_key_show_answer) delete _key_show_answer;
    if (_key_again) delete _key_again;
    if (_key_hard) delete _key_hard;
    if (_key_good) delete _key_good;
    if (_key_easy) delete _key_easy;
    if (_canvas_content) delete _canvas_content;
    if (_canvas_action) delete _canvas_action;
    if (_canvas_progress) delete _canvas_progress;
    if (_s_review_frame == this) _s_review_frame = nullptr;
}

// ============================================================
// Set Deck (called before init)
// ============================================================

void Frame_AnkiReview::setDeck(int64_t deckId, AnkiDB* db) {
    _deckId = deckId;
    _db = db;
}

// ============================================================
// Init
// ============================================================

int Frame_AnkiReview::init(epdgui_args_vector_t &args) {
    _is_run = 1;
    _s_review_frame = this;
    M5.EPD.Clear();

    // Create canvases
    _canvas_content = new M5EPD_Canvas(&M5.EPD);
    _canvas_content->createCanvas(540, 740);
    if (!_canvas_content->isRenderExist(28)) {
        _canvas_content->createRender(28, 128);
    }

    _canvas_action = new M5EPD_Canvas(&M5.EPD);
    _canvas_action->createCanvas(540, 100);

    _canvas_progress = new M5EPD_Canvas(&M5.EPD);
    _canvas_progress->createCanvas(540, 36);
    if (!_canvas_progress->isRenderExist(22)) {
        _canvas_progress->createRender(22, 64);
    }

    // Setup exit button
    exitbtn("Back");
    _key_exit->AddArgs(EPDGUI_Button::EVENT_RELEASED, 0, (void*)(&_is_run));
    _key_exit->Bind(EPDGUI_Button::EVENT_RELEASED, key_anki_review_exit_cb);

    // Create "Show Answer" button
    _key_show_answer = new EPDGUI_Button("", 10, 854, 520, 96);
    M5EPD_Canvas* saCanvas = _key_show_answer->CanvasNormal();
    saCanvas->fillCanvas(0);
    saCanvas->drawRect(0, 0, 520, 96, 15);
    if (!saCanvas->isRenderExist(28)) {
        saCanvas->createRender(28, 64);
    }
    saCanvas->setTextSize(28);
    saCanvas->setTextDatum(CC_DATUM);
    saCanvas->setTextColor(15);
    saCanvas->drawString("Show Answer", 260, 50);
    *(_key_show_answer->CanvasPressed()) = *saCanvas;
    _key_show_answer->CanvasPressed()->ReverseColor();
    _key_show_answer->Bind(EPDGUI_Button::EVENT_RELEASED, key_anki_show_answer_cb);

    // Create rating buttons (4 buttons, evenly spaced)
    int btnW = 124;
    int btnH = 90;
    int btnY = 860;
    int btnGap = 6;
    int btnStartX = 8;

    // Again button
    _key_again = new EPDGUI_Button("", btnStartX, btnY, btnW, btnH);
    // Hard button
    _key_hard = new EPDGUI_Button("", btnStartX + (btnW + btnGap), btnY, btnW, btnH);
    // Good button
    _key_good = new EPDGUI_Button("", btnStartX + 2 * (btnW + btnGap), btnY, btnW, btnH);
    // Easy button
    _key_easy = new EPDGUI_Button("", btnStartX + 3 * (btnW + btnGap), btnY, btnW, btnH);

    _key_again->Bind(EPDGUI_Button::EVENT_RELEASED, key_anki_rate_again_cb);
    _key_hard->Bind(EPDGUI_Button::EVENT_RELEASED, key_anki_rate_hard_cb);
    _key_good->Bind(EPDGUI_Button::EVENT_RELEASED, key_anki_rate_good_cb);
    _key_easy->Bind(EPDGUI_Button::EVENT_RELEASED, key_anki_rate_easy_cb);

    // Hide rating buttons initially
    _key_again->SetHide(true);
    _key_hard->SetHide(true);
    _key_good->SetHide(true);
    _key_easy->SetHide(true);

    // Add objects to EPDGUI
    EPDGUI_AddObject(_key_exit);
    EPDGUI_AddObject(_key_show_answer);
    EPDGUI_AddObject(_key_again);
    EPDGUI_AddObject(_key_hard);
    EPDGUI_AddObject(_key_good);
    EPDGUI_AddObject(_key_easy);

    // Get deck info and config
    if (_db) {
        std::vector<DeckInfo> decks = _db->getDecks();
        for (auto& d : decks) {
            if (d.id == _deckId) {
                _deckName = d.name;
                _deckConfig = _db->getDeckConfig(d.confId);
                break;
            }
        }

        // Calculate remaining limits
        int newStudied = _db->countNewCardsStudiedToday(_deckId);
        int revDone = _db->countReviewsDoneToday(_deckId);
        int newLimit = _deckConfig.newPerDay - newStudied;
        int revLimit = _deckConfig.revPerDay - revDone;
        if (newLimit < 0) newLimit = 0;
        if (revLimit < 0) revLimit = 0;

        _cards = _db->getDueCards(_deckId, newLimit, revLimit);
        _totalCards = _cards.size();
        _currentCardIndex = 0;
        _reviewedCount = 0;
    }

    // Title
    _canvas_title->drawString(_deckName, 270, 34);
    _canvas_title->pushCanvas(0, 8, UPDATE_MODE_NONE);

    // Start first card
    if (_totalCards > 0) {
        _state = REVIEW_QUESTION;
        _cardStartTime = millis();
        renderQuestion();
    } else {
        _state = REVIEW_COMPLETE;
        renderComplete();
    }

    return 3;
}

// ============================================================
// Run
// ============================================================

int Frame_AnkiReview::run() {
    Frame_Base::run();

    // Handle physical button presses
    M5.update();

    if (_state == REVIEW_QUESTION) {
        // Side button to show answer
        if (M5.BtnP.wasReleased()) {
            EPDGUI_UpdateGlobalLastActiveTime();
            showAnswer();
        }
    } else if (_state == REVIEW_ANSWER) {
        // Side buttons for quick rating
        if (M5.BtnR.wasReleased()) {
            EPDGUI_UpdateGlobalLastActiveTime();
            rateCard(RATING_GOOD);
        } else if (M5.BtnL.wasReleased()) {
            EPDGUI_UpdateGlobalLastActiveTime();
            rateCard(RATING_AGAIN);
        }
    }

    return 1;
}

// ============================================================
// Exit
// ============================================================

void Frame_AnkiReview::exit() {
    if (_s_review_frame == this) _s_review_frame = nullptr;
}

// ============================================================
// Show Answer
// ============================================================

void Frame_AnkiReview::showAnswer() {
    if (_state != REVIEW_QUESTION) return;
    _state = REVIEW_ANSWER;

    // Hide "Show Answer" button
    _key_show_answer->SetHide(true);

    // Show rating buttons
    _key_again->SetHide(false);
    _key_hard->SetHide(false);
    _key_good->SetHide(false);
    _key_easy->SetHide(false);

    renderAnswer();
}

// ============================================================
// Rate Card
// ============================================================

void Frame_AnkiReview::rateCard(ReviewRating rating) {
    if (_state != REVIEW_ANSWER) return;
    if (_currentCardIndex >= (int)_cards.size()) return;

    AnkiCard& card = _cards[_currentCardIndex];
    int daysSinceCreation = _db->getDaysSinceCreation();

    // Calculate new schedule
    ScheduleResult result = SRS_Engine::schedule(card, rating, _deckConfig, daysSinceCreation);

    // Compute time taken
    int32_t timeTaken = (millis() - _cardStartTime);
    if (timeTaken > 60000) timeTaken = 60000; // Cap at 60s

    // Store old values for revlog
    int32_t lastIvl = card.ivl;
    int32_t oldType = card.type;

    // Apply result to card
    card.type = result.type;
    card.queue = result.queue;
    card.due = result.due;
    card.ivl = result.ivl;
    card.factor = result.factor;
    card.reps = result.reps;
    card.lapses = result.lapses;
    card.left = result.left;

    // Update database
    _db->updateCard(card);

    // Insert review log
    int32_t revlogType;
    if (oldType == 0) revlogType = 0;      // learn
    else if (oldType == 2) revlogType = 1;  // review
    else if (oldType == 3) revlogType = 2;  // relearn
    else revlogType = 0;

    _db->insertRevlog(card.id, -1, (int32_t)rating,
                      result.ivl, lastIvl, result.factor,
                      timeTaken, revlogType);

    _reviewedCount++;

    // If card went to learning queue (AGAIN), it might come back
    // For simplicity, we re-add learning cards to the end of the queue
    if (result.queue == 1) {
        AnkiCard learnCard = card;
        _cards.push_back(learnCard);
    }

    nextCard();
}

// ============================================================
// Next Card
// ============================================================

void Frame_AnkiReview::nextCard() {
    _currentCardIndex++;

    if (_currentCardIndex >= (int)_cards.size()) {
        _state = REVIEW_COMPLETE;
        // Hide all buttons
        _key_show_answer->SetHide(true);
        _key_again->SetHide(true);
        _key_hard->SetHide(true);
        _key_good->SetHide(true);
        _key_easy->SetHide(true);
        renderComplete();
    } else {
        _state = REVIEW_QUESTION;
        _cardStartTime = millis();

        // Show "Show Answer", hide rating buttons
        _key_show_answer->SetHide(false);
        _key_again->SetHide(true);
        _key_hard->SetHide(true);
        _key_good->SetHide(true);
        _key_easy->SetHide(true);

        renderQuestion();
    }
}

// ============================================================
// Render Question (Front of Card)
// ============================================================

void Frame_AnkiReview::renderQuestion() {
    if (_currentCardIndex >= (int)_cards.size()) return;

    // Render content to framebuffer
    renderCard(false);
    updateProgressBar(UPDATE_MODE_NONE);

    // Clear action area FIRST, then draw button on top
    M5EPD_Canvas actionClear(&M5.EPD);
    actionClear.createCanvas(540, 110);
    actionClear.fillCanvas(0);
    actionClear.pushCanvas(0, 850, UPDATE_MODE_NONE);

    _key_show_answer->Draw(UPDATE_MODE_NONE);

    // Single full-screen GC16 refresh
    M5.EPD.UpdateFull(UPDATE_MODE_GC16);
}

// ============================================================
// Render Answer (Front + Back of Card)
// ============================================================

void Frame_AnkiReview::renderAnswer() {
    if (_currentCardIndex >= (int)_cards.size()) return;

    // Render card with answer
    renderCard(true);

    // Render rating buttons (uses UpdateFull internally now)
    renderRatingButtons();
}

// ============================================================
// Render Card Content
// ============================================================

void Frame_AnkiReview::renderCard(bool showAnswer) {
    if (_currentCardIndex >= (int)_cards.size()) return;

    AnkiCard& card = _cards[_currentCardIndex];
    AnkiNote note = _db->getNoteForCard(card);

    String frontHtml = AnkiDB::getField(note.flds, 0);
    String frontText = HtmlParser::toPlainText(frontHtml);

    _canvas_content->fillCanvas(0);
    _canvas_content->setTextSize(28);
    _canvas_content->setTextColor(15);

    if (!showAnswer) {
        // Question only - center the text vertically
        _canvas_content->setTextArea(20, 20, 500, 700);
        _canvas_content->print(frontText);
    } else {
        // Question + divider + Answer
        String backHtml = AnkiDB::getField(note.flds, 1);
        String backText = HtmlParser::toPlainText(backHtml);

        // Question area (top portion)
        _canvas_content->setTextArea(20, 20, 500, 320);
        _canvas_content->print(frontText);

        // Divider line
        int dividerY = 350;
        _canvas_content->drawFastHLine(20, dividerY, 500, 8);
        _canvas_content->drawFastHLine(20, dividerY + 2, 500, 8);

        // Answer area (bottom portion)
        _canvas_content->setTextArea(20, dividerY + 20, 500, 370);
        _canvas_content->print(backText);
    }

    // Push to framebuffer without refresh (UpdateFull handles it)
    _canvas_content->pushCanvas(0, 110, UPDATE_MODE_NONE);
}

// ============================================================
// Render Rating Buttons
// ============================================================

void Frame_AnkiReview::renderRatingButtons() {
    if (_currentCardIndex >= (int)_cards.size()) return;

    AnkiCard& card = _cards[_currentCardIndex];
    int daysSinceCreation = _db->getDaysSinceCreation();

    // Get interval text for each rating
    String againText = SRS_Engine::getIntervalText(card, RATING_AGAIN, _deckConfig, daysSinceCreation);
    String hardText = SRS_Engine::getIntervalText(card, RATING_HARD, _deckConfig, daysSinceCreation);
    String goodText = SRS_Engine::getIntervalText(card, RATING_GOOD, _deckConfig, daysSinceCreation);
    String easyText = SRS_Engine::getIntervalText(card, RATING_EASY, _deckConfig, daysSinceCreation);

    // Helper: configure each rating button
    auto configBtn = [](EPDGUI_Button* btn, const char* label,
                        const String& interval, int w, int h) {
        M5EPD_Canvas* normal = btn->CanvasNormal();
        normal->fillCanvas(0);
        normal->drawRect(0, 0, w, h, 15);
        if (!normal->isRenderExist(22)) {
            normal->createRender(22, 32);
        }
        normal->setTextSize(22);
        normal->setTextDatum(CC_DATUM);
        normal->setTextColor(15);
        normal->drawString(label, w / 2, h / 2 - 10);
        normal->setTextSize(18);
        if (!normal->isRenderExist(18)) {
            normal->createRender(18, 32);
        }
        normal->drawString(interval, w / 2, h / 2 + 18);

        *(btn->CanvasPressed()) = *normal;
        btn->CanvasPressed()->ReverseColor();
    };

    configBtn(_key_again, "Again", againText, 124, 90);
    configBtn(_key_hard,  "Hard",  hardText, 124, 90);
    configBtn(_key_good,  "Good",  goodText, 124, 90);
    configBtn(_key_easy,  "Easy",  easyText, 124, 90);

    // Draw buttons using DU4 for no-flicker local refresh
    _key_again->Draw(UPDATE_MODE_DU4);
    _key_hard->Draw(UPDATE_MODE_DU4);
    _key_good->Draw(UPDATE_MODE_DU4);
    _key_easy->Draw(UPDATE_MODE_DU4);
}

// ============================================================
// Render "Show Answer" Button
// ============================================================

void Frame_AnkiReview::renderShowAnswerButton() {
    _key_show_answer->Draw(UPDATE_MODE_DU4);
}

// ============================================================
// Update Progress Bar
// ============================================================

void Frame_AnkiReview::updateProgressBar(m5epd_update_mode_t mode) {
    _canvas_progress->fillCanvas(0);
    _canvas_progress->setTextSize(22);
    _canvas_progress->setTextColor(15);
    _canvas_progress->setTextDatum(CR_DATUM);

    char buf[64];
    snprintf(buf, sizeof(buf), "%d / %d", _currentCardIndex + 1, _totalCards);
    _canvas_progress->drawString(buf, 530, 18);

    // Progress bar
    int barX = 10;
    int barY = 30;
    int barW = 400;
    int barH = 4;
    _canvas_progress->drawRect(barX, barY, barW, barH, 8);
    if (_totalCards > 0) {
        int fillW = (barW * (_currentCardIndex)) / _totalCards;
        _canvas_progress->fillRect(barX, barY, fillW, barH, 15);
    }

    _canvas_progress->pushCanvas(0, 72, mode);
}

// ============================================================
// Render Completion Screen
// ============================================================

void Frame_AnkiReview::renderComplete() {
    _canvas_content->fillCanvas(0);
    _canvas_content->setTextSize(28);
    _canvas_content->setTextColor(15);
    _canvas_content->setTextDatum(CC_DATUM);

    _canvas_content->drawString("Congratulations!", 270, 200);
    _canvas_content->setTextSize(24);
    _canvas_content->drawString("Today's review is complete", 270, 260);

    char buf2[64];
    snprintf(buf2, sizeof(buf2), "Reviewed %d cards", _reviewedCount);
    _canvas_content->drawString(buf2, 270, 320);
    _canvas_content->drawString("Press Back to return", 270, 400);

    _canvas_content->pushCanvas(0, 110, UPDATE_MODE_NONE);

    // Update progress to 100%
    _canvas_progress->fillCanvas(0);
    _canvas_progress->setTextSize(22);
    _canvas_progress->setTextColor(15);
    _canvas_progress->setTextDatum(CR_DATUM);

    char buf[32];
    snprintf(buf, sizeof(buf), "%d / %d", _totalCards, _totalCards);
    _canvas_progress->drawString(buf, 530, 18);

    _canvas_progress->drawRect(10, 30, 400, 4, 8);
    _canvas_progress->fillRect(10, 30, 400, 4, 15);
    _canvas_progress->pushCanvas(0, 72, UPDATE_MODE_NONE);

    // Clear action area
    M5EPD_Canvas actionClear(&M5.EPD);
    actionClear.createCanvas(540, 110);
    actionClear.fillCanvas(0);
    actionClear.pushCanvas(0, 850, UPDATE_MODE_NONE);

    // Single full-screen refresh
    M5.EPD.UpdateFull(UPDATE_MODE_GC16);
}
