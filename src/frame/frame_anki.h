#ifndef _FRAME_ANKI_H_
#define _FRAME_ANKI_H_

#include "frame_base.h"
#include "../epdgui/epdgui.h"
#include "../anki/anki_db.h"

#define ANKI_MAX_DECK_BUTTONS 8

class Frame_Anki : public Frame_Base {
public:
    Frame_Anki();
    ~Frame_Anki();
    int init(epdgui_args_vector_t &args);
    int run();

    // Get the shared AnkiDB instance
    AnkiDB* getDB() { return &_db; }

private:
    void drawDeckList();
    void drawStatusBar(m5epd_update_mode_t mode);
    void drawNoDBMessage();

    EPDGUI_Button* _key_deck[ANKI_MAX_DECK_BUTTONS];
    M5EPD_Canvas* _canvas_status;
    M5EPD_Canvas* _canvas_content;

    AnkiDB _db;
    std::vector<DeckInfo> _deckList;
    int _deckButtonCount;
    bool _dbAvailable;

    uint32_t _statusUpdateTime;
};

#endif // _FRAME_ANKI_H_
