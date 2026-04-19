#include "common.h"
#include "romBrowser/FileInfoManager.h"
#include "core/task/TaskQueue.h"
#include "MaterialCoverView.h"
#include "romBrowser/viewModels/RomBrowserItemViewModel.h"
#include "romBrowser/Theme/IRomBrowserViewFactory.h"
#include "romBrowser/FileType/UnknownFileCover.h"
#include "romBrowser/ICoverRepository.h"
#include "MaterialCoverFlowFileRecyclerAdapter.h"

void MaterialCoverFlowFileRecyclerAdapter::GetViewSize(int& width, int& height) const
{
    width = COVER_WIDTH;
    height = COVER_HEIGHT;
}

View* MaterialCoverFlowFileRecyclerAdapter::CreateView() const
{
    auto* coverView = new MaterialCoverView(_vblankTextureLoader);
    coverView->SetViewModel(std::make_unique<RomBrowserItemViewModel>(_romBrowserController));
    return coverView;
}

void MaterialCoverFlowFileRecyclerAdapter::DestroyView(View* view) const
{
    auto coverView = static_cast<MaterialCoverView*>(view);
    if (auto* itemViewModel = coverView->GetViewModel())
    {
        itemViewModel->CancelQueueTaskAndWait();
    }
    delete coverView;
}

void MaterialCoverFlowFileRecyclerAdapter::BindView(View* view, int index) const
{
    auto* coverView = static_cast<MaterialCoverView*>(view);
    auto* itemViewModel = coverView->GetViewModel();
    if (itemViewModel)
    {
        const u32 generation = itemViewModel->BeginBind(index);
        itemViewModel->SetQueueTask(EnqueueBindView(view, index, generation));
    }
    else
    {
        FileRecyclerAdapter::BindView(view, index);
    }
}

TaskResult<void> MaterialCoverFlowFileRecyclerAdapter::BindView(View* view, int index, u32 generation,
    const InternalFileInfo* internalFileInfo, const vu8& cancelRequested) const
{
    auto coverView = static_cast<MaterialCoverView*>(view);
    auto* itemViewModel = coverView->GetViewModel();
    auto cover = _fileInfoManager->GetFileCover(index);
    if (cancelRequested || !itemViewModel || !itemViewModel->IsBindCurrent(generation))
    {
        _fileInfoManager->ReleaseFileInfo(index);
        return TaskResult<void>::Canceled();
    }
    coverView->SetCover(std::move(cover));
    if (cancelRequested || !itemViewModel->IsBindCurrent(generation))
    {
        _fileInfoManager->ReleaseFileInfo(index);
        return TaskResult<void>::Canceled();
    }
    coverView->UploadCoverGraphics();
    if (cancelRequested || !itemViewModel->IsBindCurrent(generation))
    {
        if (itemViewModel->IsBindCurrent(generation))
        {
            coverView->ClearCover();
        }
        _fileInfoManager->ReleaseFileInfo(index);
        return TaskResult<void>::Canceled();
    }
    return TaskResult<void>::Completed();
}

void MaterialCoverFlowFileRecyclerAdapter::ReleaseView(View* view, int index) const
{
    LOG_DEBUG("Releasing %d\n", index);
    auto coverView = static_cast<MaterialCoverView*>(view);
    if (auto* itemViewModel = coverView->GetViewModel())
    {
        itemViewModel->CancelQueueTask();
    }
    coverView->ClearCover();
    _fileInfoManager->ReleaseFileInfo(index);
}
