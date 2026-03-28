#include "common.h"
#include <algorithm>
#include <array>
#include <memory>
#include <nds/system.h>
#include "core/Environment.h"
#include "core/StringUtil.h"
#include "core/mini-printf.h"
#include "fat/Directory.h"
#include "fat/File.h"
#include "gui/GraphicsContext.h"
#include "gui/input/InputProvider.h"
#include "gui/input/TouchEvent.h"
#include "logger/DebugLogFile.h"
#include "picoLoaderBootstrap.h"
#include "services/Localization/Localization.h"
#include "themes/FontType.h"
#include "themes/IFontRepository.h"
#include "themes/material/MaterialColorScheme.h"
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
#define VIEWER_FILE_LABEL_X      16
#define VIEWER_FILE_LABEL_Y      28
#define VIEWER_META_LABEL_X      16
#define VIEWER_META_LABEL_Y      40
#define VIEWER_LINE1_LABEL_Y     56

namespace
{
constexpr u32 kMaxLogReadBytes = 16 * 1024;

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
}

static const char16_t* getModeValueText() { return ((PicoLoaderBootDrive)(pload_getBootDrive() & ~PLOAD_BOOT_DRIVE_MULTIBOOT_FLAG)) == PLOAD_BOOT_DRIVE_DSI_SD ? u"DSi SD" : u"DLDI"; }
static const char16_t* getConsoleValueText() { return Environment::IsDsiMode() ? u"DSi / 3DS" : u"DS / DS Lite"; }
static const char16_t* getFirmwareColorText();
static const char16_t* getFirmwareLanguageText();
static int getUsrcheatSource();
static void copyUserNameFromFirmware(char16_t* outText, u32 outTextLength);
static void copyUserMessageFromFirmware(char16_t* outText, u32 outTextLength);
static void copyBirthDateFromFirmware(char16_t* outText, u32 outTextLength);
static void buildTouchLine(char16_t* outText, u32 outTextLength, int x, int y);

SettingsInfoBottomSheetView::SettingsInfoBottomSheetView(IRomBrowserController* romBrowserController,
    const MaterialColorScheme* materialColorScheme, const IFontRepository* fontRepository)
    : _romBrowserController(romBrowserController)
    , _materialColorScheme(materialColorScheme)
    , _titleLabel(80, 16, 25, fontRepository->GetFont(FontType::Medium11))
    , _userLabel(85, 16, 64, fontRepository->GetFont(FontType::Regular10))
    , _birthdayLabel(90, 16, 64, fontRepository->GetFont(FontType::Regular10))
    , _messageLabel(210, 16, 96, fontRepository->GetFont(FontType::Regular10))
    , _colorLabel(140, 16, 96, fontRepository->GetFont(FontType::Regular10))
    , _consoleLanguageLabel(140, 16, 96, fontRepository->GetFont(FontType::Regular10))
    , _modeLabel(110, 16, 64, fontRepository->GetFont(FontType::Regular10))
    , _consoleLabel(100, 16, 64, fontRepository->GetFont(FontType::Regular10))
    , _usrcheatLabel(220, 16, 64, fontRepository->GetFont(FontType::Regular10))
    , _touchLabel(64, 16, 16, fontRepository->GetFont(FontType::Medium10))
    , _touchValueLabel(160, 16, 24, fontRepository->GetFont(FontType::Medium11))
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
    char16_t userName[24];
    char16_t birthDate[24];
    char16_t userMessage[32];
    char16_t userLine[72];
    char16_t birthdayLine[72];
    char16_t messageLine[96];
    char16_t colorLine[128];
    char16_t consoleLanguageLine[128];
    char16_t modeLine[72];
    char16_t consoleLine[72];
    char16_t usrcheatLine[96];

    copyUserNameFromFirmware(userName, 24);
    copyBirthDateFromFirmware(birthDate, 24);
    copyUserMessageFromFirmware(userMessage, 32);
    buildInfoLine(userLine, sizeof(userLine) / sizeof(userLine[0]), Localization::Translate("information_user"), userName);
    buildInfoLine(birthdayLine, sizeof(birthdayLine) / sizeof(birthdayLine[0]), Localization::Translate("information_birthdate"), birthDate);
    buildInfoLine(messageLine, sizeof(messageLine) / sizeof(messageLine[0]), Localization::Translate("information_message"), userMessage);
    buildInfoLine(colorLine, sizeof(colorLine) / sizeof(colorLine[0]), Localization::Translate("information_favorite_color"), getFirmwareColorText());
    buildInfoLine(consoleLanguageLine, sizeof(consoleLanguageLine) / sizeof(consoleLanguageLine[0]), Localization::Translate("information_console_language"), getFirmwareLanguageText());
    buildInfoLine(modeLine, sizeof(modeLine) / sizeof(modeLine[0]), Localization::Translate("information_mode"), getModeValueText());
    buildInfoLine(consoleLine, sizeof(consoleLine) / sizeof(consoleLine[0]), Localization::Translate("information_console"), getConsoleValueText());
    {
        const int src = getUsrcheatSource();
        buildInfoLine(usrcheatLine, sizeof(usrcheatLine) / sizeof(usrcheatLine[0]), u"usrcheat.dat",
            src == 1 ? u"/_pico/extras" : src == 2 ? u"/_pico" : Localization::Translate("information_usrcheat_not_found"));
    }

    _userLabel.SetText(userLine);
    _birthdayLabel.SetText(birthdayLine);
    _colorLabel.SetText(colorLine);
    _consoleLanguageLabel.SetText(consoleLanguageLine);
    _messageLabel.SetText(messageLine);
    _consoleLabel.SetText(consoleLine);
    _modeLabel.SetText(modeLine);
    _usrcheatLabel.SetText(usrcheatLine);
    _touchLabel.SetText("Touch");
    UpdateTouchLabelText(0, 0);
    UpdateDebugPageText();

    AddChildTail(&_titleLabel);
    AddChildTail(&_userLabel);
    AddChildTail(&_birthdayLabel);
    AddChildTail(&_colorLabel);
    AddChildTail(&_consoleLanguageLabel);
    AddChildTail(&_messageLabel);
    AddChildTail(&_consoleLabel);
    AddChildTail(&_modeLabel);
    AddChildTail(&_usrcheatLabel);
    AddChildTail(&_touchLabel);
    AddChildTail(&_touchValueLabel);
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

void SettingsInfoBottomSheetView::UpdateDebugPageText()
{
    _pageTitleLabel.SetText("Debug");
    _pageSummaryLabel.SetText("");
    _pageStatusLabel.SetText(_debugMenuSelection == 0 ? "> Status:" : "  Status:");
    _pageValueLabel.SetText(_romBrowserController->IsDebugLogFileEnabled() ? "ON" : "OFF");
    _pageDetailLabel1.SetText(_debugMenuSelection == 1 ? "> View All Logs" : "  View All Logs");
    _pageMetaLabel.SetText("");
}

static const char16_t* getFirmwareColorText()
{
    static const char* colorKeys[16] =
    {
        "information_color_gray",
        "information_color_brown",
        "information_color_red",
        "information_color_pink",
        "information_color_orange",
        "information_color_yellow",
        "information_color_yellow_green",
        "information_color_green",
        "information_color_dark_green",
        "information_color_green_blue",
        "information_color_light_blue",
        "information_color_blue",
        "information_color_dark_blue",
        "information_color_dark_purple",
        "information_color_purple",
        "information_color_purple_red"
    };

    u8 color = PersonalData->theme;

    if (color < 16)
    {
        const char16_t* value = Localization::Translate(colorKeys[color]);
        if (value && value[0] != 0)
            return value;
    }

    return Localization::Translate("information_unknown");
}

static const char16_t* getFirmwareLanguageText()
{
    static const char* languageKeys[7] =
    {
        "information_language_japanese",
        "information_language_english",
        "information_language_french",
        "information_language_german",
        "information_language_italian",
        "information_language_spanish",
        "information_language_unknown"
    };

    u8 language = (u8)PersonalData->language;

    if (language < 7)
    {
        const char16_t* value = Localization::Translate(languageKeys[language]);
        if (value && value[0] != 0)
            return value;
    }

    return Localization::Translate("information_unknown");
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
        StringUtil::Copy(outText, Localization::Translate("information_unknown"), outTextLength);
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

    if (outIdx == 0)
    {
        StringUtil::Copy(outText, Localization::Translate("information_unknown"), outTextLength);
        return;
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

    if (outIdx == 0)
    {
        StringUtil::Copy(outText, Localization::Translate("information_unknown"), outTextLength);
        return;
    }

    outText[outIdx] = 0;
}

static void copyBirthDateFromFirmware(char16_t* outText, u32 outTextLength)
{
    if (!outText || outTextLength == 0)
        return;

    u8 day = PersonalData->birthDay;
    u8 month = PersonalData->birthMonth;

    if (day == 0 || day > 31 || month == 0 || month > 12)
    {
        StringUtil::Copy(outText, Localization::Translate("information_unknown"), outTextLength);
        return;
    }

    char dateBuf[16];
    mini_snprintf(dateBuf, sizeof(dateBuf), "%02d/%02d", day, month);
    copyAsciiToUtf16(outText, outTextLength, dateBuf);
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
    _page = Page::LogViewer;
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
    if (_page == page)
    {
        if (page == Page::DebugLogs)
            UpdateDebugPageText();
        else if (page == Page::LogFiles)
            ReloadLogFiles();
        else if (page == Page::LogViewer)
            RefreshLogViewerLabels();
        return;
    }
    _page = page;
    switch (_page)
    {
        case Page::DebugLogs: UpdateDebugPageText(); break;
        case Page::LogFiles: ReloadLogFiles(); break;
        case Page::LogViewer: RefreshLogViewerLabels(); break;
        case Page::Information:
        default: break;
    }
}

void SettingsInfoBottomSheetView::Update()
{
    BottomSheetView::Update();
    _titleLabel.SetPosition(TITLE_LABEL_X, _position.y + TITLE_LABEL_Y);

    if (_page == Page::Information)
    {
        int lineY = _position.y + INFO_FIRST_LABEL_Y;
        _userLabel.SetPosition(INFO_LEFT_LABEL_X, lineY);
        _birthdayLabel.SetPosition(INFO_RIGHT_LABEL_X, lineY);
        lineY += INFO_LINE_SPACING;
        _colorLabel.SetPosition(INFO_LEFT_LABEL_X, lineY);
        lineY += INFO_LINE_SPACING;
        _consoleLanguageLabel.SetPosition(INFO_LEFT_LABEL_X, lineY);
        lineY += INFO_LINE_SPACING;
        _messageLabel.SetPosition(INFO_LEFT_LABEL_X, lineY);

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
        return;
    }

    hideLabel(_userLabel);
    hideLabel(_birthdayLabel);
    hideLabel(_colorLabel);
    hideLabel(_consoleLanguageLabel);
    hideLabel(_messageLabel);
    hideLabel(_consoleLabel);
    hideLabel(_modeLabel);
    hideLabel(_usrcheatLabel);
    hideLabel(_touchLabel);
    hideLabel(_touchValueLabel);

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
        return;
    }

    if (_page == Page::DebugLogs)
    {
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
        hideLabel(_pageMetaLabel);
        hideLabels(_logListEntryLabels);
        hideLabels(_logViewerLineLabels);
        return;
    }

    _pageTitleLabel.SetPosition(AUX_TITLE_LABEL_X, _position.y + AUX_TITLE_LABEL_Y);
    _pageSummaryLabel.SetPosition(PAGE_LEFT_LABEL_X, _position.y + LOG_FILES_SUMMARY_LABEL_Y);
    hideLabel(_pageStatusLabel);
    hideLabel(_pageValueLabel);
    hideLabel(_pageDetailLabel1);

    if (_page == Page::LogFiles)
    {
        hideLabel(_pageMetaLabel);
        hideLabels(_logViewerLineLabels);
        for (int i = 0; i < kVisibleLogEntries; i++)
            _logListEntryLabels[i].SetPosition(PAGE_LEFT_LABEL_X, _position.y + LOG_FILES_LINE1_LABEL_Y + i * PAGE_LINE_SPACING);
        return;
    }
}

void SettingsInfoBottomSheetView::Draw(GraphicsContext& graphicsContext)
{
    graphicsContext.SetClipArea(GetBounds());

    u32 oldPrio = graphicsContext.SetPriority(1);

    {
        auto bgColor = _materialColorScheme->GetColor(md::sys::color::surfaceContainerLow);
        auto fgColor = _materialColorScheme->onSurface;
        auto fgVariant = _materialColorScheme->onSurfaceVariant;
        auto accentColor = _materialColorScheme->primary;
        auto offColor = _materialColorScheme->outline;

        _titleLabel.SetBackgroundColor(bgColor); _titleLabel.SetForegroundColor(fgColor);
        _userLabel.SetBackgroundColor(bgColor); _userLabel.SetForegroundColor(fgVariant);
        _birthdayLabel.SetBackgroundColor(bgColor); _birthdayLabel.SetForegroundColor(fgVariant);
        _messageLabel.SetBackgroundColor(bgColor); _messageLabel.SetForegroundColor(fgVariant);
        _colorLabel.SetBackgroundColor(bgColor); _colorLabel.SetForegroundColor(fgVariant);
        _consoleLanguageLabel.SetBackgroundColor(bgColor); _consoleLanguageLabel.SetForegroundColor(fgColor);
        _modeLabel.SetBackgroundColor(bgColor); _modeLabel.SetForegroundColor(fgVariant);
        _consoleLabel.SetBackgroundColor(bgColor); _consoleLabel.SetForegroundColor(fgVariant);
        _usrcheatLabel.SetBackgroundColor(bgColor); _usrcheatLabel.SetForegroundColor(fgVariant);
        _touchLabel.SetBackgroundColor(bgColor); _touchLabel.SetForegroundColor(accentColor);
        _touchValueLabel.SetBackgroundColor(bgColor); _touchValueLabel.SetForegroundColor(fgColor);
        _pageTitleLabel.SetBackgroundColor(bgColor); _pageTitleLabel.SetForegroundColor(accentColor);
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
        _pageMetaLabel.SetBackgroundColor(bgColor); _pageMetaLabel.SetForegroundColor(fgVariant);

        for (int i = 0; i < kVisibleLogEntries; i++)
        {
            const int entryIndex = _logFileScroll + i;
            _logListEntryLabels[i].SetBackgroundColor(bgColor);
            _logListEntryLabels[i].SetForegroundColor(
                (_page == Page::LogFiles && entryIndex == _selectedLogFile && entryIndex < _logFileCount)
                    ? accentColor
                    : fgVariant);
        }

        for (auto& label : _logViewerLineLabels)
        {
            label.SetBackgroundColor(bgColor);
            label.SetForegroundColor(fgColor);
        }

        BottomSheetView::Draw(graphicsContext);
    }

    graphicsContext.SetPriority(oldPrio);
    graphicsContext.ResetClipArea();
}

bool SettingsInfoBottomSheetView::HandleInput(const InputProvider& inputProvider, FocusManager& focusManager)
{
    (void)focusManager;

    switch (_page)
    {
        case Page::Information:
            if (inputProvider.Triggered(InputKey::B))
                return _romBrowserController->HideDisplayInfo(), true;
            if (inputProvider.Triggered(InputKey::R))
                return SetPage(Page::DebugLogs), true;
            return false;
        case Page::DebugLogs:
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
                if (_debugMenuSelection < 1)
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
            if (inputProvider.Triggered(InputKey::A))
            {
                if (_debugMenuSelection == 0)
                {
                    _romBrowserController->SetDebugLogFileEnabled(!_romBrowserController->IsDebugLogFileEnabled());
                    UpdateDebugPageText();
                }
                else
                {
                    SetPage(Page::LogFiles);
                }
                return true;
            }
            return false;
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
    {
        _touchX = event.position.x;
        _touchY = event.position.y;
        UpdateTouchLabelText(_touchX, _touchY);
    }
    return false;
}

void SettingsInfoBottomSheetView::OnDismissed()
{
    _romBrowserController->HideDisplayInfo();
}
