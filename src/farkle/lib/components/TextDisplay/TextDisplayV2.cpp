#include "TextDisplayV2.h"
#include "GameConstants.h"
#include <Fonts/FreeSans18pt7b.h>
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSans9pt7b.h>
#include <math.h>
#include <cstdio>
#include <cstring>

// Arrow geometry
#define ARROW_WIDTH 20
#define ARROW_HEIGHT 12
#define ARROW_SPACING 15

// Shared screen layout
#define SCREEN_TITLE_Y 40

// Color selection screen layout
#define COLOR_SCREEN_DYNAMIC_TOP_Y 70
#define COLOR_SCREEN_DEG_Y 132
#define COLOR_SCREEN_HEX_Y 182
#define COLOR_DEGREE_CIRCLE_RADIUS 3
#define COLOR_DEGREE_CIRCLE_OFFSET_X 6
#define COLOR_DEGREE_CIRCLE_OFFSET_Y 4
#define COLOR_HUE_DEGREES_MAX 360u
#define COLOR_HUE_HALF_STEP 32768u
#define COLOR_DEG_BUFFER_SIZE 8
#define COLOR_HEX_BUFFER_SIZE 10

// HSV to RGB conversion constants
#define HSV_HUE_MAX_FLOAT 65535.0f
#define HSV_DEGREES_MAX_FLOAT 360.0f
#define HSV_SEXTANT_DEGREES 60.0f
#define RGB888_CHANNEL_MAX_FLOAT 255.0f
#define RGB565_RB_MAX_FLOAT 31.0f
#define RGB565_G_MAX_FLOAT 63.0f

// QR code layout
#define QR_MIN_QUIET_PX 6
#define QR_PAGE_FOOTER_HEIGHT_PX 18
#define QR_FOOTER_BASELINE_OFFSET_PX 4
#define QR_FOOTER_BUFFER_SIZE 12
#define QR_BITS_PER_BYTE 8
#define QR_BYTE_SHIFT 3
#define QR_BIT_MASK 7

// FNV-1a 32-bit hash constants
#define FNV1A_OFFSET_BASIS 2166136261u
#define FNV1A_PRIME 16777619u

TextDisplayV2::TextDisplayV2(int cs, int dc, int res, int blk)
    : _display(cs, dc, res),
      _blkPin(blk),
      _currentMode(DisplayModeV2::NONE),
      _lastHue(0xFFFF),
      _lastQrModules(0),
      _lastQrPageIndex(0),
      _lastQrPageCount(0),
      _lastQrHash(0)
{
    _lastMessage[0] = '\0';
    _lastTitle[0] = '\0';
    _lastItem[0] = '\0';
    _lastP1Place[0] = '\0';
    _lastP1Name = nullptr;
    _lastP1Hue = 0xFFFF;
    _lastP2Place[0] = '\0';
    _lastP2Name = nullptr;
    _lastP2Hue = 0xFFFF;
}

void TextDisplayV2::begin() {
  Serial.println("    TEXTV2: Initializing ST7789 LCD...");

  if (_blkPin >= 0) {
      pinMode(_blkPin, OUTPUT);
      digitalWrite(_blkPin, HIGH); // Backlight 100%
  }

  _display.init(240, 240); // Standard init for 240x240 IPS
  _display.setRotation(2); // Adjust rotation as needed for hardware orientation
  _display.fillScreen(ST77XX_BLACK);

  Serial.println("    TEXTV2: Init complete.");
}

void TextDisplayV2::print(const char* message, uint16_t hue)
{
    if (_currentMode == DisplayModeV2::MESSAGE && strcmp(_lastMessage, message) == 0 && _lastHue == hue) {
        return;
    }

    _display.setFont(&FreeSans18pt7b);

    if (_currentMode == DisplayModeV2::MESSAGE) {
        eraseOldTextBoundingBox(_lastMessage);
    } else {
        _display.fillScreen(ST77XX_BLACK);
    }

    _currentMode = DisplayModeV2::MESSAGE;
    strncpy(_lastMessage, message, sizeof(_lastMessage) - 1);
    _lastMessage[sizeof(_lastMessage) - 1] = '\0';
    _lastHue = hue;

    uint16_t textColor = (hue == 0xFFFF) ? ST77XX_WHITE : colorHSVtoRGB565(hue);
    _display.setTextColor(textColor);

    int16_t x1, y1;
    uint16_t w, h;
    _display.getTextBounds(message, 0, 0, &x1, &y1, &w, &h);

    int16_t x = LCD_CENTER_X - (w / 2);
    int16_t y = LCD_CENTER_Y + (h / 2); // FreeType fonts draw from baseline, so we adjust Y down

    _display.setCursor(x, y);
    _display.print(message);
}

void TextDisplayV2::printSelectionScreen(const char* selectionTitle, const char* selectionItem, uint16_t hue)
{
    if (_currentMode == DisplayModeV2::SELECTION &&
        strcmp(_lastTitle, selectionTitle) == 0 &&
        strcmp(_lastItem, selectionItem) == 0 &&
        _lastHue == hue) {
        return;
    }

    _display.setFont(&FreeSans18pt7b);

    bool titleChanged = strcmp(_lastTitle, selectionTitle) != 0;
    bool modeChanged = _currentMode != DisplayModeV2::SELECTION;
    bool needsFullRedraw = modeChanged || titleChanged;

    if (!needsFullRedraw) {
        eraseOldTextBoundingBox(_lastItem);
    } else {
        _display.fillScreen(ST77XX_BLACK);
    }

    _currentMode = DisplayModeV2::SELECTION;
    strncpy(_lastTitle, selectionTitle, sizeof(_lastTitle) - 1);
    _lastTitle[sizeof(_lastTitle) - 1] = '\0';
    strncpy(_lastItem, selectionItem, sizeof(_lastItem) - 1);
    _lastItem[sizeof(_lastItem) - 1] = '\0';
    _lastHue = hue;

    uint16_t itemColor = (hue == 0xFFFF) ? ST77XX_WHITE : colorHSVtoRGB565(hue);
    int16_t itemY;
    uint16_t itemH;

    if (needsFullRedraw) {
        drawSelectionTitle(selectionTitle);
    }

    drawSelectionItem(selectionItem, itemColor, itemY, itemH);

    if (needsFullRedraw) {
        drawSelectionArrows(itemY, itemH);
    }
}

void TextDisplayV2::printColorSelectionScreen(const char* title, uint16_t hue)
{
    if (_currentMode == DisplayModeV2::COLOR_SELECTION &&
        strcmp(_lastTitle, title) == 0 &&
        _lastHue == hue) {
        return;
    }

    bool needsFullRedraw = (_currentMode != DisplayModeV2::COLOR_SELECTION) ||
                           (strcmp(_lastTitle, title) != 0);

    if (needsFullRedraw) {
        _display.fillScreen(ST77XX_BLACK);
    } else {
        _display.fillRect(0, COLOR_SCREEN_DYNAMIC_TOP_Y, LCD_WIDTH, LCD_HEIGHT - COLOR_SCREEN_DYNAMIC_TOP_Y, ST77XX_BLACK);
    }

    _currentMode = DisplayModeV2::COLOR_SELECTION;
    strncpy(_lastTitle, title, sizeof(_lastTitle) - 1);
    _lastTitle[sizeof(_lastTitle) - 1] = '\0';
    _lastHue = hue;

    if (needsFullRedraw) {
        drawCenteredText(title, &FreeSans12pt7b, ST77XX_WHITE, SCREEN_TITLE_Y);
    }

    // Always treat hue as a real HSV hue (never the 0xFFFF white sentinel).
    uint16_t hueColor = colorHSVtoRGB565(hue);

    // Format rounded Hue in degrees (0..359)
    char degStr[COLOR_DEG_BUFFER_SIZE];
    snprintf(degStr, sizeof(degStr), "%u", hueToDegrees(hue));

    int16_t degX = 0;
    uint16_t degW = 0, degH = 0;
    drawCenteredText(degStr, &FreeSans18pt7b, hueColor, COLOR_SCREEN_DEG_Y, &degX, &degW, &degH);

    // Draw a small degree circle to the upper-right of the last digit (FreeSans18pt7b is 7-bit ASCII)
    int16_t circleX = degX + degW + COLOR_DEGREE_CIRCLE_OFFSET_X;
    int16_t circleY = COLOR_SCREEN_DEG_Y - degH + COLOR_DEGREE_CIRCLE_OFFSET_Y;
    _display.drawCircle(circleX, circleY, COLOR_DEGREE_CIRCLE_RADIUS, hueColor);

    // Format standard 0-255 #RRGGBB hex string underneath
    uint8_t r8, g8, b8;
    colorHSVtoRGB888(hue, r8, g8, b8);
    char hexStr[COLOR_HEX_BUFFER_SIZE];
    snprintf(hexStr, sizeof(hexStr), "#%02X%02X%02X", r8, g8, b8);

    drawCenteredText(hexStr, &FreeSans12pt7b, hueColor, COLOR_SCREEN_HEX_Y);
}

void TextDisplayV2::printHeadToHeadScreen(const char* p1Place, const std::string* p1Name, uint16_t p1Hue, const char* p2Place, const std::string* p2Name, uint16_t p2Hue)
{
    if (!p1Name || !p2Name) return;

    if (_currentMode == DisplayModeV2::HEAD_TO_HEAD &&
        strcmp(_lastP1Place, p1Place) == 0 &&
        _lastP1Name == p1Name &&
        _lastP1Hue == p1Hue &&
        strcmp(_lastP2Place, p2Place) == 0 &&
        _lastP2Name == p2Name &&
        _lastP2Hue == p2Hue) {
        return;
    }

    bool p1Changed = (strcmp(_lastP1Place, p1Place) != 0) || (_lastP1Name != p1Name) || (_lastP1Hue != p1Hue);
    bool p2Changed = (strcmp(_lastP2Place, p2Place) != 0) || (_lastP2Name != p2Name) || (_lastP2Hue != p2Hue);
    bool modeChanged = _currentMode != DisplayModeV2::HEAD_TO_HEAD;

    if (modeChanged) {
        _display.fillScreen(ST77XX_BLACK);
    } else {
        if (p1Changed && _lastP1Name != nullptr) {
            eraseAlignedPlaceAndNameBoundingBox(_lastP1Place, _lastP1Name->c_str(), &FreeSans18pt7b, &FreeSans12pt7b, LCD_HEIGHT / 4);
        }
        if (p2Changed && _lastP2Name != nullptr) {
            eraseAlignedPlaceAndNameBoundingBox(_lastP2Place, _lastP2Name->c_str(), &FreeSans12pt7b, &FreeSans9pt7b, (LCD_HEIGHT / 4) * 3);
            // Re-draw arrows when p2 changes because its bounding box erase might clip them
            // Or we just rely on drawSelectionArrows redrawing cleanly. Let's let the helper redraw it below.
        }
    }

    _currentMode = DisplayModeV2::HEAD_TO_HEAD;
    strncpy(_lastP1Place, p1Place, sizeof(_lastP1Place) - 1); _lastP1Place[sizeof(_lastP1Place) - 1] = '\0';
    _lastP1Name = p1Name;
    _lastP1Hue = p1Hue;
    strncpy(_lastP2Place, p2Place, sizeof(_lastP2Place) - 1); _lastP2Place[sizeof(_lastP2Place) - 1] = '\0';
    _lastP2Name = p2Name;
    _lastP2Hue = p2Hue;

    uint16_t c1 = (p1Hue == 0xFFFF) ? ST77XX_WHITE : colorHSVtoRGB565(p1Hue);
    uint16_t c2 = (p2Hue == 0xFFFF) ? ST77XX_WHITE : colorHSVtoRGB565(p2Hue);

    int16_t dummyY;
    uint16_t dummyH;

    if (modeChanged || p1Changed) {
        drawAlignedPlaceAndName(p1Place, p1Name->c_str(), c1, &FreeSans18pt7b, &FreeSans12pt7b, LCD_HEIGHT / 4, dummyY, dummyH);
    }

    if (modeChanged || p2Changed) {
        int16_t p2Y;
        uint16_t p2H;
        drawAlignedPlaceAndName(p2Place, p2Name->c_str(), c2, &FreeSans12pt7b, &FreeSans9pt7b, (LCD_HEIGHT / 4) * 3, p2Y, p2H);
        drawSelectionArrows(p2Y, p2H);
    }
}

void TextDisplayV2::drawQRCode(const uint8_t* packedBits, int modules, uint8_t pageIndex, uint8_t pageCount)
{
    if (packedBits == nullptr || modules <= 0 || pageCount == 0) {
        return;
    }

    const size_t totalBits = static_cast<size_t>(modules) * static_cast<size_t>(modules);
    const size_t byteLen = (totalBits + (QR_BITS_PER_BYTE - 1)) / QR_BITS_PER_BYTE;
    const uint32_t hash = computeBitmapHash(packedBits, byteLen);

    if (_currentMode == DisplayModeV2::QR_CODE &&
        _lastQrModules == modules &&
        _lastQrPageIndex == pageIndex &&
        _lastQrPageCount == pageCount &&
        _lastQrHash == hash) {
        return;
    }

    const bool showFooter = (pageCount > 1);
    const int canvasH = showFooter ? (LCD_HEIGHT - QR_PAGE_FOOTER_HEIGHT_PX) : LCD_HEIGHT;
    const int availW = LCD_WIDTH - (2 * QR_MIN_QUIET_PX);
    const int availH = canvasH - (2 * QR_MIN_QUIET_PX);
    const int minAvail = (availW < availH) ? availW : availH;
    const int scale = minAvail / modules;
    if (scale < 1) {
        return;
    }

    const int qrPx = modules * scale;
    const int originX = (LCD_WIDTH - qrPx) / 2;
    const int originY = (canvasH - qrPx) / 2;

    _display.fillScreen(ST77XX_WHITE);

    for (int y = 0; y < modules; y++) {
        int x = 0;
        while (x < modules) {
            if (!isQrModuleDark(packedBits, modules, x, y)) {
                x++;
                continue;
            }
            const int runStart = x;
            while (x < modules && isQrModuleDark(packedBits, modules, x, y)) {
                x++;
            }
            const int runLen = x - runStart;
            _display.fillRect(originX + (runStart * scale), originY + (y * scale), runLen * scale, scale, ST77XX_BLACK);
        }
    }

    if (showFooter) {
        char footerStr[QR_FOOTER_BUFFER_SIZE];
        snprintf(footerStr, sizeof(footerStr), "%u / %u", static_cast<unsigned>(pageIndex) + 1u, static_cast<unsigned>(pageCount));
        drawCenteredText(footerStr, &FreeSans9pt7b, ST77XX_BLACK, LCD_HEIGHT - QR_FOOTER_BASELINE_OFFSET_PX);
    }

    _currentMode = DisplayModeV2::QR_CODE;
    _lastQrModules = modules;
    _lastQrPageIndex = pageIndex;
    _lastQrPageCount = pageCount;
    _lastQrHash = hash;
}

uint32_t TextDisplayV2::computeBitmapHash(const uint8_t* packedBits, size_t byteLen) {
    uint32_t hash = FNV1A_OFFSET_BASIS;
    for (size_t i = 0; i < byteLen; i++) {
        hash ^= static_cast<uint32_t>(packedBits[i]);
        hash *= FNV1A_PRIME;
    }
    return hash;
}

bool TextDisplayV2::isQrModuleDark(const uint8_t* packedBits, int modules, int x, int y) {
    const size_t bitIdx = (static_cast<size_t>(y) * static_cast<size_t>(modules)) + static_cast<size_t>(x);
    return ((packedBits[bitIdx >> QR_BYTE_SHIFT] >> (bitIdx & QR_BIT_MASK)) & 1u) != 0;
}

void TextDisplayV2::eraseOldTextBoundingBox(const char* text) {
    int16_t oldX1, oldY1;
    uint16_t oldW, oldH;
    _display.getTextBounds(text, 0, 0, &oldX1, &oldY1, &oldW, &oldH);
    int16_t oldX = LCD_CENTER_X - (oldW / 2);
    int16_t oldY = LCD_CENTER_Y + (oldH / 2);
    _display.fillRect(oldX + oldX1, oldY + oldY1, oldW, oldH, ST77XX_BLACK);
}

void TextDisplayV2::eraseAlignedPlaceAndNameBoundingBox(const char* place, const char* name, const GFXfont* nameFont, const GFXfont* placeFont, int16_t baseCenterY) {
    int16_t nameX1, nameY1, placeX1, placeY1;
    uint16_t nameW, nameH, placeW, placeH;

    _display.setFont(nameFont);
    _display.getTextBounds(name, 0, 0, &nameX1, &nameY1, &nameW, &nameH);

    _display.setFont(placeFont);
    _display.getTextBounds(place, 0, 0, &placeX1, &placeY1, &placeW, &placeH);

    int16_t nameX = LCD_CENTER_X - (nameW / 2);
    int16_t nameY = baseCenterY + (nameH / 2); // Baseline for name

    // Erase Name
    _display.fillRect(nameX + nameX1, nameY + nameY1, nameW, nameH, ST77XX_BLACK);

    int16_t placeX = nameX; // Left aligned with name
    int16_t placeY = nameY - nameH - 5; // Above the name bounding box

    // Erase Place
    _display.fillRect(placeX + placeX1, placeY + placeY1, placeW, placeH, ST77XX_BLACK);
}

void TextDisplayV2::drawAlignedPlaceAndName(const char* place, const char* name, uint16_t color, const GFXfont* nameFont, const GFXfont* placeFont, int16_t baseCenterY, int16_t& outY, uint16_t& outH) {
    int16_t nameX1, nameY1, placeX1, placeY1;
    uint16_t nameW, nameH, placeW, placeH;

    _display.setFont(nameFont);
    _display.getTextBounds(name, 0, 0, &nameX1, &nameY1, &nameW, &nameH);

    _display.setFont(placeFont);
    _display.getTextBounds(place, 0, 0, &placeX1, &placeY1, &placeW, &placeH);

    int16_t nameX = LCD_CENTER_X - (nameW / 2);
    int16_t nameY = baseCenterY + (nameH / 2);

    int16_t placeX = nameX; // Left aligned with name
    int16_t placeY = nameY - nameH - 5; // 5px padding above name

    _display.setTextColor(color);

    // Draw Place
    _display.setFont(placeFont);
    _display.setCursor(placeX, placeY);
    _display.print(place);

    // Draw Name
    _display.setFont(nameFont);
    _display.setCursor(nameX, nameY);
    _display.print(name);

    // For bounding arrows around this block, we treat the block's center/bounds based on the name
    // since the arrows surround the central element
    outY = nameY;
    outH = nameH + placeH + 5; // total block height approximation
}

void TextDisplayV2::drawCenteredText(const char* text, const GFXfont* font, uint16_t color, int16_t baselineY, int16_t* outX, uint16_t* outW, uint16_t* outH) {
    if (font != nullptr) {
        _display.setFont(font);
    }
    int16_t x1, y1;
    uint16_t w, h;
    _display.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
    int16_t x = LCD_CENTER_X - (w / 2);
    _display.setTextColor(color);
    _display.setCursor(x, baselineY);
    _display.print(text);

    if (outX) *outX = x;
    if (outW) *outW = w;
    if (outH) *outH = h;
}

uint16_t TextDisplayV2::hueToDegrees(uint16_t hue) {
    return static_cast<uint16_t>((((static_cast<uint32_t>(hue) * COLOR_HUE_DEGREES_MAX) + COLOR_HUE_HALF_STEP) / HUE_MAX_16BIT) % COLOR_HUE_DEGREES_MAX);
}

void TextDisplayV2::drawSelectionTitle(const char* title) {
    drawCenteredText(title, nullptr, ST77XX_WHITE, SCREEN_TITLE_Y);
}

void TextDisplayV2::drawSelectionItem(const char* item, uint16_t color, int16_t& itemY, uint16_t& itemH) {
    int16_t x1, y1;
    uint16_t w;
    _display.getTextBounds(item, 0, 0, &x1, &y1, &w, &itemH);
    int16_t itemX = LCD_CENTER_X - (w / 2);
    itemY = LCD_CENTER_Y + (itemH / 2); // Center vertically
    _display.setTextColor(color);
    _display.setCursor(itemX, itemY);
    _display.print(item);
}

void TextDisplayV2::drawSelectionArrows(int16_t itemY, uint16_t itemH) {
    // Offset slightly higher for the top arrow to cover the place text as well
    int upArrowY = itemY - itemH - ARROW_SPACING + 5;
    int downArrowY = itemY + ARROW_SPACING;

    drawArrow(LCD_CENTER_X, upArrowY, true, ST77XX_WHITE);
    drawArrow(LCD_CENTER_X, downArrowY, false, ST77XX_WHITE);
}

void TextDisplayV2::drawArrow(int x, int y, bool up, uint16_t color) {
    int halfW = ARROW_WIDTH / 2;
    int halfH = ARROW_HEIGHT / 2;
    int thickness = 3;

    if (up) {
        for (int i = 0; i < thickness; i++) {
            // Tip (x, y-halfH+i), Left (x-halfW, y+halfH+i), Right (x+halfW, y+halfH+i)
            _display.drawLine(x - halfW, y + halfH + i, x, y - halfH + i, color);
            _display.drawLine(x + halfW, y + halfH + i, x, y - halfH + i, color);
        }
    } else {
        for (int i = 0; i < thickness; i++) {
            // Tip (x, y+halfH-i), Left (x-halfW, y-halfH-i), Right (x+halfW, y-halfH-i)
            _display.drawLine(x - halfW, y - halfH - i, x, y + halfH - i, color);
            _display.drawLine(x + halfW, y - halfH - i, x, y + halfH - i, color);
        }
    }
}

void TextDisplayV2::colorHSVtoRGBFloat(uint16_t hue, float& outR, float& outG, float& outB) {
    // Basic conversion from hue (0-65535) to normalized RGB with max saturation & value.
    float h = (hue / HSV_HUE_MAX_FLOAT) * HSV_DEGREES_MAX_FLOAT;
    float c = 1.0f;
    float x = c * (1.0f - fabs(fmod(h / HSV_SEXTANT_DEGREES, 2.0f) - 1.0f));

    if (h < HSV_SEXTANT_DEGREES) { outR = c; outG = x; outB = 0; }
    else if (h < 2.0f * HSV_SEXTANT_DEGREES) { outR = x; outG = c; outB = 0; }
    else if (h < 3.0f * HSV_SEXTANT_DEGREES) { outR = 0; outG = c; outB = x; }
    else if (h < 4.0f * HSV_SEXTANT_DEGREES) { outR = 0; outG = x; outB = c; }
    else if (h < 5.0f * HSV_SEXTANT_DEGREES) { outR = x; outG = 0; outB = c; }
    else { outR = c; outG = 0; outB = x; }
}

uint16_t TextDisplayV2::colorHSVtoRGB565(uint16_t hue) {
    float r = 0, g = 0, b = 0;
    colorHSVtoRGBFloat(hue, r, g, b);

    uint8_t R5 = static_cast<uint8_t>(r * RGB565_RB_MAX_FLOAT);
    uint8_t G6 = static_cast<uint8_t>(g * RGB565_G_MAX_FLOAT);
    uint8_t B5 = static_cast<uint8_t>(b * RGB565_RB_MAX_FLOAT);

    return (R5 << 11) | (G6 << 5) | B5;
}

void TextDisplayV2::colorHSVtoRGB888(uint16_t hue, uint8_t& outR, uint8_t& outG, uint8_t& outB) {
    float r = 0, g = 0, b = 0;
    colorHSVtoRGBFloat(hue, r, g, b);

    outR = static_cast<uint8_t>(roundf(r * RGB888_CHANNEL_MAX_FLOAT));
    outG = static_cast<uint8_t>(roundf(g * RGB888_CHANNEL_MAX_FLOAT));
    outB = static_cast<uint8_t>(roundf(b * RGB888_CHANNEL_MAX_FLOAT));
}
