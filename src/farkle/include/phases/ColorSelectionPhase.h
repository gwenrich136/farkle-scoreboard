#ifndef ColorSelectionPhase_h
#define ColorSelectionPhase_h

#include "GamePhase.h"
#include "GameConstants.h"
#include <cstdint>

/**
 * ColorSelectionPhase
 *
 * Pre-game phase allowing Player 1 to choose their starting hue via a two-stage
 * color wheel (32-step wrapping Coarse selection followed by 16-step clamped Fine
 * Tune), while preserving Golden Ratio hue spacing for Players 2-8.
 *
 * Responsibilities:
 * - Initialize to a random coarse hue on entry so quick confirmation preserves variety.
 * - Manage two-stage navigation (COARSE wrapping 0..31, FINE clamped 0..15).
 * - Commit the chosen hue to GameState::prospectiveFirstHue on confirmation.
 * - Handle fast-skip (FARKLE in COARSE) and back navigation (CLEAR).
 * - Drive LedProgressGrid color wheel views and TextDisplayV2 hue/hex readouts.
 */
class ColorSelectionPhase : public PreGamePhase {
public:
    enum class Stage {
        COARSE,
        FINE
    };

    ColorSelectionPhase();
    virtual ~ColorSelectionPhase() = default;
    virtual void onEnter(Game& game, GameState& state) override;
    virtual GamePhase* update(Game& game, GameState& state, GameInput input, unsigned long deltaTime) override;

    Stage getStage() const { return _stage; }
    int getCoarseIndex() const { return _coarseIndex; }
    int getFineIndex() const { return _fineIndex; }
    uint16_t getCoarseHue() const;
    uint16_t getCurrentHue() const;

protected:
    virtual void updateProgressGrid(const GameState& state, const Displays& displays) override;
    virtual void updateTextDisplay(const GameState& state, const Displays& displays) override;

private:
    Stage _stage;
    int _coarseIndex;
    int _fineIndex;

    GamePhase* updateCoarse(Game& game, GameState& state, GameInput input);
    GamePhase* updateFine(Game& game, GameState& state, GameInput input);
};

#endif
