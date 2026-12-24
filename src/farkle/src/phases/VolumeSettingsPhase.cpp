#include "phases/VolumeSettingsPhase.h"
#include "Game.h"
#include <cstdio>

#define VOLUME_SETTINGS_TITLE "Volume"
#define VOLUME_VALUE_BUFFER_SIZE 4

void VolumeSettingsPhase::onEnter(Game& game, GameState& state) {
    _pendingVolume = Settings::clampVolume(state.settings.volume);
}

GamePhase* VolumeSettingsPhase::update(Game& game, GameState& state, GameInput input, unsigned long deltaTime) {
    if (input.action == ButtonAction::SELECT) {
        state.settings.volume = _pendingVolume;
        game.getMemoryCard().saveSettings(state.settings);
        game.getSoundPlayer().stop();
        return game.getPhase<SettingsMenuPhase>();
    }

    if (input.action == ButtonAction::CLEAR) {
        game.applySettings(state.settings);
        game.getSoundPlayer().stop();
        return game.getPhase<SettingsMenuPhase>();
    }

    if (input.action == ButtonAction::NONE && input.rotationDelta != 0) {
        uint8_t nextVolume = Settings::clampVolume(static_cast<int>(_pendingVolume) + input.rotationDelta);
        if (nextVolume != _pendingVolume) {
            _pendingVolume = nextVolume;
            Settings previewSettings = state.settings;
            previewSettings.volume = _pendingVolume;
            game.getSoundPlayer().setVolume(previewSettings.getDfPlayerVolume());
            game.getSoundPlayer().play(SFX_BANKING);
        }
    }

    return this;
}

void VolumeSettingsPhase::updateProgressGrid(const GameState& state, const Displays& displays) {
    displays.grid.clear();
}

void VolumeSettingsPhase::updateTextDisplay(const GameState& state, const Displays& displays) {
    char valueStr[VOLUME_VALUE_BUFFER_SIZE];
    snprintf(valueStr, sizeof(valueStr), "%u", _pendingVolume);
    displays.textDisplay.printSelectionScreen(VOLUME_SETTINGS_TITLE, valueStr);
}
