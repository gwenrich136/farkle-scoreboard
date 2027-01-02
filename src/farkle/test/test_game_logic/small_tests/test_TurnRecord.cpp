#include <unity.h>
#include "MemoryCard.h"

#define EXPECTED_TURN_RECORD_BYTES 8
#define RESERVED_FLAGS_MASK 0xF0000000ULL
#define RESERVED_UPPER_MASK 0xFFFF000000000000ULL
#define ZERO_BITS 0ULL

#define BASIC_SCORE 12345
#define BASIC_PLAYER_INDEX 2
#define BASIC_FARKLE_COUNT 1
#define BASIC_LOST_AT_RISK 850

#define MAX_SCORE_20BIT 0xFFFFF
#define MAX_PLAYER_INDEX 0xF
#define MAX_FARKLE_COUNT 2
#define MAX_LOST_AT_RISK TURN_RECORD_LOST_RISK_MAX

#define OVERFLOW_SCORE 0x1FFFFF
#define OVERFLOW_PLAYER_INDEX 0xFF
#define OVERFLOW_FARKLE_COUNT 0xFF

#define NEGATIVE_SCORE (-1000)
#define EXPECTED_CLAMPED_SCORE 0
#define NEG_TEST_PLAYER_INDEX 3
#define NEG_TEST_FARKLE_COUNT 0
#define NEG_TEST_LOST_AT_RISK 650

#define DEFAULT_TEST_SCORE 1500
#define DEFAULT_TEST_PLAYER_INDEX 1
#define DEFAULT_TEST_FARKLE_COUNT 0
#define EXPECTED_DEFAULT_LOST_AT_RISK 0

// Verifies basic 64-bit packing, exact bit layout, and unpack round-trip with non-zero lostAtRisk.
void test_TurnRecord_pack_basic() {
    TEST_ASSERT_TRUE(TURN_RECORD_SIZE == EXPECTED_TURN_RECORD_BYTES);

    uint64_t packed = TurnRecord::pack(
        BASIC_SCORE,
        BASIC_PLAYER_INDEX,
        BASIC_FARKLE_COUNT,
        false,
        false,
        BASIC_LOST_AT_RISK
    );
    uint64_t expected =
        (static_cast<uint64_t>(BASIC_SCORE) & TURN_RECORD_SCORE_MASK) |
        ((static_cast<uint64_t>(BASIC_PLAYER_INDEX) & TURN_RECORD_PLAYER_MASK) << TURN_RECORD_PLAYER_SHIFT) |
        ((static_cast<uint64_t>(BASIC_FARKLE_COUNT) & TURN_RECORD_FARKLE_MASK) << TURN_RECORD_FARKLE_SHIFT) |
        ((static_cast<uint64_t>(BASIC_LOST_AT_RISK) & TURN_RECORD_LOST_RISK_MASK) << TURN_RECORD_LOST_RISK_SHIFT);

    TEST_ASSERT_TRUE(expected == packed);
    TEST_ASSERT_TRUE(ZERO_BITS == (packed & RESERVED_FLAGS_MASK));
    TEST_ASSERT_TRUE(ZERO_BITS == (packed & RESERVED_UPPER_MASK));
    TEST_ASSERT_EQUAL_INT(BASIC_SCORE, TurnRecord::unpackScore(packed));
    TEST_ASSERT_TRUE(BASIC_PLAYER_INDEX == TurnRecord::unpackPlayerIndex(packed));
    TEST_ASSERT_TRUE(BASIC_FARKLE_COUNT == TurnRecord::unpackFarkleCount(packed));
    TEST_ASSERT_FALSE(TurnRecord::unpackFinalRound(packed));
    TEST_ASSERT_FALSE(TurnRecord::unpackPenalty(packed));
    TEST_ASSERT_TRUE(BASIC_LOST_AT_RISK == TurnRecord::unpackLostAtRisk(packed));
}

// Verifies penalty and maximum boundary values across every field including 16-bit lostAtRisk.
void test_TurnRecord_pack_penalty() {
    uint64_t packed = TurnRecord::pack(
        MAX_SCORE_20BIT,
        MAX_PLAYER_INDEX,
        MAX_FARKLE_COUNT,
        true,
        true,
        MAX_LOST_AT_RISK
    );
    uint64_t expected =
        TURN_RECORD_SCORE_MASK |
        (TURN_RECORD_PLAYER_MASK << TURN_RECORD_PLAYER_SHIFT) |
        ((static_cast<uint64_t>(MAX_FARKLE_COUNT) & TURN_RECORD_FARKLE_MASK) << TURN_RECORD_FARKLE_SHIFT) |
        (1ULL << TURN_RECORD_FINAL_SHIFT) |
        (1ULL << TURN_RECORD_PENALTY_SHIFT) |
        (TURN_RECORD_LOST_RISK_MASK << TURN_RECORD_LOST_RISK_SHIFT);

    TEST_ASSERT_TRUE(expected == packed);
    TEST_ASSERT_TRUE(ZERO_BITS == (packed & RESERVED_FLAGS_MASK));
    TEST_ASSERT_TRUE(ZERO_BITS == (packed & RESERVED_UPPER_MASK));
    TEST_ASSERT_EQUAL_INT(MAX_SCORE_20BIT, TurnRecord::unpackScore(packed));
    TEST_ASSERT_TRUE(MAX_PLAYER_INDEX == TurnRecord::unpackPlayerIndex(packed));
    TEST_ASSERT_TRUE(MAX_FARKLE_COUNT == TurnRecord::unpackFarkleCount(packed));
    TEST_ASSERT_TRUE(TurnRecord::unpackFinalRound(packed));
    TEST_ASSERT_TRUE(TurnRecord::unpackPenalty(packed));
    TEST_ASSERT_TRUE(MAX_LOST_AT_RISK == TurnRecord::unpackLostAtRisk(packed));
}

// Verifies reserved flag bits (28-31) and upper reserved bits (48-63) stay strictly zero under overflowed inputs.
void test_TurnRecord_pack_reserved_bits_zero() {
    uint64_t packed = TurnRecord::pack(
        OVERFLOW_SCORE,
        OVERFLOW_PLAYER_INDEX,
        OVERFLOW_FARKLE_COUNT,
        true,
        true,
        MAX_LOST_AT_RISK
    );

    TEST_ASSERT_TRUE(ZERO_BITS == (packed & RESERVED_FLAGS_MASK));
    TEST_ASSERT_TRUE(ZERO_BITS == (packed & RESERVED_UPPER_MASK));
    TEST_ASSERT_EQUAL_INT(MAX_SCORE_20BIT, TurnRecord::unpackScore(packed));
    TEST_ASSERT_TRUE(MAX_PLAYER_INDEX == TurnRecord::unpackPlayerIndex(packed));
    TEST_ASSERT_TRUE(TURN_RECORD_FARKLE_MASK == TurnRecord::unpackFarkleCount(packed));
    TEST_ASSERT_TRUE(MAX_LOST_AT_RISK == TurnRecord::unpackLostAtRisk(packed));
}

// Verifies negative score input clamps to 0 without corrupting adjacent fields or reserved bits.
void test_TurnRecord_pack_negative_score_clamped() {
    uint64_t packed = TurnRecord::pack(
        NEGATIVE_SCORE,
        NEG_TEST_PLAYER_INDEX,
        NEG_TEST_FARKLE_COUNT,
        false,
        true,
        NEG_TEST_LOST_AT_RISK
    );

    TEST_ASSERT_EQUAL_INT(EXPECTED_CLAMPED_SCORE, TurnRecord::unpackScore(packed));
    TEST_ASSERT_TRUE(NEG_TEST_PLAYER_INDEX == TurnRecord::unpackPlayerIndex(packed));
    TEST_ASSERT_TRUE(NEG_TEST_FARKLE_COUNT == TurnRecord::unpackFarkleCount(packed));
    TEST_ASSERT_FALSE(TurnRecord::unpackFinalRound(packed));
    TEST_ASSERT_TRUE(TurnRecord::unpackPenalty(packed));
    TEST_ASSERT_TRUE(NEG_TEST_LOST_AT_RISK == TurnRecord::unpackLostAtRisk(packed));
    TEST_ASSERT_TRUE(ZERO_BITS == (packed & RESERVED_FLAGS_MASK));
    TEST_ASSERT_TRUE(ZERO_BITS == (packed & RESERVED_UPPER_MASK));
}

// Verifies the 5-argument TurnRecord::pack overload defaults lostAtRisk to 0.
void test_TurnRecord_pack_default_lost_at_risk() {
    uint64_t packed = TurnRecord::pack(
        DEFAULT_TEST_SCORE,
        DEFAULT_TEST_PLAYER_INDEX,
        DEFAULT_TEST_FARKLE_COUNT,
        false,
        false
    );

    TEST_ASSERT_EQUAL_INT(DEFAULT_TEST_SCORE, TurnRecord::unpackScore(packed));
    TEST_ASSERT_TRUE(DEFAULT_TEST_PLAYER_INDEX == TurnRecord::unpackPlayerIndex(packed));
    TEST_ASSERT_TRUE(DEFAULT_TEST_FARKLE_COUNT == TurnRecord::unpackFarkleCount(packed));
    TEST_ASSERT_FALSE(TurnRecord::unpackFinalRound(packed));
    TEST_ASSERT_FALSE(TurnRecord::unpackPenalty(packed));
    TEST_ASSERT_TRUE(EXPECTED_DEFAULT_LOST_AT_RISK == TurnRecord::unpackLostAtRisk(packed));
}

void run_turn_record_tests() {
    RUN_TEST(test_TurnRecord_pack_basic);
    RUN_TEST(test_TurnRecord_pack_penalty);
    RUN_TEST(test_TurnRecord_pack_reserved_bits_zero);
    RUN_TEST(test_TurnRecord_pack_negative_score_clamped);
    RUN_TEST(test_TurnRecord_pack_default_lost_at_risk);
}
