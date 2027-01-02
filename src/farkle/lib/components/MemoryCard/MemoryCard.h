#ifndef MEMORY_CARD_H
#define MEMORY_CARD_H

#include <SD.h>
#include <stdint.h>
#include <vector>
#include <string>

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

enum class PlayerState {
    AVAILABLE,
    UNUSED,
    SELECTED,
    DELETED
};

struct GameState; // Forward declaration
struct Settings;  // Forward declaration

struct PlayerRecord {
    char name[13];
    uint32_t frequency;
    PlayerState state;
};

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

/**
 * MemoryCard
 *
 * Persistent microSD storage manager for the Farkle Scoreboard.
 *
 * Responsibilities:
 * - Initialize the SD card and auto-populate the default global player pool (players.csv).
 * - Provide sorted player-pool navigation, reservation, unreservation, and frequency updates.
 * - Manage game lifecycle storage under /partial/<id>/ and /archive/<id>/ (meta.jsn and 64-bit journal.bin).
 * - Recover active games after power loss, replay journal state, and sanitize torn 8-byte journal writes.
 * - Support turn undo by truncating the last 8-byte journal record and restoring prior player state.
 * - Load and safely persist global device settings (/sys/settings.jsn) using temp-file replacement.
 */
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
    uint32_t getActiveGameId() const { return _activeGameId; }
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
        bool success;        // false if journal is empty (nothing to undo)
        uint8_t playerIndex; // Which player's turn was removed
        int previousScore;   // Their score before that turn (0 if first turn)
        uint8_t previousFarkleCount; // Their farkle count before that turn
    };
    UndoResult undoLastTurn();

private:
    int _csPin;
    bool _sdAvailable;
    uint32_t _activeGameId;
    PlayerRecord _playerPool[MAX_POOL_PLAYERS];
    int _currentIndex;

    void _autopopulateFile();
    void _readPlayersFile();
    void _sortPool();

    // Journal helpers — shared low-level operations on 64-bit journal.bin
    void _getJournalPath(char* buf, size_t size) const;
    void _sanitizeJournalTornWrite();
    void _rewriteJournalToByteCount(const char* filePath, uint32_t bytesToKeep);
    bool _readLastRecord(uint64_t& outRecord) const;
    void _truncateLastJournalRecord();
};

#endif
