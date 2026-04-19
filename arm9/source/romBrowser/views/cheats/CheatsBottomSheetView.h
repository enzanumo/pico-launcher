#pragma once
#include <memory>
#include "romBrowser/views/BottomSheetView.h"
#include "gui/views/Label2DView.h"
#include "gui/views/RecyclerView.h"
#include "romBrowser/viewModels/CheatsViewModel.h"
#include "CheatsAdapter.h"
#include "CheatListItemView.h"

class MaterialColorScheme;
class IFontRepository;
class IVramManager;

/// @brief Bottom sheet for browsing and enabling/disabling cheats.
class CheatsBottomSheetView : public BottomSheetView
{
public:
    CheatsBottomSheetView(std::unique_ptr<CheatsViewModel> viewModel,
        const MaterialColorScheme* materialColorScheme, const IFontRepository* fontRepository,
        FocusManager* focusManager);

    ~CheatsBottomSheetView() override
    {
        _cheatListRecycler.reset();
        if (_cheatsAdapter != nullptr)
        {
            delete _cheatsAdapter;
        }
    }

    void InitVram(const VramContext& vramContext) override;
    void Update() override;
    void Draw(GraphicsContext& graphicsContext) override;
    void VBlank() override;
    View* MoveFocus(View* currentFocus, FocusMoveDirection direction, View* source) override;
    bool HandleInput(const InputProvider& inputProvider, FocusManager& focusManager) override;

    void OnDismissed() override;
    bool HandleTouch(const TouchEvent& event, FocusManager& focusManager) override;

    void Focus(FocusManager& focusManager) override
    {
        _cheatListRecycler->Focus(focusManager);
    }

private:
    enum class TitleScrollPhase
    {
        PauseAtStart,
        Scrolling
    };

    std::unique_ptr<CheatsViewModel> _viewModel;
    Label2DView _titleLabel;
    Label2DView _totalCLabel;
    Label2DView _statusLabel;
    Label2DView _descriptionPreviewLabel;
    Label2DView _descriptionLabel;
    std::unique_ptr<RecyclerView> _cheatListRecycler;
    CheatsAdapter* _cheatsAdapter = nullptr;
    const MaterialColorScheme* _materialColorScheme;
    const IFontRepository* _fontRepository;
    IVramManager* _objVramManager = nullptr;
    FocusManager* _focusManager;
    CheatListItemView::VramOffsets _vramOffsets;
    u32 _savedVramState = 0;
    int _lastFocusedFolderIndex = 0;
    int _selectedModeReturnIndex = 0;
    bool _isDescriptionMode = false;
    bool _descriptionTouchDownReceived = false;
    int _descriptionModeSelectedIndex = 0;
    int _descriptionPreviewSelectedIndex = -1;
    bool _descriptionPreviewSelectedOnlyMode = false;
    const CheatEntry* _descriptionPreviewCategory = nullptr;
    const char* _descriptionPreviewSource = nullptr;
    bool _descriptionPreviewVisible = false;
    bool _descriptionPreviewScrollPrepared = false;
    int _descriptionPreviewScrollCycleQ8 = 0;
    int _descriptionPreviewScrollOffsetQ8 = 0;
    u32 _descriptionPreviewScrollPauseFrames = 0;
    TitleScrollPhase _descriptionPreviewScrollPhase = TitleScrollPhase::PauseAtStart;
    char16_t _wrappedDescriptionBuffer[512] = { 0 };
    char _descriptionModeTitle[128] = { 0 };
    char _descriptionPreviewBaseText[384] = { 0 };

    bool _titleScrollPrepared = false;
    int _titleScrollCycleQ8 = 0;
    int _titleScrollOffsetQ8 = 0;
    u32 _titleScrollPauseFrames = 0;
    TitleScrollPhase _titleScrollPhase = TitleScrollPhase::PauseAtStart;
    char _titleBaseText[128] = { 0 };

    void UpdateTitle();
    void UpdateTotalC();
    void UpdateCheatList(int initialSelectedIndex = 0);
    void ResetTitleScroll();
    void PrepareTitleScrollIfNeeded(int availableWidth);
    void UpdateTitleScroll(int availableWidth);
    bool TryGetSelectedItemNameAndDescription(const char*& selectedName, const char*& selectedDescription) const;
    void BuildWrappedDescriptionText(const char* description);
    void BuildSingleLineDescriptionText(const char* description, char* outBuffer, u32 outBufferSize) const;
    void UpdateDescriptionPreview();
    void ResetDescriptionPreviewScroll();
    void PrepareDescriptionPreviewScrollIfNeeded(int availableWidth);
    void UpdateDescriptionPreviewScroll(int availableWidth);
    bool EnterDescriptionMode(FocusManager& focusManager);
    void ExitDescriptionMode(FocusManager& focusManager);
};
