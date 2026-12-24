#include "phases/SettingsMenuPhase.h"
#include "Game.h"

#define SETTINGS_MENU_TITLE "Settings"
#define SETTINGS_MENU_LABEL_VOLUME "Volume"
#define SETTINGS_MENU_LABEL_BRIGHTNESS "Brightness"
#define SETTINGS_MENU_LABEL_ANIM_SPEED "Anim Speed"
#define SETTINGS_MENU_LABEL_BACK "Back"

void SettingsMenuPhase::onEnter(Game& game, GameState& state) {
    // Intentionally preserve _selectionIndex across returns from sub-setting editors.
}

SettingsMenuOption SettingsMenuPhase::getSelectedOption() const {
    return static_cast<SettingsMenuOption>(_selectionIndex);
}

GamePhase* SettingsMenuPhase::exitToStartup(Game& game) {
    _selectionIndex = 0;
    return game.getPhase<StartupPhase>();
}

GamePhase* SettingsMenuPhase::update(Game& game, GameState& state, GameInput input, unsigned long deltaTime) {
    if (input.action == ButtonAction::CLEAR) {
        return exitToStartup(game);
    }

    if (input.action == ButtonAction::SELECT) {
        switch (getSelectedOption()) {
            case SettingsMenuOption::VOLUME:
                return game.getPhase<VolumeSettingsPhase>();
            case SettingsMenuOption::BRIGHTNESS:
                return game.getPhase<BrightnessSettingsPhase>();
            case SettingsMenuOption::ANIM_SPEED:
                return game.getPhase<AnimSpeedSettingsPhase>();
            case SettingsMenuOption::BACK:
            default:
                return exitToStartup(game);
        }
    }

    if (input.action == ButtonAction::NONE && input.rotationDelta != 0) {
        int count = static_cast<int>(SettingsMenuOption::COUNT);
        _selectionIndex = ((_selectionIndex + input.rotationDelta) % count + count) % count;
    }

    return this;
}

void SettingsMenuPhase::updateProgressGrid(const GameState& state, const Displays& displays) {
    displays.grid.clear();
}

void SettingsMenuPhase::updateTextDisplay(const GameState& state, const Displays& displays) {
    const char* label = SETTINGS_MENU_LABEL_BACK;
    switch (getSelectedOption()) {
        case SettingsMenuOption::VOLUME:
            label = SETTINGS_MENU_LABEL_VOLUME;
            break;
        case SettingsMenuOption::BRIGHTNESS:
            label = SETTINGS_MENU_LABEL_BRIGHTNESS;
            break;
        case SettingsMenuOption::ANIM_SPEED:
            label = SETTINGS_MENU_LABEL_ANIM_SPEED;
            break;
        case SettingsMenuOption::BACK:
        default:
            label = SETTINGS_MENU_LABEL_BACK;
            break;
    }
    displays.textDisplay.printSelectionScreen(SETTINGS_MENU_TITLE, label);
}
