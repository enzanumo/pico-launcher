#pragma once
#include "../FileRecyclerAdapter.h"
#include "../views/BannerListItemView.h"

class TaskQueueBase;
class IRomBrowserViewFactory;

class BannerListFileRecyclerAdapter : public FileRecyclerAdapter
{
public:
    BannerListFileRecyclerAdapter(FileInfoManager* fileInfoManager,
        TaskQueueBase* taskQueue, const IThemeFileIconFactory* themeFileIconFactory,
        IRomBrowserController* romBrowserController, const IRomBrowserViewFactory* romBrowserViewFactory,
        VBlankTextureLoader* vblankTextureLoader)
        : FileRecyclerAdapter(fileInfoManager, taskQueue, themeFileIconFactory, romBrowserController)
        , _romBrowserViewFactory(romBrowserViewFactory)
        , _vblankTextureLoader(vblankTextureLoader) { }

    void GetViewSize(int& width, int& height) const override;
    View* CreateView() const override;
    void DestroyView(View* view) const override;
    void BindView(View* view, int index) const override;
    void ReleaseView(View* view, int index) const override;

    void InitVram(const VramContext& vramContext) override;

private:
    const IRomBrowserViewFactory* _romBrowserViewFactory;
    BannerListItemView::VramToken _bannerListItemViewGraphics;
    VBlankTextureLoader* _vblankTextureLoader;

    TaskResult<void> BindView(View* view, int index, u32 generation,
        const InternalFileInfo* internalFileInfo, const vu8& cancelRequested) const override;
};
