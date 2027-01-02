#include <unity.h>
#include <ArduinoJson.h>
#include <SD.h>
#include <stdio.h>
#include <string.h>
#include "GameReportEncoder.h"
#include "MemoryCard.h"

// Checksum standard test vectors
#define CHECK_VECTOR_ASCII "123456789"
#define CHECK_VECTOR_LEN 9
#define EXPECTED_CRC8_CHECK_VECTOR 0xF4
#define EXPECTED_CRC8_EMPTY 0x00
#define EXPECTED_CRC16_CHECK_VECTOR 0x29B1
#define EXPECTED_CRC16_EMPTY 0xFFFF

// RFC 4648 Section 10 unpadded Base32 test vectors
#define B32_BUF_CAP 64
#define B32_TINY_CAP 2
#define B32_IN_EMPTY ""
#define B32_OUT_EMPTY ""
#define B32_IN_1 "f"
#define B32_OUT_1 "MY"
#define B32_IN_2 "fo"
#define B32_OUT_2 "MZXQ"
#define B32_IN_3 "foo"
#define B32_OUT_3 "MZXW6"
#define B32_IN_4 "foob"
#define B32_OUT_4 "MZXW6YQ"
#define B32_IN_5 "fooba"
#define B32_OUT_5 "MZXW6YTB"
#define B32_IN_6 "foobar"
#define B32_OUT_6 "MZXW6YTBOI"
#define B32_LEN_EMPTY 0
#define B32_LEN_1 1
#define B32_LEN_2 2
#define B32_LEN_3 3
#define B32_LEN_4 4
#define B32_LEN_5 5
#define B32_LEN_6 6

// Wire format constants
#define TEST_WIRE_VERSION 0x01
#define TEST_WIRE_FLAGS 0x01
#define TEST_TARGET_SCORE_10K 10000
#define TEST_TARGET_UNITS_10K 10
#define TEST_TARGET_SCORE_BELOW_MIN 500
#define TEST_TARGET_UNITS_MIN 1
#define TEST_TARGET_SCORE_ABOVE_MAX 300000
#define TEST_TARGET_UNITS_MAX 255
#define TEST_HUE_PRIMARY 0xA410
#define TEST_HUE_PRIMARY_HI 0xA4
#define TEST_HUE_PRIMARY_LO 0x10
#define TEST_HUE_SECONDARY 0x2F00
#define TEST_HUE_DEFAULT 0
#define TEST_PLAYER_COUNT_1 1
#define TEST_PLAYER_COUNT_2 2
#define TEST_PLAYER_COUNT_3 3
#define TEST_PLAYER_INDEX_0 0
#define TEST_PLAYER_INDEX_1 1
#define TEST_PLAYER_INDEX_INVALID 5
#define TEST_NAME_ALICE "Alice"
#define TEST_NAME_ALICE_LEN 5
#define TEST_NAME_BOB "Bob"
#define TEST_NAME_BOB_LEN 3
#define TEST_NAME_UTF8_CAFE "Caf\xC3\xA9"
#define TEST_NAME_UTF8_CAFE_LEN 5
#define TEST_NAME_EMPTY ""

// Header offsets for 2-player Alice + Bob fixture:
// [ver, flags, target, count, hueHi, hueLo, 5, 'A','l','i','c','e', 3, 'B','o','b', tcHi, tcLo] = 18 bytes
#define ALICE_BOB_HEADER_LEN 18
#define OFFSET_VERSION 0
#define OFFSET_FLAGS 1
#define OFFSET_TARGET_UNITS 2
#define OFFSET_PLAYER_COUNT 3
#define OFFSET_HUE_HI 4
#define OFFSET_HUE_LO 5
#define OFFSET_ALICE_LEN 6
#define OFFSET_ALICE_NAME 7
#define OFFSET_BOB_LEN 12
#define OFFSET_BOB_NAME 13
#define OFFSET_TURN_COUNT_HI 16
#define OFFSET_TURN_COUNT_LO 17

// Single-player "Bob" header: 6 + (1+3) + 2 = 12 bytes
#define SINGLE_BOB_HEADER_LEN 12
// Single-player UTF-8 "Café" header: 6 + (1+5) + 2 = 14 bytes
#define SINGLE_UTF8_HEADER_LEN 14

// Prefix class boundary turn values (multiples of 50)
#define SCORE_ZERO 0
#define SCORE_DELTA_SUB_50 25
#define SCORE_50 50
#define SCORE_1550 1550
#define SCORE_1600 1600
#define SCORE_7950 7950
#define SCORE_8000 8000
#define SCORE_212750 212750
#define LOST_ZERO 0
#define LOST_50 50
#define LOST_1550 1550
#define LOST_1600 1600
#define LOST_52750 52750
#define LOST_OVER_MAX 65535
#define FARKLE_COUNT_0 0
#define FARKLE_COUNT_1 1
#define FARKLE_COUNT_2 2
#define NO_RECORDS 0
#define ONE_RECORD 1
#define FOUR_RECORDS 4
#define INSTANT_FARKLE_4_BYTES 1
#define BOUNDARY_RECORD_COUNT 11
#define BOUNDARY_STREAM_TOTAL_BITS 108
#define BOUNDARY_STREAM_BYTES ((BOUNDARY_STREAM_TOTAL_BITS + 7) / 8)
#define BOUNDARY_TAIL_ZERO_MASK 0x0F

// Expected bit codes for prefix boundary check
#define CODE_INSTANT_FARKLE 0x00U
#define BITS_INSTANT_FARKLE 2
#define CODE_GREEDY_U1 0x40U       // 010_00000
#define CODE_GREEDY_U31 0x5EU      // 010_11110
#define BITS_GREEDY 8
#define CODE_MEGA_U32 0x0C00U      // 011_0000000000
#define CODE_MEGA_U1055 0x0FFFU    // 011_1111111111
#define BITS_MEGA 13
#define CODE_STD_BANK_U1 0x40U     // 10_00000
#define CODE_STD_BANK_U31 0x5EU    // 10_11110
#define BITS_STD_BANK 7
#define CODE_BIG_BANK_U32 0x0300U  // 110_0000000
#define CODE_BIG_BANK_U159 0x037FU // 110_1111111
#define BITS_BIG_BANK 10
#define CODE_MONSTER_U160 0x7000U  // 111_000000000000
#define CODE_MONSTER_U4255 0x7FFFU // 111_111111111111
#define BITS_MONSTER 15

// End-to-end deterministic vector game constants
#define E2E_TURN_COUNT 6
#define E2E_SCORE_ALICE_T1 650
#define E2E_SCORE_ALICE_T3 2250
#define E2E_LOST_BOB_T2 350
#define E2E_LOST_BOB_T4 2000
#define E2E_SCORE_BOB_PENALTY 0
#define E2E_TURN_BYTES 7
#define E2E_PAYLOAD_LEN (ALICE_BOB_HEADER_LEN + E2E_TURN_BYTES + 1)
#define E2E_SUFFIX_CAP 128
#define E2E_CODE_ALICE_T1 0x4CU       // 10_01100 (+650, u=13)
#define E2E_CODE_BOB_T2 0x46U         // 010_00110 (F lost 350, u=7)
#define E2E_CODE_ALICE_T3 0x0300U     // 110_0000000 (+1600, u=32)
#define E2E_CODE_BOB_T4 0x0C08U       // 011_0000001000 (F lost 2000, u=40)
#define E2E_CODE_INSTANT_F 0x00U      // 00 (F lost 0)
#define E2E_SINGLE_PREFIX "G1:"
#define E2E_SINGLE_PREFIX_LEN 3
#define E2E_EXPECTED_TURN_BITS 42
#define E2E_EXPECTED_HEX "01010A02A41005416C69636503426F620006988D8030200070"
#define E2E_EXPECTED_SUFFIX "G1:AEAQUAVECACUC3DJMNSQGQTPMIAANGENQAYCAADQ"
#define E2E_EXPECTED_CRC16 0xC794

// QR matrix verification constants
#define QR_SIZE_MIN 21
#define QR_VERSION_BASE_MODULES 17
#define QR_MODULES_PER_VERSION 4
#define QR_SIZE_MAX_V14 (QR_MAX_VERSION * QR_MODULES_PER_VERSION + QR_VERSION_BASE_MODULES)
#define QR_FINDER_DIM 7
#define QR_SINGLE_PAGE 1
#define QR_MIN_MULTI_PAGES 2
#define QR_PAGE_FIRST 0
#define QR_OUT_OF_RANGE_PAGE 99

// Multi-page stress test (8 players, long game exceeding V14 ECC-L capacity)
#define MULTI_PLAYER_COUNT 8
#define MULTI_TURN_COUNT 340
#define MULTI_TARGET_SCORE 50000
#define MULTI_HUE_STEP 8192
#define MULTI_LOSS_BASE 1650
#define MULTI_LOSS_STEP 50
#define MULTI_LOSS_MOD 20
#define MULTI_GAIN_BASE 1600
#define MULTI_GAIN_STEP 50
#define MULTI_GAIN_MOD 10
#define MULTI_SUFFIX_CAP 768
#define MULTI_HEADER_PREFIX_CAP 24

// Archive SD round-trip constants
#define ARCHIVE_TEST_GAME_ID 42UL
#define ARCHIVE_MISSING_GAME_ID 999UL
#define ARCHIVE_TEST_DIR "/archive/00000042"
#define ARCHIVE_TEST_META "/archive/00000042/meta.jsn"
#define ARCHIVE_TEST_JOURNAL "/archive/00000042/journal.bin"
#define ARCHIVE_TURN_COUNT 4
#define ARCHIVE_ALICE_T1 500
#define ARCHIVE_BOB_T2_LOST 250
#define ARCHIVE_ALICE_T3_SCORE 2100
#define ARCHIVE_BOB_T4_LOST 1600
#define ARCHIVE_JSON_BUF_CAP 256

static GameReportEncoder encoder;

void setUp() {
    SD._clearMockSD();
    SD._setBeginResult(true);
    encoder.reset();
}

void tearDown() {
    SD._clearMockSD();
}

static void initPlayer(ReportPlayerMeta& p, const char* name, uint16_t hue) {
    strncpy(p.name, name, QR_REPORT_MAX_NAME_LEN);
    p.name[QR_REPORT_MAX_NAME_LEN] = '\0';
    p.hue = hue;
}

static bool getPackedBit(const uint8_t* packedBits, int modules, int x, int y) {
    int bitIdx = y * modules + x;
    return ((packedBits[bitIdx >> 3] >> (bitIdx & 7)) & 1) != 0;
}

static void assertFinderPatternAt(const uint8_t* packedBits, int modules, int originX, int originY) {
    for (int dy = 0; dy < QR_FINDER_DIM; dy++) {
        for (int dx = 0; dx < QR_FINDER_DIM; dx++) {
            bool onOuter = (dx == 0 || dx == QR_FINDER_DIM - 1 || dy == 0 || dy == QR_FINDER_DIM - 1);
            bool onInner = (dx >= 2 && dx <= 4 && dy >= 2 && dy <= 4);
            bool expectedDark = onOuter || onInner;
            bool actualDark = getPackedBit(packedBits, modules, originX + dx, originY + dy);
            TEST_ASSERT_EQUAL(expectedDark, actualDark);
        }
    }
}

static void appendBitsMsb(uint8_t* out, size_t& bitPos, uint32_t value, uint8_t numBits) {
    for (int i = (int)numBits - 1; i >= 0; i--) {
        uint8_t bit = (uint8_t)((value >> i) & 1U);
        size_t byteIdx = bitPos >> 3;
        uint8_t bitOffset = (uint8_t)(7U - (bitPos & 7U));
        if (bit != 0) {
            out[byteIdx] |= (uint8_t)(1U << bitOffset);
        }
        bitPos++;
    }
}

static uint32_t readBitsMsb(const uint8_t* data, size_t startBit, uint8_t numBits) {
    uint32_t result = 0;
    for (uint8_t i = 0; i < numBits; i++) {
        size_t bitIdx = startBit + i;
        uint8_t bit = (uint8_t)((data[bitIdx >> 3] >> (7U - (bitIdx & 7U))) & 1U);
        result = (result << 1) | bit;
    }
    return result;
}

// Edge case: verifies CRC-8/SMBUS polynomial/init on standard check vector, empty input, and null pointer.
void test_GameReportEncoder_Crc8Smbus_StandardAndEmpty() {
    uint8_t check = GameReportEncoder::computeCrc8Smbus((const uint8_t*)CHECK_VECTOR_ASCII, CHECK_VECTOR_LEN);
    TEST_ASSERT_EQUAL_HEX8(EXPECTED_CRC8_CHECK_VECTOR, check);
    TEST_ASSERT_EQUAL_HEX8(EXPECTED_CRC8_EMPTY, GameReportEncoder::computeCrc8Smbus((const uint8_t*)"", B32_LEN_EMPTY));
    TEST_ASSERT_EQUAL_HEX8(EXPECTED_CRC8_EMPTY, GameReportEncoder::computeCrc8Smbus(nullptr, CHECK_VECTOR_LEN));
}

// Edge case: verifies CRC-16/CCITT-FALSE polynomial/init on standard check vector, empty input, and null pointer.
void test_GameReportEncoder_Crc16Ccitt_StandardAndEmpty() {
    uint16_t check = GameReportEncoder::computeCrc16Ccitt((const uint8_t*)CHECK_VECTOR_ASCII, CHECK_VECTOR_LEN);
    TEST_ASSERT_EQUAL_HEX16(EXPECTED_CRC16_CHECK_VECTOR, check);
    TEST_ASSERT_EQUAL_HEX16(EXPECTED_CRC16_EMPTY, GameReportEncoder::computeCrc16Ccitt((const uint8_t*)"", B32_LEN_EMPTY));
    TEST_ASSERT_EQUAL_HEX16(EXPECTED_CRC16_EMPTY, GameReportEncoder::computeCrc16Ccitt(nullptr, CHECK_VECTOR_LEN));
}

// Edge case: verifies unpadded RFC 4648 uppercase Base32 across all modulo-5 lengths and rejects undersized buffers.
void test_GameReportEncoder_EncodeBase32_Rfc4648Vectors() {
    char out[B32_BUF_CAP];
    TEST_ASSERT_EQUAL_UINT(strlen(B32_OUT_EMPTY), GameReportEncoder::encodeBase32((const uint8_t*)B32_IN_EMPTY, B32_LEN_EMPTY, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING(B32_OUT_EMPTY, out);

    TEST_ASSERT_EQUAL_UINT(strlen(B32_OUT_1), GameReportEncoder::encodeBase32((const uint8_t*)B32_IN_1, B32_LEN_1, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING(B32_OUT_1, out);

    TEST_ASSERT_EQUAL_UINT(strlen(B32_OUT_2), GameReportEncoder::encodeBase32((const uint8_t*)B32_IN_2, B32_LEN_2, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING(B32_OUT_2, out);

    TEST_ASSERT_EQUAL_UINT(strlen(B32_OUT_3), GameReportEncoder::encodeBase32((const uint8_t*)B32_IN_3, B32_LEN_3, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING(B32_OUT_3, out);

    TEST_ASSERT_EQUAL_UINT(strlen(B32_OUT_4), GameReportEncoder::encodeBase32((const uint8_t*)B32_IN_4, B32_LEN_4, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING(B32_OUT_4, out);

    TEST_ASSERT_EQUAL_UINT(strlen(B32_OUT_5), GameReportEncoder::encodeBase32((const uint8_t*)B32_IN_5, B32_LEN_5, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING(B32_OUT_5, out);

    TEST_ASSERT_EQUAL_UINT(strlen(B32_OUT_6), GameReportEncoder::encodeBase32((const uint8_t*)B32_IN_6, B32_LEN_6, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING(B32_OUT_6, out);

    char tiny[B32_TINY_CAP];
    TEST_ASSERT_EQUAL_UINT(B32_LEN_EMPTY, GameReportEncoder::encodeBase32((const uint8_t*)B32_IN_6, B32_LEN_6, tiny, sizeof(tiny)));
    TEST_ASSERT_EQUAL_STRING(B32_OUT_EMPTY, tiny);
}

// Edge case: verifies exact byte layout of v1 header including big-endian hue/turnCount, UTF-8 names, and target clamping.
void test_GameReportEncoder_HeaderLayout_BigEndianAndUtf8Names() {
    ReportGameMeta meta;
    meta.targetScore = TEST_TARGET_SCORE_10K;
    meta.playerCount = TEST_PLAYER_COUNT_2;
    initPlayer(meta.players[TEST_PLAYER_INDEX_0], TEST_NAME_ALICE, TEST_HUE_PRIMARY);
    initPlayer(meta.players[TEST_PLAYER_INDEX_1], TEST_NAME_BOB, TEST_HUE_SECONDARY);

    TEST_ASSERT_TRUE(encoder.encodeFromBuffers(meta, nullptr, NO_RECORDS));
    const uint8_t* p = encoder.getPayload();
    TEST_ASSERT_EQUAL_UINT(ALICE_BOB_HEADER_LEN + 1, encoder.getPayloadLength());
    TEST_ASSERT_EQUAL_HEX8(TEST_WIRE_VERSION, p[OFFSET_VERSION]);
    TEST_ASSERT_EQUAL_HEX8(TEST_WIRE_FLAGS, p[OFFSET_FLAGS]);
    TEST_ASSERT_EQUAL_UINT8(TEST_TARGET_UNITS_10K, p[OFFSET_TARGET_UNITS]);
    TEST_ASSERT_EQUAL_UINT8(TEST_PLAYER_COUNT_2, p[OFFSET_PLAYER_COUNT]);
    TEST_ASSERT_EQUAL_HEX8(TEST_HUE_PRIMARY_HI, p[OFFSET_HUE_HI]);
    TEST_ASSERT_EQUAL_HEX8(TEST_HUE_PRIMARY_LO, p[OFFSET_HUE_LO]);
    TEST_ASSERT_EQUAL_UINT8(TEST_NAME_ALICE_LEN, p[OFFSET_ALICE_LEN]);
    TEST_ASSERT_EQUAL_MEMORY(TEST_NAME_ALICE, p + OFFSET_ALICE_NAME, TEST_NAME_ALICE_LEN);
    TEST_ASSERT_EQUAL_UINT8(TEST_NAME_BOB_LEN, p[OFFSET_BOB_LEN]);
    TEST_ASSERT_EQUAL_MEMORY(TEST_NAME_BOB, p + OFFSET_BOB_NAME, TEST_NAME_BOB_LEN);
    TEST_ASSERT_EQUAL_UINT8(NO_RECORDS, p[OFFSET_TURN_COUNT_HI]);
    TEST_ASSERT_EQUAL_UINT8(NO_RECORDS, p[OFFSET_TURN_COUNT_LO]);
    TEST_ASSERT_EQUAL_HEX8(GameReportEncoder::computeCrc8Smbus(p, ALICE_BOB_HEADER_LEN), p[ALICE_BOB_HEADER_LEN]);

    // Verify multi-byte UTF-8 name length is encoded in bytes and targetScore clamps to [1, 255].
    ReportGameMeta utfMeta;
    utfMeta.targetScore = TEST_TARGET_SCORE_BELOW_MIN;
    utfMeta.playerCount = TEST_PLAYER_COUNT_1;
    initPlayer(utfMeta.players[TEST_PLAYER_INDEX_0], TEST_NAME_UTF8_CAFE, TEST_HUE_DEFAULT);
    TEST_ASSERT_TRUE(encoder.encodeFromBuffers(utfMeta, nullptr, NO_RECORDS));
    TEST_ASSERT_EQUAL_UINT(SINGLE_UTF8_HEADER_LEN + 1, encoder.getPayloadLength());
    TEST_ASSERT_EQUAL_UINT8(TEST_TARGET_UNITS_MIN, encoder.getPayload()[OFFSET_TARGET_UNITS]);
    TEST_ASSERT_EQUAL_UINT8(TEST_NAME_UTF8_CAFE_LEN, encoder.getPayload()[OFFSET_ALICE_LEN]);
    TEST_ASSERT_EQUAL_MEMORY(TEST_NAME_UTF8_CAFE, encoder.getPayload() + OFFSET_ALICE_NAME, TEST_NAME_UTF8_CAFE_LEN);

    utfMeta.targetScore = TEST_TARGET_SCORE_ABOVE_MAX;
    TEST_ASSERT_TRUE(encoder.encodeFromBuffers(utfMeta, nullptr, NO_RECORDS));
    TEST_ASSERT_EQUAL_UINT8(TEST_TARGET_UNITS_MAX, encoder.getPayload()[OFFSET_TARGET_UNITS]);
}

// Edge case: exercises every bit-packed prefix class (00, 010, 011, 10, 110, 111) at exact min/max boundaries and partial-byte zero padding.
void test_GameReportEncoder_AllSixPrefixClassesAndBoundaries() {
    ReportGameMeta meta;
    meta.targetScore = TEST_TARGET_SCORE_10K;
    meta.playerCount = TEST_PLAYER_COUNT_1;
    initPlayer(meta.players[TEST_PLAYER_INDEX_0], TEST_NAME_BOB, TEST_HUE_DEFAULT);

    int s1 = SCORE_50;
    int s2 = s1 + SCORE_1550;
    int s3 = s2 + SCORE_1600;
    int s4 = s3 + SCORE_7950;
    int s5 = s4 + SCORE_8000;
    int s6 = s5 + SCORE_212750;

    uint64_t records[BOUNDARY_RECORD_COUNT] = {
        TurnRecord::pack(SCORE_ZERO, TEST_PLAYER_INDEX_0, FARKLE_COUNT_1, false, false, LOST_ZERO),     // 00 (2b)
        TurnRecord::pack(SCORE_ZERO, TEST_PLAYER_INDEX_0, FARKLE_COUNT_1, false, false, LOST_50),       // 010 u=1 (8b)
        TurnRecord::pack(SCORE_ZERO, TEST_PLAYER_INDEX_0, FARKLE_COUNT_1, false, false, LOST_1550),     // 010 u=31 (8b)
        TurnRecord::pack(SCORE_ZERO, TEST_PLAYER_INDEX_0, FARKLE_COUNT_1, false, false, LOST_1600),     // 011 u=32 (13b)
        TurnRecord::pack(SCORE_ZERO, TEST_PLAYER_INDEX_0, FARKLE_COUNT_1, false, false, LOST_52750),    // 011 u=1055 (13b)
        TurnRecord::pack(s1, TEST_PLAYER_INDEX_0, FARKLE_COUNT_0, false, false, LOST_ZERO),             // 10 u=1 (7b)
        TurnRecord::pack(s2, TEST_PLAYER_INDEX_0, FARKLE_COUNT_0, false, false, LOST_ZERO),             // 10 u=31 (7b)
        TurnRecord::pack(s3, TEST_PLAYER_INDEX_0, FARKLE_COUNT_0, false, false, LOST_ZERO),             // 110 u=32 (10b)
        TurnRecord::pack(s4, TEST_PLAYER_INDEX_0, FARKLE_COUNT_0, false, false, LOST_ZERO),             // 110 u=159 (10b)
        TurnRecord::pack(s5, TEST_PLAYER_INDEX_0, FARKLE_COUNT_0, false, false, LOST_ZERO),             // 111 u=160 (15b)
        TurnRecord::pack(s6, TEST_PLAYER_INDEX_0, FARKLE_COUNT_0, false, false, LOST_ZERO)              // 111 u=4255 (15b)
    };

    TEST_ASSERT_TRUE(encoder.encodeFromBuffers(meta, records, BOUNDARY_RECORD_COUNT));
    TEST_ASSERT_EQUAL_UINT(SINGLE_BOB_HEADER_LEN + BOUNDARY_STREAM_BYTES + 1, encoder.getPayloadLength());

    const uint8_t* stream = encoder.getPayload() + SINGLE_BOB_HEADER_LEN;
    uint8_t expected[BOUNDARY_STREAM_BYTES];
    memset(expected, 0, sizeof(expected));
    size_t bp = 0;
    appendBitsMsb(expected, bp, CODE_INSTANT_FARKLE, BITS_INSTANT_FARKLE);
    appendBitsMsb(expected, bp, CODE_GREEDY_U1, BITS_GREEDY);
    appendBitsMsb(expected, bp, CODE_GREEDY_U31, BITS_GREEDY);
    appendBitsMsb(expected, bp, CODE_MEGA_U32, BITS_MEGA);
    appendBitsMsb(expected, bp, CODE_MEGA_U1055, BITS_MEGA);
    appendBitsMsb(expected, bp, CODE_STD_BANK_U1, BITS_STD_BANK);
    appendBitsMsb(expected, bp, CODE_STD_BANK_U31, BITS_STD_BANK);
    appendBitsMsb(expected, bp, CODE_BIG_BANK_U32, BITS_BIG_BANK);
    appendBitsMsb(expected, bp, CODE_BIG_BANK_U159, BITS_BIG_BANK);
    appendBitsMsb(expected, bp, CODE_MONSTER_U160, BITS_MONSTER);
    appendBitsMsb(expected, bp, CODE_MONSTER_U4255, BITS_MONSTER);
    TEST_ASSERT_EQUAL_UINT(BOUNDARY_STREAM_TOTAL_BITS, bp);
    TEST_ASSERT_EQUAL_MEMORY(expected, stream, BOUNDARY_STREAM_BYTES);
    // Remaining 5 padding bits in the final byte must be strictly zero.
    TEST_ASSERT_EQUAL_HEX8(0x00, stream[BOUNDARY_STREAM_BYTES - 1] & BOUNDARY_TAIL_ZERO_MASK);
}

// Edge case: when turn stream ends on an exact byte boundary (8 bits), no extra zero padding byte is appended.
void test_GameReportEncoder_ByteAlignedTurnStream_NoExtraPaddingByte() {
    ReportGameMeta meta;
    meta.targetScore = TEST_TARGET_SCORE_10K;
    meta.playerCount = TEST_PLAYER_COUNT_1;
    initPlayer(meta.players[TEST_PLAYER_INDEX_0], TEST_NAME_BOB, TEST_HUE_DEFAULT);

    uint64_t records[FOUR_RECORDS] = {
        TurnRecord::pack(SCORE_ZERO, TEST_PLAYER_INDEX_0, FARKLE_COUNT_1, false, false, LOST_ZERO),
        TurnRecord::pack(SCORE_ZERO, TEST_PLAYER_INDEX_0, FARKLE_COUNT_2, false, false, LOST_ZERO),
        TurnRecord::pack(SCORE_ZERO, TEST_PLAYER_INDEX_0, FARKLE_COUNT_0, false, true, LOST_ZERO),
        TurnRecord::pack(SCORE_ZERO, TEST_PLAYER_INDEX_0, FARKLE_COUNT_1, false, false, LOST_ZERO)
    };

    TEST_ASSERT_TRUE(encoder.encodeFromBuffers(meta, records, FOUR_RECORDS));
    TEST_ASSERT_EQUAL_UINT(SINGLE_BOB_HEADER_LEN + INSTANT_FARKLE_4_BYTES + 1, encoder.getPayloadLength());
    TEST_ASSERT_EQUAL_HEX8(0x00, encoder.getPayload()[SINGLE_BOB_HEADER_LEN]);
}

// Edge case: verifies extreme lostAtRisk values above 52,750 clamp cleanly to Mega Bust unit 1055 without corrupting encoding.
void test_GameReportEncoder_ExtremeLostAtRisk_ClampedSafely() {
    ReportGameMeta meta;
    meta.targetScore = TEST_TARGET_SCORE_10K;
    meta.playerCount = TEST_PLAYER_COUNT_1;
    initPlayer(meta.players[TEST_PLAYER_INDEX_0], TEST_NAME_BOB, TEST_HUE_DEFAULT);

    uint64_t record = TurnRecord::pack(SCORE_ZERO, TEST_PLAYER_INDEX_0, FARKLE_COUNT_1, false, false, LOST_OVER_MAX);
    TEST_ASSERT_TRUE(encoder.encodeFromBuffers(meta, &record, ONE_RECORD));
    uint32_t decoded = readBitsMsb(encoder.getPayload() + SINGLE_BOB_HEADER_LEN, 0, BITS_MEGA);
    TEST_ASSERT_EQUAL_HEX32(CODE_MEGA_U1055, decoded);
}

// Edge case: rejects invalid player counts, empty names, out-of-range playerIndex, and sub-50 banked deltas.
void test_GameReportEncoder_RejectsInvalidInputs() {
    ReportGameMeta meta;
    meta.targetScore = TEST_TARGET_SCORE_10K;
    meta.playerCount = 0;
    TEST_ASSERT_FALSE(encoder.encodeFromBuffers(meta, nullptr, NO_RECORDS));

    meta.playerCount = QR_REPORT_MAX_PLAYERS + 1;
    TEST_ASSERT_FALSE(encoder.encodeFromBuffers(meta, nullptr, NO_RECORDS));

    meta.playerCount = TEST_PLAYER_COUNT_1;
    initPlayer(meta.players[TEST_PLAYER_INDEX_0], TEST_NAME_EMPTY, TEST_HUE_DEFAULT);
    TEST_ASSERT_FALSE(encoder.encodeFromBuffers(meta, nullptr, NO_RECORDS));

    initPlayer(meta.players[TEST_PLAYER_INDEX_0], TEST_NAME_BOB, TEST_HUE_DEFAULT);
    uint64_t badPlayer = TurnRecord::pack(SCORE_50, TEST_PLAYER_INDEX_INVALID, FARKLE_COUNT_0, false, false, LOST_ZERO);
    TEST_ASSERT_FALSE(encoder.encodeFromBuffers(meta, &badPlayer, ONE_RECORD));

    uint64_t sub50Delta = TurnRecord::pack(SCORE_DELTA_SUB_50, TEST_PLAYER_INDEX_0, FARKLE_COUNT_0, false, false, LOST_ZERO);
    TEST_ASSERT_FALSE(encoder.encodeFromBuffers(meta, &sub50Delta, ONE_RECORD));
}

// Edge case: asserts and prints a concrete end-to-end hex + Base32 wire vector for cross-language parity with web/shared/.
void test_GameReportEncoder_EndToEndWireVector_HexAndBase32() {
    ReportGameMeta meta;
    meta.targetScore = TEST_TARGET_SCORE_10K;
    meta.playerCount = TEST_PLAYER_COUNT_2;
    initPlayer(meta.players[TEST_PLAYER_INDEX_0], TEST_NAME_ALICE, TEST_HUE_PRIMARY);
    initPlayer(meta.players[TEST_PLAYER_INDEX_1], TEST_NAME_BOB, TEST_HUE_SECONDARY);

    uint64_t records[E2E_TURN_COUNT] = {
        TurnRecord::pack(E2E_SCORE_ALICE_T1, TEST_PLAYER_INDEX_0, FARKLE_COUNT_0, false, false, LOST_ZERO),     // +650 (u=13) -> 10_01100 (7b)
        TurnRecord::pack(SCORE_ZERO, TEST_PLAYER_INDEX_1, FARKLE_COUNT_1, false, false, E2E_LOST_BOB_T2),       // F lost 350 (u=7) -> 010_00110 (8b)
        TurnRecord::pack(E2E_SCORE_ALICE_T3, TEST_PLAYER_INDEX_0, FARKLE_COUNT_0, false, false, LOST_ZERO),     // +1600 (u=32) -> 110_0000000 (10b)
        TurnRecord::pack(SCORE_ZERO, TEST_PLAYER_INDEX_1, FARKLE_COUNT_2, false, false, E2E_LOST_BOB_T4),       // F lost 2000 (u=40) -> 011_0000001000 (13b)
        TurnRecord::pack(E2E_SCORE_ALICE_T3, TEST_PLAYER_INDEX_0, FARKLE_COUNT_1, false, false, LOST_ZERO),     // F lost 0 -> 00 (2b)
        TurnRecord::pack(E2E_SCORE_BOB_PENALTY, TEST_PLAYER_INDEX_1, FARKLE_COUNT_0, false, true, LOST_ZERO)    // Penalty lost 0 -> 00 (2b)
    };
    // Total turn bits = 7 + 8 + 10 + 13 + 2 + 2 = 42 bits -> 6 bytes (6 zero pad bits)
    TEST_ASSERT_TRUE(encoder.encodeFromBuffers(meta, records, E2E_TURN_COUNT));

    uint8_t expectedStream[E2E_TURN_BYTES - 1];
    memset(expectedStream, 0, sizeof(expectedStream));
    size_t bp = 0;
    appendBitsMsb(expectedStream, bp, E2E_CODE_ALICE_T1, BITS_STD_BANK);
    appendBitsMsb(expectedStream, bp, E2E_CODE_BOB_T2, BITS_GREEDY);
    appendBitsMsb(expectedStream, bp, E2E_CODE_ALICE_T3, BITS_BIG_BANK);
    appendBitsMsb(expectedStream, bp, E2E_CODE_BOB_T4, BITS_MEGA);
    appendBitsMsb(expectedStream, bp, E2E_CODE_INSTANT_F, BITS_INSTANT_FARKLE);
    appendBitsMsb(expectedStream, bp, E2E_CODE_INSTANT_F, BITS_INSTANT_FARKLE);
    TEST_ASSERT_EQUAL_UINT(E2E_EXPECTED_TURN_BITS, bp);

    const uint8_t* payload = encoder.getPayload();
    size_t payloadLen = encoder.getPayloadLength();
    TEST_ASSERT_EQUAL_UINT(ALICE_BOB_HEADER_LEN + sizeof(expectedStream) + 1, payloadLen);
    TEST_ASSERT_EQUAL_UINT8(NO_RECORDS, payload[OFFSET_TURN_COUNT_HI]);
    TEST_ASSERT_EQUAL_UINT8(E2E_TURN_COUNT, payload[OFFSET_TURN_COUNT_LO]);
    TEST_ASSERT_EQUAL_MEMORY(expectedStream, payload + ALICE_BOB_HEADER_LEN, sizeof(expectedStream));
    TEST_ASSERT_EQUAL_HEX8(GameReportEncoder::computeCrc8Smbus(payload, payloadLen - 1), payload[payloadLen - 1]);
    TEST_ASSERT_EQUAL_HEX16(E2E_EXPECTED_CRC16, encoder.getCrc16Tag());

    char hexBuf[E2E_SUFFIX_CAP];
    for (size_t i = 0; i < payloadLen; i++) {
        snprintf(hexBuf + (i * 2), sizeof(hexBuf) - (i * 2), "%02X", payload[i]);
    }
    TEST_ASSERT_EQUAL_STRING(E2E_EXPECTED_HEX, hexBuf);

    char suffix[E2E_SUFFIX_CAP];
    TEST_ASSERT_TRUE(GameReportEncoder::formatPageSuffix(
        payload,
        payloadLen,
        QR_PAGE_FIRST,
        QR_SINGLE_PAGE,
        payloadLen,
        encoder.getCrc16Tag(),
        suffix,
        sizeof(suffix)
    ));
    TEST_ASSERT_EQUAL_INT(0, strncmp(suffix, E2E_SINGLE_PREFIX, E2E_SINGLE_PREFIX_LEN));
    TEST_ASSERT_EQUAL_STRING(E2E_EXPECTED_SUFFIX, suffix);

    printf("[WIRE_VECTOR] len=%u crc16=%04X hex=%s suffix=%s\n",
        (unsigned int)payloadLen, (unsigned int)encoder.getCrc16Tag(), hexBuf, suffix);
}

// Edge case: verifies single-page mixed-mode ECC-L QR generation stays <= QR_MAX_VERSION and packs finder patterns LSB-first.
void test_GameReportEncoder_GenerateQRMatrix_SinglePageAndFinderPatterns() {
    ReportGameMeta meta;
    meta.targetScore = TEST_TARGET_SCORE_10K;
    meta.playerCount = TEST_PLAYER_COUNT_2;
    initPlayer(meta.players[TEST_PLAYER_INDEX_0], TEST_NAME_ALICE, TEST_HUE_PRIMARY);
    initPlayer(meta.players[TEST_PLAYER_INDEX_1], TEST_NAME_BOB, TEST_HUE_SECONDARY);

    uint64_t record = TurnRecord::pack(E2E_SCORE_ALICE_T1, TEST_PLAYER_INDEX_0, FARKLE_COUNT_0, false, false, LOST_ZERO);
    TEST_ASSERT_TRUE(encoder.encodeFromBuffers(meta, &record, ONE_RECORD));
    TEST_ASSERT_EQUAL_UINT8(QR_SINGLE_PAGE, encoder.getPageCount());
    // Before generateQRMatrix(), matrix must be invalid.
    TEST_ASSERT_NULL(encoder.getQRMatrix());
    TEST_ASSERT_EQUAL_INT(0, encoder.getQRSize());

    TEST_ASSERT_TRUE(encoder.generateQRMatrix(QR_PAGE_FIRST));
    int size = encoder.getQRSize();
    const uint8_t* bits = encoder.getQRMatrix();
    TEST_ASSERT_NOT_NULL(bits);
    TEST_ASSERT_TRUE(size >= QR_SIZE_MIN && size <= QR_SIZE_MAX_V14);
    TEST_ASSERT_EQUAL_INT(0, (size - QR_VERSION_BASE_MODULES) % QR_MODULES_PER_VERSION);

    assertFinderPatternAt(bits, size, 0, 0);
    assertFinderPatternAt(bits, size, size - QR_FINDER_DIM, 0);
    assertFinderPatternAt(bits, size, 0, size - QR_FINDER_DIM);
}

// Edge case: large 8-player game exceeding V14 ECC-L capacity splits cleanly into >= 2 pages with valid P1:<TAG4>-<PAGE>-<TOTAL>: headers.
void test_GameReportEncoder_MultiPagePagination_AndFormatSuffix() {
    ReportGameMeta meta;
    meta.targetScore = MULTI_TARGET_SCORE;
    meta.playerCount = MULTI_PLAYER_COUNT;
    for (uint8_t i = 0; i < MULTI_PLAYER_COUNT; i++) {
        char nameBuf[QR_REPORT_MAX_NAME_LEN + 1];
        snprintf(nameBuf, sizeof(nameBuf), "PlayerLong%u", (unsigned int)i);
        initPlayer(meta.players[i], nameBuf, (uint16_t)(i * MULTI_HUE_STEP));
    }

    int runningScores[MULTI_PLAYER_COUNT];
    memset(runningScores, 0, sizeof(runningScores));
    uint64_t records[MULTI_TURN_COUNT];
    for (size_t t = 0; t < MULTI_TURN_COUNT; t++) {
        uint8_t p = (uint8_t)(t % MULTI_PLAYER_COUNT);
        if ((t & 1U) == 0) {
            uint16_t lost = (uint16_t)(MULTI_LOSS_BASE + (t % MULTI_LOSS_MOD) * MULTI_LOSS_STEP);
            records[t] = TurnRecord::pack(runningScores[p], p, FARKLE_COUNT_1, false, false, lost);
        } else {
            runningScores[p] += (int)(MULTI_GAIN_BASE + (t % MULTI_GAIN_MOD) * MULTI_GAIN_STEP);
            records[t] = TurnRecord::pack(runningScores[p], p, FARKLE_COUNT_0, false, false, LOST_ZERO);
        }
    }

    TEST_ASSERT_TRUE(encoder.encodeFromBuffers(meta, records, MULTI_TURN_COUNT));
    uint8_t pageCount = encoder.getPageCount();
    TEST_ASSERT_TRUE(pageCount >= QR_MIN_MULTI_PAGES);

    TEST_ASSERT_TRUE(encoder.generateQRMatrix(QR_PAGE_FIRST));
    int firstSize = encoder.getQRSize();
    TEST_ASSERT_TRUE(firstSize >= QR_SIZE_MIN && firstSize <= QR_SIZE_MAX_V14);
    assertFinderPatternAt(encoder.getQRMatrix(), firstSize, 0, 0);

    uint8_t lastPage = (uint8_t)(pageCount - 1);
    TEST_ASSERT_TRUE(encoder.generateQRMatrix(lastPage));
    int lastSize = encoder.getQRSize();
    TEST_ASSERT_TRUE(lastSize >= QR_SIZE_MIN && lastSize <= QR_SIZE_MAX_V14);
    assertFinderPatternAt(encoder.getQRMatrix(), lastSize, lastSize - QR_FINDER_DIM, 0);

    // Out-of-range page must fail and clear matrix state.
    TEST_ASSERT_FALSE(encoder.generateQRMatrix(QR_OUT_OF_RANGE_PAGE));
    TEST_ASSERT_NULL(encoder.getQRMatrix());
    TEST_ASSERT_EQUAL_INT(0, encoder.getQRSize());

    // Verify P1:<TAG4>-<PAGE>-<TOTAL>: format matches encoder CRC-16 tag.
    size_t chunkSize = (encoder.getPayloadLength() + (size_t)pageCount - 1U) / (size_t)pageCount;
    char suffix[MULTI_SUFFIX_CAP];
    char expectedPrefix[MULTI_HEADER_PREFIX_CAP];
    snprintf(expectedPrefix, sizeof(expectedPrefix), "P1:%04X-%u-%u:", (unsigned int)encoder.getCrc16Tag(), (unsigned int)QR_SINGLE_PAGE, (unsigned int)pageCount);
    TEST_ASSERT_TRUE(GameReportEncoder::formatPageSuffix(
        encoder.getPayload(),
        encoder.getPayloadLength(),
        QR_PAGE_FIRST,
        pageCount,
        chunkSize,
        encoder.getCrc16Tag(),
        suffix,
        sizeof(suffix)
    ));
    TEST_ASSERT_EQUAL_INT(0, strncmp(suffix, expectedPrefix, strlen(expectedPrefix)));
}

// Edge case: streaming /archive/<id>/meta.jsn and 8-byte journal.bin produces byte-identical payload to encodeFromBuffers().
void test_GameReportEncoder_EncodeArchivedGame_MatchesBufferEncode() {
    ReportGameMeta meta;
    meta.targetScore = TEST_TARGET_SCORE_10K;
    meta.playerCount = TEST_PLAYER_COUNT_2;
    initPlayer(meta.players[TEST_PLAYER_INDEX_0], TEST_NAME_ALICE, TEST_HUE_PRIMARY);
    initPlayer(meta.players[TEST_PLAYER_INDEX_1], TEST_NAME_BOB, TEST_HUE_SECONDARY);

    uint64_t records[ARCHIVE_TURN_COUNT] = {
        TurnRecord::pack(ARCHIVE_ALICE_T1, TEST_PLAYER_INDEX_0, FARKLE_COUNT_0, false, false, LOST_ZERO),
        TurnRecord::pack(SCORE_ZERO, TEST_PLAYER_INDEX_1, FARKLE_COUNT_1, false, false, ARCHIVE_BOB_T2_LOST),
        TurnRecord::pack(ARCHIVE_ALICE_T3_SCORE, TEST_PLAYER_INDEX_0, FARKLE_COUNT_0, false, false, LOST_ZERO),
        TurnRecord::pack(SCORE_ZERO, TEST_PLAYER_INDEX_1, FARKLE_COUNT_2, false, false, ARCHIVE_BOB_T4_LOST)
    };

    // Persist matching archive files onto mock SD
    SD.mkdir(ARCHIVE_TEST_DIR);
    File mf = SD.open(ARCHIVE_TEST_META, FILE_WRITE);
    TEST_ASSERT_TRUE((bool)mf);
    JsonDocument doc;
    doc["targetScore"] = meta.targetScore;
    doc["completed"] = true;
    JsonArray players = doc["players"].to<JsonArray>();
    for (uint8_t i = 0; i < meta.playerCount; i++) {
        JsonObject p = players.add<JsonObject>();
        p["name"] = meta.players[i].name;
        p["hue"] = meta.players[i].hue;
    }
    char jsonBuf[ARCHIVE_JSON_BUF_CAP];
    size_t jsonLen = serializeJson(doc, jsonBuf, sizeof(jsonBuf));
    mf.write((const uint8_t*)jsonBuf, jsonLen);
    mf.close();

    File jf = SD.open(ARCHIVE_TEST_JOURNAL, FILE_WRITE);
    TEST_ASSERT_TRUE((bool)jf);
    for (size_t i = 0; i < ARCHIVE_TURN_COUNT; i++) {
        jf.write((const uint8_t*)&records[i], TURN_RECORD_SIZE);
    }
    jf.close();

    GameReportEncoder bufEncoder;
    TEST_ASSERT_TRUE(bufEncoder.encodeFromBuffers(meta, records, ARCHIVE_TURN_COUNT));
    TEST_ASSERT_TRUE(encoder.encodeArchivedGame(ARCHIVE_TEST_GAME_ID));

    TEST_ASSERT_EQUAL_UINT(bufEncoder.getPayloadLength(), encoder.getPayloadLength());
    TEST_ASSERT_EQUAL_MEMORY(bufEncoder.getPayload(), encoder.getPayload(), bufEncoder.getPayloadLength());
    TEST_ASSERT_EQUAL_HEX16(bufEncoder.getCrc16Tag(), encoder.getCrc16Tag());
    TEST_ASSERT_EQUAL_UINT8(bufEncoder.getPageCount(), encoder.getPageCount());

    // Missing archive directory must fail cleanly.
    TEST_ASSERT_FALSE(encoder.encodeArchivedGame(ARCHIVE_MISSING_GAME_ID));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_GameReportEncoder_Crc8Smbus_StandardAndEmpty);
    RUN_TEST(test_GameReportEncoder_Crc16Ccitt_StandardAndEmpty);
    RUN_TEST(test_GameReportEncoder_EncodeBase32_Rfc4648Vectors);
    RUN_TEST(test_GameReportEncoder_HeaderLayout_BigEndianAndUtf8Names);
    RUN_TEST(test_GameReportEncoder_AllSixPrefixClassesAndBoundaries);
    RUN_TEST(test_GameReportEncoder_ByteAlignedTurnStream_NoExtraPaddingByte);
    RUN_TEST(test_GameReportEncoder_ExtremeLostAtRisk_ClampedSafely);
    RUN_TEST(test_GameReportEncoder_RejectsInvalidInputs);
    RUN_TEST(test_GameReportEncoder_EndToEndWireVector_HexAndBase32);
    RUN_TEST(test_GameReportEncoder_GenerateQRMatrix_SinglePageAndFinderPatterns);
    RUN_TEST(test_GameReportEncoder_MultiPagePagination_AndFormatSuffix);
    RUN_TEST(test_GameReportEncoder_EncodeArchivedGame_MatchesBufferEncode);
    return UNITY_END();
}
