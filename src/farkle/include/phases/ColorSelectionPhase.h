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
 * - Initialize to a full-range random 16-bit starting hue anchored at coarse index 0 ((0, 0))
 *   so quick confirmation preserves variety across the entire hue spectrum.
 * - Manage two-stage navigation (COARSE wrapping 0..31, FINE clamped 0..15).
 * - Sanitize hues away from TextDisplayV2's 0xFFFF white sentinel before committing or rendering.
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
    virtual GamePhase* onUpdate(Game& game, GameState& state, GameInput input, unsigned long deltaTime) override;

    Stage getStage() const { return _stage; }
    uint16_t getBaseHue() const { return _baseHue; }
    int getCoarseIndex() const { return _coarseIndex; }
    int getFineIndex() const { return _fineIndex; }
    uint16_t getCoarseHue() const;
    uint16_t getCurrentHue() const;

protected:
    virtual void updateProgressGrid(const GameState& state, const Displays& displays) override;
    virtual void updateTextDisplay(const GameState& state, const Displays& displays) override;

private:
    Stage _stage;
    uint16_t _baseHue;
    int _coarseIndex;
    int _fineIndex;

    GamePhase* updateCoarse(Game& game, GameState& state, GameInput input);
    GamePhase* updateFine(Game& game, GameState& state, GameInput input);
};

#endif
