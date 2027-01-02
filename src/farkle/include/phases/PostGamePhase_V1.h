#ifndef PostGamePhase_V1_h
#define PostGamePhase_V1_h

#include "GamePhase.h"
#include <stdint.h>
#include <vector>
#include <string>

#define POST_GAME_QR_PAGE_INDEX 0

/**
 * PostGamePhase_V1
 *
 * Simplified "frozen" post-game celebration and export phase for V1.
 *
 * Responsibilities:
 * - Determine and cache the winning player's name, index, and final scores on entry.
 * - Capture the active game ID, finalize archival to the SD card, and trigger the victory fanfare once.
 * - Encode the archived game into a Page 0 Pure Data QR code via the Game-owned GameReportEncoder.
 * - Render the QR code on the text display when ready, falling back to "<Winner> WINS!" text otherwise.
 * - Keep 7-segment displays and progress grid showing final celebratory state while allowing Hold-CLEAR exit after finalization.
 */
class PostGamePhase_V1 : public GamePhase {
public:
    virtual void onEnter(Game& game, GameState& state) override;
    virtual GamePhase* onUpdate(Game& game, GameState& state, GameInput input, unsigned long deltaTime) override;
    virtual void display(const GameState& state, const Displays& displays) override;
    virtual bool canReturnToMainMenu() const override { return m_finalized; }

private:
    int m_winnerIdx;
    int m_highestScore;
    std::string m_winnerMsg;
    int m_scores[MAX_PLAYERS];
    int m_scoresCount = 0;
    bool m_finalized = false;
    bool m_qrReady = false;
    const uint8_t* m_qrMatrix = nullptr;
    int m_qrModules = 0;
    uint8_t m_qrPageCount = 0;
};

#endif
