#include "phases/PostGamePhase_V1.h"
#include "Game.h"

void PostGamePhase_V1::onEnter(Game& game, GameState& state) {
    // Winner is already determined by the sorted rankedPlayerIndices list from the start of the turn.
    m_winnerIdx = state.rankedPlayerIndices[0];
    m_highestScore = state.players[m_winnerIdx].score;

    m_winnerMsg = state.players[m_winnerIdx].name + " WINS!";

    // Update cached scores
    m_scoresCount = 0;
    for (const auto& player : state.players) {
        if (m_scoresCount < MAX_PLAYERS) {
            m_scores[m_scoresCount++] = player.score;
        }
    }
    m_finalized = false;
    m_qrReady = false;
    m_qrMatrix = nullptr;
    m_qrModules = 0;
    m_qrPageCount = 0;
}

GamePhase* PostGamePhase_V1::onUpdate(Game& game, GameState& state, GameInput input, unsigned long deltaTime) {
    // Finalize the game on the first update: capture the active ID before finalizeGame() clears it.
    if (!m_finalized) {
        uint32_t archivedGameId = game.getMemoryCard().getActiveGameId();
        game.getMemoryCard().finalizeGame(state);
        game.getSoundPlayer().playRandomVictory();
        m_finalized = true;

        GameReportEncoder& encoder = game.getReportEncoder();
        if (archivedGameId > 0 &&
            encoder.encodeArchivedGame(archivedGameId) &&
            encoder.generateQRMatrix(POST_GAME_QR_PAGE_INDEX)) {
            m_qrReady = true;
            m_qrMatrix = encoder.getQRMatrix();
            m_qrModules = encoder.getQRSize();
            m_qrPageCount = encoder.getPageCount();
        }
    }
    // Frozen state: ignore all input
    return this;
}

void PostGamePhase_V1::display(const GameState& state, const Displays& displays) {
    // Render the Page 0 report QR when ready; otherwise fall back to the winner banner.
    if (m_qrReady) {
        displays.textDisplay.drawQRCode(m_qrMatrix, m_qrModules, POST_GAME_QR_PAGE_INDEX, m_qrPageCount);
    } else {
        displays.textDisplay.print(m_winnerMsg.c_str(), state.players[m_winnerIdx].hue);
    }

    // Update scores on the 7-segments one last time
    displays.scoreDisplay.clear(ScoreDisplay::DisplayType::AT_RISK_SCORE);
    displays.scoreDisplay.print_number(state.players[m_winnerIdx].score, ScoreDisplay::DisplayType::CURRENT_PLAYER_SCORE); // Winner's score
    displays.scoreDisplay.print_number(m_highestScore, ScoreDisplay::DisplayType::COMPETITION_SCORE, true); // High score (flashes for celebration)

    // Update the grid with final scores
    displays.grid.update(m_scores, m_scoresCount, m_winnerIdx, 0);
}
