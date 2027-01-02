#include "TextDisplayV2.h"

TextDisplayV2::TextDisplayV2(int cs, int dc, int res, int blk)
    : captured_hue(0xFFFF),
      colorSelection_called(false),
      colorSelection_callCount(0),
      captured_colorSelectionHue(0),
      qrCode_called(false),
      qrCode_callCount(0),
      captured_qrModules(0),
      captured_qrPageIndex(0),
      captured_qrPageCount(0),
      captured_qrBitsPtr(nullptr) {
    // Constructor can be empty for the mock
}

void TextDisplayV2::begin() {
    // Begin can be empty for the mock
}

void TextDisplayV2::print(const char* message, uint16_t hue) {
    captured_message = message;
    captured_hue = hue;
}

void TextDisplayV2::printSelectionScreen(const char* selectionTitle, const char* selectionItem, uint16_t hue) {
    captured_title = selectionTitle;
    captured_item = selectionItem;
    captured_hue = hue;
}

void TextDisplayV2::printColorSelectionScreen(const char* title, uint16_t hue) {
    colorSelection_called = true;
    colorSelection_callCount++;
    captured_colorSelectionTitle = title;
    captured_colorSelectionHue = hue;
    captured_title = title;
    captured_hue = hue;
}

void TextDisplayV2::printHeadToHeadScreen(const char* p1Place, const std::string* p1Name, uint16_t p1Hue, const char* p2Place, const std::string* p2Name, uint16_t p2Hue) {
    if (p1Name) captured_p1Name = *p1Name;
    if (p2Name) captured_p2Name = *p2Name;
    captured_p1Place = p1Place;
    captured_p1Hue = p1Hue;
    captured_p2Place = p2Place;
    captured_p2Hue = p2Hue;
}

void TextDisplayV2::drawQRCode(const uint8_t* packedBits, int modules, uint8_t pageIndex, uint8_t pageCount) {
    qrCode_called = true;
    qrCode_callCount++;
    captured_qrBitsPtr = packedBits;
    captured_qrModules = modules;
    captured_qrPageIndex = pageIndex;
    captured_qrPageCount = pageCount;
}
