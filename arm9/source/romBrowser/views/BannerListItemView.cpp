#include "common.h"
#include "gui/IVramManager.h"
#include "gui/GraphicsContext.h"
#include "gui/input/InputProvider.h"
#include "BannerListItemView.h"

BannerListItemView::BannerListItemView(std::unique_ptr<LabelView> firstLine,
    std::unique_ptr<LabelView> secondLine, std::unique_ptr<LabelView> thirdLine)
    : _firstLine(std::move(firstLine))
    , _secondLine(std::move(secondLine))
    , _thirdLine(std::move(thirdLine))
{
    AddChildTail(_firstLine.get());
    AddChildTail(_secondLine.get());
    AddChildTail(_thirdLine.get());
}

void BannerListItemView::Update()
{
    if (_viewModel)
    {
        _viewModel->DisposeQueueTaskWhenComplete();
    }

    ViewContainer::Update();

    if (_icon)
    {
        _icon->Update();
    }
}

bool BannerListItemView::HandleInput(const InputProvider& inputProvider, FocusManager& focusManager)
{
    if (_viewModel)
    {
        if (inputProvider.Triggered(InputKey::A))
        {
            _viewModel->Activate();
            return true;
        }
        if (inputProvider.Triggered(InputKey::Y))
        {
            _viewModel->ShowGameInfo();
            return true;
        }
    }

    return View::HandleInput(inputProvider, focusManager);
}
