#include "common.h"
#include <cstring>
#include <memory>
#include <nds/system.h>
#include "romBrowser/views/InfoBottomSheetView.h"
#include "romBrowser/views/KeyboardBottomSheetView.h"
#include "firmwareIpc.h"
#include "firmwareIpcClient.h"
#include "App.h"

namespace
{
constexpr int kWifiSsidMaxLength = 32;
constexpr int kWifiWepMaxLength = 32;

bool isFirmwareWifiHexWepMode(u8 wepMode);

bool WriteFirmwareUserSettings()
{
    return firmware_writeUserSettings(PersonalData);
}

bool validateUserName(const char16_t*, int len, void*)
{
    return len > 0;
}

bool validateWifiSsid(const char16_t* text, int len, void*)
{
    if (!text || len <= 0 || len > kWifiSsidMaxLength)
        return false;

    for (int i = 0; i < len; i++)
    {
        if (text[i] == 0 || text[i] > 0x7F)
            return false;
    }

    return true;
}

bool isAsciiText(const char16_t* text, int len)
{
    if (!text || len < 0)
        return false;

    for (int i = 0; i < len; i++)
    {
        if (text[i] == 0 || text[i] > 0x7F)
            return false;
    }

    return true;
}

bool isHexDigit(char16_t ch)
{
    return (ch >= u'0' && ch <= u'9')
        || (ch >= u'A' && ch <= u'F')
        || (ch >= u'a' && ch <= u'f');
}

u8 hexDigitToValue(char16_t ch)
{
    if (ch >= u'0' && ch <= u'9')
        return (u8)(ch - u'0');
    if (ch >= u'a' && ch <= u'f')
        return (u8)(10 + ch - u'a');
    return (u8)(10 + ch - u'A');
}

bool isHexText(const char16_t* text, int len)
{
    if (!text || len <= 0)
        return false;

    for (int i = 0; i < len; i++)
    {
        if (!isHexDigit(text[i]))
            return false;
    }

    return true;
}

u8 getWifiWepModeForInput(const char16_t* text, int len)
{
    if (len == 0)
        return 0;
    if (len == 10 && isHexText(text, len))
        return 1;
    if (len == 26 && isHexText(text, len))
        return 2;
    if (len == 32 && isHexText(text, len))
        return 3;
    if (len == 5)
        return 5;
    if (len == 13)
        return 6;
    if (len == 16)
        return 7;
    return 0xFF;
}

bool validateWifiWepKey(const char16_t* text, int len, void*)
{
    if (!text || len < 0 || len > kWifiWepMaxLength)
        return false;

    const u8 wepMode = getWifiWepModeForInput(text, len);
    if (wepMode == 0xFF)
        return false;
    if (wepMode == 0 || isFirmwareWifiHexWepMode(wepMode))
        return true;
    return isAsciiText(text, len);
}

int getFirmwareWifiSsidLength(const u8* rawProfile)
{
    if (!rawProfile)
        return 0;

    int length = 0;
    while (length < 32)
    {
        const u8 ch = rawProfile[0x40 + length];
        if (ch == 0 || ch == 0xFF)
            break;
        length++;
    }

    return length;
}

int getFirmwareWifiWepByteCount(u8 wepMode)
{
    switch (wepMode)
    {
        case 1:
        case 5:
            return 5;
        case 2:
        case 6:
            return 13;
        case 3:
        case 7:
            return 16;
        default:
            return 0;
    }
}

bool isFirmwareWifiHexWepMode(u8 wepMode)
{
    return wepMode >= 1 && wepMode <= 3;
}

int findFirmwareWifiWepKeySlot(const u8* rawProfile, int byteCount)
{
    if (!rawProfile || byteCount <= 0)
        return 0;

    for (int slot = 0; slot < 4; slot++)
    {
        const u8* key = &rawProfile[0x80 + slot * 16];
        for (int i = 0; i < byteCount; i++)
        {
            if (key[i] != 0 && key[i] != 0xFF)
                return slot;
        }
    }

    return 0;
}

void decodeWifiSsidInitialText(char16_t* outText, int outCapacity, const u8* rawProfile)
{
    if (!outText || outCapacity <= 0)
        return;

    int length = getFirmwareWifiSsidLength(rawProfile);
    if (length > outCapacity - 1)
        length = outCapacity - 1;

    for (int i = 0; i < length; i++)
        outText[i] = (char16_t)rawProfile[0x40 + i];
    outText[length] = 0;
}

void decodeWifiWepInitialText(char16_t* outText, int outCapacity, const u8* rawProfile)
{
    if (!outText || outCapacity <= 0)
        return;

    outText[0] = 0;
    if (!rawProfile)
        return;

    const u8 wepMode = rawProfile[0xE6];
    const int byteCount = getFirmwareWifiWepByteCount(wepMode);
    if (byteCount <= 0)
        return;

    const int slot = findFirmwareWifiWepKeySlot(rawProfile, byteCount);
    const u8* key = &rawProfile[0x80 + slot * 16];

    if (isFirmwareWifiHexWepMode(wepMode))
    {
        static const char16_t kHexDigits[] = u"0123456789ABCDEF";
        const int maxByteCount = (outCapacity - 1) / 2;
        const int clampedByteCount = byteCount < maxByteCount ? byteCount : maxByteCount;
        for (int i = 0; i < clampedByteCount; i++)
        {
            outText[i * 2 + 0] = kHexDigits[(key[i] >> 4) & 0x0F];
            outText[i * 2 + 1] = kHexDigits[key[i] & 0x0F];
        }
        outText[clampedByteCount * 2] = 0;
        return;
    }

    int length = 0;
    while (length < byteCount && length < outCapacity - 1)
    {
        const u8 ch = key[length];
        if (ch == 0 || ch == 0xFF)
            break;
        outText[length] = (char16_t)ch;
        length++;
    }
    outText[length] = 0;
}

void prepareWifiProfileForEditing(u8* rawProfile)
{
    if (!rawProfile || rawProfile[0xE7] != 0xFF)
        return;

    std::memset(&rawProfile[0x40], 0, 0x20);
    std::memset(&rawProfile[0x60], 0, 0x20);
    std::memset(&rawProfile[0x80], 0, 0x40);
    std::memset(&rawProfile[0xC0], 0, 0x10);
    rawProfile[0xD0] = 0;
    rawProfile[0xE5] = 0;
    rawProfile[0xE6] = 0;
    rawProfile[0xE7] = 0;
    rawProfile[0xE8] = 0;
    rawProfile[0xE9] = 0;
    rawProfile[0xEA] = 0x78;
    rawProfile[0xEB] = 0x05;
    rawProfile[0xEC] = 0;
    rawProfile[0xED] = 0;
    rawProfile[0xEE] = 0;
    rawProfile[0xEF] = 1;
}

void applyWifiSsidToProfile(u8* rawProfile, const char16_t* text, int len)
{
    if (!rawProfile)
        return;

    prepareWifiProfileForEditing(rawProfile);
    std::memset(&rawProfile[0x40], 0, 0x20);
    for (int i = 0; i < len && i < 32; i++)
        rawProfile[0x40 + i] = (u8)text[i];
    rawProfile[0xE8] = (u8)len;
    rawProfile[0xE9] = 0;
}

void applyWifiWepKeyToProfile(u8* rawProfile, const char16_t* text, int len)
{
    if (!rawProfile)
        return;

    prepareWifiProfileForEditing(rawProfile);
    std::memset(&rawProfile[0x80], 0, 0x40);

    const u8 wepMode = getWifiWepModeForInput(text, len);
    rawProfile[0xE5] = 0;
    rawProfile[0xE6] = wepMode == 0xFF ? 0 : wepMode;

    if (wepMode == 0 || wepMode == 0xFF)
        return;

    const int byteCount = getFirmwareWifiWepByteCount(wepMode);
    u8 encodedKey[16] = {};

    if (isFirmwareWifiHexWepMode(wepMode))
    {
        for (int i = 0; i < byteCount; i++)
            encodedKey[i] = (u8)((hexDigitToValue(text[i * 2]) << 4) | hexDigitToValue(text[i * 2 + 1]));
    }
    else
    {
        for (int i = 0; i < byteCount; i++)
            encodedKey[i] = (u8)text[i];
    }

    for (int slot = 0; slot < 4; slot++)
        std::memcpy(&rawProfile[0x80 + slot * 16], encodedKey, sizeof(encodedKey));
}

}

void App::PollFirmwareUserSettingsEditRequest()
{
    const int fieldId = _romBrowserController.ConsumeFirmwareUserSettingsEditRequest();
    if (fieldId == IRomBrowserController::kNoFirmwareEditRequest)
        return;

    if (fieldId == IRomBrowserController::kFirmwareWriteOnlyRequest)
    {
        WriteFirmwareUserSettings();
        return;
    }

    _firmwareUserSettingsEditState = FirmwareUserSettingsEditState();
    _firmwareUserSettingsEditState.requestedField = fieldId;

    switch (fieldId)
    {
        case IRomBrowserController::kFirmwareUserNameField:
        {
            char16_t initial[24];
            u32 nameLen = PersonalData->nameLen;
            if (nameLen > 10)
                nameLen = 10;
            for (u32 i = 0; i < nameLen; i++)
                initial[i] = (char16_t)PersonalData->name[i];
            initial[nameLen] = 0;

            auto kbd = std::make_unique<KeyboardBottomSheetView>(
                &_theme->GetMaterialColorScheme(), _theme->GetFontRepository(),
                u"Enter username (1-10 chars)");
            kbd->SetMaxInputLength(10);
            kbd->SetInitialText(initial);
            kbd->SetValidateFunc(validateUserName);
            _dialogPresenter.ShowDialogOverlay(std::move(kbd));
            break;
        }
        case IRomBrowserController::kFirmwareMessageField:
        {
            char16_t initial[32];
            u32 msgLen = PersonalData->messageLen;
            if (msgLen > 26)
                msgLen = 26;
            for (u32 i = 0; i < msgLen; i++)
                initial[i] = (char16_t)PersonalData->message[i];
            initial[msgLen] = 0;

            auto kbd = std::make_unique<KeyboardBottomSheetView>(
                &_theme->GetMaterialColorScheme(), _theme->GetFontRepository(),
                u"Enter message (max 26 chars)");
            kbd->SetMaxInputLength(26);
            kbd->SetInitialText(initial);
            _dialogPresenter.ShowDialogOverlay(std::move(kbd));
            break;
        }
        case IRomBrowserController::kFirmwareThemeField:
        {
            const int color = (int)(u8)PersonalData->theme;
            auto picker = std::make_unique<ColorPickerBottomSheetView>(
                &_theme->GetMaterialColorScheme(), _theme->GetFontRepository(),
                color);
            _dialogPresenter.ReplaceDialogImmediately(std::move(picker));
            break;
        }
        case IRomBrowserController::kFirmwareLanguageField:
        {
            const int lang = (int)(u8)PersonalData->language;
            auto picker = std::make_unique<LanguagePickerBottomSheetView>(
                &_theme->GetMaterialColorScheme(), _theme->GetFontRepository(),
                lang);
            _dialogPresenter.ReplaceDialogImmediately(std::move(picker));
            break;
        }
        default:
        {
            if (IRomBrowserController::IsFirmwareWifiSsidField(fieldId)
                || IRomBrowserController::IsFirmwareWifiWepKeyField(fieldId))
            {
                const int profileIndex = IRomBrowserController::DecodeFirmwareWifiProfileIndex(fieldId);
                alignas(32) u8 rawProfile[FW_IPC_WIFI_PROFILE_SIZE];
                if (profileIndex < 0
                    || !firmware_readWifiProfile(profileIndex, rawProfile, sizeof(rawProfile)))
                {
                    _firmwareUserSettingsEditState = FirmwareUserSettingsEditState();
                    break;
                }

                char16_t initial[kWifiWepMaxLength + 1] = {};
                auto kbd = std::make_unique<KeyboardBottomSheetView>(
                    &_theme->GetMaterialColorScheme(), _theme->GetFontRepository(),
                    IRomBrowserController::IsFirmwareWifiSsidField(fieldId)
                        ? u"Enter SSID (1-32 chars)"
                        : u"WEP key: empty, 5/10/13/16/26/32");

                if (IRomBrowserController::IsFirmwareWifiSsidField(fieldId))
                {
                    decodeWifiSsidInitialText(initial, sizeof(initial) / sizeof(initial[0]), rawProfile);
                    kbd->SetMaxInputLength(kWifiSsidMaxLength);
                    kbd->SetValidateFunc(validateWifiSsid);
                }
                else
                {
                    decodeWifiWepInitialText(initial, sizeof(initial) / sizeof(initial[0]), rawProfile);
                    kbd->SetMaxInputLength(kWifiWepMaxLength);
                    kbd->SetValidateFunc(validateWifiWepKey);
                }

                kbd->SetInitialText(initial);
                _dialogPresenter.ShowDialogOverlay(std::move(kbd));
                break;
            }

            _firmwareUserSettingsEditState = FirmwareUserSettingsEditState();
            break;
        }
    }
}

void App::PollFirmwareUserSettingsEditResult()
{
    auto& editState = _firmwareUserSettingsEditState;

    if (editState.requestedField == IRomBrowserController::kNoFirmwareEditRequest)
        return;

    auto* dialog = _dialogPresenter.GetCurrentDialog();
    if (!dialog)
        return;

    const int dialogTypeId = dialog->GetDialogTypeId();

    if (dialogTypeId == KeyboardBottomSheetView::kDialogTypeId)
    {
        auto* kbd = static_cast<KeyboardBottomSheetView*>(dialog);
        if (!kbd->IsCloseRequested())
            return;

        if (kbd->IsSubmitted())
            ApplyFirmwareUserSettingsEditResult(
                editState.requestedField, kbd->GetInputText(), kbd->GetInputLength());

        editState = FirmwareUserSettingsEditState();
        _dialogPresenter.CloseDialog();
        return;
    }

    if (dialogTypeId == ColorPickerBottomSheetView::kDialogTypeId)
    {
        auto* picker = static_cast<ColorPickerBottomSheetView*>(dialog);
        if (!picker->IsCloseRequested())
            return;

        if (picker->IsSubmitted())
        {
            PersonalData->theme = (u8)picker->GetSelectedIndex();
            WriteFirmwareUserSettings();
        }

        const int restoredSelection = editState.requestedField;
        editState = FirmwareUserSettingsEditState();
        auto infoDialog = std::make_unique<SettingsInfoBottomSheetView>(
            &_romBrowserController, &_theme->GetMaterialColorScheme(), _theme->GetFontRepository(),
            restoredSelection);
        _dialogPresenter.ReplaceDialogImmediately(std::move(infoDialog));
        return;
    }

    if (dialogTypeId == LanguagePickerBottomSheetView::kDialogTypeId)
    {
        auto* picker = static_cast<LanguagePickerBottomSheetView*>(dialog);
        if (!picker->IsCloseRequested())
            return;

        if (picker->IsSubmitted())
        {
            static constexpr int kGridToLang[6] = { 1, 3, 2, 5, 4, 0 };
            PersonalData->language = (u8)kGridToLang[picker->GetSelectedIndex()];
            WriteFirmwareUserSettings();
        }

        const int restoredSelection = editState.requestedField;
        editState = FirmwareUserSettingsEditState();
        auto infoDialog = std::make_unique<SettingsInfoBottomSheetView>(
            &_romBrowserController, &_theme->GetMaterialColorScheme(), _theme->GetFontRepository(),
            restoredSelection);
        _dialogPresenter.ReplaceDialogImmediately(std::move(infoDialog));
        return;
    }
}

void App::ApplyFirmwareUserSettingsEditResult(int fieldId, const char16_t* text, int len)
{
    if (IRomBrowserController::IsFirmwareWifiSsidField(fieldId)
        || IRomBrowserController::IsFirmwareWifiWepKeyField(fieldId))
    {
        const int profileIndex = IRomBrowserController::DecodeFirmwareWifiProfileIndex(fieldId);
        if (profileIndex < 0)
            return;

        alignas(32) u8 rawProfile[FW_IPC_WIFI_PROFILE_SIZE];
        if (!firmware_readWifiProfile(profileIndex, rawProfile, sizeof(rawProfile)))
            std::memset(rawProfile, 0xFF, sizeof(rawProfile));

        if (IRomBrowserController::IsFirmwareWifiSsidField(fieldId))
        {
            if (!validateWifiSsid(text, len, nullptr))
                return;
            applyWifiSsidToProfile(rawProfile, text, len);
        }
        else
        {
            if (!validateWifiWepKey(text, len, nullptr))
                return;
            applyWifiWepKeyToProfile(rawProfile, text, len);
        }

        firmware_writeWifiProfile(profileIndex, rawProfile, sizeof(rawProfile));
        return;
    }

    bool shouldWrite = false;

    switch (fieldId)
    {
        case IRomBrowserController::kFirmwareUserNameField:
        {
            if (len <= 0)
                break;
            if (len > 10)
                len = 10;
            for (int i = 0; i < 10; i++)
                PersonalData->name[i] = 0;
            for (int i = 0; i < len; i++)
                PersonalData->name[i] = (s16)text[i];
            PersonalData->nameLen = (u8)len;
            shouldWrite = true;
            break;
        }
        case IRomBrowserController::kFirmwareMessageField:
        {
            if (len > 26)
                len = 26;
            for (int i = 0; i < 26; i++)
                PersonalData->message[i] = 0;
            for (int i = 0; i < len; i++)
                PersonalData->message[i] = (s16)text[i];
            PersonalData->messageLen = (u8)len;
            shouldWrite = true;
            break;
        }
    }

    if (shouldWrite)
        WriteFirmwareUserSettings();
}
