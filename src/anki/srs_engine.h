#ifndef _SRS_ENGINE_H_
#define _SRS_ENGINE_H_

#include "anki_db.h"

// ============================================================
// Review Rating (maps to Anki's 4-button grading)
// ============================================================

enum ReviewRating {
    RATING_AGAIN = 1,  // Failed recall → restart learning
    RATING_HARD  = 2,  // Hard recall   → shorter interval
    RATING_GOOD  = 3,  // Good recall   → normal interval
    RATING_EASY  = 4   // Easy recall   → longer interval
};

// ============================================================
// Schedule Result (new card state after review)
// ============================================================

struct ScheduleResult {
    int32_t type;      // New card type
    int32_t queue;     // New queue
    int32_t due;       // New due value
    int32_t ivl;       // New interval (days)
    int32_t factor;    // New ease factor (permille)
    int32_t reps;      // New reps count
    int32_t lapses;    // New lapses count
    int32_t left;      // Remaining learning steps
};

// ============================================================
// SRS Engine - SM-2 Algorithm (Anki V2 Scheduler)
// ============================================================

class SRS_Engine {
public:
    // Schedule next review for a card based on rating
    // daysSinceCreation: today's days-since-collection-creation stamp
    static ScheduleResult schedule(const AnkiCard& card,
                                   ReviewRating rating,
                                   const DeckConfig& config,
                                   int daysSinceCreation);

    // Get human-readable interval text for each rating button
    // (e.g. "<1m", "10m", "1d", "4d")
    static String getIntervalText(const AnkiCard& card,
                                  ReviewRating rating,
                                  const DeckConfig& config,
                                  int daysSinceCreation);

private:
    // Clamp factor to minimum 1300
    static int32_t clampFactor(int32_t factor);

    // Format interval as human-readable string
    static String formatInterval(int days);

    // Schedule handlers by card type
    static ScheduleResult scheduleNew(const AnkiCard& card,
                                      ReviewRating rating,
                                      const DeckConfig& config,
                                      int daysSinceCreation);

    static ScheduleResult scheduleLearning(const AnkiCard& card,
                                           ReviewRating rating,
                                           const DeckConfig& config,
                                           int daysSinceCreation);

    static ScheduleResult scheduleReview(const AnkiCard& card,
                                         ReviewRating rating,
                                         const DeckConfig& config,
                                         int daysSinceCreation);
};

#endif // _SRS_ENGINE_H_
