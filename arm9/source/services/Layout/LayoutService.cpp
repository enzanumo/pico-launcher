#include "common.h"
#include <memory>
#include "fat/File.h"
#include "fat/Directory.h"
#include "json/ArduinoJson.h"
#include "core/mini-printf.h"
#include "LayoutService.h"

/*
 * layoutN.bin  –  version 1
 *
 * Global Header (5 bytes):
 *   magic:       u8[4]  "LYOT"
 *   version:     u8     1
 *
 * Data Block (150 bytes total, actual used = 148 bytes)
 *
 * Field order:
 *
 *   DateTime1 (11 bytes):
 *     visible:      u8         0 = hidden, 1 = shown
 *     y:            s16        Y coordinate
 *     x:            s16        X coordinate
 *     format:       u8         0…13  
 *     separator:    u8         0…6
 *     font:         u8         0…3
 *     colorR:       u8         red component (0–255)
 *     colorG:       u8         green component (0–255)
 *     colorB:       u8         blue component (0–255)
 *
 *   DateTime2 (11 bytes) – same layout as DateTime1
 *
 *   Username (9 bytes):
 *     visible, y, x, font, colorR, colorG, colorB
 *
 *   GameTitle (9 bytes) – same as Username
 *
 *   Prefix (13 bytes):
 *     visible, y, x, font, trailingDash (0/1), colorR, colorG, colorB,
 *     gbaPrefixMode (0…1), ntrPrefixMode (0…2), twlPrefixMode (0…4)
 *
 *   TitleID (19 bytes):
 *     visible, y, x, font, trailingDash (0/1), colorR, colorG, colorB,
 *     showLabelText (0/1), labelFont (0…3),
 *     labelY (s16), labelX (s16),
 *     labelColorR, labelColorG, labelColorB
 *
 *   Region (10 bytes):
 *     visible, y, x, font, trailingDash (0/1), colorR, colorG, colorB
 *
 *   CRC (9 bytes):
 *     visible, y, x, font, colorR, colorG, colorB
 *
 *   Version (9 bytes):
 *     visible, y, x, font, colorR, colorG, colorB
 *
 *   BoxArt (5 bytes):
 *     visible, y (s16), x (s16)
 *
 *   Icon (5 bytes):
 *     visible, y (s16), x (s16)
 *
 *   ROM Row 1 (9 bytes):
 *     visible, y, x, font, colorR, colorG, colorB
 *
 *   ROM Row 2 (9 bytes) – same as ROM Row 1
 *
 *   ROM Row 3 (9 bytes) – same as ROM Row 1
 *
 *   FileName (11 bytes):
 *     visible, y, x, font, scroll (0/1), scrollSpeed (1…20),
 *     colorR, colorG, colorB
 */

#define LAYOUT_HEADER_SIZE  5u
#define LAYOUT_PACKED_DATA_SIZE 208u
#define LAYOUT_FILE_SIZE    (LAYOUT_HEADER_SIZE + LAYOUT_PACKED_DATA_SIZE)

#define LAYOUT_THEME_JSON_FILE_FMT "/_pico/themes/%s/theme.json"
#define LAYOUT_THEME_JSON_RESERVED_SIZE 4096

#define KEY_COLOR_R     "r"
#define KEY_COLOR_G     "g"
#define KEY_COLOR_B     "b"
#define KEY_POINT_X     "x"
#define KEY_POINT_Y     "y"

#define KEY_TOP_ICON                    "topIcon"
#define KEY_TOP_BANNER_TEXT_LINE_0      "topBannerTextLine0"
#define KEY_TOP_BANNER_TEXT_LINE_1      "topBannerTextLine1"
#define KEY_TOP_BANNER_TEXT_LINE_2      "topBannerTextLine2"
#define KEY_TOP_FILE_NAME_TEXT          "topFileNameText"
#define KEY_TOP_COVER                   "topCover"
#define KEY_GRID_ICON                   "gridIcon"
#define KEY_BANNER_LIST_ICON            "bannerListIcon"
#define KEY_BANNER_LIST_TEXT_LINE_0     "bannerListTextLine0"
#define KEY_BANNER_LIST_TEXT_LINE_1     "bannerListTextLine1"
#define KEY_BANNER_LIST_TEXT_LINE_2     "bannerListTextLine2"

#define KEY_ELEMENT_POSITION        "position"
#define KEY_ELEMENT_TEXT_COLOR      "textColor"
#define KEY_ELEMENT_BLEND_COLOR     "blendColor"

static u8 ClampByteValue(int value)
{
    if (value < 0)
        return 0;
    if (value > 255)
        return 255;
    return (u8)value;
}

static void ApplyJsonColor(const JsonVariantConst& json, u8& colorR, u8& colorG, u8& colorB)
{
    JsonObjectConst color = json.as<JsonObjectConst>();
    if (color.isNull())
        return;

    colorR = ClampByteValue(color[KEY_COLOR_R] | (int)colorR);
    colorG = ClampByteValue(color[KEY_COLOR_G] | (int)colorG);
    colorB = ClampByteValue(color[KEY_COLOR_B] | (int)colorB);
}

static void ApplyJsonPosition(const JsonVariantConst& json, s16& x, s16& y)
{
    JsonObjectConst position = json.as<JsonObjectConst>();
    if (position.isNull())
        return;

    x = (s16)(position[KEY_POINT_X] | (int)x);
    y = (s16)(position[KEY_POINT_Y] | (int)y);
}

static void ApplyThemeJsonTopText(const JsonVariantConst& json, LayoutElement& element)
{
    JsonObjectConst info = json.as<JsonObjectConst>();
    if (info.isNull())
        return;

    ApplyJsonPosition(info[KEY_ELEMENT_POSITION], element.x, element.y);
    ApplyJsonColor(info[KEY_ELEMENT_TEXT_COLOR], element.colorR, element.colorG, element.colorB);
    ApplyJsonColor(info[KEY_ELEMENT_BLEND_COLOR], element.blendR, element.blendG, element.blendB);
}

static void ApplyThemeJsonFileName(const JsonVariantConst& json, LayoutFilename& element)
{
    JsonObjectConst info = json.as<JsonObjectConst>();
    if (info.isNull())
        return;

    ApplyJsonPosition(info[KEY_ELEMENT_POSITION], element.x, element.y);
    ApplyJsonColor(info[KEY_ELEMENT_TEXT_COLOR], element.colorR, element.colorG, element.colorB);
    ApplyJsonColor(info[KEY_ELEMENT_BLEND_COLOR], element.blendR, element.blendG, element.blendB);
}

static void ApplyThemeJsonTopIcon(const JsonVariantConst& json, LayoutElementNoFont& element,
    u8& blendR, u8& blendG, u8& blendB)
{
    JsonObjectConst info = json.as<JsonObjectConst>();
    if (info.isNull())
        return;

    ApplyJsonPosition(info[KEY_ELEMENT_POSITION], element.x, element.y);
    ApplyJsonColor(info[KEY_ELEMENT_BLEND_COLOR], blendR, blendG, blendB);
}

static void ApplyThemeJsonTopCover(const JsonVariantConst& json, LayoutElementNoFont& element)
{
    JsonObjectConst info = json.as<JsonObjectConst>();
    if (info.isNull())
        return;

    ApplyJsonPosition(info[KEY_ELEMENT_POSITION], element.x, element.y);
}

static void ApplyThemeJsonBottomIcon(const JsonVariantConst& json, u8& blendR, u8& blendG, u8& blendB)
{
    JsonObjectConst info = json.as<JsonObjectConst>();
    if (info.isNull())
        return;

    ApplyJsonColor(info[KEY_ELEMENT_BLEND_COLOR], blendR, blendG, blendB);
}

static void ApplyThemeJsonBottomText(const JsonVariantConst& json, u8& colorR, u8& colorG, u8& colorB)
{
    JsonObjectConst info = json.as<JsonObjectConst>();
    if (info.isNull())
        return;

    ApplyJsonColor(info[KEY_ELEMENT_TEXT_COLOR], colorR, colorG, colorB);
}

static void ApplyThemeJsonLayout(const JsonDocument& json, LayoutData& data)
{
    ApplyThemeJsonTopCover(json[KEY_TOP_COVER], data.boxArt);

    ApplyThemeJsonTopIcon(json[KEY_TOP_ICON], data.icon,
        data.themeVisuals.topIconBlendR, data.themeVisuals.topIconBlendG, data.themeVisuals.topIconBlendB);

    ApplyThemeJsonTopText(json[KEY_TOP_BANNER_TEXT_LINE_0], data.romNameRow1);
    ApplyThemeJsonTopText(json[KEY_TOP_BANNER_TEXT_LINE_1], data.romNameRow2);
    ApplyThemeJsonTopText(json[KEY_TOP_BANNER_TEXT_LINE_2], data.romNameRow3);
    ApplyThemeJsonFileName(json[KEY_TOP_FILE_NAME_TEXT], data.fileName);

    ApplyThemeJsonBottomIcon(json[KEY_GRID_ICON],
        data.themeVisuals.gridIconBlendR, data.themeVisuals.gridIconBlendG, data.themeVisuals.gridIconBlendB);
    ApplyThemeJsonBottomIcon(json[KEY_BANNER_LIST_ICON],
        data.themeVisuals.bannerListIconBlendR, data.themeVisuals.bannerListIconBlendG, data.themeVisuals.bannerListIconBlendB);

    ApplyThemeJsonBottomText(json[KEY_BANNER_LIST_TEXT_LINE_0],
        data.themeVisuals.bannerListTextLine0ColorR,
        data.themeVisuals.bannerListTextLine0ColorG,
        data.themeVisuals.bannerListTextLine0ColorB);
    ApplyThemeJsonBottomText(json[KEY_BANNER_LIST_TEXT_LINE_1],
        data.themeVisuals.bannerListTextLine1ColorR,
        data.themeVisuals.bannerListTextLine1ColorG,
        data.themeVisuals.bannerListTextLine1ColorB);
    ApplyThemeJsonBottomText(json[KEY_BANNER_LIST_TEXT_LINE_2],
        data.themeVisuals.bannerListTextLine2ColorR,
        data.themeVisuals.bannerListTextLine2ColorG,
        data.themeVisuals.bannerListTextLine2ColorB);
}

static bool ReadJsonThemeFile(const char* themeName, DynamicJsonDocument& json)
{
    char path[128];
    mini_snprintf(path, sizeof(path), LAYOUT_THEME_JSON_FILE_FMT, themeName);

    const auto file = std::make_unique<File>();
    if (file->Open(path, FA_READ | FA_OPEN_EXISTING) != FR_OK)
        return false;

    u32 fileSize = file->GetSize();
    if (fileSize == 0)
        return false;

    std::unique_ptr<u8[]> fileData(new(cache_align) u8[fileSize]);
    u32 bytesRead = 0;
    if (file->Read(fileData.get(), fileSize, bytesRead) != FR_OK || bytesRead != fileSize)
        return false;

    return deserializeJson(json, fileData.get(), fileSize) == DeserializationError::Ok;
}

static void WriteJsonColor(JsonObject object, const char* key, u8 colorR, u8 colorG, u8 colorB)
{
    JsonObject color = object[key].to<JsonObject>();
    color[KEY_COLOR_R] = colorR;
    color[KEY_COLOR_G] = colorG;
    color[KEY_COLOR_B] = colorB;
}

static void WriteJsonPosition(JsonObject object, const char* key, s16 x, s16 y)
{
    JsonObject position = object[key].to<JsonObject>();
    position[KEY_POINT_X] = x;
    position[KEY_POINT_Y] = y;
}

static void PackLayoutData(const LayoutData& d, u8* buf)
{
    u32 i = 0;

    auto writeU8 = [&](u8 value) { buf[i++] = value; };
    auto writeS16 = [&](s16 value) {
        buf[i++] = (u8)(value & 0xFF);
        buf[i++] = (u8)((value >> 8) & 0xFF);
    };

    auto writeElement = [&](const LayoutElement& element) {
        writeU8(element.visible);
        writeS16(element.x);
        writeS16(element.y);
        writeU8(element.font);
        writeU8(element.colorR);
        writeU8(element.colorG);
        writeU8(element.colorB);
        writeU8(element.blendR);
        writeU8(element.blendG);
        writeU8(element.blendB);
    };

    auto writeDateTime = [&](const LayoutDateTime& dateTime) {
        writeU8(dateTime.visible);
        writeS16(dateTime.x);
        writeS16(dateTime.y);
        writeU8(dateTime.format);
        writeU8(dateTime.separator);
        writeU8(dateTime.font);
        writeU8(dateTime.colorR);
        writeU8(dateTime.colorG);
        writeU8(dateTime.colorB);
        writeU8(dateTime.blendR);
        writeU8(dateTime.blendG);
        writeU8(dateTime.blendB);
    };

    auto writeNoFont = [&](const LayoutElementNoFont& element) {
        writeU8(element.visible);
        writeS16(element.x);
        writeS16(element.y);
    };

    writeDateTime(d.dateTime1);
    writeDateTime(d.dateTime2);
    writeElement(d.username);
    writeElement(d.gameTitle);

    writeU8(d.prefix.visible);
    writeS16(d.prefix.x);
    writeS16(d.prefix.y);
    writeU8(d.prefix.font);
    writeU8(d.prefix.trailingDash);
    writeU8(d.prefix.colorR);
    writeU8(d.prefix.colorG);
    writeU8(d.prefix.colorB);
    writeU8(d.prefix.blendR);
    writeU8(d.prefix.blendG);
    writeU8(d.prefix.blendB);
    writeU8(d.prefix.gbaPrefixMode);
    writeU8(d.prefix.ntrPrefixMode);
    writeU8(d.prefix.twlPrefixMode);

    writeU8(d.TitleID.visible);
    writeS16(d.TitleID.x);
    writeS16(d.TitleID.y);
    writeU8(d.TitleID.font);
    writeU8(d.TitleID.trailingDash);
    writeU8(d.TitleID.colorR);
    writeU8(d.TitleID.colorG);
    writeU8(d.TitleID.colorB);
    writeU8(d.TitleID.blendR);
    writeU8(d.TitleID.blendG);
    writeU8(d.TitleID.blendB);
    writeU8(d.TitleID.showLabelText);
    writeU8(d.TitleID.labelFont);
    writeS16(d.TitleID.labelX);
    writeS16(d.TitleID.labelY);
    writeU8(d.TitleID.labelColorR);
    writeU8(d.TitleID.labelColorG);
    writeU8(d.TitleID.labelColorB);
    writeU8(d.TitleID.labelBlendR);
    writeU8(d.TitleID.labelBlendG);
    writeU8(d.TitleID.labelBlendB);

    writeU8(d.region.visible);
    writeS16(d.region.x);
    writeS16(d.region.y);
    writeU8(d.region.font);
    writeU8(d.region.trailingDash);
    writeU8(d.region.colorR);
    writeU8(d.region.colorG);
    writeU8(d.region.colorB);
    writeU8(d.region.blendR);
    writeU8(d.region.blendG);
    writeU8(d.region.blendB);

    writeElement(d.crc);
    writeElement(d.version);
    writeNoFont(d.boxArt);
    writeNoFont(d.icon);
    writeElement(d.romNameRow1);
    writeElement(d.romNameRow2);
    writeElement(d.romNameRow3);

    writeU8(d.fileName.visible);
    writeS16(d.fileName.x);
    writeS16(d.fileName.y);
    writeU8(d.fileName.font);
    writeU8(d.fileName.scroll);
    writeU8(d.fileName.scrollSpeed);
    writeU8(d.fileName.colorR);
    writeU8(d.fileName.colorG);
    writeU8(d.fileName.colorB);
    writeU8(d.fileName.blendR);
    writeU8(d.fileName.blendG);
    writeU8(d.fileName.blendB);

    writeU8(d.themeVisuals.topIconBlendR);
    writeU8(d.themeVisuals.topIconBlendG);
    writeU8(d.themeVisuals.topIconBlendB);
    writeU8(d.themeVisuals.gridIconBlendR);
    writeU8(d.themeVisuals.gridIconBlendG);
    writeU8(d.themeVisuals.gridIconBlendB);
    writeU8(d.themeVisuals.bannerListIconBlendR);
    writeU8(d.themeVisuals.bannerListIconBlendG);
    writeU8(d.themeVisuals.bannerListIconBlendB);
    writeU8(d.themeVisuals.bannerListTextLine0ColorR);
    writeU8(d.themeVisuals.bannerListTextLine0ColorG);
    writeU8(d.themeVisuals.bannerListTextLine0ColorB);
    writeU8(d.themeVisuals.bannerListTextLine1ColorR);
    writeU8(d.themeVisuals.bannerListTextLine1ColorG);
    writeU8(d.themeVisuals.bannerListTextLine1ColorB);
    writeU8(d.themeVisuals.bannerListTextLine2ColorR);
    writeU8(d.themeVisuals.bannerListTextLine2ColorG);
    writeU8(d.themeVisuals.bannerListTextLine2ColorB);
}

static void UnpackLayoutData(const u8* buf, LayoutData& d)
{
    u32 i = 0;

    auto readU8 = [&]() -> u8 { return buf[i++]; };
    auto readS16 = [&]() -> s16 {
        u8 lo = buf[i++];
        u8 hi = buf[i++];
        return (s16)(lo | (hi << 8));
    };

    auto readElement = [&](LayoutElement& element) {
        element.visible = readU8();
        element.x = readS16();
        element.y = readS16();
        element.font = readU8();
        element.colorR = readU8();
        element.colorG = readU8();
        element.colorB = readU8();
        element.blendR = readU8();
        element.blendG = readU8();
        element.blendB = readU8();
    };

    auto readDateTime = [&](LayoutDateTime& dateTime) {
        dateTime.visible = readU8();
        dateTime.x = readS16();
        dateTime.y = readS16();
        dateTime.format = readU8();
        dateTime.separator = readU8();
        dateTime.font = readU8();
        dateTime.colorR = readU8();
        dateTime.colorG = readU8();
        dateTime.colorB = readU8();
        dateTime.blendR = readU8();
        dateTime.blendG = readU8();
        dateTime.blendB = readU8();
    };

    auto readNoFont = [&](LayoutElementNoFont& element) {
        element.visible = readU8();
        element.x = readS16();
        element.y = readS16();
    };

    readDateTime(d.dateTime1);
    readDateTime(d.dateTime2);
    readElement(d.username);
    readElement(d.gameTitle);

    d.prefix.visible = readU8();
    d.prefix.x = readS16();
    d.prefix.y = readS16();
    d.prefix.font = readU8();
    d.prefix.trailingDash = readU8();
    d.prefix.colorR = readU8();
    d.prefix.colorG = readU8();
    d.prefix.colorB = readU8();
    d.prefix.blendR = readU8();
    d.prefix.blendG = readU8();
    d.prefix.blendB = readU8();
    d.prefix.gbaPrefixMode = readU8();
    d.prefix.ntrPrefixMode = readU8();
    d.prefix.twlPrefixMode = readU8();

    d.TitleID.visible = readU8();
    d.TitleID.x = readS16();
    d.TitleID.y = readS16();
    d.TitleID.font = readU8();
    d.TitleID.trailingDash = readU8();
    d.TitleID.colorR = readU8();
    d.TitleID.colorG = readU8();
    d.TitleID.colorB = readU8();
    d.TitleID.blendR = readU8();
    d.TitleID.blendG = readU8();
    d.TitleID.blendB = readU8();
    d.TitleID.showLabelText = readU8();
    d.TitleID.labelFont = readU8();
    d.TitleID.labelX = readS16();
    d.TitleID.labelY = readS16();
    d.TitleID.labelColorR = readU8();
    d.TitleID.labelColorG = readU8();
    d.TitleID.labelColorB = readU8();
    d.TitleID.labelBlendR = readU8();
    d.TitleID.labelBlendG = readU8();
    d.TitleID.labelBlendB = readU8();

    d.region.visible = readU8();
    d.region.x = readS16();
    d.region.y = readS16();
    d.region.font = readU8();
    d.region.trailingDash = readU8();
    d.region.colorR = readU8();
    d.region.colorG = readU8();
    d.region.colorB = readU8();
    d.region.blendR = readU8();
    d.region.blendG = readU8();
    d.region.blendB = readU8();

    readElement(d.crc);
    readElement(d.version);
    readNoFont(d.boxArt);
    readNoFont(d.icon);
    readElement(d.romNameRow1);
    readElement(d.romNameRow2);
    readElement(d.romNameRow3);

    d.fileName.visible = readU8();
    d.fileName.x = readS16();
    d.fileName.y = readS16();
    d.fileName.font = readU8();
    d.fileName.scroll = readU8();
    d.fileName.scrollSpeed = readU8();
    d.fileName.colorR = readU8();
    d.fileName.colorG = readU8();
    d.fileName.colorB = readU8();
    d.fileName.blendR = readU8();
    d.fileName.blendG = readU8();
    d.fileName.blendB = readU8();

    d.themeVisuals.topIconBlendR = readU8();
    d.themeVisuals.topIconBlendG = readU8();
    d.themeVisuals.topIconBlendB = readU8();
    d.themeVisuals.gridIconBlendR = readU8();
    d.themeVisuals.gridIconBlendG = readU8();
    d.themeVisuals.gridIconBlendB = readU8();
    d.themeVisuals.bannerListIconBlendR = readU8();
    d.themeVisuals.bannerListIconBlendG = readU8();
    d.themeVisuals.bannerListIconBlendB = readU8();
    d.themeVisuals.bannerListTextLine0ColorR = readU8();
    d.themeVisuals.bannerListTextLine0ColorG = readU8();
    d.themeVisuals.bannerListTextLine0ColorB = readU8();
    d.themeVisuals.bannerListTextLine1ColorR = readU8();
    d.themeVisuals.bannerListTextLine1ColorG = readU8();
    d.themeVisuals.bannerListTextLine1ColorB = readU8();
    d.themeVisuals.bannerListTextLine2ColorR = readU8();
    d.themeVisuals.bannerListTextLine2ColorG = readU8();
    d.themeVisuals.bannerListTextLine2ColorB = readU8();

    d.dateTime1.visible = d.dateTime1.visible ? 1u : 0u;
    d.dateTime2.visible = d.dateTime2.visible ? 1u : 0u;
    d.username.visible = d.username.visible ? 1u : 0u;
    d.gameTitle.visible = d.gameTitle.visible ? 1u : 0u;
    d.prefix.visible = d.prefix.visible ? 1u : 0u;
    d.TitleID.visible = d.TitleID.visible ? 1u : 0u;
    d.region.visible = d.region.visible ? 1u : 0u;
    d.crc.visible = d.crc.visible ? 1u : 0u;
    d.version.visible = d.version.visible ? 1u : 0u;
    d.boxArt.visible = d.boxArt.visible ? 1u : 0u;
    d.icon.visible = d.icon.visible ? 1u : 0u;
    d.romNameRow1.visible = d.romNameRow1.visible ? 1u : 0u;
    d.romNameRow2.visible = d.romNameRow2.visible ? 1u : 0u;
    d.romNameRow3.visible = d.romNameRow3.visible ? 1u : 0u;
    d.fileName.visible = d.fileName.visible ? 1u : 0u;
    d.dateTime1.format %= LAYOUT_FORMAT_COUNT;
    d.dateTime1.separator %= LAYOUT_SEP_COUNT;
    d.dateTime1.font %= LAYOUT_FONT_COUNT;
    d.dateTime2.format %= LAYOUT_FORMAT_COUNT;
    d.dateTime2.separator %= LAYOUT_SEP_COUNT;
    d.dateTime2.font %= LAYOUT_FONT_COUNT;
    d.username.font %= LAYOUT_FONT_COUNT;
    d.gameTitle.font %= LAYOUT_FONT_COUNT;
    d.prefix.font %= LAYOUT_FONT_COUNT;
    d.prefix.trailingDash = d.prefix.trailingDash ? 1u : 0u;
    d.prefix.gbaPrefixMode %= LAYOUT_PREFIX_GBA_COUNT;
    d.prefix.ntrPrefixMode %= LAYOUT_PREFIX_NTR_COUNT;
    d.prefix.twlPrefixMode %= LAYOUT_PREFIX_TWL_COUNT;
    d.TitleID.font %= LAYOUT_FONT_COUNT;
    d.TitleID.trailingDash = d.TitleID.trailingDash ? 1u : 0u;
    d.TitleID.showLabelText = d.TitleID.showLabelText ? 1u : 0u;
    d.TitleID.labelFont %= LAYOUT_FONT_COUNT;
    if (d.TitleID.labelX < -30) d.TitleID.labelX = -30;
    if (d.TitleID.labelX > 260) d.TitleID.labelX = 260;
    if (d.TitleID.labelY < -20) d.TitleID.labelY = -20;
    if (d.TitleID.labelY > 200) d.TitleID.labelY = 200;
    d.region.font %= LAYOUT_FONT_COUNT;
    d.region.trailingDash = d.region.trailingDash ? 1u : 0u;
    d.crc.font %= LAYOUT_FONT_COUNT;
    d.version.font %= LAYOUT_FONT_COUNT;
    d.romNameRow1.font %= LAYOUT_FONT_COUNT;
    d.romNameRow2.font %= LAYOUT_FONT_COUNT;
    d.romNameRow3.font %= LAYOUT_FONT_COUNT;
    d.fileName.font %= LAYOUT_FONT_COUNT;
    d.fileName.scroll = d.fileName.scroll ? 1u : 0u;
    if (d.fileName.scrollSpeed < 1) d.fileName.scrollSpeed = 1;
    if (d.fileName.scrollSpeed > 20) d.fileName.scrollSpeed = 20;
}

void LayoutService::EnsureDirectory()
{
    Directory dir;
    if (dir.Open(LAYOUT_DIR_PATH) != FR_OK)
    {
        f_mkdir(LAYOUT_DIR_PATH);
    }
}

void LayoutService::ScanSlots()
{
    _slotCount = 0;
    for (u32 slot = 1; slot <= LAYOUT_MAX_SLOTS; slot++)
    {
        char path[64];
        mini_snprintf(path, sizeof(path), LAYOUT_FILE_PATH_FMT, slot);
        FILINFO fi;
        if (f_stat(path, &fi) == FR_OK && (fi.fattrib & AM_DIR) == 0)
        {
            _slotCount = slot;
        }
    }
    if (_slotCount == 0)
        _slotCount = 1;
}

bool LayoutService::LoadSlot(u32 slot)
{
    char path[64];
    mini_snprintf(path, sizeof(path), LAYOUT_FILE_PATH_FMT, slot);

    const auto file = std::make_unique<File>();
    if (file->Open(path, FA_READ | FA_OPEN_EXISTING) != FR_OK)
        return false;

    u32 fileSize = file->GetSize();
    if (fileSize != LAYOUT_FILE_SIZE)
        return false;

    u8 buf[LAYOUT_FILE_SIZE] = { 0 };
    u32 bytesRead = 0;
    if (file->Read(buf, LAYOUT_FILE_SIZE, bytesRead) != FR_OK
        || bytesRead != LAYOUT_FILE_SIZE)
        return false;

    if (buf[0] != 'L' || buf[1] != 'Y' || buf[2] != 'O' || buf[3] != 'T')
        return false;

    if (buf[4] != LAYOUT_FILE_VERSION)
        return false;

    _currentLayout = LayoutData_Default();
    UnpackLayoutData(buf + LAYOUT_HEADER_SIZE, _currentLayout);
    _activeLayoutSource = ActiveLayoutSource::Slot;
    return true;
}

bool LayoutService::SaveSlot(u32 slot, const LayoutData& data)
{
    EnsureDirectory();

    char path[64];
    mini_snprintf(path, sizeof(path), LAYOUT_FILE_PATH_FMT, slot);

    u8 buf[LAYOUT_FILE_SIZE] = { 0 };
    buf[0] = 'L'; buf[1] = 'Y'; buf[2] = 'O'; buf[3] = 'T';
    buf[4] = LAYOUT_FILE_VERSION;
    PackLayoutData(data, buf + LAYOUT_HEADER_SIZE);

    const auto file = std::make_unique<File>();
    if (file->Open(path, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
    {
        return false;
    }

    u32 bytesWritten = 0;
    if (file->Write(buf, LAYOUT_FILE_SIZE, bytesWritten) != FR_OK
        || bytesWritten != LAYOUT_FILE_SIZE)
    {
        return false;
    }

    return true;
}

void LayoutService::Initialize(u32 slotIndex)
{
    EnsureDirectory();
    ScanSlots();

    // create a default layout1.bin
    {
        char path[64];
        mini_snprintf(path, sizeof(path), LAYOUT_FILE_PATH_FMT, 1u);
        FILINFO fi;
        if (f_stat(path, &fi) != FR_OK)
        {
            LayoutData def = LayoutData_Default();
            SaveSlot(1, def);
            _slotCount = 1;
        }
    }

    // Determine which slot to load
    _currentSlot = (slotIndex >= 1 && slotIndex <= _slotCount) ? slotIndex : 1;

    if (!LoadSlot(_currentSlot))
    {
        _currentLayout = LayoutData_Default();
        SaveSlot(_currentSlot, _currentLayout);
        _activeLayoutSource = ActiveLayoutSource::Slot;
    }
}

void LayoutService::SetCurrentSlot(u32 slot)
{
    if (slot < 1) slot = 1;
    if (slot > LAYOUT_MAX_SLOTS) slot = LAYOUT_MAX_SLOTS;
    _currentSlot = slot;
    _activeLayoutSource = ActiveLayoutSource::Slot;

    if (!LoadSlot(_currentSlot))
    {
        _currentLayout = LayoutData_Default();
        SaveSlot(_currentSlot, _currentLayout);
    }

    ScanSlots();
}

bool LayoutService::SaveCurrentSlot()
{
    bool ok = SaveSlot(_currentSlot, _currentLayout);
    if (ok)
    {
        if (_currentSlot > _slotCount)
            _slotCount = _currentSlot;
    }
    return ok;
}

void LayoutService::ResetCurrentSlot()
{
    _currentLayout = LayoutData_Default();
}

void LayoutService::ReloadCurrentSlot()
{
    if (!LoadSlot(_currentSlot))
    {
        _currentLayout = LayoutData_Default();
        _activeLayoutSource = ActiveLayoutSource::Slot;
    }
}

bool LayoutService::ThemeLayoutFileExists(const char* themeName) const
{
    if (!themeName || themeName[0] == '\0')
        return false;

    char path[128];
    mini_snprintf(path, sizeof(path), LAYOUT_THEME_FILE_FMT, themeName);

    FILINFO fileInfo;
    return f_stat(path, &fileInfo) == FR_OK && (fileInfo.fattrib & AM_DIR) == 0;
}

bool LayoutService::BuildThemeDefaults(const char* themeName, LayoutData& outLayout) const
{
    if (!themeName || themeName[0] == '\0')
    {
        LOG_DEBUG("BuildThemeDefaults: no theme name provided\n");
        return false;
    }

    outLayout = LayoutData_Default();

    DynamicJsonDocument json(LAYOUT_THEME_JSON_RESERVED_SIZE);
    if (ReadJsonThemeFile(themeName, json))
    {
        ApplyThemeJsonLayout(json, outLayout);
        LOG_DEBUG("BuildThemeDefaults: loaded theme.json defaults for '%s'\n", themeName);
    }
    else
    {
        LOG_DEBUG("BuildThemeDefaults: using built-in defaults for '%s'\n", themeName);
    }

    return true;
}

bool LayoutService::LoadThemeDefaults(const char* themeName)
{
    if (!BuildThemeDefaults(themeName, _currentLayout))
        return false;

    _activeLayoutSource = ActiveLayoutSource::ThemeJson;
    return true;
}

bool LayoutService::LoadThemeLayout(const char* themeName)
{
    if (!themeName || themeName[0] == '\0')
    {
        LOG_DEBUG("LoadThemeLayout: no theme name provided, skipping\n");
        return false;
    }

    char path[128];
    mini_snprintf(path, sizeof(path), LAYOUT_THEME_FILE_FMT, themeName);

    const auto file = std::make_unique<File>();
    if (file->Open(path, FA_READ | FA_OPEN_EXISTING) != FR_OK)
    {
        LOG_DEBUG("LoadThemeLayout: '%s' not found\n", path);
        return false;
    }

    u32 fileSize = file->GetSize();
    if (fileSize != LAYOUT_FILE_SIZE)
    {
        LOG_DEBUG("LoadThemeLayout: '%s' has invalid size (%u bytes)\n", path, fileSize);
        return false;
    }

    u8 buf[LAYOUT_FILE_SIZE] = { 0 };
    u32 bytesRead = 0;
    if (file->Read(buf, LAYOUT_FILE_SIZE, bytesRead) != FR_OK
        || bytesRead != LAYOUT_FILE_SIZE)
    {
        LOG_DEBUG("LoadThemeLayout: read error for '%s'\n", path);
        return false;
    }

    if (buf[0] != 'L' || buf[1] != 'Y' || buf[2] != 'O' || buf[3] != 'T')
    {
        LOG_DEBUG("LoadThemeLayout: invalid magic in '%s'\n", path);
        return false;
    }

    if (buf[4] != LAYOUT_FILE_VERSION)
    {
        LOG_DEBUG("LoadThemeLayout: unsupported version %u in '%s'\n", buf[4], path);
        return false;
    }

    _currentLayout = LayoutData_Default();
    UnpackLayoutData(buf + LAYOUT_HEADER_SIZE, _currentLayout);
    _activeLayoutSource = ActiveLayoutSource::ThemeBin;
    LOG_DEBUG("LoadThemeLayout: loaded theme layout from '%s'\n", path);
    return true;
}

bool LayoutService::SaveThemeLayout(const char* themeName)
{
    if (!themeName || themeName[0] == '\0')
    {
        LOG_DEBUG("SaveThemeLayout: no theme name provided\n");
        return false;
    }

    char path[128];
    mini_snprintf(path, sizeof(path), LAYOUT_THEME_FILE_FMT, themeName);

    u8 buf[LAYOUT_FILE_SIZE] = { 0 };
    buf[0] = 'L'; buf[1] = 'Y'; buf[2] = 'O'; buf[3] = 'T';
    buf[4] = LAYOUT_FILE_VERSION;
    PackLayoutData(_currentLayout, buf + LAYOUT_HEADER_SIZE);

    const auto file = std::make_unique<File>();
    if (file->Open(path, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
    {
        LOG_DEBUG("SaveThemeLayout: failed to open '%s' for writing\n", path);
        return false;
    }

    u32 bytesWritten = 0;
    if (file->Write(buf, LAYOUT_FILE_SIZE, bytesWritten) != FR_OK
        || bytesWritten != LAYOUT_FILE_SIZE)
    {
        LOG_DEBUG("SaveThemeLayout: write error for '%s' (wrote %u/%u)\n", path, bytesWritten, LAYOUT_FILE_SIZE);
        return false;
    }

    _activeLayoutSource = ActiveLayoutSource::ThemeBin;
    LOG_DEBUG("SaveThemeLayout: saved theme layout to '%s'\n", path);
    return true;
}

bool LayoutService::SaveThemeJsonLayout(const char* themeName) const
{
    if (!themeName || themeName[0] == '\0')
    {
        LOG_DEBUG("SaveThemeJsonLayout: no theme name provided\n");
        return false;
    }

    char path[128];
    mini_snprintf(path, sizeof(path), LAYOUT_THEME_JSON_FILE_FMT, themeName);

    DynamicJsonDocument json(LAYOUT_THEME_JSON_RESERVED_SIZE);
    FILINFO fileInfo;
    const bool jsonExists = f_stat(path, &fileInfo) == FR_OK && (fileInfo.fattrib & AM_DIR) == 0;
    if (jsonExists && !ReadJsonThemeFile(themeName, json))
    {
        LOG_DEBUG("SaveThemeJsonLayout: failed to parse theme.json for '%s', rebuilding json-backed values\n", themeName);
        json.to<JsonObject>();
    }
    else if (!jsonExists)
    {
        json.to<JsonObject>();
    }

    const LayoutData& d = _currentLayout;

    auto writeTopText = [&](const char* key, const LayoutElement& element)
    {
        JsonObject info = json[key].to<JsonObject>();
        WriteJsonPosition(info, KEY_ELEMENT_POSITION, element.x, element.y);
        WriteJsonColor(info, KEY_ELEMENT_TEXT_COLOR, element.colorR, element.colorG, element.colorB);
        WriteJsonColor(info, KEY_ELEMENT_BLEND_COLOR, element.blendR, element.blendG, element.blendB);
    };

    JsonObject topCover = json[KEY_TOP_COVER].to<JsonObject>();
    WriteJsonPosition(topCover, KEY_ELEMENT_POSITION, d.boxArt.x, d.boxArt.y);

    JsonObject topIcon = json[KEY_TOP_ICON].to<JsonObject>();
    WriteJsonPosition(topIcon, KEY_ELEMENT_POSITION, d.icon.x, d.icon.y);
    WriteJsonColor(topIcon, KEY_ELEMENT_BLEND_COLOR,
        d.themeVisuals.topIconBlendR, d.themeVisuals.topIconBlendG, d.themeVisuals.topIconBlendB);

    writeTopText(KEY_TOP_BANNER_TEXT_LINE_0, d.romNameRow1);
    writeTopText(KEY_TOP_BANNER_TEXT_LINE_1, d.romNameRow2);
    writeTopText(KEY_TOP_BANNER_TEXT_LINE_2, d.romNameRow3);

    JsonObject topFileName = json[KEY_TOP_FILE_NAME_TEXT].to<JsonObject>();
    WriteJsonPosition(topFileName, KEY_ELEMENT_POSITION, d.fileName.x, d.fileName.y);
    WriteJsonColor(topFileName, KEY_ELEMENT_TEXT_COLOR, d.fileName.colorR, d.fileName.colorG, d.fileName.colorB);
    WriteJsonColor(topFileName, KEY_ELEMENT_BLEND_COLOR, d.fileName.blendR, d.fileName.blendG, d.fileName.blendB);

    JsonObject gridIcon = json[KEY_GRID_ICON].to<JsonObject>();
    WriteJsonColor(gridIcon, KEY_ELEMENT_BLEND_COLOR,
        d.themeVisuals.gridIconBlendR, d.themeVisuals.gridIconBlendG, d.themeVisuals.gridIconBlendB);

    JsonObject bannerListIcon = json[KEY_BANNER_LIST_ICON].to<JsonObject>();
    WriteJsonColor(bannerListIcon, KEY_ELEMENT_BLEND_COLOR,
        d.themeVisuals.bannerListIconBlendR, d.themeVisuals.bannerListIconBlendG, d.themeVisuals.bannerListIconBlendB);

    JsonObject bannerListText0 = json[KEY_BANNER_LIST_TEXT_LINE_0].to<JsonObject>();
    WriteJsonColor(bannerListText0, KEY_ELEMENT_TEXT_COLOR,
        d.themeVisuals.bannerListTextLine0ColorR,
        d.themeVisuals.bannerListTextLine0ColorG,
        d.themeVisuals.bannerListTextLine0ColorB);

    JsonObject bannerListText1 = json[KEY_BANNER_LIST_TEXT_LINE_1].to<JsonObject>();
    WriteJsonColor(bannerListText1, KEY_ELEMENT_TEXT_COLOR,
        d.themeVisuals.bannerListTextLine1ColorR,
        d.themeVisuals.bannerListTextLine1ColorG,
        d.themeVisuals.bannerListTextLine1ColorB);

    JsonObject bannerListText2 = json[KEY_BANNER_LIST_TEXT_LINE_2].to<JsonObject>();
    WriteJsonColor(bannerListText2, KEY_ELEMENT_TEXT_COLOR,
        d.themeVisuals.bannerListTextLine2ColorR,
        d.themeVisuals.bannerListTextLine2ColorG,
        d.themeVisuals.bannerListTextLine2ColorB);

    u32 outputSize = measureJsonPretty(json);
    if (outputSize == 0)
        return false;

    std::unique_ptr<u8[]> output(new(cache_align) u8[outputSize]);
    serializeJsonPretty(json, output.get(), outputSize);

    const auto file = std::make_unique<File>();
    if (file->Open(path, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
    {
        LOG_DEBUG("SaveThemeJsonLayout: failed to open '%s' for writing\n", path);
        return false;
    }

    u32 bytesWritten = 0;
    if (file->Write(output.get(), outputSize, bytesWritten) != FR_OK || bytesWritten != outputSize)
    {
        LOG_DEBUG("SaveThemeJsonLayout: write error for '%s'\n", path);
        return false;
    }

    LOG_DEBUG("SaveThemeJsonLayout: saved theme.json layout values for '%s'\n", themeName);
    return true;
}
