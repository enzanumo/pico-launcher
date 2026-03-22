#include "common.h"
#include "gui/GraphicsContext.h"
#include "gui/VramContext.h"
#include "gui/input/InputProvider.h"
#include "gui/input/TouchEvent.h"
#include "themes/material/MaterialColorScheme.h"
#include "themes/IFontRepository.h"
#include "../IRomBrowserController.h"
#include "Slot2BottomSheetView.h"

#define TITLE_X 15
#define TITLE_Y 16

#define INFO_X 15
#define INFO_Y 31

Slot2BottomSheetView::Slot2BottomSheetView(
    IRomBrowserController* romBrowserController,
    const MaterialColorScheme* materialColorScheme,
    const IFontRepository* fontRepository)
    : _romBrowserController(romBrowserController)
    , _materialColorScheme(materialColorScheme)
    , _titleLabel(70, 16, 25, fontRepository->GetFont(FontType::Medium11))
    , _infoLabel(170, 32, 96, fontRepository->GetFont(FontType::Regular10))
{
    _titleLabel.SetText(u"Slot-2");
    _infoLabel.SetText(u"No cartridge detected in Slot 2");

    AddChildTail(&_titleLabel);
    AddChildTail(&_infoLabel);
}

void Slot2BottomSheetView::SetGraphics(const ChipView::VramToken& chipVramToken)
{
    (void)chipVramToken;
}

void Slot2BottomSheetView::InitVram(const VramContext& vramContext)
{
    _titleLabel.InitVram(vramContext);
    _infoLabel.InitVram(vramContext);
}

void Slot2BottomSheetView::Update()
{
    BottomSheetView::Update();

    _titleLabel.SetPosition(TITLE_X, _position.y + TITLE_Y);
    _infoLabel.SetPosition(INFO_X, _position.y + INFO_Y);
}

void Slot2BottomSheetView::Draw(GraphicsContext& graphicsContext)
{
    graphicsContext.SetClipArea(GetBounds());
    u32 oldPrio = graphicsContext.SetPriority(1);

    auto bgColor = _materialColorScheme->GetColor(md::sys::color::surfaceContainerLow);
    _titleLabel.SetBackgroundColor(bgColor);
    _titleLabel.SetForegroundColor(_materialColorScheme->onSurface);
    _infoLabel.SetBackgroundColor(bgColor);
    _infoLabel.SetForegroundColor(_materialColorScheme->onSurfaceVariant);

    BottomSheetView::Draw(graphicsContext);

    graphicsContext.SetPriority(oldPrio);
    graphicsContext.ResetClipArea();
}

bool Slot2BottomSheetView::HandleInput(
    const InputProvider& inputProvider, FocusManager& focusManager)
{
    (void)focusManager;

    if (inputProvider.Triggered(InputKey::A) || inputProvider.Triggered(InputKey::B))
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
