#pragma once
#include "../FileRecyclerAdapter.h"

class IRomBrowserViewFactory;
class VBlankTextureLoader;
class ICoverRepository;

class CoverFlowFileRecyclerAdapter : public FileRecyclerAdapter
{
public:
    CoverFlowFileRecyclerAdapter(FileInfoManager* fileInfoManager,
        TaskQueueBase* taskQueue, const IThemeFileIconFactory* themeFileIconFactory,
        IRomBrowserController* romBrowserController,
        const IRomBrowserViewFactory* romBrowserViewFactory,
        VBlankTextureLoader* vblankTextureLoader,
        const ICoverRepository* coverRepository)
        : FileRecyclerAdapter(fileInfoManager, taskQueue, themeFileIconFactory, romBrowserController)
        , _romBrowserViewFactory(romBrowserViewFactory)
        , _vblankTextureLoader(vblankTextureLoader)
        , _coverRepository(coverRepository) { }

    void GetViewSize(int& width, int& height) const override;
    View* CreateView() const override;
    void DestroyView(View* view) const override;
    void BindView(View* view, int index) const override;
    void ReleaseView(View* view, int index) const override;

    void InitVram(const VramContext& vramContext) override;

private:
    const IRomBrowserViewFactory* _romBrowserViewFactory;
    VBlankTextureLoader* _vblankTextureLoader;
    const ICoverRepository* _coverRepository;

    TaskResult<void> BindView(View* view, int index, u32 generation,
        const InternalFileInfo* internalFileInfo, const vu8& cancelRequested) const override;
};
