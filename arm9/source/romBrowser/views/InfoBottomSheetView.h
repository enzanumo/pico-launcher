#pragma once
#include <array>
#include "core/String.h"
#include "BottomSheetView.h"
#include "gui/views/Label2DView.h"

class MaterialColorScheme;
class IFontRepository;
class IRomBrowserController;
struct TouchEvent;

class SettingsInfoBottomSheetView : public BottomSheetView
{
public:
    SettingsInfoBottomSheetView(IRomBrowserController* romBrowserController,
        const MaterialColorScheme* materialColorScheme,
        const IFontRepository* fontRepository);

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

    enum class Page
    {
        Information,
        DebugLogs,
        LogFiles,
        LogViewer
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

    IRomBrowserController* _romBrowserController;
    const MaterialColorScheme* _materialColorScheme;
    Page _page = Page::Information;

    Label2DView _titleLabel;

    std::array<Label2DView, kVisibleInfoLines> _infoLineLabels;
    char16_t _infoLineTexts[kMaxInfoLines][kInfoLineChars + 1];
    int _infoLineCount = 0;
    int _infoScroll = 0;
    int _infoSelection = 0;
    int _infoRefreshFramesRemaining = 0;

    Label2DView _modeLabel;
    Label2DView _consoleLabel;
    Label2DView _usrcheatLabel;
    Label2DView _touchLabel;
    Label2DView _touchValueLabel;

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

    int  _touchX = 0;
    int  _touchY = 0;
    int  _displayedTouchX = -1;
    int  _displayedTouchY = -1;
};
