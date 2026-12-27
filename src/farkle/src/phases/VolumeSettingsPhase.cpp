#include "phases/VolumeSettingsPhase.h"
#include "Game.h"

#define VOLUME_SETTINGS_TITLE "Volume"

void VolumeSettingsPhase::onEnter(Game& game, GameState& state) {
    _pendingVolume = Settings::clampVolume(state.settings.volume);
}

GamePhase* VolumeSettingsPhase::onUpdate(Game& game, GameState& state, GameInput input, unsigned long deltaTime) {
    if (input.action == ButtonAction::SELECT) {
        if (_pendingVolume != state.settings.volume) {
            state.settings.volume = _pendingVolume;
            game.getMemoryCard().saveSettings(state.settings);
        }
        game.getSoundPlayer().stop();
        return game.getPhase<SettingsMenuPhase>();
    }

    if (input.action == ButtonAction::CLEAR) {
        game.getSoundPlayer().setVolume(state.settings.getDfPlayerVolume());
        game.getSoundPlayer().stop();
        return game.getPhase<SettingsMenuPhase>();
    }

    if (input.action == ButtonAction::NONE && input.rotationDelta != 0) {
        uint8_t nextVolume = Settings::clampVolume(static_cast<int>(_pendingVolume) + input.rotationDelta);
        if (nextVolume != _pendingVolume) {
            _pendingVolume = nextVolume;
            game.getSoundPlayer().setVolume(Settings::dfPlayerVolumeFor(_pendingVolume));
            game.getSoundPlayer().play(SFX_BANKING);
        }
    }

    return this;
}

void VolumeSettingsPhase::updateProgressGrid(const GameState& state, const Displays& displays) {
    displays.grid.clear();
}

void VolumeSettingsPhase::updateTextDisplay(const GameState& state, const Displays& displays) {
    printUintSelection(displays, VOLUME_SETTINGS_TITLE, _pendingVolume);
}
