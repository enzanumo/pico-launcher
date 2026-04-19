#include "common.h"
#include "RomBrowserItemViewModel.h"
#include "romBrowser/IRomBrowserController.h"
#include "RomBrowserViewModel.h"

RomBrowserItemViewModel::~RomBrowserItemViewModel()
{
    CancelQueueTaskAndWait();
}

void RomBrowserItemViewModel::Activate()
{
    const auto& romBrowserViewModel = _romBrowserController->GetRomBrowserViewModel();
    if (!romBrowserViewModel.IsValid())
    {
        return;
    }

    auto& fileInfoManager = romBrowserViewModel->GetFileInfoManager();
    if (_index < 0 || _index >= (int)fileInfoManager.GetItemCount())
    {
        return;
    }

    const auto& item = fileInfoManager.GetItem(_index);
    if (item.GetFileType()->GetClassification() == FileTypeClassification::Folder)
    {
        _romBrowserController->NavigateToPath(item.GetFileName());
    }
    else
    {
        _romBrowserController->LaunchFile(item);
    }
}

void RomBrowserItemViewModel::ShowGameInfo()
{
    const auto& romBrowserViewModel = _romBrowserController->GetRomBrowserViewModel();
    if (!romBrowserViewModel.IsValid())
    {
        return;
    }

    auto& fileInfoManager = romBrowserViewModel->GetFileInfoManager();
    if (_index < 0 || _index >= (int)fileInfoManager.GetItemCount())
    {
        return;
    }

    _romBrowserController->ShowGameInfo(fileInfoManager.GetItem(_index));
}

u32 RomBrowserItemViewModel::BeginBind(int index)
{
    CancelQueueTask();
    _index = index;
    return _bindGeneration;
}

void RomBrowserItemViewModel::CancelQueueTask()
{
    _bindGeneration++;
    _index = -1;
    if (_queueTask.IsValid())
    {
        _queueTask.CancelTask();
    }
}

void RomBrowserItemViewModel::DisposeQueueTaskWhenComplete()
{
    if (_queueTask.IsValid() && _queueTask.GetTask().IsCompleted())
    {
        _queueTask.Dispose();
    }
}

void RomBrowserItemViewModel::CancelQueueTaskAndWait()
{
    _bindGeneration++;
    _index = -1;
    if (_queueTask.IsValid())
    {
        _queueTask.GetTask().RequestCancel();
        _queueTask.GetTask().Wait();
        _queueTask.Dispose();
    }
}
