#ifndef MOCK_TEXT_DISPLAY_V2_H
#define MOCK_TEXT_DISPLAY_V2_H

#include <string>
#include <cstdint>

class TextDisplayV2 {
public:
    std::string captured_message;
    std::string captured_title;
    std::string captured_item;
    uint16_t captured_hue;
    bool colorSelection_called;
    int colorSelection_callCount;
    std::string captured_colorSelectionTitle;
    uint16_t captured_colorSelectionHue;

    std::string captured_p1Place;
    std::string captured_p1Name;
    uint16_t captured_p1Hue;
    std::string captured_p2Place;
    std::string captured_p2Name;
    uint16_t captured_p2Hue;

    bool qrCode_called;
    int qrCode_callCount;
    int captured_qrModules;
    uint8_t captured_qrPageIndex;
    uint8_t captured_qrPageCount;
    const uint8_t* captured_qrBitsPtr;

    TextDisplayV2(int cs, int dc, int res, int blk);
    void begin();
    void print(const char* message, uint16_t hue = 0xFFFF);
    void printSelectionScreen(const char* selectionTitle, const char* selectionItem, uint16_t hue = 0xFFFF);
    void printColorSelectionScreen(const char* title, uint16_t hue);
    void printHeadToHeadScreen(const char* p1Place, const std::string* p1Name, uint16_t p1Hue, const char* p2Place, const std::string* p2Name, uint16_t p2Hue);
    void drawQRCode(const uint8_t* packedBits, int modules, uint8_t pageIndex = 0, uint8_t pageCount = 1);
};

#endif // MOCK_TEXT_DISPLAY_V2_H
