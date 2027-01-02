#include <unity.h>
#include "MemoryCard.h"
#include "GameState.h"
#include <SD.h>
#include <ArduinoJson.h>

MemoryCard card(9);

void setUp() {
    SD._clearMockSD();
    SD._setBeginResult(true);
    card = MemoryCard(9);
}

void tearDown() {
    SD._setBeginResult(true);
    SD._clearMockSD();
}

void test_MemoryCard_AutoPopulatesMissingFile() {
    TEST_ASSERT_FALSE(SD.exists("players.csv"));

    TEST_ASSERT_TRUE(card.begin());

    TEST_ASSERT_TRUE(SD.exists("players.csv"));

    File f = SD.open("players.csv", FILE_READ);
    std::string line = f.readStringUntil('\n');
    if (!line.empty() && line.back() == '\r') line.pop_back();
    TEST_ASSERT_EQUAL_STRING("Geewee,0", line.c_str());
    f.close();
}

void test_MemoryCard_SelectionNavigation() {
    // create a fake file
    File f = SD.open("players.csv", FILE_WRITE);
    f.println("Alice,10");
    f.println("Bob,5");
    f.println("Charlie,15");
    f.close();

    card.beginPlayerSelection();

    // Should be sorted Charlie (15), Alice (10), Bob (5)
    TEST_ASSERT_EQUAL_STRING("Charlie", card.getCurrentPlayer()); // Initially at first player
    TEST_ASSERT_EQUAL_STRING("Alice", card.getNextPlayer());
    TEST_ASSERT_EQUAL_STRING("Bob", card.getNextPlayer());
    TEST_ASSERT_EQUAL_STRING("", card.getNextPlayer()); // End of list

    TEST_ASSERT_EQUAL_STRING("Bob", card.getPreviousPlayer()); // Go back from end to last
    TEST_ASSERT_EQUAL_STRING("Alice", card.getPreviousPlayer());
    TEST_ASSERT_EQUAL_STRING("Charlie", card.getPreviousPlayer());
    TEST_ASSERT_EQUAL_STRING("", card.getPreviousPlayer()); // Start of list
}

void test_MemoryCard_ReserveAndFinalize() {
    File f = SD.open("players.csv", FILE_WRITE);
    f.println("Alice,10");
    f.println("Bob,5");
    f.close();

    card.beginPlayerSelection();

    // Currently at Alice
    TEST_ASSERT_EQUAL_STRING("Alice", card.getCurrentPlayer());

    char nameBuf[13];
    card.reservePlayer(nameBuf); // Reserve Alice

    TEST_ASSERT_EQUAL_STRING("Alice", nameBuf);

    // Get next player should now skip Alice and go to Bob. Since reserve auto-advances, we should be at Bob.
    TEST_ASSERT_EQUAL_STRING("Bob", card.getCurrentPlayer());

    card.finalizeSelection();

    // Re-read file
    f = SD.open("players.csv", FILE_READ);
    std::string l1 = f.readStringUntil('\n');
    std::string l2 = f.readStringUntil('\n');
    f.close();

    if (!l1.empty() && l1.back() == '\r') l1.pop_back();
    if (!l2.empty() && l2.back() == '\r') l2.pop_back();

    // Alice freq should be 11, Bob 5
    TEST_ASSERT_EQUAL_STRING("Alice,11", l1.c_str());
    TEST_ASSERT_EQUAL_STRING("Bob,5", l2.c_str());
}

void test_MemoryCard_HasActiveGame() {
    TEST_ASSERT_FALSE(card.hasActiveGame());

    SD.mkdir("/sys");
    File f = SD.open("/sys/curr_id.txt", FILE_WRITE);
    f.println("00000042");
    f.close();

    TEST_ASSERT_TRUE(card.hasActiveGame());
}

void test_MemoryCard_LoadGameMetadata() {
    SD.mkdir("/sys");
    File fid = SD.open("/sys/curr_id.txt", FILE_WRITE);
    fid.println("00000042");
    fid.close();

    TEST_ASSERT_TRUE(card.hasActiveGame()); // This sets the internal _activeGameId

    SD.mkdir("/partial");
    SD.mkdir("/partial/00000042");
    File fmeta = SD.open("/partial/00000042/meta.jsn", FILE_WRITE);
    fmeta.print("{\"targetScore\":5000,\"players\":[{\"name\":\"Alice\",\"hue\":100},{\"name\":\"Bob\",\"hue\":200}]}");
    fmeta.close();

    GameState state;
    TEST_ASSERT_TRUE(card.loadGameMetadata(state));
    TEST_ASSERT_EQUAL_INT(5000, state.targetScore);
    TEST_ASSERT_EQUAL_INT(2, state.players.size());
    TEST_ASSERT_EQUAL_STRING("Alice", state.players[0].name.c_str());
    TEST_ASSERT_EQUAL_INT(100, state.players[0].hue);
    TEST_ASSERT_EQUAL_STRING("Bob", state.players[1].name.c_str());
    TEST_ASSERT_EQUAL_INT(200, state.players[1].hue);
}

void test_MemoryCard_ReplayGameJournal() {
    SD.mkdir("/sys");
    File fid = SD.open("/sys/curr_id.txt", FILE_WRITE);
    fid.println("00000042");
    fid.close();

    TEST_ASSERT_TRUE(card.hasActiveGame());

    GameState state;
    state.players.push_back(Player("Alice", 0));
    state.players.push_back(Player("Bob", 0));

    SD.mkdir("/partial");
    SD.mkdir("/partial/00000042");
    File fjnl = SD.open("/partial/00000042/journal.bin", FILE_WRITE);
    // Write turns:
    // Turn 1: Alice scores 300, 0 farkles
    uint64_t rec1 = TurnRecord::pack(300, 0, 0, false, false);
    fjnl.write((const uint8_t*)&rec1, sizeof(rec1));
    // Turn 2: Bob scores 500, 1 farkle
    uint64_t rec2 = TurnRecord::pack(500, 1, 1, false, false);
    fjnl.write((const uint8_t*)&rec2, sizeof(rec2));
    // Turn 3: Alice scores 400 (total 400, but the journal stores literal score bank at that time), wait, journal stores *literal banked score* as per MEMORY_FILE_TREE.md.
    // Wait, the doc says "Literal banked score. Note: Farkle rules ensure total score cannot drop below zero."
    // It means the journal stores the total absolute score of the player at the end of their turn!
    uint64_t rec3 = TurnRecord::pack(700, 0, 0, false, false); // Alice total now 700
    fjnl.write((const uint8_t*)&rec3, sizeof(rec3));
    fjnl.close();

    TEST_ASSERT_TRUE(card.replayGameJournal(state));
    TEST_ASSERT_EQUAL_INT(700, state.players[0].score);
    TEST_ASSERT_EQUAL_INT(0, state.players[0].farkle_count);
    TEST_ASSERT_EQUAL_INT(500, state.players[1].score);
    TEST_ASSERT_EQUAL_INT(1, state.players[1].farkle_count);
    // Last player to play was Alice (index 0), so next player should be Bob (index 1)
    TEST_ASSERT_EQUAL_INT(1, state.currentPlayerIndex);
}

// Edge case: the power goes out during the last round. Unless the resumed game still knows it is the
// last round, the player who reached the target first gets another turn, which decision be2851d53574
// rules out. Also covers the opposite: a resumed ordinary round must not become the last one.
void test_MemoryCard_ReplayGameJournal_RestoresLastRound() {
    const int BELOW_TARGET = 500;
    const int AT_TARGET = 10000;
    const int ALICE = 0;
    const int BOB = 1;
    const int NO_FARKLES = 0;
    SD.mkdir("/sys");
    File fid = SD.open("/sys/curr_id.txt", FILE_WRITE);
    fid.println("00000042");
    fid.close();
    TEST_ASSERT_TRUE(card.hasActiveGame());
    SD.mkdir("/partial");
    SD.mkdir("/partial/00000042");

    GameState state;
    state.players.push_back(Player("Alice", 0));
    state.players.push_back(Player("Bob", 0));

    card.appendTurnRecord(TurnRecord::pack(BELOW_TARGET, ALICE, NO_FARKLES, false, false));
    TEST_ASSERT_TRUE(card.replayGameJournal(state));
    TEST_ASSERT_FALSE(state.finalRoundTriggered);

    card.appendTurnRecord(TurnRecord::pack(AT_TARGET, BOB, NO_FARKLES, true, false));
    TEST_ASSERT_TRUE(card.replayGameJournal(state));
    TEST_ASSERT_TRUE(state.finalRoundTriggered);
    TEST_ASSERT_EQUAL_INT(ALICE, state.currentPlayerIndex);
}

void test_MemoryCard_ClearActiveGame() {
    SD.mkdir("/sys");
    File fid = SD.open("/sys/curr_id.txt", FILE_WRITE);
    fid.println("00000042");
    fid.close();

    TEST_ASSERT_TRUE(card.hasActiveGame());

    SD.mkdir("/partial");
    SD.mkdir("/partial/00000042");
    File fmeta = SD.open("/partial/00000042/meta.jsn", FILE_WRITE);
    fmeta.print("test");
    fmeta.close();
    File fjnl = SD.open("/partial/00000042/journal.bin", FILE_WRITE);
    fjnl.print("test");
    fjnl.close();

    card.clearActiveGame();

    TEST_ASSERT_FALSE(SD.exists("/sys/curr_id.txt"));
    TEST_ASSERT_FALSE(SD.exists("/partial/00000042/meta.jsn"));
    TEST_ASSERT_FALSE(SD.exists("/partial/00000042/journal.bin"));
    TEST_ASSERT_FALSE(SD.exists("/partial/00000042"));
    TEST_ASSERT_FALSE(card.hasActiveGame());
}

// Verifies that writeGameMetadata correctly serializes target score and players, and sets the "completed" flag to false for in-progress games.
void test_MemoryCard_WriteMetadata_SetsCompletedFalse() {
    SD.mkdir("/partial");
    SD.mkdir("/partial/00000042");

    GameState state;
    state.targetScore = 7500;
    state.players.push_back(Player("Alice", 123));

    card.writeGameMetadata(42, state);

    File f = SD.open("/partial/00000042/meta.jsn", FILE_READ);
    TEST_ASSERT_TRUE(f);

    JsonDocument doc;
    deserializeJson(doc, f);
    f.close();

    TEST_ASSERT_EQUAL_INT(7500, doc["targetScore"].as<int>());
    TEST_ASSERT_FALSE(doc["completed"].as<bool>());
    TEST_ASSERT_EQUAL_STRING("Alice", doc["players"][0]["name"].as<std::string>().c_str());
    TEST_ASSERT_EQUAL_INT(123, doc["players"][0]["hue"].as<int>());
}

// Verifies the copy-mark-delete finalization flow: copies journal.bin and rewrites meta.jsn with "completed": true into /archive/, and removes all partial files.
void test_MemoryCard_FinalizeGame_UnifiedFormat() {
    SD.mkdir("/sys");
    File fid = SD.open("/sys/curr_id.txt", FILE_WRITE);
    fid.println("00000042");
    fid.close();

    TEST_ASSERT_TRUE(card.hasActiveGame()); // sets _activeGameId = 42

    SD.mkdir("/partial");
    SD.mkdir("/partial/00000042");

    GameState state;
    state.targetScore = 10000;
    state.players.push_back(Player("Alice", 100));
    state.players.push_back(Player("Bob", 200));

    // Write partial meta
    card.writeGameMetadata(42, state);

    // Write partial journal
    File fjnl = SD.open("/partial/00000042/journal.bin", FILE_WRITE);
    uint64_t rec1 = TurnRecord::pack(500, 0, 0, false, false);
    fjnl.write((const uint8_t*)&rec1, sizeof(rec1));
    fjnl.close();

    // Finalize
    card.finalizeGame(state);

    // Assert partial cleaned up
    TEST_ASSERT_FALSE(SD.exists("/sys/curr_id.txt"));
    TEST_ASSERT_FALSE(SD.exists("/partial/00000042/meta.jsn"));
    TEST_ASSERT_FALSE(SD.exists("/partial/00000042/journal.bin"));
    TEST_ASSERT_FALSE(SD.exists("/partial/00000042"));
    TEST_ASSERT_FALSE(card.hasActiveGame());

    // Assert archive files exist
    TEST_ASSERT_TRUE(SD.exists("/archive/00000042/meta.jsn"));
    TEST_ASSERT_TRUE(SD.exists("/archive/00000042/journal.bin"));

    // Check archive metadata
    File fmeta = SD.open("/archive/00000042/meta.jsn", FILE_READ);
    JsonDocument doc;
    deserializeJson(doc, fmeta);
    fmeta.close();

    TEST_ASSERT_TRUE(doc["completed"].as<bool>());
    TEST_ASSERT_EQUAL_INT(10000, doc["targetScore"].as<int>());
    TEST_ASSERT_EQUAL_STRING("Alice", doc["players"][0]["name"].as<std::string>().c_str());

    // Check archive journal
    File farchJnl = SD.open("/archive/00000042/journal.bin", FILE_READ);
    uint64_t readRec = 0;
    size_t bytesRead = farchJnl.read((uint8_t*)&readRec, sizeof(readRec));
    farchJnl.close();

    TEST_ASSERT_EQUAL_INT(static_cast<int>(TURN_RECORD_SIZE), static_cast<int>(bytesRead));
    TEST_ASSERT_TRUE(rec1 == readRec);
}

#define TEST_SYS_DIR "/sys"
#define TEST_SETTINGS_PATH "/sys/settings.jsn"
#define TEST_SETTINGS_CUSTOM_VOLUME 9
#define TEST_SETTINGS_CUSTOM_BRIGHTNESS 4
#define TEST_SETTINGS_OVERWRITE_VOLUME 3
#define TEST_SETTINGS_OVERWRITE_BRIGHTNESS 8
#define TEST_SETTINGS_PARTIAL_VOLUME 5

// Helper to overwrite /sys/settings.jsn with raw content for parsing edge-case tests.
static void writeRawSettingsFile(const char* content) {
    SD.mkdir(TEST_SYS_DIR);
    SD.remove(TEST_SETTINGS_PATH);
    File f = SD.open(TEST_SETTINGS_PATH, FILE_WRITE);
    f.print(content);
    f.close();
}

// Helper to assert that /sys/settings.jsn on disk holds valid default settings.
static void assertSettingsFileHasDefaults() {
    File f = SD.open(TEST_SETTINGS_PATH, FILE_READ);
    TEST_ASSERT_TRUE(f);
    JsonDocument doc;
    TEST_ASSERT_FALSE(deserializeJson(doc, f));
    f.close();
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_VOLUME_DEFAULT, doc["volume"].as<uint8_t>());
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_BRIGHTNESS_DEFAULT, doc["brightness"].as<uint8_t>());
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(AnimationSpeed::NORMAL), doc["animSpeed"].as<uint8_t>());
}

// Verifies missing /sys/settings.jsn falls back to defaults (volume=7, brightness=11, animSpeed=NORMAL)
// and auto-creates /sys/settings.jsn on writable SD storage, while unavailable SD skips all SD writes.
void test_MemoryCard_LoadSettings_MissingCreatesDefaults() {
    // Case 1: SD.begin() fails -> returns false, populates defaults, does not create file
    SD._setBeginResult(false);
    TEST_ASSERT_FALSE(card.begin());
    Settings unavailable;
    unavailable.volume = TEST_SETTINGS_CUSTOM_VOLUME;
    TEST_ASSERT_FALSE(card.loadSettings(unavailable));
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_VOLUME_DEFAULT, unavailable.volume);
    TEST_ASSERT_FALSE(SD.exists(TEST_SETTINGS_PATH));

    // Case 2: SD available but file missing -> falls back to defaults and auto-creates file
    SD._setBeginResult(true);
    TEST_ASSERT_TRUE(card.begin());
    TEST_ASSERT_FALSE(SD.exists(TEST_SETTINGS_PATH));

    Settings loaded;
    loaded.volume = TEST_SETTINGS_CUSTOM_VOLUME;
    loaded.brightness = TEST_SETTINGS_CUSTOM_BRIGHTNESS;
    loaded.animSpeed = AnimationSpeed::FAST;

    TEST_ASSERT_FALSE(card.loadSettings(loaded));
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_VOLUME_DEFAULT, loaded.volume);
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_BRIGHTNESS_DEFAULT, loaded.brightness);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AnimationSpeed::NORMAL), static_cast<int>(loaded.animSpeed));
    TEST_ASSERT_TRUE(SD.exists(TEST_SETTINGS_PATH));
    assertSettingsFileHasDefaults();
}

// Verifies saved settings persist via temp-file safe replace and reload accurately from /sys/settings.jsn.
void test_MemoryCard_SaveAndLoadSettings_RoundTrip() {
    TEST_ASSERT_TRUE(card.begin());

    Settings toSave;
    toSave.volume = TEST_SETTINGS_CUSTOM_VOLUME;
    toSave.brightness = TEST_SETTINGS_CUSTOM_BRIGHTNESS;
    toSave.animSpeed = AnimationSpeed::FAST;

    TEST_ASSERT_TRUE(card.saveSettings(toSave));

    Settings reloaded;
    TEST_ASSERT_TRUE(card.loadSettings(reloaded));
    TEST_ASSERT_EQUAL_UINT8(TEST_SETTINGS_CUSTOM_VOLUME, reloaded.volume);
    TEST_ASSERT_EQUAL_UINT8(TEST_SETTINGS_CUSTOM_BRIGHTNESS, reloaded.brightness);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AnimationSpeed::FAST), static_cast<int>(reloaded.animSpeed));

    // Overwrite with smaller/different values to verify clean replacement (no JSON append corruption)
    toSave.volume = TEST_SETTINGS_OVERWRITE_VOLUME;
    toSave.brightness = TEST_SETTINGS_OVERWRITE_BRIGHTNESS;
    toSave.animSpeed = AnimationSpeed::SLOW;
    TEST_ASSERT_TRUE(card.saveSettings(toSave));

    TEST_ASSERT_TRUE(card.loadSettings(reloaded));
    TEST_ASSERT_EQUAL_UINT8(TEST_SETTINGS_OVERWRITE_VOLUME, reloaded.volume);
    TEST_ASSERT_EQUAL_UINT8(TEST_SETTINGS_OVERWRITE_BRIGHTNESS, reloaded.brightness);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AnimationSpeed::SLOW), static_cast<int>(reloaded.animSpeed));
}

// Verifies malformed or non-object JSON falls back to defaults and rewrites valid defaults on disk;
// partial/wrong-typed/float JSON keys retain defaults; and out-of-range integers clamp safely.
void test_MemoryCard_LoadSettings_CorruptOrOutOfRange() {
    TEST_ASSERT_TRUE(card.begin());
    Settings loaded;

    // Case 1: Malformed JSON -> defaults restored AND valid JSON rewritten to disk
    writeRawSettingsFile("{not valid json");
    TEST_ASSERT_FALSE(card.loadSettings(loaded));
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_VOLUME_DEFAULT, loaded.volume);
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_BRIGHTNESS_DEFAULT, loaded.brightness);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AnimationSpeed::NORMAL), static_cast<int>(loaded.animSpeed));
    assertSettingsFileHasDefaults();

    // Case 2: Non-object JSON array -> defaults restored AND rewritten
    writeRawSettingsFile("[]");
    TEST_ASSERT_FALSE(card.loadSettings(loaded));
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_VOLUME_DEFAULT, loaded.volume);
    assertSettingsFileHasDefaults();

    // Case 3: Partial JSON object -> provided key loaded, missing keys keep defaults
    writeRawSettingsFile("{\"volume\":5}");
    TEST_ASSERT_TRUE(card.loadSettings(loaded));
    TEST_ASSERT_EQUAL_UINT8(TEST_SETTINGS_PARTIAL_VOLUME, loaded.volume);
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_BRIGHTNESS_DEFAULT, loaded.brightness);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AnimationSpeed::NORMAL), static_cast<int>(loaded.animSpeed));

    // Case 4: Wrong-typed string field -> ignored, retains default
    writeRawSettingsFile("{\"volume\":\"loud\"}");
    TEST_ASSERT_TRUE(card.loadSettings(loaded));
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_VOLUME_DEFAULT, loaded.volume);

    // Case 5: Float field -> ignored by is<int>(), retains default
    writeRawSettingsFile("{\"volume\":5.5}");
    TEST_ASSERT_TRUE(card.loadSettings(loaded));
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_VOLUME_DEFAULT, loaded.volume);

    // Case 6: Out-of-range high values -> clamped to max
    writeRawSettingsFile("{\"volume\":99,\"brightness\":42,\"animSpeed\":7}");
    TEST_ASSERT_TRUE(card.loadSettings(loaded));
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_VOLUME_MAX, loaded.volume);
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_BRIGHTNESS_MAX, loaded.brightness);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AnimationSpeed::FAST), static_cast<int>(loaded.animSpeed));

    // Case 7: Out-of-range low values -> clamped to min
    writeRawSettingsFile("{\"volume\":0,\"brightness\":-5,\"animSpeed\":-2}");
    TEST_ASSERT_TRUE(card.loadSettings(loaded));
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_VOLUME_MIN, loaded.volume);
    TEST_ASSERT_EQUAL_UINT8(SETTINGS_BRIGHTNESS_MIN, loaded.brightness);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AnimationSpeed::SLOW), static_cast<int>(loaded.animSpeed));
}

// Verifies unreservePlayer() restores a SELECTED player back to AVAILABLE without incrementing
// frequency on finalizeSelection(), and safely ignores unknown or non-selected names.
void test_MemoryCard_UnreservePlayer() {
    const int NAME_BUF_SIZE = 13;
    File f = SD.open("players.csv", FILE_WRITE);
    f.println("Alice,10");
    f.println("Bob,5");
    f.close();

    card.beginPlayerSelection();
    char reserved[NAME_BUF_SIZE];
    card.reservePlayer(reserved); // Reserves Alice, cursor moves to Bob
    TEST_ASSERT_EQUAL_STRING("Alice", reserved);
    TEST_ASSERT_EQUAL_STRING("Bob", card.getCurrentPlayer());

    // Unknown and already-available names must be safe no-ops
    card.unreservePlayer("NonExistent");
    card.unreservePlayer("Bob");
    card.unreservePlayer(nullptr);

    // Unreserve Alice -> Alice is available again and frequency remains 10 on finalize
    card.unreservePlayer("Alice");
    TEST_ASSERT_EQUAL_STRING("Alice", card.getPreviousPlayer());

    card.finalizeSelection();

    f = SD.open("players.csv", FILE_READ);
    std::string l1 = f.readStringUntil('\n');
    std::string l2 = f.readStringUntil('\n');
    f.close();
    if (!l1.empty() && l1.back() == '\r') l1.pop_back();
    if (!l2.empty() && l2.back() == '\r') l2.pop_back();

    TEST_ASSERT_EQUAL_STRING("Alice,10", l1.c_str());
    TEST_ASSERT_EQUAL_STRING("Bob,5", l2.c_str());
}

#define TEST_JOURNAL_CURR_ID_PATH "/sys/curr_id.txt"
#define TEST_JOURNAL_GAME_ID_STR "00000042"
#define TEST_JOURNAL_GAME_ID_NUM 42
#define TEST_JOURNAL_PARTIAL_DIR "/partial"
#define TEST_JOURNAL_GAME_DIR "/partial/00000042"
#define TEST_JOURNAL_PATH "/partial/00000042/journal.bin"
#define TEST_JOURNAL_TMP_PATH "/partial/00000042/journal.tmp"
#define TEST_JOURNAL_ARCHIVE_PATH "/archive/00000042/journal.bin"
#define TEST_JOURNAL_TARGET_SCORE 10000
#define TEST_JOURNAL_PLAYER_HUE_DEFAULT 100
#define TEST_JOURNAL_PLAYER_ALICE 0
#define TEST_JOURNAL_PLAYER_BOB 1
#define TEST_JOURNAL_FARKLES_NONE 0
#define TEST_JOURNAL_FARKLES_ONE 1
#define TEST_JOURNAL_FARKLES_TWO 2
#define TEST_JOURNAL_SCORE_ALICE_T1 1200
#define TEST_JOURNAL_SCORE_BOB_T1 850
#define TEST_JOURNAL_SCORE_ALICE_T2 2200
#define TEST_JOURNAL_LOST_RISK_FARKLE 1450
#define TEST_JOURNAL_LOST_RISK_ZERO 0
#define TEST_JOURNAL_RESERVED_FLAGS_MASK 0xF0000000ULL
#define TEST_JOURNAL_RESERVED_UPPER_MASK 0xFFFF000000000000ULL
#define TEST_JOURNAL_EXPECTED_ZERO 0ULL
#define TEST_JOURNAL_RECORD_COUNT_ONE 1
#define TEST_JOURNAL_RECORD_COUNT_TWO 2
#define TEST_JOURNAL_RECORD_COUNT_THREE 3
#define TEST_JOURNAL_TORN_TAIL_BYTES 5
#define TEST_JOURNAL_TORN_BYTE_FILL 0xA5
#define TEST_JOURNAL_EXPECTED_EMPTY 0

// Helper to create an active game directory and curr_id.txt without triggering SD.begin().
static void setupActiveTestGame() {
    SD.mkdir(TEST_SYS_DIR);
    File fid = SD.open(TEST_JOURNAL_CURR_ID_PATH, FILE_WRITE);
    fid.println(TEST_JOURNAL_GAME_ID_STR);
    fid.close();
    SD.mkdir(TEST_JOURNAL_PARTIAL_DIR);
    SD.mkdir(TEST_JOURNAL_GAME_DIR);
    TEST_ASSERT_TRUE(card.hasActiveGame());
}

// Helper to inspect the current byte size of the partial journal file.
static uint32_t getPartialJournalSize() {
    File f = SD.open(TEST_JOURNAL_PATH, FILE_READ);
    if (!f) return TEST_JOURNAL_EXPECTED_EMPTY;
    uint32_t sz = f.size();
    f.close();
    return sz;
}

// Edge case: 64-bit lostAtRisk field (bits 32-47) including max uint16_t boundary must persist
// identically through appendTurnRecord() and finalizeGame(), while reserved bits 28-31 and 48-63
// remain strictly zero and each record occupies exactly TURN_RECORD_SIZE (8) bytes.
void test_MemoryCard_LostAtRisk_FinalizeRoundTrip() {
    setupActiveTestGame();

    GameState state;
    state.targetScore = TEST_JOURNAL_TARGET_SCORE;
    state.players.push_back(Player("Alice", TEST_JOURNAL_PLAYER_HUE_DEFAULT));
    state.players.push_back(Player("Bob", TEST_JOURNAL_PLAYER_HUE_DEFAULT));
    card.writeGameMetadata(TEST_JOURNAL_GAME_ID_NUM, state);

    uint64_t bankedRec = TurnRecord::pack(
        TEST_JOURNAL_SCORE_ALICE_T1, TEST_JOURNAL_PLAYER_ALICE,
        TEST_JOURNAL_FARKLES_NONE, false, false, TEST_JOURNAL_LOST_RISK_ZERO);
    uint64_t farkleRec = TurnRecord::pack(
        TEST_JOURNAL_SCORE_BOB_T1, TEST_JOURNAL_PLAYER_BOB,
        TEST_JOURNAL_FARKLES_ONE, false, false, TEST_JOURNAL_LOST_RISK_FARKLE);
    uint64_t maxRiskRec = TurnRecord::pack(
        TEST_JOURNAL_SCORE_ALICE_T2, TEST_JOURNAL_PLAYER_ALICE,
        TEST_JOURNAL_FARKLES_NONE, true, true, TURN_RECORD_LOST_RISK_MAX);

    card.appendTurnRecord(bankedRec);
    card.appendTurnRecord(farkleRec);
    card.appendTurnRecord(maxRiskRec);

    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(TEST_JOURNAL_RECORD_COUNT_THREE * TURN_RECORD_SIZE),
        static_cast<int>(getPartialJournalSize()));

    card.finalizeGame(state);

    File arch = SD.open(TEST_JOURNAL_ARCHIVE_PATH, FILE_READ);
    TEST_ASSERT_TRUE(arch);
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(TEST_JOURNAL_RECORD_COUNT_THREE * TURN_RECORD_SIZE),
        static_cast<int>(arch.size()));

    uint64_t readRecs[TEST_JOURNAL_RECORD_COUNT_THREE] = {0ULL, 0ULL, 0ULL};
    for (int i = 0; i < TEST_JOURNAL_RECORD_COUNT_THREE; i++) {
        size_t n = arch.read((uint8_t*)&readRecs[i], TURN_RECORD_SIZE);
        TEST_ASSERT_EQUAL_INT(static_cast<int>(TURN_RECORD_SIZE), static_cast<int>(n));
        TEST_ASSERT_TRUE((readRecs[i] & TEST_JOURNAL_RESERVED_FLAGS_MASK) == TEST_JOURNAL_EXPECTED_ZERO);
        TEST_ASSERT_TRUE((readRecs[i] & TEST_JOURNAL_RESERVED_UPPER_MASK) == TEST_JOURNAL_EXPECTED_ZERO);
    }
    arch.close();

    TEST_ASSERT_TRUE(readRecs[0] == bankedRec);
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_LOST_RISK_ZERO, TurnRecord::unpackLostAtRisk(readRecs[0]));

    TEST_ASSERT_TRUE(readRecs[1] == farkleRec);
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_LOST_RISK_FARKLE, TurnRecord::unpackLostAtRisk(readRecs[1]));
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_PLAYER_BOB, TurnRecord::unpackPlayerIndex(readRecs[1]));
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_FARKLES_ONE, TurnRecord::unpackFarkleCount(readRecs[1]));

    TEST_ASSERT_TRUE(readRecs[2] == maxRiskRec);
    TEST_ASSERT_EQUAL_INT(TURN_RECORD_LOST_RISK_MAX, TurnRecord::unpackLostAtRisk(readRecs[2]));
    TEST_ASSERT_TRUE(TurnRecord::unpackFinalRound(readRecs[2]));
    TEST_ASSERT_TRUE(TurnRecord::unpackPenalty(readRecs[2]));
}

// Edge case: 8-byte undoLastTurn() across single-turn and multi-turn multi-player histories must
// shrink journal.bin by exactly 8 bytes per undo, restore the target player's prior score and
// farkle count (or 0 when undoing their first turn), and fail gracefully on an empty journal.
void test_MemoryCard_UndoLastTurn_SingleAndMultiPlayer() {
    setupActiveTestGame();

    // Empty journal undo must fail cleanly without underflow.
    MemoryCard::UndoResult emptyRes = card.undoLastTurn();
    TEST_ASSERT_FALSE(emptyRes.success);

    // Single-turn undo restores 0 score and 0 farkles and leaves a 0-byte journal.
    card.appendTurnRecord(TurnRecord::pack(
        TEST_JOURNAL_SCORE_ALICE_T1, TEST_JOURNAL_PLAYER_ALICE,
        TEST_JOURNAL_FARKLES_ONE, false, false, TEST_JOURNAL_LOST_RISK_FARKLE));
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(TEST_JOURNAL_RECORD_COUNT_ONE * TURN_RECORD_SIZE),
        static_cast<int>(getPartialJournalSize()));

    MemoryCard::UndoResult singleRes = card.undoLastTurn();
    TEST_ASSERT_TRUE(singleRes.success);
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_PLAYER_ALICE, singleRes.playerIndex);
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_EXPECTED_EMPTY, singleRes.previousScore);
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_FARKLES_NONE, singleRes.previousFarkleCount);
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_EXPECTED_EMPTY, static_cast<int>(getPartialJournalSize()));

    // Multi-turn multi-player undo: Alice(T1), Bob(T1), Alice(T2).
    card.appendTurnRecord(TurnRecord::pack(
        TEST_JOURNAL_SCORE_ALICE_T1, TEST_JOURNAL_PLAYER_ALICE,
        TEST_JOURNAL_FARKLES_TWO, false, false, TEST_JOURNAL_LOST_RISK_FARKLE));
    card.appendTurnRecord(TurnRecord::pack(
        TEST_JOURNAL_SCORE_BOB_T1, TEST_JOURNAL_PLAYER_BOB,
        TEST_JOURNAL_FARKLES_ONE, false, false, TEST_JOURNAL_LOST_RISK_ZERO));
    card.appendTurnRecord(TurnRecord::pack(
        TEST_JOURNAL_SCORE_ALICE_T2, TEST_JOURNAL_PLAYER_ALICE,
        TEST_JOURNAL_FARKLES_NONE, false, false, TEST_JOURNAL_LOST_RISK_ZERO));

    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(TEST_JOURNAL_RECORD_COUNT_THREE * TURN_RECORD_SIZE),
        static_cast<int>(getPartialJournalSize()));

    MemoryCard::UndoResult undoAliceT2 = card.undoLastTurn();
    TEST_ASSERT_TRUE(undoAliceT2.success);
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_PLAYER_ALICE, undoAliceT2.playerIndex);
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_SCORE_ALICE_T1, undoAliceT2.previousScore);
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_FARKLES_TWO, undoAliceT2.previousFarkleCount);
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(TEST_JOURNAL_RECORD_COUNT_TWO * TURN_RECORD_SIZE),
        static_cast<int>(getPartialJournalSize()));

    MemoryCard::UndoResult undoBobT1 = card.undoLastTurn();
    TEST_ASSERT_TRUE(undoBobT1.success);
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_PLAYER_BOB, undoBobT1.playerIndex);
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_EXPECTED_EMPTY, undoBobT1.previousScore);
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_FARKLES_NONE, undoBobT1.previousFarkleCount);
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(TEST_JOURNAL_RECORD_COUNT_ONE * TURN_RECORD_SIZE),
        static_cast<int>(getPartialJournalSize()));
}

// Edge case: power loss mid-write leaves trailing partial bytes (2 * 8 + 5 = 21 bytes).
// Boot recovery, replayGameJournal(), and undoLastTurn() must truncate to the 2 complete
// 8-byte records (16 bytes), leave no temp file, and cleanly replay and undo the intact history.
void test_MemoryCard_SanitizeTornWrite_TruncatesToCompleteRecords() {
    setupActiveTestGame();

    File fjnl = SD.open(TEST_JOURNAL_PATH, FILE_WRITE);
    uint64_t rec1 = TurnRecord::pack(
        TEST_JOURNAL_SCORE_ALICE_T1, TEST_JOURNAL_PLAYER_ALICE,
        TEST_JOURNAL_FARKLES_NONE, false, false, TEST_JOURNAL_LOST_RISK_ZERO);
    uint64_t rec2 = TurnRecord::pack(
        TEST_JOURNAL_SCORE_BOB_T1, TEST_JOURNAL_PLAYER_BOB,
        TEST_JOURNAL_FARKLES_ONE, false, false, TEST_JOURNAL_LOST_RISK_FARKLE);
    fjnl.write((const uint8_t*)&rec1, TURN_RECORD_SIZE);
    fjnl.write((const uint8_t*)&rec2, TURN_RECORD_SIZE);
    uint8_t tornTail[TEST_JOURNAL_TORN_TAIL_BYTES];
    for (int i = 0; i < TEST_JOURNAL_TORN_TAIL_BYTES; i++) {
        tornTail[i] = TEST_JOURNAL_TORN_BYTE_FILL;
    }
    fjnl.write(tornTail, TEST_JOURNAL_TORN_TAIL_BYTES);
    fjnl.close();

    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(TEST_JOURNAL_RECORD_COUNT_TWO * TURN_RECORD_SIZE + TEST_JOURNAL_TORN_TAIL_BYTES),
        static_cast<int>(getPartialJournalSize()));

    // Boot recovery via hasActiveGame() sanitizes the torn tail down to 16 complete bytes.
    TEST_ASSERT_TRUE(card.hasActiveGame());
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(TEST_JOURNAL_RECORD_COUNT_TWO * TURN_RECORD_SIZE),
        static_cast<int>(getPartialJournalSize()));
    TEST_ASSERT_FALSE(SD.exists(TEST_JOURNAL_TMP_PATH));

    // Replay yields both intact records.
    GameState state;
    state.players.push_back(Player("Alice", TEST_JOURNAL_PLAYER_HUE_DEFAULT));
    state.players.push_back(Player("Bob", TEST_JOURNAL_PLAYER_HUE_DEFAULT));
    TEST_ASSERT_TRUE(card.replayGameJournal(state));
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_SCORE_ALICE_T1, state.players[TEST_JOURNAL_PLAYER_ALICE].score);
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_SCORE_BOB_T1, state.players[TEST_JOURNAL_PLAYER_BOB].score);
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_FARKLES_ONE, state.players[TEST_JOURNAL_PLAYER_BOB].farkle_count);
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_PLAYER_ALICE, state.currentPlayerIndex);

    // Append another torn tail and verify undoLastTurn() sanitizes then removes Bob's record (16 -> 8).
    File fjnlTorn = SD.open(TEST_JOURNAL_PATH, FILE_WRITE);
    fjnlTorn.write(tornTail, TEST_JOURNAL_TORN_TAIL_BYTES);
    fjnlTorn.close();

    MemoryCard::UndoResult undoRes = card.undoLastTurn();
    TEST_ASSERT_TRUE(undoRes.success);
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_PLAYER_BOB, undoRes.playerIndex);
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_EXPECTED_EMPTY, undoRes.previousScore);
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(TEST_JOURNAL_RECORD_COUNT_ONE * TURN_RECORD_SIZE),
        static_cast<int>(getPartialJournalSize()));
    TEST_ASSERT_FALSE(SD.exists(TEST_JOURNAL_TMP_PATH));
}

// Edge case: a journal shorter than one 8-byte record (5 torn bytes) must truncate cleanly
// to 0 bytes with no temp file leftover, replay as a fresh game, and return false from undoLastTurn().
void test_MemoryCard_SanitizeTornWrite_ShorterThanOneRecord() {
    setupActiveTestGame();

    File fjnl = SD.open(TEST_JOURNAL_PATH, FILE_WRITE);
    uint8_t tornTail[TEST_JOURNAL_TORN_TAIL_BYTES];
    for (int i = 0; i < TEST_JOURNAL_TORN_TAIL_BYTES; i++) {
        tornTail[i] = TEST_JOURNAL_TORN_BYTE_FILL;
    }
    fjnl.write(tornTail, TEST_JOURNAL_TORN_TAIL_BYTES);
    fjnl.close();

    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_TORN_TAIL_BYTES, static_cast<int>(getPartialJournalSize()));

    GameState state;
    state.players.push_back(Player("Alice", TEST_JOURNAL_PLAYER_HUE_DEFAULT));
    state.players.push_back(Player("Bob", TEST_JOURNAL_PLAYER_HUE_DEFAULT));
    TEST_ASSERT_TRUE(card.replayGameJournal(state));
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_EXPECTED_EMPTY, static_cast<int>(getPartialJournalSize()));
    TEST_ASSERT_FALSE(SD.exists(TEST_JOURNAL_TMP_PATH));
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_EXPECTED_EMPTY, state.players[TEST_JOURNAL_PLAYER_ALICE].score);
    TEST_ASSERT_EQUAL_INT(TEST_JOURNAL_PLAYER_ALICE, state.currentPlayerIndex);

    MemoryCard::UndoResult undoRes = card.undoLastTurn();
    TEST_ASSERT_FALSE(undoRes.success);
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_MemoryCard_AutoPopulatesMissingFile);
    RUN_TEST(test_MemoryCard_SelectionNavigation);
    RUN_TEST(test_MemoryCard_ReserveAndFinalize);
    RUN_TEST(test_MemoryCard_HasActiveGame);
    RUN_TEST(test_MemoryCard_LoadGameMetadata);
    RUN_TEST(test_MemoryCard_ReplayGameJournal);
    RUN_TEST(test_MemoryCard_ReplayGameJournal_RestoresLastRound);
    RUN_TEST(test_MemoryCard_ClearActiveGame);
    RUN_TEST(test_MemoryCard_WriteMetadata_SetsCompletedFalse);
    RUN_TEST(test_MemoryCard_FinalizeGame_UnifiedFormat);
    RUN_TEST(test_MemoryCard_LoadSettings_MissingCreatesDefaults);
    RUN_TEST(test_MemoryCard_SaveAndLoadSettings_RoundTrip);
    RUN_TEST(test_MemoryCard_LoadSettings_CorruptOrOutOfRange);
    RUN_TEST(test_MemoryCard_UnreservePlayer);
    RUN_TEST(test_MemoryCard_LostAtRisk_FinalizeRoundTrip);
    RUN_TEST(test_MemoryCard_UndoLastTurn_SingleAndMultiPlayer);
    RUN_TEST(test_MemoryCard_SanitizeTornWrite_TruncatesToCompleteRecords);
    RUN_TEST(test_MemoryCard_SanitizeTornWrite_ShorterThanOneRecord);
    return UNITY_END();
}
