#include "srs_engine.h"
#include <time.h>

// ============================================================
// Main Schedule Function
// ============================================================

ScheduleResult SRS_Engine::schedule(const AnkiCard& card,
                                    ReviewRating rating,
                                    const DeckConfig& config,
                                    int daysSinceCreation) {
    switch (card.queue) {
        case 0:  // New card
            return scheduleNew(card, rating, config, daysSinceCreation);
        case 1:  // Learning
        case 3:  // Day-learning
            return scheduleLearning(card, rating, config, daysSinceCreation);
        case 2:  // Review
            return scheduleReview(card, rating, config, daysSinceCreation);
        default:
            // Fallback: treat as review
            return scheduleReview(card, rating, config, daysSinceCreation);
    }
}

// ============================================================
// Schedule New Card → Enter Learning
// ============================================================

ScheduleResult SRS_Engine::scheduleNew(const AnkiCard& card,
                                       ReviewRating rating,
                                       const DeckConfig& config,
                                       int daysSinceCreation) {
    ScheduleResult r;
    r.factor = config.initialFactor;
    r.lapses = card.lapses;
    r.reps = 0;

    int totalSteps = config.newDelays.size();

    if (rating == RATING_EASY) {
        // Graduate immediately with easy interval
        r.type = 2;   // review
        r.queue = 2;
        r.ivl = config.easyIvl;
        r.due = daysSinceCreation + r.ivl;
        r.reps = 1;
        r.left = 0;
    } else if (rating == RATING_AGAIN) {
        // Start learning from step 0
        r.type = 1;   // learning
        r.queue = 1;
        r.ivl = 0;
        r.left = totalSteps;
        // Due = now + first delay (in seconds)
        int delayMin = config.newDelays[0];
        r.due = (int)(time(NULL)) + delayMin * 60;
        r.reps = 0;
    } else {
        // GOOD or HARD: advance through learning steps
        int step = 0;
        if (rating == RATING_GOOD) {
            step = 1; // advance to step 1
        }

        if (step >= totalSteps) {
            // Graduate
            r.type = 2;
            r.queue = 2;
            r.ivl = config.graduatingIvl;
            r.due = daysSinceCreation + r.ivl;
            r.reps = 1;
            r.left = 0;
        } else {
            r.type = 1;
            r.queue = 1;
            r.ivl = 0;
            r.left = totalSteps - step;
            int delayMin = config.newDelays[step];
            r.due = (int)(time(NULL)) + delayMin * 60;
            r.reps = 0;
        }
    }

    return r;
}

// ============================================================
// Schedule Learning Card
// ============================================================

ScheduleResult SRS_Engine::scheduleLearning(const AnkiCard& card,
                                            ReviewRating rating,
                                            const DeckConfig& config,
                                            int daysSinceCreation) {
    ScheduleResult r;
    r.factor = card.factor > 0 ? card.factor : config.initialFactor;
    r.lapses = card.lapses;
    r.reps = card.reps;

    // Determine which set of delays to use
    bool isRelearn = (card.type == 3);
    const std::vector<int>& delays = isRelearn ? config.lapseDelays : config.newDelays;
    int totalSteps = delays.size();
    int remaining = card.left > 0 ? card.left : totalSteps;
    int currentStep = totalSteps - remaining;

    if (rating == RATING_AGAIN) {
        // Restart from step 0
        r.type = card.type;
        r.queue = 1;
        r.ivl = 0;
        r.left = totalSteps;
        int delayMin = delays[0];
        r.due = (int)(time(NULL)) + delayMin * 60;
    } else if (rating == RATING_EASY) {
        // Graduate immediately
        r.type = 2;
        r.queue = 2;
        if (isRelearn) {
            r.ivl = card.ivl > 0 ? card.ivl : 1;
        } else {
            r.ivl = config.easyIvl;
        }
        r.due = daysSinceCreation + r.ivl;
        r.reps = card.reps + 1;
        r.left = 0;
    } else {
        // GOOD or HARD: advance steps
        int nextStep = currentStep;
        if (rating == RATING_GOOD) {
            nextStep = currentStep + 1;
        } else if (rating == RATING_HARD) {
            // Repeat current step (don't advance)
            nextStep = currentStep;
        }

        if (nextStep >= totalSteps) {
            // Graduate
            r.type = 2;
            r.queue = 2;
            if (isRelearn) {
                r.ivl = card.ivl > 0 ? card.ivl : 1;
            } else {
                r.ivl = config.graduatingIvl;
            }
            r.due = daysSinceCreation + r.ivl;
            r.reps = card.reps + 1;
            r.left = 0;
        } else {
            r.type = card.type;
            r.queue = 1;
            r.ivl = 0;
            r.left = totalSteps - nextStep;
            int delayMin = delays[nextStep];
            r.due = (int)(time(NULL)) + delayMin * 60;
        }
    }

    return r;
}

// ============================================================
// Schedule Review Card (SM-2 Core)
// ============================================================

ScheduleResult SRS_Engine::scheduleReview(const AnkiCard& card,
                                          ReviewRating rating,
                                          const DeckConfig& config,
                                          int daysSinceCreation) {
    ScheduleResult r;
    int32_t factor = card.factor;
    int32_t ivl = card.ivl > 0 ? card.ivl : 1;
    r.reps = card.reps + 1;
    r.lapses = card.lapses;

    switch (rating) {
        case RATING_AGAIN: {
            // Lapse: send to relearn
            r.lapses = card.lapses + 1;
            r.reps = card.reps; // Don't increment reps on lapse
            factor = clampFactor(factor - 200);

            // New interval after lapse
            int newIvl;
            if (config.lapseMult > 0) {
                newIvl = (int)(ivl * config.lapseMult);
            } else {
                newIvl = config.lapseMinIvl;
            }
            if (newIvl < config.lapseMinIvl) newIvl = config.lapseMinIvl;

            r.ivl = newIvl;
            r.factor = factor;

            // Enter relearn queue
            if (!config.lapseDelays.empty()) {
                r.type = 3;  // relearn
                r.queue = 1; // learning queue
                r.left = config.lapseDelays.size();
                int delayMin = config.lapseDelays[0];
                r.due = (int)(time(NULL)) + delayMin * 60;
            } else {
                // No relearn steps, just reschedule
                r.type = 2;
                r.queue = 2;
                r.due = daysSinceCreation + r.ivl;
                r.left = 0;
            }
            break;
        }

        case RATING_HARD: {
            factor = clampFactor(factor - 150);
            int newIvl = (int)(ivl * config.hardFactor);
            if (newIvl <= ivl) newIvl = ivl + 1;
            if (newIvl > config.maxIvl) newIvl = config.maxIvl;

            r.type = 2;
            r.queue = 2;
            r.ivl = newIvl;
            r.factor = factor;
            r.due = daysSinceCreation + r.ivl;
            r.left = 0;
            break;
        }

        case RATING_GOOD: {
            // factor unchanged
            int newIvl = (int)(ivl * (factor / 1000.0f));
            if (newIvl <= ivl) newIvl = ivl + 1;
            if (newIvl > config.maxIvl) newIvl = config.maxIvl;

            r.type = 2;
            r.queue = 2;
            r.ivl = newIvl;
            r.factor = factor;
            r.due = daysSinceCreation + r.ivl;
            r.left = 0;
            break;
        }

        case RATING_EASY: {
            factor = clampFactor(factor + 150);
            int newIvl = (int)(ivl * (factor / 1000.0f) * config.easyBonus);
            if (newIvl <= ivl) newIvl = ivl + 1;
            if (newIvl > config.maxIvl) newIvl = config.maxIvl;

            r.type = 2;
            r.queue = 2;
            r.ivl = newIvl;
            r.factor = factor;
            r.due = daysSinceCreation + r.ivl;
            r.left = 0;
            break;
        }
    }

    return r;
}

// ============================================================
// Interval Text for Rating Buttons
// ============================================================

String SRS_Engine::getIntervalText(const AnkiCard& card,
                                   ReviewRating rating,
                                   const DeckConfig& config,
                                   int daysSinceCreation) {
    // For new/learning cards, show step delay
    if (card.queue == 0 || card.queue == 1 || card.queue == 3) {
        bool isRelearn = (card.type == 3);
        const std::vector<int>& delays = isRelearn ? config.lapseDelays : config.newDelays;
        int totalSteps = delays.size();
        int remaining = card.left > 0 ? card.left : totalSteps;
        int currentStep = totalSteps - remaining;

        switch (rating) {
            case RATING_AGAIN:
                if (!delays.empty()) {
                    return String(delays[0]) + "m";
                }
                return "1m";
            case RATING_HARD:
                if (currentStep < (int)delays.size()) {
                    return String(delays[currentStep]) + "m";
                }
                return "1m";
            case RATING_GOOD:
                if (currentStep + 1 < totalSteps) {
                    return String(delays[currentStep + 1]) + "m";
                }
                // Will graduate
                return formatInterval(isRelearn ? (card.ivl > 0 ? card.ivl : 1)
                                                : config.graduatingIvl);
            case RATING_EASY:
                return formatInterval(isRelearn ? (card.ivl > 0 ? card.ivl : 1)
                                                : config.easyIvl);
        }
    }

    // For review cards, compute the resulting interval
    ScheduleResult r = scheduleReview(card, rating, config, daysSinceCreation);
    if (rating == RATING_AGAIN && !config.lapseDelays.empty()) {
        return String(config.lapseDelays[0]) + "m";
    }
    return formatInterval(r.ivl);
}

// ============================================================
// Helpers
// ============================================================

int32_t SRS_Engine::clampFactor(int32_t factor) {
    return factor < 1300 ? 1300 : factor;
}

String SRS_Engine::formatInterval(int days) {
    if (days <= 0) return "<1m";
    if (days == 1) return "1d";
    if (days < 30) return String(days) + "d";
    if (days < 365) {
        float months = days / 30.0f;
        if (months < 2) return "1mo";
        return String((int)months) + "mo";
    }
    float years = days / 365.0f;
    if (years < 2) return "1y";
    return String((int)years) + "y";
}
