#ifndef AnimSpeedSettingsPhase_h
#define AnimSpeedSettingsPhase_h

/**
 * AnimSpeedSettingsPhase
 *
 * Dedicated pre-game editor for persistent score-drain animation speed
 * stored in /sys/settings.jsn.
 *
 * Responsibilities:
 * - Allow clamped (non-wrapping) selection across "Slow", "Normal", and "Fast".
 * - Keep the LED progress grid cleared (no live preview).
 * - Save selection to GameState and SD card on SELECT, or discard on CLEAR.
 */

#include "GamePhase.h"

class AnimSpeedSettingsPhase : public PreGamePhase {
public:
    AnimSpeedSettingsPhase() : _pendingAnimSpeed(AnimationSpeed::NORMAL) {}
    virtual ~AnimSpeedSettingsPhase() = default;
    virtual void onEnter(Game& game, GameState& state) override;
    virtual GamePhase* onUpdate(Game& game, GameState& state, GameInput input, unsigned long deltaTime) override;

protected:
    virtual void updateProgressGrid(const GameState& state, const Displays& displays) override;
    virtual void updateTextDisplay(const GameState& state, const Displays& displays) override;

private:
    AnimationSpeed _pendingAnimSpeed;
};

#endif // AnimSpeedSettingsPhase_h
