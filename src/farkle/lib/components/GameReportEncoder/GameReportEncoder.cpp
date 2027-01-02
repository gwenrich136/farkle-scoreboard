#include "GameReportEncoder.h"
#include <ArduinoJson.h>
#include <SD.h>
#include <stdio.h>
#include <string.h>
#include "MemoryCard.h"

// v1 wire format constants (see design/GAME_REPORT_AND_UPLOAD.md §4.2-4.3)
#define WIRE_FORMAT_VERSION_V1 0x01
#define WIRE_FLAGS_V1 0x01 // Bit 0: hasLostAtRisk=1, Bit 1: perPlayerHues=0
#define WIRE_TARGET_UNIT_POINTS 1000
#define WIRE_TARGET_UNITS_MIN 1
#define WIRE_TARGET_UNITS_MAX 255
#define WIRE_TURN_COUNT_MAX 0xFFFFU
#define WIRE_POINT_UNIT 50

// Bit-packed prefix codes and unit boundaries (MSB-first)
#define PREFIX_INSTANT_FARKLE 0x00U       // 00 (2 bits)
#define PREFIX_INSTANT_FARKLE_BITS 2
#define PREFIX_GREEDY_FARKLE 0x02U        // 010 (3 bits)
#define PREFIX_GREEDY_FARKLE_BITS 3
#define PREFIX_MEGA_FARKLE 0x03U          // 011 (3 bits)
#define PREFIX_MEGA_FARKLE_BITS 3
#define PREFIX_STD_BANK 0x02U             // 10 (2 bits)
#define PREFIX_STD_BANK_BITS 2
#define PREFIX_BIG_BANK 0x06U             // 110 (3 bits)
#define PREFIX_BIG_BANK_BITS 3
#define PREFIX_MONSTER_BANK 0x07U         // 111 (3 bits)
#define PREFIX_MONSTER_BANK_BITS 3

#define FARKLE_SHORT_MAX_UNITS 31U
#define FARKLE_MEGA_MAX_UNITS 1055U
#define FARKLE_SHORT_VALUE_BITS 5
#define FARKLE_MEGA_VALUE_BITS 10

#define BANK_STD_MAX_UNITS 31U
#define BANK_BIG_MAX_UNITS 159U
#define BANK_MONSTER_MAX_UNITS 4255U
#define BANK_STD_VALUE_BITS 5
#define BANK_BIG_VALUE_BITS 7
#define BANK_MONSTER_VALUE_BITS 12

// Integrity checksum polynomials and initial values
#define CRC8_SMBUS_POLY 0x07
#define CRC8_SMBUS_INIT 0x00
#define CRC16_CCITT_POLY 0x1021
#define CRC16_CCITT_INIT 0xFFFF

// Archive paths (FAT32 8.3 compliant)
#define ARCHIVE_META_PATH_FMT "/archive/%08lu/meta.jsn"
#define ARCHIVE_JOURNAL_PATH_FMT "/archive/%08lu/journal.bin"
#define ARCHIVE_PATH_BUF_BYTES 48

// Pagination safety cap (P1:<TAG4>-<PAGE>-<TOTAL>:<BASE32>)
#define QR_MAX_PAGES 99
#define QR_SINGLE_PAGE_PREFIX "G1:"
#define QR_MULTI_PAGE_HEADER_FMT "P1:%04X-%u-%u:"
#define BASE32_ALPHABET "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567"

namespace {

// Bump allocator with block-size header so ArduinoJson v7 parses meta.jsn with zero heap malloc.
class FixedJsonAllocator : public ArduinoJson::Allocator {
public:
    FixedJsonAllocator(uint8_t* pool, size_t capacity)
        : _pool(pool), _capacity(capacity), _offset(0) {}

    void* allocate(size_t size) override {
        size_t headerSize = alignUp(sizeof(size_t));
        size_t payloadSize = alignUp(size);
        if (payloadSize > _capacity || headerSize > _capacity - payloadSize) {
            return nullptr;
        }
        size_t total = headerSize + payloadSize;
        if (_offset > _capacity - total) {
            return nullptr;
        }
        uint8_t* block = _pool + _offset;
        memcpy(block, &size, sizeof(size_t));
        _offset += total;
        return block + headerSize;
    }

    void deallocate(void*) override {
        // Pool is discarded as a whole when JsonDocument goes out of scope.
    }

    void* reallocate(void* ptr, size_t newSize) override {
        if (ptr == nullptr) {
            return allocate(newSize);
        }
        if (newSize == 0) {
            return nullptr;
        }
        size_t headerSize = alignUp(sizeof(size_t));
        uint8_t* oldBlock = static_cast<uint8_t*>(ptr) - headerSize;
        size_t oldSize = 0;
        memcpy(&oldSize, oldBlock, sizeof(size_t));
        if (newSize <= oldSize) {
            return ptr;
        }

        // Grow in place if this is the most recent allocation in the bump pool.
        size_t oldAligned = alignUp(oldSize);
        size_t newAligned = alignUp(newSize);
        if (oldBlock + headerSize + oldAligned == _pool + _offset) {
            size_t growBytes = newAligned - oldAligned;
            if (growBytes <= _capacity - _offset) {
                memcpy(oldBlock, &newSize, sizeof(size_t));
                _offset += growBytes;
                return ptr;
            }
            return nullptr;
        }

        void* next = allocate(newSize);
        if (next == nullptr) {
            return nullptr;
        }
        memcpy(next, ptr, oldSize);
        return next;
    }

private:
    static size_t alignUp(size_t n) {
        const size_t align = sizeof(void*);
        return (n + align - 1U) & ~(align - 1U);
    }

    uint8_t* _pool;
    size_t _capacity;
    size_t _offset;
};

} // namespace

GameReportEncoder::GameReportEncoder() {
    reset();
}

void GameReportEncoder::reset() {
    _payloadLen = 0;
    _crc16Tag = CRC16_CCITT_INIT;
    _pageCount = 0;
    _chunkSize = 0;

    _playerCount = 0;
    _turnCount = 0;
    _turnCountOffset = 0;
    _currentByte = 0;
    _bitCount = 0;
    for (int i = 0; i < QR_REPORT_MAX_PLAYERS; i++) {
        _prevScore[i] = 0;
    }

    _qrBuf[0] = 0;
    _qrValid = false;
    _qrSize = 0;
}

bool GameReportEncoder::encodeFromBuffers(const ReportGameMeta& meta, const uint64_t* records, size_t recordCount) {
    if (recordCount > 0 && records == nullptr) {
        reset();
        return false;
    }
    if (!_beginPayload(meta)) {
        reset();
        return false;
    }
    for (size_t i = 0; i < recordCount; i++) {
        if (!_appendTurnRecord(records[i])) {
            reset();
            return false;
        }
    }
    if (!_finishPayload()) {
        reset();
        return false;
    }
    return true;
}

bool GameReportEncoder::encodeArchivedGame(uint32_t gameId) {
    reset();

    ReportGameMeta meta;
    if (!_loadArchivedMetadata(gameId, meta)) {
        reset();
        return false;
    }
    if (!_beginPayload(meta)) {
        reset();
        return false;
    }

    char journalPath[ARCHIVE_PATH_BUF_BYTES];
    snprintf(journalPath, sizeof(journalPath), ARCHIVE_JOURNAL_PATH_FMT, (unsigned long)gameId);
    File jf = SD.open(journalPath, FILE_READ);
    if (jf) {
        uint64_t record = 0;
        while (jf.read((uint8_t*)&record, TURN_RECORD_SIZE) == TURN_RECORD_SIZE) {
            if (!_appendTurnRecord(record)) {
                jf.close();
                reset();
                return false;
            }
        }
        jf.close();
    }

    if (!_finishPayload()) {
        reset();
        return false;
    }
    return true;
}

uint8_t GameReportEncoder::getPageCount() const {
    return _pageCount;
}

bool GameReportEncoder::generateQRMatrix(uint8_t pageIndex) {
    _qrValid = false;
    _qrSize = 0;
    _qrBuf[0] = 0;

    if (_payloadLen == 0 || _pageCount == 0 || pageIndex >= _pageCount) {
        return false;
    }
    if (!formatPageSuffix(
            _payload,
            _payloadLen,
            pageIndex,
            _pageCount,
            _chunkSize,
            _crc16Tag,
            _suffixBuf,
            sizeof(_suffixBuf))) {
        return false;
    }
    if (!_encodeSuffixToQR(_suffixBuf, qrcodegen_Mask_AUTO)) {
        return false;
    }
    _qrSize = qrcodegen_getSize(_qrBuf);
    _qrValid = (_qrSize > 0);
    return _qrValid;
}

const uint8_t* GameReportEncoder::getQRMatrix() const {
    if (!_qrValid || _qrSize <= 0) {
        return nullptr;
    }
    // Nayuki qrcodegen stores size in _qrBuf[0] and row-major LSB-first 1-bit modules starting at _qrBuf[1].
    return _qrBuf + 1;
}

int GameReportEncoder::getQRSize() const {
    return _qrValid ? _qrSize : 0;
}

const uint8_t* GameReportEncoder::getPayload() const {
    return _payload;
}

size_t GameReportEncoder::getPayloadLength() const {
    return _payloadLen;
}

uint16_t GameReportEncoder::getCrc16Tag() const {
    return _crc16Tag;
}

uint8_t GameReportEncoder::computeCrc8Smbus(const uint8_t* data, size_t len) {
    uint8_t crc = CRC8_SMBUS_INIT;
    if (data == nullptr) {
        return crc;
    }
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t bit = 0; bit < 8; bit++) {
            if ((crc & 0x80) != 0) {
                crc = (uint8_t)((crc << 1) ^ CRC8_SMBUS_POLY);
            } else {
                crc = (uint8_t)(crc << 1);
            }
        }
    }
    return crc;
}

uint16_t GameReportEncoder::computeCrc16Ccitt(const uint8_t* data, size_t len) {
    uint16_t crc = CRC16_CCITT_INIT;
    if (data == nullptr) {
        return crc;
    }
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8);
        for (uint8_t bit = 0; bit < 8; bit++) {
            if ((crc & 0x8000U) != 0) {
                crc = (uint16_t)((crc << 1) ^ CRC16_CCITT_POLY);
            } else {
                crc = (uint16_t)(crc << 1);
            }
        }
    }
    return crc;
}

size_t GameReportEncoder::encodeBase32(const uint8_t* src, size_t srcLen, char* dst, size_t dstCap) {
    if (dst == nullptr || dstCap == 0) {
        return 0;
    }
    if (srcLen == 0) {
        dst[0] = '\0';
        return 0;
    }
    if (src == nullptr) {
        dst[0] = '\0';
        return 0;
    }

    size_t outLen = ((srcLen * 8U) + 4U) / 5U;
    if (dstCap < outLen + 1U) {
        dst[0] = '\0';
        return 0;
    }

    uint32_t buffer = 0;
    int bitsLeft = 0;
    size_t outIdx = 0;

    for (size_t i = 0; i < srcLen; i++) {
        buffer = (buffer << 8) | src[i];
        bitsLeft += 8;
        while (bitsLeft >= 5) {
            bitsLeft -= 5;
            dst[outIdx++] = BASE32_ALPHABET[(buffer >> bitsLeft) & 0x1FU];
        }
    }

    if (bitsLeft > 0) {
        dst[outIdx++] = BASE32_ALPHABET[(buffer << (5 - bitsLeft)) & 0x1FU];
    }

    dst[outIdx] = '\0';
    return outIdx;
}

bool GameReportEncoder::formatPageSuffix(
    const uint8_t* payload,
    size_t payloadLen,
    uint8_t pageIndex,
    uint8_t pageCount,
    size_t chunkSize,
    uint16_t crc16Tag,
    char* dst,
    size_t dstCap
) {
    if (payload == nullptr || payloadLen == 0 || pageCount == 0 || pageIndex >= pageCount) {
        return false;
    }
    if (dst == nullptr || dstCap == 0) {
        return false;
    }

    int prefixLen = 0;
    size_t sliceOffset = 0;
    size_t sliceLen = 0;

    if (pageCount == 1) {
        prefixLen = snprintf(dst, dstCap, "%s", QR_SINGLE_PAGE_PREFIX);
        sliceOffset = 0;
        sliceLen = payloadLen;
    } else {
        if (chunkSize == 0) {
            return false;
        }
        sliceOffset = (size_t)pageIndex * chunkSize;
        if (sliceOffset >= payloadLen) {
            return false;
        }
        size_t remaining = payloadLen - sliceOffset;
        sliceLen = (remaining < chunkSize) ? remaining : chunkSize;
        prefixLen = snprintf(
            dst,
            dstCap,
            QR_MULTI_PAGE_HEADER_FMT,
            (unsigned int)crc16Tag,
            (unsigned int)(pageIndex + 1U),
            (unsigned int)pageCount
        );
    }

    if (prefixLen <= 0 || (size_t)prefixLen >= dstCap) {
        return false;
    }

    size_t b32Cap = dstCap - (size_t)prefixLen;
    size_t b32Expected = ((sliceLen * 8U) + 4U) / 5U;
    if (b32Cap < b32Expected + 1U) {
        return false;
    }

    size_t written = encodeBase32(payload + sliceOffset, sliceLen, dst + prefixLen, b32Cap);
    return (written == b32Expected);
}

bool GameReportEncoder::_beginPayload(const ReportGameMeta& meta) {
    reset();

    if (meta.playerCount == 0 || meta.playerCount > QR_REPORT_MAX_PLAYERS) {
        return false;
    }

    int targetUnits = meta.targetScore / WIRE_TARGET_UNIT_POINTS;
    if (targetUnits < WIRE_TARGET_UNITS_MIN) {
        targetUnits = WIRE_TARGET_UNITS_MIN;
    } else if (targetUnits > WIRE_TARGET_UNITS_MAX) {
        targetUnits = WIRE_TARGET_UNITS_MAX;
    }

    if (!_appendByte(WIRE_FORMAT_VERSION_V1) ||
        !_appendByte(WIRE_FLAGS_V1) ||
        !_appendByte((uint8_t)targetUnits) ||
        !_appendByte(meta.playerCount)) {
        return false;
    }

    uint16_t firstHue = meta.players[0].hue;
    if (!_appendByte((uint8_t)((firstHue >> 8) & 0xFFU)) ||
        !_appendByte((uint8_t)(firstHue & 0xFFU))) {
        return false;
    }

    for (uint8_t i = 0; i < meta.playerCount; i++) {
        size_t nameLen = strnlen(meta.players[i].name, QR_REPORT_MAX_NAME_LEN);
        if (nameLen == 0) {
            return false;
        }
        if (!_appendByte((uint8_t)nameLen)) {
            return false;
        }
        for (size_t c = 0; c < nameLen; c++) {
            if (!_appendByte((uint8_t)meta.players[i].name[c])) {
                return false;
            }
        }
    }

    // Reserve 2 bytes for big-endian turnCount (patched in _finishPayload)
    _turnCountOffset = _payloadLen;
    if (!_appendByte(0) || !_appendByte(0)) {
        return false;
    }

    _playerCount = meta.playerCount;
    return true;
}

bool GameReportEncoder::_appendTurnRecord(uint64_t record) {
    uint8_t playerIdx = TurnRecord::unpackPlayerIndex(record);
    if (playerIdx >= _playerCount || _turnCount >= WIRE_TURN_COUNT_MAX) {
        return false;
    }

    int score = TurnRecord::unpackScore(record);
    bool penalty = TurnRecord::unpackPenalty(record);
    uint16_t lostAtRisk = TurnRecord::unpackLostAtRisk(record);
    int prevScore = _prevScore[playerIdx];

    if (penalty || score <= prevScore) {
        uint32_t u = lostAtRisk / WIRE_POINT_UNIT;
        if (u > FARKLE_MEGA_MAX_UNITS) {
            // Clamp hypothetical extreme lostAtRisk values to max encodable v1 unit.
            u = FARKLE_MEGA_MAX_UNITS;
        }
        if (u == 0) {
            if (!_writeBits(PREFIX_INSTANT_FARKLE, PREFIX_INSTANT_FARKLE_BITS)) {
                return false;
            }
        } else if (u <= FARKLE_SHORT_MAX_UNITS) {
            if (!_writeBits(PREFIX_GREEDY_FARKLE, PREFIX_GREEDY_FARKLE_BITS) ||
                !_writeBits(u - 1U, FARKLE_SHORT_VALUE_BITS)) {
                return false;
            }
        } else {
            if (!_writeBits(PREFIX_MEGA_FARKLE, PREFIX_MEGA_FARKLE_BITS) ||
                !_writeBits(u - (FARKLE_SHORT_MAX_UNITS + 1U), FARKLE_MEGA_VALUE_BITS)) {
                return false;
            }
        }
    } else {
        uint32_t delta = (uint32_t)(score - prevScore);
        uint32_t u = delta / WIRE_POINT_UNIT;
        if (u == 0) {
            // Reject sub-50 positive deltas that cannot occur under Farkle scoring rules.
            return false;
        }
        if (u > BANK_MONSTER_MAX_UNITS) {
            u = BANK_MONSTER_MAX_UNITS;
        }
        if (u <= BANK_STD_MAX_UNITS) {
            if (!_writeBits(PREFIX_STD_BANK, PREFIX_STD_BANK_BITS) ||
                !_writeBits(u - 1U, BANK_STD_VALUE_BITS)) {
                return false;
            }
        } else if (u <= BANK_BIG_MAX_UNITS) {
            if (!_writeBits(PREFIX_BIG_BANK, PREFIX_BIG_BANK_BITS) ||
                !_writeBits(u - (BANK_STD_MAX_UNITS + 1U), BANK_BIG_VALUE_BITS)) {
                return false;
            }
        } else {
            if (!_writeBits(PREFIX_MONSTER_BANK, PREFIX_MONSTER_BANK_BITS) ||
                !_writeBits(u - (BANK_BIG_MAX_UNITS + 1U), BANK_MONSTER_VALUE_BITS)) {
                return false;
            }
        }
    }

    _prevScore[playerIdx] = score;
    _turnCount++;
    return true;
}

bool GameReportEncoder::_finishPayload() {
    if (!_flushPartialByte()) {
        return false;
    }

    _payload[_turnCountOffset] = (uint8_t)((_turnCount >> 8) & 0xFFU);
    _payload[_turnCountOffset + 1U] = (uint8_t)(_turnCount & 0xFFU);

    uint8_t crc8 = computeCrc8Smbus(_payload, _payloadLen);
    if (!_appendByte(crc8)) {
        return false;
    }

    _crc16Tag = computeCrc16Ccitt(_payload, _payloadLen);
    return _computePagination();
}

bool GameReportEncoder::_writeBits(uint32_t value, uint8_t numBits) {
    for (int i = (int)numBits - 1; i >= 0; i--) {
        uint8_t bit = (uint8_t)((value >> i) & 1U);
        _currentByte = (uint8_t)((_currentByte << 1) | bit);
        _bitCount++;
        if (_bitCount == 8) {
            if (!_appendByte(_currentByte)) {
                return false;
            }
            _currentByte = 0;
            _bitCount = 0;
        }
    }
    return true;
}

bool GameReportEncoder::_flushPartialByte() {
    if (_bitCount == 0) {
        return true;
    }
    uint8_t padded = (uint8_t)(_currentByte << (8 - _bitCount));
    _currentByte = 0;
    _bitCount = 0;
    return _appendByte(padded);
}

bool GameReportEncoder::_appendByte(uint8_t byte) {
    if (_payloadLen >= MAX_QR_PAYLOAD_BYTES) {
        return false;
    }
    _payload[_payloadLen++] = byte;
    return true;
}

bool GameReportEncoder::_loadArchivedMetadata(uint32_t gameId, ReportGameMeta& outMeta) {
    char metaPath[ARCHIVE_PATH_BUF_BYTES];
    snprintf(metaPath, sizeof(metaPath), ARCHIVE_META_PATH_FMT, (unsigned long)gameId);

    File mf = SD.open(metaPath, FILE_READ);
    if (!mf) {
        return false;
    }

    FixedJsonAllocator allocator(_jsonPool, sizeof(_jsonPool));
    JsonDocument doc(&allocator);
    DeserializationError err = deserializeJson(doc, mf);
    mf.close();

    if (err || !doc.is<JsonObject>() || !doc["targetScore"].is<int>()) {
        return false;
    }

    outMeta.targetScore = doc["targetScore"].as<int>();
    outMeta.playerCount = 0;

    JsonArray players = doc["players"].as<JsonArray>();
    if (players.isNull()) {
        return false;
    }

    for (JsonObject pObj : players) {
        if (outMeta.playerCount >= QR_REPORT_MAX_PLAYERS) {
            return false;
        }
        const char* name = pObj["name"].as<const char*>();
        if (name == nullptr || name[0] == '\0') {
            return false;
        }
        ReportPlayerMeta& dst = outMeta.players[outMeta.playerCount];
        strncpy(dst.name, name, QR_REPORT_MAX_NAME_LEN);
        dst.name[QR_REPORT_MAX_NAME_LEN] = '\0';
        dst.hue = pObj["hue"].is<int>() ? (uint16_t)pObj["hue"].as<int>() : 0;
        outMeta.playerCount++;
    }

    return (outMeta.playerCount > 0);
}

bool GameReportEncoder::_computePagination() {
    _pageCount = 0;
    _chunkSize = 0;

    // Fast path: check if entire payload fits on a single #G1: QR page.
    if (formatPageSuffix(_payload, _payloadLen, 0, 1, _payloadLen, _crc16Tag, _suffixBuf, sizeof(_suffixBuf)) &&
        _encodeSuffixToQR(_suffixBuf, qrcodegen_Mask_0)) {
        _pageCount = 1;
        _chunkSize = _payloadLen;
        _qrValid = false;
        _qrSize = 0;
        return true;
    }

    // Multi-page path: find smallest N >= 2 where worst-case last page P1:<TAG4>-<N>-<N>:<BASE32(chunkSize)> fits.
    for (uint8_t n = 2; n <= QR_MAX_PAGES; n++) {
        size_t chunkSize = (_payloadLen + (size_t)n - 1U) / (size_t)n;
        int headerLen = snprintf(
            _suffixBuf,
            sizeof(_suffixBuf),
            QR_MULTI_PAGE_HEADER_FMT,
            (unsigned int)_crc16Tag,
            (unsigned int)n,
            (unsigned int)n
        );
        if (headerLen <= 0 || (size_t)headerLen >= sizeof(_suffixBuf)) {
            continue;
        }
        size_t b32Len = ((chunkSize * 8U) + 4U) / 5U;
        if ((size_t)headerLen + b32Len >= sizeof(_suffixBuf)) {
            continue;
        }
        // Capacity depends only on mode + character count; fill with valid alphanumeric chars.
        memset(_suffixBuf + headerLen, 'A', b32Len);
        _suffixBuf[(size_t)headerLen + b32Len] = '\0';

        if (_encodeSuffixToQR(_suffixBuf, qrcodegen_Mask_0)) {
            _pageCount = n;
            _chunkSize = chunkSize;
            _qrValid = false;
            _qrSize = 0;
            return true;
        }
    }

    _qrValid = false;
    _qrSize = 0;
    return false;
}

bool GameReportEncoder::_encodeSuffixToQR(const char* suffix, enum qrcodegen_Mask mask) {
    size_t urlLen = strlen(QR_REPORT_BASE_URL);
    if (urlLen > sizeof(_urlSegBuf) || !qrcodegen_isAlphanumeric(suffix)) {
        return false;
    }

    size_t suffixLen = strlen(suffix);
    size_t alphaBufNeeded = qrcodegen_calcSegmentBufferSize(qrcodegen_Mode_ALPHANUMERIC, suffixLen);
    if (alphaBufNeeded > sizeof(_alphaSegBuf)) {
        return false;
    }

    struct qrcodegen_Segment segs[2];
    segs[0] = qrcodegen_makeBytes((const uint8_t*)QR_REPORT_BASE_URL, urlLen, _urlSegBuf);
    segs[1] = qrcodegen_makeAlphanumeric(suffix, _alphaSegBuf);

    return qrcodegen_encodeSegmentsAdvanced(
        segs,
        2,
        qrcodegen_Ecc_LOW,
        qrcodegen_VERSION_MIN,
        QR_MAX_VERSION,
        mask,
        false,
        _tempBuf,
        _qrBuf
    );
}
