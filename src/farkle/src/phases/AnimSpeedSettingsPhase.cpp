#include "phases/AnimSpeedSettingsPhase.h"
#include "Game.h"

#define ANIM_SPEED_SETTINGS_TITLE "Anim Speed"
#define ANIM_SPEED_LABEL_SLOW "Slow"
#define ANIM_SPEED_LABEL_NORMAL "Normal"
#define ANIM_SPEED_LABEL_FAST "Fast"

void AnimSpeedSettingsPhase::onEnter(Game& game, GameState& state) {
    _pendingAnimSpeed = Settings::clampAnimSpeed(static_cast<int>(state.settings.animSpeed));
}

GamePhase* AnimSpeedSettingsPhase::onUpdate(Game& game, GameState& state, GameInput input, unsigned long deltaTime) {
    if (input.action == ButtonAction::SELECT) {
        if (_pendingAnimSpeed != state.settings.animSpeed) {
            state.settings.animSpeed = _pendingAnimSpeed;
            game.getMemoryCard().saveSettings(state.settings);
        }
        return game.getPhase<SettingsMenuPhase>();
    }

    if (input.action == ButtonAction::CLEAR) {
        return game.getPhase<SettingsMenuPhase>();
    }

    if (input.action == ButtonAction::NONE && input.rotationDelta != 0) {
        _pendingAnimSpeed = Settings::clampAnimSpeed(static_cast<int>(_pendingAnimSpeed) + input.rotationDelta);
    }

    return this;
}

void AnimSpeedSettingsPhase::updateProgressGrid(const GameState& state, const Displays& displays) {
    displays.grid.clear();
}

void AnimSpeedSettingsPhase::updateTextDisplay(const GameState& state, const Displays& displays) {
    const char* label = ANIM_SPEED_LABEL_NORMAL;
    switch (_pendingAnimSpeed) {
        case AnimationSpeed::SLOW:
            label = ANIM_SPEED_LABEL_SLOW;
            break;
        case AnimationSpeed::FAST:
            label = ANIM_SPEED_LABEL_FAST;
            break;
        case AnimationSpeed::NORMAL:
        default:
            label = ANIM_SPEED_LABEL_NORMAL;
            break;
    }
    displays.textDisplay.printSelectionScreen(ANIM_SPEED_SETTINGS_TITLE, label);
}
