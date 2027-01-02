#include "GameReportEncoder.h"
#include <string.h>

GameReportEncoder::GameReportEncoder() {
    reset();
}

void GameReportEncoder::reset() {
    _qrValid = false;
    memset(mock_qrMatrix, 0, sizeof(mock_qrMatrix));
}

bool GameReportEncoder::encodeFromBuffers(const ReportGameMeta&, const uint64_t*, size_t) {
    _qrValid = false;
    return true;
}

bool GameReportEncoder::encodeArchivedGame(uint32_t gameId) {
    mock_encodeArchivedGame_called = true;
    mock_encodeArchivedGame_callCount++;
    mock_encodeArchivedGame_lastGameId = gameId;
    _qrValid = false;
    return mock_encodeArchivedGame_result;
}

uint8_t GameReportEncoder::getPageCount() const {
    return mock_pageCount;
}

bool GameReportEncoder::generateQRMatrix(uint8_t pageIndex) {
    mock_generateQRMatrix_called = true;
    mock_generateQRMatrix_callCount++;
    mock_generateQRMatrix_lastPageIndex = pageIndex;
    _qrValid = mock_generateQRMatrix_result && (pageIndex < mock_pageCount);
    return _qrValid;
}

const uint8_t* GameReportEncoder::getQRMatrix() const {
    return _qrValid ? mock_qrMatrix : nullptr;
}

int GameReportEncoder::getQRSize() const {
    return _qrValid ? mock_qrSize : 0;
}

const uint8_t* GameReportEncoder::getPayload() const {
    return nullptr;
}

size_t GameReportEncoder::getPayloadLength() const {
    return 0;
}

uint16_t GameReportEncoder::getCrc16Tag() const {
    return 0;
}

uint8_t GameReportEncoder::computeCrc8Smbus(const uint8_t*, size_t) {
    return 0;
}

uint16_t GameReportEncoder::computeCrc16Ccitt(const uint8_t*, size_t) {
    return 0;
}

size_t GameReportEncoder::encodeBase32(const uint8_t*, size_t, char* dst, size_t dstCap) {
    if (dst != nullptr && dstCap > 0) {
        dst[0] = '\0';
    }
    return 0;
}

bool GameReportEncoder::formatPageSuffix(
    const uint8_t*,
    size_t,
    uint8_t,
    uint8_t,
    size_t,
    uint16_t,
    char*,
    size_t
) {
    return false;
}
