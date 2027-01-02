#ifndef FAKE_MEMORY_CARD_H
#define FAKE_MEMORY_CARD_H

#include <vector>
#include <string>
#include <cstdint>

// Maximum number of players stored in memory
#define MAX_POOL_PLAYERS 50

// 64-bit TurnRecord layout (journal.bin v2)
#define TURN_RECORD_SIZE sizeof(uint64_t)
#define TURN_RECORD_SCORE_MASK 0xFFFFFULL
#define TURN_RECORD_PLAYER_MASK 0xFULL
#define TURN_RECORD_PLAYER_SHIFT 20
#define TURN_RECORD_FARKLE_MASK 0x3ULL
#define TURN_RECORD_FARKLE_SHIFT 24
#define TURN_RECORD_FINAL_SHIFT 26
#define TURN_RECORD_PENALTY_SHIFT 27
// Bits 28-31: explicitly zeroed (reservedFlags)
#define TURN_RECORD_LOST_RISK_MASK 0xFFFFULL
#define TURN_RECORD_LOST_RISK_SHIFT 32
#define TURN_RECORD_LOST_RISK_MAX 0xFFFF
// Bits 48-63: explicitly zeroed (reserved)

struct GameState;
#include "Settings.h"

struct TurnRecord {
    static uint64_t pack(int score, uint8_t playerIndex, uint8_t farkleCount, bool finalRound, bool penalty, uint16_t lostAtRisk = 0) {
        uint64_t safeScore = (score > 0) ? static_cast<uint64_t>(score) : 0ULL;
        uint64_t record = 0ULL;
        record |= (safeScore & TURN_RECORD_SCORE_MASK);                                                                 // Bits 0-19
        record |= ((static_cast<uint64_t>(playerIndex) & TURN_RECORD_PLAYER_MASK) << TURN_RECORD_PLAYER_SHIFT);         // Bits 20-23
        record |= ((static_cast<uint64_t>(farkleCount) & TURN_RECORD_FARKLE_MASK) << TURN_RECORD_FARKLE_SHIFT);         // Bits 24-25
        record |= (finalRound ? (1ULL << TURN_RECORD_FINAL_SHIFT) : 0ULL);                                              // Bit 26
        record |= (penalty ? (1ULL << TURN_RECORD_PENALTY_SHIFT) : 0ULL);                                               // Bit 27
        // Bits 28-31: explicitly zeroed (reservedFlags)
        record |= ((static_cast<uint64_t>(lostAtRisk) & TURN_RECORD_LOST_RISK_MASK) << TURN_RECORD_LOST_RISK_SHIFT);    // Bits 32-47
        // Bits 48-63: explicitly zeroed (reserved)
        return record;
    }

    static int unpackScore(uint64_t record) {
        return static_cast<int>(record & TURN_RECORD_SCORE_MASK);
    }

    static uint8_t unpackPlayerIndex(uint64_t record) {
        return static_cast<uint8_t>((record >> TURN_RECORD_PLAYER_SHIFT) & TURN_RECORD_PLAYER_MASK);
    }

    static uint8_t unpackFarkleCount(uint64_t record) {
        return static_cast<uint8_t>((record >> TURN_RECORD_FARKLE_SHIFT) & TURN_RECORD_FARKLE_MASK);
    }

    static bool unpackFinalRound(uint64_t record) {
        return ((record >> TURN_RECORD_FINAL_SHIFT) & 1ULL) != 0;
    }

    static bool unpackPenalty(uint64_t record) {
        return ((record >> TURN_RECORD_PENALTY_SHIFT) & 1ULL) != 0;
    }

    static uint16_t unpackLostAtRisk(uint64_t record) {
        return static_cast<uint16_t>((record >> TURN_RECORD_LOST_RISK_SHIFT) & TURN_RECORD_LOST_RISK_MASK);
    }
};

class MemoryCard {
public:
    MemoryCard(int csPin);

    // Core setup
    bool begin();

    // Pre-game selection API
    void beginPlayerSelection();
    const char* getNextPlayer();
    const char* getPreviousPlayer();
    const char* getCurrentPlayer();
    void reservePlayer(char* dest);
    void unreservePlayer(const char* name);
    void finalizeSelection();

    // Game Lifecycle Management
    uint32_t getOrGenerateNextGameId();
    void setActiveGameId(uint32_t id);
    uint32_t getActiveGameId() const { return mock_activeGameId; }
    void initializeGameDirectory(uint32_t id);
    void writeGameMetadata(uint32_t gameId, const GameState& state);
    void appendTurnRecord(uint64_t record);
    void finalizeGame(const GameState& state);

    // Game Recovery API
    bool hasActiveGame();
    bool loadGameMetadata(GameState& state);
    bool replayGameJournal(GameState& state);
    void clearActiveGame();

    // Global Settings Persistence
    bool loadSettings(Settings& outSettings);
    bool saveSettings(const Settings& settings);

    struct UndoResult {
        bool success;
        uint8_t playerIndex;
        int previousScore;
        uint8_t previousFarkleCount;
    };
    UndoResult undoLastTurn();

    // Mock specific
    void _setMockPlayers(const std::vector<std::string>& players);

    // Spy variables
    std::vector<std::string> mock_call_order;
    bool mock_getOrGenerateNextGameId_called = false;
    bool mock_setActiveGameId_called = false;
    uint32_t mock_setActiveGameId_arg = 0;
    uint32_t mock_activeGameId = 0;

    // Mock Verification API (Recovery)
    bool mock_hasActiveGame_called = false;
    bool mock_hasActiveGame_result = false;
    bool mock_clearActiveGame_called = false;
    bool mock_loadGameMetadata_called = false;
    bool mock_loadGameMetadata_result = true;
    bool mock_replayGameJournal_called = false;
    bool mock_replayGameJournal_result = true;

    // Helper to simulate loading a hardcoded partial game state into the provided GameState
    void setupGameFromHardcodedPartialGame(GameState& state);
    bool mock_initializeGameDirectory_called = false;
    uint32_t mock_initializeGameDirectory_arg = 0;
    bool mock_writeGameMetadata_called = false;
    uint32_t mock_writeGameMetadata_arg = 0;
    bool mock_appendTurnRecord_called = false;
    std::vector<uint64_t> mock_appendTurnRecord_args;
    bool mock_finalizeGame_called = false;
    bool mock_undoLastTurn_called = false;
    int mock_undoLastTurn_call_count = 0;
    UndoResult mock_undoLastTurn_result = {false, 0, 0, 0};

    // Mock Verification API (Settings)
    bool mock_loadSettings_called = false;
    bool mock_loadSettings_result = true;
    Settings mock_loadSettings_value;
    bool mock_saveSettings_called = false;
    int mock_saveSettings_call_count = 0;
    bool mock_saveSettings_result = true;
    Settings mock_saved_settings;

private:
    int _csPin;
    std::vector<std::string> _mockPlayers;
    int _currentIndex;
};

#endif
