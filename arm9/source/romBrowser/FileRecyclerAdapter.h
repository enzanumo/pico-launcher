#pragma once
#include "core/task/TaskQueue.h"
#include "gui/views/RecyclerAdapter.h"

class FileInfoManager;
class IVramManager;
class InternalFileInfo;
class IThemeFileIconFactory;
class IRomBrowserController;
class VramContext;

class FileRecyclerAdapter : public RecyclerAdapter
{
public:
    u32 GetItemCount() const override;
    void BindView(View* view, int index) const override;

    void SetIconFrameCounter(u32 iconFrameCounter)
    {
        _iconFrameCounter = iconFrameCounter;
    }

    virtual void InitVram(const VramContext& vramContext) { }

protected:
    FileInfoManager* _fileInfoManager;
    TaskQueueBase* _taskQueue;
    u32 _iconFrameCounter;
    const IThemeFileIconFactory* _themeFileIconFactory;
    IRomBrowserController* _romBrowserController;

    FileRecyclerAdapter(FileInfoManager* fileInfoManager, TaskQueueBase* taskQueue,
        const IThemeFileIconFactory* themeFileIconFactory, IRomBrowserController* romBrowserController)
        : _fileInfoManager(fileInfoManager), _taskQueue(taskQueue)
        , _iconFrameCounter(0), _themeFileIconFactory(themeFileIconFactory)
        , _romBrowserController(romBrowserController) { }

    QueueTask<void> EnqueueBindView(View* view, int index, u32 generation) const;

    virtual TaskResult<void> BindView(View* view, int index, u32 generation,
        const InternalFileInfo* internalFileInfo, const vu8& cancelRequested) const = 0;
};
