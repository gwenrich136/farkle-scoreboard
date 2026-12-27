#ifndef FAKE_MEMORY_CARD_H
#define FAKE_MEMORY_CARD_H

#include <vector>
#include <string>
#include <cstdint>

// Maximum number of players stored in memory
#define MAX_POOL_PLAYERS 50

struct GameState;
#include "Settings.h"

struct TurnRecord {
    static uint32_t pack(int score, uint8_t playerIndex, uint8_t farkleCount, bool finalRound, bool penalty) {
        uint32_t record = 0;
        record |= (score & 0xFFFFF); // 20 bits
        record |= ((playerIndex & 0xF) << 20); // 4 bits
        record |= ((farkleCount & 0x3) << 24); // 2 bits
        record |= ((finalRound ? 1 : 0) << 26); // 1 bit
        record |= ((penalty ? 1 : 0) << 27); // 1 bit
        return record;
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
    void initializeGameDirectory(uint32_t id);
    void writeGameMetadata(uint32_t gameId, const GameState& state);
    void appendTurnRecord(uint32_t record);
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
    std::vector<uint32_t> mock_appendTurnRecord_args;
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
