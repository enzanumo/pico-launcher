#include "common.h"
#include "../FileInfoManager.h"
#include "core/task/TaskQueue.h"
#include "../views/IconGridItemView.h"
#include "../viewModels/RomBrowserItemViewModel.h"
#include "../Theme/IRomBrowserViewFactory.h"
#include "IconGridFileRecyclerAdapter.h"

void IconGridFileRecyclerAdapter::GetViewSize(int& width, int& height) const
{
    width = 44;
    height = 44;
}

View* IconGridFileRecyclerAdapter::CreateView() const
{
    auto* itemView = _romBrowserViewFactory->CreateIconGridItemView();
    itemView->SetViewModel(std::make_unique<RomBrowserItemViewModel>(_romBrowserController));
    return itemView;
}

void IconGridFileRecyclerAdapter::DestroyView(View* view) const
{
    auto* iconGridItemView = static_cast<IconGridItemView*>(view);
    if (auto* itemViewModel = iconGridItemView->GetViewModel())
    {
        itemViewModel->CancelQueueTaskAndWait();
    }
    delete iconGridItemView;
}

void IconGridFileRecyclerAdapter::BindView(View* view, int index) const
{
    auto iconGridItemView = static_cast<IconGridItemView*>(view);
    auto* itemViewModel = iconGridItemView->GetViewModel();
    u32 generation = 0;
    if (itemViewModel)
    {
        generation = itemViewModel->BeginBind(index);
    }
    iconGridItemView->SetGraphics(_iconGridItemViewGraphics);
    if (itemViewModel)
    {
        itemViewModel->SetQueueTask(EnqueueBindView(view, index, generation));
    }
    else
    {
        FileRecyclerAdapter::BindView(view, index);
    }
}

TaskResult<void> IconGridFileRecyclerAdapter::BindView(View* view, int index, u32 generation,
    const InternalFileInfo* internalFileInfo, const vu8& cancelRequested) const
{
    auto iconGridItemView = static_cast<IconGridItemView*>(view);
    auto* itemViewModel = iconGridItemView->GetViewModel();
    auto icon = internalFileInfo ? internalFileInfo->CreateGameIcon() : nullptr;
    if (!icon)
    {
        const auto& fileInfo = _fileInfoManager->GetItem(index);
        icon = fileInfo.GetFileType()->CreateFileIcon(fileInfo.GetFileName(), _themeFileIconFactory);
    }
    if (icon != nullptr)
    {
        if (cancelRequested || !itemViewModel || !itemViewModel->IsBindCurrent(generation))
        {
            icon.reset();
            _fileInfoManager->ReleaseFileInfo(index);
            return TaskResult<void>::Canceled();
        }
        icon->SetAnimFrame(_iconFrameCounter);
        iconGridItemView->SetIcon(std::move(icon));
        if (cancelRequested || !itemViewModel->IsBindCurrent(generation))
        {
            _fileInfoManager->ReleaseFileInfo(index);
            return TaskResult<void>::Canceled();
        }
        iconGridItemView->UploadIconGraphics();
        if (cancelRequested || !itemViewModel->IsBindCurrent(generation))
        {
            if (itemViewModel->IsBindCurrent(generation))
            {
                iconGridItemView->SetIcon(nullptr);
            }
            _fileInfoManager->ReleaseFileInfo(index);
            return TaskResult<void>::Canceled();
        }
    }
    return TaskResult<void>::Completed();
}

void IconGridFileRecyclerAdapter::ReleaseView(View* view, int index) const
{
    LOG_DEBUG("Releasing %d\n", index);
    auto iconGridItemView = static_cast<IconGridItemView*>(view);
    if (auto* itemViewModel = iconGridItemView->GetViewModel())
    {
        itemViewModel->CancelQueueTask();
    }
    iconGridItemView->SetIcon(nullptr);
    _fileInfoManager->ReleaseFileInfo(index);
}

void IconGridFileRecyclerAdapter::InitVram(const VramContext& vramContext)
{
    _iconGridItemViewGraphics = _romBrowserViewFactory->UploadIconGridItemViewGraphics(vramContext);
}
