#include "common.h"
#include "gui/IVramManager.h"
#include "gui/VramContext.h"
#include "gui/input/InputProvider.h"
#include "IconGridItemView.h"

void IconGridItemView::InitVram(const VramContext& vramContext)
{
    const auto objVramManager = vramContext.GetObjVramManager();
    if (objVramManager)
    {
        _iconVramOffset = objVramManager->Alloc(FILE_ICON_VRAM_SIZE);
        _iconVram = objVramManager->GetVramAddress(_iconVramOffset);
    }
}

void IconGridItemView::Update()
{
    if (_viewModel)
    {
        _viewModel->DisposeQueueTaskWhenComplete();
    }

    if (_icon)
    {
        _icon->Update();
    }
}

bool IconGridItemView::HandleInput(const InputProvider& inputProvider, FocusManager& focusManager)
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
