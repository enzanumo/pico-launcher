#pragma once
#include <memory>
#include "BottomSheetView.h"
#include "gui/views/Label2DView.h"
#include "themes/material/MaterialColorScheme.h"
#include "themes/IFontRepository.h"
#include "themes/FontType.h"

class IVramManager;

class KeyboardBottomSheetView : public BottomSheetView
{
public:
    static constexpr int kDialogTypeId = 100;

    KeyboardBottomSheetView(
        const MaterialColorScheme* colorScheme,
        const IFontRepository* fontRepository,
        const char16_t* hintText = u"placeholder");

    int GetDialogTypeId() const override { return kDialogTypeId; }
    int GetTargetVisibleY() const override { return 106; }
    bool UseBottomSheetBackground() const override { return false; }
    int GetScrimTargetBlend() const override { return 0; }

    void InitVram(const VramContext& vramContext) override;
    void Update() override;
    void Draw(GraphicsContext& graphicsContext) override;
    void VBlank() override;

    bool HandleInput(const InputProvider& inputProvider, FocusManager& focusManager) override;
    bool HandleTouch(const TouchEvent& event, FocusManager& focusManager) override;
    void OnDismissed() override;

    void Focus(FocusManager& focusManager) override;
    View* MoveFocus(View* currentFocus, FocusMoveDirection direction, View* source) override;

    bool IsCloseRequested() const { return _closeRequested; }
    bool IsSubmitted() const { return _submitted; }
    const char16_t* GetInputText() const { return _inputText; }
    int GetInputLength() const { return _inputLen; }
    void SetMaxInputLength(int maxLen) { _maxInputLen = (maxLen > 0 && maxLen <= kMaxInput) ? maxLen : kMaxInput; }
    void SetInitialText(const char16_t* text);
    void SetNumericOnly(bool numericOnly);

    using ValidateFunc = bool(*)(const char16_t* text, int len, void* userData);
    void SetValidateFunc(ValidateFunc func, void* userData = nullptr)
    {
        _validateFunc = func;
        _validateUserData = userData;
    }

    Rectangle GetFullyCoveredArea() const override
    {
        return Rectangle(0, _position.y, 256, 192 - _position.y);
    }

private:
    enum class AlphaMode : u8 { Lower, ShiftOnce, CapsLock };
    enum class ShiftSource : u8 { None, Manual, AutoCap };

    static constexpr int kKeyRowCount = 4;
    static constexpr int kRowKeyCounts[kKeyRowCount] = { 10, 9, 9, 3 };

    static constexpr int kKeyOamW = 32;
    static constexpr int kKeyOamH = 16;
    static constexpr int kKeyVisW = 22;
    static constexpr int kKeyVisH = 14;
    static constexpr int kKeyBorderX = (kKeyOamW - kKeyVisW) / 2;
    static constexpr int kKeyBorderY = (kKeyOamH - kKeyVisH) / 2;
    static constexpr int kKeyStrideX = 24;

    static constexpr int kInputFieldX = 16;
    static constexpr int kInputFieldW = 224;
    static constexpr int kInputTextPaddingX = 4;
    static constexpr int kCursorOffsetX = -2;
    static constexpr int kInputFieldY = 2;
    static constexpr int kFirstRowY = 18;
    static constexpr int kRowStrideY = 16;
    static constexpr int kPanelOamW = 64;
    static constexpr int kPanelOamH = 32;

    static constexpr int kRowStartX[3] = {
        (256 - 10 * kKeyStrideX + (kKeyStrideX - kKeyOamW)) / 2,
        (256 - 9  * kKeyStrideX + (kKeyStrideX - kKeyOamW)) / 2,
        (256 - 9  * kKeyStrideX + (kKeyStrideX - kKeyOamW)) / 2,
    };

    static constexpr int kRow3BaseX = (256 - 200) / 2;
    static constexpr int kRow3ToggleX  = kRow3BaseX;
    static constexpr int kRow3SpaceX   = kRow3BaseX + 36;
    static constexpr int kRow3SpaceOams = 4;
    static constexpr int kRow3EnterX   = kRow3SpaceX + kRow3SpaceOams * kKeyOamW + 4;

    static constexpr int kTileW = 256;
    static constexpr int kTileH = 16;
    static constexpr int kTileSize = (kTileW * kTileH) >> 1;

    static const char16_t kRow0Lower[];
    static const char16_t kRow0Upper[];
    static const char16_t kRow0Symbol[];
    static const char16_t kRow1Lower[];
    static const char16_t kRow1Upper[];
    static const char16_t kRow1Symbol[];
    static const char16_t kRow2Lower[];
    static const char16_t kRow2Upper[];
    static const char16_t kRow2Symbol[];

    const MaterialColorScheme* _colorScheme;
    const nft2_header_t* _font;

    Label2DView _inputLabel;
    Label2DView _cursorLabel;
    static constexpr int kMaxInput = 48;
    char16_t _inputText[kMaxInput + 1] = {};
    char16_t _hintText[kMaxInput + 1] = {};
    int _inputLen = 0;
    int _cursorIndex = 0;
    int _inputScrollX = 0;
    int _cursorBlinkFrames = 0;
    bool _cursorVisible = true;

    u32 _panelBgVramOff = 0;
    u32 _keyBgVramOff = 0;  
    u32 _spaceBgVramOff = 0;

    struct RowTile {
        std::unique_ptr<u8[]> buf;
        u32 vramOff = 0;
        vu16* vramAddr = nullptr;
        bool dirty = true;
    };
    RowTile _rowTile[kKeyRowCount];

    AlphaMode _alphaMode = AlphaMode::Lower;
    ShiftSource _shiftSource = ShiftSource::None;
    bool _symbolMode = false;
    bool _autoCapSuppressed = false;
    int _focusRow = 0;
    int _focusCol = 0;
    int _pressedRow = -1;
    int _pressedCol = -1;
    int _heldRow = -1;
    int _heldCol = -1;
    int _renderedPressedRow = -1;
    int _renderedPressedCol = -1;
    int _renderedHeldRow = -1;
    int _renderedHeldCol = -1;
    bool _closeRequested = false;
    bool _submitted = false;
    int _maxInputLen = kMaxInput;
    ValidateFunc _validateFunc = nullptr;
    void* _validateUserData = nullptr;
    bool _numericOnly = false;

    static constexpr int kRepeatDelay = 18;
    static constexpr int kRepeatRate  = 3;
    int _aRepeatRow = -1;
    int _aRepeatCol = -1;
    int _aRepeatFrames = 0;
    int _xRepeatFrames = 0;
    int _yRepeatFrames = 0;
    int _lRepeatFrames = 0;
    int _rRepeatFrames = 0;
    int _touchRepeatRow = -1;
    int _touchRepeatCol = -1;

    void GenKeyBgTile(IVramManager& vm);
    void GenSpaceBgTile(IVramManager& vm);
    void GenPanelBgTile(IVramManager& vm);
    void RenderRowText(int row);
    void RenderAllRows();
    void UpdateInputLabel();
    bool IsShowingHint() const;
    void ResetCursorBlink();
    void EnsureCursorVisible();
    void SetCursorIndex(int index, bool resetBlink = true);
    void MoveCursor(int delta);
    void ActivateKey(int row, int col);
    void TypeChar(char16_t c);
    void Backspace();
    void ToggleSymbolMode();
    void CycleAlphaMode();
    void ReevaluateAlphaMode();

    const char16_t* GetRowChars(int row) const;
    char16_t GetDisplayChar(int row, int col) const;
    bool IsSpecialKey(int row, int col) const;
    bool IsKeyDisabled(int row, int col) const;
    bool IsRepeatableKey(int row, int col) const;
    bool ShouldRepeat(int holdFrames) const;
    bool ShouldRepeatKey(int row, int col, int holdFrames) const;
    bool IsUppercaseMode() const;
    bool IsAutoCapContextAtCursor() const;
    bool HitTestInputField(int tx, int ty) const;
    int GetCursorIndexFromTouchX(int tx) const;
    u32 MeasureTextWidth(const char16_t* text, int length) const;
    u32 MeasurePrefixWidth(int length) const;
    u32 GetCursorGlyphWidth() const;
    int GetRepeatInterval(int holdFrames) const;
    int GetKeyPressOffsetY(int row, int col) const;
    int GetKeyScreenCenterX(int row, int col) const;
    int GetColCountForRow(int row) const { return kRowKeyCounts[row]; }
    bool HitTest(int tx, int ty, int& outRow, int& outCol) const;
    int FindNearestCol(int targetRow, int screenX) const;
};
