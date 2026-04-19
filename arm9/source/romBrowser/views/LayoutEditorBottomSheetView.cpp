#include "common.h"
#include <algorithm>
#include "LayoutEditorBottomSheetView.h"
#include "gui/GraphicsContext.h"
#include "gui/VramContext.h"
#include "gui/FocusManager.h"
#include "gui/materialDesign.h"
#include "gui/input/InputProvider.h"
#include "themes/material/MaterialColorScheme.h"
#include "themes/material/MaterialColorSchemeFactory.h"
#include "themes/IFontRepository.h"
#include "themes/FontType.h"
#include "core/mini-printf.h"
#include "fat/File.h"
#include "json/ArduinoJson.h"
#include "services/settings/IAppSettingsService.h"
#include "../IRomBrowserController.h"
#include <libtwl/mem/memVram.h>
#include <libtwl/gfx/gfxPalette.h>
#include "core/math/RgbMixer.h"
#include "core/math/ColorConverter.h"

// Y positions
#define LE_TITLE_Y            8
#define LE_SLOT_Y             30
#define LE_SAVERES_Y          30
#define LE_SUBMENU_Y          48
#define LE_ITEM_Y0            62
#define LE_ITEM_Y0_SUBMENU    30
#define LE_ITEM_YSTEP         14
#define LE_HINT_Y             186

// X positions
#define LE_TITLE_X      15
#define LE_SLOT_X       15
#define LE_SAVE_X       72
#define LE_RESET_X      124
#define LE_RESET_MENU_X 172
#define LE_SUBMENU_X    15
#define LE_ITEMNAME_X   20
#define LE_ITEMVALUE_X  120
#define LE_HINT_X       15

#define LE_FOCUS_OFFSET_X 6

#define UI_SUBMENU_DATETIME1    0
#define UI_SUBMENU_DATETIME2    1
#define UI_SUBMENU_USERNAME     2
#define UI_SUBMENU_GAME_TITLE   3
#define UI_SUBMENU_PREFIX       4
#define UI_SUBMENU_TITLE_ID     5
#define UI_SUBMENU_REGION       6
#define UI_SUBMENU_CRC          7
#define UI_SUBMENU_VERSION      8
#define UI_SUBMENU_BOXART       9
#define UI_SUBMENU_ICON         10
#define UI_SUBMENU_ROMNAME      11
#define UI_SUBMENU_FILENAME     12
#define UI_SUBMENU_THEMECOLOR   13
#define UI_SUBMENU_COUNT        14

static const char* const kUiSubMenuNames[UI_SUBMENU_COUNT] = {
    "DateTime1",        // 0
    "DateTime2",        // 1
    "Username",         // 2
    "Game Title",       // 3
    "Prefix",           // 4
    "Title ID",         // 5
    "Region",           // 6
    "CRC",              // 7
    "Version",          // 8
    "Box Art",          // 9
    "Icon",             // 10
    "ROM Name",         // 11
    "File Name",        // 12
    "Theme Color"       // 13
};

static const int kStandardSubMenus[] = {
    UI_SUBMENU_DATETIME1,
    UI_SUBMENU_DATETIME2,
    UI_SUBMENU_USERNAME,
    UI_SUBMENU_GAME_TITLE,
    UI_SUBMENU_PREFIX,
    UI_SUBMENU_TITLE_ID,
    UI_SUBMENU_REGION,
    UI_SUBMENU_CRC,
    UI_SUBMENU_VERSION,
    UI_SUBMENU_BOXART,
    UI_SUBMENU_ICON,
    UI_SUBMENU_ROMNAME,
    UI_SUBMENU_FILENAME,
};

static const int kJsonSubMenus[] = {
    UI_SUBMENU_BOXART,
    UI_SUBMENU_ICON,
    UI_SUBMENU_ROMNAME,
    UI_SUBMENU_FILENAME,
    UI_SUBMENU_THEMECOLOR,
};

static const char* const kItemNamesDateTime[] = {
    "Visible", "X", "Y", "Format", "Separator", "Font",
    "Color Red", "Color Green", "Color Blue",
    "Blend Red", "Blend Green", "Blend Blue"
};
static const char* const kItemNamesPrefix[] = {
    "Visible", "X", "Y", "Font", "Trailing -", "GBA Text", "NTR Text", "TWL Text",
    "Color Red", "Color Green", "Color Blue",
    "Blend Red", "Blend Green", "Blend Blue"
};
static const char* const kItemNamesTitleID[] = {
    "Visible", "X", "Y", "Font", "Trailing -",
    "Color Red", "Color Green", "Color Blue",
    "Blend Red", "Blend Green", "Blend Blue",
    "Show TID", "TID Font", "TID X", "TID Y",
    "TID Color Red", "TID Color Green", "TID Color Blue",
    "TID Blend Red", "TID Blend Green", "TID Blend Blue"
};
static const char* const kItemNamesRegion[] = {
    "Visible", "X", "Y", "Font", "Trailing -",
    "Color Red", "Color Green", "Color Blue",
    "Blend Red", "Blend Green", "Blend Blue"
};
static const char* const kItemNamesElement[] = {
    "Visible", "X", "Y", "Font",
    "Color Red", "Color Green", "Color Blue",
    "Blend Red", "Blend Green", "Blend Blue"
};
static const char* const kItemNamesBoxArt[] = {
    "Visible", "X", "Y"
};
static const char* const kItemNamesIcon[] = {
    "Visible", "X", "Y",
    "Top Blend Red", "Top Blend Green", "Top Blend Blue",
    "Grid Blend Red", "Grid Blend Green", "Grid Blend Blue",
    "List Blend Red", "List Blend Green", "List Blend Blue"
};
static const char* const kItemNamesIconJson[] = {
    "X", "Y",
    "Top Blend Red", "Top Blend Green", "Top Blend Blue",
    "Grid Blend Red", "Grid Blend Green", "Grid Blend Blue",
    "List Blend Red", "List Blend Green", "List Blend Blue"
};
static const char* const kItemNamesRomName[] = {
    "Line", "Visible", "X", "Y", "Font",
    "Top Red", "Top Green", "Top Blue",
    "Blend Red", "Blend Green", "Blend Blue",
    "List Red", "List Green", "List Blue"
};
static const char* const kItemNamesRomNameJson[] = {
    "Line", "X", "Y",
    "Top Red", "Top Green", "Top Blue",
    "Blend Red", "Blend Green", "Blend Blue",
    "List Red", "List Green", "List Blue"
};
static const char* const kItemNamesFileName[] = {
    "Visible", "X", "Y", "Font", "Scroll", "Speed",
    "Color Red", "Color Green", "Color Blue",
    "Blend Red", "Blend Green", "Blend Blue"
};
static const char* const kItemNamesFileNameJson[] = {
    "X", "Y",
    "Color Red", "Color Green", "Color Blue",
    "Blend Red", "Blend Green", "Blend Blue"
};
static const char* const kItemNamesBoxArtJson[] = {
    "X", "Y"
};
static const char* const kItemNamesThemeColor[] = {
    "Red", "Green", "Blue", "Dark", "Preview"
};

#define THEME_COLOR_JSON_RESERVED_SIZE 4096
#define THEME_COLOR_KEY_PRIMARY_COLOR "primaryColor"
#define THEME_COLOR_KEY_DARK_THEME "darkTheme"
#define THEME_COLOR_KEY_R "r"
#define THEME_COLOR_KEY_G "g"
#define THEME_COLOR_KEY_B "b"

static void ChangeWrappedCoord(s16& v, int delta, int minValue, int maxValue)
{
    int n = (int)v + delta;
    if (n > maxValue)
        n = minValue;
    else if (n < minValue)
        n = maxValue;
    v = (s16)n;
}

static int GetHoldAccelerationStep(u16 holdFrames)
{
    if (holdFrames < 18)
        return 1;
    if (holdFrames < 42)
        return 2;
    if (holdFrames < 72)
        return 3;
    return 5;
}

static int WrapRange(int value, int minValue, int maxValue)
{
    if (maxValue < minValue)
        return minValue;
    const int range = maxValue - minValue + 1;
    int n = (value - minValue) % range;
    if (n < 0)
        n += range;
    return minValue + n;
}

static void ResetSubMenuToDefaults(LayoutData& data, const LayoutData& defaults, int subMenu)
{
    switch (subMenu)
    {
        case UI_SUBMENU_DATETIME1: data.dateTime1 = defaults.dateTime1; break;
        case UI_SUBMENU_DATETIME2: data.dateTime2 = defaults.dateTime2; break;
        case UI_SUBMENU_USERNAME: data.username = defaults.username; break;
        case UI_SUBMENU_GAME_TITLE: data.gameTitle = defaults.gameTitle; break;
        case UI_SUBMENU_PREFIX: data.prefix = defaults.prefix; break;
        case UI_SUBMENU_TITLE_ID: data.TitleID = defaults.TitleID; break;
        case UI_SUBMENU_REGION: data.region = defaults.region; break;
        case UI_SUBMENU_CRC: data.crc = defaults.crc; break;
        case UI_SUBMENU_VERSION: data.version = defaults.version; break;
        case UI_SUBMENU_BOXART: data.boxArt = defaults.boxArt; break;
        case UI_SUBMENU_ICON:
            data.icon = defaults.icon;
            data.themeVisuals.topIconBlendR = defaults.themeVisuals.topIconBlendR;
            data.themeVisuals.topIconBlendG = defaults.themeVisuals.topIconBlendG;
            data.themeVisuals.topIconBlendB = defaults.themeVisuals.topIconBlendB;
            data.themeVisuals.gridIconBlendR = defaults.themeVisuals.gridIconBlendR;
            data.themeVisuals.gridIconBlendG = defaults.themeVisuals.gridIconBlendG;
            data.themeVisuals.gridIconBlendB = defaults.themeVisuals.gridIconBlendB;
            data.themeVisuals.bannerListIconBlendR = defaults.themeVisuals.bannerListIconBlendR;
            data.themeVisuals.bannerListIconBlendG = defaults.themeVisuals.bannerListIconBlendG;
            data.themeVisuals.bannerListIconBlendB = defaults.themeVisuals.bannerListIconBlendB;
            break;
        case UI_SUBMENU_ROMNAME:
            data.romNameRow1 = defaults.romNameRow1;
            data.romNameRow2 = defaults.romNameRow2;
            data.romNameRow3 = defaults.romNameRow3;
            data.themeVisuals.bannerListTextLine0ColorR = defaults.themeVisuals.bannerListTextLine0ColorR;
            data.themeVisuals.bannerListTextLine0ColorG = defaults.themeVisuals.bannerListTextLine0ColorG;
            data.themeVisuals.bannerListTextLine0ColorB = defaults.themeVisuals.bannerListTextLine0ColorB;
            data.themeVisuals.bannerListTextLine1ColorR = defaults.themeVisuals.bannerListTextLine1ColorR;
            data.themeVisuals.bannerListTextLine1ColorG = defaults.themeVisuals.bannerListTextLine1ColorG;
            data.themeVisuals.bannerListTextLine1ColorB = defaults.themeVisuals.bannerListTextLine1ColorB;
            data.themeVisuals.bannerListTextLine2ColorR = defaults.themeVisuals.bannerListTextLine2ColorR;
            data.themeVisuals.bannerListTextLine2ColorG = defaults.themeVisuals.bannerListTextLine2ColorG;
            data.themeVisuals.bannerListTextLine2ColorB = defaults.themeVisuals.bannerListTextLine2ColorB;
            break;
        case UI_SUBMENU_FILENAME:
            data.fileName = defaults.fileName;
            break;
        default:
            break;
    }
}

int LayoutEditorBottomSheetView::ClampInt(int value, int minValue, int maxValue)
{
    if (value < minValue) return minValue;
    if (value > maxValue) return maxValue;
    return value;
}

int LayoutEditorBottomSheetView::GetVisibleSubMenuAt(int visibleIndex) const
{
    const int* subMenus = IsJsonEditingMode() ? kJsonSubMenus : kStandardSubMenus;
    const int count = IsJsonEditingMode()
        ? (int)(sizeof(kJsonSubMenus) / sizeof(kJsonSubMenus[0]))
        : (int)(sizeof(kStandardSubMenus) / sizeof(kStandardSubMenus[0]));
    if (count <= 0)
        return UI_SUBMENU_DATETIME1;

    visibleIndex = ClampInt(visibleIndex, 0, count - 1);
    return subMenus[visibleIndex];
}

int LayoutEditorBottomSheetView::GetVisibleSubMenuIndex(int uiSubMenu) const
{
    const int* subMenus = IsJsonEditingMode() ? kJsonSubMenus : kStandardSubMenus;
    const int count = IsJsonEditingMode()
        ? (int)(sizeof(kJsonSubMenus) / sizeof(kJsonSubMenus[0]))
        : (int)(sizeof(kStandardSubMenus) / sizeof(kStandardSubMenus[0]));

    for (int i = 0; i < count; i++)
    {
        if (subMenus[i] == uiSubMenu)
            return i;
    }

    return 0;
}

void LayoutEditorBottomSheetView::ClampCurrentSubMenu()
{
    _currentSubMenu = GetVisibleSubMenuAt(GetVisibleSubMenuIndex(_currentSubMenu));
}

void LayoutEditorBottomSheetView::CaptureJsonBaseline()
{
    if (!IsJsonEditingMode())
    {
        _jsonBaselineCaptured = false;
        return;
    }

    _jsonBaselineLayout = _layoutService->GetCurrentLayout();
    _themeColorLoaded = false;
    EnsureThemeColorLoaded();
    _jsonBaselineThemeColorR = _themeColorR;
    _jsonBaselineThemeColorG = _themeColorG;
    _jsonBaselineThemeColorB = _themeColorB;
    _jsonBaselineDarkMode = _themeDarkMode;
    _jsonBaselineCaptured = true;
    _themeColorDirty = false;
}

void LayoutEditorBottomSheetView::ApplyLivePreviewAfterEdit(int subMenu)
{
    if (!IsJsonEditingMode() || !HasTheme())
        return;

    if (subMenu == UI_SUBMENU_THEMECOLOR && _themePreviewApplied)
        ApplyThemeColorPreview();
}

void LayoutEditorBottomSheetView::EnsureThemeColorLoaded() const
{
    if (_themeColorLoaded)
        return;

    _themeColorLoaded = true;
    _themeColorR = 0;
    _themeColorG = 0;
    _themeColorB = 0;

    if (_appliedThemeName.GetString()[0] == '\0')
        return;

    char path[128];
    mini_snprintf(path, sizeof(path), "/_pico/themes/%s/theme.json", _appliedThemeName.GetString());

    const auto file = std::make_unique<File>();
    if (file->Open(path, FA_READ | FA_OPEN_EXISTING) != FR_OK)
        return;

    u32 fileSize = file->GetSize();
    if (fileSize == 0)
        return;

    std::unique_ptr<u8[]> fileData(new(cache_align) u8[fileSize]);
    u32 bytesRead = 0;
    if (file->Read(fileData.get(), fileSize, bytesRead) != FR_OK || bytesRead != fileSize)
        return;

    DynamicJsonDocument json(THEME_COLOR_JSON_RESERVED_SIZE);
    if (deserializeJson(json, fileData.get(), fileSize) != DeserializationError::Ok)
        return;

    JsonObjectConst color = json[THEME_COLOR_KEY_PRIMARY_COLOR];
    if (color.isNull())
        return;

    _themeDarkMode = json[THEME_COLOR_KEY_DARK_THEME] | false;

    _themeColorR = ClampInt(color[THEME_COLOR_KEY_R] | 0, 0, 255);
    _themeColorG = ClampInt(color[THEME_COLOR_KEY_G] | 0, 0, 255);
    _themeColorB = ClampInt(color[THEME_COLOR_KEY_B] | 0, 0, 255);
}

void LayoutEditorBottomSheetView::ApplyThemeColorPreview()
{
    if (!_themeColorLoaded || _materialColorScheme == nullptr)
        return;

    MaterialColorSchemeFactory::FromPrimaryColor(
        Rgb<8, 8, 8>((u8)_themeColorR, (u8)_themeColorG, (u8)_themeColorB),
        _themeDarkMode,
        *const_cast<MaterialColorScheme*>(_materialColorScheme));
    _themePreviewApplied = true;
    RefreshThemeBackgroundPalettes();
}

void LayoutEditorBottomSheetView::RestoreThemeColorPreview()
{
    if (!_themePreviewApplied || _materialColorScheme == nullptr)
        return;

    *const_cast<MaterialColorScheme*>(_materialColorScheme) = _originalMaterialColorScheme;
    _themePreviewApplied = false;
    RefreshThemeBackgroundPalettes();
}

void LayoutEditorBottomSheetView::RefreshThemeBackgroundPalettes()
{
    mem_setVramHMapping(MEM_VRAM_H_LCDC);
    RgbMixer::MakeGradientPalette((u16*)0x06898020,
        _materialColorScheme->inverseOnSurface,
        _materialColorScheme->secondaryContainer);
    mem_setVramHMapping(MEM_VRAM_H_SUB_BG_EXT_PLTT_SLOT_0123);

    auto scrimBlendColor = Rgb<8, 8, 8>(
        _materialColorScheme->inverseOnSurface.r + (_materialColorScheme->scrim.r - _materialColorScheme->inverseOnSurface.r) * 5 / 16,
        _materialColorScheme->inverseOnSurface.g + (_materialColorScheme->scrim.g - _materialColorScheme->inverseOnSurface.g) * 5 / 16,
        _materialColorScheme->inverseOnSurface.b + (_materialColorScheme->scrim.b - _materialColorScheme->inverseOnSurface.b) * 5 / 16);
    RgbMixer::MakeGradientPalette((u16*)GFX_PLTT_BG_MAIN, scrimBlendColor,
        _materialColorScheme->GetColor(md::sys::color::surfaceContainerLow));
    GFX_PLTT_BG_MAIN[0] = ColorConverter::ToGBGR565(_materialColorScheme->inverseOnSurface);
    GFX_PLTT_BG_MAIN[31] = ColorConverter::ToGBGR565(_materialColorScheme->scrim);
}

bool LayoutEditorBottomSheetView::SaveThemeColorToFile() const
{
    if (_appliedThemeName.GetString()[0] == '\0')
        return false;

    char path[128];
    mini_snprintf(path, sizeof(path), "/_pico/themes/%s/theme.json", _appliedThemeName.GetString());

    DynamicJsonDocument json(THEME_COLOR_JSON_RESERVED_SIZE);

    {
        const auto readFile = std::make_unique<File>();
        if (readFile->Open(path, FA_READ | FA_OPEN_EXISTING) == FR_OK)
        {
            u32 fileSize = readFile->GetSize();
            if (fileSize > 0)
            {
                std::unique_ptr<u8[]> fileData(new(cache_align) u8[fileSize]);
                u32 bytesRead = 0;
                if (readFile->Read(fileData.get(), fileSize, bytesRead) == FR_OK && bytesRead == fileSize)
                {
                    deserializeJson(json, fileData.get(), fileSize);
                }
            }
        }
    }

    JsonObject color = json[THEME_COLOR_KEY_PRIMARY_COLOR].to<JsonObject>();
    color[THEME_COLOR_KEY_R] = ClampInt(_themeColorR, 0, 255);
    color[THEME_COLOR_KEY_G] = ClampInt(_themeColorG, 0, 255);
    color[THEME_COLOR_KEY_B] = ClampInt(_themeColorB, 0, 255);
    json[THEME_COLOR_KEY_DARK_THEME] = _themeDarkMode;

    u32 outputSize = measureJsonPretty(json);
    if (outputSize == 0)
        return false;

    std::unique_ptr<u8[]> output(new(cache_align) u8[outputSize]);
    serializeJsonPretty(json, output.get(), outputSize);

    const auto writeFile = std::make_unique<File>();
    if (writeFile->Open(path, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
        return false;

    u32 bytesWritten = 0;
    if (writeFile->Write(output.get(), outputSize, bytesWritten) != FR_OK || bytesWritten != outputSize)
        return false;

    return true;
}

bool LayoutEditorBottomSheetView::IsNonFocusableItem(int subMenu, int itemIdx) const
{
    return false;
}

int LayoutEditorBottomSheetView::GetChildIndentX(int subMenu, int itemIdx) const
{
    (void)subMenu;
    (void)itemIdx;
    return 0;
}

void LayoutEditorBottomSheetView::EnsureItemFocusVisible()
{
    auto focusToVisualRow = [&](int focusRow) -> int
    {
        if (focusRow <= kFocusResetMenu)
            return 0;
        if (focusRow == kFocusSubMenu)
            return 1;
        return 2 + (focusRow - kFocusItem0);
    };

    auto visualRowToFocus = [&](int visualRow) -> int
    {
        if (visualRow <= 0)
            return _topActionFocus;
        if (visualRow == 1)
            return kFocusSubMenu;
        return kFocusItem0 + (visualRow - 2);
    };

    const int totalVisualRows = 2 + GetSubMenuItemCount(_currentSubMenu);
    if (totalVisualRows <= 0)
    {
        _focusRow = 0;
        _topActionFocus = kFocusSlot;
        _itemScrollOffset = 0;
        return;
    }

    if (_focusRow <= kFocusResetMenu)
        _topActionFocus = ClampInt(_focusRow, kFocusSlot, kFocusResetMenu);

    int focusVisual = focusToVisualRow(_focusRow);
    focusVisual = ClampInt(focusVisual, 0, totalVisualRows - 1);

    if (focusVisual < _itemScrollOffset)
        _itemScrollOffset = focusVisual;
    else if (focusVisual >= _itemScrollOffset + kNumVisibleItems)
        _itemScrollOffset = focusVisual - (kNumVisibleItems - 1);

    ClampItemScroll();
    _focusRow = visualRowToFocus(focusVisual);
}

void LayoutEditorBottomSheetView::InitSlotGridFromCurrent() const
{
    if (_layoutService->IsUsingThemeJsonLayout())
    {
        _slotGridRow = kSlotGridRows + 1;
        _slotGridCol = 0;
    }
    else if (_layoutService->IsUsingThemeBinLayout())
    {
        _slotGridRow = kSlotGridRows;
        _slotGridCol = 0;
    }
    else
    {
        int slot = (int)_layoutService->GetCurrentSlot() - 1;
        _slotGridRow = slot / kSlotGridCols;
        _slotGridCol = slot % kSlotGridCols;
    }
}

LayoutEditorBottomSheetView::LayoutEditorBottomSheetView(
    IRomBrowserController* controller,
    LayoutService* layoutService,
    const MaterialColorScheme* materialColorScheme,
    const IFontRepository* fontRepository,
    IAppSettingsService* appSettingsService,
    const char* appliedThemeName,
    u8 initialColorR, u8 initialColorG, u8 initialColorB, bool initialDarkTheme)
    : _controller(controller)
    , _layoutService(layoutService)
    , _appSettingsService(appSettingsService)
    , _appliedThemeName(appliedThemeName ? appliedThemeName : "")
    , _themeColorLoaded(appliedThemeName && appliedThemeName[0] != '\0')
    , _themeDarkMode(initialDarkTheme)
    , _themeColorR(initialColorR)
    , _themeColorG(initialColorG)
    , _themeColorB(initialColorB)
    , _materialColorScheme(materialColorScheme)
    , _titleLabel(196, 16, 20, fontRepository->GetFont(FontType::Medium11))
    , _slotLabel(56, 16, 10, fontRepository->GetFont(FontType::Regular10))
    , _saveLabel(48, 16, 9, fontRepository->GetFont(FontType::Regular10))
    , _resetLabel(56, 16, 10, fontRepository->GetFont(FontType::Regular10))
    , _resetMenuLabel(96, 16, 16, fontRepository->GetFont(FontType::Regular10))
    , _subMenuLabel(196, 16, 20, fontRepository->GetFont(FontType::Regular10))
    , _itemName0(96, 16, 16, fontRepository->GetFont(FontType::Regular10))
    , _itemName1(96, 16, 16, fontRepository->GetFont(FontType::Regular10))
    , _itemName2(96, 16, 16, fontRepository->GetFont(FontType::Regular10))
    , _itemName3(96, 16, 16, fontRepository->GetFont(FontType::Regular10))
    , _itemName4(96, 16, 16, fontRepository->GetFont(FontType::Regular10))
    , _itemName5(96, 16, 16, fontRepository->GetFont(FontType::Regular10))
    , _itemName6(96, 16, 16, fontRepository->GetFont(FontType::Regular10))
    , _itemName7(96, 16, 16, fontRepository->GetFont(FontType::Regular10))
    , _itemName8(96, 16, 16, fontRepository->GetFont(FontType::Regular10))
    , _itemValue0(128, 16, 24, fontRepository->GetFont(FontType::Regular10))
    , _itemValue1(128, 16, 24, fontRepository->GetFont(FontType::Regular10))
    , _itemValue2(128, 16, 24, fontRepository->GetFont(FontType::Regular10))
    , _itemValue3(128, 16, 24, fontRepository->GetFont(FontType::Regular10))
    , _itemValue4(128, 16, 24, fontRepository->GetFont(FontType::Regular10))
    , _itemValue5(128, 16, 24, fontRepository->GetFont(FontType::Regular10))
    , _itemValue6(128, 16, 24, fontRepository->GetFont(FontType::Regular10))
    , _itemValue7(128, 16, 24, fontRepository->GetFont(FontType::Regular10))
    , _itemValue8(128, 16, 24, fontRepository->GetFont(FontType::Regular10))
    , _scrollHintLabel(128, 10, 8, fontRepository->GetFont(FontType::Regular10))
    , _originalMaterialColorScheme(*materialColorScheme)
{
    AddChildTail(&_titleLabel);
    AddChildTail(&_slotLabel);
    AddChildTail(&_saveLabel);
    AddChildTail(&_resetLabel);
    AddChildTail(&_resetMenuLabel);
    AddChildTail(&_subMenuLabel);
    AddChildTail(&_itemName0);
    AddChildTail(&_itemName1);
    AddChildTail(&_itemName2);
    AddChildTail(&_itemName3);
    AddChildTail(&_itemName4);
    AddChildTail(&_itemName5);
    AddChildTail(&_itemName6);
    AddChildTail(&_itemName7);
    AddChildTail(&_itemName8);
    AddChildTail(&_itemValue0);
    AddChildTail(&_itemValue1);
    AddChildTail(&_itemValue2);
    AddChildTail(&_itemValue3);
    AddChildTail(&_itemValue4);
    AddChildTail(&_itemValue5);
    AddChildTail(&_itemValue6);
    AddChildTail(&_itemValue7);
    AddChildTail(&_itemValue8);
    AddChildTail(&_scrollHintLabel);

    _titleLabel.SetText("Layout Editor");
    ClampCurrentSubMenu();
    if (IsJsonEditingMode())
        CaptureJsonBaseline();
}

void LayoutEditorBottomSheetView::InitVram(const VramContext& vramContext)
{
    BottomSheetView::InitVram(vramContext);
}

void LayoutEditorBottomSheetView::Focus(FocusManager& focusManager)
{
    focusManager.Unfocus();
}

void LayoutEditorBottomSheetView::OnDismissed()
{
    if (_themePreviewApplied)
    {
        RestoreThemeColorPreview();
    }
    if (_themeColorDirty)
    {
        _themeColorDirty = false;
        _themeColorLoaded = false;
    }
    _controller->HideLayoutEditor();
}

Label2DView* LayoutEditorBottomSheetView::GetItemNameLabel(int visRow)
{
    switch (visRow)
    {
        case 0: return &_itemName0;
        case 1: return &_itemName1;
        case 2: return &_itemName2;
        case 3: return &_itemName3;
        case 4: return &_itemName4;
        case 5: return &_itemName5;
        case 6: return &_itemName6;
        case 7: return &_itemName7;
        case 8: return &_itemName8;
        default: return &_itemName0;
    }
}

Label2DView* LayoutEditorBottomSheetView::GetItemValueLabel(int visRow)
{
    switch (visRow)
    {
        case 0: return &_itemValue0;
        case 1: return &_itemValue1;
        case 2: return &_itemValue2;
        case 3: return &_itemValue3;
        case 4: return &_itemValue4;
        case 5: return &_itemValue5;
        case 6: return &_itemValue6;
        case 7: return &_itemValue7;
        case 8: return &_itemValue8;
        default: return &_itemValue0;
    }
}

int LayoutEditorBottomSheetView::GetSubMenuCount() const
{
    return IsJsonEditingMode()
        ? (int)(sizeof(kJsonSubMenus) / sizeof(kJsonSubMenus[0]))
        : (int)(sizeof(kStandardSubMenus) / sizeof(kStandardSubMenus[0]));
}

const char* LayoutEditorBottomSheetView::GetSubMenuName(int uiSubMenu) const
{
    if (uiSubMenu < 0 || uiSubMenu >= UI_SUBMENU_COUNT)
        return "?";
    return kUiSubMenuNames[uiSubMenu];
}

int LayoutEditorBottomSheetView::GetSubMenuItemCount(int subMenu) const
{
    switch (subMenu)
    {
        case UI_SUBMENU_DATETIME1:
        case UI_SUBMENU_DATETIME2:
            return (int)(sizeof(kItemNamesDateTime) / sizeof(kItemNamesDateTime[0]));
        case UI_SUBMENU_USERNAME:
        case UI_SUBMENU_GAME_TITLE:
        case UI_SUBMENU_CRC:
        case UI_SUBMENU_VERSION:
            return (int)(sizeof(kItemNamesElement) / sizeof(kItemNamesElement[0]));
        case UI_SUBMENU_PREFIX:
            return (int)(sizeof(kItemNamesPrefix) / sizeof(kItemNamesPrefix[0]));
        case UI_SUBMENU_TITLE_ID:
            return (int)(sizeof(kItemNamesTitleID) / sizeof(kItemNamesTitleID[0]));
        case UI_SUBMENU_REGION:
            return (int)(sizeof(kItemNamesRegion) / sizeof(kItemNamesRegion[0]));
        case UI_SUBMENU_BOXART:
            return IsJsonEditingMode()
                ? (int)(sizeof(kItemNamesBoxArtJson) / sizeof(kItemNamesBoxArtJson[0]))
                : (int)(sizeof(kItemNamesBoxArt) / sizeof(kItemNamesBoxArt[0]));
        case UI_SUBMENU_ICON:
            return IsJsonEditingMode()
                ? (int)(sizeof(kItemNamesIconJson) / sizeof(kItemNamesIconJson[0]))
                : (int)(sizeof(kItemNamesIcon) / sizeof(kItemNamesIcon[0]));
        case UI_SUBMENU_ROMNAME:
            return IsJsonEditingMode()
                ? (int)(sizeof(kItemNamesRomNameJson) / sizeof(kItemNamesRomNameJson[0]))
                : (int)(sizeof(kItemNamesRomName) / sizeof(kItemNamesRomName[0]));
        case UI_SUBMENU_FILENAME:
            return IsJsonEditingMode()
                ? (int)(sizeof(kItemNamesFileNameJson) / sizeof(kItemNamesFileNameJson[0]))
                : (int)(sizeof(kItemNamesFileName) / sizeof(kItemNamesFileName[0]));
        case UI_SUBMENU_THEMECOLOR:
            return (int)(sizeof(kItemNamesThemeColor) / sizeof(kItemNamesThemeColor[0]));
        default:
            return 0;
    }
}

const char* LayoutEditorBottomSheetView::GetItemName(int subMenu, int itemIdx) const
{
    switch (subMenu)
    {
        case UI_SUBMENU_DATETIME1:
        case UI_SUBMENU_DATETIME2:
            return (u32)itemIdx < sizeof(kItemNamesDateTime) / sizeof(kItemNamesDateTime[0]) ? kItemNamesDateTime[itemIdx] : "";
        case UI_SUBMENU_USERNAME:
        case UI_SUBMENU_GAME_TITLE:
        case UI_SUBMENU_CRC:
        case UI_SUBMENU_VERSION:
            return (u32)itemIdx < sizeof(kItemNamesElement) / sizeof(kItemNamesElement[0]) ? kItemNamesElement[itemIdx] : "";
        case UI_SUBMENU_PREFIX:
            return (u32)itemIdx < sizeof(kItemNamesPrefix) / sizeof(kItemNamesPrefix[0]) ? kItemNamesPrefix[itemIdx] : "";
        case UI_SUBMENU_TITLE_ID:
            return (u32)itemIdx < sizeof(kItemNamesTitleID) / sizeof(kItemNamesTitleID[0]) ? kItemNamesTitleID[itemIdx] : "";
        case UI_SUBMENU_REGION:
            return (u32)itemIdx < sizeof(kItemNamesRegion) / sizeof(kItemNamesRegion[0]) ? kItemNamesRegion[itemIdx] : "";
        case UI_SUBMENU_BOXART:
            return IsJsonEditingMode()
                ? ((u32)itemIdx < sizeof(kItemNamesBoxArtJson) / sizeof(kItemNamesBoxArtJson[0]) ? kItemNamesBoxArtJson[itemIdx] : "")
                : ((u32)itemIdx < sizeof(kItemNamesBoxArt) / sizeof(kItemNamesBoxArt[0]) ? kItemNamesBoxArt[itemIdx] : "");
        case UI_SUBMENU_ICON:
            return IsJsonEditingMode()
                ? ((u32)itemIdx < sizeof(kItemNamesIconJson) / sizeof(kItemNamesIconJson[0]) ? kItemNamesIconJson[itemIdx] : "")
                : ((u32)itemIdx < sizeof(kItemNamesIcon) / sizeof(kItemNamesIcon[0]) ? kItemNamesIcon[itemIdx] : "");
        case UI_SUBMENU_ROMNAME:
            return IsJsonEditingMode()
                ? ((u32)itemIdx < sizeof(kItemNamesRomNameJson) / sizeof(kItemNamesRomNameJson[0]) ? kItemNamesRomNameJson[itemIdx] : "")
                : ((u32)itemIdx < sizeof(kItemNamesRomName) / sizeof(kItemNamesRomName[0]) ? kItemNamesRomName[itemIdx] : "");
        case UI_SUBMENU_FILENAME:
            return IsJsonEditingMode()
                ? ((u32)itemIdx < sizeof(kItemNamesFileNameJson) / sizeof(kItemNamesFileNameJson[0]) ? kItemNamesFileNameJson[itemIdx] : "")
                : ((u32)itemIdx < sizeof(kItemNamesFileName) / sizeof(kItemNamesFileName[0]) ? kItemNamesFileName[itemIdx] : "");
        case UI_SUBMENU_THEMECOLOR:
            return (u32)itemIdx < sizeof(kItemNamesThemeColor) / sizeof(kItemNamesThemeColor[0]) ? kItemNamesThemeColor[itemIdx] : "";
        default:
            return "";
    }
}

void LayoutEditorBottomSheetView::GetItemValueText(
    int subMenu, int itemIdx, char* buf, u32 bufLen) const
{
    if (bufLen == 0) return;
    buf[0] = '\0';

    const LayoutData& d = _layoutService->GetCurrentLayout();
    const bool jsonMode = IsJsonEditingMode();
    auto getSelectedRomRow = [&]() -> const LayoutElement&
    {
        if (_romNameSelectedLine == 0) return d.romNameRow1;
        if (_romNameSelectedLine == 1) return d.romNameRow2;
        return d.romNameRow3;
    };
    auto getSelectedBannerListColor = [&](int channel) -> u8
    {
        switch (_romNameSelectedLine)
        {
            case 0:
                return channel == 0 ? d.themeVisuals.bannerListTextLine0ColorR
                    : (channel == 1 ? d.themeVisuals.bannerListTextLine0ColorG : d.themeVisuals.bannerListTextLine0ColorB);
            case 1:
                return channel == 0 ? d.themeVisuals.bannerListTextLine1ColorR
                    : (channel == 1 ? d.themeVisuals.bannerListTextLine1ColorG : d.themeVisuals.bannerListTextLine1ColorB);
            default:
                return channel == 0 ? d.themeVisuals.bannerListTextLine2ColorR
                    : (channel == 1 ? d.themeVisuals.bannerListTextLine2ColorG : d.themeVisuals.bannerListTextLine2ColorB);
        }
    };

    #define WRITE_VISIBLE(v) mini_snprintf(buf, bufLen, "%s", (v) ? "On" : "Off")
    #define WRITE_COORD(v)   mini_snprintf(buf, bufLen, "%d", (int)(v))
    #define WRITE_FONT(v)    mini_snprintf(buf, bufLen, "%s", kLayoutFontNames[(v) % LAYOUT_FONT_COUNT])

    switch (subMenu)
    {
        case UI_SUBMENU_DATETIME1:
            switch (itemIdx)
            {
                case 0: WRITE_VISIBLE(d.dateTime1.visible); break;
                case 1: WRITE_COORD(d.dateTime1.x); break;
                case 2: WRITE_COORD(d.dateTime1.y); break;
                case 3: mini_snprintf(buf, bufLen, "%s", kLayoutFormatNames[d.dateTime1.format % LAYOUT_FORMAT_COUNT]); break;
                case 4: mini_snprintf(buf, bufLen, "%s", kLayoutSeparatorNames[d.dateTime1.separator % LAYOUT_SEP_COUNT]); break;
                case 5: WRITE_FONT(d.dateTime1.font); break;
                case 6: WRITE_COORD(d.dateTime1.colorR); break;
                case 7: WRITE_COORD(d.dateTime1.colorG); break;
                case 8: WRITE_COORD(d.dateTime1.colorB); break;
                case 9: WRITE_COORD(d.dateTime1.blendR); break;
                case 10: WRITE_COORD(d.dateTime1.blendG); break;
                case 11: WRITE_COORD(d.dateTime1.blendB); break;
            }
            break;
        case UI_SUBMENU_DATETIME2:
            switch (itemIdx)
            {
                case 0: WRITE_VISIBLE(d.dateTime2.visible); break;
                case 1: WRITE_COORD(d.dateTime2.x); break;
                case 2: WRITE_COORD(d.dateTime2.y); break;
                case 3: mini_snprintf(buf, bufLen, "%s", kLayoutFormatNames[d.dateTime2.format % LAYOUT_FORMAT_COUNT]); break;
                case 4: mini_snprintf(buf, bufLen, "%s", kLayoutSeparatorNames[d.dateTime2.separator % LAYOUT_SEP_COUNT]); break;
                case 5: WRITE_FONT(d.dateTime2.font); break;
                case 6: WRITE_COORD(d.dateTime2.colorR); break;
                case 7: WRITE_COORD(d.dateTime2.colorG); break;
                case 8: WRITE_COORD(d.dateTime2.colorB); break;
                case 9: WRITE_COORD(d.dateTime2.blendR); break;
                case 10: WRITE_COORD(d.dateTime2.blendG); break;
                case 11: WRITE_COORD(d.dateTime2.blendB); break;
            }
            break;
        case UI_SUBMENU_USERNAME:
            switch (itemIdx)
            {
                case 0: WRITE_VISIBLE(d.username.visible); break;
                case 1: WRITE_COORD(d.username.x); break;
                case 2: WRITE_COORD(d.username.y); break;
                case 3: WRITE_FONT(d.username.font); break;
                case 4: WRITE_COORD(d.username.colorR); break;
                case 5: WRITE_COORD(d.username.colorG); break;
                case 6: WRITE_COORD(d.username.colorB); break;
                case 7: WRITE_COORD(d.username.blendR); break;
                case 8: WRITE_COORD(d.username.blendG); break;
                case 9: WRITE_COORD(d.username.blendB); break;
            }
            break;
        case UI_SUBMENU_GAME_TITLE:
            switch (itemIdx)
            {
                case 0: WRITE_VISIBLE(d.gameTitle.visible); break;
                case 1: WRITE_COORD(d.gameTitle.x); break;
                case 2: WRITE_COORD(d.gameTitle.y); break;
                case 3: WRITE_FONT(d.gameTitle.font); break;
                case 4: WRITE_COORD(d.gameTitle.colorR); break;
                case 5: WRITE_COORD(d.gameTitle.colorG); break;
                case 6: WRITE_COORD(d.gameTitle.colorB); break;
                case 7: WRITE_COORD(d.gameTitle.blendR); break;
                case 8: WRITE_COORD(d.gameTitle.blendG); break;
                case 9: WRITE_COORD(d.gameTitle.blendB); break;
            }
            break;
        case UI_SUBMENU_PREFIX:
            switch (itemIdx)
            {
                case 0: WRITE_VISIBLE(d.prefix.visible); break;
                case 1: WRITE_COORD(d.prefix.x); break;
                case 2: WRITE_COORD(d.prefix.y); break;
                case 3: WRITE_FONT(d.prefix.font); break;
                case 4: WRITE_VISIBLE(d.prefix.trailingDash); break;
                case 5: mini_snprintf(buf, bufLen, "%s", kLayoutPrefixGbaModeNames[d.prefix.gbaPrefixMode % LAYOUT_PREFIX_GBA_COUNT]); break;
                case 6: mini_snprintf(buf, bufLen, "%s", kLayoutPrefixNtrModeNames[d.prefix.ntrPrefixMode % LAYOUT_PREFIX_NTR_COUNT]); break;
                case 7: mini_snprintf(buf, bufLen, "%s", kLayoutPrefixTwlModeNames[d.prefix.twlPrefixMode % LAYOUT_PREFIX_TWL_COUNT]); break;
                case 8: WRITE_COORD(d.prefix.colorR); break;
                case 9: WRITE_COORD(d.prefix.colorG); break;
                case 10: WRITE_COORD(d.prefix.colorB); break;
                case 11: WRITE_COORD(d.prefix.blendR); break;
                case 12: WRITE_COORD(d.prefix.blendG); break;
                case 13: WRITE_COORD(d.prefix.blendB); break;
            }
            break;
        case UI_SUBMENU_TITLE_ID:
            switch (itemIdx)
            {
                case 0: WRITE_VISIBLE(d.TitleID.visible); break;
                case 1: WRITE_COORD(d.TitleID.x); break;
                case 2: WRITE_COORD(d.TitleID.y); break;
                case 3: WRITE_FONT(d.TitleID.font); break;
                case 4: WRITE_VISIBLE(d.TitleID.trailingDash); break;
                case 5: WRITE_COORD(d.TitleID.colorR); break;
                case 6: WRITE_COORD(d.TitleID.colorG); break;
                case 7: WRITE_COORD(d.TitleID.colorB); break;
                case 8: WRITE_COORD(d.TitleID.blendR); break;
                case 9: WRITE_COORD(d.TitleID.blendG); break;
                case 10: WRITE_COORD(d.TitleID.blendB); break;
                case 11: WRITE_VISIBLE(d.TitleID.showLabelText); break;
                case 12: WRITE_FONT(d.TitleID.labelFont); break;
                case 13: WRITE_COORD(d.TitleID.labelX); break;
                case 14: WRITE_COORD(d.TitleID.labelY); break;
                case 15: WRITE_COORD(d.TitleID.labelColorR); break;
                case 16: WRITE_COORD(d.TitleID.labelColorG); break;
                case 17: WRITE_COORD(d.TitleID.labelColorB); break;
                case 18: WRITE_COORD(d.TitleID.labelBlendR); break;
                case 19: WRITE_COORD(d.TitleID.labelBlendG); break;
                case 20: WRITE_COORD(d.TitleID.labelBlendB); break;
            }
            break;
        case UI_SUBMENU_REGION:
            switch (itemIdx)
            {
                case 0: WRITE_VISIBLE(d.region.visible); break;
                case 1: WRITE_COORD(d.region.x); break;
                case 2: WRITE_COORD(d.region.y); break;
                case 3: WRITE_FONT(d.region.font); break;
                case 4: WRITE_VISIBLE(d.region.trailingDash); break;
                case 5: WRITE_COORD(d.region.colorR); break;
                case 6: WRITE_COORD(d.region.colorG); break;
                case 7: WRITE_COORD(d.region.colorB); break;
                case 8: WRITE_COORD(d.region.blendR); break;
                case 9: WRITE_COORD(d.region.blendG); break;
                case 10: WRITE_COORD(d.region.blendB); break;
            }
            break;
        case UI_SUBMENU_CRC:
            switch (itemIdx)
            {
                case 0: WRITE_VISIBLE(d.crc.visible); break;
                case 1: WRITE_COORD(d.crc.x); break;
                case 2: WRITE_COORD(d.crc.y); break;
                case 3: WRITE_FONT(d.crc.font); break;
                case 4: WRITE_COORD(d.crc.colorR); break;
                case 5: WRITE_COORD(d.crc.colorG); break;
                case 6: WRITE_COORD(d.crc.colorB); break;
                case 7: WRITE_COORD(d.crc.blendR); break;
                case 8: WRITE_COORD(d.crc.blendG); break;
                case 9: WRITE_COORD(d.crc.blendB); break;
            }
            break;
        case UI_SUBMENU_VERSION:
            switch (itemIdx)
            {
                case 0: WRITE_VISIBLE(d.version.visible); break;
                case 1: WRITE_COORD(d.version.x); break;
                case 2: WRITE_COORD(d.version.y); break;
                case 3: WRITE_FONT(d.version.font); break;
                case 4: WRITE_COORD(d.version.colorR); break;
                case 5: WRITE_COORD(d.version.colorG); break;
                case 6: WRITE_COORD(d.version.colorB); break;
                case 7: WRITE_COORD(d.version.blendR); break;
                case 8: WRITE_COORD(d.version.blendG); break;
                case 9: WRITE_COORD(d.version.blendB); break;
            }
            break;
        case UI_SUBMENU_BOXART:
            if (jsonMode)
            {
                switch (itemIdx)
                {
                    case 0: WRITE_COORD(d.boxArt.x); break;
                    case 1: WRITE_COORD(d.boxArt.y); break;
                }
            }
            else
            {
                switch (itemIdx)
                {
                    case 0: WRITE_VISIBLE(d.boxArt.visible); break;
                    case 1: WRITE_COORD(d.boxArt.x); break;
                    case 2: WRITE_COORD(d.boxArt.y); break;
                }
            }
            break;
        case UI_SUBMENU_ICON:
            if (jsonMode)
            {
                switch (itemIdx)
                {
                    case 0: WRITE_COORD(d.icon.x); break;
                    case 1: WRITE_COORD(d.icon.y); break;
                    case 2: WRITE_COORD(d.themeVisuals.topIconBlendR); break;
                    case 3: WRITE_COORD(d.themeVisuals.topIconBlendG); break;
                    case 4: WRITE_COORD(d.themeVisuals.topIconBlendB); break;
                    case 5: WRITE_COORD(d.themeVisuals.gridIconBlendR); break;
                    case 6: WRITE_COORD(d.themeVisuals.gridIconBlendG); break;
                    case 7: WRITE_COORD(d.themeVisuals.gridIconBlendB); break;
                    case 8: WRITE_COORD(d.themeVisuals.bannerListIconBlendR); break;
                    case 9: WRITE_COORD(d.themeVisuals.bannerListIconBlendG); break;
                    case 10: WRITE_COORD(d.themeVisuals.bannerListIconBlendB); break;
                }
            }
            else
            {
                switch (itemIdx)
                {
                    case 0: WRITE_VISIBLE(d.icon.visible); break;
                    case 1: WRITE_COORD(d.icon.x); break;
                    case 2: WRITE_COORD(d.icon.y); break;
                    case 3: WRITE_COORD(d.themeVisuals.topIconBlendR); break;
                    case 4: WRITE_COORD(d.themeVisuals.topIconBlendG); break;
                    case 5: WRITE_COORD(d.themeVisuals.topIconBlendB); break;
                    case 6: WRITE_COORD(d.themeVisuals.gridIconBlendR); break;
                    case 7: WRITE_COORD(d.themeVisuals.gridIconBlendG); break;
                    case 8: WRITE_COORD(d.themeVisuals.gridIconBlendB); break;
                    case 9: WRITE_COORD(d.themeVisuals.bannerListIconBlendR); break;
                    case 10: WRITE_COORD(d.themeVisuals.bannerListIconBlendG); break;
                    case 11: WRITE_COORD(d.themeVisuals.bannerListIconBlendB); break;
                }
            }
            break;
        case UI_SUBMENU_ROMNAME:
        {
            const LayoutElement& selectedRomRow = getSelectedRomRow();
            if (jsonMode)
            {
                switch (itemIdx)
                {
                    case 0: mini_snprintf(buf, bufLen, "%d", _romNameSelectedLine + 1); break;
                    case 1: WRITE_COORD(selectedRomRow.x); break;
                    case 2: WRITE_COORD(selectedRomRow.y); break;
                    case 3: WRITE_COORD(selectedRomRow.colorR); break;
                    case 4: WRITE_COORD(selectedRomRow.colorG); break;
                    case 5: WRITE_COORD(selectedRomRow.colorB); break;
                    case 6: WRITE_COORD(selectedRomRow.blendR); break;
                    case 7: WRITE_COORD(selectedRomRow.blendG); break;
                    case 8: WRITE_COORD(selectedRomRow.blendB); break;
                    case 9: WRITE_COORD(getSelectedBannerListColor(0)); break;
                    case 10: WRITE_COORD(getSelectedBannerListColor(1)); break;
                    case 11: WRITE_COORD(getSelectedBannerListColor(2)); break;
                }
            }
            else
            {
                switch (itemIdx)
                {
                    case 0: mini_snprintf(buf, bufLen, "%d", _romNameSelectedLine + 1); break;
                    case 1: WRITE_VISIBLE(selectedRomRow.visible); break;
                    case 2: WRITE_COORD(selectedRomRow.x); break;
                    case 3: WRITE_COORD(selectedRomRow.y); break;
                    case 4: WRITE_FONT(selectedRomRow.font); break;
                    case 5: WRITE_COORD(selectedRomRow.colorR); break;
                    case 6: WRITE_COORD(selectedRomRow.colorG); break;
                    case 7: WRITE_COORD(selectedRomRow.colorB); break;
                    case 8: WRITE_COORD(selectedRomRow.blendR); break;
                    case 9: WRITE_COORD(selectedRomRow.blendG); break;
                    case 10: WRITE_COORD(selectedRomRow.blendB); break;
                    case 11: WRITE_COORD(getSelectedBannerListColor(0)); break;
                    case 12: WRITE_COORD(getSelectedBannerListColor(1)); break;
                    case 13: WRITE_COORD(getSelectedBannerListColor(2)); break;
                }
            }
            break;
        }
        case UI_SUBMENU_FILENAME:
            if (jsonMode)
            {
                switch (itemIdx)
                {
                    case 0: WRITE_COORD(d.fileName.x); break;
                    case 1: WRITE_COORD(d.fileName.y); break;
                    case 2: WRITE_COORD(d.fileName.colorR); break;
                    case 3: WRITE_COORD(d.fileName.colorG); break;
                    case 4: WRITE_COORD(d.fileName.colorB); break;
                    case 5: WRITE_COORD(d.fileName.blendR); break;
                    case 6: WRITE_COORD(d.fileName.blendG); break;
                    case 7: WRITE_COORD(d.fileName.blendB); break;
                }
            }
            else
            {
                switch (itemIdx)
                {
                    case 0: WRITE_VISIBLE(d.fileName.visible); break;
                    case 1: WRITE_COORD(d.fileName.x); break;
                    case 2: WRITE_COORD(d.fileName.y); break;
                    case 3: WRITE_FONT(d.fileName.font); break;
                    case 4: mini_snprintf(buf, bufLen, "%s", d.fileName.scroll ? "On" : "Off"); break;
                    case 5: WRITE_COORD(d.fileName.scrollSpeed); break;
                    case 6: WRITE_COORD(d.fileName.colorR); break;
                    case 7: WRITE_COORD(d.fileName.colorG); break;
                    case 8: WRITE_COORD(d.fileName.colorB); break;
                    case 9: WRITE_COORD(d.fileName.blendR); break;
                    case 10: WRITE_COORD(d.fileName.blendG); break;
                    case 11: WRITE_COORD(d.fileName.blendB); break;
                }
            }
            break;
        case UI_SUBMENU_THEMECOLOR:
            EnsureThemeColorLoaded();
            switch (itemIdx)
            {
                case 0: mini_snprintf(buf, bufLen, "%d", _themeColorR); break;
                case 1: mini_snprintf(buf, bufLen, "%d", _themeColorG); break;
                case 2: mini_snprintf(buf, bufLen, "%d", _themeColorB); break;
                case 3: mini_snprintf(buf, bufLen, "%s", _themeDarkMode ? "True" : "False"); break;
                case 4: mini_snprintf(buf, bufLen, "Apply"); break;
            }
            break;
    }

    #undef WRITE_VISIBLE
    #undef WRITE_COORD
    #undef WRITE_FONT
}

void LayoutEditorBottomSheetView::ChangeItemValue(int subMenu, int itemIdx, int delta)
{
    LayoutData& d = _layoutService->GetCurrentLayoutMutable();
    const bool jsonMode = IsJsonEditingMode();
    bool changed = false;

    auto cycleU8 = [](u8& v, int dv, u8 count) {
        int n = ((int)(v % count) + dv % (int)count + (int)count) % (int)count;
        v = (u8)n;
    };
    auto toggleU8 = [](u8& v) { v = v ? 0 : 1; };

    auto changeX = [&](s16& v) { ChangeWrappedCoord(v, delta, -50, 280); };
    auto changeY = [&](s16& v) { ChangeWrappedCoord(v, delta, -30, 200); };
    auto changeColor = [&](u8& v) { v = (u8)WrapRange((int)v + delta, 0, 255); };
    auto getSelectedRomRow = [&]() -> LayoutElement&
    {
        if (_romNameSelectedLine == 0) return d.romNameRow1;
        if (_romNameSelectedLine == 1) return d.romNameRow2;
        return d.romNameRow3;
    };
    auto getSelectedBannerListColor = [&](int channel) -> u8&
    {
        if (_romNameSelectedLine == 0)
        {
            if (channel == 0) return d.themeVisuals.bannerListTextLine0ColorR;
            if (channel == 1) return d.themeVisuals.bannerListTextLine0ColorG;
            return d.themeVisuals.bannerListTextLine0ColorB;
        }
        if (_romNameSelectedLine == 1)
        {
            if (channel == 0) return d.themeVisuals.bannerListTextLine1ColorR;
            if (channel == 1) return d.themeVisuals.bannerListTextLine1ColorG;
            return d.themeVisuals.bannerListTextLine1ColorB;
        }

        if (channel == 0) return d.themeVisuals.bannerListTextLine2ColorR;
        if (channel == 1) return d.themeVisuals.bannerListTextLine2ColorG;
        return d.themeVisuals.bannerListTextLine2ColorB;
    };

    switch (subMenu)
    {
        case UI_SUBMENU_DATETIME1:
            switch (itemIdx)
            {
                case 0: toggleU8(d.dateTime1.visible); changed = true; break;
                case 1: changeX(d.dateTime1.x); changed = true; break;
                case 2: changeY(d.dateTime1.y); changed = true; break;
                case 3: cycleU8(d.dateTime1.format, delta, LAYOUT_FORMAT_COUNT); changed = true; break;
                case 4: cycleU8(d.dateTime1.separator, delta, LAYOUT_SEP_COUNT); changed = true; break;
                case 5: cycleU8(d.dateTime1.font, delta, LAYOUT_FONT_COUNT); changed = true; break;
                case 6: changeColor(d.dateTime1.colorR); changed = true; break;
                case 7: changeColor(d.dateTime1.colorG); changed = true; break;
                case 8: changeColor(d.dateTime1.colorB); changed = true; break;
                case 9: changeColor(d.dateTime1.blendR); changed = true; break;
                case 10: changeColor(d.dateTime1.blendG); changed = true; break;
                case 11: changeColor(d.dateTime1.blendB); changed = true; break;
            }
            break;
        case UI_SUBMENU_DATETIME2:
            switch (itemIdx)
            {
                case 0: toggleU8(d.dateTime2.visible); changed = true; break;
                case 1: changeX(d.dateTime2.x); changed = true; break;
                case 2: changeY(d.dateTime2.y); changed = true; break;
                case 3: cycleU8(d.dateTime2.format, delta, LAYOUT_FORMAT_COUNT); changed = true; break;
                case 4: cycleU8(d.dateTime2.separator, delta, LAYOUT_SEP_COUNT); changed = true; break;
                case 5: cycleU8(d.dateTime2.font, delta, LAYOUT_FONT_COUNT); changed = true; break;
                case 6: changeColor(d.dateTime2.colorR); changed = true; break;
                case 7: changeColor(d.dateTime2.colorG); changed = true; break;
                case 8: changeColor(d.dateTime2.colorB); changed = true; break;
                case 9: changeColor(d.dateTime2.blendR); changed = true; break;
                case 10: changeColor(d.dateTime2.blendG); changed = true; break;
                case 11: changeColor(d.dateTime2.blendB); changed = true; break;
            }
            break;
        case UI_SUBMENU_USERNAME:
            switch (itemIdx)
            {
                case 0: toggleU8(d.username.visible); changed = true; break;
                case 1: changeX(d.username.x); changed = true; break;
                case 2: changeY(d.username.y); changed = true; break;
                case 3: cycleU8(d.username.font, delta, LAYOUT_FONT_COUNT); changed = true; break;
                case 4: changeColor(d.username.colorR); changed = true; break;
                case 5: changeColor(d.username.colorG); changed = true; break;
                case 6: changeColor(d.username.colorB); changed = true; break;
                case 7: changeColor(d.username.blendR); changed = true; break;
                case 8: changeColor(d.username.blendG); changed = true; break;
                case 9: changeColor(d.username.blendB); changed = true; break;
            }
            break;
        case UI_SUBMENU_GAME_TITLE:
            switch (itemIdx)
            {
                case 0: toggleU8(d.gameTitle.visible); changed = true; break;
                case 1: changeX(d.gameTitle.x); changed = true; break;
                case 2: changeY(d.gameTitle.y); changed = true; break;
                case 3: cycleU8(d.gameTitle.font, delta, LAYOUT_FONT_COUNT); changed = true; break;
                case 4: changeColor(d.gameTitle.colorR); changed = true; break;
                case 5: changeColor(d.gameTitle.colorG); changed = true; break;
                case 6: changeColor(d.gameTitle.colorB); changed = true; break;
                case 7: changeColor(d.gameTitle.blendR); changed = true; break;
                case 8: changeColor(d.gameTitle.blendG); changed = true; break;
                case 9: changeColor(d.gameTitle.blendB); changed = true; break;
            }
            break;
        case UI_SUBMENU_PREFIX:
            switch (itemIdx)
            {
                case 0: toggleU8(d.prefix.visible); changed = true; break;
                case 1: changeX(d.prefix.x); changed = true; break;
                case 2: changeY(d.prefix.y); changed = true; break;
                case 3: cycleU8(d.prefix.font, delta, LAYOUT_FONT_COUNT); changed = true; break;
                case 4: toggleU8(d.prefix.trailingDash); changed = true; break;
                case 5: cycleU8(d.prefix.gbaPrefixMode, delta, LAYOUT_PREFIX_GBA_COUNT); changed = true; break;
                case 6: cycleU8(d.prefix.ntrPrefixMode, delta, LAYOUT_PREFIX_NTR_COUNT); changed = true; break;
                case 7: cycleU8(d.prefix.twlPrefixMode, delta, LAYOUT_PREFIX_TWL_COUNT); changed = true; break;
                case 8: changeColor(d.prefix.colorR); changed = true; break;
                case 9: changeColor(d.prefix.colorG); changed = true; break;
                case 10: changeColor(d.prefix.colorB); changed = true; break;
                case 11: changeColor(d.prefix.blendR); changed = true; break;
                case 12: changeColor(d.prefix.blendG); changed = true; break;
                case 13: changeColor(d.prefix.blendB); changed = true; break;
            }
            break;
        case UI_SUBMENU_TITLE_ID:
            switch (itemIdx)
            {
                case 0: toggleU8(d.TitleID.visible); changed = true; break;
                case 1: changeX(d.TitleID.x); changed = true; break;
                case 2: changeY(d.TitleID.y); changed = true; break;
                case 3: cycleU8(d.TitleID.font, delta, LAYOUT_FONT_COUNT); changed = true; break;
                case 4: toggleU8(d.TitleID.trailingDash); changed = true; break;
                case 5: changeColor(d.TitleID.colorR); changed = true; break;
                case 6: changeColor(d.TitleID.colorG); changed = true; break;
                case 7: changeColor(d.TitleID.colorB); changed = true; break;
                case 8: changeColor(d.TitleID.blendR); changed = true; break;
                case 9: changeColor(d.TitleID.blendG); changed = true; break;
                case 10: changeColor(d.TitleID.blendB); changed = true; break;
                case 11: toggleU8(d.TitleID.showLabelText); changed = true; break;
                case 12: cycleU8(d.TitleID.labelFont, delta, LAYOUT_FONT_COUNT); changed = true; break;
                case 13: changeX(d.TitleID.labelX); changed = true; break;
                case 14: changeY(d.TitleID.labelY); changed = true; break;
                case 15: changeColor(d.TitleID.labelColorR); changed = true; break;
                case 16: changeColor(d.TitleID.labelColorG); changed = true; break;
                case 17: changeColor(d.TitleID.labelColorB); changed = true; break;
                case 18: changeColor(d.TitleID.labelBlendR); changed = true; break;
                case 19: changeColor(d.TitleID.labelBlendG); changed = true; break;
                case 20: changeColor(d.TitleID.labelBlendB); changed = true; break;
            }
            break;
        case UI_SUBMENU_REGION:
            switch (itemIdx)
            {
                case 0: toggleU8(d.region.visible); changed = true; break;
                case 1: changeX(d.region.x); changed = true; break;
                case 2: changeY(d.region.y); changed = true; break;
                case 3: cycleU8(d.region.font, delta, LAYOUT_FONT_COUNT); changed = true; break;
                case 4: toggleU8(d.region.trailingDash); changed = true; break;
                case 5: changeColor(d.region.colorR); changed = true; break;
                case 6: changeColor(d.region.colorG); changed = true; break;
                case 7: changeColor(d.region.colorB); changed = true; break;
                case 8: changeColor(d.region.blendR); changed = true; break;
                case 9: changeColor(d.region.blendG); changed = true; break;
                case 10: changeColor(d.region.blendB); changed = true; break;
            }
            break;
        case UI_SUBMENU_CRC:
            switch (itemIdx)
            {
                case 0: toggleU8(d.crc.visible); changed = true; break;
                case 1: changeX(d.crc.x); changed = true; break;
                case 2: changeY(d.crc.y); changed = true; break;
                case 3: cycleU8(d.crc.font, delta, LAYOUT_FONT_COUNT); changed = true; break;
                case 4: changeColor(d.crc.colorR); changed = true; break;
                case 5: changeColor(d.crc.colorG); changed = true; break;
                case 6: changeColor(d.crc.colorB); changed = true; break;
                case 7: changeColor(d.crc.blendR); changed = true; break;
                case 8: changeColor(d.crc.blendG); changed = true; break;
                case 9: changeColor(d.crc.blendB); changed = true; break;
            }
            break;
        case UI_SUBMENU_VERSION:
            switch (itemIdx)
            {
                case 0: toggleU8(d.version.visible); changed = true; break;
                case 1: changeX(d.version.x); changed = true; break;
                case 2: changeY(d.version.y); changed = true; break;
                case 3: cycleU8(d.version.font, delta, LAYOUT_FONT_COUNT); changed = true; break;
                case 4: changeColor(d.version.colorR); changed = true; break;
                case 5: changeColor(d.version.colorG); changed = true; break;
                case 6: changeColor(d.version.colorB); changed = true; break;
                case 7: changeColor(d.version.blendR); changed = true; break;
                case 8: changeColor(d.version.blendG); changed = true; break;
                case 9: changeColor(d.version.blendB); changed = true; break;
            }
            break;
        case UI_SUBMENU_BOXART:
            if (jsonMode)
            {
                switch (itemIdx)
                {
                    case 0: changeX(d.boxArt.x); changed = true; break;
                    case 1: changeY(d.boxArt.y); changed = true; break;
                }
            }
            else
            {
                switch (itemIdx)
                {
                    case 0: toggleU8(d.boxArt.visible); changed = true; break;
                    case 1: changeX(d.boxArt.x); changed = true; break;
                    case 2: changeY(d.boxArt.y); changed = true; break;
                }
            }
            break;
        case UI_SUBMENU_ICON:
            if (jsonMode)
            {
                switch (itemIdx)
                {
                    case 0: changeX(d.icon.x); changed = true; break;
                    case 1: changeY(d.icon.y); changed = true; break;
                    case 2: changeColor(d.themeVisuals.topIconBlendR); changed = true; break;
                    case 3: changeColor(d.themeVisuals.topIconBlendG); changed = true; break;
                    case 4: changeColor(d.themeVisuals.topIconBlendB); changed = true; break;
                    case 5: changeColor(d.themeVisuals.gridIconBlendR); changed = true; break;
                    case 6: changeColor(d.themeVisuals.gridIconBlendG); changed = true; break;
                    case 7: changeColor(d.themeVisuals.gridIconBlendB); changed = true; break;
                    case 8: changeColor(d.themeVisuals.bannerListIconBlendR); changed = true; break;
                    case 9: changeColor(d.themeVisuals.bannerListIconBlendG); changed = true; break;
                    case 10: changeColor(d.themeVisuals.bannerListIconBlendB); changed = true; break;
                }
            }
            else
            {
                switch (itemIdx)
                {
                    case 0: toggleU8(d.icon.visible); changed = true; break;
                    case 1: changeX(d.icon.x); changed = true; break;
                    case 2: changeY(d.icon.y); changed = true; break;
                    case 3: changeColor(d.themeVisuals.topIconBlendR); changed = true; break;
                    case 4: changeColor(d.themeVisuals.topIconBlendG); changed = true; break;
                    case 5: changeColor(d.themeVisuals.topIconBlendB); changed = true; break;
                    case 6: changeColor(d.themeVisuals.gridIconBlendR); changed = true; break;
                    case 7: changeColor(d.themeVisuals.gridIconBlendG); changed = true; break;
                    case 8: changeColor(d.themeVisuals.gridIconBlendB); changed = true; break;
                    case 9: changeColor(d.themeVisuals.bannerListIconBlendR); changed = true; break;
                    case 10: changeColor(d.themeVisuals.bannerListIconBlendG); changed = true; break;
                    case 11: changeColor(d.themeVisuals.bannerListIconBlendB); changed = true; break;
                }
            }
            break;
        case UI_SUBMENU_ROMNAME:
        {
            LayoutElement& selectedRomRow = getSelectedRomRow();
            switch (itemIdx)
            {
                case 0:
                    _romNameSelectedLine = WrapRange(_romNameSelectedLine + delta, 0, 2);
                    break;
                case 1:
                    if (jsonMode) { changeX(selectedRomRow.x); changed = true; }
                    else { toggleU8(selectedRomRow.visible); changed = true; }
                    break;
                case 2:
                    if (jsonMode) { changeY(selectedRomRow.y); changed = true; }
                    else { changeX(selectedRomRow.x); changed = true; }
                    break;
                case 3:
                    if (jsonMode) { changeColor(selectedRomRow.colorR); changed = true; }
                    else { changeY(selectedRomRow.y); changed = true; }
                    break;
                case 4:
                    if (jsonMode) { changeColor(selectedRomRow.colorG); changed = true; }
                    else { cycleU8(selectedRomRow.font, delta, LAYOUT_FONT_COUNT); changed = true; }
                    break;
                case 5:
                    if (jsonMode) { changeColor(selectedRomRow.colorB); changed = true; }
                    else { changeColor(selectedRomRow.colorR); changed = true; }
                    break;
                case 6:
                    if (jsonMode) { changeColor(selectedRomRow.blendR); changed = true; }
                    else { changeColor(selectedRomRow.colorG); changed = true; }
                    break;
                case 7:
                    if (jsonMode) { changeColor(selectedRomRow.blendG); changed = true; }
                    else { changeColor(selectedRomRow.colorB); changed = true; }
                    break;
                case 8:
                    if (jsonMode) { changeColor(selectedRomRow.blendB); changed = true; }
                    else { changeColor(selectedRomRow.blendR); changed = true; }
                    break;
                case 9:
                    if (jsonMode) { changeColor(getSelectedBannerListColor(0)); changed = true; }
                    else { changeColor(selectedRomRow.blendG); changed = true; }
                    break;
                case 10:
                    if (jsonMode) { changeColor(getSelectedBannerListColor(1)); changed = true; }
                    else { changeColor(selectedRomRow.blendB); changed = true; }
                    break;
                case 11:
                    if (!jsonMode) { changeColor(getSelectedBannerListColor(0)); changed = true; }
                    else { changeColor(getSelectedBannerListColor(2)); changed = true; }
                    break;
                case 12:
                    if (!jsonMode) { changeColor(getSelectedBannerListColor(1)); changed = true; }
                    break;
                case 13:
                    if (!jsonMode) { changeColor(getSelectedBannerListColor(2)); changed = true; }
                    break;
            }
            break;
        }
        case UI_SUBMENU_FILENAME:
            if (jsonMode)
            {
                switch (itemIdx)
                {
                    case 0: changeX(d.fileName.x); changed = true; break;
                    case 1: changeY(d.fileName.y); changed = true; break;
                    case 2: changeColor(d.fileName.colorR); changed = true; break;
                    case 3: changeColor(d.fileName.colorG); changed = true; break;
                    case 4: changeColor(d.fileName.colorB); changed = true; break;
                    case 5: changeColor(d.fileName.blendR); changed = true; break;
                    case 6: changeColor(d.fileName.blendG); changed = true; break;
                    case 7: changeColor(d.fileName.blendB); changed = true; break;
                }
            }
            else
            {
                switch (itemIdx)
                {
                    case 0: toggleU8(d.fileName.visible); changed = true; break;
                    case 1: changeX(d.fileName.x); changed = true; break;
                    case 2: changeY(d.fileName.y); changed = true; break;
                    case 3: cycleU8(d.fileName.font, delta, LAYOUT_FONT_COUNT); changed = true; break;
                    case 4: toggleU8(d.fileName.scroll); changed = true; break;
                    case 5: d.fileName.scrollSpeed = (u8)WrapRange((int)d.fileName.scrollSpeed + delta, 1, 20); changed = true; break;
                    case 6: changeColor(d.fileName.colorR); changed = true; break;
                    case 7: changeColor(d.fileName.colorG); changed = true; break;
                    case 8: changeColor(d.fileName.colorB); changed = true; break;
                    case 9: changeColor(d.fileName.blendR); changed = true; break;
                    case 10: changeColor(d.fileName.blendG); changed = true; break;
                    case 11: changeColor(d.fileName.blendB); changed = true; break;
                }
            }
            break;
        case UI_SUBMENU_THEMECOLOR:
            EnsureThemeColorLoaded();
            if (itemIdx == 0) { _themeColorR = WrapRange(_themeColorR + delta, 0, 255); changed = true; }
            if (itemIdx == 1) { _themeColorG = WrapRange(_themeColorG + delta, 0, 255); changed = true; }
            if (itemIdx == 2) { _themeColorB = WrapRange(_themeColorB + delta, 0, 255); changed = true; }
            if (itemIdx == 3) { _themeDarkMode = !_themeDarkMode; changed = true; }
            if (changed)
                _themeColorDirty = true;
            break;
    }

    if (changed)
        ApplyLivePreviewAfterEdit(subMenu);
}

bool LayoutEditorBottomSheetView::GetChoiceListForCurrentFocus(
    ChoiceKind& kind, int& count, int& selectedValue) const
{
    kind = ChoiceKind::None;
    count = 0;
    selectedValue = 0;

    if (_focusRow == kFocusSlot)
    {
        kind = ChoiceKind::Slot;
        count = GetSlotGridTotalRows();
        InitSlotGridFromCurrent();
        selectedValue = _slotGridRow;
        return true;
    }

    if (_focusRow == kFocusSubMenu)
    {
        kind = ChoiceKind::SubMenu;
        count = GetSubMenuCount();
        selectedValue = GetVisibleSubMenuIndex(_currentSubMenu);
        return true;
    }

    if (_focusRow < kFocusItem0)
        return false;

    int itemIdx = _focusRow - kFocusItem0;
    if (itemIdx >= GetSubMenuItemCount(_currentSubMenu))
        return false;

    const LayoutData& d = _layoutService->GetCurrentLayout();
    const bool jsonMode = IsJsonEditingMode();

    switch (_currentSubMenu)
    {
        case UI_SUBMENU_DATETIME1:
            if (itemIdx == 3) { kind = ChoiceKind::Format; count = LAYOUT_FORMAT_COUNT; selectedValue = d.dateTime1.format; return true; }
            if (itemIdx == 4) { kind = ChoiceKind::Separator; count = LAYOUT_SEP_COUNT; selectedValue = d.dateTime1.separator; return true; }
            if (itemIdx == 5) { kind = ChoiceKind::Font; count = LAYOUT_FONT_COUNT; selectedValue = d.dateTime1.font; return true; }
            break;
        case UI_SUBMENU_DATETIME2:
            if (itemIdx == 3) { kind = ChoiceKind::Format; count = LAYOUT_FORMAT_COUNT; selectedValue = d.dateTime2.format; return true; }
            if (itemIdx == 4) { kind = ChoiceKind::Separator; count = LAYOUT_SEP_COUNT; selectedValue = d.dateTime2.separator; return true; }
            if (itemIdx == 5) { kind = ChoiceKind::Font; count = LAYOUT_FONT_COUNT; selectedValue = d.dateTime2.font; return true; }
            break;
        case UI_SUBMENU_USERNAME:
            if (itemIdx == 3) { kind = ChoiceKind::Font; count = LAYOUT_FONT_COUNT; selectedValue = d.username.font; return true; }
            break;
        case UI_SUBMENU_GAME_TITLE:
            if (itemIdx == 3) { kind = ChoiceKind::Font; count = LAYOUT_FONT_COUNT; selectedValue = d.gameTitle.font; return true; }
            break;
        case UI_SUBMENU_PREFIX:
            if (itemIdx == 3) { kind = ChoiceKind::Font; count = LAYOUT_FONT_COUNT; selectedValue = d.prefix.font; return true; }
            if (itemIdx == 5) { kind = ChoiceKind::PrefixGbaMode; count = LAYOUT_PREFIX_GBA_COUNT; selectedValue = d.prefix.gbaPrefixMode; return true; }
            if (itemIdx == 6) { kind = ChoiceKind::PrefixNtrMode; count = LAYOUT_PREFIX_NTR_COUNT; selectedValue = d.prefix.ntrPrefixMode; return true; }
            if (itemIdx == 7) { kind = ChoiceKind::PrefixTwlMode; count = LAYOUT_PREFIX_TWL_COUNT; selectedValue = d.prefix.twlPrefixMode; return true; }
            break;
        case UI_SUBMENU_TITLE_ID:
            if (itemIdx == 3) { kind = ChoiceKind::Font; count = LAYOUT_FONT_COUNT; selectedValue = d.TitleID.font; return true; }
            if (itemIdx == 12) { kind = ChoiceKind::Font; count = LAYOUT_FONT_COUNT; selectedValue = d.TitleID.labelFont; return true; }
            break;
        case UI_SUBMENU_REGION:
            if (itemIdx == 3) { kind = ChoiceKind::Font; count = LAYOUT_FONT_COUNT; selectedValue = d.region.font; return true; }
            break;
        case UI_SUBMENU_CRC:
            if (itemIdx == 3) { kind = ChoiceKind::Font; count = LAYOUT_FONT_COUNT; selectedValue = d.crc.font; return true; }
            break;
        case UI_SUBMENU_VERSION:
            if (itemIdx == 3) { kind = ChoiceKind::Font; count = LAYOUT_FONT_COUNT; selectedValue = d.version.font; return true; }
            break;
        case UI_SUBMENU_ROMNAME:
            if (!jsonMode && itemIdx == 4)
            {
                kind = ChoiceKind::Font;
                count = LAYOUT_FONT_COUNT;
                selectedValue = (_romNameSelectedLine == 0) ? d.romNameRow1.font
                    : (_romNameSelectedLine == 1 ? d.romNameRow2.font : d.romNameRow3.font);
                return true;
            }
            break;
        case UI_SUBMENU_FILENAME:
            if (!jsonMode && itemIdx == 3) { kind = ChoiceKind::Font; count = LAYOUT_FONT_COUNT; selectedValue = d.fileName.font; return true; }
            break;
    }

    return false;
}

const char* LayoutEditorBottomSheetView::GetChoiceLabel(ChoiceKind kind, int choiceIdx) const
{
    switch (kind)
    {
        case ChoiceKind::Slot:
        {
            static char slotLabel[32];
            if (IsSlotGridThemeBinRow(choiceIdx))
            {
                mini_snprintf(slotLabel, sizeof(slotLabel), "T (Theme)");
            }
            else if (IsSlotGridThemeJsonRow(choiceIdx))
            {
                mini_snprintf(slotLabel, sizeof(slotLabel), "J (Json)");
            }
            else
            {
                int base = choiceIdx * kSlotGridCols + 1;
                mini_snprintf(slotLabel, sizeof(slotLabel), "  %d    %d    %d", base, base + 1, base + 2);
            }
            return slotLabel;
        }
        case ChoiceKind::SubMenu:
            return GetSubMenuName(GetVisibleSubMenuAt(choiceIdx));
        case ChoiceKind::Format:
            return (u32)choiceIdx < LAYOUT_FORMAT_COUNT ? kLayoutFormatNames[choiceIdx] : "";
        case ChoiceKind::Separator:
            return (u32)choiceIdx < LAYOUT_SEP_COUNT ? kLayoutSeparatorNames[choiceIdx] : "";
        case ChoiceKind::Font:
            return (u32)choiceIdx < LAYOUT_FONT_COUNT ? kLayoutFontNames[choiceIdx] : "";
        case ChoiceKind::PrefixGbaMode:
            return (u32)choiceIdx < LAYOUT_PREFIX_GBA_COUNT ? kLayoutPrefixGbaModeNames[choiceIdx] : "";
        case ChoiceKind::PrefixNtrMode:
            return (u32)choiceIdx < LAYOUT_PREFIX_NTR_COUNT ? kLayoutPrefixNtrModeNames[choiceIdx] : "";
        case ChoiceKind::PrefixTwlMode:
            return (u32)choiceIdx < LAYOUT_PREFIX_TWL_COUNT ? kLayoutPrefixTwlModeNames[choiceIdx] : "";
        default:
            return "";
    }
}

void LayoutEditorBottomSheetView::ApplyChoiceValue(ChoiceKind kind, int valueIdx)
{
    LayoutData& d = _layoutService->GetCurrentLayoutMutable();
    const bool jsonMode = IsJsonEditingMode();

    if (kind == ChoiceKind::Slot)
    {
        if (IsSlotGridThemeBinRow(_slotGridRow))
        {
            const bool hadThemeLayout = _layoutService->ThemeLayoutFileExists(_appliedThemeName.GetString());

            if (hadThemeLayout && _layoutService->LoadThemeLayout(_appliedThemeName.GetString()))
            {
                LOG_DEBUG("LayoutEditor: loaded theme layout from '%s'\n", _appliedThemeName.GetString());
            }
            else if (_layoutService->LoadThemeDefaults(_appliedThemeName.GetString()))
            {
                _layoutService->SaveThemeLayout(_appliedThemeName.GetString());
                LOG_DEBUG("LayoutEditor: created new theme layout from theme defaults for '%s'\n", _appliedThemeName.GetString());
            }
            else
            {
                _layoutService->ResetCurrentSlot();
                _layoutService->SaveThemeLayout(_appliedThemeName.GetString());
                LOG_DEBUG("LayoutEditor: created fallback theme layout for '%s'\n", _appliedThemeName.GetString());
            }
        }
        else if (IsSlotGridThemeJsonRow(_slotGridRow))
        {
            if (_layoutService->LoadThemeDefaults(_appliedThemeName.GetString()))
            {
                LOG_DEBUG("LayoutEditor: loaded theme json defaults for '%s'\n", _appliedThemeName.GetString());
            }
            else
            {
                _layoutService->ResetCurrentSlot();
                LOG_DEBUG("LayoutEditor: failed to load theme json defaults for '%s', using built-in defaults\n", _appliedThemeName.GetString());
            }
            CaptureJsonBaseline();
        }
        else
        {
            int slot = _slotGridRow * kSlotGridCols + _slotGridCol + 1;
            _layoutService->SetCurrentSlot((u32)slot);
        }
        ClampCurrentSubMenu();
        EnsureItemFocusVisible();
        ClampItemScroll();
        return;
    }

    if (kind == ChoiceKind::SubMenu)
    {
        _currentSubMenu = GetVisibleSubMenuAt(valueIdx);
        EnsureItemFocusVisible();
        ClampItemScroll();
        return;
    }

    if (_choiceTargetIdx < 0)
        return;

    switch (_currentSubMenu)
    {
        case UI_SUBMENU_DATETIME1:
            if (_choiceTargetIdx == 3 && kind == ChoiceKind::Format) d.dateTime1.format = (u8)valueIdx;
            if (_choiceTargetIdx == 4 && kind == ChoiceKind::Separator) d.dateTime1.separator = (u8)valueIdx;
            if (_choiceTargetIdx == 5 && kind == ChoiceKind::Font) d.dateTime1.font = (u8)valueIdx;
            break;
        case UI_SUBMENU_DATETIME2:
            if (_choiceTargetIdx == 3 && kind == ChoiceKind::Format) d.dateTime2.format = (u8)valueIdx;
            if (_choiceTargetIdx == 4 && kind == ChoiceKind::Separator) d.dateTime2.separator = (u8)valueIdx;
            if (_choiceTargetIdx == 5 && kind == ChoiceKind::Font) d.dateTime2.font = (u8)valueIdx;
            break;
        case UI_SUBMENU_USERNAME:
            if (_choiceTargetIdx == 3 && kind == ChoiceKind::Font) d.username.font = (u8)valueIdx;
            break;
        case UI_SUBMENU_GAME_TITLE:
            if (_choiceTargetIdx == 3 && kind == ChoiceKind::Font) d.gameTitle.font = (u8)valueIdx;
            break;
        case UI_SUBMENU_PREFIX:
            if (_choiceTargetIdx == 3 && kind == ChoiceKind::Font) d.prefix.font = (u8)valueIdx;
            if (_choiceTargetIdx == 5 && kind == ChoiceKind::PrefixGbaMode) d.prefix.gbaPrefixMode = (u8)valueIdx;
            if (_choiceTargetIdx == 6 && kind == ChoiceKind::PrefixNtrMode) d.prefix.ntrPrefixMode = (u8)valueIdx;
            if (_choiceTargetIdx == 7 && kind == ChoiceKind::PrefixTwlMode) d.prefix.twlPrefixMode = (u8)valueIdx;
            break;
        case UI_SUBMENU_TITLE_ID:
            if (_choiceTargetIdx == 3 && kind == ChoiceKind::Font) d.TitleID.font = (u8)valueIdx;
            if (_choiceTargetIdx == 12 && kind == ChoiceKind::Font) d.TitleID.labelFont = (u8)valueIdx;
            break;
        case UI_SUBMENU_REGION:
            if (_choiceTargetIdx == 3 && kind == ChoiceKind::Font) d.region.font = (u8)valueIdx;
            break;
        case UI_SUBMENU_CRC:
            if (_choiceTargetIdx == 3 && kind == ChoiceKind::Font) d.crc.font = (u8)valueIdx;
            break;
        case UI_SUBMENU_VERSION:
            if (_choiceTargetIdx == 3 && kind == ChoiceKind::Font) d.version.font = (u8)valueIdx;
            break;
        case UI_SUBMENU_ROMNAME:
            if (!jsonMode && _choiceTargetIdx == 4 && kind == ChoiceKind::Font)
            {
                if (_romNameSelectedLine == 0) d.romNameRow1.font = (u8)valueIdx;
                else if (_romNameSelectedLine == 1) d.romNameRow2.font = (u8)valueIdx;
                else d.romNameRow3.font = (u8)valueIdx;
            }
            break;
        case UI_SUBMENU_FILENAME:
            if (!jsonMode && _choiceTargetIdx == 3 && kind == ChoiceKind::Font) d.fileName.font = (u8)valueIdx;
            break;
    }

    if (jsonMode)
        ApplyLivePreviewAfterEdit(_currentSubMenu);
}

void LayoutEditorBottomSheetView::BeginChoice(
    ChoiceKind kind, int count, int selectedValue, int targetIdx)
{
    if (count <= 0)
        return;

    _isChoosing = true;
    _focusBeforeChoice = _focusRow;
    _choiceKind = kind;
    _choiceCount = count;
    _choiceSelected = selectedValue;
    if (_choiceSelected < 0) _choiceSelected = 0;
    if (_choiceSelected >= _choiceCount) _choiceSelected = _choiceCount - 1;

    _choiceScroll = 0;
    if (_choiceCount > kNumVisibleItems)
    {
        _choiceScroll = _choiceSelected - (kNumVisibleItems / 2);
        if (_choiceScroll < 0) _choiceScroll = 0;
        int maxScroll = _choiceCount - kNumVisibleItems;
        if (_choiceScroll > maxScroll) _choiceScroll = maxScroll;
    }

    _choiceTargetIdx = targetIdx;
}

void LayoutEditorBottomSheetView::CancelChoice()
{
    _isChoosing = false;
    _choiceKind = ChoiceKind::None;
    _choiceCount = 0;
    _choiceSelected = 0;
    _choiceScroll = 0;
    _choiceTargetIdx = -1;
    _focusRow = _focusBeforeChoice;
}

void LayoutEditorBottomSheetView::ConfirmChoice()
{
    if (!_isChoosing)
        return;

    ApplyChoiceValue(_choiceKind, _choiceSelected);

    _isChoosing = false;
    _choiceKind = ChoiceKind::None;
    _choiceCount = 0;
    _choiceSelected = 0;
    _choiceScroll = 0;
    _choiceTargetIdx = -1;
    _focusRow = _focusBeforeChoice;
}

void LayoutEditorBottomSheetView::ClampItemScroll()
{
    int totalVisualRows = 2 + GetSubMenuItemCount(_currentSubMenu);
    int maxScroll = totalVisualRows - kNumVisibleItems;
    if (maxScroll < 0) maxScroll = 0;
    if (_itemScrollOffset < 0) _itemScrollOffset = 0;
    if (_itemScrollOffset > maxScroll) _itemScrollOffset = maxScroll;
}

void LayoutEditorBottomSheetView::UpdateAllLabels()
{
    EnsureItemFocusVisible();

    _titleLabel.SetText("Layout Editor");
    _titleLabel.SetPosition(LE_TITLE_X, _position.y + LE_TITLE_Y);
    _subMenuLabel.SetPosition(96, _position.y + LE_TITLE_Y + 1);
    _subMenuLabel.SetText(GetSubMenuName(_currentSubMenu));

    if (_isChoosing)
    {
        switch (_choiceKind)
        {
            case ChoiceKind::Slot: _titleLabel.SetText("Select Slot"); break;
            case ChoiceKind::SubMenu: _titleLabel.SetText("Select Menu"); break;
            case ChoiceKind::Format: _titleLabel.SetText("Select Format"); break;
            case ChoiceKind::Separator: _titleLabel.SetText("Select Separator"); break;
            case ChoiceKind::Font: _titleLabel.SetText("Select Font"); break;
            case ChoiceKind::PrefixGbaMode: _titleLabel.SetText("Select GBA Prefix"); break;
            case ChoiceKind::PrefixNtrMode: _titleLabel.SetText("Select NTR Prefix"); break;
            case ChoiceKind::PrefixTwlMode: _titleLabel.SetText("Select TWL Prefix"); break;
            default: _titleLabel.SetText("Select Value"); break;
        }

        _slotLabel.SetText("");
        _saveLabel.SetText("");
        _resetLabel.SetText("");
        _resetMenuLabel.SetText("");
        _subMenuLabel.SetText("");

        const int localFocus = _choiceSelected - _choiceScroll;

        for (int visRow = 0; visRow < kNumVisibleItems; visRow++)
        {
            int choiceIdx = _choiceScroll + visRow;
            bool rowFocused = (visRow == localFocus);
            int xOffset = rowFocused ? LE_FOCUS_OFFSET_X : 0;

            Label2DView* nameLabel = GetItemNameLabel(visRow);
            Label2DView* valueLabel = GetItemValueLabel(visRow);
            int rowY = _position.y + LE_ITEM_Y0_SUBMENU + visRow * LE_ITEM_YSTEP;

            if (choiceIdx < _choiceCount)
            {
                nameLabel->SetText("");

                if (_choiceKind == ChoiceKind::Slot && !IsSlotGridSingleColumnRow(choiceIdx) && choiceIdx < kSlotGridRows)
                {
                    static char gridBuf[48];
                    int base = choiceIdx * kSlotGridCols + 1;
                    if (rowFocused)
                    {
                        char c0[6], c1[6], c2[6];
                        mini_snprintf(c0, sizeof(c0), _slotGridCol == 0 ? "[%d]" : " %d ", base);
                        mini_snprintf(c1, sizeof(c1), _slotGridCol == 1 ? "[%d]" : " %d ", base + 1);
                        mini_snprintf(c2, sizeof(c2), _slotGridCol == 2 ? "[%d]" : " %d ", base + 2);
                        mini_snprintf(gridBuf, sizeof(gridBuf), "%s    %s    %s", c0, c1, c2);
                    }
                    else
                    {
                        mini_snprintf(gridBuf, sizeof(gridBuf), " %d      %d      %d ", base, base + 1, base + 2);
                    }
                    valueLabel->SetText(gridBuf);
                }
                else
                {
                    valueLabel->SetText(GetChoiceLabel(_choiceKind, choiceIdx));
                }
            }
            else
            {
                nameLabel->SetText("");
                valueLabel->SetText("");
            }

            if (_choiceKind == ChoiceKind::Slot)
            {
                nameLabel->SetPosition(LE_ITEMNAME_X, rowY);
                valueLabel->SetPosition(LE_ITEMNAME_X, rowY);
            }
            else
            {
                nameLabel->SetPosition(LE_ITEMNAME_X + xOffset, rowY);
                valueLabel->SetPosition(LE_ITEMVALUE_X + xOffset, rowY);
            }
        }

        _scrollHintLabel.SetText("");
        _scrollHintLabel.SetPosition(LE_HINT_X, _position.y + LE_HINT_Y);
        return;
    }

    _slotLabel.SetText("");
    _saveLabel.SetText("");
    _resetLabel.SetText("");
    _resetMenuLabel.SetText("");
    _subMenuLabel.SetText(GetSubMenuName(_currentSubMenu));

    int topVisRow = -1;
    if (_itemScrollOffset <= 0)
        topVisRow = -_itemScrollOffset;

    if (topVisRow >= 0 && topVisRow < kNumVisibleItems)
    {
        int rowY = _position.y + LE_ITEM_Y0_SUBMENU + topVisRow * LE_ITEM_YSTEP;
        char slotBuf[16];
        if (_layoutService->IsUsingThemeJsonLayout())
            mini_snprintf(slotBuf, sizeof(slotBuf), _focusRow == kFocusSlot ? "[J]" : "J");
        else if (_layoutService->IsUsingThemeBinLayout())
            mini_snprintf(slotBuf, sizeof(slotBuf), _focusRow == kFocusSlot ? "[T]" : "T");
        else
            mini_snprintf(slotBuf, sizeof(slotBuf), _focusRow == kFocusSlot ? "[%u]" : "%u", _layoutService->GetCurrentSlot());

        _slotLabel.SetText(slotBuf);
        _saveLabel.SetText(_focusRow == kFocusSave ? "[Save]" : "Save");
        _resetLabel.SetText(_focusRow == kFocusReset ? "[Reset]" : "Reset");
        _resetMenuLabel.SetText(_focusRow == kFocusResetMenu ? "[Reset Menu]" : "Reset Menu");

        _slotLabel.SetPosition(LE_SLOT_X, rowY);
        _saveLabel.SetPosition(LE_SAVE_X, rowY);
        _resetLabel.SetPosition(LE_RESET_X, rowY);
        _resetMenuLabel.SetPosition(LE_RESET_MENU_X, rowY);
    }

    const int itemCount = GetSubMenuItemCount(_currentSubMenu);
    const int totalCount = 2 + itemCount;
    for (int visRow = 0; visRow < kNumVisibleItems; visRow++)
    {
        int rowIdx = _itemScrollOffset + visRow;
        bool rowFocused = false;
        if (rowIdx == 1)
            rowFocused = (_focusRow == kFocusSubMenu);
        else if (rowIdx >= 2)
            rowFocused = (_focusRow == (kFocusItem0 + (rowIdx - 2)));
        int xOffset = rowFocused ? LE_FOCUS_OFFSET_X : 0;

        Label2DView* nameLabel = GetItemNameLabel(visRow);
        Label2DView* valueLabel = GetItemValueLabel(visRow);
        int rowY = _position.y + LE_ITEM_Y0_SUBMENU + visRow * LE_ITEM_YSTEP;
        nameLabel->SetHorizontalAlignment(Alignment::Start);
        valueLabel->SetHorizontalAlignment(Alignment::Start);

        if (rowIdx < totalCount)
        {
            if (rowIdx == 0)
            {
                nameLabel->SetText("");
                valueLabel->SetText("");
            }
            else if (rowIdx == 1)
            {
                nameLabel->SetText("");
                char menuBuf[32];
                mini_snprintf(menuBuf, sizeof(menuBuf), rowFocused ? "[%s]" : "%s", GetSubMenuName(_currentSubMenu));
                valueLabel->SetText(menuBuf);
                valueLabel->SetHorizontalAlignment(Alignment::Start);
                valueLabel->SetPosition(LE_ITEMNAME_X + xOffset, rowY);
                nameLabel->SetPosition(LE_ITEMNAME_X, rowY); 
                continue;
            }
            else
            {
                int itemIdx = rowIdx - 2;
                int indent = GetChildIndentX(_currentSubMenu, itemIdx);
                nameLabel->SetText(GetItemName(_currentSubMenu, itemIdx));
                char vbuf[28];
                GetItemValueText(_currentSubMenu, itemIdx, vbuf, sizeof(vbuf));
                valueLabel->SetText(vbuf);
                nameLabel->SetPosition(LE_ITEMNAME_X + indent + xOffset, rowY);
                valueLabel->SetPosition(LE_ITEMVALUE_X + xOffset, rowY);
                continue;
            }
        }
        else
        {
            nameLabel->SetText("");
            valueLabel->SetText("");
        }

        nameLabel->SetPosition(LE_ITEMNAME_X + xOffset, rowY);
        valueLabel->SetPosition(LE_ITEMVALUE_X + xOffset, rowY);
    }

    _scrollHintLabel.SetPosition(LE_HINT_X, _position.y + LE_HINT_Y);
}

void LayoutEditorBottomSheetView::Update()
{
    BottomSheetView::Update();
    UpdateAllLabels();
}

void LayoutEditorBottomSheetView::Draw(GraphicsContext& graphicsContext)
{
    graphicsContext.SetClipArea(GetBounds());
    u32 oldPrio = graphicsContext.SetPriority(1);
    {
        auto bgColor = _materialColorScheme->GetColor(md::sys::color::surfaceContainerLow);
        auto fgNormal = _materialColorScheme->onSurfaceVariant;
        auto fgTitle = _materialColorScheme->onSurface;
        auto bgFocused = _materialColorScheme->GetColor(md::sys::color::secondaryContainer);
        auto fgFocused = _materialColorScheme->GetColor(md::sys::color::onSecondaryContainer);

        _titleLabel.SetBackgroundColor(bgColor);
        _titleLabel.SetForegroundColor(fgTitle);

        _slotLabel.SetBackgroundColor(_focusRow == kFocusSlot && !_isChoosing ? bgFocused : bgColor);
        _slotLabel.SetForegroundColor(_focusRow == kFocusSlot && !_isChoosing ? fgFocused : fgNormal);

        _saveLabel.SetBackgroundColor(_focusRow == kFocusSave && !_isChoosing ? bgFocused : bgColor);
        _saveLabel.SetForegroundColor(_focusRow == kFocusSave && !_isChoosing ? fgFocused : fgNormal);

        _resetLabel.SetBackgroundColor(_focusRow == kFocusReset && !_isChoosing ? bgFocused : bgColor);
        _resetLabel.SetForegroundColor(_focusRow == kFocusReset && !_isChoosing ? fgFocused : fgNormal);

        _resetMenuLabel.SetBackgroundColor(_focusRow == kFocusResetMenu && !_isChoosing ? bgFocused : bgColor);
        _resetMenuLabel.SetForegroundColor(_focusRow == kFocusResetMenu && !_isChoosing ? fgFocused : fgNormal);

        _subMenuLabel.SetBackgroundColor(bgColor);
        _subMenuLabel.SetForegroundColor(fgNormal);

        int count = _isChoosing ? _choiceCount : (2 + GetSubMenuItemCount(_currentSubMenu));
        int localFocus = _isChoosing ? (_choiceSelected - _choiceScroll) : -1;
        auto headerBg = _materialColorScheme->surfaceContainerHighest;
        for (int visRow = 0; visRow < kNumVisibleItems; visRow++)
        {
            int rowIdx = (_isChoosing ? _choiceScroll : _itemScrollOffset) + visRow;
            bool rowFocused = false;
            if (_isChoosing)
                rowFocused = (visRow == localFocus) && (rowIdx < count);
            else
            {
                if (rowIdx == 0)
                    rowFocused = (_focusRow <= kFocusResetMenu) && (rowIdx < count);
                else if (rowIdx == 1)
                    rowFocused = (_focusRow == kFocusSubMenu) && (rowIdx < count);
                else
                    rowFocused = (_focusRow == (kFocusItem0 + (rowIdx - 2))) && (rowIdx < count);
            }

            bool isGroupHeader = !_isChoosing && rowIdx >= 2 && rowIdx < count
                && IsNonFocusableItem(_currentSubMenu, rowIdx - 2);

            Label2DView* nameLabel = GetItemNameLabel(visRow);
            Label2DView* valueLabel = GetItemValueLabel(visRow);

            auto rowBg = rowFocused ? bgFocused : (isGroupHeader ? headerBg : bgColor);
            auto rowFg = rowFocused ? fgFocused : (isGroupHeader ? fgTitle : fgNormal);

            nameLabel->SetBackgroundColor(rowBg);
            nameLabel->SetForegroundColor(rowFg);
            valueLabel->SetBackgroundColor(rowBg);
            valueLabel->SetForegroundColor(rowFg);
        }

        _scrollHintLabel.SetBackgroundColor(bgColor);
        _scrollHintLabel.SetForegroundColor(fgNormal);

        BottomSheetView::Draw(graphicsContext);
    }
    graphicsContext.SetPriority(oldPrio);
    graphicsContext.ResetClipArea();
}

bool LayoutEditorBottomSheetView::HandleInput(
    const InputProvider& inputProvider, FocusManager& /*focusManager*/)
{
    _holdLeft = inputProvider.Current(InputKey::DpadLeft) ? (u16)std::min<int>(0xFFFF, _holdLeft + 1) : 0;
    _holdRight = inputProvider.Current(InputKey::DpadRight) ? (u16)std::min<int>(0xFFFF, _holdRight + 1) : 0;
    _holdUp = inputProvider.Current(InputKey::DpadUp) ? (u16)std::min<int>(0xFFFF, _holdUp + 1) : 0;
    _holdDown = inputProvider.Current(InputKey::DpadDown) ? (u16)std::min<int>(0xFFFF, _holdDown + 1) : 0;

    bool upPressed = inputProvider.Triggered(InputKey::DpadUp)
        || (_holdUp >= 18 && (_holdUp % 4) == 0);
    bool downPressed = inputProvider.Triggered(InputKey::DpadDown)
        || (_holdDown >= 18 && (_holdDown % 4) == 0);
    bool leftPressed = inputProvider.Triggered(InputKey::DpadLeft)
        || (_holdLeft >= 18 && (_holdLeft % 3) == 0);
    bool rightPressed = inputProvider.Triggered(InputKey::DpadRight)
        || (_holdRight >= 18 && (_holdRight % 3) == 0);

    if (_isChoosing)
    {
        if (_choiceKind == ChoiceKind::Slot)
        {
            if (upPressed)
            {
                if (_slotGridRow > 0)
                {
                    _slotGridRow--;
                    if (_slotGridCol >= kSlotGridCols)
                        _slotGridCol = kSlotGridCols - 1;
                    if (IsSlotGridSingleColumnRow(_slotGridRow))
                        _slotGridCol = 0;
                }
                _choiceSelected = _slotGridRow;
                if (_choiceSelected < _choiceScroll)
                    _choiceScroll = _choiceSelected;
                return true;
            }
            else if (downPressed)
            {
                int maxRow = GetSlotGridTotalRows() - 1;
                if (_slotGridRow < maxRow)
                {
                    _slotGridRow++;
                    if (IsSlotGridSingleColumnRow(_slotGridRow))
                        _slotGridCol = 0;
                }
                _choiceSelected = _slotGridRow;
                if (_choiceSelected >= _choiceScroll + kNumVisibleItems)
                    _choiceScroll = _choiceSelected - (kNumVisibleItems - 1);
                return true;
            }
            else if (leftPressed)
            {
                if (!IsSlotGridSingleColumnRow(_slotGridRow) && _slotGridCol > 0)
                    _slotGridCol--;
                return true;
            }
            else if (rightPressed)
            {
                if (!IsSlotGridSingleColumnRow(_slotGridRow) && _slotGridCol < kSlotGridCols - 1)
                    _slotGridCol++;
                return true;
            }

            if (inputProvider.Triggered(InputKey::B))
            {
                CancelChoice();
                return true;
            }

            if (inputProvider.Triggered(InputKey::A))
            {
                ConfirmChoice();
                return true;
            }

            return false;
        }

        // Normal list choice navigation
        if (upPressed)
        {
            if (_choiceSelected > 0)
                _choiceSelected--;
            if (_choiceSelected < _choiceScroll)
                _choiceScroll = _choiceSelected;
            return true;
        }
        else if (downPressed)
        {
            if (_choiceSelected < _choiceCount - 1)
                _choiceSelected++;
            if (_choiceSelected >= _choiceScroll + kNumVisibleItems)
                _choiceScroll = _choiceSelected - (kNumVisibleItems - 1);
            return true;
        }

        if (inputProvider.Triggered(InputKey::B))
        {
            CancelChoice();
            return true;
        }

        if (inputProvider.Triggered(InputKey::A))
        {
            ConfirmChoice();
            return true;
        }

        return false;
    }

    if (inputProvider.Triggered(InputKey::B))
    {
        _controller->HideLayoutEditor();
        return true;
    }

    if (inputProvider.Triggered(InputKey::L | InputKey::R))
    {
        int delta = inputProvider.Triggered(InputKey::R) ? 1 : -1;
        int visibleIndex = GetVisibleSubMenuIndex(_currentSubMenu);
        visibleIndex = ClampInt(visibleIndex + delta, 0, GetSubMenuCount() - 1);
        _currentSubMenu = GetVisibleSubMenuAt(visibleIndex);
        _focusRow = kFocusSubMenu;
        ClampItemScroll();
        EnsureItemFocusVisible();
        return true;
    }

    bool consumed = false;
    auto focusToVisualRow = [&](int focusRow) -> int
    {
        if (focusRow <= kFocusResetMenu)
            return 0;
        if (focusRow == kFocusSubMenu)
            return 1;
        return 2 + (focusRow - kFocusItem0);
    };
    auto visualRowToFocus = [&](int visualRow) -> int
    {
        if (visualRow <= 0)
            return _topActionFocus;
        if (visualRow == 1)
            return kFocusSubMenu;
        return kFocusItem0 + (visualRow - 2);
    };
    auto isRowFocusable = [&](int rowIdx) -> bool
    {
        if (rowIdx < 0)
            return false;
        int totalRows = 2 + GetSubMenuItemCount(_currentSubMenu);
        if (rowIdx >= totalRows)
            return false;
        if (rowIdx <= 1)
            return true;
        return !IsNonFocusableItem(_currentSubMenu, rowIdx - 2);
    };

    if (upPressed)
    {
        int currentVisual = focusToVisualRow(_focusRow);
        for (int row = currentVisual - 1; row >= 0; --row)
        {
            if (isRowFocusable(row))
            {
                _focusRow = visualRowToFocus(row);
                EnsureItemFocusVisible();
                break;
            }
        }

        consumed = true;
    }
    else if (downPressed)
    {
        int currentVisual = focusToVisualRow(_focusRow);
        int totalRows = 2 + GetSubMenuItemCount(_currentSubMenu);
        for (int row = currentVisual + 1; row < totalRows; ++row)
        {
            if (isRowFocusable(row))
            {
                _focusRow = visualRowToFocus(row);
                EnsureItemFocusVisible();
                break;
            }
        }

        consumed = true;
    }

    if (leftPressed || rightPressed)
    {
        bool right = rightPressed;
        int step = right ? GetHoldAccelerationStep(_holdRight) : GetHoldAccelerationStep(_holdLeft);
        int delta = right ? step : -step;

        if (_focusRow <= kFocusResetMenu)
        {
            _focusRow = ClampInt(_focusRow + (delta > 0 ? 1 : -1), kFocusSlot, kFocusResetMenu);
            _topActionFocus = _focusRow;
            consumed = true;
        }
        else if (_focusRow == kFocusSubMenu)
        {
            int visibleIndex = GetVisibleSubMenuIndex(_currentSubMenu);
            visibleIndex = ClampInt(visibleIndex + (delta > 0 ? 1 : -1), 0, GetSubMenuCount() - 1);
            _currentSubMenu = GetVisibleSubMenuAt(visibleIndex);
            ClampItemScroll();
            EnsureItemFocusVisible();
            consumed = true;
        }
        else
        {
            int itemIdx = _focusRow - kFocusItem0;
            int count = GetSubMenuItemCount(_currentSubMenu);
            if (itemIdx < count)
            {
                if (!IsNonFocusableItem(_currentSubMenu, itemIdx))
                {
                    ChangeItemValue(_currentSubMenu, itemIdx, delta);
                    consumed = true;
                }
            }
        }
    }

    if (inputProvider.Triggered(InputKey::A))
    {
        if (_focusRow == kFocusSave)
        {
            bool layoutSavedOk = true;
            bool themeColorSavedOk = true;

            if (_layoutService->IsUsingThemeJsonLayout())
            {
                layoutSavedOk = _layoutService->SaveThemeJsonLayout(_appliedThemeName.GetString());
                if (layoutSavedOk)
                {
                    LOG_DEBUG("LayoutEditor: saved layout to theme json '%s'\n", _appliedThemeName.GetString());
                }
                else
                {
                    LOG_DEBUG("LayoutEditor: failed to save layout to theme json '%s'\n", _appliedThemeName.GetString());
                }
            }
            else if (_layoutService->IsUsingThemeBinLayout())
            {
                layoutSavedOk = _layoutService->SaveThemeLayout(_appliedThemeName.GetString());
                if (layoutSavedOk)
                {
                    LOG_DEBUG("LayoutEditor: saved layout to theme '%s'\n", _appliedThemeName.GetString());
                }
                else
                {
                    LOG_DEBUG("LayoutEditor: failed to save layout to theme '%s'\n", _appliedThemeName.GetString());
                }
            }
            else
            {
                _layoutService->SaveCurrentSlot();
            }

            if (_themeColorDirty)
            {
                themeColorSavedOk = SaveThemeColorToFile();
                if (themeColorSavedOk)
                {
                    if (_themePreviewApplied && _materialColorScheme != nullptr)
                    {
                        _originalMaterialColorScheme = *const_cast<MaterialColorScheme*>(_materialColorScheme);
                        _themePreviewApplied = false;
                    }
                    _themeColorDirty = false;
                }
            }
            else if (_themePreviewApplied && _materialColorScheme != nullptr)
            {
                _originalMaterialColorScheme = *const_cast<MaterialColorScheme*>(_materialColorScheme);
                _themePreviewApplied = false;
            }

            if (_layoutService->IsUsingThemeJsonLayout() && layoutSavedOk && themeColorSavedOk)
                CaptureJsonBaseline();

            consumed = true;
        }
        else if (_focusRow == kFocusReset)
        {
            if (_layoutService->IsUsingThemeJsonLayout())
            {
                const bool hadPreview = _themePreviewApplied;
                if (hadPreview)
                    RestoreThemeColorPreview();

                if (_jsonBaselineCaptured)
                {
                    _layoutService->GetCurrentLayoutMutable() = _jsonBaselineLayout;
                    _themeColorLoaded = true;
                    _themeColorR = _jsonBaselineThemeColorR;
                    _themeColorG = _jsonBaselineThemeColorG;
                    _themeColorB = _jsonBaselineThemeColorB;
                    _themeDarkMode = _jsonBaselineDarkMode;
                    _themeColorDirty = false;
                    if (hadPreview)
                        ApplyThemeColorPreview();
                }
            }
            else if (_layoutService->IsUsingThemeBinLayout())
            {
                LayoutData themeDefaults;
                if (_layoutService->BuildThemeDefaults(_appliedThemeName.GetString(), themeDefaults))
                {
                    _layoutService->GetCurrentLayoutMutable() = themeDefaults;
                }
                else
                {
                    _layoutService->ResetCurrentSlot();
                }
            }
            else
            {
                _layoutService->ResetCurrentSlot();
            }

            if (_themeColorDirty && !_layoutService->IsUsingThemeJsonLayout())
            {
                RestoreThemeColorPreview();
                _themeColorDirty = false;
                _themeColorLoaded = false;
                EnsureThemeColorLoaded();
            }
            consumed = true;
        }
        else if (_focusRow == kFocusResetMenu)
        {
            if (_currentSubMenu == UI_SUBMENU_THEMECOLOR)
            {
                if (_layoutService->IsUsingThemeJsonLayout() && _jsonBaselineCaptured)
                {
                    const bool hadPreview = _themePreviewApplied;
                    if (hadPreview)
                        RestoreThemeColorPreview();
                    _themeColorLoaded = true;
                    _themeColorR = _jsonBaselineThemeColorR;
                    _themeColorG = _jsonBaselineThemeColorG;
                    _themeColorB = _jsonBaselineThemeColorB;
                    _themeDarkMode = _jsonBaselineDarkMode;
                    _themeColorDirty = false;
                    if (hadPreview)
                        ApplyThemeColorPreview();
                }
                else
                {
                    if (_themePreviewApplied)
                        RestoreThemeColorPreview();
                    _themeColorDirty = false;
                    _themeColorLoaded = false;
                    EnsureThemeColorLoaded();
                }
            }
            else
            {
                LayoutData defaults = LayoutData_Default();
                if (_layoutService->IsUsingThemeJsonLayout() && _jsonBaselineCaptured)
                {
                    defaults = _jsonBaselineLayout;
                }
                else if (_layoutService->IsUsingThemeBinLayout())
                {
                    LayoutData themeDefaults;
                    if (_layoutService->BuildThemeDefaults(_appliedThemeName.GetString(), themeDefaults))
                    {
                        defaults = themeDefaults;
                    }
                }

                ResetSubMenuToDefaults(_layoutService->GetCurrentLayoutMutable(), defaults, _currentSubMenu);
            }
            consumed = true;
        }
        else
        {
            ChoiceKind kind;
            int count = 0;
            int selectedValue = 0;
            if (GetChoiceListForCurrentFocus(kind, count, selectedValue))
            {
                int targetIdx = -1;
                if (_focusRow >= kFocusItem0)
                    targetIdx = _focusRow - kFocusItem0;
                BeginChoice(kind, count, selectedValue, targetIdx);
                consumed = true;
            }
            else if (_focusRow >= kFocusItem0)
            {
                int itemIdx = _focusRow - kFocusItem0;
                int countItems = GetSubMenuItemCount(_currentSubMenu);
                if (itemIdx < countItems && !IsNonFocusableItem(_currentSubMenu, itemIdx))
                {
                    bool isToggle = false;
                    switch (_currentSubMenu)
                    {
                        case UI_SUBMENU_DATETIME1:
                        case UI_SUBMENU_DATETIME2:
                            isToggle = (itemIdx == 0);
                            break;

                        case UI_SUBMENU_USERNAME:
                        case UI_SUBMENU_GAME_TITLE:
                            isToggle = (itemIdx == 0);
                            break;

                        case UI_SUBMENU_PREFIX:
                            isToggle = (itemIdx == 0 || itemIdx == 4);
                            break;
                        case UI_SUBMENU_TITLE_ID:
                            isToggle = (itemIdx == 0 || itemIdx == 4 || itemIdx == 11);
                            break;
                        case UI_SUBMENU_REGION:
                            isToggle = (itemIdx == 0 || itemIdx == 4);
                            break;
                        case UI_SUBMENU_CRC:
                        case UI_SUBMENU_VERSION:
                            isToggle = (itemIdx == 0);
                            break;
                        case UI_SUBMENU_BOXART:
                            isToggle = !_layoutService->IsUsingThemeJsonLayout() && (itemIdx == 0);
                            break;
                        case UI_SUBMENU_ICON:
                            isToggle = !_layoutService->IsUsingThemeJsonLayout() && (itemIdx == 0);
                            break;
                        case UI_SUBMENU_ROMNAME:
                            isToggle = !_layoutService->IsUsingThemeJsonLayout() && (itemIdx == 1);
                            break;
                        case UI_SUBMENU_FILENAME:
                            isToggle = !_layoutService->IsUsingThemeJsonLayout() && (itemIdx == 0 || itemIdx == 4);
                            break;
                        case UI_SUBMENU_THEMECOLOR:
                            isToggle = (itemIdx == 4);
                            break;
                        default:
                            break;
                    }
                    if (isToggle)
                    {
                        if (_currentSubMenu == UI_SUBMENU_THEMECOLOR && itemIdx == 4)
                        {
                            EnsureThemeColorLoaded();
                            ApplyThemeColorPreview();
                        }
                        else
                        {
                            ChangeItemValue(_currentSubMenu, itemIdx, 1);
                        }
                        consumed = true;
                    }
                }
            }
        }
    }

    return consumed;
}
