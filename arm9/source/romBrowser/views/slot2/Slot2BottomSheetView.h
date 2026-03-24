#pragma once
#include "../BottomSheetView.h"
#include "../ChipView.h"
#include "gui/FocusManager.h"
#include "gui/views/Label2DView.h"
#include "GbaSlot2Info.h"

class MaterialColorScheme;
class IFontRepository;
class IRomBrowserController;
class VramContext;

class Slot2BottomSheetView : public BottomSheetView
{
public:
    Slot2BottomSheetView(
        IRomBrowserController* romBrowserController,
        const MaterialColorScheme* materialColorScheme,
        const IFontRepository* fontRepository);

    void SetGraphics(const ChipView::VramToken& chipVramToken);

    void InitVram(const VramContext& vramContext) override;
    void Update() override;
    void Draw(GraphicsContext& graphicsContext) override;

    bool HandleInput(const InputProvider& inputProvider, FocusManager& focusManager) override;
    void OnDismissed() override;

    void Focus(FocusManager& focusManager) override;
    View* MoveFocus(View* currentFocus, FocusMoveDirection direction, View* source) override;

    bool AllowDismissGestures() const override { return true; }

private:
    static constexpr int kDetectInterval = 30;
    static constexpr u32 kSaveTypeDetectBudgetUs = 1500;
    static constexpr u32 kSaveTypeWordsPerChunk = 4096;

    IRomBrowserController* _romBrowserController;
    const MaterialColorScheme* _materialColorScheme;
    bool _wasCartridgePresent = false;
    bool _showInfoGrid = false;
    bool _showStatusMessage = false;
    bool _showGbaLaunchChip = false;
    GbaSlot2CartridgeInfo _cachedInfo;
    bool _hasCachedInfo = false;
    GbaSlot2SaveTypeDetectionState _saveTypeDetectionState;
    bool _saveTypeDetectionActive = false;

    Label2DView _titleLabel;
    Label2DView _identityLabel;
    Label2DView _statusLabel;

    Label2DView _titleCaptionLabel;
    Label2DView _titleValueLabel;
    Label2DView _gameCodeCaptionLabel;
    Label2DView _gameCodeValueLabel;
    Label2DView _makerCaptionLabel;
    Label2DView _makerValueLabel;
    Label2DView _offsetCaptionLabel;
    Label2DView _offsetValueLabel;
    Label2DView _logoCaptionLabel;
    Label2DView _logoValueLabel;
    Label2DView _fixCaptionLabel;
    Label2DView _fixValueLabel;
    Label2DView _unitCaptionLabel;
    Label2DView _unitValueLabel;
    Label2DView _devCaptionLabel;
    Label2DView _devValueLabel;
    Label2DView _verCaptionLabel;
    Label2DView _verValueLabel;
    Label2DView _checkCaptionLabel;
    Label2DView _checkValueLabel;
    Label2DView _complementCaptionLabel;
    Label2DView _complementValueLabel;
    Label2DView _complementStatusValueLabel;
    Label2DView _unusedCaptionLabel;
    Label2DView _unusedValueLabel;
    Label2DView _saveTypeCaptionLabel;
    Label2DView _saveTypeValueLabel;
    ChipView _launchGbaChip;

    int _detectCounter = 0;

    void RefreshInfo();
    void RefreshInfoLabels();
    void SetEmptyInfoLabels();
    void SetStatusMessage(const char* text);
    void ContinueSaveTypeDetection();
    void UpdateIdentityUi(const GbaSlot2CartridgeInfo& info);
    void ActivateGbaBootChip();
};
