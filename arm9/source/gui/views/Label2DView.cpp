#include "common.h"
#include "gui/OamManager.h"
#include "gui/OamBuilder.h"
#include "gui/IVramManager.h"
#include "gui/VramContext.h"
#include "gui/GraphicsContext.h"
#include "core/StringUtil.h"
#include "gui/palette/GradientPalette.h"
#include "Label2DView.h"

void Label2DView::InitVram(const VramContext& vramContext)
{
    const auto objVramManager = vramContext.GetObjVramManager();
    if (objVramManager)
    {
        _vramOffset = objVramManager->Alloc((_actualWidth * _actualHeight) >> 1);
        _vramAddress = objVramManager->GetVramAddress(_vramOffset);
    }
}

void Label2DView::UpdateTileBuffer()
{
    LabelView::UpdateTileBuffer();
    _tileBufferUpdated = true;
}

void Label2DView::Draw(GraphicsContext& graphicsContext)
{
    if (!graphicsContext.IsVisible(GetBounds()))
        return;

    u32 hCellCount = _actualWidth >> 5;
    u32 vCellCount = _actualHeight >> 4;
    int xOffset = _position.x;
    if (_hAlign == Alignment::Center)
        xOffset += ((int)_width - (int)_stringWidth) / 2;
    else if (_hAlign == Alignment::End)
        xOffset += (int)_width - (int)_stringWidth;

    bool hasVisibleCell = false;
    for (u32 y = 0; y < vCellCount && !hasVisibleCell; y++)
    {
        for (u32 x = 0; x < hCellCount; x++)
        {
            Rectangle cellBounds(
                xOffset + x * 32,
                _position.y + y * 16,
                32,
                16);
            if (graphicsContext.IsOamVisible(cellBounds))
            {
                hasVisibleCell = true;
                break;
            }
        }
    }

    if (!hasVisibleCell)
        return;

    u32 paletteRow = graphicsContext.GetPaletteManager().AllocRow(
        GradientPalette(_backgroundColor, _foregroundColor), _position.y, _position.y + _height);
    u32 i = 0;
    for (u32 y = 0; y < vCellCount; y++)
    {
        for (u32 x = 0; x < hCellCount; x++)
        {
            Rectangle cellBounds(
                xOffset + x * 32,
                _position.y + y * 16,
                32,
                16);
            if (!graphicsContext.IsOamVisible(cellBounds))
            {
                i++;
                continue;
            }

            auto oam = graphicsContext.GetOamManager().AllocOams(1);
            OamBuilder::OamWithSize<32, 16>(
                    cellBounds.GetX(),
                    cellBounds.GetY(),
                    (_vramOffset + i * 256) >> 7)
                .WithPalette16(paletteRow)
                .WithPriority(graphicsContext.GetPriority())
                .Build(oam[0]);
            i++;
        }
    }
}

void Label2DView::VBlank()
{
    if (_tileBufferUpdated)
    {
        memcpy((void*)_vramAddress, _tileBuffer.get(), _tileBufferSize);
        _tileBufferUpdated = false;
        _stringWidth = _newStringWidth;
    }
}