#include "common.h"
#include "../FileInfoManager.h"
#include "core/task/TaskQueue.h"
#include "../views/CoverView.h"
#include "../viewModels/RomBrowserItemViewModel.h"
#include "../Theme/IRomBrowserViewFactory.h"
#include "../FileType/UnknownFileCover.h"
#include "romBrowser/ICoverRepository.h"
#include "CoverFlowFileRecyclerAdapter.h"

void CoverFlowFileRecyclerAdapter::GetViewSize(int& width, int& height) const
{
    width = 44;
    height = 44;
}

View* CoverFlowFileRecyclerAdapter::CreateView() const
{
    auto* coverView = new CoverView(_vblankTextureLoader);
    coverView->SetViewModel(std::make_unique<RomBrowserItemViewModel>(_romBrowserController));
    return coverView;
}

void CoverFlowFileRecyclerAdapter::DestroyView(View* view) const
{
    auto coverView = static_cast<CoverView*>(view);
    if (auto* itemViewModel = coverView->GetViewModel())
    {
        itemViewModel->CancelQueueTaskAndWait();
    }
    delete coverView;
}

void CoverFlowFileRecyclerAdapter::BindView(View* view, int index) const
{
    auto* coverView = static_cast<CoverView*>(view);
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

TaskResult<void> CoverFlowFileRecyclerAdapter::BindView(View* view, int index, u32 generation,
    const InternalFileInfo* internalFileInfo, const vu8& cancelRequested) const
{
    auto coverView = static_cast<CoverView*>(view);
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

void CoverFlowFileRecyclerAdapter::ReleaseView(View* view, int index) const
{
    LOG_DEBUG("Releasing %d\n", index);
    auto coverView = static_cast<CoverView*>(view);
    if (auto* itemViewModel = coverView->GetViewModel())
    {
        itemViewModel->CancelQueueTask();
    }
    coverView->ClearCover();
    _fileInfoManager->ReleaseFileInfo(index);
}

void CoverFlowFileRecyclerAdapter::InitVram(const VramContext& vramContext)
{
    // _iconGridItemViewGraphics = _romBrowserViewFactory->UploadIconGridItemViewGraphics(vramManager);
}
