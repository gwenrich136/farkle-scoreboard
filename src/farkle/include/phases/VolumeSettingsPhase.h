#ifndef VolumeSettingsPhase_h
#define VolumeSettingsPhase_h

/**
 * VolumeSettingsPhase
 *
 * Dedicated pre-game editor for persistent audio volume stored in /sys/settings.jsn.
 *
 * Responsibilities:
 * - Clamp volume selection between 1 and 11 (non-wrapping).
 * - Provide live audio preview using SFX_BANKING at the scaled DFPlayer volume on each change.
 * - Save volume to GameState and SD card, stop preview audio, and return to SettingsMenuPhase on SELECT.
 * - Discard pending changes, revert DFPlayer volume, stop preview audio, and return on CLEAR.
 */

#include "GamePhase.h"

class VolumeSettingsPhase : public PreGamePhase {
public:
    VolumeSettingsPhase() : _pendingVolume(SETTINGS_VOLUME_DEFAULT) {}
    virtual ~VolumeSettingsPhase() = default;
    virtual void onEnter(Game& game, GameState& state) override;
    virtual GamePhase* onUpdate(Game& game, GameState& state, GameInput input, unsigned long deltaTime) override;

protected:
    virtual void updateProgressGrid(const GameState& state, const Displays& displays) override;
    virtual void updateTextDisplay(const GameState& state, const Displays& displays) override;

private:
    uint8_t _pendingVolume;
};

#endif // VolumeSettingsPhase_h
