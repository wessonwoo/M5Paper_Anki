#ifndef _FRAME_ANKI_REVIEW_H_
#define _FRAME_ANKI_REVIEW_H_

#include "frame_base.h"
#include "../epdgui/epdgui.h"
#include "../anki/anki_db.h"
#include "../anki/srs_engine.h"
#include "../anki/html_parser.h"

enum ReviewState {
    REVIEW_LOADING,
    REVIEW_QUESTION,
    REVIEW_ANSWER,
    REVIEW_COMPLETE
};

class Frame_AnkiReview : public Frame_Base {
public:
    Frame_AnkiReview();
    ~Frame_AnkiReview();
    int init(epdgui_args_vector_t &args);
    int run();
    void exit();

    // Set the deck to review (called before init via args)
    void setDeck(int64_t deckId, AnkiDB* db);

    // Public actions (called by static callbacks)
    void showAnswer();
    void rateCard(ReviewRating rating);

private:
    // Rendering
    void renderQuestion();
    void renderAnswer();
    void renderComplete();
    void renderCard(bool showAnswer);
    void renderRatingButtons();
    void renderShowAnswerButton();
    void updateProgressBar(m5epd_update_mode_t mode);

    // Actions
    void nextCard();

    // UI Elements
    EPDGUI_Button* _key_show_answer;
    EPDGUI_Button* _key_again;
    EPDGUI_Button* _key_hard;
    EPDGUI_Button* _key_good;
    EPDGUI_Button* _key_easy;

    M5EPD_Canvas* _canvas_content;
    M5EPD_Canvas* _canvas_action;
    M5EPD_Canvas* _canvas_progress;

    // State
    ReviewState _state;
    AnkiDB* _db;
    int64_t _deckId;
    DeckConfig _deckConfig;
    String _deckName;

    // Card data
    std::vector<AnkiCard> _cards;
    int _currentCardIndex;
    int _totalCards;
    int _reviewedCount;

    // Timing
    uint32_t _cardStartTime;
};

#endif // _FRAME_ANKI_REVIEW_H_
