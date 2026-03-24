#include <cstring>
#include "common.h"
#include "core/mini-printf.h"
#include "core/StringUtil.h"
#include "gui/Alignment.h"
#include "gui/GraphicsContext.h"
#include "gui/VramContext.h"
#include "gui/input/InputProvider.h"
#include "themes/material/MaterialColorScheme.h"
#include "themes/IFontRepository.h"
#include "../../IRomBrowserController.h"
#include "../../RomHeaderUtil.h"
#include "GbaSlot2Info.h"
#include "Slot2BottomSheetView.h"

#define TITLE_X                     12
#define TITLE_Y                     12
#define STATUS_X                    50
#define STATUS_Y                    14
#define IDENTITY_X                  104
#define IDENTITY_Y                  12
#define FIELD_GAP                   4

#define ROW1_Y                      34
#define ROW2_Y                      50
#define ROW3_Y                      68
#define ROW4_Y                      86
#define ROW5_Y                      104
#define ROW6_Y                      122
#define CHIP_Y                      138

#define TITLE_CAPTION_X             12

#define GAME_CODE_CAPTION_X         12
#define MAKER_CAPTION_X             112

#define OFFSET_CAPTION_X            12
#define LOGO_CAPTION_X              112
#define FIX_CAPTION_X               156

#define UNIT_CAPTION_X              12
#define DEV_CAPTION_X               80
#define VER_CAPTION_X               138

#define COMPLEMENT_CAPTION_X        12
#define CHECK_CAPTION_X             112
#define UNUSED_CAPTION_X            178

#define SAVE_TYPE_CAPTION_X         12
#define FIELD_VALUE_X(captionX, captionLabel) \
    ((captionX) + static_cast<int>((captionLabel).GetStringWidth()) + FIELD_GAP)

#define CHIP_WIDTH                  64
#define LAUNCH_GBA_CHIP_X           12

namespace
{

static bool isSameSlot2Cartridge(const GbaSlot2HeaderInfo& lhs, const GbaSlot2HeaderInfo& rhs)
{
    return lhs.inserted == rhs.inserted
        && lhs.present == rhs.present
        && lhs.version == rhs.version
        && lhs.checksum == rhs.checksum
        && std::memcmp(lhs.gameCode, rhs.gameCode, sizeof(lhs.gameCode)) == 0
        && std::memcmp(lhs.title, rhs.title, sizeof(lhs.title)) == 0;
}

static u32 decodeGbaEntryPointOffset(u32 entryPoint)
{
    u32 branchOffset = (entryPoint & 0x00FFFFFF) << 2;
    if (branchOffset & 0x02000000)
        branchOffset |= 0xFC000000;

    return static_cast<u32>(static_cast<s32>(0x08000008) + static_cast<s32>(branchOffset));
}

static const char* getRegionTextOrCode(char regionCode, char fallback[2])
{
    const char* regionText = RomHeaderUtil::GetRegionCodeText(regionCode);
    if (regionText)
        return regionText;

    if (regionCode == 0)
        return nullptr;

    fallback[0] = RomHeaderUtil::ToUpperAscii(regionCode);
    fallback[1] = 0;
    return fallback;
}

static void buildIdentityLabelText(char16_t* outText, u32 outTextLength, const GbaSlot2HeaderInfo& header)
{
    if (!outText || outTextLength == 0)
        return;

    outText[0] = 0;
    if (!header.present || header.gameCode[0] == 0)
        return;

    char regionFallback[2] = { 0 };
    const char* regionText = getRegionTextOrCode(header.gameCode[3], regionFallback);

    char buffer[24];
    if (regionText && regionText[0] != 0)
        mini_snprintf(buffer, sizeof(buffer), "AGB - %s - %s", header.gameCode, regionText);
    else
        mini_snprintf(buffer, sizeof(buffer), "AGB - %s", header.gameCode);
    StringUtil::Copy(outText, buffer, outTextLength);
}

static u32 packFourCharacterCode(const char text[5])
{
    return ((u32)(u8)text[0] << 24)
        | ((u32)(u8)text[1] << 16)
        | ((u32)(u8)text[2] << 8)
        | (u32)(u8)text[3];
}

static void buildMakerCodeDisplayText(char* outText, u32 outTextLength, const GbaSlot2HeaderInfo& header)
{
    if (!outText || outTextLength == 0)
        return;

    outText[0] = 0;
    if (header.makerCode[0] != 0 && header.makerCode[1] != 0)
    {
        outText[0] = header.makerCode[0];
        outText[1] = header.makerCode[1];
        outText[2] = 0;
        return;
    }

    mini_snprintf(outText, outTextLength, "%04X", header.makerCodeRaw);
}

static void setValueTextOrDash(Label2DView& label, const char* text)
{
    label.SetText((text && text[0] != 0) ? text : "-");
}

static const char* getDisplayedSaveTypeLabel(const GbaSlot2CartridgeInfo& info)
{
    return info.saveTypeLabel[0] != 0
        ? info.saveTypeLabel
        : GetGbaSlot2SaveTypeLabel(info.saveType);
}

static void setStatusValueText(Label2DView& label, bool ok)
{
    label.SetText(ok ? "OK" : "BAD");
}

static void setInfoValuePosition(Label2DView& label, bool visible, int x, int y)
{
    label.SetPosition(visible ? x : -320, visible ? y : -320);
}

static void applyCaptionStyle(
    Label2DView& label,
    const MaterialColorScheme& materialColorScheme,
    const Rgb<8, 8, 8>& bgColor)
{
    label.SetBackgroundColor(bgColor);
    label.SetForegroundColor(materialColorScheme.onSurfaceVariant);
}

static void applyValueStyle(
    Label2DView& label,
    const MaterialColorScheme& materialColorScheme)
{
    label.SetBackgroundColor(materialColorScheme.surfaceContainerHighest);
    label.SetForegroundColor(materialColorScheme.primary);
}

static void applyStatusValueStyle(
    Label2DView& label,
    const MaterialColorScheme& materialColorScheme,
    bool ok)
{
    if (ok)
    {
        label.SetBackgroundColor(materialColorScheme.secondaryContainer);
        label.SetForegroundColor(materialColorScheme.onSecondaryContainer);
        return;
    }

    label.SetBackgroundColor(materialColorScheme.surfaceBright);
    label.SetForegroundColor(materialColorScheme.onSurfaceVariant);
}

} // namespace

Slot2BottomSheetView::Slot2BottomSheetView(
    IRomBrowserController* romBrowserController,
    const MaterialColorScheme* materialColorScheme,
    const IFontRepository* fontRepository)
    : _romBrowserController(romBrowserController)
    , _materialColorScheme(materialColorScheme)
    , _titleLabel(42, 16, 8, fontRepository->GetFont(FontType::Medium11))
    , _identityLabel(140, 16, 28, fontRepository->GetFont(FontType::Medium7_5))
    , _statusLabel(184, 16, 56, fontRepository->GetFont(FontType::Medium7_5))

    , _titleCaptionLabel(32, 16, 8, fontRepository->GetFont(FontType::Medium7_5))
    , _titleValueLabel(126, 16, 20, fontRepository->GetFont(FontType::Medium7_5))

    , _gameCodeCaptionLabel(44, 16, 10, fontRepository->GetFont(FontType::Medium7_5))
    , _gameCodeValueLabel(76, 16, 18, fontRepository->GetFont(FontType::Medium7_5))

    , _makerCaptionLabel(30, 16, 8, fontRepository->GetFont(FontType::Medium7_5))
    , _makerValueLabel(116, 16, 40, fontRepository->GetFont(FontType::Medium7_5))

    , _offsetCaptionLabel(74, 16, 15, fontRepository->GetFont(FontType::Medium7_5))
    , _offsetValueLabel(74, 16, 12, fontRepository->GetFont(FontType::Medium7_5))

    , _logoCaptionLabel(24, 16, 8, fontRepository->GetFont(FontType::Medium7_5))
    , _logoValueLabel(24, 16, 6, fontRepository->GetFont(FontType::Medium7_5))

    , _fixCaptionLabel(18, 16, 6, fontRepository->GetFont(FontType::Medium7_5))
    , _fixValueLabel(24, 16, 6, fontRepository->GetFont(FontType::Medium7_5))

    , _unitCaptionLabel(75, 16, 15, fontRepository->GetFont(FontType::Medium7_5))
    , _unitValueLabel(20, 16, 6, fontRepository->GetFont(FontType::Medium7_5))

    , _devCaptionLabel(35, 16, 8, fontRepository->GetFont(FontType::Medium7_5))
    , _devValueLabel(20, 16, 6, fontRepository->GetFont(FontType::Medium7_5))

    , _verCaptionLabel(40, 16, 8, fontRepository->GetFont(FontType::Medium7_5))
    , _verValueLabel(20, 16, 6, fontRepository->GetFont(FontType::Medium7_5))

    , _checkCaptionLabel(42, 16, 10, fontRepository->GetFont(FontType::Medium7_5))
    , _checkValueLabel(30, 16, 10, fontRepository->GetFont(FontType::Medium7_5))

    , _complementCaptionLabel(52, 16, 12, fontRepository->GetFont(FontType::Medium7_5))
    , _complementValueLabel(44, 16, 10, fontRepository->GetFont(FontType::Medium7_5))
    , _complementStatusValueLabel(24, 16, 6, fontRepository->GetFont(FontType::Medium7_5))

    , _unusedCaptionLabel(38, 16, 8, fontRepository->GetFont(FontType::Medium7_5))
    , _unusedValueLabel(24, 16, 6, fontRepository->GetFont(FontType::Medium7_5))

    , _saveTypeCaptionLabel(44, 16, 10, fontRepository->GetFont(FontType::Medium7_5))
    , _saveTypeValueLabel(188, 16, 28, fontRepository->GetFont(FontType::Medium7_5))
    , _launchGbaChip(md::sys::color::surfaceContainerHighest, materialColorScheme, fontRepository)
{
    _titleLabel.SetText(u"Slot-2");
    AddChildTail(&_titleLabel);

    _identityLabel.SetHorizontalAlignment(Alignment::End);
    _identityLabel.SetEllipsis(true);
    AddChildTail(&_identityLabel);

    _statusLabel.SetText("");
    _statusLabel.SetHorizontalAlignment(Alignment::Start);
    _statusLabel.SetEllipsis(true);
    AddChildTail(&_statusLabel);

    _titleCaptionLabel.SetText(u"Title:");
    _gameCodeCaptionLabel.SetText(u"Game Code:");
    _makerCaptionLabel.SetText(u"Maker:");
    _offsetCaptionLabel.SetText(u"Start Offset:");
    _logoCaptionLabel.SetText(u"Logo:");
    _fixCaptionLabel.SetText(u"Fix:");
    _unitCaptionLabel.SetText(u"Unit Code:");
    _devCaptionLabel.SetText(u"Device:");
    _verCaptionLabel.SetText(u"Version:");
    _checkCaptionLabel.SetText(u"Checksum:");
    _complementCaptionLabel.SetText(u"Complement:");
    _unusedCaptionLabel.SetText(u"Unused:");
    _saveTypeCaptionLabel.SetText(u"Save Type:");

    _logoValueLabel.SetHorizontalAlignment(Alignment::Start);
    _fixValueLabel.SetHorizontalAlignment(Alignment::Start);
    _unitValueLabel.SetHorizontalAlignment(Alignment::Start);
    _devValueLabel.SetHorizontalAlignment(Alignment::Start);
    _verValueLabel.SetHorizontalAlignment(Alignment::Start);
    _complementValueLabel.SetHorizontalAlignment(Alignment::Start);
    _complementStatusValueLabel.SetHorizontalAlignment(Alignment::Start);
    _unusedValueLabel.SetHorizontalAlignment(Alignment::Start);

    AddChildTail(&_titleCaptionLabel);
    AddChildTail(&_titleValueLabel);
    AddChildTail(&_gameCodeCaptionLabel);
    AddChildTail(&_gameCodeValueLabel);
    AddChildTail(&_makerCaptionLabel);
    AddChildTail(&_makerValueLabel);
    AddChildTail(&_offsetCaptionLabel);
    AddChildTail(&_offsetValueLabel);
    AddChildTail(&_logoCaptionLabel);
    AddChildTail(&_logoValueLabel);
    AddChildTail(&_fixCaptionLabel);
    AddChildTail(&_fixValueLabel);
    AddChildTail(&_unitCaptionLabel);
    AddChildTail(&_unitValueLabel);
    AddChildTail(&_devCaptionLabel);
    AddChildTail(&_devValueLabel);
    AddChildTail(&_verCaptionLabel);
    AddChildTail(&_verValueLabel);
    AddChildTail(&_checkCaptionLabel);
    AddChildTail(&_checkValueLabel);
    AddChildTail(&_complementCaptionLabel);
    AddChildTail(&_complementValueLabel);
    AddChildTail(&_complementStatusValueLabel);
    AddChildTail(&_unusedCaptionLabel);
    AddChildTail(&_unusedValueLabel);
    AddChildTail(&_saveTypeCaptionLabel);
    AddChildTail(&_saveTypeValueLabel);
    _launchGbaChip.SetText(u"Boot");
    _launchGbaChip.SetCenteredText(true);
    _launchGbaChip.SetMinWidth(CHIP_WIDTH);
    _launchGbaChip.SetFixedWidth(CHIP_WIDTH);
    AddChildTail(&_launchGbaChip);

    RefreshInfo();
    _detectCounter = kDetectInterval;
}

void Slot2BottomSheetView::SetGraphics(const ChipView::VramToken& chipVramToken)
{
    _launchGbaChip.SetGraphics(chipVramToken);
}

void Slot2BottomSheetView::InitVram(const VramContext& vramContext)
{
    BottomSheetView::InitVram(vramContext);
}

void Slot2BottomSheetView::RefreshInfoLabels()
{
    const GbaSlot2HeaderInfo& header = _cachedInfo.header;

    char buffer[32];
    char makerText[64];
    char makerCodeText[8] = { 0 };
    const char* makerName = GetGbaMakerName(header.makerCode);

    setValueTextOrDash(_titleValueLabel, header.title);

    mini_snprintf(buffer, sizeof(buffer), "0x%08lX",
        static_cast<unsigned long>(packFourCharacterCode(header.gameCode)));
    _gameCodeValueLabel.SetText(buffer);

    buildMakerCodeDisplayText(makerCodeText, sizeof(makerCodeText), header);
    if (makerName && makerName[0] != 0)
        mini_snprintf(makerText, sizeof(makerText), "%s (%s)", makerCodeText, makerName);
    else
        mini_snprintf(makerText, sizeof(makerText), "%s", makerCodeText);
    setValueTextOrDash(_makerValueLabel, makerText);

    mini_snprintf(buffer, sizeof(buffer), "0x%08lX", static_cast<unsigned long>(decodeGbaEntryPointOffset(header.entryPoint)));
    _offsetValueLabel.SetText(buffer);

    setStatusValueText(_logoValueLabel, header.logoValid);
    setStatusValueText(_fixValueLabel, header.fixedValue == 0x96);

    mini_snprintf(buffer, sizeof(buffer), "%02X", header.unitCode);
    _unitValueLabel.SetText(buffer);
    mini_snprintf(buffer, sizeof(buffer), "%02X", header.deviceCode);
    _devValueLabel.SetText(buffer);
    mini_snprintf(buffer, sizeof(buffer), "%02X", header.version);
    _verValueLabel.SetText(buffer);

    mini_snprintf(buffer, sizeof(buffer), "%04X", header.checksum);
    _checkValueLabel.SetText(buffer);

    mini_snprintf(buffer, sizeof(buffer), "%02X / %02X", header.complement, header.computedComplement);
    _complementValueLabel.SetText(buffer);
    setStatusValueText(_complementStatusValueLabel, header.complement == header.computedComplement);

    setStatusValueText(_unusedValueLabel, header.unusedDataValid);
    setValueTextOrDash(_saveTypeValueLabel, getDisplayedSaveTypeLabel(_cachedInfo));

    UpdateIdentityUi(_cachedInfo);
}

void Slot2BottomSheetView::SetEmptyInfoLabels()
{
    _identityLabel.SetText(u"");
    _titleValueLabel.SetText("");
    _gameCodeValueLabel.SetText("");
    _makerValueLabel.SetText("");
    _offsetValueLabel.SetText("");
    _logoValueLabel.SetText("");
    _fixValueLabel.SetText("");
    _unitValueLabel.SetText("");
    _devValueLabel.SetText("");
    _verValueLabel.SetText("");
    _checkValueLabel.SetText("");
    _complementValueLabel.SetText("");
    _complementStatusValueLabel.SetText("");
    _unusedValueLabel.SetText("");
    _saveTypeValueLabel.SetText("");
}

void Slot2BottomSheetView::UpdateIdentityUi(const GbaSlot2CartridgeInfo& info)
{
    char16_t identityText[28] = {};
    buildIdentityLabelText(identityText, sizeof(identityText) / sizeof(identityText[0]), info.header);
    _identityLabel.SetText(identityText);
}

void Slot2BottomSheetView::SetStatusMessage(const char* text)
{
    _showStatusMessage = text && text[0] != 0;
    _statusLabel.SetText(_showStatusMessage ? text : "");
}

void Slot2BottomSheetView::ContinueSaveTypeDetection()
{
    if (!_saveTypeDetectionActive || !_hasCachedInfo || !_cachedInfo.header.present)
        return;

    const u64 startTick = gTickCounter.GetValue();
    do
    {
        if (AdvanceGbaSlot2SaveTypeDetection(
                _saveTypeDetectionState,
                kSaveTypeWordsPerChunk,
                _cachedInfo.saveType,
                _cachedInfo.saveTypeLabel))
        {
            _saveTypeDetectionActive = false;
            RefreshInfoLabels();
            return;
        }
    }
    while (TickCounter::TicksToMicroSeconds((u32)(gTickCounter.GetValue() - startTick))
        < kSaveTypeDetectBudgetUs);
}

void Slot2BottomSheetView::RefreshInfo()
{
    GbaSlot2HeaderInfo header;

    ReadGbaSlot2HeaderInfo(header);
    if (!header.present)
        TryDetectSlot2PeripheralInfo(header);

    if (!header.inserted)
    {
        _cachedInfo = GbaSlot2CartridgeInfo();
        _hasCachedInfo = false;
        _showInfoGrid = false;
        _showGbaLaunchChip = false;
        _saveTypeDetectionActive = false;
        ResetGbaSlot2SaveTypeDetection(_saveTypeDetectionState);
        SetEmptyInfoLabels();
        SetStatusMessage(_wasCartridgePresent
            ? "Cartridge removed"
            : "Insert a cartridge into Slot-2");
        _wasCartridgePresent = false;
        return;
    }

    _showInfoGrid = header.present;
    _showGbaLaunchChip = header.present;

    if (!header.present)
    {
        _cachedInfo = GbaSlot2CartridgeInfo();
        _cachedInfo.header = header;
        _hasCachedInfo = true;
        _saveTypeDetectionActive = false;
        ResetGbaSlot2SaveTypeDetection(_saveTypeDetectionState);
        SetEmptyInfoLabels();
        if (header.deviceName[0] != 0)
        {
            char statusText[64];
            mini_snprintf(statusText, sizeof(statusText), "Detected: %s", header.deviceName);
            SetStatusMessage(statusText);
        }
        else
        {
            SetStatusMessage("Non-GBA Slot-2 device detected");
        }
        _wasCartridgePresent = true;
        return;
    }

    if (!_hasCachedInfo || !isSameSlot2Cartridge(header, _cachedInfo.header))
    {
        _cachedInfo = GbaSlot2CartridgeInfo();
        _cachedInfo.header = header;
        _hasCachedInfo = true;
        _saveTypeDetectionActive = true;
        ResetGbaSlot2SaveTypeDetection(_saveTypeDetectionState);
        RefreshInfoLabels();
    }

    SetStatusMessage("");
    _wasCartridgePresent = true;
}

void Slot2BottomSheetView::Update()
{
    BottomSheetView::Update();

    if (--_detectCounter <= 0)
    {
        _detectCounter = kDetectInterval;
        RefreshInfo();
    }

    ContinueSaveTypeDetection();

    const int baseY = _position.y;

    _titleLabel.SetPosition(TITLE_X, baseY + TITLE_Y);
    _identityLabel.SetPosition(_showInfoGrid ? IDENTITY_X : -320,
        _showInfoGrid ? baseY + IDENTITY_Y : -320);
    _statusLabel.SetPosition(_showStatusMessage ? STATUS_X : -320,
        _showStatusMessage ? baseY + STATUS_Y : -320);

    const int titleValueX = FIELD_VALUE_X(TITLE_CAPTION_X, _titleCaptionLabel);
    const int gameCodeValueX = FIELD_VALUE_X(GAME_CODE_CAPTION_X, _gameCodeCaptionLabel);
    const int makerValueX = FIELD_VALUE_X(MAKER_CAPTION_X, _makerCaptionLabel);
    const int offsetValueX = FIELD_VALUE_X(OFFSET_CAPTION_X, _offsetCaptionLabel);
    const int logoValueX = FIELD_VALUE_X(LOGO_CAPTION_X, _logoCaptionLabel);
    const int fixValueX = FIELD_VALUE_X(FIX_CAPTION_X, _fixCaptionLabel);
    const int unitValueX = FIELD_VALUE_X(UNIT_CAPTION_X, _unitCaptionLabel);
    const int devValueX = FIELD_VALUE_X(DEV_CAPTION_X, _devCaptionLabel);
    const int verValueX = FIELD_VALUE_X(VER_CAPTION_X, _verCaptionLabel);
    const int checkValueX = FIELD_VALUE_X(CHECK_CAPTION_X, _checkCaptionLabel);
    const int complementValueX = FIELD_VALUE_X(COMPLEMENT_CAPTION_X, _complementCaptionLabel);
    const int complementStatusValueX = FIELD_VALUE_X(complementValueX, _complementValueLabel);
    const int unusedValueX = FIELD_VALUE_X(UNUSED_CAPTION_X, _unusedCaptionLabel);
    const int saveTypeValueX = FIELD_VALUE_X(SAVE_TYPE_CAPTION_X, _saveTypeCaptionLabel);

    _titleCaptionLabel.SetPosition(TITLE_CAPTION_X, baseY + ROW1_Y);
    _gameCodeCaptionLabel.SetPosition(GAME_CODE_CAPTION_X, baseY + ROW2_Y);
    _makerCaptionLabel.SetPosition(MAKER_CAPTION_X, baseY + ROW2_Y);
    _offsetCaptionLabel.SetPosition(OFFSET_CAPTION_X, baseY + ROW3_Y);
    _logoCaptionLabel.SetPosition(LOGO_CAPTION_X, baseY + ROW3_Y);
    _fixCaptionLabel.SetPosition(FIX_CAPTION_X, baseY + ROW3_Y);
    _unitCaptionLabel.SetPosition(UNIT_CAPTION_X, baseY + ROW4_Y);
    _devCaptionLabel.SetPosition(DEV_CAPTION_X, baseY + ROW4_Y);
    _verCaptionLabel.SetPosition(VER_CAPTION_X, baseY + ROW4_Y);
    _checkCaptionLabel.SetPosition(CHECK_CAPTION_X, baseY + ROW5_Y);
    _complementCaptionLabel.SetPosition(COMPLEMENT_CAPTION_X, baseY + ROW5_Y);
    _unusedCaptionLabel.SetPosition(UNUSED_CAPTION_X, baseY + ROW5_Y);
    _saveTypeCaptionLabel.SetPosition(SAVE_TYPE_CAPTION_X, baseY + ROW6_Y);

    setInfoValuePosition(_titleValueLabel, _showInfoGrid, titleValueX, baseY + ROW1_Y);
    setInfoValuePosition(_gameCodeValueLabel, _showInfoGrid, gameCodeValueX, baseY + ROW2_Y);
    setInfoValuePosition(_makerValueLabel, _showInfoGrid, makerValueX, baseY + ROW2_Y);
    setInfoValuePosition(_offsetValueLabel, _showInfoGrid, offsetValueX, baseY + ROW3_Y);
    setInfoValuePosition(_logoValueLabel, _showInfoGrid, logoValueX, baseY + ROW3_Y);
    setInfoValuePosition(_fixValueLabel, _showInfoGrid, fixValueX, baseY + ROW3_Y);
    setInfoValuePosition(_unitValueLabel, _showInfoGrid, unitValueX, baseY + ROW4_Y);
    setInfoValuePosition(_devValueLabel, _showInfoGrid, devValueX, baseY + ROW4_Y);
    setInfoValuePosition(_verValueLabel, _showInfoGrid, verValueX, baseY + ROW4_Y);
    setInfoValuePosition(_checkValueLabel, _showInfoGrid, checkValueX, baseY + ROW5_Y);
    setInfoValuePosition(_complementValueLabel, _showInfoGrid, complementValueX, baseY + ROW5_Y);
    setInfoValuePosition(_complementStatusValueLabel, _showInfoGrid, complementStatusValueX, baseY + ROW5_Y);
    setInfoValuePosition(_unusedValueLabel, _showInfoGrid, unusedValueX, baseY + ROW5_Y);
    setInfoValuePosition(_saveTypeValueLabel, _showInfoGrid, saveTypeValueX, baseY + ROW6_Y);

    _launchGbaChip.SetPosition(_showGbaLaunchChip ? LAUNCH_GBA_CHIP_X : -320,
        _showGbaLaunchChip ? baseY + CHIP_Y : -320);
}

void Slot2BottomSheetView::Draw(GraphicsContext& graphicsContext)
{
    graphicsContext.SetClipArea(GetBounds());
    u32 oldPrio = graphicsContext.SetPriority(1);

    const auto bgColor = _materialColorScheme->GetColor(md::sys::color::surfaceContainerLow);
    _titleLabel.SetBackgroundColor(bgColor);
    _titleLabel.SetForegroundColor(_materialColorScheme->onSurface);
    _identityLabel.SetBackgroundColor(bgColor);
    _identityLabel.SetForegroundColor(_materialColorScheme->onSurfaceVariant);
    _statusLabel.SetBackgroundColor(bgColor);
    _statusLabel.SetForegroundColor(_materialColorScheme->onSurfaceVariant);

    applyCaptionStyle(_titleCaptionLabel, *_materialColorScheme, bgColor);
    applyCaptionStyle(_gameCodeCaptionLabel, *_materialColorScheme, bgColor);
    applyCaptionStyle(_makerCaptionLabel, *_materialColorScheme, bgColor);
    applyCaptionStyle(_offsetCaptionLabel, *_materialColorScheme, bgColor);
    applyCaptionStyle(_logoCaptionLabel, *_materialColorScheme, bgColor);
    applyCaptionStyle(_fixCaptionLabel, *_materialColorScheme, bgColor);
    applyCaptionStyle(_unitCaptionLabel, *_materialColorScheme, bgColor);
    applyCaptionStyle(_devCaptionLabel, *_materialColorScheme, bgColor);
    applyCaptionStyle(_verCaptionLabel, *_materialColorScheme, bgColor);
    applyCaptionStyle(_checkCaptionLabel, *_materialColorScheme, bgColor);
    applyCaptionStyle(_complementCaptionLabel, *_materialColorScheme, bgColor);
    applyCaptionStyle(_unusedCaptionLabel, *_materialColorScheme, bgColor);
    applyCaptionStyle(_saveTypeCaptionLabel, *_materialColorScheme, bgColor);

    applyValueStyle(_titleValueLabel, *_materialColorScheme);
    applyValueStyle(_gameCodeValueLabel, *_materialColorScheme);
    applyValueStyle(_makerValueLabel, *_materialColorScheme);
    applyValueStyle(_offsetValueLabel, *_materialColorScheme);
    applyValueStyle(_unitValueLabel, *_materialColorScheme);
    applyValueStyle(_devValueLabel, *_materialColorScheme);
    applyValueStyle(_verValueLabel, *_materialColorScheme);
    applyValueStyle(_checkValueLabel, *_materialColorScheme);
    applyValueStyle(_complementValueLabel, *_materialColorScheme);
    applyValueStyle(_saveTypeValueLabel, *_materialColorScheme);

    applyStatusValueStyle(_logoValueLabel, *_materialColorScheme, _cachedInfo.header.logoValid);
    applyStatusValueStyle(_fixValueLabel, *_materialColorScheme, _cachedInfo.header.fixedValue == 0x96);
    applyStatusValueStyle(_complementStatusValueLabel, *_materialColorScheme,
        _cachedInfo.header.complement == _cachedInfo.header.computedComplement);
    applyStatusValueStyle(_unusedValueLabel, *_materialColorScheme, _cachedInfo.header.unusedDataValid);

    BottomSheetView::Draw(graphicsContext);

    graphicsContext.SetPriority(oldPrio);
    graphicsContext.ResetClipArea();
}

bool Slot2BottomSheetView::HandleInput(
    const InputProvider& inputProvider, FocusManager& focusManager)
{
    (void)focusManager;

    if (inputProvider.Triggered(InputKey::A))
    {
        if (!_showGbaLaunchChip)
            return false;

        ActivateGbaBootChip();
        return true;
    }

    if (inputProvider.Triggered(InputKey::B))
    {
        _romBrowserController->HideSlot2Cartridge();
        return true;
    }

    return false;
}

void Slot2BottomSheetView::OnDismissed()
{
    _romBrowserController->HideSlot2Cartridge();
}

void Slot2BottomSheetView::Focus(FocusManager& focusManager)
{
    if (_showGbaLaunchChip)
        focusManager.Focus(&_launchGbaChip);
    else
        focusManager.Unfocus();
}

View* Slot2BottomSheetView::MoveFocus(View* currentFocus,
    FocusMoveDirection direction, View* source)
{
    (void)currentFocus;
    (void)direction;
    (void)source;
    return nullptr;
}

void Slot2BottomSheetView::ActivateGbaBootChip()
{
    RefreshInfo();

    if (!_cachedInfo.header.inserted)
    {
        _romBrowserController->HideSlot2Cartridge();
        return;
    }

    if (_showGbaLaunchChip)
        _romBrowserController->LaunchSlot2GbaCartridge();
}
