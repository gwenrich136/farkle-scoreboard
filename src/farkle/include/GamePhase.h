#ifndef GamePhase_h
#define GamePhase_h

#include "GameState.h"
#include "Input.h"
#include "Displays.h"
#include <vector>

// Forward declaration of the Game context class
class Game;

class GamePhase {
public:
    virtual ~GamePhase() {}

    // Called when the state machine transitions into this phase
    virtual void onEnter(Game& game, GameState& state) = 0;

    // Template Method: handles global cross-phase actions (e.g., MAIN_MENU)
    // before delegating phase-specific logic to onUpdate().
    GamePhase* update(Game& game, GameState& state, GameInput input, unsigned long deltaTime);

    // Called every loop to handle rendering
    // Note: GameState provides player hues (e.g., state.players[i].hue)
    // for rendering by specific phases (like PlayerSelectionPhase).
    virtual void display(const GameState& state, const Displays& displays) = 0;

    // Controls whether global ButtonAction::MAIN_MENU (Hold CLEAR 2s) may exit this phase.
    virtual bool canReturnToMainMenu() const { return true; }

protected:
    // Phase-specific per-loop logic and transitions.
    // Returns a pointer to the next phase (or 'this' to stay in current phase).
    virtual GamePhase* onUpdate(Game& game, GameState& state, GameInput input, unsigned long deltaTime) = 0;
};

/**
 * PreGamePhase
 *
 * Intermediate class for common pre-game logic and display behavior.
 * It ensures that primary gameplay displays (ScoreDisplay, FarkleWarningLights)
 * are explicitly cleared during setup phases.
 *
 * Responsibilities:
 * - Implement shared display logic for setup/menu phases.
 * - Provide virtual hooks for progress grid and text display updates.
 * - Provide small shared menu helpers (wrapIndex, printUintSelection).
 */
class PreGamePhase : public GamePhase {
public:
    virtual void display(const GameState& state, const Displays& displays) override;

protected:
    // Virtual hooks to allow overriding specific parts of the display
    virtual void updateProgressGrid(const GameState& state, const Displays& displays) {}
    virtual void updateTextDisplay(const GameState& state, const Displays& displays) {}

    static int wrapIndex(int index, int delta, int count);
    static void printUintSelection(const Displays& displays, const char* title, uint8_t value);
};

// Intermediate class for common in-game logic and display behavior
class InGamePhase : public GamePhase {
public:
    virtual void display(const GameState& state, const Displays& displays) override;

protected:
    // Virtual hooks to allow overriding specific parts of the display
    virtual void updateScoreDisplays(const GameState& state, const Displays& displays);
    virtual void updateAtRiskScoreDisplay(const GameState& state, const Displays& displays);
    virtual void updateCurrentPlayerScoreDisplay(const GameState& state, const Displays& displays);
    virtual void updateCompetitionScoreDisplay(const GameState& state, const Displays& displays);

    virtual void updateProgressGrid(const GameState& state, const Displays& displays);
    virtual void updateWarningLights(const GameState& state, const Displays& displays);
    virtual void updateTextDisplay(const GameState& state, const Displays& displays);

    // Virtual hooks for calculating scores displayed on the Progress Grid
    virtual int getGridScoreForPlayer(const GameState& state, int playerIndex) const;
    virtual int getBlinkingScore(const GameState& state) const;

    // Head-to-head text display helpers
    void getOrdinalString(int rank, char* buffer, size_t bufferSize);

    // Helper to advance to the next player
    void endTurn(GameState& state);

    // Reusable array for scores to avoid repeated allocations
    int m_scores[MAX_PLAYERS];
    int m_scoresCount = 0;
    uint32_t m_lastScoresVersion = 0;
};

#endif
