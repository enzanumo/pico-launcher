#include "common.h"
#include "../FileInfoManager.h"
#include "core/task/TaskQueue.h"
#include "../views/BannerListItemView.h"
#include "../viewModels/RomBrowserItemViewModel.h"
#include "../Theme/IRomBrowserViewFactory.h"
#include "BannerListFileRecyclerAdapter.h"

void BannerListFileRecyclerAdapter::GetViewSize(int& width, int& height) const
{
    width = 203;
    height = 44;
}

View* BannerListFileRecyclerAdapter::CreateView() const
{
    auto* itemView = _romBrowserViewFactory->CreateBannerListItemView(_vblankTextureLoader);
    itemView->SetViewModel(std::make_unique<RomBrowserItemViewModel>(_romBrowserController));
    return itemView;
}

void BannerListFileRecyclerAdapter::DestroyView(View* view) const
{
    auto* listItemView = static_cast<BannerListItemView*>(view);
    if (auto* itemViewModel = listItemView->GetViewModel())
    {
        itemViewModel->CancelQueueTaskAndWait();
    }
    delete listItemView;
}

void BannerListFileRecyclerAdapter::BindView(View* view, int index) const
{
    auto listItemView = static_cast<BannerListItemView*>(view);
    auto* itemViewModel = listItemView->GetViewModel();
    u32 generation = 0;
    if (itemViewModel)
    {
        generation = itemViewModel->BeginBind(index);
    }
    listItemView->SetGraphics(_bannerListItemViewGraphics);
    if (itemViewModel)
    {
        itemViewModel->SetQueueTask(EnqueueBindView(view, index, generation));
    }
    else
    {
        FileRecyclerAdapter::BindView(view, index);
    }
}

TaskResult<void> BannerListFileRecyclerAdapter::BindView(View* view, int index, u32 generation,
    const InternalFileInfo* internalFileInfo, const vu8& cancelRequested) const
{
    auto listItemView = static_cast<BannerListItemView*>(view);
    auto* itemViewModel = listItemView->GetViewModel();
    if (cancelRequested || !itemViewModel || !itemViewModel->IsBindCurrent(generation))
    {
        _fileInfoManager->ReleaseFileInfo(index);
        return TaskResult<void>::Canceled();
    }

    const auto& fileInfo = _fileInfoManager->GetItem(index);
    bool fileNameAsTitle = true;
    if (internalFileInfo)
    {
        const char16_t* gameTitle = internalFileInfo->GetGameTitle();
        if (gameTitle)
        {
            listItemView->SetGameTitle(gameTitle);
            fileNameAsTitle = false;
        }
    }
    listItemView->SetFileName(fileInfo.GetFileName(), fileNameAsTitle);
    if (cancelRequested || !itemViewModel->IsBindCurrent(generation))
    {
        _fileInfoManager->ReleaseFileInfo(index);
        return TaskResult<void>::Canceled();
    }

    auto icon = internalFileInfo ? internalFileInfo->CreateGameIcon() : nullptr;
    if (!icon)
    {
        icon = fileInfo.GetFileType()->CreateFileIcon("", _themeFileIconFactory);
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
        listItemView->SetIcon(std::move(icon));
        if (cancelRequested || !itemViewModel->IsBindCurrent(generation))
        {
            _fileInfoManager->ReleaseFileInfo(index);
            return TaskResult<void>::Canceled();
        }
        listItemView->UploadIconGraphics();
        if (cancelRequested || !itemViewModel->IsBindCurrent(generation))
        {
            if (itemViewModel->IsBindCurrent(generation))
            {
                listItemView->SetIcon(nullptr);
            }
            _fileInfoManager->ReleaseFileInfo(index);
            return TaskResult<void>::Canceled();
        }
    }
    return TaskResult<void>::Completed();
}

void BannerListFileRecyclerAdapter::ReleaseView(View* view, int index) const
{
    LOG_DEBUG("Releasing %d\n", index);
    auto listItemView = static_cast<BannerListItemView*>(view);
    if (auto* itemViewModel = listItemView->GetViewModel())
    {
        itemViewModel->CancelQueueTask();
    }
    listItemView->SetIcon(nullptr);
    listItemView->SetGameTitle(u"");
    _fileInfoManager->ReleaseFileInfo(index);
}

void BannerListFileRecyclerAdapter::InitVram(const VramContext& vramContext)
{
    _bannerListItemViewGraphics = _romBrowserViewFactory->UploadBannerListItemViewGraphics(vramContext);
}
