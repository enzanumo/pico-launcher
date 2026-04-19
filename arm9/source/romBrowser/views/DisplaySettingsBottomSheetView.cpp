#include "common.h"
#include "gui/GraphicsContext.h"
#include "gui/VramContext.h"
#include "gui/IVramManager.h"
#include "hGridIcon.h"
#include "vGridIcon.h"
#include "bannerListIcon.h"
#include "sortNameAscendingIcon.h"
#include "sortNameDescendingIcon.h"
#include "coverflowIcon.h"
#include "../IRomBrowserController.h"
#include "gui/input/InputProvider.h"
#include "gui/input/TouchEvent.h"
#include "themes/material/MaterialColorScheme.h"
#include "themes/IFontRepository.h"
#include "fat/Directory.h"
#include "DisplaySettingsBottomSheetView.h"
#include "services/Localization/Localization.h"

#define TITLE_LABEL_X       15
#define TITLE_LABEL_Y       16

#define LAYOUT_LABEL_X      20
#define LAYOUT_LABEL_Y      46

#define SORTING_LABEL_X     20
#define SORTING_LABEL_Y     78

#define THEME_LABEL_X       20
#define THEME_LABEL_Y       106
#define THEME_VALUE_X       100

#define LANGUAGE_LABEL_X    20
#define LANGUAGE_LABEL_Y    130
#define LANGUAGE_VALUE_X    100

#define OPTION_LIST_ROW_Y    40
#define OPTION_LIST_ROW_X    20
#define OPTION_LIST_ROW_STEP 16
#define OPTION_LIST_FOCUS_SHIFT_X 6
#define OPTION_LIST_VISIBLE_ROWS 7
#define HIDDEN_VIEW_Y        240

namespace
{
    u32 LoadDisplaySettingsIcon(IVramManager& vramManager, const unsigned int* tiles, u32 tilesLength)
    {
        u32 vramOffset = vramManager.Alloc(tilesLength);
        dma_ntrCopy32(3, tiles, vramManager.GetVramAddress(vramOffset), tilesLength);
        return vramOffset;
    }
}

static RomBrowserLayout sRomBrowserDisplayModes[4] =
{
    [0] = RomBrowserLayout::HorizontalIconGrid,
    [1] = RomBrowserLayout::VerticalIconGrid,
    [2] = RomBrowserLayout::BannerList,
    [3] = RomBrowserLayout::CoverFlow
};

static RomBrowserSortMode sRomBrowserSortModes[4] =
{
    [0] = RomBrowserSortMode::NameAscending,
    [1] = RomBrowserSortMode::NameDescending,
    [2] = RomBrowserSortMode::LastModified
};

DisplaySettingsBottomSheetView::DisplaySettingsBottomSheetView(
    DisplaySettingsViewModel* viewModel, const MaterialColorScheme* materialColorScheme,
    const IFontRepository* fontRepository, IAppSettingsService* appSettingsService,
    const char* appliedThemeName)
    : _viewModel(viewModel)
    , _appSettingsService(appSettingsService)
    , _titleLabel(128, 16, 25, fontRepository->GetFont(FontType::Medium11))
    , _layoutLabel(64, 16, 25, fontRepository->GetFont(FontType::Regular10))
    , _sortingLabel(64, 16, 25, fontRepository->GetFont(FontType::Regular10))
    , _themeLabel(80, 16, 20, fontRepository->GetFont(FontType::Regular10))
    , _themeValueLabel(120, 16, 20, fontRepository->GetFont(FontType::Regular10))
    , _languageLabel(80, 16, 20, fontRepository->GetFont(FontType::Regular10))
    , _languageValueLabel(120, 16, 20, fontRepository->GetFont(FontType::Regular10))
    , _optionListRow0(196, 16, 64, fontRepository->GetFont(FontType::Regular10))
    , _optionListRow1(196, 16, 64, fontRepository->GetFont(FontType::Regular10))
    , _optionListRow2(196, 16, 64, fontRepository->GetFont(FontType::Regular10))
    , _optionListRow3(196, 16, 64, fontRepository->GetFont(FontType::Regular10))
    , _optionListRow4(196, 16, 64, fontRepository->GetFont(FontType::Regular10))
    , _optionListRow5(196, 16, 64, fontRepository->GetFont(FontType::Regular10))
    , _optionListRow6(196, 16, 64, fontRepository->GetFont(FontType::Regular10))
    , _materialColorScheme(materialColorScheme)
    , _appliedThemeName(appliedThemeName ? appliedThemeName : "")
    
{
    const char* currTheme = _appSettingsService->GetAppSettings().theme.GetString();
    _pendingThemeName = currTheme ? currTheme : "material";

    Localization::Initialize(_appSettingsService);

    const char* currLang = _appSettingsService->GetAppSettings().language.GetString();
    _pendingLanguageName = currLang ? currLang : "English";

    RefreshLocalizedLabelTexts();
    AddChildTail(&_titleLabel);
    AddChildTail(&_layoutLabel);
    AddChildTail(&_sortingLabel);
    AddChildTail(&_themeLabel);
    AddChildTail(&_themeValueLabel);
    AddChildTail(&_languageLabel);
    AddChildTail(&_languageValueLabel);
    AddChildTail(&_optionListRow0);
    AddChildTail(&_optionListRow1);
    AddChildTail(&_optionListRow2);
    AddChildTail(&_optionListRow3);
    AddChildTail(&_optionListRow4);
    AddChildTail(&_optionListRow5);
    AddChildTail(&_optionListRow6);

    _themeValueLabel.SetEllipsis(true);
    _languageValueLabel.SetEllipsis(true);
    _optionListRow0.SetEllipsis(true);
    _optionListRow1.SetEllipsis(true);
    _optionListRow2.SetEllipsis(true);
    _optionListRow3.SetEllipsis(true);
    _optionListRow4.SetEllipsis(true);
    _optionListRow5.SetEllipsis(true);
    _optionListRow6.SetEllipsis(true);

    for (auto& layoutOption : _layoutOptions)
    {
        layoutOption = CreateLayoutOptionIconButton();
        AddChildTail(&layoutOption);
    }
    for (auto& sortOption : _sortOptions)
    {
        sortOption = CreateSortOptionIconButton();
        AddChildTail(&sortOption);
    }

    UpdateThemeUI();
    UpdateLanguageUI();
}

void DisplaySettingsBottomSheetView::RefreshLocalizedLabelTexts()
{
    _titleLabel.SetText(Localization::Translate("display_settings"));
    _layoutLabel.SetText(Localization::Translate("layout"));
    _sortingLabel.SetText(Localization::Translate("sorting"));
    _themeLabel.SetText(Localization::Translate("theme"));
    _languageLabel.SetText(Localization::Translate("language"));
}

void DisplaySettingsBottomSheetView::SetMainRowsVisible(bool visible)
{
    int hiddenY = HIDDEN_VIEW_Y;
    _layoutLabel.SetPosition(LAYOUT_LABEL_X, visible ? _position.y + LAYOUT_LABEL_Y : hiddenY);
    _sortingLabel.SetPosition(SORTING_LABEL_X, visible ? _position.y + SORTING_LABEL_Y : hiddenY);

    if (visible)
    {
        UpdateThemeUI();
        UpdateLanguageUI();
        return;
    }

    _themeLabel.SetPosition(THEME_LABEL_X, hiddenY);
    _themeValueLabel.SetPosition(THEME_VALUE_X, hiddenY);
    _languageLabel.SetPosition(LANGUAGE_LABEL_X, hiddenY);
    _languageValueLabel.SetPosition(LANGUAGE_VALUE_X, hiddenY);
}

void DisplaySettingsBottomSheetView::ChangeLanguage(int newIdx)
{
    EnsureLanguagesLoaded();
    if (_languageCount <= 0)
        return;
    if (newIdx < 0 || newIdx >= _languageCount)
        return;

    _selectedLanguageIdx = newIdx;
    SyncOptionListScroll();
}

void DisplaySettingsBottomSheetView::EnsureThemesLoaded()
{
    if (_themesLoaded)
        return;

    LoadThemes();
    _themesLoaded = true;
    _selectedThemeIdx = 0;

    for (int i = 0; i < _themeCount; ++i)
    {
        if (strcasecmp(_pendingThemeName.GetString(), _themeNames[i].GetString()) == 0)
        {
            _selectedThemeIdx = i;
            break;
        }
    }

    SyncOptionListScroll();
    UpdateThemeUI();
}

void DisplaySettingsBottomSheetView::LoadThemes()
{
    _themeCount = 0;
    Directory directory;
    if (directory.Open("/_pico/themes") == FR_OK)
    {
        FILINFO fileInfo;
        
        while (true)
        {
            if (directory.Read(&fileInfo) != FR_OK)
                break;
            if (fileInfo.fname[0] == 0)
                break;
            if (fileInfo.fname[0] == '.')
                continue;
            if ((fileInfo.fattrib & AM_DIR) == 0)
                continue;
            if (_themeCount >= kMaxThemeCount)
                break;

            _themeNames[_themeCount++] = fileInfo.fname;
        }
    }

    if (_themeCount > 0 && _themeCount < kMaxThemeCount)
    {
        _themeNames[_themeCount++] = "RANDOM";
    }
}

void DisplaySettingsBottomSheetView::LoadLanguages()
{
    _languageCount = 0;
    Directory directory;
    if (directory.Open("/_pico/extras/translations") == FR_OK)
    {
        FILINFO fileInfo;
        while (true)
        {
            if (directory.Read(&fileInfo) != FR_OK)
                break;
            if (fileInfo.fname[0] == 0)
                break;
            if (fileInfo.fname[0] == '.')
                continue;
            if (fileInfo.fattrib & AM_DIR)
                continue;
            if (_languageCount >= kMaxLanguageCount)
                break;

            const char* dot = strrchr(fileInfo.fname, '.');
            if (!dot || strcasecmp(dot, ".bin") != 0)
                continue;

            char baseName[64];
            size_t len = (size_t)(dot - fileInfo.fname);
            if (len >= sizeof(baseName))
                len = sizeof(baseName) - 1;
            memcpy(baseName, fileInfo.fname, len);
            baseName[len] = '\0';

            auto& entry = _languageEntries[_languageCount];
            entry.fileName = baseName;
            for (size_t i = 0; i < len && i < 63; ++i)
                entry.displayName[i] = (char16_t)baseName[i];
            entry.displayName[len < 63 ? len : 63] = 0;
            _languageCount++;
        }
    }
}

void DisplaySettingsBottomSheetView::EnsureLanguagesLoaded()
{
    if (_languagesLoaded)
        return;

    LoadLanguages();
    _languagesLoaded = true;
    _selectedLanguageIdx = 0;

    for (int i = 0; i < _languageCount; ++i)
    {
        if (strcasecmp(_pendingLanguageName.GetString(), _languageEntries[i].fileName.GetString()) == 0)
        {
            _selectedLanguageIdx = i;
            break;
        }
    }

    SyncOptionListScroll();
    UpdateLanguageUI();
}

void DisplaySettingsBottomSheetView::ChangeTheme(int newIdx)
{
    EnsureThemesLoaded();
    if (_themeCount <= 0)
        return;
    if (newIdx < 0 || newIdx >= _themeCount)
        return;

    _selectedThemeIdx = newIdx;
    SyncOptionListScroll();
}

void DisplaySettingsBottomSheetView::CommitThemeSelection(bool saveNow)
{
    EnsureThemesLoaded();
    if (_themeCount <= 0)
    {
        if (saveNow)
            SaveIfDirty();
        return;
    }

    const char* selectedTheme = _themeNames[_selectedThemeIdx].GetString();
    if (strcasecmp(_pendingThemeName.GetString(), selectedTheme) != 0)
    {
        _pendingThemeName = selectedTheme;
        _appSettingsService->GetAppSettings().theme = selectedTheme;
        _settingsDirty = true;
    }

    if (saveNow)
        SaveIfDirty();
}

void DisplaySettingsBottomSheetView::SavePendingThemeIfNeeded()
{
    if (_themeSettleCounter > 0)
    {
        _themeSettleCounter = 0;
        SaveIfDirty();
    }
}

void DisplaySettingsBottomSheetView::ApplyThemeSelection()
{
    CommitThemeSelection(true);
    _themeSettleCounter = 0;
    if (strcasecmp(_appliedThemeName.GetString(), _pendingThemeName.GetString()) == 0)
        return;

    ReleaseLazyLists();
    _viewModel->RequestThemeReload();
    _viewModel->Close();
}

void DisplaySettingsBottomSheetView::CommitLanguageSelection(bool saveNow)
{
    EnsureLanguagesLoaded();
    if (_languageCount <= 0)
    {
        if (saveNow)
            SaveIfDirty();
        return;
    }

    const char* selectedLanguage = _languageEntries[_selectedLanguageIdx].fileName.GetString();
    if (strcasecmp(_pendingLanguageName.GetString(), selectedLanguage) != 0)
    {
        _pendingLanguageName = selectedLanguage;
        _appSettingsService->GetAppSettings().language = selectedLanguage;
        Localization::Initialize(_appSettingsService);
        RefreshLocalizedLabelTexts();
        _settingsDirty = true;
    }

    if (saveNow)
        SaveIfDirty();
}

void DisplaySettingsBottomSheetView::SavePendingLanguageIfNeeded()
{
    if (_languageSettleCounter > 0)
    {
        _languageSettleCounter = 0;
        SaveIfDirty();
    }
}

void DisplaySettingsBottomSheetView::SavePendingSelections()
{
    SavePendingThemeIfNeeded();
    SavePendingLanguageIfNeeded();
}

void DisplaySettingsBottomSheetView::UpdateThemeUI()
{
    _themeLabel.SetPosition(THEME_LABEL_X, _position.y + THEME_LABEL_Y);
    _themeValueLabel.SetPosition(THEME_VALUE_X, _position.y + THEME_LABEL_Y);
    _themeValueLabel.SetText(_pendingThemeName.GetString());
}

void DisplaySettingsBottomSheetView::UpdateLanguageUI()
{
    _languageLabel.SetPosition(LANGUAGE_LABEL_X, _position.y + LANGUAGE_LABEL_Y);
    _languageValueLabel.SetPosition(LANGUAGE_VALUE_X, _position.y + LANGUAGE_LABEL_Y);
    _languageValueLabel.SetText(_pendingLanguageName.GetString());
}

void DisplaySettingsBottomSheetView::CommitActiveOptionListSelectionAndClose()
{
    switch (_activeOptionList)
    {
        case OptionListKind::Theme:
            _themeSettleCounter = 0;
            CommitThemeSelection(true);
            break;
        case OptionListKind::Language:
            _languageSettleCounter = 0;
            CommitLanguageSelection(true);
            break;
        default:
            return;
    }

    CloseOptionList();
}

Label2DView* DisplaySettingsBottomSheetView::GetOptionListRow(int visRow)
{
    switch (visRow)
    {
        case 0: return &_optionListRow0;
        case 1: return &_optionListRow1;
        case 2: return &_optionListRow2;
        case 3: return &_optionListRow3;
        case 4: return &_optionListRow4;
        case 5: return &_optionListRow5;
        case 6: return &_optionListRow6;
        default: return &_optionListRow0;
    }
}

int DisplaySettingsBottomSheetView::GetActiveOptionListCount() const
{
    switch (_activeOptionList)
    {
        case OptionListKind::Theme:
            return _themeCount;
        case OptionListKind::Language:
            return _languageCount;
        default:
            return 0;
    }
}

int DisplaySettingsBottomSheetView::GetActiveOptionListSelectedIndex() const
{
    switch (_activeOptionList)
    {
        case OptionListKind::Theme:
            return _selectedThemeIdx;
        case OptionListKind::Language:
            return _selectedLanguageIdx;
        default:
            return 0;
    }
}

void DisplaySettingsBottomSheetView::SyncOptionListScroll()
{
    if (_activeOptionList == OptionListKind::None)
    {
        _optionListScroll = 0;
        return;
    }

    int count = GetActiveOptionListCount();
    if (count <= OPTION_LIST_VISIBLE_ROWS)
    {
        _optionListScroll = 0;
        return;
    }

    int selected = GetActiveOptionListSelectedIndex();
    _optionListScroll = selected - (OPTION_LIST_VISIBLE_ROWS / 2);
    if (_optionListScroll < 0)
        _optionListScroll = 0;

    int maxScroll = count - OPTION_LIST_VISIBLE_ROWS;
    if (_optionListScroll > maxScroll)
        _optionListScroll = maxScroll;
}

void DisplaySettingsBottomSheetView::OpenOptionList(OptionListKind kind)
{
    if (kind == OptionListKind::Theme)
        EnsureThemesLoaded();
    else if (kind == OptionListKind::Language)
        EnsureLanguagesLoaded();

    _activeOptionList = kind;
    SyncOptionListScroll();
}

void DisplaySettingsBottomSheetView::CloseOptionList()
{
    _activeOptionList = OptionListKind::None;
    _optionListScroll = 0;
}

void DisplaySettingsBottomSheetView::UpdateOptionListUI()
{
    if (_activeOptionList == OptionListKind::None)
    {
        for (int visRow = 0; visRow < OPTION_LIST_VISIBLE_ROWS; ++visRow)
        {
            auto* row = GetOptionListRow(visRow);
            row->SetPosition(OPTION_LIST_ROW_X, HIDDEN_VIEW_Y);
            row->SetText("");
        }
        return;
    }

    int count = GetActiveOptionListCount();
    int selectedIdx = GetActiveOptionListSelectedIndex();
    for (int visRow = 0; visRow < OPTION_LIST_VISIBLE_ROWS; ++visRow)
    {
        int optionIdx = _optionListScroll + visRow;
        auto* row = GetOptionListRow(visRow);
        if (optionIdx < count)
        {
            int xOffset = optionIdx == selectedIdx ? OPTION_LIST_FOCUS_SHIFT_X : 0;
            row->SetPosition(OPTION_LIST_ROW_X + xOffset, _position.y + OPTION_LIST_ROW_Y + visRow * OPTION_LIST_ROW_STEP);
            if (_activeOptionList == OptionListKind::Theme)
                row->SetText(_themeNames[optionIdx].GetString());
            else
                row->SetText(_languageEntries[optionIdx].displayName);
        }
        else
        {
            row->SetPosition(OPTION_LIST_ROW_X, HIDDEN_VIEW_Y);
            row->SetText("");
        }
    }
}

void DisplaySettingsBottomSheetView::ReleaseLazyLists()
{
    _themesLoaded = false;
    _themeCount = 0;
    _selectedThemeIdx = 0;
    _themeSettleCounter = 0;

    _languagesLoaded = false;
    _languageCount = 0;
    _selectedLanguageIdx = 0;
    _languageSettleCounter = 0;
    CloseOptionList();
}

IconButton2DView DisplaySettingsBottomSheetView::CreateLayoutOptionIconButton()
{
    IconButton2DView layoutOption
    {
        IconButtonView::Type::Tonal,
        IconButtonView::State::ToggleUnselected,
        md::sys::color::surfaceContainerLow,
        _materialColorScheme
    };
    layoutOption.SetAction([] (IconButtonView* sender, void* arg)
    {
        auto self = reinterpret_cast<DisplaySettingsBottomSheetView*>(arg);
        u32 idx = ((IconButton2DView*)sender) - &self->_layoutOptions[0];
        self->_viewModel->SetRomBrowserDisplayMode(sRomBrowserDisplayModes[idx]);
    }, this);
    return layoutOption;
}

IconButton2DView DisplaySettingsBottomSheetView::CreateSortOptionIconButton()
{
    IconButton2DView sortOption
    {
        IconButtonView::Type::Tonal,
        IconButtonView::State::ToggleUnselected,
        md::sys::color::surfaceContainerLow,
        _materialColorScheme
    };
    sortOption.SetAction([] (IconButtonView* sender, void* arg)
    {
        auto self = reinterpret_cast<DisplaySettingsBottomSheetView*>(arg);
        u32 idx = ((IconButton2DView*)sender) - &self->_sortOptions[0];
        self->_viewModel->SetRomBrowserSortMode(sRomBrowserSortModes[idx]);
    }, this);
    return sortOption;
}

void DisplaySettingsBottomSheetView::InitVram(const VramContext& vramContext)
{
    BottomSheetView::InitVram(vramContext);

    if (_usePreloadedIcons)
        return;

    const auto objVramManager = vramContext.GetObjVramManager();
    if (objVramManager)
    {
        // layout options
        _layoutOptions[0].SetIconVramOffset(LoadIcon(*objVramManager, hGridIconTiles, hGridIconTilesLen));
        _layoutOptions[1].SetIconVramOffset(LoadIcon(*objVramManager, vGridIconTiles, vGridIconTilesLen));
        _layoutOptions[2].SetIconVramOffset(LoadIcon(*objVramManager, bannerListIconTiles, bannerListIconTilesLen));
        _layoutOptions[3].SetIconVramOffset(LoadIcon(*objVramManager, coverflowIconTiles, coverflowIconTilesLen));

        // sort options
        _sortOptions[0].SetIconVramOffset(LoadIcon(*objVramManager, sortNameAscendingIconTiles, sortNameAscendingIconTilesLen));
        _sortOptions[1].SetIconVramOffset(LoadIcon(*objVramManager, sortNameDescendingIconTiles, sortNameDescendingIconTilesLen));
    }
}

void DisplaySettingsBottomSheetView::UpdateLabels()
{
    _titleLabel.SetPosition(TITLE_LABEL_X, _position.y + TITLE_LABEL_Y);

    if (_activeOptionList == OptionListKind::None)
    {
        _titleLabel.SetText(Localization::Translate("display_settings"));
        SetMainRowsVisible(true);
    }
    else
    {
        _titleLabel.SetText(_activeOptionList == OptionListKind::Theme
            ? "Theme Selector"
            : "Language Selector");
        SetMainRowsVisible(false);
    }

    UpdateOptionListUI();
}

void DisplaySettingsBottomSheetView::UpdateActionButtons()
{
    if (!IsOptionListActive())
    {
        auto selectedDisplayMode = _viewModel->GetRomBrowserDisplayMode();
        int x = 70;
        u32 idx = 0;
        for (auto& layoutOption : _layoutOptions)
        {
            layoutOption.SetPosition(x + 25, _position.y + 38);
            layoutOption.SetState(sRomBrowserDisplayModes[idx] == selectedDisplayMode
                ? IconButtonView::State::ToggleSelected
                : IconButtonView::State::ToggleUnselected);
            x += 32;
            idx++;
        }
        auto selectedSortMode = _viewModel->GetRomBrowserSortMode();
        x = 70;
        idx = 0;
        for (auto& sortOption : _sortOptions)
        {
            sortOption.SetPosition(x + 25, _position.y + 70);
            sortOption.SetState(sRomBrowserSortModes[idx] == selectedSortMode
                ? IconButtonView::State::ToggleSelected
                : IconButtonView::State::ToggleUnselected);
            x += 32;
            idx++;
        }
        return;
    }

    for (auto& layoutOption : _layoutOptions)
        layoutOption.SetPosition(-64, HIDDEN_VIEW_Y);
    for (auto& sortOption : _sortOptions)
        sortOption.SetPosition(-64, HIDDEN_VIEW_Y);
}

void DisplaySettingsBottomSheetView::Update()
{
    BottomSheetView::Update();

    if (_themeSettleCounter > 0 && --_themeSettleCounter == 0)
        SaveIfDirty();
    if (_languageSettleCounter > 0 && --_languageSettleCounter == 0)
        SaveIfDirty();

    UpdateLabels();
    UpdateActionButtons();
}

void DisplaySettingsBottomSheetView::Draw(GraphicsContext& graphicsContext)
{
    graphicsContext.SetClipArea(GetBounds());
    u32 oldPrio = graphicsContext.SetPriority(1);
    {
        _titleLabel.SetBackgroundColor(_materialColorScheme->GetColor(md::sys::color::surfaceContainerLow));
        _titleLabel.SetForegroundColor(_materialColorScheme->onSurface);
        _layoutLabel.SetBackgroundColor(_materialColorScheme->GetColor(md::sys::color::surfaceContainerLow));
        _layoutLabel.SetForegroundColor(_materialColorScheme->onSurfaceVariant);
        _sortingLabel.SetBackgroundColor(_materialColorScheme->GetColor(md::sys::color::surfaceContainerLow));
        _sortingLabel.SetForegroundColor(_materialColorScheme->onSurfaceVariant);
        _themeLabel.SetBackgroundColor(_materialColorScheme->GetColor(md::sys::color::surfaceContainerLow));
        _themeLabel.SetForegroundColor(_materialColorScheme->onSurfaceVariant);
        bool themeFocused = _themeValueLabel.IsFocused();
        _themeValueLabel.SetBackgroundColor(themeFocused
            ? _materialColorScheme->GetColor(md::sys::color::secondaryContainer)
            : _materialColorScheme->GetColor(md::sys::color::surfaceContainerLow));
        _themeValueLabel.SetForegroundColor(themeFocused
            ? _materialColorScheme->GetColor(md::sys::color::onSecondaryContainer)
            : _materialColorScheme->onSurfaceVariant);
        _languageLabel.SetBackgroundColor(_materialColorScheme->GetColor(md::sys::color::surfaceContainerLow));
        _languageLabel.SetForegroundColor(_materialColorScheme->onSurfaceVariant);
        bool langFocused = _languageValueLabel.IsFocused();
        _languageValueLabel.SetBackgroundColor(langFocused
            ? _materialColorScheme->GetColor(md::sys::color::secondaryContainer)
            : _materialColorScheme->GetColor(md::sys::color::surfaceContainerLow));
        _languageValueLabel.SetForegroundColor(langFocused
            ? _materialColorScheme->GetColor(md::sys::color::onSecondaryContainer)
            : _materialColorScheme->onSurfaceVariant);

        int activeCount = GetActiveOptionListCount();
        int selectedIdx = GetActiveOptionListSelectedIndex();
        for (int visRow = 0; visRow < OPTION_LIST_VISIBLE_ROWS; ++visRow)
        {
            int optionIdx = _optionListScroll + visRow;
            bool rowSelected = _activeOptionList != OptionListKind::None
                && optionIdx < activeCount
                && optionIdx == selectedIdx;
            auto* row = GetOptionListRow(visRow);
            row->SetBackgroundColor(rowSelected
                ? _materialColorScheme->GetColor(md::sys::color::secondaryContainer)
                : _materialColorScheme->GetColor(md::sys::color::surfaceContainerLow));
            row->SetForegroundColor(rowSelected
                ? _materialColorScheme->GetColor(md::sys::color::onSecondaryContainer)
                : _materialColorScheme->onSurfaceVariant);
        }
        BottomSheetView::Draw(graphicsContext);
    }
    graphicsContext.SetPriority(oldPrio);
    graphicsContext.ResetClipArea();
}

void DisplaySettingsBottomSheetView::SaveIfDirty()
{
    if (_settingsDirty)
    {
        _viewModel->SaveSettingsNow();
        _settingsDirty = false;
    }
}

bool DisplaySettingsBottomSheetView::HandleInput(
    const InputProvider& inputProvider, FocusManager& focusManager)
{
    (void)focusManager;

    if (_themeValueLabel.IsFocused())
        EnsureThemesLoaded();
    if (_languageValueLabel.IsFocused())
        EnsureLanguagesLoaded();

    if (inputProvider.Triggered(InputKey::Select))
    {
        if (_activeOptionList != OptionListKind::None)
            return true;

        if (_themeValueLabel.IsFocused())
        {
            OpenOptionList(OptionListKind::Theme);
            return true;
        }
        if (_languageValueLabel.IsFocused())
        {
            OpenOptionList(OptionListKind::Language);
            return true;
        }
    }

    if (inputProvider.Triggered(InputKey::A))
    {
        if (IsOptionListActive())
        {
            CommitActiveOptionListSelectionAndClose();
            return true;
        }
        if (_themeValueLabel.IsFocused())
        {
            ApplyThemeSelection();
            return true;
        }
    }

    if (inputProvider.Triggered(InputKey::B))
    {
        if (IsOptionListActive())
        {
            CommitActiveOptionListSelectionAndClose();
            return true;
        }
        SavePendingSelections();
        SaveIfDirty();
        ReleaseLazyLists();
        _viewModel->Close();
        return true;
    }
    return false;
}

void DisplaySettingsBottomSheetView::OnDismissed()
{
    SavePendingSelections();
    SaveIfDirty();
    ReleaseLazyLists();
    _viewModel->Close();
}

bool DisplaySettingsBottomSheetView::HandleOptionListTouch(
    const TouchEvent& event, FocusManager& focusManager)
{
    if (!IsOptionListActive())
        return false;

    int count = GetActiveOptionListCount();
    for (int visRow = 0; visRow < OPTION_LIST_VISIBLE_ROWS; ++visRow)
    {
        int optionIdx = _optionListScroll + visRow;
        if (optionIdx >= count)
            break;

        auto* row = GetOptionListRow(visRow);
        if (!row->GetBounds().Contains(event.position))
            continue;

        if (_activeOptionList == OptionListKind::Theme)
        {
            focusManager.Focus(&_themeValueLabel);
            ChangeTheme(optionIdx);
        }
        else
        {
            focusManager.Focus(&_languageValueLabel);
            ChangeLanguage(optionIdx);
        }
        return true;
    }

    return false;
}

bool DisplaySettingsBottomSheetView::HandleTouch(const TouchEvent& event, FocusManager& focusManager)
{
    if (event.type != TouchEventType::Up || event.holdFrames > 24)
        return false;

    if (HandleOptionListTouch(event, focusManager))
        return true;

    for (u32 i = 0; i < _layoutOptions.size(); i++)
    {
        if (_layoutOptions[i].GetBounds().Contains(event.position))
        {
            SavePendingSelections();
            CloseOptionList();
            focusManager.Focus(&_layoutOptions[i]);
            _viewModel->SetRomBrowserDisplayMode(sRomBrowserDisplayModes[i]);
            return true;
        }
    }

    for (u32 i = 0; i < _sortOptions.size(); i++)
    {
        if (_sortOptions[i].GetBounds().Contains(event.position))
        {
            SavePendingSelections();
            CloseOptionList();
            focusManager.Focus(&_sortOptions[i]);
            _viewModel->SetRomBrowserSortMode(sRomBrowserSortModes[i]);
            return true;
        }
    }

    if (_themeValueLabel.GetBounds().Contains(event.position))
    {
        SavePendingSelections();
        focusManager.Focus(&_themeValueLabel);
        return true;
    }

    if (_languageValueLabel.GetBounds().Contains(event.position))
    {
        SavePendingSelections();
        focusManager.Focus(&_languageValueLabel);
        return true;
    }

    return false;
}

View* DisplaySettingsBottomSheetView::MoveThemeFocus(FocusMoveDirection direction)
{
    EnsureThemesLoaded();

    if (_activeOptionList == OptionListKind::Theme)
    {
        if (_themeCount <= 0)
            return &_themeValueLabel;
        if (direction == FocusMoveDirection::Left || direction == FocusMoveDirection::Up)
            ChangeTheme((_selectedThemeIdx - 1 + _themeCount) % _themeCount);
        else if (direction == FocusMoveDirection::Right || direction == FocusMoveDirection::Down)
            ChangeTheme((_selectedThemeIdx + 1) % _themeCount);
        return &_themeValueLabel;
    }

    if (direction == FocusMoveDirection::Left || direction == FocusMoveDirection::Right)
    {
        if (_themeCount <= 0)
            return &_themeValueLabel;

        int newIdx = direction == FocusMoveDirection::Left
            ? (_selectedThemeIdx - 1 + _themeCount) % _themeCount
            : (_selectedThemeIdx + 1) % _themeCount;
        ChangeTheme(newIdx);
        CommitThemeSelection(false);
        _themeSettleCounter = kSettleFrames;
        return &_themeValueLabel;
    }
    if (direction == FocusMoveDirection::Up)
    {
        SavePendingThemeIfNeeded();
        return &_sortOptions[0];
    }
    if (direction == FocusMoveDirection::Down)
    {
        SavePendingThemeIfNeeded();
        EnsureLanguagesLoaded();
        return &_languageValueLabel;
    }

    return nullptr;
}

View* DisplaySettingsBottomSheetView::MoveLanguageFocus(FocusMoveDirection direction)
{
    EnsureLanguagesLoaded();

    if (_activeOptionList == OptionListKind::Language)
    {
        if (_languageCount <= 0)
            return &_languageValueLabel;
        if (direction == FocusMoveDirection::Left || direction == FocusMoveDirection::Up)
            ChangeLanguage((_selectedLanguageIdx - 1 + _languageCount) % _languageCount);
        else if (direction == FocusMoveDirection::Right || direction == FocusMoveDirection::Down)
            ChangeLanguage((_selectedLanguageIdx + 1) % _languageCount);
        return &_languageValueLabel;
    }

    if (direction == FocusMoveDirection::Left || direction == FocusMoveDirection::Right)
    {
        if (_languageCount <= 0)
            return &_languageValueLabel;

        int newIdx = direction == FocusMoveDirection::Left
            ? (_selectedLanguageIdx - 1 + _languageCount) % _languageCount
            : (_selectedLanguageIdx + 1) % _languageCount;
        ChangeLanguage(newIdx);
        CommitLanguageSelection(false);
        _languageSettleCounter = kSettleFrames;
        return &_languageValueLabel;
    }
    if (direction == FocusMoveDirection::Up)
    {
        SavePendingLanguageIfNeeded();
        EnsureThemesLoaded();
        return &_themeValueLabel;
    }
    if (direction == FocusMoveDirection::Down)
    {
        SavePendingLanguageIfNeeded();
        return &_layoutOptions[0];
    }

    return nullptr;
}

View* DisplaySettingsBottomSheetView::MoveFocus(View* currentFocus,
    FocusMoveDirection direction, View* source)
{
    (void)source;
    int idx = 0;
    for (auto& layoutOption : _layoutOptions)
    {
        if (currentFocus == &layoutOption)
        {
            if (direction == FocusMoveDirection::Left)
            {
                if (--idx < 0)
                    idx += _layoutOptions.size();
                return &_layoutOptions[idx];
            }
            else if (direction == FocusMoveDirection::Right)
            {
                if (++idx >= (int)_layoutOptions.size())
                    idx = 0;
                return &_layoutOptions[idx];
            }
            else if (direction == FocusMoveDirection::Up)
            {
                EnsureLanguagesLoaded();
                return &_languageValueLabel;
            }
            else
            {
                if (idx >= (int)_sortOptions.size())
                    idx = _sortOptions.size() - 1;
                return &_sortOptions[idx];
            }
        }
        idx++;
    }
    idx = 0;
    for (auto& sortOption : _sortOptions)
    {
        if (currentFocus == &sortOption)
        {
            if (direction == FocusMoveDirection::Left)
            {
                if (--idx < 0)
                    idx += _sortOptions.size();
                return &_sortOptions[idx];
            }
            else if (direction == FocusMoveDirection::Right)
            {
                if (++idx >= (int)_sortOptions.size())
                    idx = 0;
                return &_sortOptions[idx];
            }
            else if (direction == FocusMoveDirection::Up)
            {
                if (idx >= (int)_layoutOptions.size())
                    idx = _layoutOptions.size() - 1;
                return &_layoutOptions[idx];
            }
            else
            {
                EnsureThemesLoaded();
                return &_themeValueLabel;
            }
        }
        idx++;
    }
    if (currentFocus == &_themeValueLabel)
        return MoveThemeFocus(direction);
    if (currentFocus == &_languageValueLabel)
        return MoveLanguageFocus(direction);

    return nullptr;
}

void DisplaySettingsBottomSheetView::SetGraphics(
    const IconButton2DView::VramToken& iconButtonVramToken)
{
    for (auto& layoutOption : _layoutOptions)
        layoutOption.SetGraphics(iconButtonVramToken);
    for (auto& sortOption : _sortOptions)
        sortOption.SetGraphics(iconButtonVramToken);
}

void DisplaySettingsBottomSheetView::SetIconGraphics(
    const IconVramToken& iconVramToken)
{
    _layoutOptions[0].SetIconVramOffset(iconVramToken.GetLayoutOffset(0));
    _layoutOptions[1].SetIconVramOffset(iconVramToken.GetLayoutOffset(1));
    _layoutOptions[2].SetIconVramOffset(iconVramToken.GetLayoutOffset(2));
    _layoutOptions[3].SetIconVramOffset(iconVramToken.GetLayoutOffset(3));
    _sortOptions[0].SetIconVramOffset(iconVramToken.GetSortOffset(0));
    _sortOptions[1].SetIconVramOffset(iconVramToken.GetSortOffset(1));
    _usePreloadedIcons = true;
}

DisplaySettingsBottomSheetView::IconVramToken
DisplaySettingsBottomSheetView::UploadIconGraphics(IVramManager& vramManager)
{
    return IconVramToken(
        LoadDisplaySettingsIcon(vramManager, hGridIconTiles, hGridIconTilesLen),
        LoadDisplaySettingsIcon(vramManager, vGridIconTiles, vGridIconTilesLen),
        LoadDisplaySettingsIcon(vramManager, bannerListIconTiles, bannerListIconTilesLen),
        LoadDisplaySettingsIcon(vramManager, coverflowIconTiles, coverflowIconTilesLen),
        LoadDisplaySettingsIcon(vramManager, sortNameAscendingIconTiles, sortNameAscendingIconTilesLen),
        LoadDisplaySettingsIcon(vramManager, sortNameDescendingIconTiles, sortNameDescendingIconTilesLen));
}

u32 DisplaySettingsBottomSheetView::LoadIcon(IVramManager& vramManager,
    const unsigned int* tiles, u32 tilesLength) const
{
    u32 vramOffset = vramManager.Alloc(tilesLength);
    dma_ntrCopy32(3, tiles, vramManager.GetVramAddress(vramOffset), tilesLength);
    return vramOffset;
}
