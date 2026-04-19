#pragma once
#include "core/task/TaskQueue.h"

class IRomBrowserController;

class RomBrowserItemViewModel
{
public:
    explicit RomBrowserItemViewModel(IRomBrowserController* romBrowserController)
        : _romBrowserController(romBrowserController) { }

    ~RomBrowserItemViewModel();

    void Activate();
    void ShowGameInfo();

    u32 BeginBind(int index);
    bool IsBindCurrent(u32 generation) const { return generation == _bindGeneration; }

    void SetQueueTask(QueueTask<void> queueTask)
    {
        _queueTask = std::move(queueTask);
    }

    void CancelQueueTask();
    void DisposeQueueTaskWhenComplete();
    void CancelQueueTaskAndWait();

    int GetIndex() const { return _index; }

private:
    int _index = -1;
    u32 _bindGeneration = 0;
    QueueTask<void> _queueTask;
    IRomBrowserController* _romBrowserController;
};
