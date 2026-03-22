#pragma once
#include "BottomSheetView.h"
#include "ChipView.h"
#include "gui/FocusManager.h"
#include "gui/views/Label2DView.h"

class MaterialColorScheme;
class IFontRepository;
class IRomBrowserController;
class VramContext;
struct TouchEvent;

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
    IRomBrowserController* _romBrowserController;
    const MaterialColorScheme* _materialColorScheme;

    Label2DView _titleLabel;
    Label2DView _infoLabel;
};
