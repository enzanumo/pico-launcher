#include "common.h"
#include <cstring>
#include "gui/GraphicsContext.h"
#include "gui/VramContext.h"
#include "gui/IVramManager.h"
#include "gui/OamManager.h"
#include "gui/OamBuilder.h"
#include "gui/input/InputProvider.h"
#include "gui/input/TouchEvent.h"
#include "gui/palette/DirectPalette.h"
#include "gui/palette/GradientPalette.h"
#include "gui/FocusManager.h"
#include "core/math/ColorConverter.h"
#include "core/math/RgbMixer.h"
#include "KeyboardBottomSheetView.h"

const char16_t KeyboardBottomSheetView::kRow0Lower[]  = u"qwertyuiop";
const char16_t KeyboardBottomSheetView::kRow0Upper[]  = u"QWERTYUIOP";
const char16_t KeyboardBottomSheetView::kRow0Symbol[] = u"1234567890";

const char16_t KeyboardBottomSheetView::kRow1Lower[]  = u"asdfghjkl";
const char16_t KeyboardBottomSheetView::kRow1Upper[]  = u"ASDFGHJKL";
const char16_t KeyboardBottomSheetView::kRow1Symbol[] = u"@#$_&-+()";

const char16_t KeyboardBottomSheetView::kRow2Lower[]  = u"^zxcvbnm<";
const char16_t KeyboardBottomSheetView::kRow2Upper[]  = u"^ZXCVBNM<";
const char16_t KeyboardBottomSheetView::kRow2Symbol[] = u"*.,;:'!?<";

static void setTilePixel(u8* buf, int sprW, int x, int y, u8 c)
{
    int ti = (y >> 3) * (sprW >> 3) + (x >> 3);
    int off = ti * 32 + (y & 7) * 4 + ((x & 7) >> 1);
    if (x & 1) buf[off] = (buf[off] & 0x0F) | (c << 4);
    else        buf[off] = (buf[off] & 0xF0) | c;
}

static void copyUtf16WithLimit(char16_t* dst, int capacity, const char16_t* src)
{
    if (!dst || capacity <= 0)
        return;

    int i = 0;
    if (src)
    {
        for (; i < capacity - 1 && src[i] != 0; i++)
            dst[i] = src[i];
    }
    dst[i] = 0;
}

KeyboardBottomSheetView::KeyboardBottomSheetView(
    const MaterialColorScheme* colorScheme,
    const IFontRepository* fontRepository,
    const char16_t* hintText)
    : _colorScheme(colorScheme)
    , _font(fontRepository->GetFont(FontType::Medium10))
    , _inputLabel(kInputFieldW, 16, kMaxInput + 2, fontRepository->GetFont(FontType::Medium10))
    , _cursorLabel(8, 16, 1, fontRepository->GetFont(FontType::Medium10))
{
    _inputText[0] = 0;
    copyUtf16WithLimit(_hintText, kMaxInput + 1, hintText);
    _cursorLabel.SetText(u"|");
    ReevaluateAlphaMode();
    UpdateInputLabel();
    AddChildTail(&_inputLabel);
    AddChildTail(&_cursorLabel);

    for (int i = 0; i < kKeyRowCount; i++)
    {
        _rowTile[i].buf = std::make_unique<u8[]>(kTileSize);
        memset(_rowTile[i].buf.get(), 0, kTileSize);
    }
}

void KeyboardBottomSheetView::GenKeyBgTile(IVramManager& vm)
{
    constexpr int kBytes = 256;
    u8 t[kBytes];
    memset(t, 0, kBytes);

    const int x0 = kKeyBorderX, y0 = kKeyBorderY;
    const int x1 = x0 + kKeyVisW, y1 = y0 + kKeyVisH;
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++)
        {
            bool corner = (x == x0 && y == y0) || (x == x1-1 && y == y0)
                       || (x == x0 && y == y1-1) || (x == x1-1 && y == y1-1);
            if (!corner) setTilePixel(t, kKeyOamW, x, y, 15);
        }

    _keyBgVramOff = vm.Alloc(kBytes);
    memcpy((void*)vm.GetVramAddress(_keyBgVramOff), t, kBytes);
}

void KeyboardBottomSheetView::GenSpaceBgTile(IVramManager& vm)
{
    constexpr int kBytes = 256;
    u8 t[kBytes];
    memset(t, 0, kBytes);

    for (int y = kKeyBorderY; y < kKeyBorderY + kKeyVisH; y++)
        for (int x = 0; x < kKeyOamW; x++)
            setTilePixel(t, kKeyOamW, x, y, 15);

    _spaceBgVramOff = vm.Alloc(kBytes);
    memcpy((void*)vm.GetVramAddress(_spaceBgVramOff), t, kBytes);
}

void KeyboardBottomSheetView::GenPanelBgTile(IVramManager& vm)
{
    constexpr int kBytes = (kPanelOamW * kPanelOamH) >> 1;
    u8 t[kBytes];
    memset(t, 0, kBytes);

    for (int y = 0; y < kPanelOamH; y++)
        for (int x = 0; x < kPanelOamW; x++)
            setTilePixel(t, kPanelOamW, x, y, 15);

    _panelBgVramOff = vm.Alloc(kBytes);
    memcpy((void*)vm.GetVramAddress(_panelBgVramOff), t, kBytes);
}

const char16_t* KeyboardBottomSheetView::GetRowChars(int row) const
{
    switch (row)
    {
        case 0:
            return _symbolMode ? kRow0Symbol
                 : IsUppercaseMode() ? kRow0Upper : kRow0Lower;
        case 1:
            return _symbolMode ? kRow1Symbol
                 : IsUppercaseMode() ? kRow1Upper : kRow1Lower;
        case 2:
            return _symbolMode ? kRow2Symbol
                 : IsUppercaseMode() ? kRow2Upper : kRow2Lower;
        default: return nullptr;
    }
}

void KeyboardBottomSheetView::SetNumericOnly(bool numericOnly)
{
    _numericOnly = numericOnly;
    if (_numericOnly)
    {
        _symbolMode = true;
        RenderAllRows();
    }
}

bool KeyboardBottomSheetView::IsKeyDisabled(int row, int col) const
{
    if (!_numericOnly)
        return false;

    // Row 0 (digits 0-9): all enabled
    if (row == 0)
        return false;

    // Row 1: all disabled
    if (row == 1)
        return true;

    // Row 2: only backspace (col 8) enabled
    if (row == 2)
        return col != 8;

    // Row 3: toggle (col 0) and space (col 1) disabled, OK (col 2) enabled
    if (row == 3)
        return col != 2;

    return true;
}

char16_t KeyboardBottomSheetView::GetDisplayChar(int row, int col) const
{
    if (row <= 2)
    {
        const char16_t* chars = GetRowChars(row);
        if (chars && col < (int)kRowKeyCounts[row])
            return chars[col];
    }
    return 0;
}

bool KeyboardBottomSheetView::IsSpecialKey(int row, int col) const
{
    if (row == 2 && col == 0 && !_symbolMode) return true;
    if (row == 2 && col == 8) return true;
    if (row == 3) return true;
    return false;
}

bool KeyboardBottomSheetView::IsRepeatableKey(int row, int col) const
{
    return row >= 0 && row < kKeyRowCount
        && col >= 0 && col < kRowKeyCounts[row];
}

bool KeyboardBottomSheetView::ShouldRepeat(int holdFrames) const
{
    return holdFrames >= kRepeatDelay
        && (holdFrames - kRepeatDelay) % kRepeatRate == 0;
}

bool KeyboardBottomSheetView::ShouldRepeatKey(int row, int col, int holdFrames) const
{
    if (row == 2 && col == 8)
    {
        if (holdFrames < kRepeatDelay)
            return false;

        const int interval = GetRepeatInterval(holdFrames);
        return (holdFrames - kRepeatDelay) % interval == 0;
    }

    return ShouldRepeat(holdFrames);
}

bool KeyboardBottomSheetView::IsUppercaseMode() const
{
    return !_symbolMode && _alphaMode != AlphaMode::Lower;
}

bool KeyboardBottomSheetView::IsAutoCapContextAtCursor() const
{
    if (_cursorIndex <= 0)
        return true;

    for (int i = _cursorIndex - 1; i >= 0; i--)
    {
        const char16_t c = _inputText[i];
        if (c == u' ')
            continue;
        return c == u'.' || c == u'!' || c == u'?';
    }

    return true;
}

u32 KeyboardBottomSheetView::MeasureTextWidth(const char16_t* text, int length) const
{
    if (length <= 0)
        return 0;

    if (length > kMaxInput)
        length = kMaxInput;

    char16_t tmp[kMaxInput + 1];
    memcpy(tmp, text, length * sizeof(char16_t));
    tmp[length] = 0;

    u32 width = 0;
    u32 height = 0;
    nft2_measureString(_font, tmp, width, height);
    return width;
}

u32 KeyboardBottomSheetView::MeasurePrefixWidth(int length) const
{
    if (length <= 0)
        return 0;

    if (length > _inputLen)
        length = _inputLen;

    return MeasureTextWidth(_inputText, length);
}

u32 KeyboardBottomSheetView::GetCursorGlyphWidth() const
{
    u32 width = 0;
    u32 height = 0;
    nft2_measureString(_font, u"|", width, height);
    return width > 0 ? width : 4;
}

bool KeyboardBottomSheetView::HitTestInputField(int tx, int ty) const
{
    const int fieldX = _position.x + kInputFieldX;
    const int fieldY = _position.y + kInputFieldY;
    return tx >= fieldX && tx < fieldX + kInputFieldW
        && ty >= fieldY && ty < fieldY + 16;
}

int KeyboardBottomSheetView::GetCursorIndexFromTouchX(int tx) const
{
    const int innerX = tx - (_position.x + kInputFieldX) - kInputTextPaddingX - _inputScrollX;
    if (innerX <= 0)
        return 0;

    for (int i = 0; i < _inputLen; i++)
    {
        const int left = (int)MeasurePrefixWidth(i);
        const int right = (int)MeasurePrefixWidth(i + 1);
        const int midpoint = left + (right - left) / 2;
        if (innerX < midpoint)
            return i;
    }

    return _inputLen;
}

void KeyboardBottomSheetView::ResetCursorBlink()
{
    _cursorBlinkFrames = 0;
    _cursorVisible = true;
}

void KeyboardBottomSheetView::EnsureCursorVisible()
{
    const int innerWidth = kInputFieldW - kInputTextPaddingX * 2;
    const int cursorX = (int)MeasurePrefixWidth(_cursorIndex);
    const int cursorWidth = (int)GetCursorGlyphWidth();

    if (cursorX + _inputScrollX < 0)
        _inputScrollX = -cursorX;

    if (cursorX + cursorWidth + _inputScrollX > innerWidth)
        _inputScrollX = innerWidth - cursorX - cursorWidth;

    int minScroll = innerWidth - ((int)MeasurePrefixWidth(_inputLen) + cursorWidth);
    if (minScroll > 0)
        minScroll = 0;

    if (_inputScrollX < minScroll)
        _inputScrollX = minScroll;
    if (_inputScrollX > 0)
        _inputScrollX = 0;
}

void KeyboardBottomSheetView::SetCursorIndex(int index, bool resetBlink)
{
    if (index < 0)
        index = 0;
    else if (index > _inputLen)
        index = _inputLen;

    const AlphaMode oldAlphaMode = _alphaMode;
    const ShiftSource oldShiftSource = _shiftSource;

    _cursorIndex = index;
    _autoCapSuppressed = false;
    if (resetBlink)
        ResetCursorBlink();

    ReevaluateAlphaMode();
    EnsureCursorVisible();
    UpdateInputLabel();

    if (oldAlphaMode != _alphaMode || oldShiftSource != _shiftSource)
        RenderAllRows();
}

void KeyboardBottomSheetView::MoveCursor(int delta)
{
    SetCursorIndex(_cursorIndex + delta);
}

int KeyboardBottomSheetView::GetRepeatInterval(int holdFrames) const
{
    if (holdFrames < 42)
        return 3;
    if (holdFrames < 72)
        return 2;
    return 1;
}

int KeyboardBottomSheetView::GetKeyPressOffsetY(int row, int col) const
{
    const bool touchPressed = row == _pressedRow && col == _pressedCol;
    const bool heldPressed = row == _heldRow && col == _heldCol;
    return (touchPressed || heldPressed) ? 1 : 0;
}

static void renderCharCentered(const nft2_header_t* font, const char16_t* str,
    u8* dst, int dstW, int dstH, int areaX, int areaW, int areaY, int areaH)
{
    u32 tw = 0, th = 0;
    nft2_measureString(font, str, tw, th);
    int rx = areaX + ((int)areaW - (int)tw) / 2;
    int ry = areaY + ((int)areaH - (int)(font->ascend + font->descend)) / 2;
    nft2_string_render_params_t p;
    p.x = rx;
    p.y = ry;
    p.width = (u32)dstW;
    p.height = (u32)dstH;
    p.a5i3 = false;
    nft2_renderString(font, str, dst, (u32)dstW, &p);
}

void KeyboardBottomSheetView::RenderRowText(int row)
{
    auto& rt = _rowTile[row];
    memset(rt.buf.get(), 0, kTileSize);

    if (row <= 2)
    {
        const char16_t* chars = GetRowChars(row);
        int count = kRowKeyCounts[row];
        int sx = kRowStartX[row];

        for (int i = 0; i < count; i++)
        {
            if (IsKeyDisabled(row, i))
                continue;

            int oamX = sx + i * kKeyStrideX;
            int areaY = kKeyBorderY + GetKeyPressOffsetY(row, i);

            if (row == 2 && i == 0 && !_symbolMode)
            {
                const char16_t* shiftLabel = _alphaMode == AlphaMode::CapsLock ? u"CAP" : u"^";
                renderCharCentered(_font, shiftLabel, rt.buf.get(), kTileW, kTileH,
                    oamX + kKeyBorderX, kKeyVisW, areaY, kKeyVisH);
                continue;
            }

            char16_t s[2] = { chars[i], 0 };
            renderCharCentered(_font, s, rt.buf.get(), kTileW, kTileH,
                oamX + kKeyBorderX, kKeyVisW, areaY, kKeyVisH);
        }
    }
    else
    {
        if (!IsKeyDisabled(3, 0))
        {
            const char16_t* toggleLabel = _symbolMode ? u"ABC" : u"123";
            renderCharCentered(_font, toggleLabel, rt.buf.get(), kTileW, kTileH,
                kRow3ToggleX + kKeyBorderX, kKeyVisW,
                kKeyBorderY + GetKeyPressOffsetY(3, 0), kKeyVisH);
        }

        renderCharCentered(_font, u"OK", rt.buf.get(), kTileW, kTileH,
            kRow3EnterX + kKeyBorderX, kKeyVisW,
            kKeyBorderY + GetKeyPressOffsetY(3, 2), kKeyVisH);
    }
    rt.dirty = true;
}

void KeyboardBottomSheetView::RenderAllRows()
{
    for (int i = 0; i < kKeyRowCount; i++)
        RenderRowText(i);
}

void KeyboardBottomSheetView::UpdateInputLabel()
{
    if (IsShowingHint())
        _inputLabel.SetText(_hintText);
    else
        _inputLabel.SetText(_inputText, (u32)_inputLen);
    const int hintOffset = IsShowingHint() ? (int)GetCursorGlyphWidth() : 0;
    _inputLabel.SetTextOffsetX(kInputTextPaddingX + _inputScrollX + hintOffset);
}

bool KeyboardBottomSheetView::IsShowingHint() const
{
    return _inputLen <= 0 && _hintText[0] != 0;
}

void KeyboardBottomSheetView::SetInitialText(const char16_t* text)
{
    _inputLen = 0;
    if (text)
    {
        while (text[_inputLen] != 0 && _inputLen < _maxInputLen)
        {
            _inputText[_inputLen] = text[_inputLen];
            _inputLen++;
        }
    }
    _inputText[_inputLen] = 0;
    _cursorIndex = _inputLen;
    ReevaluateAlphaMode();
    ResetCursorBlink();
    EnsureCursorVisible();
    UpdateInputLabel();
}

void KeyboardBottomSheetView::TypeChar(char16_t c)
{
    if (_inputLen >= _maxInputLen)
        return;

    const AlphaMode oldAlphaMode = _alphaMode;
    const ShiftSource oldShiftSource = _shiftSource;

    memmove(&_inputText[_cursorIndex + 1], &_inputText[_cursorIndex],
        (u32)(_inputLen - _cursorIndex + 1) * sizeof(char16_t));
    _inputText[_cursorIndex] = c;
    _inputLen++;
    _cursorIndex++;

    if (!_symbolMode && _alphaMode == AlphaMode::ShiftOnce)
    {
        _alphaMode = AlphaMode::Lower;
        _shiftSource = ShiftSource::None;
    }

    _autoCapSuppressed = false;
    if (!_symbolMode)
        ReevaluateAlphaMode();

    ResetCursorBlink();
    EnsureCursorVisible();
    UpdateInputLabel();

    if (oldAlphaMode != _alphaMode || oldShiftSource != _shiftSource)
        RenderAllRows();
}

void KeyboardBottomSheetView::Backspace()
{
    if (_cursorIndex <= 0 || _inputLen <= 0)
        return;

    const AlphaMode oldAlphaMode = _alphaMode;
    const ShiftSource oldShiftSource = _shiftSource;

    memmove(&_inputText[_cursorIndex - 1], &_inputText[_cursorIndex],
        (u32)(_inputLen - _cursorIndex + 1) * sizeof(char16_t));
    _inputLen--;
    _cursorIndex--;
    _autoCapSuppressed = false;

    if (!_symbolMode
        && _alphaMode != AlphaMode::CapsLock
        && !(_alphaMode == AlphaMode::ShiftOnce && _shiftSource == ShiftSource::Manual))
    {
        ReevaluateAlphaMode();
    }

    ResetCursorBlink();
    EnsureCursorVisible();
    UpdateInputLabel();

    if (oldAlphaMode != _alphaMode || oldShiftSource != _shiftSource)
        RenderAllRows();
}

void KeyboardBottomSheetView::ToggleSymbolMode()
{
    if (_numericOnly)
        return;
    _symbolMode = !_symbolMode;
    if (!_symbolMode)
        ReevaluateAlphaMode();
    RenderAllRows();
}

void KeyboardBottomSheetView::CycleAlphaMode()
{
    if (_symbolMode)
        _symbolMode = false;

    const bool autoShiftActive =
        _alphaMode == AlphaMode::ShiftOnce && _shiftSource == ShiftSource::AutoCap;

    if (autoShiftActive)
    {
        _alphaMode = AlphaMode::Lower;
        _shiftSource = ShiftSource::None;
    }
    else if (_alphaMode == AlphaMode::Lower)
    {
        _alphaMode = AlphaMode::ShiftOnce;
        _shiftSource = ShiftSource::Manual;
    }
    else if (_alphaMode == AlphaMode::ShiftOnce)
    {
        _alphaMode = AlphaMode::CapsLock;
        _shiftSource = ShiftSource::Manual;
    }
    else
    {
        _alphaMode = AlphaMode::Lower;
        _shiftSource = ShiftSource::None;
    }

    _autoCapSuppressed = true;
    RenderAllRows();
}

void KeyboardBottomSheetView::ReevaluateAlphaMode()
{
    if (_symbolMode)
        return;

    if (_alphaMode == AlphaMode::CapsLock)
    {
        _shiftSource = ShiftSource::Manual;
        return;
    }

    if (_alphaMode == AlphaMode::ShiftOnce && _shiftSource == ShiftSource::Manual)
        return;

    if (IsAutoCapContextAtCursor() && !_autoCapSuppressed)
    {
        _alphaMode = AlphaMode::ShiftOnce;
        _shiftSource = ShiftSource::AutoCap;
    }
    else
    {
        _alphaMode = AlphaMode::Lower;
        _shiftSource = ShiftSource::None;
    }
}

void KeyboardBottomSheetView::ActivateKey(int row, int col)
{
    if (IsKeyDisabled(row, col))
        return;

    if (row == 3)
    {
        if (col == 0)
        {
            ToggleSymbolMode();
        }
        else if (col == 1)
        {
            TypeChar(u' ');
        }
        else if (col == 2)
        {
            if (_validateFunc && !_validateFunc(_inputText, _inputLen, _validateUserData))
                return;
            _submitted = true;
            _closeRequested = true;
        }
        return;
    }

    if (row == 2 && col == 0 && !_symbolMode)
    {
        CycleAlphaMode();
        return;
    }

    if (row == 2 && col == 8)
    {
        Backspace();
        return;
    }
    
    char16_t c = GetDisplayChar(row, col);
    if (c != 0)
        TypeChar(c);
}

int KeyboardBottomSheetView::GetKeyScreenCenterX(int row, int col) const
{
    if (row <= 2)
        return kRowStartX[row] + col * kKeyStrideX + kKeyOamW / 2;

    switch (col)
    {
        case 0: return kRow3ToggleX + kKeyOamW / 2;
        case 1: return kRow3SpaceX + (kRow3SpaceOams * kKeyOamW) / 2;
        case 2: return kRow3EnterX + kKeyOamW / 2;
    }
    return 128;
}

int KeyboardBottomSheetView::FindNearestCol(int targetRow, int screenX) const
{
    int best = 0;
    int bestDist = 9999;
    int count = kRowKeyCounts[targetRow];
    for (int c = 0; c < count; c++)
    {
        int cx = GetKeyScreenCenterX(targetRow, c);
        int d = (cx - screenX);
        if (d < 0) d = -d;
        if (d < bestDist) { bestDist = d; best = c; }
    }
    return best;
}

bool KeyboardBottomSheetView::HitTest(int tx, int ty, int& outR, int& outC) const
{
    for (int row = 0; row < 3; row++)
    {
        int ry = kFirstRowY + row * kRowStrideY;
        if (ty < ry || ty >= ry + kKeyOamH) continue;

        int sx = kRowStartX[row];
        int count = kRowKeyCounts[row];
        for (int c = 0; c < count; c++)
        {
            int kx = sx + c * kKeyStrideX + kKeyBorderX;
            if (tx >= kx && tx < kx + kKeyVisW)
            { outR = row; outC = c; return true; }
        }
    }

    int ry = kFirstRowY + 3 * kRowStrideY;
    if (ty >= ry && ty < ry + kKeyOamH)
    {
        if (tx >= kRow3ToggleX && tx < kRow3ToggleX + kKeyOamW)
        { outR = 3; outC = 0; return true; }
        if (tx >= kRow3SpaceX && tx < kRow3SpaceX + kRow3SpaceOams * kKeyOamW)
        { outR = 3; outC = 1; return true; }
        if (tx >= kRow3EnterX && tx < kRow3EnterX + kKeyOamW)
        { outR = 3; outC = 2; return true; }
    }
    return false;
}

void KeyboardBottomSheetView::InitVram(const VramContext& vramContext)
{
    BottomSheetView::InitVram(vramContext);

    auto* vm = vramContext.GetObjVramManager();
    if (!vm) return;

    GenPanelBgTile(*vm);
    GenKeyBgTile(*vm);
    GenSpaceBgTile(*vm);

    for (int i = 0; i < kKeyRowCount; i++)
    {
        _rowTile[i].vramOff = vm->Alloc(kTileSize);
        _rowTile[i].vramAddr = vm->GetVramAddress(_rowTile[i].vramOff);
        RenderRowText(i);
    }
}

void KeyboardBottomSheetView::Update()
{
    BottomSheetView::Update();
    _inputLabel.SetPosition(_position.x + kInputFieldX, _position.y + kInputFieldY);
    _cursorLabel.SetPosition(
        _position.x + kInputFieldX + kInputTextPaddingX + kCursorOffsetX
            + _inputScrollX + (int)MeasurePrefixWidth(_cursorIndex),
        _position.y + kInputFieldY);

    if (_renderedPressedRow != _pressedRow
        || _renderedPressedCol != _pressedCol
        || _renderedHeldRow != _heldRow
        || _renderedHeldCol != _heldCol)
    {
        _renderedPressedRow = _pressedRow;
        _renderedPressedCol = _pressedCol;
        _renderedHeldRow = _heldRow;
        _renderedHeldCol = _heldCol;
        RenderAllRows();
    }

    _cursorBlinkFrames++;
    if (_cursorBlinkFrames >= 30)
    {
        _cursorBlinkFrames = 0;
        _cursorVisible = !_cursorVisible;
    }
}

void KeyboardBottomSheetView::Draw(GraphicsContext& gc)
{
    if (!gc.IsVisible(GetBounds()))
        return;

    gc.SetClipArea(GetBounds());
    u32 oldPrio = gc.SetPriority(1);
    const int by = _position.y;

    {
        u16 panelPal[16] = {};
        panelPal[15] = ColorConverter::ToGBGR565(
            RgbMixer::Lerp(_colorScheme->surfaceBright,
                _colorScheme->surfaceContainerHighest, 18, 100));
        u32 panelRow = gc.GetPaletteManager().AllocRow(
            DirectPalette(panelPal), by, 192);
        const int panelRows[3] = { by, by + kPanelOamH, 192 - kPanelOamH };
        auto oams = gc.GetOamManager().AllocOams(12);
        int oamIndex = 0;
        for (int row = 0; row < 3; row++)
        {
            for (int x = 0; x < 256; x += kPanelOamW)
            {
                OamBuilder::OamWithSize<64, 32>(x, panelRows[row], _panelBgVramOff >> 7)
                    .WithPalette16(panelRow)
                    .WithPriority(gc.GetPriority())
                    .Build(oams[oamIndex++]);
            }
        }
    }

    _inputLabel.SetBackgroundColor(_colorScheme->surfaceBright);
    auto hintColor = RgbMixer::Lerp(
        _colorScheme->onSurfaceVariant,
        _colorScheme->surfaceBright,
        72, 100);
    _inputLabel.SetForegroundColor(IsShowingHint() ? hintColor : _colorScheme->onSurface);
    _inputLabel.Draw(gc);
    if (_cursorVisible)
    {
        _cursorLabel.SetBackgroundColor(_colorScheme->surfaceBright);
        _cursorLabel.SetForegroundColor(_colorScheme->onSurface);
        _cursorLabel.Draw(gc);
    }

    u16 normPal[16] = {};
    normPal[15] = ColorConverter::ToGBGR565(_colorScheme->surfaceContainerHighest);
    u16 focusPal[16] = {};
    focusPal[15] = ColorConverter::ToGBGR565(_colorScheme->secondaryContainer);
    u16 pressPal[16] = {};
    auto pressedColor = RgbMixer::Lerp(
        _colorScheme->surfaceContainerHighest,
        _colorScheme->primary,
        28, 100);
    pressPal[15] = ColorConverter::ToGBGR565(pressedColor);
    u16 disabledPal[16] = {};
    disabledPal[15] = ColorConverter::ToGBGR565(
        RgbMixer::Lerp(_colorScheme->surfaceContainerHighest,
            _colorScheme->surfaceBright, 50, 100));

    auto pickPal = [&](int r, int c, int ry) -> u32
    {
        if (IsKeyDisabled(r, c))
            return gc.GetPaletteManager().AllocRow(
                DirectPalette(disabledPal), ry, ry + kKeyOamH);
        bool focused = (r == _focusRow && c == _focusCol);
        bool pressed = (r == _pressedRow && c == _pressedCol)
                    || (r == _heldRow && c == _heldCol);
        bool active = (r == 2 && c == 0 && !_symbolMode && _alphaMode != AlphaMode::Lower)
                   || (r == 3 && c == 0 && _symbolMode);
        const u16* pal = pressed ? pressPal : focused || active ? focusPal : normPal;
        return gc.GetPaletteManager().AllocRow(
            DirectPalette(pal), ry, ry + kKeyOamH);
    };

    for (int row = 0; row < 3; row++)
    {
        int count = kRowKeyCounts[row];
        int sx = kRowStartX[row];
        int ry = by + kFirstRowY + row * kRowStrideY;

        for (int c = 0; c < count; c++)
        {
            int kx = sx + c * kKeyStrideX;
            int ky = ry + GetKeyPressOffsetY(row, c);
            u32 pal = pickPal(row, c, ry);
            auto oam = gc.GetOamManager().AllocOams(1);
            OamBuilder::OamWithSize<32, 16>(kx, ky, _keyBgVramOff >> 7)
                .WithPalette16(pal)
                .WithPriority(gc.GetPriority())
                .Build(oam[0]);
        }
    }

    {
        int ry = by + kFirstRowY + 3 * kRowStrideY;

        {
            u32 pal = pickPal(3, 0, ry);
            auto oam = gc.GetOamManager().AllocOams(1);
            OamBuilder::OamWithSize<32, 16>(
                    kRow3ToggleX, ry + GetKeyPressOffsetY(3, 0), _keyBgVramOff >> 7)
                .WithPalette16(pal).WithPriority(gc.GetPriority()).Build(oam[0]);
        }
        {
            u32 pal = pickPal(3, 1, ry);
            auto oams = gc.GetOamManager().AllocOams(kRow3SpaceOams);
            for (int i = 0; i < kRow3SpaceOams; i++)
                OamBuilder::OamWithSize<32, 16>(
                        kRow3SpaceX + i * kKeyOamW,
                        ry + GetKeyPressOffsetY(3, 1), _spaceBgVramOff >> 7)
                    .WithPalette16(pal).WithPriority(gc.GetPriority()).Build(oams[i]);
        }
        {
            u32 pal = pickPal(3, 2, ry);
            auto oam = gc.GetOamManager().AllocOams(1);
            OamBuilder::OamWithSize<32, 16>(
                    kRow3EnterX, ry + GetKeyPressOffsetY(3, 2), _keyBgVramOff >> 7)
                .WithPalette16(pal).WithPriority(gc.GetPriority()).Build(oam[0]);
        }
    }

    for (int row = 0; row < kKeyRowCount; row++)
    {
        int ry = by + kFirstRowY + row * kRowStrideY;
        u32 pal = gc.GetPaletteManager().AllocRow(
            GradientPalette(_colorScheme->surfaceContainerHighest,
                            _colorScheme->onSurface),
            ry, ry + kTileH);

        constexpr u32 hCells = kTileW >> 5;
        auto oams = gc.GetOamManager().AllocOams(hCells);
        for (u32 x = 0; x < hCells; x++)
        {
            OamBuilder::OamWithSize<32, 16>(
                    (int)(x * 32), ry,
                    (_rowTile[row].vramOff + x * 256) >> 7)
                .WithPalette16(pal)
                .WithPriority(gc.GetPriority())
                .Build(oams[x]);
        }
    }

    gc.SetPriority(oldPrio);
    gc.ResetClipArea();
}

void KeyboardBottomSheetView::VBlank()
{
    BottomSheetView::VBlank();

    for (int i = 0; i < kKeyRowCount; i++)
    {
        if (_rowTile[i].dirty && _rowTile[i].vramAddr)
        {
            memcpy((void*)_rowTile[i].vramAddr, _rowTile[i].buf.get(), kTileSize);
            _rowTile[i].dirty = false;
        }
    }
}

void KeyboardBottomSheetView::Focus(FocusManager& focusManager)
{
    focusManager.Unfocus();
    _focusRow = 0;
    _focusCol = 0;
}

View* KeyboardBottomSheetView::MoveFocus(
    View* currentFocus, FocusMoveDirection direction, View* source)
{
    (void)currentFocus; (void)direction; (void)source;
    return nullptr;
}

bool KeyboardBottomSheetView::HandleInput(
    const InputProvider& ip, FocusManager& fm)
{
    (void)fm;
    _heldRow = -1;
    _heldCol = -1;

    if (ip.Triggered(InputKey::B))
    {
        _closeRequested = true;
        return true;
    }

    if (ip.Triggered(InputKey::Select) && !_numericOnly)
    {
        _heldRow = 3;
        _heldCol = 0;
        ActivateKey(3, 0);
        return true;
    }

    if (ip.Triggered(InputKey::Start))
    {
        _heldRow = 3;
        _heldCol = 2;
        ActivateKey(3, 2);
        return true;
    }

    if (ip.Triggered(InputKey::Y) && !_numericOnly)
    {
        _heldRow = 2;
        _heldCol = 0;
        CycleAlphaMode();
        _yRepeatFrames = 0;
        return true;
    }

    if (ip.Current(InputKey::Y) && !_numericOnly)
    {
        _heldRow = 2;
        _heldCol = 0;
        _yRepeatFrames++;
        if (ShouldRepeat(_yRepeatFrames))
            CycleAlphaMode();
        return true;
    }

    _yRepeatFrames = 0;

    if (ip.Triggered(InputKey::L))
    {
        MoveCursor(-1);
        _lRepeatFrames = 0;
        return true;
    }

    if (ip.Current(InputKey::L))
    {
        _lRepeatFrames++;
        if (ShouldRepeat(_lRepeatFrames))
            MoveCursor(-1);
        return true;
    }

    _lRepeatFrames = 0;

    if (ip.Triggered(InputKey::R))
    {
        MoveCursor(1);
        _rRepeatFrames = 0;
        return true;
    }

    if (ip.Current(InputKey::R))
    {
        _rRepeatFrames++;
        if (ShouldRepeat(_rRepeatFrames))
            MoveCursor(1);
        return true;
    }

    _rRepeatFrames = 0;

    if (ip.Triggered(InputKey::A))
    {
        _heldRow = _focusRow;
        _heldCol = _focusCol;
        ActivateKey(_focusRow, _focusCol);
        if (IsRepeatableKey(_focusRow, _focusCol))
        {
            _aRepeatRow = _focusRow;
            _aRepeatCol = _focusCol;
            _aRepeatFrames = 0;
        }
        else
        {
            _aRepeatRow = -1;
            _aRepeatCol = -1;
            _aRepeatFrames = 0;
        }
        return true;
    }

    if (ip.Current(InputKey::A) && _aRepeatRow >= 0 && _aRepeatCol >= 0)
    {
        _heldRow = _aRepeatRow;
        _heldCol = _aRepeatCol;
        _aRepeatFrames++;
        if (ShouldRepeatKey(_aRepeatRow, _aRepeatCol, _aRepeatFrames))
            ActivateKey(_aRepeatRow, _aRepeatCol);
        return true;
    }

    _aRepeatRow = -1;
    _aRepeatCol = -1;
    _aRepeatFrames = 0;

    if (ip.Current(InputKey::X))
    {
        _heldRow = 2;
        _heldCol = 8;
        if (ip.Triggered(InputKey::X))
        {
            Backspace();
            _xRepeatFrames = 0;
        }
        else
        {
            _xRepeatFrames++;
            if (ShouldRepeatKey(2, 8, _xRepeatFrames))
            {
                Backspace();
            }
        }
        return true;
    }

    _xRepeatFrames = 0;

    bool moved = false;
    if (ip.Triggered(InputKey::DpadLeft))
    {
        int count = kRowKeyCounts[_focusRow];
        _focusCol = (_focusCol - 1 + count) % count;
        moved = true;
    }
    if (ip.Triggered(InputKey::DpadRight))
    {
        int count = kRowKeyCounts[_focusRow];
        _focusCol = (_focusCol + 1) % count;
        moved = true;
    }
    if (ip.Triggered(InputKey::DpadUp))
    {
        if (_focusRow > 0)
        {
            int cx = GetKeyScreenCenterX(_focusRow, _focusCol);
            _focusRow--;
            _focusCol = FindNearestCol(_focusRow, cx);
            moved = true;
        }
    }
    if (ip.Triggered(InputKey::DpadDown))
    {
        if (_focusRow < kKeyRowCount - 1)
        {
            int cx = GetKeyScreenCenterX(_focusRow, _focusCol);
            _focusRow++;
            _focusCol = FindNearestCol(_focusRow, cx);
            moved = true;
        }
    }

    if (moved && _numericOnly && IsKeyDisabled(_focusRow, _focusCol))
    {
        bool found = false;
        int count = kRowKeyCounts[_focusRow];
        for (int d = 1; d < count && !found; d++)
        {
            int left = (_focusCol - d + count) % count;
            if (!IsKeyDisabled(_focusRow, left)) { _focusCol = left; found = true; break; }
            int right = (_focusCol + d) % count;
            if (!IsKeyDisabled(_focusRow, right)) { _focusCol = right; found = true; break; }
        }
        if (!found)
        {
            int cx = GetKeyScreenCenterX(_focusRow, _focusCol);
            bool goingDown = ip.Triggered(InputKey::DpadDown);
            int step = goingDown ? 1 : -1;
            bool recovered = false;
            for (int r = _focusRow + step; r >= 0 && r < kKeyRowCount; r += step)
            {
                int col = FindNearestCol(r, cx);
                if (!IsKeyDisabled(r, col))
                {
                    _focusRow = r;
                    _focusCol = col;
                    recovered = true;
                    break;
                }
                int rc = kRowKeyCounts[r];
                for (int d = 1; d < rc; d++)
                {
                    int left2 = (col - d + rc) % rc;
                    if (!IsKeyDisabled(r, left2)) { _focusRow = r; _focusCol = left2; recovered = true; break; }
                    int right2 = (col + d) % rc;
                    if (!IsKeyDisabled(r, right2)) { _focusRow = r; _focusCol = right2; recovered = true; break; }
                }
                if (recovered) break;
            }
            if (!recovered)
            {
                _focusRow = 0;
                _focusCol = 0;
            }
        }
    }

    return moved;
}

bool KeyboardBottomSheetView::HandleTouch(
    const TouchEvent& event, FocusManager& fm)
{
    (void)fm;

    if (HitTestInputField(event.position.x, event.position.y))
    {
        _pressedRow = -1;
        _pressedCol = -1;
        _touchRepeatRow = -1;
        _touchRepeatCol = -1;

        if (event.type == TouchEventType::Down || event.type == TouchEventType::Move)
            SetCursorIndex(GetCursorIndexFromTouchX(event.position.x));
        return true;
    }

    int r, c;
    bool hit = HitTest(event.position.x,
                       event.position.y - _position.y, r, c);
    if (hit && IsKeyDisabled(r, c))
        hit = false;

    if (event.type == TouchEventType::Down || event.type == TouchEventType::Move)
    {
        _pressedRow = hit ? r : -1;
        _pressedCol = hit ? c : -1;
        if (hit) { _focusRow = r; _focusCol = c; }

        if (event.type == TouchEventType::Down)
        {
            if (hit && IsRepeatableKey(r, c))
            {
                ActivateKey(r, c);
                _touchRepeatRow = r;
                _touchRepeatCol = c;
            }
            else
            {
                _touchRepeatRow = -1;
                _touchRepeatCol = -1;
            }
        }
        else if (hit && r == _touchRepeatRow && c == _touchRepeatCol)
        {
            if (ShouldRepeatKey(r, c, event.holdFrames))
                ActivateKey(r, c);
        }
        else
        {
            _touchRepeatRow = -1;
            _touchRepeatCol = -1;
        }
        return true;
    }
    if (event.type == TouchEventType::Up)
    {
        if (hit && r == _pressedRow && c == _pressedCol
            && !IsRepeatableKey(r, c))
            ActivateKey(r, c);
        _pressedRow = -1;
        _pressedCol = -1;
        _touchRepeatRow = -1;
        _touchRepeatCol = -1;
        return true;
    }
    return false;
}

void KeyboardBottomSheetView::OnDismissed()
{
    _closeRequested = true;
}
