#ifndef FAKE_GAME_REPORT_ENCODER_H
#define FAKE_GAME_REPORT_ENCODER_H

#include <stddef.h>
#include <stdint.h>

#define QR_REPORT_BASE_URL "https://gwenrich136.github.io/farkle-scoreboard/#" // Initial GitHub Pages URL (must end with /#) — 1-line swap when moving to a custom domain
#define QR_MAX_VERSION 14
#define MAX_QR_PAYLOAD_BYTES 1024
#define QR_REPORT_MAX_PLAYERS 8
#define QR_REPORT_MAX_NAME_LEN 12

#define MOCK_QR_DEFAULT_SIZE 41
#define MOCK_QR_MATRIX_BYTES ((MOCK_QR_DEFAULT_SIZE * MOCK_QR_DEFAULT_SIZE + 7) / 8)

struct ReportPlayerMeta {
    char name[QR_REPORT_MAX_NAME_LEN + 1];
    uint16_t hue;
};

struct ReportGameMeta {
    int targetScore;
    uint8_t playerCount;
    ReportPlayerMeta players[QR_REPORT_MAX_PLAYERS];
};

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

    // Pure static helpers exposed for direct testing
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

    // Mock configuration
    bool mock_encodeArchivedGame_result = true;
    bool mock_generateQRMatrix_result = true;
    uint8_t mock_pageCount = 1;
    int mock_qrSize = MOCK_QR_DEFAULT_SIZE;
    uint8_t mock_qrMatrix[MOCK_QR_MATRIX_BYTES];

    // Spy counters and arguments
    bool mock_encodeArchivedGame_called = false;
    int mock_encodeArchivedGame_callCount = 0;
    uint32_t mock_encodeArchivedGame_lastGameId = 0;

    bool mock_generateQRMatrix_called = false;
    int mock_generateQRMatrix_callCount = 0;
    uint8_t mock_generateQRMatrix_lastPageIndex = 0;

private:
    bool _qrValid = false;
};

#endif
