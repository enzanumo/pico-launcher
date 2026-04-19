#pragma once
#include <array>
#include "core/String.h"
#include "BottomSheetView.h"
#include "gui/views/Label2DView.h"

class MaterialColorScheme;
class IFontRepository;
class IRomBrowserController;
struct TouchEvent;

class ColorPickerBottomSheetView : public BottomSheetView
{
public:
    static constexpr int kDialogTypeId = 101;

    ColorPickerBottomSheetView(
        const MaterialColorScheme* materialColorScheme,
        const IFontRepository* fontRepository,
        int initialSelection);

    int GetDialogTypeId() const override { return kDialogTypeId; }
    bool AllowDismissGestures() const override { return false; }

    void InitVram(const VramContext& vramContext) override;
    void Update() override;
    void Draw(GraphicsContext& graphicsContext) override;
    void Focus(FocusManager& focusManager) override { focusManager.Unfocus(); }
    bool HandleInput(const InputProvider& inputProvider, FocusManager& focusManager) override;
    void OnDismissed() override;

    bool IsCloseRequested() const { return _closeRequested; }
    bool IsSubmitted() const { return _submitted; }
    int GetSelectedIndex() const { return _cursorRow * kCols + _cursorCol; }

private:
    static constexpr int kRows = 4;
    static constexpr int kCols = 4;
    static constexpr int kColorCount = 16;

    const MaterialColorScheme* _materialColorScheme;

    Label2DView _titleLabel;
    Label2DView _previewLabel;

    int _cursorRow = 0;
    int _cursorCol = 0;
    bool _closeRequested = false;
    bool _submitted = false;
    u32 _swatchFillVramOff = 0;
    u32 _swatchBorderVramOff = 0;
    u32 _gridPanelFillVramOff = 0;
    u32 _gridPanelBorderVramOff = 0;
    u32 _previewPanelFillVramOff = 0;

    void RefreshLabels();
};

class LanguagePickerBottomSheetView : public BottomSheetView
{
public:
    static constexpr int kDialogTypeId = 102;

    LanguagePickerBottomSheetView(
        const MaterialColorScheme* materialColorScheme,
        const IFontRepository* fontRepository,
        int initialSelection);

    int GetDialogTypeId() const override { return kDialogTypeId; }
    bool AllowDismissGestures() const override { return false; }

    void InitVram(const VramContext& vramContext) override;
    void Update() override;
    void Draw(GraphicsContext& graphicsContext) override;
    void Focus(FocusManager& focusManager) override { focusManager.Unfocus(); }
    bool HandleInput(const InputProvider& inputProvider, FocusManager& focusManager) override;
    void OnDismissed() override;

    bool IsCloseRequested() const { return _closeRequested; }
    bool IsSubmitted() const { return _submitted; }
    int GetSelectedIndex() const { return _cursorRow * kCols + _cursorCol; }

private:
    static constexpr int kRows = 3;
    static constexpr int kCols = 2;
    static constexpr int kLangCount = 6;
    static constexpr int kCellTilesPerCard = 3;
    static constexpr int kCellTileW = 32;
    static constexpr int kCellTileH = 16;

    const MaterialColorScheme* _materialColorScheme;

    Label2DView _titleLabel;
    std::array<Label2DView, kLangCount> _langLabels;

    int _cursorRow = 0;
    int _cursorCol = 0;
    bool _closeRequested = false;
    bool _submitted = false;

    u32 _cellLeftVramOff = 0;
    u32 _cellMidVramOff = 0;
    u32 _cellRightVramOff = 0;

    void RefreshLabels();
};

class SettingsInfoBottomSheetView : public BottomSheetView
{
public:
    SettingsInfoBottomSheetView(IRomBrowserController* romBrowserController,
        const MaterialColorScheme* materialColorScheme,
        const IFontRepository* fontRepository,
        int initialSelection = 0);

    void Update() override;
    void Draw(GraphicsContext& graphicsContext) override;
    void Focus(FocusManager& focusManager) override { focusManager.Unfocus(); }
    bool AllowDismissGestures() const override { return false; }
    bool HandleInput(const InputProvider& inputProvider, FocusManager& focusManager) override;
    bool HandleTouch(const TouchEvent& event, FocusManager& focusManager) override;
    void OnDismissed() override;

private:
    static constexpr int kMaxLogFiles = 64;
    static constexpr int kVisibleLogEntries = 6;
    static constexpr int kMaxLogViewerLines = 192;
    static constexpr int kVisibleLogViewerLines = 6;
    static constexpr int kLogViewerLineChars = 52;
    static constexpr int kMaxInfoLines = 20;
    static constexpr int kVisibleInfoLines = 10;
    static constexpr int kInfoLineChars = 47;
    static constexpr int kStartUpHintLines = 3;

    static constexpr int kWifiProfileCount = 3;

    enum class Page
    {
        Information,
        DebugLogs,
        LogFiles,
        LogViewer,
        WifiList,
        WifiDetail
    };

    enum class ClockFocusField
    {
        Date,
        Time
    };

    enum class ClockEditMode
    {
        None,
        Date,
        Time
    };

    enum class ClockDatePart
    {
        Day,
        Month,
        Year
    };

    enum class ClockTimePart
    {
        Hour,
        Minute,
        Second
    };

    enum class BirthdayPart
    {
        Day,
        Month
    };

    struct ClockState
    {
        int day = 1;
        int month = 1;
        int year = 2000;
        int hour = 0;
        int minute = 0;
        int second = 0;
        int weekDay = 0;
    };

    struct BirthdayState
    {
        int day = 1;
        int month = 1;
    };

    enum class WifiValueEditMode
    {
        None,
        IpAddress,
        Gateway,
        SubnetMask,
        PrimaryDns,
        SecondaryDns
    };

    struct WifiValueEditState
    {
        u8 octets[4] = {};
        u8 digits[12] = {};
        u8 subnetPrefix = 24;
    };

    int GetBirthdayFieldIndex() const;
    int GetBrightnessFieldIndex() const;
    int GetTimeFieldIndex() const;
    bool IsBirthdayLineSelected() const;
    bool IsBirthdayEditing() const;
    bool IsClockLineSelected() const;
    bool IsClockEditing() const;
    void HandleInfoFieldAction();
    bool CycleInfoFieldValue(int delta);
    void CycleBrightness(int delta);
    void RefreshInfoLineContent(int fieldId);
    void RefreshBirthdayInfoLine();
    void RefreshClockInfoLine();
    void ToggleBirthdayFocusPart(int delta);
    void BeginBirthdayEdit();
    void CancelBirthdayEdit();
    bool MoveBirthdayEditPart(int delta);
    bool AdjustBirthdayEditValue(int delta);
    bool CommitBirthdayEdit();
    void ToggleClockFocusField(int delta);
    void BeginClockFieldEdit();
    void CancelClockFieldEdit();
    bool MoveClockEditPart(int delta);
    bool AdjustClockEditValue(int delta);
    bool CommitClockFieldEdit();
    void RefreshVisibleInfoLabel(int visibleIndex);
    void RefreshInfoLabelForLineIndex(int lineIndex);
    void RebuildInfoPageContent();
    void RefreshVisualStyles();
    void RefreshLayout();
    void ScheduleDeferredFirmwareWrite();
    void FlushDeferredFirmwareWrite();
    void PollFirmwareFieldChanges();

    struct WifiProfileInfo
    {
        char ssid[33];
        char wepKey[33];
        bool configured;
        u8 connectionStatus;
        u8 wepMode;
        u8 ipAddress[4];
        u8 gateway[4];
        u8 primaryDns[4];
        u8 secondaryDns[4];
        u8 subnetPrefix;
    };

    struct WifiManualSettingsBackup
    {
        bool hasIpSettings = false;
        u8 ipAddress[4] = {};
        u8 gateway[4] = {};
        u8 subnetPrefix = 0;
        bool hasDnsSettings = false;
        u8 primaryDns[4] = {};
        u8 secondaryDns[4] = {};
    };

    struct LogFileEntry
    {
        String<char, 31> fileName;
        u16 fdate = 0;
        u16 ftime = 0;
    };

    void BuildInfoLines();
    void RefreshInfoLabels();
    void SetInfoSelection(int index);
    void UpdateTouchLabelText(int x, int y);
    void UpdateDebugPageText();
    void SetPage(Page page);
    void ReloadLogFiles();
    void RefreshLogListLabels();
    bool OpenSelectedLogFile();
    bool DeleteSelectedLogFile();
    void LoadLogViewer(const char* fileName);
    void RefreshLogViewerLabels();
    void SetSelectedLogFile(int index);
    void SetLogViewerScroll(int scroll);
    void RefreshStartUpHintText();
    bool ShouldShowStartUpHint() const;

    int GetWifiFieldIndex() const;
    void LoadWifiProfiles();
    void EnterWifiList();
    void EnterWifiDetail(int profileIndex);
    void BuildWifiDetailLines(int profileIndex);
    void RefreshWifiListLabels();
    void SetWifiListSelection(int index);
    void SetWifiDetailSelection(int index);
    bool IsWifiValueEditing() const;
    bool IsWifiProfileConfigured(int profileIndex) const;
    bool IsWifiAutomaticIp(int profileIndex) const;
    bool IsWifiAutomaticDns(int profileIndex) const;
    bool IsWifiDetailLineSelectable(int lineIndex) const;
    int FindWifiDetailSelectableLine(int index, int direction) const;
    void ToggleWifiDetailFocusPart(int delta);
    void BeginWifiDetailValueEdit();
    void CancelWifiDetailValueEdit();
    bool MoveWifiDetailEditPart(int delta);
    bool AdjustWifiDetailEditValue(int delta);
    bool CommitWifiDetailValueEdit();
    bool CycleWifiDetailFieldValue(int delta);
    bool ToggleWifiDetailAutoIp();
    bool ToggleWifiDetailAutoDns();
    bool EraseWifiDetailConnection();
    void HandleWifiDetailFieldAction();
    void RefreshWifiProfilesIfChanged();

    IRomBrowserController* _romBrowserController;
    const MaterialColorScheme* _materialColorScheme;
    Page _page = Page::Information;

    Label2DView _titleLabel;

    std::array<Label2DView, kVisibleInfoLines> _infoLineLabels;
    char16_t _infoLineTexts[kMaxInfoLines][kInfoLineChars + 1];
    int _infoLineCount = 0;
    int _infoScroll = 0;
    int _infoSelection = 0;
    int _clockRefreshFramesRemaining = 0;

    Label2DView _modeLabel;
    Label2DView _consoleLabel;
    Label2DView _usrcheatLabel;
    Label2DView _touchLabel;
    Label2DView _touchValueLabel;
    std::array<Label2DView, kStartUpHintLines> _startUpHintLabels;

    Label2DView _pageTitleLabel;
    Label2DView _pageSummaryLabel;
    Label2DView _pageStatusLabel;
    Label2DView _pageValueLabel;
    Label2DView _pageDetailLabel1;
    Label2DView _pageMetaLabel;
    std::array<Label2DView, kVisibleLogEntries> _logListEntryLabels;
    std::array<Label2DView, kVisibleLogViewerLines> _logViewerLineLabels;

    std::array<LogFileEntry, kMaxLogFiles> _logFiles;
    std::array<String<char, kLogViewerLineChars>, kMaxLogViewerLines> _logViewerLines;
    String<char, 31> _openLogFileName;
    int _logFileCount = 0;
    int _selectedLogFile = 0;
    int _logFileScroll = 0;
    int _logViewerLineCount = 0;
    int _logViewerScroll = 0;
    bool _logViewerTruncated = false;
    int _debugMenuSelection = 0;

    int  _displayedTouchX = -1;
    int  _displayedTouchY = -1;

    bool _styleDirty = true;
    bool _layoutDirty = true;
    bool _pendingDeferredFirmwareWrite = false;
    int _pendingDeferredFirmwareWriteFramesRemaining = 0;
    int _lastLayoutY = -1000;
    Page _lastLaidOutPage = Page::LogViewer;
    bool _lastStartUpHintVisible = false;
    u8 _displayedBacklightLevel = 0xFF;

    u8 _snapshotNameLen = 0;
    u8 _snapshotBirthDay = 0;
    u8 _snapshotBirthMonth = 0;
    u8 _snapshotMessageLen = 0;
    BirthdayPart _birthdayFocusPart = BirthdayPart::Day;
    bool _birthdayEditing = false;
    BirthdayPart _birthdayEditPart = BirthdayPart::Day;
    BirthdayState _birthdayDisplayState;
    BirthdayState _birthdayEditState;
    ClockFocusField _clockFocusField = ClockFocusField::Date;
    ClockEditMode _clockEditMode = ClockEditMode::None;
    ClockDatePart _clockDatePart = ClockDatePart::Day;
    ClockTimePart _clockTimePart = ClockTimePart::Hour;
    ClockState _clockDisplayState;
    ClockState _clockEditInitialState;
    ClockState _clockEditState;

    std::array<WifiProfileInfo, kWifiProfileCount> _wifiProfiles;
    std::array<WifiManualSettingsBackup, kWifiProfileCount> _wifiManualSettingsBackups;
    int _wifiListSelection = 0;
    std::array<int, 4> _wifiAddressFocusParts = { 0, 0, 0, 0 };
    int _wifiDetailSelection = 0;
    int _wifiDetailScroll = 0;
    int _wifiDetailProfileIndex = 0;
    WifiValueEditMode _wifiValueEditMode = WifiValueEditMode::None;
    int _wifiValueEditPart = 0;
    WifiValueEditState _wifiValueEditState;
    u32 _wifiProfilesRevision = 0;
};
