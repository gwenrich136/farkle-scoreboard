#ifndef BrightnessSettingsPhase_h
#define BrightnessSettingsPhase_h

/**
 * BrightnessSettingsPhase
 *
 * Dedicated pre-game editor for persistent LED and 7-segment display brightness
 * stored in /sys/settings.jsn.
 *
 * Responsibilities:
 * - Clamp brightness selection between 1 and 11 (non-wrapping).
 * - Apply live brightness scaling to ScoreDisplay, LedProgressGrid, and FarkleWarningLights.
 * - Display the 8-row saturated brightness preview on the LED progress grid.
 * - Save and apply settings on SELECT, or revert to saved settings on CLEAR.
 */

#include "GamePhase.h"

class BrightnessSettingsPhase : public PreGamePhase {
public:
    BrightnessSettingsPhase() : _pendingBrightness(SETTINGS_BRIGHTNESS_DEFAULT) {}
    virtual ~BrightnessSettingsPhase() = default;
    virtual void onEnter(Game& game, GameState& state) override;
    virtual GamePhase* onUpdate(Game& game, GameState& state, GameInput input, unsigned long deltaTime) override;

protected:
    virtual void updateProgressGrid(const GameState& state, const Displays& displays) override;
    virtual void updateTextDisplay(const GameState& state, const Displays& displays) override;

private:
    uint8_t _pendingBrightness;

    void applyPendingBrightness(Game& game, const GameState& state) const;
};

#endif // BrightnessSettingsPhase_h
