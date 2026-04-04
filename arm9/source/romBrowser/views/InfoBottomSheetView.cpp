#include "common.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <nds/system.h>
#include "core/math/ColorConverter.h"
#include "core/Environment.h"
#include "core/StringUtil.h"
#include "core/mini-printf.h"
#include "fat/Directory.h"
#include "fat/File.h"
#include "gui/GraphicsContext.h"
#include "gui/IVramManager.h"
#include "gui/OamBuilder.h"
#include "gui/VramContext.h"
#include "gui/input/InputProvider.h"
#include "gui/input/TouchEvent.h"
#include "gui/palette/DirectPalette.h"
#include "logger/DebugLogFile.h"
#include "picoLoaderBootstrap.h"
#include "rtcIpc.h"
#include "firmwareIpcClient.h"
#include "firmwareIpc.h"
#include "services/Localization/Localization.h"
#include "themes/FontType.h"
#include "themes/IFontRepository.h"
#include "themes/material/MaterialColorScheme.h"
#include "sharedMemory.h"
#include "../IRomBrowserController.h"
#include "InfoBottomSheetView.h"

#define TITLE_LABEL_X            15
#define TITLE_LABEL_Y             8
#define INFO_LEFT_LABEL_X        16
#define INFO_RIGHT_LABEL_X      132
#define INFO_FIRST_LABEL_Y       30
#define INFO_LINE_SPACING        12
#define INFO_GAP                  8
#define PAGE_LEFT_LABEL_X        16
#define PAGE_VALUE_LABEL_X      110
#define PAGE_LINE_SPACING        14
#define AUX_TITLE_LABEL_X       108
#define AUX_TITLE_LABEL_Y         8
#define DEBUG_STATUS_LABEL_Y     30
#define DEBUG_VALUE_LABEL_X      92
#define DEBUG_OPTION_LABEL_Y     46
#define LOG_FILES_SUMMARY_LABEL_Y 30
#define LOG_FILES_LINE1_LABEL_Y   50
#define WIFI_LIST_LINE1_LABEL_Y   42
#define VIEWER_FILE_LABEL_X      16
#define VIEWER_FILE_LABEL_Y      28
#define VIEWER_META_LABEL_X      16
#define VIEWER_META_LABEL_Y      40
#define VIEWER_LINE1_LABEL_Y     56

#define STARTUP_HINT_TEXT_X     125
#define STARTUP_HINT_TEXT_W     126
#define STARTUP_HINT_LINE1_Y     9
#define STARTUP_HINT_LINE_SPACING 10

namespace
{
constexpr u32 kMaxLogReadBytes = 16 * 1024;
constexpr int kClockRefreshIntervalFrames = 30;
constexpr int kDeferredFirmwareWriteFrames = 12;
constexpr char16_t kUnknownText[] = u"Unknown";
constexpr int kColorPickerGridPanelX = 22;
constexpr int kColorPickerGridPanelY = 28;
constexpr int kColorPickerGridPanelW = 120;
constexpr int kColorPickerGridPanelH = 120;
constexpr int kColorPickerGridX = 32;
constexpr int kColorPickerGridY = 40;
constexpr int kColorPickerCellStrideX = 28;
constexpr int kColorPickerCellStrideY = 28;
constexpr int kColorPickerNameX = 150;
constexpr int kColorPickerNameY = 36;
constexpr int kColorPickerPreviewX = 184;
constexpr int kColorPickerPreviewY = 70;
constexpr int kColorPickerPreviewPanelW = 32;
constexpr int kColorPickerPreviewPanelH = 32;
constexpr int kColorPickerSwatchW = 16;
constexpr int kColorPickerSwatchH = 16;
constexpr int kColorPickerSwatchTileBytes = (kColorPickerSwatchW * kColorPickerSwatchH) >> 1;
constexpr int kColorPickerPreviewPanelTileBytes = (kColorPickerPreviewPanelW * kColorPickerPreviewPanelH) >> 1;

struct DsColor
{
    u8 r, g, b;
};

static constexpr DsColor kPickerDsColors[16] =
{
    { 106, 135, 155 },
    { 168,  82,  19 },
    { 222,  16,  16 },
    { 248, 152, 248 },
    { 248, 120,  32 },
    { 248, 224,  16 },
    { 184, 248,  24 },
    {   0, 248,   0 },
    {   0, 152, 104 },
    {  88, 224, 144 },
    {   0, 184, 248 },
    {   0, 104, 240 },
    {   0,   0, 168 },
    { 104,  24, 168 },
    { 200,  24, 200 },
    { 248,   0, 168 },
};

static constexpr const char* kPickerColorNames[16] =
{
    "Greyish blue", "Brown", "Red", "Light pink",
    "Orange", "Yellow", "Lime", "Light green",
    "Dark green", "Green-Blue", "Light blue", "Blue",
    "Dark blue", "Dark purple", "Light purple", "Dark pink"
};

static constexpr int kPickerGridToLang[6] = { 1, 3, 2, 5, 4, 0 };
static constexpr int kWifiDetailSsidLineIndex = 0;
static constexpr int kWifiDetailWepKeyLineIndex = 1;
static constexpr int kWifiDetailAutoIpLineIndex = 2;
static constexpr int kWifiDetailIpAddressLineIndex = 3;
static constexpr int kWifiDetailGatewayLineIndex = 4;
static constexpr int kWifiDetailSubnetMaskLineIndex = 5;
static constexpr int kWifiDetailAutoDnsLineIndex = 6;
static constexpr int kWifiDetailPrimaryDnsLineIndex = 7;
static constexpr int kWifiDetailSecondaryDnsLineIndex = 8;
static constexpr int kWifiDetailEraseLineIndex = 9;
static constexpr const char* kPickerLangNames[6] =
{
    "English", "Deutsch",
    "Francais", "Espanol",
    "Italiano", "Japanese"
};

int langToGrid(int langIndex)
{
    for (int i = 0; i < 6; i++)
    {
        if (kPickerGridToLang[i] == langIndex)
            return i;
    }
    return 0;
}

static void setSwatchTilePixel(u8* buf, int sprW, int x, int y, u8 c)
{
    int ti = (y >> 3) * (sprW >> 3) + (x >> 3);
    int off = ti * 32 + (y & 7) * 4 + ((x & 7) >> 1);
    if (x & 1) buf[off] = (buf[off] & 0x0F) | (c << 4);
    else        buf[off] = (buf[off] & 0xF0) | c;
}

static void fillSpriteRect(u8* buf, int sprW, int sprH, int left, int top, int right, int bottom, u8 c)
{
    const int clampedLeft = std::max(0, left);
    const int clampedTop = std::max(0, top);
    const int clampedRight = std::min(sprW, right);
    const int clampedBottom = std::min(sprH, bottom);

    for (int y = clampedTop; y < clampedBottom; y++)
    {
        for (int x = clampedLeft; x < clampedRight; x++)
            setSwatchTilePixel(buf, sprW, x, y, c);
    }
}

static void fillSpriteInset(u8* buf, int sprW, int sprH, int inset, u8 c)
{
    fillSpriteRect(buf, sprW, sprH, inset, inset, sprW - inset, sprH - inset, c);
}

static void strokeSprite(u8* buf, int sprW, int sprH, u8 c)
{
    fillSpriteRect(buf, sprW, sprH, 0, 0, sprW, 1, c);
    fillSpriteRect(buf, sprW, sprH, 0, sprH - 1, sprW, sprH, c);
    fillSpriteRect(buf, sprW, sprH, 0, 0, 1, sprH, c);
    fillSpriteRect(buf, sprW, sprH, sprW - 1, 0, sprW, sprH, c);
}

static Rgb<8, 8, 8> toRgb888(const DsColor& color)
{
    return Rgb<8, 8, 8>(color.r, color.g, color.b);
}

static void hideLabel(Label2DView& label) { label.SetPosition(-512, -512); }

template <size_t N>
static void hideLabels(std::array<Label2DView, N>& labels)
{
    for (auto& label : labels)
        hideLabel(label);
}

bool IsCurrentLogFileInUse(const char* fileName)
{
    if (!fileName || fileName[0] == 0 || !DebugLogFile::IsEnabled())
        return false;

    char currentFileName[32] = {};
    DebugLogFile::GetCurrentFileName(currentFileName, sizeof(currentFileName));
    return currentFileName[0] != 0 && strcmp(currentFileName, fileName) == 0;
}

bool IsLogFile(const char* fileName)
{
    if (!fileName)
        return false;

    const int nameLength = (int)strlen(fileName);
    if (nameLength < 8)
        return false;

    return strncmp(fileName, "LOG", 3) == 0
        && strcmp(fileName + nameLength - 4, ".txt") == 0;
}

static u8 bcdToDecimal(u8 bcd)
{
    return (u8)(((bcd >> 4) * 10) + (bcd & 0x0F));
}

static u8 decimalToBcd(int decimal)
{
    return (u8)((decimal / 10 << 4) | (decimal % 10));
}

static int positiveMod(int value, int modulus)
{
    const int result = value % modulus;
    return result < 0 ? result + modulus : result;
}

static int wrapValue(int value, int minValue, int maxValue)
{
    const int span = maxValue - minValue + 1;
    if (span <= 0)
        return minValue;

    while (value < minValue)
        value += span;
    while (value > maxValue)
        value -= span;
    return value;
}

static bool isLeapYear(int year)
{
    return (year % 4) == 0;
}

static int getDaysInMonth(int month, int year)
{
    switch (month)
    {
        case 2: return isLeapYear(year) ? 29 : 28;
        case 4:
        case 6:
        case 9:
        case 11:
            return 30;
        default:
            return 31;
    }
}

static int dayCountFromEpoch(int year, int month, int day)
{
    int totalDays = 0;
    for (int currentYear = 2000; currentYear < year; currentYear++)
        totalDays += isLeapYear(currentYear) ? 366 : 365;
    for (int currentMonth = 1; currentMonth < month; currentMonth++)
        totalDays += getDaysInMonth(currentMonth, year);
    return totalDays + day - 1;
}

static void formatDateValue(
    char* outText, u32 outTextLength, int day, int month, int year, int highlightedPart, bool highlightWhole)
{
    if (!outText || outTextLength == 0)
        return;

    switch (highlightedPart)
    {
        case 0:
            mini_snprintf(outText, outTextLength, "{%02d}/%02d/%04d", day, month, year);
            return;
        case 1:
            mini_snprintf(outText, outTextLength, "%02d/{%02d}/%04d", day, month, year);
            return;
        case 2:
            mini_snprintf(outText, outTextLength, "%02d/%02d/{%04d}", day, month, year);
            return;
        default:
            break;
    }

    if (highlightWhole)
        mini_snprintf(outText, outTextLength, "[%02d/%02d/%04d]", day, month, year);
    else
        mini_snprintf(outText, outTextLength, "%02d/%02d/%04d", day, month, year);
}

static void formatBirthdayValue(
    char* outText, u32 outTextLength, int day, int month, int highlightedPart, int focusedPart)
{
    if (!outText || outTextLength == 0)
        return;

    if (highlightedPart == 0)
    {
        mini_snprintf(outText, outTextLength, "{%02d}/%02d", day, month);
        return;
    }
    if (highlightedPart == 1)
    {
        mini_snprintf(outText, outTextLength, "%02d/{%02d}", day, month);
        return;
    }

    if (focusedPart == 0)
        mini_snprintf(outText, outTextLength, "[%02d]/%02d", day, month);
    else if (focusedPart == 1)
        mini_snprintf(outText, outTextLength, "%02d/[%02d]", day, month);
    else
        mini_snprintf(outText, outTextLength, "%02d/%02d", day, month);
}

static void formatTimeValue(
    char* outText, u32 outTextLength, int hour, int minute, int second, int highlightedPart, bool highlightWhole)
{
    if (!outText || outTextLength == 0)
        return;

    switch (highlightedPart)
    {
        case 0:
            mini_snprintf(outText, outTextLength, "{%02d}:%02d:%02d", hour, minute, second);
            return;
        case 1:
            mini_snprintf(outText, outTextLength, "%02d:{%02d}:%02d", hour, minute, second);
            return;
        case 2:
            mini_snprintf(outText, outTextLength, "%02d:%02d:{%02d}", hour, minute, second);
            return;
        default:
            break;
    }

    if (highlightWhole)
        mini_snprintf(outText, outTextLength, "[%02d:%02d:%02d]", hour, minute, second);
    else
        mini_snprintf(outText, outTextLength, "%02d:%02d:%02d", hour, minute, second);
}

static void appendTextChar(char* outText, u32 outTextLength, u32& outIndex, char ch)
{
    if (!outText || outTextLength == 0)
        return;

    if (outIndex + 1 < outTextLength)
        outText[outIndex++] = ch;
}

static int getIpOctetDigitValue(u8 value, int digitIndex)
{
    switch (digitIndex)
    {
        case 0: return value / 100;
        case 1: return (value / 10) % 10;
        default: return value % 10;
    }
}

static void setIpDigitsFromAddress(u8* outDigits, const u8* ip)
{
    if (!outDigits || !ip)
        return;

    for (int octet = 0; octet < 4; octet++)
    {
        outDigits[octet * 3 + 0] = (u8)getIpOctetDigitValue(ip[octet], 0);
        outDigits[octet * 3 + 1] = (u8)getIpOctetDigitValue(ip[octet], 1);
        outDigits[octet * 3 + 2] = (u8)getIpOctetDigitValue(ip[octet], 2);
    }
}

static int getIpOctetValueFromDigits(const u8* digits, int octetIndex)
{
    if (!digits || octetIndex < 0 || octetIndex >= 4)
        return 0;

    const int base = octetIndex * 3;
    return digits[base] * 100 + digits[base + 1] * 10 + digits[base + 2];
}

static void copyClampedIpDigitsToAddress(u8* outAddress, const u8* digits)
{
    if (!outAddress || !digits)
        return;

    for (int octet = 0; octet < 4; octet++)
    {
        const int value = std::min(getIpOctetValueFromDigits(digits, octet), 255);
        outAddress[octet] = (u8)value;
    }
}

static bool adjustIpDigitValue(u8* digits, int highlightedDigit, int delta)
{
    if (!digits || highlightedDigit < 0 || highlightedDigit >= 12 || delta == 0)
        return false;

    digits[highlightedDigit] = (u8)wrapValue((int)digits[highlightedDigit] + delta, 0, 9);
    return true;
}

static void formatEditableIpValue(
    char* outText, u32 outTextLength, const u8* ip, const u8* editDigits, int highlightedDigit, int focusedPart)
{
    if (!outText || outTextLength == 0 || !ip)
        return;

    if (editDigits && highlightedDigit >= 0 && highlightedDigit < 12)
    {
        u32 outIndex = 0;
        for (int octet = 0; octet < 4; octet++)
        {
            for (int digit = 0; digit < 3; digit++)
            {
                const int digitValue = editDigits[octet * 3 + digit];
                const int digitPosition = octet * 3 + digit;
                if (digitPosition == highlightedDigit)
                {
                    appendTextChar(outText, outTextLength, outIndex, '{');
                    appendTextChar(outText, outTextLength, outIndex, (char)('0' + digitValue));
                    appendTextChar(outText, outTextLength, outIndex, '}');
                }
                else
                {
                    appendTextChar(outText, outTextLength, outIndex, (char)('0' + digitValue));
                }
            }

            if (octet < 3)
                appendTextChar(outText, outTextLength, outIndex, '.');
        }

        outText[outIndex < outTextLength ? outIndex : outTextLength - 1] = '\0';
        return;
    }

    switch (focusedPart)
    {
        case 0:
            mini_snprintf(outText, outTextLength, "[%d].%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
            return;
        case 1:
            mini_snprintf(outText, outTextLength, "%d.[%d].%d.%d", ip[0], ip[1], ip[2], ip[3]);
            return;
        case 2:
            mini_snprintf(outText, outTextLength, "%d.%d.[%d].%d", ip[0], ip[1], ip[2], ip[3]);
            return;
        case 3:
            mini_snprintf(outText, outTextLength, "%d.%d.%d.[%d]", ip[0], ip[1], ip[2], ip[3]);
            return;
        default:
            break;
    }

    mini_snprintf(outText, outTextLength, "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
}

static void prefixToSubnetMask(u8 prefix, u8* outMask)
{
    if (!outMask)
        return;

    if (prefix > 32)
        prefix = 32;

    for (int i = 0; i < 4; i++)
    {
        const int bits = prefix >= 8 ? 8 : prefix;
        if (bits >= 8)
            outMask[i] = 0xFF;
        else if (bits > 0)
            outMask[i] = (u8)(0xFF << (8 - bits));
        else
            outMask[i] = 0x00;

        prefix = prefix >= 8 ? prefix - 8 : 0;
    }
}

static void formatEditableSubnetMaskValue(
    char* outText, u32 outTextLength, u8 prefix, bool highlightedWhole, bool focusedWhole)
{
    if (!outText || outTextLength == 0)
        return;

    u8 subnetMask[4];
    prefixToSubnetMask(prefix, subnetMask);

    if (highlightedWhole)
    {
        mini_snprintf(outText, outTextLength, "{%d.%d.%d.%d (/%d)}",
            subnetMask[0], subnetMask[1], subnetMask[2], subnetMask[3], prefix);
    }
    else if (focusedWhole)
    {
        mini_snprintf(outText, outTextLength, "[%d.%d.%d.%d (/%d)]",
            subnetMask[0], subnetMask[1], subnetMask[2], subnetMask[3], prefix);
    }
    else
    {
        mini_snprintf(outText, outTextLength, "%d.%d.%d.%d (/%d)",
            subnetMask[0], subnetMask[1], subnetMask[2], subnetMask[3], prefix);
    }
}

static bool isWifiIpLineIndex(int lineIndex)
{
    return lineIndex == kWifiDetailIpAddressLineIndex
        || lineIndex == kWifiDetailGatewayLineIndex
        || lineIndex == kWifiDetailPrimaryDnsLineIndex
        || lineIndex == kWifiDetailSecondaryDnsLineIndex;
}

static int getWifiAddressFocusSlotForLine(int lineIndex)
{
    switch (lineIndex)
    {
        case kWifiDetailIpAddressLineIndex: return 0;
        case kWifiDetailGatewayLineIndex: return 1;
        case kWifiDetailPrimaryDnsLineIndex: return 2;
        case kWifiDetailSecondaryDnsLineIndex: return 3;
        default: return -1;
    }
}

static void copyAsciiToUtf16(char16_t* outText, u32 outTextLength, const char* text)
{
    if (!outText || outTextLength == 0)
        return;
    u32 i = 0;
    for (; i + 1 < outTextLength && text && text[i] != 0; i++)
        outText[i] = (char16_t)(unsigned char)text[i];
    outText[i] = 0;
}

static void buildInfoLine(char16_t* outText, u32 outTextLength, const char16_t* label, const char16_t* value)
{
    if (!outText || outTextLength == 0)
        return;
    u32 idx = 0;
    if (label)
    {
        while (label[idx] != 0 && idx + 1 < outTextLength)
            outText[idx] = label[idx], idx++;
    }
    if (idx + 2 < outTextLength)
        outText[idx++] = ':', outText[idx++] = ' ';
    if (value)
    {
        for (u32 i = 0; value[i] != 0 && idx + 1 < outTextLength; i++)
            outText[idx++] = value[i];
    }
    outText[idx] = 0;
}

static void setInfoLineText(char16_t* outText, u32 outTextLength, const char16_t* text)
{
    if (!outText || outTextLength == 0)
        return;

    outText[0] = 0;
    if (outTextLength <= 2)
        return;

    outText[0] = ' ';
    outText[1] = ' ';
    StringUtil::Copy(outText + 2, text ? text : u"", outTextLength - 2);
}

static void setInfoLineText(char16_t* outText, u32 outTextLength, const char* text)
{
    if (!outText || outTextLength == 0)
        return;

    outText[0] = 0;
    if (outTextLength <= 2)
        return;

    outText[0] = ' ';
    outText[1] = ' ';
    StringUtil::Copy(outText + 2, text ? text : "", outTextLength - 2);
}

}

static const char16_t* getModeValueText() { return ((PicoLoaderBootDrive)(pload_getBootDrive() & ~PLOAD_BOOT_DRIVE_MULTIBOOT_FLAG)) == PLOAD_BOOT_DRIVE_DSI_SD ? u"DSi SD" : u"DLDI"; }
static const char16_t* getConsoleValueText() { return Environment::IsDsiMode() ? u"DSi / 3DS" : u"DS / DS Lite"; }
static const char16_t* getFirmwareColorText();
static const char16_t* getFirmwareLanguageText();
static const char* getBacklightLevelText(u8 level);
static int getUsrcheatSource();
static void copyUserNameFromFirmware(char16_t* outText, u32 outTextLength);
static void copyUserMessageFromFirmware(char16_t* outText, u32 outTextLength);
static void buildTouchLine(char16_t* outText, u32 outTextLength, int x, int y);

ColorPickerBottomSheetView::ColorPickerBottomSheetView(
    const MaterialColorScheme* materialColorScheme,
    const IFontRepository* fontRepository,
    int initialSelection)
    : _materialColorScheme(materialColorScheme)
    , _titleLabel(220, 16, 25, fontRepository->GetFont(FontType::Medium11))
    , _previewLabel(96, 16, 18, fontRepository->GetFont(FontType::Medium10))
{
    if (initialSelection >= 0 && initialSelection < kColorCount)
    {
        _cursorRow = initialSelection / kCols;
        _cursorCol = initialSelection % kCols;
    }

    _titleLabel.SetText("Select Color");
    const auto bgColor = _materialColorScheme->GetColor(md::sys::color::surfaceContainerLow);
    _titleLabel.SetBackgroundColor(bgColor);
    _titleLabel.SetForegroundColor(_materialColorScheme->onSurface);
    _previewLabel.SetHorizontalAlignment(Alignment::Center);
    _previewLabel.SetBackgroundColor(bgColor);

    AddChildTail(&_titleLabel);
    AddChildTail(&_previewLabel);

    RefreshLabels();
}

void ColorPickerBottomSheetView::RefreshLabels()
{
    const int sel = _cursorRow * kCols + _cursorCol;
    _previewLabel.SetText(kPickerColorNames[sel]);
    _previewLabel.SetForegroundColor(toRgb888(kPickerDsColors[sel]));
}

void ColorPickerBottomSheetView::InitVram(const VramContext& vramContext)
{
    BottomSheetView::InitVram(vramContext);

    auto* objVramManager = vramContext.GetObjVramManager();
    if (!objVramManager)
        return;

    u8 swatchFill[kColorPickerSwatchTileBytes];
    memset(swatchFill, 0, sizeof(swatchFill));
    fillSpriteInset(swatchFill, kColorPickerSwatchW, kColorPickerSwatchH, 2, 15);

    u8 swatchBorder[kColorPickerSwatchTileBytes];
    memset(swatchBorder, 0, sizeof(swatchBorder));
    strokeSprite(swatchBorder, kColorPickerSwatchW, kColorPickerSwatchH, 15);

    static constexpr int kColorPickerGridPanelTileBytes = (64 * 64) >> 1;
    u8 gridPanelFill[kColorPickerGridPanelTileBytes];
    memset(gridPanelFill, 0, sizeof(gridPanelFill));
    fillSpriteRect(gridPanelFill, 64, 64, 0, 0, 64, 64, 15);

    u8 gridPanelBorder[kColorPickerGridPanelTileBytes];
    memset(gridPanelBorder, 0, sizeof(gridPanelBorder));
    strokeSprite(gridPanelBorder, 64, 64, 15);

    u8 previewPanelFill[kColorPickerPreviewPanelTileBytes];
    memset(previewPanelFill, 0, sizeof(previewPanelFill));
    fillSpriteRect(previewPanelFill, kColorPickerPreviewPanelW, kColorPickerPreviewPanelH, 0, 0,
        kColorPickerPreviewPanelW, kColorPickerPreviewPanelH, 13);
    strokeSprite(previewPanelFill, kColorPickerPreviewPanelW, kColorPickerPreviewPanelH, 14);
    fillSpriteRect(previewPanelFill, kColorPickerPreviewPanelW, kColorPickerPreviewPanelH, 4, 4,
        kColorPickerPreviewPanelW - 4, kColorPickerPreviewPanelH - 4, 15);

    _swatchFillVramOff = objVramManager->Alloc(sizeof(swatchFill));
    memcpy((void*)objVramManager->GetVramAddress(_swatchFillVramOff), swatchFill, sizeof(swatchFill));

    _swatchBorderVramOff = objVramManager->Alloc(sizeof(swatchBorder));
    memcpy((void*)objVramManager->GetVramAddress(_swatchBorderVramOff), swatchBorder, sizeof(swatchBorder));

    _gridPanelFillVramOff = objVramManager->Alloc(sizeof(gridPanelFill));
    memcpy((void*)objVramManager->GetVramAddress(_gridPanelFillVramOff), gridPanelFill, sizeof(gridPanelFill));

    _gridPanelBorderVramOff = objVramManager->Alloc(sizeof(gridPanelBorder));
    memcpy((void*)objVramManager->GetVramAddress(_gridPanelBorderVramOff), gridPanelBorder, sizeof(gridPanelBorder));

    _previewPanelFillVramOff = objVramManager->Alloc(sizeof(previewPanelFill));
    memcpy((void*)objVramManager->GetVramAddress(_previewPanelFillVramOff), previewPanelFill, sizeof(previewPanelFill));
}

void ColorPickerBottomSheetView::Update()
{
    static constexpr int kTitleX = 15;
    static constexpr int kTitleY = 6;

    BottomSheetView::Update();

    _titleLabel.SetPosition(kTitleX, _position.y + kTitleY);
    _previewLabel.SetPosition(kColorPickerNameX, _position.y + kColorPickerNameY);
}

void ColorPickerBottomSheetView::Draw(GraphicsContext& graphicsContext)
{
    graphicsContext.SetClipArea(GetBounds());
    const u32 oldPrio = graphicsContext.SetPriority(1);

    const auto borderColor = _materialColorScheme->onSurface;
    const auto panelFillColor = _materialColorScheme->surfaceContainerHighest;
    const auto panelBorderColor = _materialColorScheme->outline;
    const int sel = _cursorRow * kCols + _cursorCol;

    u16 panelFillPalette[16] = {};
    panelFillPalette[15] = ColorConverter::ToGBGR565(panelFillColor);
    const u32 gridPanelFillPaletteRow = graphicsContext.GetPaletteManager().AllocRow(
        DirectPalette(panelFillPalette),
        _position.y + kColorPickerGridPanelY,
        _position.y + kColorPickerGridPanelY + kColorPickerGridPanelH);

    u16 panelBorderPalette[16] = {};
    panelBorderPalette[15] = ColorConverter::ToGBGR565(panelBorderColor);
    const u32 gridPanelBorderPaletteRow = graphicsContext.GetPaletteManager().AllocRow(
        DirectPalette(panelBorderPalette),
        _position.y + kColorPickerGridPanelY,
        _position.y + kColorPickerGridPanelY + kColorPickerGridPanelH);

    {
        auto panelOam = graphicsContext.GetOamManager().AllocOams(8);
        OamBuilder::OamWithSize<64, 64>(
                kColorPickerGridPanelX,
                _position.y + kColorPickerGridPanelY,
                _gridPanelFillVramOff >> 7)
            .WithPalette16(gridPanelFillPaletteRow)
            .WithPriority(graphicsContext.GetPriority())
            .Build(panelOam[0]);
        OamBuilder::OamWithSize<64, 64>(
                kColorPickerGridPanelX + 56,
                _position.y + kColorPickerGridPanelY,
                _gridPanelFillVramOff >> 7)
            .WithPalette16(gridPanelFillPaletteRow)
            .WithPriority(graphicsContext.GetPriority())
            .Build(panelOam[1]);
        OamBuilder::OamWithSize<64, 64>(
                kColorPickerGridPanelX,
                _position.y + kColorPickerGridPanelY + 56,
                _gridPanelFillVramOff >> 7)
            .WithPalette16(gridPanelFillPaletteRow)
            .WithPriority(graphicsContext.GetPriority())
            .Build(panelOam[2]);
        OamBuilder::OamWithSize<64, 64>(
                kColorPickerGridPanelX + 56,
                _position.y + kColorPickerGridPanelY + 56,
                _gridPanelFillVramOff >> 7)
            .WithPalette16(gridPanelFillPaletteRow)
            .WithPriority(graphicsContext.GetPriority())
            .Build(panelOam[3]);
        OamBuilder::OamWithSize<64, 64>(
                kColorPickerGridPanelX,
                _position.y + kColorPickerGridPanelY,
                _gridPanelBorderVramOff >> 7)
            .WithPalette16(gridPanelBorderPaletteRow)
            .WithPriority(graphicsContext.GetPriority())
            .Build(panelOam[4]);
        OamBuilder::OamWithSize<64, 64>(
                kColorPickerGridPanelX + 56,
                _position.y + kColorPickerGridPanelY,
                _gridPanelBorderVramOff >> 7)
            .WithPalette16(gridPanelBorderPaletteRow)
            .WithPriority(graphicsContext.GetPriority())
            .Build(panelOam[5]);
        OamBuilder::OamWithSize<64, 64>(
                kColorPickerGridPanelX,
                _position.y + kColorPickerGridPanelY + 56,
                _gridPanelBorderVramOff >> 7)
            .WithPalette16(gridPanelBorderPaletteRow)
            .WithPriority(graphicsContext.GetPriority())
            .Build(panelOam[6]);
        OamBuilder::OamWithSize<64, 64>(
                kColorPickerGridPanelX + 56,
                _position.y + kColorPickerGridPanelY + 56,
                _gridPanelBorderVramOff >> 7)
            .WithPalette16(gridPanelBorderPaletteRow)
            .WithPriority(graphicsContext.GetPriority())
            .Build(panelOam[7]);
    }

    u16 selectedBorderPalette[16] = {};
    selectedBorderPalette[15] = ColorConverter::ToGBGR565(borderColor);
    const u32 selectedBorderPaletteRow = graphicsContext.GetPaletteManager().AllocRow(
        DirectPalette(selectedBorderPalette),
        _position.y + kColorPickerGridY,
        _position.y + kColorPickerGridY + kColorPickerGridPanelH);

    for (int i = 0; i < kColorCount; i++)
    {
        const auto& dc = kPickerDsColors[i];
        const Rgb<8, 8, 8> cellBg = toRgb888(dc);
        const int swatchX = kColorPickerGridX + (i % kCols) * kColorPickerCellStrideX;
        const int swatchY = _position.y + kColorPickerGridY + (i / kCols) * kColorPickerCellStrideY;

        u16 palette[16] = {};
        palette[15] = ColorConverter::ToGBGR565(cellBg);
        const u32 fillPaletteRow = graphicsContext.GetPaletteManager().AllocRow(
            DirectPalette(palette), swatchY, swatchY + kColorPickerSwatchH);

        auto swatchOam = graphicsContext.GetOamManager().AllocOams(1);
        OamBuilder::OamWithSize<16, 16>(
                swatchX,
                swatchY,
                _swatchFillVramOff >> 7)
            .WithPalette16(fillPaletteRow)
            .WithPriority(graphicsContext.GetPriority())
            .Build(swatchOam[0]);

        if (i == sel)
        {
            auto borderOam = graphicsContext.GetOamManager().AllocOams(1);
            OamBuilder::OamWithSize<16, 16>(
                    swatchX,
                    swatchY,
                    _swatchBorderVramOff >> 7)
                .WithPalette16(selectedBorderPaletteRow)
                .WithPriority(graphicsContext.GetPriority())
                .Build(borderOam[0]);
        }
    }

    {
        u16 previewPalette[16] = {};
        previewPalette[13] = ColorConverter::ToGBGR565(panelFillColor);
        previewPalette[14] = ColorConverter::ToGBGR565(panelBorderColor);
        previewPalette[15] = ColorConverter::ToGBGR565(toRgb888(kPickerDsColors[sel]));
        const u32 previewPaletteRow = graphicsContext.GetPaletteManager().AllocRow(
            DirectPalette(previewPalette),
            _position.y + kColorPickerPreviewY,
            _position.y + kColorPickerPreviewY + kColorPickerPreviewPanelH);
        auto previewPanelOam = graphicsContext.GetOamManager().AllocOams(1);
        OamBuilder::OamWithSize<32, 32>(
                kColorPickerPreviewX,
                _position.y + kColorPickerPreviewY,
                _previewPanelFillVramOff >> 7)
            .WithPalette16(previewPaletteRow)
            .WithPriority(graphicsContext.GetPriority())
            .Build(previewPanelOam[0]);
    }

    BottomSheetView::Draw(graphicsContext);

    graphicsContext.SetPriority(oldPrio);
    graphicsContext.ResetClipArea();
}

bool ColorPickerBottomSheetView::HandleInput(
    const InputProvider& inputProvider, FocusManager& focusManager)
{
    (void)focusManager;

    if (inputProvider.Triggered(InputKey::B))
    {
        _closeRequested = true;
        return true;
    }

    if (inputProvider.Triggered(InputKey::A))
    {
        _submitted = true;
        _closeRequested = true;
        return true;
    }

    bool moved = false;
    if (inputProvider.Triggered(InputKey::DpadUp))
    {
        _cursorRow = (_cursorRow + kRows - 1) % kRows;
        moved = true;
    }
    else if (inputProvider.Triggered(InputKey::DpadDown))
    {
        _cursorRow = (_cursorRow + 1) % kRows;
        moved = true;
    }
    else if (inputProvider.Triggered(InputKey::DpadLeft))
    {
        _cursorCol = (_cursorCol + kCols - 1) % kCols;
        moved = true;
    }
    else if (inputProvider.Triggered(InputKey::DpadRight))
    {
        _cursorCol = (_cursorCol + 1) % kCols;
        moved = true;
    }

    if (moved)
    {
        RefreshLabels();
        return true;
    }

    return false;
}

void ColorPickerBottomSheetView::OnDismissed()
{
    _closeRequested = true;
}

LanguagePickerBottomSheetView::LanguagePickerBottomSheetView(
    const MaterialColorScheme* materialColorScheme,
    const IFontRepository* fontRepository,
    int initialSelection)
    : _materialColorScheme(materialColorScheme)
    , _titleLabel(220, 16, 25, fontRepository->GetFont(FontType::Medium11))
    , _langLabels
    {
        Label2DView(96, 16, 12, fontRepository->GetFont(FontType::Medium10)),
        Label2DView(96, 16, 12, fontRepository->GetFont(FontType::Medium10)),
        Label2DView(96, 16, 12, fontRepository->GetFont(FontType::Medium10)),
        Label2DView(96, 16, 12, fontRepository->GetFont(FontType::Medium10)),
        Label2DView(96, 16, 12, fontRepository->GetFont(FontType::Medium10)),
        Label2DView(96, 16, 12, fontRepository->GetFont(FontType::Medium10))
    }
{
    const int gridPos = langToGrid(initialSelection);
    _cursorRow = gridPos / kCols;
    _cursorCol = gridPos % kCols;

    _titleLabel.SetText("Select Language");
    const auto bgColor = _materialColorScheme->GetColor(md::sys::color::surfaceContainerLow);
    _titleLabel.SetBackgroundColor(bgColor);
    _titleLabel.SetForegroundColor(_materialColorScheme->onSurface);

    for (int i = 0; i < kLangCount; i++)
    {
        _langLabels[i].SetText(kPickerLangNames[i]);
        _langLabels[i].SetHorizontalAlignment(Alignment::Center);
    }

    AddChildTail(&_titleLabel);
    for (auto& label : _langLabels)
        AddChildTail(&label);

    RefreshLabels();
}

void LanguagePickerBottomSheetView::RefreshLabels()
{
    const auto accentColor = _materialColorScheme->primary;
    const auto surfaceVariant = _materialColorScheme->onSurfaceVariant;
    const auto cardFill = _materialColorScheme->surfaceContainerHighest;
    const auto selectedFill = _materialColorScheme->secondaryContainer;
    const int sel = _cursorRow * kCols + _cursorCol;

    for (int i = 0; i < kLangCount; i++)
    {
        if (i == sel)
        {
            _langLabels[i].SetBackgroundColor(selectedFill);
            _langLabels[i].SetForegroundColor(accentColor);
        }
        else
        {
            _langLabels[i].SetBackgroundColor(cardFill);
            _langLabels[i].SetForegroundColor(surfaceVariant);
        }
    }
}

void LanguagePickerBottomSheetView::InitVram(const VramContext& vramContext)
{
    BottomSheetView::InitVram(vramContext);

    auto* vm = vramContext.GetObjVramManager();
    if (!vm) return;

    static constexpr int kTileBytes = (kCellTileW * kCellTileH) >> 1;

    // Left edge tile: border on top, bottom, left; rounded top-left, bottom-left corners
    u8 leftTile[kTileBytes];
    memset(leftTile, 0, sizeof(leftTile));
    fillSpriteRect(leftTile, kCellTileW, kCellTileH, 0, 0, kCellTileW, kCellTileH, 15);
    // top/bottom border
    fillSpriteRect(leftTile, kCellTileW, kCellTileH, 0, 0, kCellTileW, 1, 14);
    fillSpriteRect(leftTile, kCellTileW, kCellTileH, 0, kCellTileH - 1, kCellTileW, kCellTileH, 14);
    // left border
    fillSpriteRect(leftTile, kCellTileW, kCellTileH, 0, 0, 1, kCellTileH, 14);
    // round corners (top-left, bottom-left)
    setSwatchTilePixel(leftTile, kCellTileW, 0, 0, 0);
    setSwatchTilePixel(leftTile, kCellTileW, 1, 0, 14);
    setSwatchTilePixel(leftTile, kCellTileW, 0, 1, 14);
    setSwatchTilePixel(leftTile, kCellTileW, 0, kCellTileH - 1, 0);
    setSwatchTilePixel(leftTile, kCellTileW, 1, kCellTileH - 1, 14);
    setSwatchTilePixel(leftTile, kCellTileW, 0, kCellTileH - 2, 14);

    // Middle tile: border on top and bottom only
    u8 midTile[kTileBytes];
    memset(midTile, 0, sizeof(midTile));
    fillSpriteRect(midTile, kCellTileW, kCellTileH, 0, 0, kCellTileW, kCellTileH, 15);
    fillSpriteRect(midTile, kCellTileW, kCellTileH, 0, 0, kCellTileW, 1, 14);
    fillSpriteRect(midTile, kCellTileW, kCellTileH, 0, kCellTileH - 1, kCellTileW, kCellTileH, 14);

    // Right edge tile: border on top, bottom, right; rounded top-right, bottom-right corners
    u8 rightTile[kTileBytes];
    memset(rightTile, 0, sizeof(rightTile));
    fillSpriteRect(rightTile, kCellTileW, kCellTileH, 0, 0, kCellTileW, kCellTileH, 15);
    fillSpriteRect(rightTile, kCellTileW, kCellTileH, 0, 0, kCellTileW, 1, 14);
    fillSpriteRect(rightTile, kCellTileW, kCellTileH, 0, kCellTileH - 1, kCellTileW, kCellTileH, 14);
    fillSpriteRect(rightTile, kCellTileW, kCellTileH, kCellTileW - 1, 0, kCellTileW, kCellTileH, 14);
    // round corners (top-right, bottom-right)
    setSwatchTilePixel(rightTile, kCellTileW, kCellTileW - 1, 0, 0);
    setSwatchTilePixel(rightTile, kCellTileW, kCellTileW - 2, 0, 14);
    setSwatchTilePixel(rightTile, kCellTileW, kCellTileW - 1, 1, 14);
    setSwatchTilePixel(rightTile, kCellTileW, kCellTileW - 1, kCellTileH - 1, 0);
    setSwatchTilePixel(rightTile, kCellTileW, kCellTileW - 2, kCellTileH - 1, 14);
    setSwatchTilePixel(rightTile, kCellTileW, kCellTileW - 1, kCellTileH - 2, 14);

    _cellLeftVramOff = vm->Alloc(kTileBytes);
    memcpy((void*)vm->GetVramAddress(_cellLeftVramOff), leftTile, kTileBytes);

    _cellMidVramOff = vm->Alloc(kTileBytes);
    memcpy((void*)vm->GetVramAddress(_cellMidVramOff), midTile, kTileBytes);

    _cellRightVramOff = vm->Alloc(kTileBytes);
    memcpy((void*)vm->GetVramAddress(_cellRightVramOff), rightTile, kTileBytes);
}

void LanguagePickerBottomSheetView::Update()
{
    static constexpr int kTitleX = 15;
    static constexpr int kTitleY = 8;
    static constexpr int kGridX = 18;
    static constexpr int kGridY = 30;
    static constexpr int kCellW = kCellTilesPerCard * kCellTileW;
    static constexpr int kCellStrideX = kCellW + 8;
    static constexpr int kCellStrideY = 22;

    BottomSheetView::Update();

    _titleLabel.SetPosition(kTitleX, _position.y + kTitleY);

    for (int r = 0; r < kRows; r++)
    {
        for (int c = 0; c < kCols; c++)
        {
            const int idx = r * kCols + c;
            _langLabels[idx].SetPosition(
                kGridX + c * kCellStrideX,
                _position.y + kGridY + r * kCellStrideY);
        }
    }
}

void LanguagePickerBottomSheetView::Draw(GraphicsContext& graphicsContext)
{
    graphicsContext.SetClipArea(GetBounds());
    const u32 oldPrio = graphicsContext.SetPriority(1);

    static constexpr int kGridX = 18;
    static constexpr int kGridY = 30;
    static constexpr int kCellW = kCellTilesPerCard * kCellTileW;
    static constexpr int kCellStrideX = kCellW + 8;
    static constexpr int kCellStrideY = 22;

    const auto accentColor = _materialColorScheme->primary;
    const auto cardFill = _materialColorScheme->surfaceContainerHighest;
    const auto selectedFill = _materialColorScheme->secondaryContainer;

    const int sel = _cursorRow * kCols + _cursorCol;
    const int gridStartY = _position.y + kGridY;
    const int gridEndY = _position.y + kGridY + (kRows - 1) * kCellStrideY + kCellTileH;

    u16 unselectedPalette[16] = {};
    unselectedPalette[14] = ColorConverter::ToGBGR565(cardFill);
    unselectedPalette[15] = ColorConverter::ToGBGR565(cardFill);
    const u32 unselectedPaletteRow = graphicsContext.GetPaletteManager().AllocRow(
        DirectPalette(unselectedPalette), gridStartY, gridEndY);

    u16 selectedPalette[16] = {};
    selectedPalette[14] = ColorConverter::ToGBGR565(accentColor);
    selectedPalette[15] = ColorConverter::ToGBGR565(selectedFill);
    const u32 selectedPaletteRow = graphicsContext.GetPaletteManager().AllocRow(
        DirectPalette(selectedPalette), gridStartY, gridEndY);

    // Draw card backgrounds for each language cell
    for (int r = 0; r < kRows; r++)
    {
        for (int c = 0; c < kCols; c++)
        {
            const int idx = r * kCols + c;
            const bool selected = (idx == sel);

            const int cellX = kGridX + c * kCellStrideX;
            const int cellY = _position.y + kGridY + r * kCellStrideY;
            const u32 palRow = selected ? selectedPaletteRow : unselectedPaletteRow;

            auto oams = graphicsContext.GetOamManager().AllocOams(kCellTilesPerCard);
            OamBuilder::OamWithSize<32, 16>(cellX, cellY, _cellLeftVramOff >> 7)
                .WithPalette16(palRow)
                .WithPriority(graphicsContext.GetPriority())
                .Build(oams[0]);
            OamBuilder::OamWithSize<32, 16>(cellX + kCellTileW, cellY, _cellMidVramOff >> 7)
                .WithPalette16(palRow)
                .WithPriority(graphicsContext.GetPriority())
                .Build(oams[1]);
            OamBuilder::OamWithSize<32, 16>(cellX + 2 * kCellTileW, cellY, _cellRightVramOff >> 7)
                .WithPalette16(palRow)
                .WithPriority(graphicsContext.GetPriority())
                .Build(oams[2]);
        }
    }

    BottomSheetView::Draw(graphicsContext);

    graphicsContext.SetPriority(oldPrio);
    graphicsContext.ResetClipArea();
}

bool LanguagePickerBottomSheetView::HandleInput(
    const InputProvider& inputProvider, FocusManager& focusManager)
{
    (void)focusManager;

    if (inputProvider.Triggered(InputKey::B))
    {
        _closeRequested = true;
        return true;
    }

    if (inputProvider.Triggered(InputKey::A))
    {
        _submitted = true;
        _closeRequested = true;
        return true;
    }

    bool moved = false;
    if (inputProvider.Triggered(InputKey::DpadUp))
    {
        _cursorRow = (_cursorRow + kRows - 1) % kRows;
        moved = true;
    }
    else if (inputProvider.Triggered(InputKey::DpadDown))
    {
        _cursorRow = (_cursorRow + 1) % kRows;
        moved = true;
    }
    else if (inputProvider.Triggered(InputKey::DpadLeft))
    {
        _cursorCol = (_cursorCol + kCols - 1) % kCols;
        moved = true;
    }
    else if (inputProvider.Triggered(InputKey::DpadRight))
    {
        _cursorCol = (_cursorCol + 1) % kCols;
        moved = true;
    }

    if (moved)
    {
        RefreshLabels();
        return true;
    }

    return false;
}

void LanguagePickerBottomSheetView::OnDismissed()
{
    _closeRequested = true;
}

SettingsInfoBottomSheetView::SettingsInfoBottomSheetView(IRomBrowserController* romBrowserController,
    const MaterialColorScheme* materialColorScheme, const IFontRepository* fontRepository,
    int initialSelection)
    : _romBrowserController(romBrowserController)
    , _materialColorScheme(materialColorScheme)
    , _titleLabel(80, 16, 25, fontRepository->GetFont(FontType::Medium11))
    , _infoLineLabels
    {
        Label2DView(220, 16, kInfoLineChars, fontRepository->GetFont(FontType::Regular10)),
        Label2DView(220, 16, kInfoLineChars, fontRepository->GetFont(FontType::Regular10)),
        Label2DView(220, 16, kInfoLineChars, fontRepository->GetFont(FontType::Regular10)),
        Label2DView(220, 16, kInfoLineChars, fontRepository->GetFont(FontType::Regular10)),
        Label2DView(220, 16, kInfoLineChars, fontRepository->GetFont(FontType::Regular10)),
        Label2DView(220, 16, kInfoLineChars, fontRepository->GetFont(FontType::Regular10)),
        Label2DView(220, 16, kInfoLineChars, fontRepository->GetFont(FontType::Regular10)),
        Label2DView(220, 16, kInfoLineChars, fontRepository->GetFont(FontType::Regular10)),
        Label2DView(220, 16, kInfoLineChars, fontRepository->GetFont(FontType::Regular10)),
        Label2DView(220, 16, kInfoLineChars, fontRepository->GetFont(FontType::Regular10))
    }
    , _modeLabel(110, 16, 64, fontRepository->GetFont(FontType::Regular10))
    , _consoleLabel(100, 16, 64, fontRepository->GetFont(FontType::Regular10))
    , _usrcheatLabel(220, 16, 64, fontRepository->GetFont(FontType::Regular10))
    , _touchLabel(64, 16, 16, fontRepository->GetFont(FontType::Medium10))
    , _touchValueLabel(160, 16, 24, fontRepository->GetFont(FontType::Medium11))
    , _startUpHintLabels
    {
        Label2DView(STARTUP_HINT_TEXT_W, 16, 40, fontRepository->GetFont(FontType::Medium7_5)),
        Label2DView(STARTUP_HINT_TEXT_W, 16, 40, fontRepository->GetFont(FontType::Medium7_5)),
        Label2DView(STARTUP_HINT_TEXT_W, 16, 40, fontRepository->GetFont(FontType::Medium7_5))
    }
    , _pageTitleLabel(220, 16, 40, fontRepository->GetFont(FontType::Medium11))
    , _pageSummaryLabel(220, 16, 56, fontRepository->GetFont(FontType::Regular10))
    , _pageStatusLabel(84, 16, 24, fontRepository->GetFont(FontType::Regular10))
    , _pageValueLabel(84, 16, 20, fontRepository->GetFont(FontType::Medium11))
    , _pageDetailLabel1(220, 16, 56, fontRepository->GetFont(FontType::Regular10))
    , _pageMetaLabel(220, 16, 56, fontRepository->GetFont(FontType::Regular10))
    , _logListEntryLabels
    {
        Label2DView(220, 16, 40, fontRepository->GetFont(FontType::Regular10)),
        Label2DView(220, 16, 40, fontRepository->GetFont(FontType::Regular10)),
        Label2DView(220, 16, 40, fontRepository->GetFont(FontType::Regular10)),
        Label2DView(220, 16, 40, fontRepository->GetFont(FontType::Regular10)),
        Label2DView(220, 16, 40, fontRepository->GetFont(FontType::Regular10)),
        Label2DView(220, 16, 40, fontRepository->GetFont(FontType::Regular10))
    }
    , _logViewerLineLabels
    {
        Label2DView(224, 16, kLogViewerLineChars, fontRepository->GetFont(FontType::Medium7_5)),
        Label2DView(224, 16, kLogViewerLineChars, fontRepository->GetFont(FontType::Medium7_5)),
        Label2DView(224, 16, kLogViewerLineChars, fontRepository->GetFont(FontType::Medium7_5)),
        Label2DView(224, 16, kLogViewerLineChars, fontRepository->GetFont(FontType::Medium7_5)),
        Label2DView(224, 16, kLogViewerLineChars, fontRepository->GetFont(FontType::Medium7_5)),
        Label2DView(224, 16, kLogViewerLineChars, fontRepository->GetFont(FontType::Medium7_5))
    }
{
    _titleLabel.SetText(Localization::Translate("information"));
    char16_t modeLine[72];
    char16_t consoleLine[72];
    char16_t usrcheatLine[96];

    buildInfoLine(modeLine, sizeof(modeLine) / sizeof(modeLine[0]), Localization::Translate("information_mode"), getModeValueText());
    buildInfoLine(consoleLine, sizeof(consoleLine) / sizeof(consoleLine[0]), Localization::Translate("information_console"), getConsoleValueText());
    {
        const int src = getUsrcheatSource();
        buildInfoLine(usrcheatLine, sizeof(usrcheatLine) / sizeof(usrcheatLine[0]), u"usrcheat.dat",
            src == 1 ? u"/_pico/extras" : src == 2 ? u"/_pico" : Localization::Translate("information_usrcheat_not_found"));
    }

    _consoleLabel.SetText(consoleLine);
    _modeLabel.SetText(modeLine);
    _usrcheatLabel.SetText(usrcheatLine);
    _touchLabel.SetText(Localization::Translate("information_touch"));
    for (auto& label : _startUpHintLabels)
        label.SetHorizontalAlignment(Alignment::Center);
    UpdateTouchLabelText(0, 0);
    UpdateDebugPageText();
    RebuildInfoPageContent();
    if (initialSelection >= 0 && initialSelection < _infoLineCount)
        SetInfoSelection(initialSelection);

    AddChildTail(&_titleLabel);
    for (auto& label : _infoLineLabels)
        AddChildTail(&label);
    AddChildTail(&_consoleLabel);
    AddChildTail(&_modeLabel);
    AddChildTail(&_usrcheatLabel);
    AddChildTail(&_touchLabel);
    AddChildTail(&_touchValueLabel);
    for (auto& label : _startUpHintLabels)
        AddChildTail(&label);
    AddChildTail(&_pageTitleLabel);
    AddChildTail(&_pageSummaryLabel);
    AddChildTail(&_pageStatusLabel);
    AddChildTail(&_pageValueLabel);
    AddChildTail(&_pageDetailLabel1);
    AddChildTail(&_pageMetaLabel);
    for (auto& label : _logListEntryLabels)
        AddChildTail(&label);
    for (auto& label : _logViewerLineLabels)
        AddChildTail(&label);
}

void SettingsInfoBottomSheetView::UpdateTouchLabelText(int x, int y)
{
    if (_displayedTouchX == x && _displayedTouchY == y)
        return;
    char16_t touchLine[72];
    buildTouchLine(touchLine, sizeof(touchLine) / sizeof(touchLine[0]), x, y);
    _touchValueLabel.SetText(touchLine);
    _displayedTouchX = x;
    _displayedTouchY = y;
}

bool SettingsInfoBottomSheetView::ShouldShowStartUpHint() const
{
    return _page == Page::Information
        && !Environment::IsDsiMode()
        && _infoSelection == IRomBrowserController::kFirmwareAutoModeField;
}

void SettingsInfoBottomSheetView::RefreshStartUpHintText()
{
    for (auto& label : _startUpHintLabels)
        label.SetText("");

    if (Environment::IsDsiMode())
        return;

    if (PersonalData->autoMode)
    {
        _startUpHintLabels[0].SetText("If a DS Card or a Game Pak is");
        _startUpHintLabels[1].SetText("inserted when you power up, the");
        _startUpHintLabels[2].SetText("game will begin automatically.");
    }
    else
    {
        _startUpHintLabels[0].SetText("The Main Menu will appear");
        _startUpHintLabels[1].SetText("automatically when you turn");
        _startUpHintLabels[2].SetText("the power on.");
    }
}

void SettingsInfoBottomSheetView::RefreshVisibleInfoLabel(int visibleIndex)
{
    if (visibleIndex < 0 || visibleIndex >= kVisibleInfoLines)
        return;

    const int scroll = (_page == Page::WifiDetail) ? _wifiDetailScroll : _infoScroll;
    const int selection = (_page == Page::WifiDetail) ? _wifiDetailSelection : _infoSelection;
    const int lineIndex = scroll + visibleIndex;
    if (lineIndex < _infoLineCount)
    {
        _infoLineTexts[lineIndex][0] = (lineIndex == selection) ? '>' : ' ';
        _infoLineLabels[visibleIndex].SetText(_infoLineTexts[lineIndex]);
    }
    else
        _infoLineLabels[visibleIndex].SetText(u"");
}

void SettingsInfoBottomSheetView::RefreshInfoLabelForLineIndex(int lineIndex)
{
    if (lineIndex < 0 || lineIndex >= _infoLineCount)
        return;

    const int scroll = (_page == Page::WifiDetail) ? _wifiDetailScroll : _infoScroll;
    const int selection = (_page == Page::WifiDetail) ? _wifiDetailSelection : _infoSelection;
    _infoLineTexts[lineIndex][0] = (lineIndex == selection) ? '>' : ' ';
    if (lineIndex >= scroll && lineIndex < scroll + kVisibleInfoLines)
        RefreshVisibleInfoLabel(lineIndex - scroll);
}

void SettingsInfoBottomSheetView::BuildInfoLines()
{
    memset(_infoLineTexts, 0, sizeof(_infoLineTexts));
    _infoLineCount = 0;


    char16_t userName[24];
    char16_t userMessage[32];
    char16_t line16[96];
    char line8[96];

    copyUserNameFromFirmware(userName, sizeof(userName) / sizeof(userName[0]));
    copyUserMessageFromFirmware(userMessage, sizeof(userMessage) / sizeof(userMessage[0]));

    buildInfoLine(line16, sizeof(line16) / sizeof(line16[0]), u"User Name", userName);
    setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, line16);

    setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, "");

    buildInfoLine(line16, sizeof(line16) / sizeof(line16[0]), u"Message", userMessage);
    setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, line16);

    buildInfoLine(line16, sizeof(line16) / sizeof(line16[0]), u"Color", getFirmwareColorText());
    setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, line16);

    buildInfoLine(line16, sizeof(line16) / sizeof(line16[0]), u"System Language", getFirmwareLanguageText());
    setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, line16);

    if (!Environment::IsDsiMode())
    {
        mini_snprintf(line8, sizeof(line8), "Start-up: %s",
            PersonalData->autoMode ? "Auto Mode" : "Manual Mode");
        setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, line8);

        mini_snprintf(line8, sizeof(line8), "GBA Mode: %s",
            PersonalData->gbaScreen ? "Touch Screen" : "Top Screen");
        setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, line8);
    }

    if (!Environment::IsDsiMode())
    {
        char blLine[96];
        mini_snprintf(blLine, sizeof(blLine), "Brightness: %s",
            getBacklightLevelText(SHARED_BACKLIGHT_LEVEL));
        setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, blLine);
        _displayedBacklightLevel = SHARED_BACKLIGHT_LEVEL;
    }

    setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, "");

    setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, "Wifi Connections >");

    RefreshStartUpHintText();
    RefreshBirthdayInfoLine();
    RefreshClockInfoLine();

    _snapshotNameLen = PersonalData->nameLen;
    _snapshotBirthDay = PersonalData->birthDay;
    _snapshotBirthMonth = PersonalData->birthMonth;
    _snapshotMessageLen = PersonalData->messageLen;

    if (_infoLineCount <= 0)
    {
        _infoSelection = 0;
        _infoScroll = 0;
        return;
    }

    if (_infoSelection < 0)
        _infoSelection = 0;
    if (_infoSelection >= _infoLineCount)
        _infoSelection = _infoLineCount - 1;

    const int maxScroll = std::max(0, _infoLineCount - kVisibleInfoLines);
    if (_infoScroll > maxScroll)
        _infoScroll = maxScroll;
    if (_infoSelection < _infoScroll)
        _infoScroll = _infoSelection;
    else if (_infoSelection >= _infoScroll + kVisibleInfoLines)
        _infoScroll = _infoSelection - kVisibleInfoLines + 1;
}

void SettingsInfoBottomSheetView::RefreshInfoLabels()
{
    for (int i = 0; i < kVisibleInfoLines; i++)
        RefreshVisibleInfoLabel(i);
}

void SettingsInfoBottomSheetView::SetInfoSelection(int index)
{
    if (_infoLineCount <= 0)
    {
        _infoSelection = 0;
        _infoScroll = 0;
        RefreshInfoLabels();
        _styleDirty = true;
        _layoutDirty = true;
        return;
    }

    const int oldSelection = _infoSelection;
    const int oldScroll = _infoScroll;
    const bool oldShowStartUpHint = ShouldShowStartUpHint();
    const int birthdayIdx = GetBirthdayFieldIndex();
    const int timeIdx = GetTimeFieldIndex();

    if (index < 0)
        index = 0;
    if (index >= _infoLineCount)
        index = _infoLineCount - 1;

    _infoSelection = index;
    if (_infoSelection < _infoScroll)
        _infoScroll = _infoSelection;
    else if (_infoSelection >= _infoScroll + kVisibleInfoLines)
        _infoScroll = _infoSelection - kVisibleInfoLines + 1;

    if (oldSelection == birthdayIdx || _infoSelection == birthdayIdx)
        RefreshBirthdayInfoLine();
    if (oldSelection == timeIdx || _infoSelection == timeIdx)
        RefreshClockInfoLine();

    if (oldScroll != _infoScroll)
    {
        RefreshInfoLabels();
    }
    else if (oldSelection != _infoSelection)
    {
        RefreshInfoLabelForLineIndex(oldSelection);
        RefreshInfoLabelForLineIndex(_infoSelection);
    }

    _styleDirty = true;
    if (oldShowStartUpHint != ShouldShowStartUpHint())
        _layoutDirty = true;
}

void SettingsInfoBottomSheetView::RefreshInfoLineContent(int fieldId)
{
    if (fieldId < 0 || fieldId >= _infoLineCount)
        return;

    char16_t line16[96];
    char16_t text16[32];
    char line8[96];

    if (fieldId == GetBrightnessFieldIndex())
    {
        mini_snprintf(line8, sizeof(line8), "Brightness: %s",
            getBacklightLevelText(SHARED_BACKLIGHT_LEVEL));
        setInfoLineText(_infoLineTexts[fieldId], kInfoLineChars + 1, line8);
        _displayedBacklightLevel = SHARED_BACKLIGHT_LEVEL;
        RefreshInfoLabelForLineIndex(fieldId);
        return;
    }

    switch (fieldId)
    {
        case IRomBrowserController::kFirmwareUserNameField:
            copyUserNameFromFirmware(text16, sizeof(text16) / sizeof(text16[0]));
            buildInfoLine(line16, sizeof(line16) / sizeof(line16[0]), u"User Name", text16);
            setInfoLineText(_infoLineTexts[fieldId], kInfoLineChars + 1, line16);
            break;
        case IRomBrowserController::kFirmwareBirthdayField:
            RefreshBirthdayInfoLine();
            return;
        case IRomBrowserController::kFirmwareMessageField:
            copyUserMessageFromFirmware(text16, sizeof(text16) / sizeof(text16[0]));
            buildInfoLine(line16, sizeof(line16) / sizeof(line16[0]), u"Message", text16);
            setInfoLineText(_infoLineTexts[fieldId], kInfoLineChars + 1, line16);
            break;
        case IRomBrowserController::kFirmwareThemeField:
            buildInfoLine(line16, sizeof(line16) / sizeof(line16[0]), u"Color", getFirmwareColorText());
            setInfoLineText(_infoLineTexts[fieldId], kInfoLineChars + 1, line16);
            break;
        case IRomBrowserController::kFirmwareLanguageField:
            buildInfoLine(line16, sizeof(line16) / sizeof(line16[0]), u"System Language", getFirmwareLanguageText());
            setInfoLineText(_infoLineTexts[fieldId], kInfoLineChars + 1, line16);
            break;
        case IRomBrowserController::kFirmwareAutoModeField:
            if (Environment::IsDsiMode())
                return;
            mini_snprintf(line8, sizeof(line8), "Start-up: %s",
                PersonalData->autoMode ? "Auto Mode" : "Manual Mode");
            setInfoLineText(_infoLineTexts[fieldId], kInfoLineChars + 1, line8);
            RefreshStartUpHintText();
            break;
        case IRomBrowserController::kFirmwareGbaScreenField:
            if (Environment::IsDsiMode())
                return;
            mini_snprintf(line8, sizeof(line8), "GBA Mode: %s",
                PersonalData->gbaScreen ? "Touch Screen" : "Top Screen");
            setInfoLineText(_infoLineTexts[fieldId], kInfoLineChars + 1, line8);
            break;
        default:
            return;
    }

    RefreshInfoLabelForLineIndex(fieldId);
}

void SettingsInfoBottomSheetView::RefreshBirthdayInfoLine()
{
    const int birthdayIdx = GetBirthdayFieldIndex();
    if (birthdayIdx < 0 || birthdayIdx >= _infoLineCount)
        return;

    if (!_birthdayEditing)
    {
        int day = (int)PersonalData->birthDay;
        int month = (int)PersonalData->birthMonth;
        if (month < 1 || month > 12)
            month = 1;
        const int maxDay = getDaysInMonth(month, 2000);
        if (day < 1 || day > maxDay)
            day = 1;
        _birthdayDisplayState.day = day;
        _birthdayDisplayState.month = month;
    }

    const BirthdayState& activeBirthdayState = _birthdayEditing ? _birthdayEditState : _birthdayDisplayState;
    int highlightedPart = -1;
    int focusedPart = -1;

    if (IsBirthdayLineSelected())
    {
        if (_birthdayEditing)
            highlightedPart = (int)_birthdayEditPart;
        else
            focusedPart = (int)_birthdayFocusPart;
    }

    char valueText[24];
    char line8[96];
    formatBirthdayValue(
        valueText, sizeof(valueText),
        activeBirthdayState.day, activeBirthdayState.month,
        highlightedPart, focusedPart);
    mini_snprintf(line8, sizeof(line8), "Birthday: %s", valueText);
    setInfoLineText(_infoLineTexts[birthdayIdx], kInfoLineChars + 1, line8);
    RefreshInfoLabelForLineIndex(birthdayIdx);
}

void SettingsInfoBottomSheetView::ToggleBirthdayFocusPart(int delta)
{
    if (!IsBirthdayLineSelected() || _birthdayEditing || delta == 0)
        return;

    _birthdayFocusPart = delta < 0 ? BirthdayPart::Day : BirthdayPart::Month;
    RefreshBirthdayInfoLine();
}

void SettingsInfoBottomSheetView::BeginBirthdayEdit()
{
    if (!IsBirthdayLineSelected() || _birthdayEditing)
        return;

    RefreshBirthdayInfoLine();
    _birthdayEditState = _birthdayDisplayState;
    _birthdayEditPart = _birthdayFocusPart;
    _birthdayEditing = true;
    RefreshBirthdayInfoLine();
}

void SettingsInfoBottomSheetView::CancelBirthdayEdit()
{
    if (!_birthdayEditing)
        return;

    _birthdayEditing = false;
    RefreshBirthdayInfoLine();
}

bool SettingsInfoBottomSheetView::MoveBirthdayEditPart(int delta)
{
    if (!_birthdayEditing || delta == 0)
        return false;

    _birthdayEditPart = delta < 0 ? BirthdayPart::Day : BirthdayPart::Month;
    RefreshBirthdayInfoLine();
    return true;
}

bool SettingsInfoBottomSheetView::AdjustBirthdayEditValue(int delta)
{
    if (!_birthdayEditing || delta == 0)
        return false;

    if (_birthdayEditPart == BirthdayPart::Day)
    {
        _birthdayEditState.day = wrapValue(
            _birthdayEditState.day + delta,
            1,
            getDaysInMonth(_birthdayEditState.month, 2000));
    }
    else
    {
        _birthdayEditState.month = wrapValue(_birthdayEditState.month + delta, 1, 12);
        _birthdayEditState.day = std::min(
            _birthdayEditState.day,
            getDaysInMonth(_birthdayEditState.month, 2000));
    }

    RefreshBirthdayInfoLine();
    return true;
}

bool SettingsInfoBottomSheetView::CommitBirthdayEdit()
{
    if (!_birthdayEditing)
        return false;

    PersonalData->birthDay = (u8)_birthdayEditState.day;
    PersonalData->birthMonth = (u8)_birthdayEditState.month;
    _birthdayEditing = false;
    RefreshBirthdayInfoLine();
    ScheduleDeferredFirmwareWrite();
    return true;
}

void SettingsInfoBottomSheetView::RefreshClockInfoLine()
{
    if (_infoLineCount <= 0)
        return;

    const int timeIdx = GetTimeFieldIndex();
    if (timeIdx < 0 || timeIdx >= _infoLineCount)
        return;

    if (!IsClockEditing())
    {
        rtc_datetime_t dateTime = {};
        rtc_readDateTime(&dateTime);

        _clockDisplayState.day = std::clamp((int)bcdToDecimal(dateTime.date.monthDay), 1, 31);
        _clockDisplayState.month = std::clamp((int)bcdToDecimal(dateTime.date.month), 1, 12);
        _clockDisplayState.year = std::clamp(2000 + (int)bcdToDecimal(dateTime.date.year), 2000, 2099);
        _clockDisplayState.day = std::min(
            _clockDisplayState.day,
            getDaysInMonth(_clockDisplayState.month, _clockDisplayState.year));
        _clockDisplayState.hour = std::clamp((int)bcdToDecimal(dateTime.time.hour), 0, 23);
        _clockDisplayState.minute = std::clamp((int)bcdToDecimal(dateTime.time.minute), 0, 59);
        _clockDisplayState.second = std::clamp((int)bcdToDecimal(dateTime.time.second), 0, 59);
        _clockDisplayState.weekDay = positiveMod((int)dateTime.date.weekDay, 7);
    }

    const ClockState& activeClockState = IsClockEditing() ? _clockEditState : _clockDisplayState;

    int highlightedDatePart = -1;
    int highlightedTimePart = -1;
    bool highlightDate = false;
    bool highlightTime = false;

    if (IsClockLineSelected())
    {
        if (IsClockEditing())
        {
            if (_clockEditMode == ClockEditMode::Date)
                highlightedDatePart = (int)_clockDatePart;
            else if (_clockEditMode == ClockEditMode::Time)
                highlightedTimePart = (int)_clockTimePart;
        }
        else
        {
            highlightDate = _clockFocusField == ClockFocusField::Date;
            highlightTime = _clockFocusField == ClockFocusField::Time;
        }
    }

    char dateText[24];
    char timeText[24];
    char line8[96];
    formatDateValue(
        dateText, sizeof(dateText),
        activeClockState.day, activeClockState.month, activeClockState.year,
        highlightedDatePart, highlightDate);
    formatTimeValue(
        timeText, sizeof(timeText),
        activeClockState.hour, activeClockState.minute, activeClockState.second,
        highlightedTimePart, highlightTime);
    mini_snprintf(line8, sizeof(line8), "Date: %s  Time: %s", dateText, timeText);
    setInfoLineText(_infoLineTexts[timeIdx], kInfoLineChars + 1, line8);
    RefreshInfoLabelForLineIndex(timeIdx);
}

void SettingsInfoBottomSheetView::ToggleClockFocusField(int delta)
{
    if (!IsClockLineSelected() || IsClockEditing() || delta == 0)
        return;

    _clockFocusField = delta < 0 ? ClockFocusField::Date : ClockFocusField::Time;
    RefreshClockInfoLine();
}

void SettingsInfoBottomSheetView::BeginClockFieldEdit()
{
    if (!IsClockLineSelected() || IsClockEditing())
        return;

    RefreshClockInfoLine();
    _clockEditInitialState = _clockDisplayState;
    _clockEditState = _clockDisplayState;
    _clockEditMode = _clockFocusField == ClockFocusField::Date
        ? ClockEditMode::Date
        : ClockEditMode::Time;
    _clockDatePart = ClockDatePart::Day;
    _clockTimePart = ClockTimePart::Hour;
    RefreshClockInfoLine();
}

void SettingsInfoBottomSheetView::CancelClockFieldEdit()
{
    if (!IsClockEditing())
        return;

    _clockEditMode = ClockEditMode::None;
    RefreshClockInfoLine();
}

bool SettingsInfoBottomSheetView::MoveClockEditPart(int delta)
{
    if (!IsClockEditing() || delta == 0)
        return false;

    if (_clockEditMode == ClockEditMode::Date)
        _clockDatePart = (ClockDatePart)wrapValue((int)_clockDatePart + delta, 0, 2);
    else if (_clockEditMode == ClockEditMode::Time)
        _clockTimePart = (ClockTimePart)wrapValue((int)_clockTimePart + delta, 0, 2);
    else
        return false;

    RefreshClockInfoLine();
    return true;
}

bool SettingsInfoBottomSheetView::AdjustClockEditValue(int delta)
{
    if (!IsClockEditing() || delta == 0)
        return false;

    if (_clockEditMode == ClockEditMode::Date)
    {
        if (_clockDatePart == ClockDatePart::Day)
        {
            _clockEditState.day = wrapValue(
                _clockEditState.day + delta,
                1,
                getDaysInMonth(_clockEditState.month, _clockEditState.year));
        }
        else if (_clockDatePart == ClockDatePart::Month)
        {
            _clockEditState.month = wrapValue(_clockEditState.month + delta, 1, 12);
            _clockEditState.day = std::min(
                _clockEditState.day,
                getDaysInMonth(_clockEditState.month, _clockEditState.year));
        }
        else
        {
            _clockEditState.year = wrapValue(_clockEditState.year + delta, 2000, 2099);
            _clockEditState.day = std::min(
                _clockEditState.day,
                getDaysInMonth(_clockEditState.month, _clockEditState.year));
        }
    }
    else if (_clockEditMode == ClockEditMode::Time)
    {
        if (_clockTimePart == ClockTimePart::Hour)
            _clockEditState.hour = wrapValue(_clockEditState.hour + delta, 0, 23);
        else if (_clockTimePart == ClockTimePart::Minute)
            _clockEditState.minute = wrapValue(_clockEditState.minute + delta, 0, 59);
        else
            _clockEditState.second = wrapValue(_clockEditState.second + delta, 0, 59);
    }
    else
    {
        return false;
    }

    RefreshClockInfoLine();
    return true;
}

bool SettingsInfoBottomSheetView::CommitClockFieldEdit()
{
    if (!IsClockEditing())
        return false;

    bool writeSucceeded = false;
    if (_clockEditMode == ClockEditMode::Date)
    {
        const int initialDayCount = dayCountFromEpoch(
            _clockEditInitialState.year, _clockEditInitialState.month, _clockEditInitialState.day);
        const int editedDayCount = dayCountFromEpoch(
            _clockEditState.year, _clockEditState.month, _clockEditState.day);

        rtc_date_t date = {};
        date.year = decimalToBcd(_clockEditState.year - 2000);
        date.month = decimalToBcd(_clockEditState.month);
        date.monthDay = decimalToBcd(_clockEditState.day);
        date.weekDay = (u8)positiveMod(
            _clockEditInitialState.weekDay + (editedDayCount - initialDayCount),
            7);
        writeSucceeded = rtc_writeDate(&date);
    }
    else if (_clockEditMode == ClockEditMode::Time)
    {
        rtc_time_t time = {};
        time.hour = decimalToBcd(_clockEditState.hour);
        time.amPm = RTC_AM;
        time.minute = decimalToBcd(_clockEditState.minute);
        time.second = decimalToBcd(_clockEditState.second);
        writeSucceeded = rtc_writeTime(&time);
    }

    if (!writeSucceeded)
        return false;

    _clockEditMode = ClockEditMode::None;
    _clockRefreshFramesRemaining = 0;
    RefreshClockInfoLine();
    return true;
}

static int getFirmwareWifiSsidLength(const u8* rawProfile)
{
    if (!rawProfile)
        return 0;

    int length = 0;
    while (length < 32)
    {
        const u8 ch = rawProfile[0x40 + length];
        if (ch == 0 || ch == 0xFF)
            break;
        length++;
    }

    return length;
}

static int getFirmwareWifiWepByteCount(u8 wepMode)
{
    switch (wepMode)
    {
        case 1:
        case 5:
            return 5;
        case 2:
        case 6:
            return 13;
        case 3:
        case 7:
            return 16;
        default:
            return 0;
    }
}

static bool isFirmwareWifiHexWepMode(u8 wepMode)
{
    return wepMode >= 1 && wepMode <= 3;
}

static int findFirmwareWifiWepKeySlot(const u8* rawProfile, int byteCount)
{
    if (!rawProfile || byteCount <= 0)
        return 0;

    for (int slot = 0; slot < 4; slot++)
    {
        const u8* key = &rawProfile[0x80 + slot * 16];
        for (int i = 0; i < byteCount; i++)
        {
            if (key[i] != 0 && key[i] != 0xFF)
                return slot;
        }
    }

    return 0;
}

static void decodeFirmwareWifiWepKey(char* outText, u32 outTextLength, const u8* rawProfile, u8 wepMode)
{
    if (!outText || outTextLength == 0)
        return;

    outText[0] = '\0';
    if (!rawProfile)
        return;

    const int byteCount = getFirmwareWifiWepByteCount(wepMode);
    if (byteCount <= 0)
        return;

    const int slot = findFirmwareWifiWepKeySlot(rawProfile, byteCount);
    const u8* key = &rawProfile[0x80 + slot * 16];

    if (isFirmwareWifiHexWepMode(wepMode))
    {
        static const char kHexDigits[] = "0123456789ABCDEF";
        const u32 maxByteCount = (outTextLength - 1) / 2;
        const int clampedByteCount = std::min<int>(byteCount, (int)maxByteCount);
        for (int i = 0; i < clampedByteCount; i++)
        {
            outText[i * 2 + 0] = kHexDigits[(key[i] >> 4) & 0x0F];
            outText[i * 2 + 1] = kHexDigits[key[i] & 0x0F];
        }
        outText[clampedByteCount * 2] = '\0';
        return;
    }

    int outIndex = 0;
    while (outIndex < byteCount && outIndex < (int)outTextLength - 1)
    {
        const u8 ch = key[outIndex];
        if (ch == 0 || ch == 0xFF)
            break;
        outText[outIndex] = (char)ch;
        outIndex++;
    }
    outText[outIndex] = '\0';
}

static bool isIpEmpty(const u8* ip)
{
    return ip[0] == 0 && ip[1] == 0 && ip[2] == 0 && ip[3] == 0;
}

static bool isRawWifiAutomaticIp(const u8* rawProfile)
{
    return !rawProfile || isIpEmpty(&rawProfile[0xC0]);
}

static bool isRawWifiAutomaticDns(const u8* rawProfile)
{
    return !rawProfile
        || (isIpEmpty(&rawProfile[0xC8]) && isIpEmpty(&rawProfile[0xCC]));
}

void SettingsInfoBottomSheetView::LoadWifiProfiles()
{
    alignas(32) u8 rawProfile[FW_IPC_WIFI_PROFILE_SIZE];

    for (int i = 0; i < kWifiProfileCount; i++)
    {
        auto& profile = _wifiProfiles[i];
        std::memset(&profile, 0, sizeof(profile));

        if (!firmware_readWifiProfile(i, rawProfile, sizeof(rawProfile)))
            continue;

        profile.connectionStatus = rawProfile[0xE7];
        profile.configured = profile.connectionStatus != 0xFF;

        const int ssidLength = getFirmwareWifiSsidLength(rawProfile);
        if (ssidLength > 0)
        {
            std::memcpy(profile.ssid, &rawProfile[0x40], (size_t)ssidLength);
            profile.ssid[ssidLength] = '\0';
        }

        profile.wepMode = rawProfile[0xE6];
        decodeFirmwareWifiWepKey(profile.wepKey, sizeof(profile.wepKey), rawProfile, profile.wepMode);
        std::memcpy(profile.ipAddress, &rawProfile[0xC0], 4);
        std::memcpy(profile.gateway, &rawProfile[0xC4], 4);
        std::memcpy(profile.primaryDns, &rawProfile[0xC8], 4);
        std::memcpy(profile.secondaryDns, &rawProfile[0xCC], 4);
        profile.subnetPrefix = rawProfile[0xD0];

        auto& backup = _wifiManualSettingsBackups[i];
        if (!isIpEmpty(profile.ipAddress)
            || !isIpEmpty(profile.gateway)
            || profile.subnetPrefix != 0)
        {
            backup.hasIpSettings = true;
            std::memcpy(backup.ipAddress, profile.ipAddress, sizeof(profile.ipAddress));
            std::memcpy(backup.gateway, profile.gateway, sizeof(profile.gateway));
            backup.subnetPrefix = profile.subnetPrefix;
        }
        if (!isIpEmpty(profile.primaryDns) || !isIpEmpty(profile.secondaryDns))
        {
            backup.hasDnsSettings = true;
            std::memcpy(backup.primaryDns, profile.primaryDns, sizeof(profile.primaryDns));
            std::memcpy(backup.secondaryDns, profile.secondaryDns, sizeof(profile.secondaryDns));
        }
    }

    _wifiProfilesRevision = firmware_getWifiProfilesRevision();
}

void SettingsInfoBottomSheetView::EnterWifiList()
{
    _wifiValueEditMode = WifiValueEditMode::None;
    LoadWifiProfiles();
    _wifiListSelection = 0;
    SetPage(Page::WifiList);
}

void SettingsInfoBottomSheetView::RefreshWifiListLabels()
{
    for (int i = 0; i < kVisibleLogEntries; i++)
    {
        if (i < kWifiProfileCount)
        {
            char line[48];
            const auto& profile = _wifiProfiles[i];
            if (profile.configured)
            {
                mini_snprintf(line, sizeof(line), "%c %d: %s",
                    i == _wifiListSelection ? '>' : ' ',
                    i + 1, profile.ssid);
            }
            else
            {
                mini_snprintf(line, sizeof(line), "%c %d:",
                    i == _wifiListSelection ? '>' : ' ',
                    i + 1);
            }
            _logListEntryLabels[i].SetText(line);
        }
        else
        {
            _logListEntryLabels[i].SetText("");
        }
    }
}

void SettingsInfoBottomSheetView::SetWifiListSelection(int index)
{
    if (index < 0) index = 0;
    if (index >= kWifiProfileCount) index = kWifiProfileCount - 1;
    _wifiListSelection = index;
    RefreshWifiListLabels();
    _styleDirty = true;
}

void SettingsInfoBottomSheetView::EnterWifiDetail(int profileIndex)
{
    if (profileIndex < 0 || profileIndex >= kWifiProfileCount)
        return;

    _wifiValueEditMode = WifiValueEditMode::None;
    _wifiDetailProfileIndex = profileIndex;
    _wifiDetailSelection = 0;
    _wifiDetailScroll = 0;
    BuildWifiDetailLines(profileIndex);
    SetPage(Page::WifiDetail);
}

void SettingsInfoBottomSheetView::BuildWifiDetailLines(int profileIndex)
{
    memset(_infoLineTexts, 0, sizeof(_infoLineTexts));
    _infoLineCount = 0;

    const auto& profile = _wifiProfiles[profileIndex];
    const bool isAutomaticIp = profile.configured && isIpEmpty(profile.ipAddress);
    const bool isAutomaticDns = profile.configured
        && isIpEmpty(profile.primaryDns)
        && isIpEmpty(profile.secondaryDns);

    char line[96];

    if (profile.configured)
        mini_snprintf(line, sizeof(line), "SSID: %s", profile.ssid);
    else
        mini_snprintf(line, sizeof(line), "SSID: ");
    setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, line);

    {
        const char* wepKeyText = "";
        if (profile.configured)
            wepKeyText = profile.wepKey[0] != '\0' ? profile.wepKey : "None";
        mini_snprintf(line, sizeof(line), "WEP Key: %s", wepKeyText);
        setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, line);
    }

    mini_snprintf(line, sizeof(line), "Auto-obtain IP Address: %s",
        !profile.configured ? "" : isAutomaticIp ? "Yes" : "No");
    setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, line);

    if (profile.configured && !isAutomaticIp)
    {
        char valueText[32];
        const bool isEditing = _wifiValueEditMode == WifiValueEditMode::IpAddress;
        const int focusSlot = getWifiAddressFocusSlotForLine(kWifiDetailIpAddressLineIndex);
        formatEditableIpValue(
            valueText, sizeof(valueText),
            isEditing ? _wifiValueEditState.octets : profile.ipAddress,
            isEditing ? _wifiValueEditState.digits : nullptr,
            isEditing ? _wifiValueEditPart : -1,
            (!isEditing && _wifiDetailSelection == kWifiDetailIpAddressLineIndex) ? _wifiAddressFocusParts[focusSlot] : -1);
        mini_snprintf(line, sizeof(line), "  IP Address: %s", valueText);
    }
    else
        mini_snprintf(line, sizeof(line), "  IP Address: ");
    setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, line);

    if (profile.configured && !isAutomaticIp)
    {
        char valueText[32];
        const bool isEditing = _wifiValueEditMode == WifiValueEditMode::Gateway;
        const int focusSlot = getWifiAddressFocusSlotForLine(kWifiDetailGatewayLineIndex);
        formatEditableIpValue(
            valueText, sizeof(valueText),
            isEditing ? _wifiValueEditState.octets : profile.gateway,
            isEditing ? _wifiValueEditState.digits : nullptr,
            isEditing ? _wifiValueEditPart : -1,
            (!isEditing && _wifiDetailSelection == kWifiDetailGatewayLineIndex) ? _wifiAddressFocusParts[focusSlot] : -1);
        mini_snprintf(line, sizeof(line), "  Gateway: %s", valueText);
    }
    else
        mini_snprintf(line, sizeof(line), "  Gateway: ");
    setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, line);

    if (profile.configured && !isAutomaticIp)
    {
        char valueText[40];
        const bool isEditing = _wifiValueEditMode == WifiValueEditMode::SubnetMask;
        formatEditableSubnetMaskValue(
            valueText, sizeof(valueText),
            isEditing ? _wifiValueEditState.subnetPrefix : profile.subnetPrefix,
            isEditing,
            !isEditing && _wifiDetailSelection == kWifiDetailSubnetMaskLineIndex);
        mini_snprintf(line, sizeof(line), "  Subnet Mask: %s", valueText);
    }
    else
        mini_snprintf(line, sizeof(line), "  Subnet Mask: ");
    setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, line);

    mini_snprintf(line, sizeof(line), "Auto-obtain DNS: %s",
        !profile.configured ? "" : isAutomaticDns ? "Yes" : "No");
    setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, line);

    if (profile.configured && !isAutomaticDns)
    {
        char valueText[32];
        const bool isEditing = _wifiValueEditMode == WifiValueEditMode::PrimaryDns;
        const int focusSlot = getWifiAddressFocusSlotForLine(kWifiDetailPrimaryDnsLineIndex);
        formatEditableIpValue(
            valueText, sizeof(valueText),
            isEditing ? _wifiValueEditState.octets : profile.primaryDns,
            isEditing ? _wifiValueEditState.digits : nullptr,
            isEditing ? _wifiValueEditPart : -1,
            (!isEditing && _wifiDetailSelection == kWifiDetailPrimaryDnsLineIndex) ? _wifiAddressFocusParts[focusSlot] : -1);
        mini_snprintf(line, sizeof(line), "  Primary DNS: %s", valueText);
    }
    else
        mini_snprintf(line, sizeof(line), "  Primary DNS: ");
    setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, line);

    if (profile.configured && !isAutomaticDns)
    {
        char valueText[32];
        const bool isEditing = _wifiValueEditMode == WifiValueEditMode::SecondaryDns;
        const int focusSlot = getWifiAddressFocusSlotForLine(kWifiDetailSecondaryDnsLineIndex);
        formatEditableIpValue(
            valueText, sizeof(valueText),
            isEditing ? _wifiValueEditState.octets : profile.secondaryDns,
            isEditing ? _wifiValueEditState.digits : nullptr,
            isEditing ? _wifiValueEditPart : -1,
            (!isEditing && _wifiDetailSelection == kWifiDetailSecondaryDnsLineIndex) ? _wifiAddressFocusParts[focusSlot] : -1);
        mini_snprintf(line, sizeof(line), "  Secondary DNS: %s", valueText);
    }
    else
        mini_snprintf(line, sizeof(line), "  Secondary DNS: ");
    setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, line);

    mini_snprintf(line, sizeof(line), "Erase Connection");
    setInfoLineText(_infoLineTexts[_infoLineCount++], kInfoLineChars + 1, line);
}

void SettingsInfoBottomSheetView::SetWifiDetailSelection(int index)
{
    if (_infoLineCount <= 0)
    {
        _wifiDetailSelection = 0;
        _wifiDetailScroll = 0;
        return;
    }

    const int oldSelection = _wifiDetailSelection;

    if (index < 0) index = 0;
    if (index >= _infoLineCount) index = _infoLineCount - 1;

    const int direction = index < oldSelection ? -1 : 1;
    _wifiDetailSelection = FindWifiDetailSelectableLine(index, direction);

    if (_wifiDetailSelection < _wifiDetailScroll)
        _wifiDetailScroll = _wifiDetailSelection;
    else if (_wifiDetailSelection >= _wifiDetailScroll + kVisibleInfoLines)
        _wifiDetailScroll = _wifiDetailSelection - kVisibleInfoLines + 1;

    BuildWifiDetailLines(_wifiDetailProfileIndex);
    RefreshInfoLabels();
    _styleDirty = true;
}

bool SettingsInfoBottomSheetView::IsWifiValueEditing() const
{
    return _wifiValueEditMode != WifiValueEditMode::None;
}

void SettingsInfoBottomSheetView::ToggleWifiDetailFocusPart(int delta)
{
    if (delta == 0 || IsWifiValueEditing())
        return;

    const int lineIndex = _wifiDetailSelection;
    if (!IsWifiDetailLineSelectable(lineIndex))
        return;

    if (isWifiIpLineIndex(lineIndex))
    {
        const int focusSlot = getWifiAddressFocusSlotForLine(lineIndex);
        if (focusSlot < 0)
            return;

        _wifiAddressFocusParts[focusSlot] = wrapValue(_wifiAddressFocusParts[focusSlot] + delta, 0, 3);
        BuildWifiDetailLines(_wifiDetailProfileIndex);
        RefreshInfoLabelForLineIndex(lineIndex);
        return;
    }

    if (lineIndex == kWifiDetailSubnetMaskLineIndex)
    {
        BuildWifiDetailLines(_wifiDetailProfileIndex);
        RefreshInfoLabelForLineIndex(lineIndex);
    }
}

void SettingsInfoBottomSheetView::BeginWifiDetailValueEdit()
{
    if (IsWifiValueEditing() || !IsWifiDetailLineSelectable(_wifiDetailSelection))
        return;

    const auto& profile = _wifiProfiles[_wifiDetailProfileIndex];

    switch (_wifiDetailSelection)
    {
        case kWifiDetailIpAddressLineIndex:
            std::memcpy(_wifiValueEditState.octets, profile.ipAddress, sizeof(profile.ipAddress));
            setIpDigitsFromAddress(_wifiValueEditState.digits, profile.ipAddress);
            _wifiValueEditMode = WifiValueEditMode::IpAddress;
            _wifiValueEditPart = _wifiAddressFocusParts[getWifiAddressFocusSlotForLine(_wifiDetailSelection)] * 3;
            break;

        case kWifiDetailGatewayLineIndex:
            std::memcpy(_wifiValueEditState.octets, profile.gateway, sizeof(profile.gateway));
            setIpDigitsFromAddress(_wifiValueEditState.digits, profile.gateway);
            _wifiValueEditMode = WifiValueEditMode::Gateway;
            _wifiValueEditPart = _wifiAddressFocusParts[getWifiAddressFocusSlotForLine(_wifiDetailSelection)] * 3;
            break;

        case kWifiDetailSubnetMaskLineIndex:
            _wifiValueEditState.subnetPrefix = std::min<int>(profile.subnetPrefix, 32);
            _wifiValueEditMode = WifiValueEditMode::SubnetMask;
            _wifiValueEditPart = 0;
            break;

        case kWifiDetailPrimaryDnsLineIndex:
            std::memcpy(_wifiValueEditState.octets, profile.primaryDns, sizeof(profile.primaryDns));
            setIpDigitsFromAddress(_wifiValueEditState.digits, profile.primaryDns);
            _wifiValueEditMode = WifiValueEditMode::PrimaryDns;
            _wifiValueEditPart = _wifiAddressFocusParts[getWifiAddressFocusSlotForLine(_wifiDetailSelection)] * 3;
            break;

        case kWifiDetailSecondaryDnsLineIndex:
            std::memcpy(_wifiValueEditState.octets, profile.secondaryDns, sizeof(profile.secondaryDns));
            setIpDigitsFromAddress(_wifiValueEditState.digits, profile.secondaryDns);
            _wifiValueEditMode = WifiValueEditMode::SecondaryDns;
            _wifiValueEditPart = _wifiAddressFocusParts[getWifiAddressFocusSlotForLine(_wifiDetailSelection)] * 3;
            break;

        default:
            return;
    }

    BuildWifiDetailLines(_wifiDetailProfileIndex);
    RefreshInfoLabelForLineIndex(_wifiDetailSelection);
}

void SettingsInfoBottomSheetView::CancelWifiDetailValueEdit()
{
    if (!IsWifiValueEditing())
        return;

    _wifiValueEditMode = WifiValueEditMode::None;
    BuildWifiDetailLines(_wifiDetailProfileIndex);
    RefreshInfoLabelForLineIndex(_wifiDetailSelection);
}

bool SettingsInfoBottomSheetView::MoveWifiDetailEditPart(int delta)
{
    if (!IsWifiValueEditing() || delta == 0)
        return false;

    switch (_wifiValueEditMode)
    {
        case WifiValueEditMode::IpAddress:
        case WifiValueEditMode::Gateway:
        case WifiValueEditMode::PrimaryDns:
        case WifiValueEditMode::SecondaryDns:
            _wifiValueEditPart = wrapValue(_wifiValueEditPart + delta, 0, 11);
            {
                const int focusSlot = getWifiAddressFocusSlotForLine(_wifiDetailSelection);
                if (focusSlot >= 0)
                    _wifiAddressFocusParts[focusSlot] = _wifiValueEditPart / 3;
            }
            BuildWifiDetailLines(_wifiDetailProfileIndex);
            RefreshInfoLabelForLineIndex(_wifiDetailSelection);
            return true;

        default:
            return false;
    }
}

bool SettingsInfoBottomSheetView::AdjustWifiDetailEditValue(int delta)
{
    if (!IsWifiValueEditing() || delta == 0)
        return false;

    switch (_wifiValueEditMode)
    {
        case WifiValueEditMode::IpAddress:
        case WifiValueEditMode::Gateway:
        case WifiValueEditMode::PrimaryDns:
        case WifiValueEditMode::SecondaryDns:
            if (!adjustIpDigitValue(_wifiValueEditState.digits, _wifiValueEditPart, delta))
                return false;
            BuildWifiDetailLines(_wifiDetailProfileIndex);
            RefreshInfoLabelForLineIndex(_wifiDetailSelection);
            return true;

        case WifiValueEditMode::SubnetMask:
            _wifiValueEditState.subnetPrefix = (u8)wrapValue(
                (int)_wifiValueEditState.subnetPrefix + delta,
                0, 32);
            BuildWifiDetailLines(_wifiDetailProfileIndex);
            RefreshInfoLabelForLineIndex(_wifiDetailSelection);
            return true;

        default:
            return false;
    }
}

bool SettingsInfoBottomSheetView::CommitWifiDetailValueEdit()
{
    if (!IsWifiValueEditing())
        return false;

    alignas(32) u8 rawProfile[FW_IPC_WIFI_PROFILE_SIZE];
    if (!firmware_readWifiProfile(_wifiDetailProfileIndex, rawProfile, sizeof(rawProfile)))
        return false;

    switch (_wifiValueEditMode)
    {
        case WifiValueEditMode::IpAddress:
        {
            u8 editedAddress[4];
            copyClampedIpDigitsToAddress(editedAddress, _wifiValueEditState.digits);
            std::memcpy(&rawProfile[0xC0], editedAddress, sizeof(editedAddress));
            break;
        }

        case WifiValueEditMode::Gateway:
        {
            u8 editedAddress[4];
            copyClampedIpDigitsToAddress(editedAddress, _wifiValueEditState.digits);
            std::memcpy(&rawProfile[0xC4], editedAddress, sizeof(editedAddress));
            break;
        }

        case WifiValueEditMode::SubnetMask:
            rawProfile[0xD0] = _wifiValueEditState.subnetPrefix;
            break;

        case WifiValueEditMode::PrimaryDns:
        {
            u8 editedAddress[4];
            copyClampedIpDigitsToAddress(editedAddress, _wifiValueEditState.digits);
            std::memcpy(&rawProfile[0xC8], editedAddress, sizeof(editedAddress));
            break;
        }

        case WifiValueEditMode::SecondaryDns:
        {
            u8 editedAddress[4];
            copyClampedIpDigitsToAddress(editedAddress, _wifiValueEditState.digits);
            std::memcpy(&rawProfile[0xCC], editedAddress, sizeof(editedAddress));
            break;
        }

        default:
            return false;
    }

    if (!firmware_writeWifiProfile(_wifiDetailProfileIndex, rawProfile, sizeof(rawProfile)))
        return false;

    _wifiValueEditMode = WifiValueEditMode::None;
    RefreshWifiProfilesIfChanged();
    SetWifiDetailSelection(_wifiDetailSelection);
    return true;
}

bool SettingsInfoBottomSheetView::IsWifiProfileConfigured(int profileIndex) const
{
    return profileIndex >= 0
        && profileIndex < kWifiProfileCount
        && _wifiProfiles[profileIndex].configured;
}

bool SettingsInfoBottomSheetView::IsWifiAutomaticIp(int profileIndex) const
{
    if (!IsWifiProfileConfigured(profileIndex))
        return true;

    return isIpEmpty(_wifiProfiles[profileIndex].ipAddress);
}

bool SettingsInfoBottomSheetView::IsWifiAutomaticDns(int profileIndex) const
{
    if (!IsWifiProfileConfigured(profileIndex))
        return true;

    const auto& profile = _wifiProfiles[profileIndex];
    return isIpEmpty(profile.primaryDns) && isIpEmpty(profile.secondaryDns);
}

bool SettingsInfoBottomSheetView::IsWifiDetailLineSelectable(int lineIndex) const
{
    if (lineIndex < 0 || lineIndex >= _infoLineCount)
        return false;

    if (lineIndex == kWifiDetailSsidLineIndex || lineIndex == kWifiDetailWepKeyLineIndex)
        return true;

    if (!IsWifiProfileConfigured(_wifiDetailProfileIndex))
        return false;

    if (lineIndex == kWifiDetailAutoIpLineIndex || lineIndex == kWifiDetailAutoDnsLineIndex)
        return true;

    if (lineIndex == kWifiDetailEraseLineIndex)
        return true;

    if (lineIndex >= kWifiDetailIpAddressLineIndex && lineIndex <= kWifiDetailSubnetMaskLineIndex)
        return !IsWifiAutomaticIp(_wifiDetailProfileIndex);

    if (lineIndex >= kWifiDetailPrimaryDnsLineIndex && lineIndex <= kWifiDetailSecondaryDnsLineIndex)
        return !IsWifiAutomaticDns(_wifiDetailProfileIndex);

    return false;
}

int SettingsInfoBottomSheetView::FindWifiDetailSelectableLine(int index, int direction) const
{
    if (_infoLineCount <= 0)
        return 0;

    if (direction == 0)
        direction = 1;

    if (index < 0)
        index = 0;
    if (index >= _infoLineCount)
        index = _infoLineCount - 1;

    if (IsWifiDetailLineSelectable(index))
        return index;

    for (int i = index + direction; i >= 0 && i < _infoLineCount; i += direction)
    {
        if (IsWifiDetailLineSelectable(i))
            return i;
    }

    const int oppositeDirection = -direction;
    for (int i = index + oppositeDirection; i >= 0 && i < _infoLineCount; i += oppositeDirection)
    {
        if (IsWifiDetailLineSelectable(i))
            return i;
    }

    for (int i = 0; i < _infoLineCount; i++)
    {
        if (IsWifiDetailLineSelectable(i))
            return i;
    }

    return 0;
}

bool SettingsInfoBottomSheetView::ToggleWifiDetailAutoIp()
{
    if (!IsWifiProfileConfigured(_wifiDetailProfileIndex))
        return false;

    alignas(32) u8 rawProfile[FW_IPC_WIFI_PROFILE_SIZE];
    if (!firmware_readWifiProfile(_wifiDetailProfileIndex, rawProfile, sizeof(rawProfile)))
        return false;

    const bool isAutomaticIp = isRawWifiAutomaticIp(rawProfile);
    const bool isAutomaticDns = isRawWifiAutomaticDns(rawProfile);
    auto& backup = _wifiManualSettingsBackups[_wifiDetailProfileIndex];

    if (isAutomaticIp)
    {
        if (!backup.hasIpSettings)
        {
            backup.hasIpSettings = true;
            backup.ipAddress[0] = 192;
            backup.ipAddress[1] = 168;
            backup.ipAddress[2] = 1;
            backup.ipAddress[3] = 100;
            backup.gateway[0] = 192;
            backup.gateway[1] = 168;
            backup.gateway[2] = 1;
            backup.gateway[3] = 1;
            backup.subnetPrefix = 24;
        }

        std::memcpy(&rawProfile[0xC0], backup.ipAddress, sizeof(backup.ipAddress));
        std::memcpy(&rawProfile[0xC4], backup.gateway, sizeof(backup.gateway));
        rawProfile[0xD0] = backup.subnetPrefix;

        if (isAutomaticDns)
        {
            if (!backup.hasDnsSettings)
            {
                backup.hasDnsSettings = true;
                backup.primaryDns[0] = backup.gateway[0];
                backup.primaryDns[1] = backup.gateway[1];
                backup.primaryDns[2] = backup.gateway[2];
                backup.primaryDns[3] = backup.gateway[3];
                std::memset(backup.secondaryDns, 0, sizeof(backup.secondaryDns));
            }

            std::memcpy(&rawProfile[0xC8], backup.primaryDns, sizeof(backup.primaryDns));
            std::memcpy(&rawProfile[0xCC], backup.secondaryDns, sizeof(backup.secondaryDns));
        }
    }
    else
    {
        backup.hasIpSettings = true;
        std::memcpy(backup.ipAddress, &rawProfile[0xC0], sizeof(backup.ipAddress));
        std::memcpy(backup.gateway, &rawProfile[0xC4], sizeof(backup.gateway));
        backup.subnetPrefix = rawProfile[0xD0];

        std::memset(&rawProfile[0xC0], 0, 4);
        std::memset(&rawProfile[0xC4], 0, 4);
        rawProfile[0xD0] = 0;
    }

    if (!firmware_writeWifiProfile(_wifiDetailProfileIndex, rawProfile, sizeof(rawProfile)))
        return false;

    RefreshWifiProfilesIfChanged();
    SetWifiDetailSelection(_wifiDetailSelection);
    return true;
}

bool SettingsInfoBottomSheetView::ToggleWifiDetailAutoDns()
{
    if (!IsWifiProfileConfigured(_wifiDetailProfileIndex))
        return false;

    alignas(32) u8 rawProfile[FW_IPC_WIFI_PROFILE_SIZE];
    if (!firmware_readWifiProfile(_wifiDetailProfileIndex, rawProfile, sizeof(rawProfile)))
        return false;

    const bool isAutomaticIp = isRawWifiAutomaticIp(rawProfile);
    const bool isAutomaticDns = isRawWifiAutomaticDns(rawProfile);
    auto& backup = _wifiManualSettingsBackups[_wifiDetailProfileIndex];

    if (isAutomaticDns)
    {
        if (!backup.hasDnsSettings)
        {
            backup.hasDnsSettings = true;
            backup.primaryDns[0] = 192;
            backup.primaryDns[1] = 168;
            backup.primaryDns[2] = 1;
            backup.primaryDns[3] = 1;
            std::memset(backup.secondaryDns, 0, sizeof(backup.secondaryDns));
        }

        std::memcpy(&rawProfile[0xC8], backup.primaryDns, sizeof(backup.primaryDns));
        std::memcpy(&rawProfile[0xCC], backup.secondaryDns, sizeof(backup.secondaryDns));
    }
    else
    {
        if (!isAutomaticIp)
            return false;

        backup.hasDnsSettings = true;
        std::memcpy(backup.primaryDns, &rawProfile[0xC8], sizeof(backup.primaryDns));
        std::memcpy(backup.secondaryDns, &rawProfile[0xCC], sizeof(backup.secondaryDns));

        std::memset(&rawProfile[0xC8], 0, 4);
        std::memset(&rawProfile[0xCC], 0, 4);
    }

    if (!firmware_writeWifiProfile(_wifiDetailProfileIndex, rawProfile, sizeof(rawProfile)))
        return false;

    RefreshWifiProfilesIfChanged();
    SetWifiDetailSelection(_wifiDetailSelection);
    return true;
}

bool SettingsInfoBottomSheetView::EraseWifiDetailConnection()
{
    if (_wifiDetailProfileIndex < 0 || _wifiDetailProfileIndex >= kWifiProfileCount)
        return false;

    alignas(32) u8 rawProfile[FW_IPC_WIFI_PROFILE_SIZE];
    std::memset(rawProfile, 0xFF, sizeof(rawProfile));

    if (!firmware_writeWifiProfile(_wifiDetailProfileIndex, rawProfile, sizeof(rawProfile)))
        return false;

    _wifiManualSettingsBackups[_wifiDetailProfileIndex] = WifiManualSettingsBackup{};
    RefreshWifiProfilesIfChanged();
    SetWifiDetailSelection(0);
    return true;
}

bool SettingsInfoBottomSheetView::CycleWifiDetailFieldValue(int delta)
{
    if (delta == 0)
        return false;

    if (_wifiDetailSelection == kWifiDetailAutoIpLineIndex)
        return ToggleWifiDetailAutoIp();

    if (_wifiDetailSelection == kWifiDetailAutoDnsLineIndex)
        return ToggleWifiDetailAutoDns();

    return false;
}

void SettingsInfoBottomSheetView::HandleWifiDetailFieldAction()
{
    if (_wifiDetailProfileIndex < 0 || _wifiDetailProfileIndex >= kWifiProfileCount)
        return;

    if (_wifiDetailSelection == kWifiDetailSsidLineIndex)
    {
        _romBrowserController->RequestFirmwareUserSettingsEdit(
            IRomBrowserController::EncodeFirmwareWifiSsidField(_wifiDetailProfileIndex));
        return;
    }

    if (_wifiDetailSelection == kWifiDetailWepKeyLineIndex)
    {
        _romBrowserController->RequestFirmwareUserSettingsEdit(
            IRomBrowserController::EncodeFirmwareWifiWepKeyField(_wifiDetailProfileIndex));
        return;
    }

    if (_wifiDetailSelection == kWifiDetailEraseLineIndex)
        EraseWifiDetailConnection();
}

void SettingsInfoBottomSheetView::RefreshWifiProfilesIfChanged()
{
    const u32 wifiProfilesRevision = firmware_getWifiProfilesRevision();
    if (wifiProfilesRevision == _wifiProfilesRevision)
        return;

    const int listSelection = _wifiListSelection;
    const int detailSelection = _wifiDetailSelection;
    _wifiValueEditMode = WifiValueEditMode::None;
    LoadWifiProfiles();

    if (_page == Page::WifiList)
    {
        SetWifiListSelection(listSelection);
        return;
    }

    BuildWifiDetailLines(_wifiDetailProfileIndex);
    SetWifiDetailSelection(detailSelection);
}

void SettingsInfoBottomSheetView::PollFirmwareFieldChanges()
{
    if (PersonalData->nameLen != _snapshotNameLen)
    {
        _snapshotNameLen = PersonalData->nameLen;
        RefreshInfoLineContent(IRomBrowserController::kFirmwareUserNameField);
    }
    if (PersonalData->birthDay != _snapshotBirthDay
        || PersonalData->birthMonth != _snapshotBirthMonth)
    {
        _snapshotBirthDay = PersonalData->birthDay;
        _snapshotBirthMonth = PersonalData->birthMonth;
        RefreshInfoLineContent(IRomBrowserController::kFirmwareBirthdayField);
    }
    if (PersonalData->messageLen != _snapshotMessageLen)
    {
        _snapshotMessageLen = PersonalData->messageLen;
        RefreshInfoLineContent(IRomBrowserController::kFirmwareMessageField);
    }
}

void SettingsInfoBottomSheetView::RebuildInfoPageContent()
{
    BuildInfoLines();
    RefreshInfoLabels();
    _clockRefreshFramesRemaining = kClockRefreshIntervalFrames;
    _styleDirty = true;
    _layoutDirty = true;
}

void SettingsInfoBottomSheetView::UpdateDebugPageText()
{
    const bool showInitialSetupPrompt = !Environment::IsDsiMode();

    _pageTitleLabel.SetText("Debug");
    _pageSummaryLabel.SetText("");
    _pageStatusLabel.SetText(_debugMenuSelection == 0 ? "> Status:" : "  Status:");
    _pageValueLabel.SetText(_romBrowserController->IsDebugLogFileEnabled() ? "ON" : "OFF");
    _pageDetailLabel1.SetText(_debugMenuSelection == 1 ? "> View All Logs" : "  View All Logs");
    if (showInitialSetupPrompt)
    {
        char settingsLostLine[48];
        mini_snprintf(settingsLostLine, sizeof(settingsLostLine), "%c DS Menu Initial Setup: %s",
            _debugMenuSelection == 2 ? '>' : ' ',
            PersonalData->settingsLost ? "ON" : "OFF");
        _pageMetaLabel.SetText(settingsLostLine);
    }
    else
    {
        _pageMetaLabel.SetText("");
        if (_debugMenuSelection > 1)
            _debugMenuSelection = 1;
    }

    _styleDirty = true;
}

void SettingsInfoBottomSheetView::ScheduleDeferredFirmwareWrite()
{
    _pendingDeferredFirmwareWrite = true;
    _pendingDeferredFirmwareWriteFramesRemaining = kDeferredFirmwareWriteFrames;
}

void SettingsInfoBottomSheetView::FlushDeferredFirmwareWrite()
{
    if (!_pendingDeferredFirmwareWrite)
        return;

    _pendingDeferredFirmwareWrite = false;
    _pendingDeferredFirmwareWriteFramesRemaining = 0;
    _romBrowserController->RequestFirmwareUserSettingsEdit(
        IRomBrowserController::kFirmwareWriteOnlyRequest);
}

void SettingsInfoBottomSheetView::RefreshVisualStyles()
{
    auto bgColor = _materialColorScheme->GetColor(md::sys::color::surfaceContainerLow);
    auto fgColor = _materialColorScheme->onSurface;
    auto fgVariant = _materialColorScheme->onSurfaceVariant;
    auto accentColor = _materialColorScheme->primary;
    auto offColor = _materialColorScheme->outline;

    _titleLabel.SetBackgroundColor(bgColor);
    _titleLabel.SetForegroundColor(fgColor);

    for (int i = 0; i < kVisibleInfoLines; i++)
    {
        _infoLineLabels[i].SetBackgroundColor(bgColor);
        if (_page == Page::Information)
        {
            const int lineIndex = _infoScroll + i;
            _infoLineLabels[i].SetForegroundColor(
                (lineIndex == _infoSelection && lineIndex < _infoLineCount)
                    ? accentColor : fgColor);
        }
        else if (_page == Page::WifiDetail)
        {
            const int lineIndex = _wifiDetailScroll + i;
            const bool isSelected = lineIndex == _wifiDetailSelection && lineIndex < _infoLineCount;
            const bool isDisabled = lineIndex < _infoLineCount && !IsWifiDetailLineSelectable(lineIndex);
            _infoLineLabels[i].SetForegroundColor(
                isSelected ? accentColor : isDisabled ? fgVariant : fgColor);
        }
        else
        {
            _infoLineLabels[i].SetForegroundColor(fgColor);
        }
    }

    _modeLabel.SetBackgroundColor(bgColor);
    _modeLabel.SetForegroundColor(fgVariant);
    _consoleLabel.SetBackgroundColor(bgColor);
    _consoleLabel.SetForegroundColor(fgVariant);
    _usrcheatLabel.SetBackgroundColor(bgColor);
    _usrcheatLabel.SetForegroundColor(fgVariant);
    _touchLabel.SetBackgroundColor(bgColor);
    _touchLabel.SetForegroundColor(fgVariant);
    _touchValueLabel.SetBackgroundColor(bgColor);
    _touchValueLabel.SetForegroundColor(fgColor);
    for (auto& label : _startUpHintLabels)
    {
        label.SetBackgroundColor(bgColor);
        label.SetForegroundColor(fgVariant);
    }
    _pageTitleLabel.SetBackgroundColor(bgColor);
    _pageTitleLabel.SetForegroundColor(accentColor);
    _pageSummaryLabel.SetBackgroundColor(bgColor);
    _pageSummaryLabel.SetForegroundColor(_page == Page::LogViewer ? fgColor : fgVariant);
    _pageStatusLabel.SetBackgroundColor(bgColor);
    _pageStatusLabel.SetForegroundColor(
        (_page == Page::DebugLogs && _debugMenuSelection == 0) ? accentColor : fgVariant);
    _pageValueLabel.SetBackgroundColor(bgColor);
    _pageValueLabel.SetForegroundColor(
        (_page == Page::DebugLogs && _debugMenuSelection == 0)
            ? accentColor
            : (_romBrowserController->IsDebugLogFileEnabled() ? fgColor : offColor));
    _pageDetailLabel1.SetBackgroundColor(bgColor);
    _pageDetailLabel1.SetForegroundColor(
        (_page == Page::DebugLogs && _debugMenuSelection == 1) ? accentColor : fgVariant);
    _pageMetaLabel.SetBackgroundColor(bgColor);
    _pageMetaLabel.SetForegroundColor(
        (_page == Page::DebugLogs && _debugMenuSelection == 2) ? accentColor : fgVariant);

    for (int i = 0; i < kVisibleLogEntries; i++)
    {
        _logListEntryLabels[i].SetBackgroundColor(bgColor);
        if (_page == Page::LogFiles)
        {
            const int entryIndex = _logFileScroll + i;
            _logListEntryLabels[i].SetForegroundColor(
                (entryIndex == _selectedLogFile && entryIndex < _logFileCount)
                    ? accentColor : fgVariant);
        }
        else if (_page == Page::WifiList)
        {
            _logListEntryLabels[i].SetForegroundColor(
                (i == _wifiListSelection && i < kWifiProfileCount)
                    ? accentColor : fgVariant);
        }
        else
        {
            _logListEntryLabels[i].SetForegroundColor(fgVariant);
        }
    }

    for (auto& label : _logViewerLineLabels)
    {
        label.SetBackgroundColor(bgColor);
        label.SetForegroundColor(fgColor);
    }

    _styleDirty = false;
}

void SettingsInfoBottomSheetView::RefreshLayout()
{
    const bool showStartUpHint = ShouldShowStartUpHint();

    _titleLabel.SetPosition(TITLE_LABEL_X, _position.y + TITLE_LABEL_Y);

    if (_page == Page::Information)
    {
        for (int i = 0; i < kVisibleInfoLines; i++)
            _infoLineLabels[i].SetPosition(INFO_LEFT_LABEL_X, _position.y + INFO_FIRST_LABEL_Y + i * INFO_LINE_SPACING);

        if (showStartUpHint)
        {
            for (int i = 0; i < kStartUpHintLines; i++)
            {
                _startUpHintLabels[i].SetPosition(
                    STARTUP_HINT_TEXT_X,
                    _position.y + STARTUP_HINT_LINE1_Y + i * STARTUP_HINT_LINE_SPACING);
            }
        }
        else
        {
            hideLabels(_startUpHintLabels);
        }

        hideLabel(_consoleLabel);
        hideLabel(_modeLabel);
        hideLabel(_usrcheatLabel);
        hideLabel(_touchLabel);
        hideLabel(_touchValueLabel);
        hideLabel(_pageTitleLabel);
        hideLabel(_pageSummaryLabel);
        hideLabel(_pageStatusLabel);
        hideLabel(_pageValueLabel);
        hideLabel(_pageDetailLabel1);
        hideLabel(_pageMetaLabel);
        hideLabels(_logListEntryLabels);
        hideLabels(_logViewerLineLabels);
    }
    else
    {
        hideLabels(_infoLineLabels);

        hideLabel(_consoleLabel);
        hideLabel(_modeLabel);
        hideLabel(_usrcheatLabel);
        hideLabel(_touchLabel);
        hideLabel(_touchValueLabel);
        hideLabels(_startUpHintLabels);

        if (_page == Page::LogViewer)
        {
            _pageTitleLabel.SetPosition(AUX_TITLE_LABEL_X, _position.y + AUX_TITLE_LABEL_Y);
            _pageSummaryLabel.SetPosition(VIEWER_FILE_LABEL_X, _position.y + VIEWER_FILE_LABEL_Y);
            hideLabel(_pageStatusLabel);
            hideLabel(_pageValueLabel);
            hideLabel(_pageDetailLabel1);
            hideLabels(_logListEntryLabels);
            _pageMetaLabel.SetPosition(VIEWER_META_LABEL_X, _position.y + VIEWER_META_LABEL_Y);
            for (int i = 0; i < kVisibleLogViewerLines; i++)
                _logViewerLineLabels[i].SetPosition(PAGE_LEFT_LABEL_X, _position.y + VIEWER_LINE1_LABEL_Y + i * PAGE_LINE_SPACING);
        }
        else if (_page == Page::DebugLogs)
        {
            const bool showInitialSetupPrompt = !Environment::IsDsiMode();
            _pageTitleLabel.SetPosition(AUX_TITLE_LABEL_X, _position.y + AUX_TITLE_LABEL_Y);
            hideLabel(_pageSummaryLabel);
            _pageStatusLabel.SetPosition(PAGE_LEFT_LABEL_X, _position.y + DEBUG_STATUS_LABEL_Y);
            _pageValueLabel.SetPosition(DEBUG_VALUE_LABEL_X, _position.y + DEBUG_STATUS_LABEL_Y - 2);
            _pageDetailLabel1.SetPosition(PAGE_LEFT_LABEL_X, _position.y + DEBUG_OPTION_LABEL_Y);
            int infoY = _position.y + DEBUG_OPTION_LABEL_Y + INFO_LINE_SPACING + INFO_GAP;
            _consoleLabel.SetPosition(INFO_LEFT_LABEL_X, infoY);
            _modeLabel.SetPosition(INFO_RIGHT_LABEL_X, infoY);
            infoY += INFO_LINE_SPACING;
            _usrcheatLabel.SetPosition(INFO_LEFT_LABEL_X, infoY);
            infoY += INFO_LINE_SPACING + 2;
            _touchLabel.SetPosition(INFO_LEFT_LABEL_X, infoY);
            _touchValueLabel.SetPosition(INFO_LEFT_LABEL_X + 52, infoY - 2);
            if (showInitialSetupPrompt)
                _pageMetaLabel.SetPosition(INFO_LEFT_LABEL_X, infoY + INFO_LINE_SPACING + 2);
            else
                hideLabel(_pageMetaLabel);
            hideLabels(_logListEntryLabels);
            hideLabels(_logViewerLineLabels);
        }
        else if (_page == Page::WifiDetail)
        {
            hideLabel(_titleLabel);
            _pageTitleLabel.SetPosition(TITLE_LABEL_X, _position.y + TITLE_LABEL_Y);
            hideLabel(_pageSummaryLabel);
            hideLabel(_pageStatusLabel);
            hideLabel(_pageValueLabel);
            hideLabel(_pageDetailLabel1);
            hideLabel(_pageMetaLabel);
            hideLabels(_logListEntryLabels);
            hideLabels(_logViewerLineLabels);

            for (int i = 0; i < kVisibleInfoLines; i++)
                _infoLineLabels[i].SetPosition(INFO_LEFT_LABEL_X, _position.y + INFO_FIRST_LABEL_Y + i * INFO_LINE_SPACING);
        }
        else if (_page == Page::WifiList)
        {
            hideLabel(_titleLabel);
            _pageTitleLabel.SetPosition(TITLE_LABEL_X, _position.y + TITLE_LABEL_Y);
            hideLabel(_pageSummaryLabel);
            hideLabel(_pageStatusLabel);
            hideLabel(_pageValueLabel);
            hideLabel(_pageDetailLabel1);
            hideLabel(_pageMetaLabel);
            hideLabels(_logViewerLineLabels);

            for (int i = 0; i < kVisibleLogEntries; i++)
                _logListEntryLabels[i].SetPosition(PAGE_LEFT_LABEL_X, _position.y + WIFI_LIST_LINE1_LABEL_Y + i * PAGE_LINE_SPACING);
        }
        else
        {
            _pageTitleLabel.SetPosition(AUX_TITLE_LABEL_X, _position.y + AUX_TITLE_LABEL_Y);
            _pageSummaryLabel.SetPosition(PAGE_LEFT_LABEL_X, _position.y + LOG_FILES_SUMMARY_LABEL_Y);
            hideLabel(_pageStatusLabel);
            hideLabel(_pageValueLabel);
            hideLabel(_pageDetailLabel1);
            hideLabel(_pageMetaLabel);
            hideLabels(_logViewerLineLabels);

            for (int i = 0; i < kVisibleLogEntries; i++)
                _logListEntryLabels[i].SetPosition(PAGE_LEFT_LABEL_X, _position.y + LOG_FILES_LINE1_LABEL_Y + i * PAGE_LINE_SPACING);
        }
    }

    _lastLayoutY = _position.y;
    _lastLaidOutPage = _page;
    _lastStartUpHintVisible = showStartUpHint;
    _layoutDirty = false;
}

static const char* getBacklightLevelText(u8 level)
{
    switch (level & 3)
    {
        case 0: return "Low";
        case 1: return "Medium";
        case 2: return "High";
        case 3: return "Max";
        default: return "?";
    }
}

static const char16_t* getFirmwareColorText()
{
    static const char16_t* const colorNames[16] =
    {
        u"Greyish blue",
        u"Brown",
        u"Red",
        u"Light pink",
        u"Orange",
        u"Yellow",
        u"Lime",
        u"Light green",
        u"Dark green",
        u"Turquoise",
        u"Light blue",
        u"Blue",
        u"Dark blue",
        u"Dark purple",
        u"Light purple",
        u"Dark pink"
    };

    u8 color = PersonalData->theme;

    if (color < 16)
        return colorNames[color];

    return kUnknownText;
}

static const char16_t* getFirmwareLanguageText()
{
    switch ((u8)PersonalData->language)
    {
        case 0: return u"Japanese";
        case 1: return u"English";
        case 2: return u"Français";
        case 3: return u"Deutsch";
        case 4: return u"Italiano";
        case 5: return u"Español";  
        default: return u"Unknow";
    }
}

static int getUsrcheatSource()
{
    static int s_result = -1;
    if (s_result >= 0)
        return s_result;

    FILINFO fileInfo;
    if (f_stat("/_pico/extras/usrcheat.dat", &fileInfo) == FR_OK && !(fileInfo.fattrib & AM_DIR))
        s_result = 1;
    else if (f_stat("/_pico/usrcheat.dat", &fileInfo) == FR_OK && !(fileInfo.fattrib & AM_DIR))
        s_result = 2;
    else
        s_result = 0;
    return s_result;
}

static void copyUserNameFromFirmware(char16_t* outText, u32 outTextLength)
{
    if (!outText || outTextLength == 0)
        return;

    outText[0] = 0;

    u32 firmwareNameLen = PersonalData->nameLen;

    if (firmwareNameLen == 0 || firmwareNameLen > 10)
    {
        StringUtil::Copy(outText, kUnknownText, outTextLength);
        return;
    }

    u32 outIdx = 0;

    for (u32 i = 0; i < firmwareNameLen && outIdx + 1 < outTextLength; i++)
    {
        s16 ch = PersonalData->name[i];

        if (ch == 0)
            break;

        outText[outIdx++] = (char16_t)ch;
    }

    outText[outIdx] = 0;
}

static void copyUserMessageFromFirmware(char16_t* outText, u32 outTextLength)
{
    if (!outText || outTextLength == 0)
        return;

    outText[0] = 0;

    u32 firmwareMessageLen = PersonalData->messageLen;

    if (firmwareMessageLen > 26)
        firmwareMessageLen = 26;

    u32 outIdx = 0;

    for (u32 i = 0; i < firmwareMessageLen && outIdx + 1 < outTextLength; i++)
    {
        s16 ch = PersonalData->message[i];

        if (ch == 0)
            break;

        outText[outIdx++] = (char16_t)ch;
    }

    outText[outIdx] = 0;
}

static void buildTouchLine(char16_t* outText, u32 outTextLength, int x, int y)
{
    char buf[24];
    mini_snprintf(buf, sizeof(buf), "X: %03d   Y: %03d", x, y);
    copyAsciiToUtf16(outText, outTextLength, buf);
}

void SettingsInfoBottomSheetView::SetSelectedLogFile(int index)
{
    if (_logFileCount <= 0)
    {
        _selectedLogFile = 0;
        _logFileScroll = 0;
        RefreshLogListLabels();
        _styleDirty = true;
        return;
    }
    if (index < 0)
        index = 0;
    if (index >= _logFileCount)
        index = _logFileCount - 1;
    _selectedLogFile = index;
    if (_selectedLogFile < _logFileScroll)
        _logFileScroll = _selectedLogFile;
    else if (_selectedLogFile >= _logFileScroll + kVisibleLogEntries)
        _logFileScroll = _selectedLogFile - kVisibleLogEntries + 1;
    RefreshLogListLabels();
    _styleDirty = true;
}

void SettingsInfoBottomSheetView::SetLogViewerScroll(int scroll)
{
    const int maxScroll = std::max(0, _logViewerLineCount - kVisibleLogViewerLines);
    if (scroll < 0)
        scroll = 0;
    if (scroll > maxScroll)
        scroll = maxScroll;
    _logViewerScroll = scroll;
    RefreshLogViewerLabels();
}

void SettingsInfoBottomSheetView::ReloadLogFiles()
{
    _logFileCount = 0;
    Directory directory;
    if (directory.Open(DebugLogFile::kDirectoryPath) == FR_OK)
    {
        FILINFO fileInfo;
        while (directory.Read(&fileInfo) == FR_OK)
        {
            if (fileInfo.fname[0] == 0)
                break;
            if (fileInfo.fattrib & AM_DIR)
                continue;
            if (_logFileCount >= kMaxLogFiles)
                break;
            if (!IsLogFile(fileInfo.fname))
                continue;
            _logFiles[_logFileCount].fileName = fileInfo.fname;
            _logFiles[_logFileCount].fdate = fileInfo.fdate;
            _logFiles[_logFileCount].ftime = fileInfo.ftime;
            _logFileCount++;
        }
    }
    std::sort(_logFiles.begin(), _logFiles.begin() + _logFileCount,
        [] (const LogFileEntry& a, const LogFileEntry& b)
        {
            if (a.fdate != b.fdate)
                return a.fdate > b.fdate;
            if (a.ftime != b.ftime)
                return a.ftime > b.ftime;
            return strcmp(a.fileName.GetString(), b.fileName.GetString()) > 0;
        });
    _pageTitleLabel.SetText("Log Files");
    char summary[80];
    if (_logFileCount > 0)
        mini_snprintf(summary, sizeof(summary), "%d file(s).", _logFileCount);
    else
        summary[0] = 0;
    _pageSummaryLabel.SetText(summary);
    _pageStatusLabel.SetText("");
    _pageValueLabel.SetText("");
    _pageDetailLabel1.SetText("");
    _pageMetaLabel.SetText("");
    if (_selectedLogFile >= _logFileCount)
        _selectedLogFile = std::max(0, _logFileCount - 1);
    if (_selectedLogFile < 0)
        _selectedLogFile = 0;
    _logFileScroll = 0;
    SetSelectedLogFile(_selectedLogFile);
}

void SettingsInfoBottomSheetView::RefreshLogListLabels()
{
    if (_logFileCount <= 0)
    {
        for (int i = 0; i < kVisibleLogEntries; i++)
            _logListEntryLabels[i].SetText("");
        return;
    }
    for (int i = 0; i < kVisibleLogEntries; i++)
    {
        const int entryIndex = _logFileScroll + i;
        if (entryIndex >= _logFileCount)
        {
            _logListEntryLabels[i].SetText("");
            continue;
        }
        char line[48];
        const char* fileName = _logFiles[entryIndex].fileName.GetString();
        if (IsCurrentLogFileInUse(fileName))
        {
            mini_snprintf(line, sizeof(line), "%c %s *",
                entryIndex == _selectedLogFile ? '>' : ' ', fileName);
        }
        else
        {
            mini_snprintf(line, sizeof(line), "%c %s",
                entryIndex == _selectedLogFile ? '>' : ' ', fileName);
        }
        _logListEntryLabels[i].SetText(line);
    }
}

void SettingsInfoBottomSheetView::LoadLogViewer(const char* fileName)
{
    _openLogFileName = fileName ? fileName : "";
    _logViewerLineCount = 0;
    _logViewerScroll = 0;
    _logViewerTruncated = false;
    char filePath[96];
    mini_snprintf(filePath, sizeof(filePath), "%s/%s", DebugLogFile::kDirectoryPath, _openLogFileName.GetString());
    auto file = std::make_unique<File>();
    if (file->Open(filePath, FA_READ | FA_OPEN_EXISTING) != FR_OK)
    {
        _logViewerLines[0] = "Failed to open log file.";
        _logViewerLineCount = 1;
        RefreshLogViewerLabels();
        return;
    }
    u32 fileSize = (u32)file->GetSize();
    u32 readOffset = 0;
    if (fileSize > kMaxLogReadBytes)
    {
        readOffset = fileSize - kMaxLogReadBytes;
        _logViewerTruncated = true;
        file->Seek(readOffset);
    }
    const u32 readLength = fileSize - readOffset;
    u32 bytesRead = 0;
    auto buffer = std::make_unique<char[]>(readLength + 1);
    if (readLength > 0 && file->Read(buffer.get(), readLength, bytesRead) != FR_OK)
    {
        _logViewerLines[0] = "Failed to read log file.";
        _logViewerLineCount = 1;
        RefreshLogViewerLabels();
        return;
    }
    buffer[bytesRead] = 0;
    const char* text = buffer.get();
    if (readOffset != 0)
    {
        while (*text != 0 && *text != '\n')
            text++;
        if (*text == '\n')
            text++;
    }
    char lineBuffer[kLogViewerLineChars + 1];
    int lineLength = 0;
    bool capacityExceeded = false;
    auto pushLine = [&]()
    {
        if (_logViewerLineCount >= kMaxLogViewerLines)
        {
            capacityExceeded = true;
            return;
        }
        lineBuffer[lineLength] = 0;
        _logViewerLines[_logViewerLineCount++] = lineBuffer;
        lineLength = 0;
    };
    for (; *text != 0; ++text)
    {
        char ch = *text;
        if (ch == '\r')
            continue;
        if (ch == '\n')
        {
            pushLine();
            if (capacityExceeded)
                break;
            continue;
        }
        if ((unsigned char)ch < 32 || (unsigned char)ch > 126)
            ch = '.';
        lineBuffer[lineLength++] = ch;
        if (lineLength >= kLogViewerLineChars - 1)
        {
            pushLine();
            if (capacityExceeded)
                break;
        }
    }
    if (!capacityExceeded && (lineLength > 0 || _logViewerLineCount == 0))
        pushLine();
    if (_logViewerLineCount == 0)
    {
        _logViewerLines[0] = "(empty log)";
        _logViewerLineCount = 1;
    }
    if (capacityExceeded)
        _logViewerTruncated = true;
    SetLogViewerScroll(std::max(0, _logViewerLineCount - kVisibleLogViewerLines));
}

void SettingsInfoBottomSheetView::RefreshLogViewerLabels()
{
    _pageTitleLabel.SetText("Log Viewer");
    _pageSummaryLabel.SetText(_openLogFileName.GetString());
    _pageStatusLabel.SetText("");
    _pageValueLabel.SetText("");
    _pageDetailLabel1.SetText("");
    const int firstLine = _logViewerLineCount == 0 ? 0 : _logViewerScroll + 1;
    const int lastLine = std::min(_logViewerScroll + kVisibleLogViewerLines, _logViewerLineCount);
    char meta[96];
    mini_snprintf(meta, sizeof(meta), "Lines %d-%d / %d", firstLine, lastLine, _logViewerLineCount);
    _pageMetaLabel.SetText(meta);
    for (int i = 0; i < kVisibleLogViewerLines; i++)
    {
        const int lineIndex = _logViewerScroll + i;
        if (lineIndex < _logViewerLineCount)
            _logViewerLineLabels[i].SetText(_logViewerLines[lineIndex].GetString());
        else
            _logViewerLineLabels[i].SetText("");
    }
}

bool SettingsInfoBottomSheetView::OpenSelectedLogFile()
{
    if (_logFileCount <= 0 || _selectedLogFile < 0 || _selectedLogFile >= _logFileCount)
        return false;
    LoadLogViewer(_logFiles[_selectedLogFile].fileName.GetString());
    SetPage(Page::LogViewer);
    return true;
}

bool SettingsInfoBottomSheetView::DeleteSelectedLogFile()
{
    if (_logFileCount <= 0 || _selectedLogFile < 0 || _selectedLogFile >= _logFileCount)
        return false;

    if (IsCurrentLogFileInUse(_logFiles[_selectedLogFile].fileName.GetString()))
        return false;

    char filePath[96];
    mini_snprintf(filePath, sizeof(filePath), "%s/%s",
        DebugLogFile::kDirectoryPath, _logFiles[_selectedLogFile].fileName.GetString());

    if (f_unlink(filePath) != FR_OK)
        return false;

    ReloadLogFiles();
    return true;
}

void SettingsInfoBottomSheetView::SetPage(Page page)
{
    if (_page == Page::Information && page != Page::Information)
        FlushDeferredFirmwareWrite();

    if (_page == page)
    {
        switch (page)
        {
            case Page::Information:
                RebuildInfoPageContent();
                break;
            case Page::DebugLogs:
                UpdateDebugPageText();
                break;
            case Page::LogFiles:
                ReloadLogFiles();
                break;
            case Page::LogViewer:
                RefreshLogViewerLabels();
                break;
            case Page::WifiList:
                RefreshWifiListLabels();
                break;
            case Page::WifiDetail:
                RefreshInfoLabels();
                break;
        }
        return;
    }

    _page = page;
    switch (_page)
    {
        case Page::Information:
            RebuildInfoPageContent();
            break;
        case Page::DebugLogs:
            UpdateDebugPageText();
            break;
        case Page::LogFiles:
            ReloadLogFiles();
            break;
        case Page::LogViewer:
            RefreshLogViewerLabels();
            break;
        case Page::WifiList:
        {
            _pageTitleLabel.SetText("Wifi");
            RefreshWifiListLabels();
            break;
        }
        case Page::WifiDetail:
        {
            char title[32];
            mini_snprintf(title, sizeof(title), "Wifi Connection %d", _wifiDetailProfileIndex + 1);
            _pageTitleLabel.SetText(title);
            RefreshInfoLabels();
            break;
        }
    }

    _styleDirty = true;
    _layoutDirty = true;
}

void SettingsInfoBottomSheetView::Update()
{
    BottomSheetView::Update();

    if (_page == Page::Information)
    {
        if (_pendingDeferredFirmwareWrite)
        {
            if (_pendingDeferredFirmwareWriteFramesRemaining > 0)
                _pendingDeferredFirmwareWriteFramesRemaining--;
            if (_pendingDeferredFirmwareWriteFramesRemaining <= 0)
                FlushDeferredFirmwareWrite();
        }

        PollFirmwareFieldChanges();

        if (!Environment::IsDsiMode()
            && (SHARED_BACKLIGHT_LEVEL & 3) != _displayedBacklightLevel)
            RefreshInfoLineContent(GetBrightnessFieldIndex());

        if (_clockRefreshFramesRemaining <= 0)
        {
            RefreshClockInfoLine();
            _clockRefreshFramesRemaining = kClockRefreshIntervalFrames;
        }
        else
        {
            _clockRefreshFramesRemaining--;
        }
    }
    else if (_page == Page::WifiList || _page == Page::WifiDetail)
    {
        RefreshWifiProfilesIfChanged();
    }

    if (_styleDirty)
        RefreshVisualStyles();

    if (_layoutDirty
        || _lastLayoutY != _position.y
        || _lastLaidOutPage != _page
        || _lastStartUpHintVisible != ShouldShowStartUpHint())
    {
        RefreshLayout();
    }
}

void SettingsInfoBottomSheetView::Draw(GraphicsContext& graphicsContext)
{
    graphicsContext.SetClipArea(GetBounds());

    u32 oldPrio = graphicsContext.SetPriority(1);
    BottomSheetView::Draw(graphicsContext);

    graphicsContext.SetPriority(oldPrio);
    graphicsContext.ResetClipArea();
}

int SettingsInfoBottomSheetView::GetBirthdayFieldIndex() const
{
    return IRomBrowserController::kFirmwareBirthdayField;
}

int SettingsInfoBottomSheetView::GetBrightnessFieldIndex() const
{
    return Environment::IsDsiMode() ? -1 : 7;
}

int SettingsInfoBottomSheetView::GetTimeFieldIndex() const
{
    return Environment::IsDsiMode() ? 5 : 8;
}

int SettingsInfoBottomSheetView::GetWifiFieldIndex() const
{
    return Environment::IsDsiMode() ? 6 : 9;
}

bool SettingsInfoBottomSheetView::IsBirthdayLineSelected() const
{
    return _infoSelection == GetBirthdayFieldIndex();
}

bool SettingsInfoBottomSheetView::IsBirthdayEditing() const
{
    return _birthdayEditing;
}

bool SettingsInfoBottomSheetView::IsClockLineSelected() const
{
    return _infoSelection == GetTimeFieldIndex();
}

bool SettingsInfoBottomSheetView::IsClockEditing() const
{
    return _clockEditMode != ClockEditMode::None;
}

void SettingsInfoBottomSheetView::HandleInfoFieldAction()
{
    const int sel = _infoSelection;
    const int birthdayIdx = GetBirthdayFieldIndex();
    const int timeIdx = GetTimeFieldIndex();

    if (sel == birthdayIdx)
    {
        BeginBirthdayEdit();
        return;
    }

    if (sel == timeIdx)
    {
        BeginClockFieldEdit();
        return;
    }

    if (sel == GetWifiFieldIndex())
    {
        EnterWifiList();
        return;
    }

    FlushDeferredFirmwareWrite();

    if (sel == IRomBrowserController::kFirmwareUserNameField
        || sel == IRomBrowserController::kFirmwareMessageField
        || sel == IRomBrowserController::kFirmwareThemeField
        || sel == IRomBrowserController::kFirmwareLanguageField)
    {
        _romBrowserController->RequestFirmwareUserSettingsEdit(sel);
        return;
    }
}

bool SettingsInfoBottomSheetView::CycleInfoFieldValue(int delta)
{
    const int sel = _infoSelection;
    if (delta == 0
        || sel == GetBirthdayFieldIndex()
        || sel == GetTimeFieldIndex()
        || sel == GetWifiFieldIndex())
        return false;

    if (sel == IRomBrowserController::kFirmwareThemeField)
    {
        constexpr int kThemeCount = sizeof(kPickerDsColors) / sizeof(kPickerDsColors[0]);
        int nextTheme = (int)(u8)PersonalData->theme + delta;
        while (nextTheme < 0)
            nextTheme += kThemeCount;
        while (nextTheme >= kThemeCount)
            nextTheme -= kThemeCount;
        if ((u8)nextTheme == PersonalData->theme)
            return false;
        PersonalData->theme = (u8)nextTheme;
        RefreshInfoLineContent(IRomBrowserController::kFirmwareThemeField);
        ScheduleDeferredFirmwareWrite();
        return true;
    }

    if (sel == IRomBrowserController::kFirmwareLanguageField)
    {
        constexpr int kLanguageCount = sizeof(kPickerGridToLang) / sizeof(kPickerGridToLang[0]);
        int gridIndex = langToGrid((int)(u8)PersonalData->language) + delta;
        while (gridIndex < 0)
            gridIndex += kLanguageCount;
        while (gridIndex >= kLanguageCount)
            gridIndex -= kLanguageCount;
        if ((u8)kPickerGridToLang[gridIndex] == PersonalData->language)
            return false;
        PersonalData->language = (u8)kPickerGridToLang[gridIndex];
        RefreshInfoLineContent(IRomBrowserController::kFirmwareLanguageField);
        ScheduleDeferredFirmwareWrite();
        return true;
    }

    if (!Environment::IsDsiMode() && sel == IRomBrowserController::kFirmwareAutoModeField)
    {
        PersonalData->autoMode = PersonalData->autoMode ? 0 : 1;
        RefreshInfoLineContent(IRomBrowserController::kFirmwareAutoModeField);
        ScheduleDeferredFirmwareWrite();
        return true;
    }

    if (!Environment::IsDsiMode() && sel == IRomBrowserController::kFirmwareGbaScreenField)
    {
        PersonalData->gbaScreen = PersonalData->gbaScreen ? 0 : 1;
        RefreshInfoLineContent(IRomBrowserController::kFirmwareGbaScreenField);
        ScheduleDeferredFirmwareWrite();
        return true;
    }

    if (sel == GetBrightnessFieldIndex())
    {
        CycleBrightness(delta);
        return true;
    }

    return false;
}

void SettingsInfoBottomSheetView::CycleBrightness(int delta)
{
    int level = (int)(SHARED_BACKLIGHT_LEVEL & 3) + delta;
    if (level > 3) level = 0;
    if (level < 0) level = 3;
    SHARED_BACKLIGHT_LEVEL = (u8)level;
    SHARED_BACKLIGHT_APPLY = 1;
    RefreshInfoLineContent(GetBrightnessFieldIndex());
    _romBrowserController->MarkStateDirty();
}

bool SettingsInfoBottomSheetView::HandleInput(const InputProvider& inputProvider, FocusManager& focusManager)
{
    (void)focusManager;

    switch (_page)
    {
        case Page::Information:
        {
            const bool birthdayEditing = IsBirthdayEditing();
            const bool clockEditing = IsClockEditing();
            const bool inlineEditing = birthdayEditing || clockEditing;
            const bool birthdayLineSelected = IsBirthdayLineSelected();
            const bool clockLineSelected = IsClockLineSelected();

            if (inputProvider.Triggered(InputKey::B))
            {
                if (birthdayEditing)
                    return CancelBirthdayEdit(), true;
                if (clockEditing)
                    return CancelClockFieldEdit(), true;
                return FlushDeferredFirmwareWrite(), _romBrowserController->HideDisplayInfo(), true;
            }
            if (!inlineEditing && inputProvider.Triggered(InputKey::R))
                return SetPage(Page::DebugLogs), true;
            if (inputProvider.Triggered(InputKey::DpadUp))
            {
                if (birthdayEditing)
                    return AdjustBirthdayEditValue(1), true;
                if (clockEditing)
                    return AdjustClockEditValue(1), true;
                return SetInfoSelection(_infoSelection - 1), true;
            }
            if (inputProvider.Triggered(InputKey::DpadDown))
            {
                if (birthdayEditing)
                    return AdjustBirthdayEditValue(-1), true;
                if (clockEditing)
                    return AdjustClockEditValue(-1), true;
                return SetInfoSelection(_infoSelection + 1), true;
            }
            if (inputProvider.Triggered(InputKey::DpadLeft))
            {
                if (birthdayEditing && birthdayLineSelected)
                    return MoveBirthdayEditPart(-1), true;
                if (clockEditing && clockLineSelected)
                    return MoveClockEditPart(-1), true;
                if (birthdayLineSelected)
                    return ToggleBirthdayFocusPart(-1), true;
                if (clockLineSelected)
                    return ToggleClockFocusField(-1), true;
                if (CycleInfoFieldValue(-1))
                    return true;
            }
            if (inputProvider.Triggered(InputKey::DpadRight))
            {
                if (birthdayEditing && birthdayLineSelected)
                    return MoveBirthdayEditPart(1), true;
                if (clockEditing && clockLineSelected)
                    return MoveClockEditPart(1), true;
                if (birthdayLineSelected)
                    return ToggleBirthdayFocusPart(1), true;
                if (clockLineSelected)
                    return ToggleClockFocusField(1), true;
                if (CycleInfoFieldValue(1))
                    return true;
            }
            if (inputProvider.Triggered(InputKey::A))
            {
                if (birthdayLineSelected)
                {
                    if (birthdayEditing)
                        return CommitBirthdayEdit(), true;
                    return BeginBirthdayEdit(), true;
                }
                if (clockLineSelected)
                {
                    if (clockEditing)
                        return CommitClockFieldEdit(), true;
                    return BeginClockFieldEdit(), true;
                }
                if (_infoSelection != IRomBrowserController::kFirmwareThemeField
                    && _infoSelection != IRomBrowserController::kFirmwareLanguageField
                    && CycleInfoFieldValue(1))
                    return true;
                return HandleInfoFieldAction(), true;
            }
            return false;
        }

        case Page::DebugLogs:
        {
            const int maxDebugSelection = Environment::IsDsiMode() ? 1 : 2;
            if (inputProvider.Triggered(InputKey::B))
                return SetPage(Page::Information), true;
            if (inputProvider.Triggered(InputKey::DpadUp))
            {
                if (_debugMenuSelection > 0)
                    _debugMenuSelection--;
                UpdateDebugPageText();
                return true;
            }
            if (inputProvider.Triggered(InputKey::DpadDown))
            {
                if (_debugMenuSelection < maxDebugSelection)
                    _debugMenuSelection++;
                UpdateDebugPageText();
                return true;
            }
            if (_debugMenuSelection == 0 && inputProvider.Triggered(InputKey::DpadLeft))
            {
                _romBrowserController->SetDebugLogFileEnabled(false);
                UpdateDebugPageText();
                return true;
            }
            if (_debugMenuSelection == 0 && inputProvider.Triggered(InputKey::DpadRight))
            {
                _romBrowserController->SetDebugLogFileEnabled(true);
                UpdateDebugPageText();
                return true;
            }
            if (_debugMenuSelection == 2 && inputProvider.Triggered(InputKey::DpadLeft))
            {
                PersonalData->settingsLost = 0;
                _romBrowserController->RequestFirmwareUserSettingsEdit(
                    IRomBrowserController::kFirmwareWriteOnlyRequest);
                UpdateDebugPageText();
                return true;
            }
            if (_debugMenuSelection == 2 && inputProvider.Triggered(InputKey::DpadRight))
            {
                PersonalData->settingsLost = 1;
                _romBrowserController->RequestFirmwareUserSettingsEdit(
                    IRomBrowserController::kFirmwareWriteOnlyRequest);
                UpdateDebugPageText();
                return true;
            }
            if (inputProvider.Triggered(InputKey::A))
            {
                if (_debugMenuSelection == 0)
                {
                    _romBrowserController->SetDebugLogFileEnabled(!_romBrowserController->IsDebugLogFileEnabled());
                    UpdateDebugPageText();
                }
                else if (_debugMenuSelection == 1)
                {
                    SetPage(Page::LogFiles);
                }
                else
                {
                    PersonalData->settingsLost = PersonalData->settingsLost ? 0 : 1;
                    _romBrowserController->RequestFirmwareUserSettingsEdit(
                        IRomBrowserController::kFirmwareWriteOnlyRequest);
                    UpdateDebugPageText();
                }
                return true;
            }
            return false;
        }
        case Page::LogFiles:
            if (inputProvider.Triggered(InputKey::B))
                return SetPage(Page::DebugLogs), true;
            if (inputProvider.Triggered(InputKey::DpadUp))
                return SetSelectedLogFile(_selectedLogFile - 1), true;
            if (inputProvider.Triggered(InputKey::DpadDown))
                return SetSelectedLogFile(_selectedLogFile + 1), true;
            if (inputProvider.Triggered(InputKey::X))
            {
                DeleteSelectedLogFile();
                return true;
            }
            if (inputProvider.Triggered(InputKey::R))
                return ReloadLogFiles(), true;
            if (inputProvider.Triggered(InputKey::A) && OpenSelectedLogFile())
                return true;
            return false;
        case Page::LogViewer:
            if (inputProvider.Triggered(InputKey::B))
                return SetPage(Page::LogFiles), true;
            if (inputProvider.Triggered(InputKey::DpadUp))
                return SetLogViewerScroll(_logViewerScroll - 1), true;
            if (inputProvider.Triggered(InputKey::DpadDown))
                return SetLogViewerScroll(_logViewerScroll + 1), true;
            if (inputProvider.Triggered(InputKey::DpadLeft))
                return SetLogViewerScroll(_logViewerScroll - kVisibleLogViewerLines), true;
            if (inputProvider.Triggered(InputKey::DpadRight))
                return SetLogViewerScroll(_logViewerScroll + kVisibleLogViewerLines), true;
            return false;

        case Page::WifiList:
            if (inputProvider.Triggered(InputKey::B))
                return SetPage(Page::Information), true;
            if (inputProvider.Triggered(InputKey::DpadUp))
                return SetWifiListSelection(_wifiListSelection - 1), true;
            if (inputProvider.Triggered(InputKey::DpadDown))
                return SetWifiListSelection(_wifiListSelection + 1), true;
            if (inputProvider.Triggered(InputKey::A))
                return EnterWifiDetail(_wifiListSelection), true;
            return false;

        case Page::WifiDetail:
        {
            const bool wifiValueLineSelected = isWifiIpLineIndex(_wifiDetailSelection)
                || _wifiDetailSelection == kWifiDetailSubnetMaskLineIndex;
            const bool wifiEditing = IsWifiValueEditing();

            if (inputProvider.Triggered(InputKey::B))
            {
                if (wifiEditing)
                    return CancelWifiDetailValueEdit(), true;
                return SetPage(Page::WifiList), true;
            }
            if (inputProvider.Triggered(InputKey::DpadUp))
            {
                if (wifiEditing)
                    return AdjustWifiDetailEditValue(1), true;
                return SetWifiDetailSelection(_wifiDetailSelection - 1), true;
            }
            if (inputProvider.Triggered(InputKey::DpadDown))
            {
                if (wifiEditing)
                    return AdjustWifiDetailEditValue(-1), true;
                return SetWifiDetailSelection(_wifiDetailSelection + 1), true;
            }
            if (inputProvider.Triggered(InputKey::DpadLeft))
            {
                if (wifiEditing)
                    return MoveWifiDetailEditPart(-1), true;
                if (wifiValueLineSelected)
                    return ToggleWifiDetailFocusPart(-1), true;
                if (CycleWifiDetailFieldValue(-1))
                    return true;
            }
            if (inputProvider.Triggered(InputKey::DpadRight))
            {
                if (wifiEditing)
                    return MoveWifiDetailEditPart(1), true;
                if (wifiValueLineSelected)
                    return ToggleWifiDetailFocusPart(1), true;
                if (CycleWifiDetailFieldValue(1))
                    return true;
            }
            if (inputProvider.Triggered(InputKey::A))
            {
                if (wifiValueLineSelected)
                {
                    if (wifiEditing)
                        return CommitWifiDetailValueEdit(), true;
                    return BeginWifiDetailValueEdit(), true;
                }
                if (CycleWifiDetailFieldValue(1))
                    return true;
                return HandleWifiDetailFieldAction(), true;
            }
            return false;
        }

        default:
            return false;
    }
}

bool SettingsInfoBottomSheetView::HandleTouch(const TouchEvent& event, FocusManager& focusManager)
{
    (void)focusManager;
    if (_page != Page::DebugLogs)
        return false;
    if (event.type == TouchEventType::Down || event.type == TouchEventType::Move)
        UpdateTouchLabelText(event.position.x, event.position.y);
    return false;
}

void SettingsInfoBottomSheetView::OnDismissed()
{
    FlushDeferredFirmwareWrite();
    _romBrowserController->HideDisplayInfo();
}
