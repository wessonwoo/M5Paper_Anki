#ifndef _FRAME_ANKI_DEMO_H_
#define _FRAME_ANKI_DEMO_H_

#include "frame_base.h"
#include "../epdgui/epdgui.h"

#define DEMO_CARD_COUNT 5

enum DemoState {
    DEMO_QUESTION,
    DEMO_ANSWER,
    DEMO_COMPLETE
};

struct DemoCard {
    const char* front;
    const char* back;
};

class Frame_AnkiDemo : public Frame_Base {
public:
    Frame_AnkiDemo();
    ~Frame_AnkiDemo();
    int init(epdgui_args_vector_t &args);
    int run();
    void exit();

    // Public actions (called by static callbacks)
    void showAnswer();
    void rateAndNext();

private:
    void renderQuestion();
    void renderAnswer();
    void renderComplete();
    void updateProgress(m5epd_update_mode_t mode);

    // UI
    EPDGUI_Button* _key_show_answer;
    EPDGUI_Button* _key_again;
    EPDGUI_Button* _key_hard;
    EPDGUI_Button* _key_good;
    EPDGUI_Button* _key_easy;

    M5EPD_Canvas* _canvas_content;
    M5EPD_Canvas* _canvas_progress;

    // State
    DemoState _state;
    int _currentCard;

    // Hardcoded cards
    static const DemoCard _cards[DEMO_CARD_COUNT];
};

#endif // _FRAME_ANKI_DEMO_H_
