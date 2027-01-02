#ifndef GAME_REPORT_ENCODER_H
#define GAME_REPORT_ENCODER_H

#include <stddef.h>
#include <stdint.h>
#include "qrcodegen.h"

#define QR_REPORT_BASE_URL "https://gwenrich136.github.io/farkle-scoreboard/#" // Initial GitHub Pages URL (must end with /#) — 1-line swap when moving to a custom domain
#define QR_MAX_VERSION 14
#define MAX_QR_PAYLOAD_BYTES 1024
#define QR_REPORT_MAX_PLAYERS 8
#define QR_REPORT_MAX_NAME_LEN 12

// Internal fixed-buffer capacities (sized for QR_MAX_VERSION <= 14, zero heap allocation)
#define QR_ENCODER_URL_SEG_BYTES 64
#define QR_ENCODER_MAX_ALPHA_CHARS 700
#define QR_ENCODER_ALPHA_SEG_BYTES (((QR_ENCODER_MAX_ALPHA_CHARS * 11) + 15) / 16)
#define QR_ENCODER_BUF_BYTES qrcodegen_BUFFER_LEN_FOR_VERSION(QR_MAX_VERSION)
// ArduinoJson v7 allocates 128-slot (1024 B) pools on 32-bit MCUs and 256-slot (4096 B) pools on 64-bit hosts.
#if UINTPTR_MAX > 0xFFFFFFFFU
#define QR_ENCODER_JSON_POOL_BYTES 8192
#else
#define QR_ENCODER_JSON_POOL_BYTES 2048
#endif

struct ReportPlayerMeta {
    char name[QR_REPORT_MAX_NAME_LEN + 1];
    uint16_t hue;
};

struct ReportGameMeta {
    int targetScore;
    uint8_t playerCount;
    ReportPlayerMeta players[QR_REPORT_MAX_PLAYERS];
};

/**
 * GameReportEncoder
 *
 * Zero-dynamic-allocation encoder that converts completed Farkle game metadata
 * and 64-bit journal records into the v1 Pure Data QR wire format and renders
 * mixed-mode ECC-L QR code matrices.
 *
 * Responsibilities:
 * - Stream /archive/<id>/meta.jsn (via fixed-buffer ArduinoJson allocator) and
 *   64-bit /archive/<id>/journal.bin records directly from microSD.
 * - Bit-pack header, variable-length MSB-first turn stream, and CRC-8/SMBUS trailer.
 * - Encode unpadded RFC 4648 uppercase Base32 payloads and paginate across
 *   multiple #P1:<TAG4>-<PAGE>-<TOTAL>: QR pages with CRC-16/CCITT integrity tags.
 * - Generate packed 1-bit-per-module row-major LSB-first QR bitmaps via Nayuki qrcodegen.
 */
class GameReportEncoder {
public:
    GameReportEncoder();

    void reset();
    bool encodeFromBuffers(const ReportGameMeta& meta, const uint64_t* records, size_t recordCount);
    bool encodeArchivedGame(uint32_t gameId);

    uint8_t getPageCount() const;
    bool generateQRMatrix(uint8_t pageIndex);
    const uint8_t* getQRMatrix() const;
    int getQRSize() const;

    const uint8_t* getPayload() const;
    size_t getPayloadLength() const;
    uint16_t getCrc16Tag() const;

    // Pure static helpers exposed for direct unit testing
    static uint8_t computeCrc8Smbus(const uint8_t* data, size_t len);
    static uint16_t computeCrc16Ccitt(const uint8_t* data, size_t len);
    static size_t encodeBase32(const uint8_t* src, size_t srcLen, char* dst, size_t dstCap);
    static bool formatPageSuffix(
        const uint8_t* payload,
        size_t payloadLen,
        uint8_t pageIndex,
        uint8_t pageCount,
        size_t chunkSize,
        uint16_t crc16Tag,
        char* dst,
        size_t dstCap
    );

private:
    // Encoded v1 binary payload (header + names + turnCount + packed turns + CRC-8)
    uint8_t _payload[MAX_QR_PAYLOAD_BYTES];
    size_t _payloadLen;
    uint16_t _crc16Tag;
    uint8_t _pageCount;
    size_t _chunkSize;

    // Streaming bit-writer state
    uint8_t _playerCount;
    uint16_t _turnCount;
    size_t _turnCountOffset;
    uint8_t _currentByte;
    uint8_t _bitCount;
    int _prevScore[QR_REPORT_MAX_PLAYERS];

    // Fixed QR generation buffers (no heap allocation)
    uint8_t _qrBuf[QR_ENCODER_BUF_BYTES];
    uint8_t _tempBuf[QR_ENCODER_BUF_BYTES];
    uint8_t _urlSegBuf[QR_ENCODER_URL_SEG_BYTES];
    uint8_t _alphaSegBuf[QR_ENCODER_ALPHA_SEG_BYTES];
    char _suffixBuf[QR_ENCODER_MAX_ALPHA_CHARS + 1];
    bool _qrValid;
    int _qrSize;

    // Fixed JSON parser pool for streaming meta.jsn
    uint8_t _jsonPool[QR_ENCODER_JSON_POOL_BYTES];

    bool _beginPayload(const ReportGameMeta& meta);
    bool _appendTurnRecord(uint64_t record);
    bool _finishPayload();
    bool _writeBits(uint32_t value, uint8_t numBits);
    bool _flushPartialByte();
    bool _appendByte(uint8_t byte);

    bool _loadArchivedMetadata(uint32_t gameId, ReportGameMeta& outMeta);
    bool _computePagination();
    bool _encodeSuffixToQR(const char* suffix, enum qrcodegen_Mask mask);
};

#endif
