#ifndef TextDisplayV2_h
#define TextDisplayV2_h

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>

// Display resolution
#define LCD_WIDTH 240
#define LCD_HEIGHT 240
#define LCD_CENTER_X (LCD_WIDTH / 2)
#define LCD_CENTER_Y (LCD_HEIGHT / 2)

// Colors
#define ST77XX_BLACK 0x0000
#define ST77XX_WHITE 0xFFFF

enum class DisplayModeV2 {
    NONE,
    MESSAGE,
    SELECTION,
    HEAD_TO_HEAD,
    COLOR_SELECTION,
    QR_CODE
};

/**
 * TextDisplayV2
 *
 * UI manager for the ST7789 240x240 Color IPS LCD over hardware SPI.
 *
 * Responsibilities:
 * - Render centered messages, selection screens, head-to-head leaderboards, and color selection readouts.
 * - Render packed 1-bit-per-module QR codes with horizontal run merging and optional multi-page footers.
 * - Convert 16-bit HSV hues to RGB565 and 8-bit RGB hex strings for unified color identity.
 * - Cache rendered screen state to avoid redundant SPI redraws and support partial region updates.
 */
class TextDisplayV2
{
  public:
    TextDisplayV2(int cs, int dc, int res, int blk);
    void begin();
    void print(const char* message, uint16_t hue = 0xFFFF);
    void printSelectionScreen(const char* selectionTitle, const char* selectionItem, uint16_t hue = 0xFFFF);
    void printColorSelectionScreen(const char* title, uint16_t hue);
    void printHeadToHeadScreen(const char* p1Place, const std::string* p1Name, uint16_t p1Hue, const char* p2Place, const std::string* p2Name, uint16_t p2Hue);
    void drawQRCode(const uint8_t* packedBits, int modules, uint8_t pageIndex = 0, uint8_t pageCount = 1);

    // Color conversion utilities
    static uint16_t colorHSVtoRGB565(uint16_t hue);
    static void colorHSVtoRGB888(uint16_t hue, uint8_t& outR, uint8_t& outG, uint8_t& outB);

  private:
    Adafruit_ST7789 _display;
    int _blkPin;

    // State tracking
    DisplayModeV2 _currentMode;
    char _lastMessage[32];
    char _lastTitle[32];
    char _lastItem[32];
    uint16_t _lastHue;

    // Head-to-Head state tracking
    char _lastP1Place[16];
    const std::string* _lastP1Name;
    uint16_t _lastP1Hue;
    char _lastP2Place[16];
    const std::string* _lastP2Name;
    uint16_t _lastP2Hue;

    // QR code state tracking
    int _lastQrModules;
    uint8_t _lastQrPageIndex;
    uint8_t _lastQrPageCount;
    uint32_t _lastQrHash;

    void eraseOldTextBoundingBox(const char* text);
    void eraseAlignedPlaceAndNameBoundingBox(const char* place, const char* name, const GFXfont* nameFont, const GFXfont* placeFont, int16_t baseCenterY);
    void drawAlignedPlaceAndName(const char* place, const char* name, uint16_t color, const GFXfont* nameFont, const GFXfont* placeFont, int16_t baseCenterY, int16_t& outY, uint16_t& outH);
    void drawSelectionTitle(const char* title);
    void drawSelectionItem(const char* item, uint16_t color, int16_t& itemY, uint16_t& itemH);
    void drawSelectionArrows(int16_t itemY, uint16_t itemH);
    void drawArrow(int x, int y, bool up, uint16_t color);
    void drawCenteredText(const char* text, const GFXfont* font, uint16_t color, int16_t baselineY, int16_t* outX = nullptr, uint16_t* outW = nullptr, uint16_t* outH = nullptr);
    static uint32_t computeBitmapHash(const uint8_t* packedBits, size_t byteLen);
    static bool isQrModuleDark(const uint8_t* packedBits, int modules, int x, int y);
    static uint16_t hueToDegrees(uint16_t hue);
    static void colorHSVtoRGBFloat(uint16_t hue, float& outR, float& outG, float& outB);
};

#endif
