#include "MemoryCard.h"
#include <Arduino.h>
#include <string.h>
#include <ArduinoJson.h>
#include "GameState.h"
#include "Settings.h"

#define SYS_DIR_PATH "/sys"
#define SETTINGS_FILE_PATH "/sys/settings.jsn"
#define SETTINGS_TEMP_PATH "/sys/settings.tmp"
#define SETTINGS_FILE_MAX_BYTES 128
#define SETTINGS_KEY_VOLUME "volume"
#define SETTINGS_KEY_BRIGHTNESS "brightness"
#define SETTINGS_KEY_ANIM_SPEED "animSpeed"
#define JOURNAL_PATH_FMT "/partial/%08lu/journal.bin"
#define JOURNAL_TEMP_PATH_FMT "/partial/%08lu/journal.tmp"

MemoryCard::MemoryCard(int csPin) : _csPin(csPin), _sdAvailable(false), _activeGameId(0), _currentIndex(-1) {
    for (int i = 0; i < MAX_POOL_PLAYERS; i++) {
        _playerPool[i].name[0] = '\0';
        _playerPool[i].frequency = 0;
        _playerPool[i].state = PlayerState::UNUSED;
    }
}

bool MemoryCard::begin() {
    _sdAvailable = SD.begin(_csPin);
    if (!_sdAvailable) {
        return false;
    }

    if (!SD.exists("players.csv")) {
        _autopopulateFile();
    }

    return true;
}

void MemoryCard::_autopopulateFile() {
    File f = SD.open("players.csv", FILE_WRITE);
    if (f) {
        const char* defaultNames[] = {
            "Geewee", "Sammy", "Coach", "Sheshe",
            "Alex", "Tigre", "Pepa", "Fred", "Andrea"
        };
        for (int i = 0; i < 9; i++) {
            f.print(defaultNames[i]);
            f.println(",0");
        }
        f.close();
    }
}

void MemoryCard::_readPlayersFile() {
    for (int i = 0; i < MAX_POOL_PLAYERS; i++) {
        _playerPool[i].state = PlayerState::UNUSED;
        _playerPool[i].name[0] = '\0';
        _playerPool[i].frequency = 0;
    }

    File f = SD.open("players.csv", FILE_READ);
    if (!f) return;

    int index = 0;
    while (f.available() && index < MAX_POOL_PLAYERS) {
#ifdef UNIT_TEST
        std::string line = f.readStringUntil('\n');
#else
        std::string line = f.readStringUntil('\n').c_str();
#endif

        // Basic trim (Windows CRLF issue handling)
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        if (line.length() == 0) continue;

        size_t commaIdx = line.find(',');
        if (commaIdx != std::string::npos && commaIdx > 0) {
            std::string name = line.substr(0, commaIdx);
            std::string freqStr = line.substr(commaIdx + 1);

            strncpy(_playerPool[index].name, name.c_str(), 12);
            _playerPool[index].name[12] = '\0';
            _playerPool[index].frequency = std::stoul(freqStr);
            _playerPool[index].state = PlayerState::AVAILABLE;

            index++;
        }
    }
    f.close();
}

void MemoryCard::_sortPool() {
    // Insertion sort descending by frequency
    for (int i = 1; i < MAX_POOL_PLAYERS; i++) {
        PlayerRecord key = _playerPool[i];
        int j = i - 1;

        // Condition to move elements right:
        // 1. If key is AVAILABLE and element j is UNUSED (AVAILABLE goes before UNUSED)
        // 2. If both are AVAILABLE and key frequency is greater than element j frequency
        while (j >= 0 && (
                (_playerPool[j].state == PlayerState::UNUSED && key.state == PlayerState::AVAILABLE) ||
                (_playerPool[j].state == PlayerState::AVAILABLE && key.state == PlayerState::AVAILABLE && _playerPool[j].frequency < key.frequency)
              )) {
            _playerPool[j + 1] = _playerPool[j];
            j = j - 1;
        }
        _playerPool[j + 1] = key;
    }
}

void MemoryCard::beginPlayerSelection() {
    _readPlayersFile();
    _sortPool();

    // Find first available
    _currentIndex = -1;
    // Set to first available so we have a valid selection initially
    for (int i = 0; i < MAX_POOL_PLAYERS; i++) {
        if (_playerPool[i].state == PlayerState::AVAILABLE) {
            _currentIndex = i;
            break;
        }
    }
}

const char* MemoryCard::getCurrentPlayer() {
    if (_currentIndex >= 0 && _currentIndex < MAX_POOL_PLAYERS && _playerPool[_currentIndex].state == PlayerState::AVAILABLE) {
        return _playerPool[_currentIndex].name;
    }
    return "";
}

const char* MemoryCard::getNextPlayer() {
    int nextIdx = _currentIndex + 1;
    while (nextIdx < MAX_POOL_PLAYERS) {
        if (_playerPool[nextIdx].state == PlayerState::AVAILABLE) {
            _currentIndex = nextIdx;
            return _playerPool[_currentIndex].name;
        }
        nextIdx++;
    }

    // According to design doc: "scrolling out of bounds updates the cursor to special indices
    // (START_OF_LIST -1, or END_OF_LIST 50) and returns an empty string"
    _currentIndex = MAX_POOL_PLAYERS;
    return ""; // Hit end of list
}

const char* MemoryCard::getPreviousPlayer() {
    int prevIdx = _currentIndex - 1;
    if (_currentIndex == MAX_POOL_PLAYERS) prevIdx = MAX_POOL_PLAYERS - 1;

    while (prevIdx >= 0) {
        if (_playerPool[prevIdx].state == PlayerState::AVAILABLE) {
            _currentIndex = prevIdx;
            return _playerPool[_currentIndex].name;
        }
        prevIdx--;
    }

    _currentIndex = -1;
    return ""; // Hit start of list
}

void MemoryCard::reservePlayer(char* dest) {
    if (_currentIndex >= 0 && _currentIndex < MAX_POOL_PLAYERS &&
        _playerPool[_currentIndex].state == PlayerState::AVAILABLE) {

        _playerPool[_currentIndex].state = PlayerState::SELECTED;
        strncpy(dest, _playerPool[_currentIndex].name, 12);
        dest[12] = '\0';

        // Auto-advance cursor to next available, or previous if none
        const char* next = getNextPlayer();
        if (next[0] == '\0') {
             getPreviousPlayer();
        }
    }
}

void MemoryCard::unreservePlayer(const char* name) {
    if (name == nullptr || name[0] == '\0') {
        return;
    }
    for (int i = 0; i < MAX_POOL_PLAYERS; i++) {
        if (_playerPool[i].state == PlayerState::SELECTED &&
            strncmp(_playerPool[i].name, name, 12) == 0) {
            _playerPool[i].state = PlayerState::AVAILABLE;
            return;
        }
    }
}

void MemoryCard::finalizeSelection() {
    SD.remove("players.csv");

    File f = SD.open("players.csv", FILE_WRITE);
    if (!f) return;

    // Re-collect active players
    for (int i = 0; i < MAX_POOL_PLAYERS; i++) {
        if (_playerPool[i].state == PlayerState::AVAILABLE || _playerPool[i].state == PlayerState::SELECTED) {
            if (_playerPool[i].state == PlayerState::SELECTED) {
                _playerPool[i].frequency++;
                _playerPool[i].state = PlayerState::AVAILABLE; // Reset for next game
            }
            f.print(_playerPool[i].name);
            f.print(",");

            // Standard formatting for embedded environments avoiding std::to_string issues
            char freqStr[16];
            snprintf(freqStr, sizeof(freqStr), "%lu", (unsigned long)_playerPool[i].frequency);
            f.println(freqStr);
        }
    }
    f.close();
}

uint32_t MemoryCard::getOrGenerateNextGameId() {
    uint32_t nextId = 1;
    if (SD.exists("/sys/next_id.txt")) {
        File f = SD.open("/sys/next_id.txt", FILE_READ);
        if (f) {
            String idStr = f.readStringUntil('\n');
            nextId = idStr.toInt();
            f.close();
        }
    } else if (!SD.exists(SYS_DIR_PATH)) {
        SD.mkdir(SYS_DIR_PATH);
    }

    // Increment and save
    SD.remove("/sys/next_id.txt");
    File fOut = SD.open("/sys/next_id.txt", FILE_WRITE);
    if (fOut) {
        char idBuf[16];
        snprintf(idBuf, sizeof(idBuf), "%08lu", (unsigned long)(nextId + 1));
        fOut.println(idBuf);
        fOut.close();
    }
    return nextId;
}

bool MemoryCard::hasActiveGame() {
    if (SD.exists("/sys/curr_id.txt")) {
        File f = SD.open("/sys/curr_id.txt", FILE_READ);
        if (f) {
            String idStr = f.readStringUntil('\n');
            _activeGameId = idStr.toInt();
            f.close();
            if (_activeGameId > 0) {
                _sanitizeJournalTornWrite();
                return true;
            }
            return false;
        }
    }
    return false;
}

void MemoryCard::clearActiveGame() {
    if (_activeGameId > 0) {
        char metaPath[64];
        snprintf(metaPath, sizeof(metaPath), "/partial/%08lu/meta.jsn", (unsigned long)_activeGameId);
        char dirPath[64];
        snprintf(dirPath, sizeof(dirPath), "/partial/%08lu", (unsigned long)_activeGameId);
        char partialJournalPath[64];
        _getJournalPath(partialJournalPath, sizeof(partialJournalPath));

        SD.remove(metaPath);
        SD.remove(partialJournalPath);
        SD.rmdir(dirPath);
        SD.remove("/sys/curr_id.txt");
        _activeGameId = 0;
    }
}

bool MemoryCard::loadGameMetadata(GameState& state) {
    if (_activeGameId == 0) return false;

    char filePath[64];
    snprintf(filePath, sizeof(filePath), "/partial/%08lu/meta.jsn", (unsigned long)_activeGameId);

    File f = SD.open(filePath, FILE_READ);
    if (!f) return false;

    // Use a reasonable buffer size for 16 players
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, f);
    f.close();

    if (error) {
        return false;
    }

    state.reset();

    if (doc["targetScore"].is<int>()) {
        state.targetScore = doc["targetScore"];
    } else {
        return false;
    }

    JsonArray players = doc["players"].as<JsonArray>();
    for (JsonObject pObj : players) {
        std::string name = pObj["name"].as<std::string>();
        uint16_t hue = pObj["hue"].as<uint16_t>();
        state.players.push_back(Player(name, hue));
    }

    return true;
}

bool MemoryCard::replayGameJournal(GameState& state) {
    if (_activeGameId == 0 || state.players.empty()) return false;

    _sanitizeJournalTornWrite();

    char filePath[64];
    _getJournalPath(filePath, sizeof(filePath));

    File f = SD.open(filePath, FILE_READ);
    if (!f) {
        // It's possible the journal doesn't exist yet if we crashed immediately after player selection.
        // That's fine, we just start at player 0 with 0 scores.
        state.currentPlayerIndex = 0;
        return true;
    }

    uint64_t record;
    int lastPlayerIndex = -1;

    while (f.read((uint8_t*)&record, TURN_RECORD_SIZE) == TURN_RECORD_SIZE) {
        int      score       = TurnRecord::unpackScore(record);
        uint8_t  playerIdx   = TurnRecord::unpackPlayerIndex(record);
        uint8_t  farkleCount = TurnRecord::unpackFarkleCount(record);
        bool     finalRound  = TurnRecord::unpackFinalRound(record);
        // bool     penalty     = TurnRecord::unpackPenalty(record);
        // uint16_t lostAtRisk  = TurnRecord::unpackLostAtRisk(record);

        if (playerIdx < state.players.size()) {
            state.updatePlayerScore(playerIdx, score);
            state.players[playerIdx].farkle_count = farkleCount;
            // Without this, a game resumed in the last round would give the first player to reach
            // the target another turn.
            state.finalRoundTriggered = finalRound;
            lastPlayerIndex = playerIdx;
        }
    }
    f.close();

    if (lastPlayerIndex >= 0) {
        state.currentPlayerIndex = (lastPlayerIndex + 1) % state.players.size();
    } else {
        state.currentPlayerIndex = 0;
    }

    return true;
}

void MemoryCard::setActiveGameId(uint32_t id) {
    _activeGameId = id;
    if (!SD.exists(SYS_DIR_PATH)) {
        SD.mkdir(SYS_DIR_PATH);
    }
    SD.remove("/sys/curr_id.txt");
    File f = SD.open("/sys/curr_id.txt", FILE_WRITE);
    if (f) {
        char idBuf[16];
        snprintf(idBuf, sizeof(idBuf), "%08lu", (unsigned long)id);
        f.println(idBuf);
        f.flush();
        f.close();
    }
}

void MemoryCard::initializeGameDirectory(uint32_t id) {
    char dirPath[32];
    snprintf(dirPath, sizeof(dirPath), "/partial/%08lu", (unsigned long)id);
    if (!SD.exists("/partial")) {
        SD.mkdir("/partial");
    }
    if (!SD.exists(dirPath)) {
        SD.mkdir(dirPath);
    }
}

void MemoryCard::writeGameMetadata(uint32_t gameId, const GameState& state) {
    char filePath[64];
    snprintf(filePath, sizeof(filePath), "/partial/%08lu/meta.jsn", (unsigned long)gameId);

    SD.remove(filePath);
    File f = SD.open(filePath, FILE_WRITE);
    if (!f) return;

    JsonDocument doc;
    doc["targetScore"] = state.targetScore;
    doc["completed"] = false;
    JsonArray players = doc["players"].to<JsonArray>();
    
    for (const auto& player : state.players) {
        JsonObject pObj = players.add<JsonObject>();
        pObj["name"] = player.name;
        pObj["hue"] = player.hue;
    }

    serializeJson(doc, f);
    f.flush();
    f.close();
}

// --- Journal Helpers ---

void MemoryCard::_getJournalPath(char* buf, size_t size) const {
    snprintf(buf, size, JOURNAL_PATH_FMT, (unsigned long)_activeGameId);
}

// Removes trailing incomplete bytes (< TURN_RECORD_SIZE) left by a torn write / power loss.
// Fast-path no-op when no active game is set, journal is missing, or size is already 8-byte aligned.
void MemoryCard::_sanitizeJournalTornWrite() {
    if (_activeGameId == 0) return;

    char filePath[64];
    _getJournalPath(filePath, sizeof(filePath));

    File src = SD.open(filePath, FILE_READ);
    if (!src) return;
    uint32_t fileSize = src.size();
    src.close();

    uint32_t recSize = static_cast<uint32_t>(TURN_RECORD_SIZE);
    uint32_t remainder = fileSize % recSize;
    if (remainder == 0) return;

    _rewriteJournalToByteCount(filePath, fileSize - remainder);
}

// Rewrites journal.bin via /partial/<id>/journal.tmp keeping only bytesToKeep complete 8-byte records.
// Removes any stale temp file first (SD FILE_WRITE appends) and aborts without deleting the original
// if Pass 1 fails to write the expected byte count.
void MemoryCard::_rewriteJournalToByteCount(const char* filePath, uint32_t bytesToKeep) {
    char tempPath[64];
    snprintf(tempPath, sizeof(tempPath), JOURNAL_TEMP_PATH_FMT, (unsigned long)_activeGameId);

    uint32_t recSize = static_cast<uint32_t>(TURN_RECORD_SIZE);
    uint32_t alignedBytes = (bytesToKeep / recSize) * recSize;

    // Pass 1: copy alignedBytes complete records into temp file
    bool pass1Ok = false;
    SD.remove(tempPath);
    {
        File src = SD.open(filePath, FILE_READ);
        File dst = SD.open(tempPath, FILE_WRITE);
        if (src && dst) {
            uint32_t bytesWritten = 0;
            uint64_t rec;
            while (bytesWritten + recSize <= alignedBytes &&
                   src.read((uint8_t*)&rec, TURN_RECORD_SIZE) == TURN_RECORD_SIZE) {
                if (dst.write((const uint8_t*)&rec, TURN_RECORD_SIZE) != TURN_RECORD_SIZE) {
                    break;
                }
                bytesWritten += recSize;
            }
            dst.flush();
            pass1Ok = (bytesWritten == alignedBytes);
        }
        if (src) src.close();
        if (dst) dst.close();
    }

    if (!pass1Ok) {
        SD.remove(tempPath);
        return;
    }

    // Pass 2: replace original with temp
    SD.remove(filePath);
    {
        File tmpRead  = SD.open(tempPath, FILE_READ);
        File jnlWrite = SD.open(filePath, FILE_WRITE);
        if (tmpRead && jnlWrite) {
            uint64_t rec;
            while (tmpRead.read((uint8_t*)&rec, TURN_RECORD_SIZE) == TURN_RECORD_SIZE) {
                jnlWrite.write((const uint8_t*)&rec, TURN_RECORD_SIZE);
            }
            jnlWrite.flush();
        }
        if (tmpRead)  tmpRead.close();
        if (jnlWrite) jnlWrite.close();
    }
    SD.remove(tempPath);
}

// Reads the last complete 8-byte record from journal.bin into outRecord.
// Returns false if the file doesn't exist, has fewer than TURN_RECORD_SIZE bytes, or a read error occurs.
bool MemoryCard::_readLastRecord(uint64_t& outRecord) const {
    char filePath[64];
    _getJournalPath(filePath, sizeof(filePath));

    File f = SD.open(filePath, FILE_READ);
    if (!f) return false;

    uint32_t recSize = static_cast<uint32_t>(TURN_RECORD_SIZE);
    uint32_t fileSize = f.size();
    uint32_t completeBytes = (fileSize / recSize) * recSize;
    if (completeBytes < recSize) {
        f.close();
        return false;
    }

    f.seek(completeBytes - recSize);
    bool ok = (f.read((uint8_t*)&outRecord, TURN_RECORD_SIZE) == TURN_RECORD_SIZE);
    f.close();
    return ok;
}

// Removes any trailing torn bytes plus the last complete 8-byte record from journal.bin.
// SD libraries don't support in-place truncation, so we rewrite via a temp file.
void MemoryCard::_truncateLastJournalRecord() {
    char filePath[64];
    _getJournalPath(filePath, sizeof(filePath));

    File src = SD.open(filePath, FILE_READ);
    if (!src) return;
    uint32_t fileSize = src.size();
    src.close();

    uint32_t recSize = static_cast<uint32_t>(TURN_RECORD_SIZE);
    uint32_t completeBytes = (fileSize / recSize) * recSize;
    uint32_t bytesToKeep = (completeBytes >= recSize) ? (completeBytes - recSize) : 0;
    _rewriteJournalToByteCount(filePath, bytesToKeep);
}

// --- Public Lifecycle API ---

void MemoryCard::appendTurnRecord(uint64_t record) {
    if (_activeGameId == 0) return;

    char filePath[64];
    _getJournalPath(filePath, sizeof(filePath));

    File f = SD.open(filePath, FILE_WRITE);
    if (!f) return;

    // Write the 64-bit integer in little-endian format
    f.write((const uint8_t*)&record, TURN_RECORD_SIZE);
    f.flush();
    f.close();
}

void MemoryCard::finalizeGame(const GameState& state) {
    if (_activeGameId == 0) return;

    if (!SD.exists("/archive")) {
        SD.mkdir("/archive");
    }

    char archiveDirPath[64];
    snprintf(archiveDirPath, sizeof(archiveDirPath), "/archive/%08lu", (unsigned long)_activeGameId);
    if (!SD.exists(archiveDirPath)) {
        SD.mkdir(archiveDirPath);
    }

    char partialJournalPath[64];
    _getJournalPath(partialJournalPath, sizeof(partialJournalPath));
    char archiveJournalPath[64];
    snprintf(archiveJournalPath, sizeof(archiveJournalPath), "/archive/%08lu/journal.bin", (unsigned long)_activeGameId);

    // Copy complete 8-byte journal.bin records from partial to archive directory
    SD.remove(archiveJournalPath);
    File src = SD.open(partialJournalPath, FILE_READ);
    File dst = SD.open(archiveJournalPath, FILE_WRITE);
    if (src && dst) {
        uint64_t rec;
        while (src.read((uint8_t*)&rec, TURN_RECORD_SIZE) == TURN_RECORD_SIZE) {
            dst.write((const uint8_t*)&rec, TURN_RECORD_SIZE);
        }
    }
    if (src) src.close();
    if (dst) {
        dst.flush();
        dst.close();
    }

    // Write completed metadata to archive directory
    char archiveMetaPath[64];
    snprintf(archiveMetaPath, sizeof(archiveMetaPath), "/archive/%08lu/meta.jsn", (unsigned long)_activeGameId);

    SD.remove(archiveMetaPath);
    File metaFile = SD.open(archiveMetaPath, FILE_WRITE);
    if (metaFile) {
        JsonDocument doc;
        doc["targetScore"] = state.targetScore;
        doc["completed"] = true;
        JsonArray players = doc["players"].to<JsonArray>();
        
        for (const auto& player : state.players) {
            JsonObject pObj = players.add<JsonObject>();
            pObj["name"] = player.name;
            pObj["hue"] = player.hue;
        }

        serializeJson(doc, metaFile);
        metaFile.flush();
        metaFile.close();
    }

    // Clean up partial directory
    char metaPath[64];
    snprintf(metaPath, sizeof(metaPath), "/partial/%08lu/meta.jsn", (unsigned long)_activeGameId);
    char dirPath[64];
    snprintf(dirPath, sizeof(dirPath), "/partial/%08lu", (unsigned long)_activeGameId);

    SD.remove(metaPath);
    SD.remove(partialJournalPath);
    SD.rmdir(dirPath);
    SD.remove("/sys/curr_id.txt");

    _activeGameId = 0; // Game is finalized
}

MemoryCard::UndoResult MemoryCard::undoLastTurn() {
    UndoResult result = {false, 0, 0, 0};
    if (_activeGameId == 0) return result;

    _sanitizeJournalTornWrite();

    // Step 1: Read the last 8-byte record to identify which player's turn to remove
    uint64_t lastRecord;
    if (!_readLastRecord(lastRecord)) return result; // Empty or missing journal

    uint8_t targetPlayer = TurnRecord::unpackPlayerIndex(lastRecord);

    // Step 2: Remove the last complete 8-byte record from the journal
    _truncateLastJournalRecord();

    // Step 3: Scan backwards in 8-byte steps for the most recent prior record for targetPlayer
    char filePath[64];
    _getJournalPath(filePath, sizeof(filePath));

    File scan = SD.open(filePath, FILE_READ);
    if (scan) {
        uint32_t recSize = static_cast<uint32_t>(TURN_RECORD_SIZE);
        uint32_t pos = (scan.size() / recSize) * recSize;
        while (pos >= recSize) {
            pos -= recSize;
            scan.seek(pos);
            uint64_t rec;
            if (scan.read((uint8_t*)&rec, TURN_RECORD_SIZE) != TURN_RECORD_SIZE) {
                break;
            }
            if (TurnRecord::unpackPlayerIndex(rec) == targetPlayer) {
                result.previousScore       = TurnRecord::unpackScore(rec);
                result.previousFarkleCount = TurnRecord::unpackFarkleCount(rec);
                break;
            }
        }
        scan.close();
    }
    // If no prior record found, previousScore/Farkles stay at 0 (first-ever turn)

    result.success     = true;
    result.playerIndex = targetPlayer;
    return result;
}

bool MemoryCard::loadSettings(Settings& outSettings) {
    // Always seed valid defaults so missing, corrupt, or unavailable SD falls back safely.
    outSettings = Settings();

    if (!_sdAvailable) {
        return false;
    }

    if (!SD.exists(SETTINGS_FILE_PATH)) {
        saveSettings(outSettings);
        return false;
    }

    File f = SD.open(SETTINGS_FILE_PATH, FILE_READ);
    if (!f) {
        return false;
    }

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, f);
    f.close();

    if (error || !doc.is<JsonObject>()) {
        saveSettings(outSettings);
        return false;
    }

    if (doc[SETTINGS_KEY_VOLUME].is<int>()) {
        outSettings.volume = Settings::clampVolume(doc[SETTINGS_KEY_VOLUME].as<int>());
    }
    if (doc[SETTINGS_KEY_BRIGHTNESS].is<int>()) {
        outSettings.brightness = Settings::clampBrightness(doc[SETTINGS_KEY_BRIGHTNESS].as<int>());
    }
    if (doc[SETTINGS_KEY_ANIM_SPEED].is<int>()) {
        outSettings.animSpeed = Settings::clampAnimSpeed(doc[SETTINGS_KEY_ANIM_SPEED].as<int>());
    }

    return true;
}

bool MemoryCard::saveSettings(const Settings& settings) {
    if (!_sdAvailable) {
        return false;
    }

    if (!SD.exists(SYS_DIR_PATH) && !SD.mkdir(SYS_DIR_PATH)) {
        return false;
    }

    JsonDocument doc;
    doc[SETTINGS_KEY_VOLUME] = Settings::clampVolume(settings.volume);
    doc[SETTINGS_KEY_BRIGHTNESS] = Settings::clampBrightness(settings.brightness);
    doc[SETTINGS_KEY_ANIM_SPEED] = static_cast<uint8_t>(Settings::clampAnimSpeed(static_cast<int>(settings.animSpeed)));

    // Write and verify via a temp file first so failures never wipe an existing settings.jsn.
    SD.remove(SETTINGS_TEMP_PATH);
    File tmpOut = SD.open(SETTINGS_TEMP_PATH, FILE_WRITE);
    if (!tmpOut) {
        return false;
    }

    size_t bytesWritten = serializeJson(doc, tmpOut);
    tmpOut.flush();
    tmpOut.close();

    if (bytesWritten == 0 || bytesWritten > SETTINGS_FILE_MAX_BYTES) {
        SD.remove(SETTINGS_TEMP_PATH);
        return false;
    }

    File tmpIn = SD.open(SETTINGS_TEMP_PATH, FILE_READ);
    if (!tmpIn) {
        SD.remove(SETTINGS_TEMP_PATH);
        return false;
    }

    uint8_t buffer[SETTINGS_FILE_MAX_BYTES];
    size_t bytesRead = tmpIn.read(buffer, sizeof(buffer));
    tmpIn.close();
    SD.remove(SETTINGS_TEMP_PATH);

    if (bytesRead != bytesWritten || bytesRead == 0) {
        return false;
    }

    SD.remove(SETTINGS_FILE_PATH);
    File out = SD.open(SETTINGS_FILE_PATH, FILE_WRITE);
    if (!out) {
        return false;
    }

    size_t copied = out.write(buffer, bytesRead);
    out.flush();
    out.close();

    return copied == bytesRead;
}
