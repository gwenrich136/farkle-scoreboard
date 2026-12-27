#ifndef SettingsMenuPhase_h
#define SettingsMenuPhase_h

/**
 * SettingsMenuPhase
 *
 * Top-level pre-game settings menu hub allowing users to navigate to
 * dedicated editors for global device preferences stored in /sys/settings.jsn.
 *
 * Responsibilities:
 * - Present wrapping menu options: "Volume", "Brightness", "Anim Speed", and "Back".
 * - Preserve the selected menu cursor when returning from a sub-setting editor.
 * - Reset the cursor to 0 and exit back to StartupPhase on "Back" (SELECT) or CLEAR.
 * - Clear the LED progress grid to clean up any editor preview on return.
 */

#include "GamePhase.h"

enum class SettingsMenuOption {
    VOLUME = 0,
    BRIGHTNESS = 1,
    ANIM_SPEED = 2,
    BACK = 3,
    COUNT = 4
};

class SettingsMenuPhase : public PreGamePhase {
public:
    SettingsMenuPhase() : _selectionIndex(0) {}
    virtual ~SettingsMenuPhase() = default;
    virtual void onEnter(Game& game, GameState& state) override;
    virtual GamePhase* onUpdate(Game& game, GameState& state, GameInput input, unsigned long deltaTime) override;
    void resetSelection() { _selectionIndex = 0; }

protected:
    virtual void updateProgressGrid(const GameState& state, const Displays& displays) override;
    virtual void updateTextDisplay(const GameState& state, const Displays& displays) override;

private:
    int _selectionIndex;

    SettingsMenuOption getSelectedOption() const;
    GamePhase* exitToStartup(Game& game);
};

#endif // SettingsMenuPhase_h
