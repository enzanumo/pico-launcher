#include "common.h"
#include <memory>
#include <nds/system.h>
#include "romBrowser/views/InfoBottomSheetView.h"
#include "romBrowser/views/KeyboardBottomSheetView.h"
#include "firmwareIpcClient.h"
#include "App.h"

namespace
{

bool WriteFirmwareUserSettings()
{
    return firmware_writeUserSettings(PersonalData);
}

int parseBirthdayNumber(const char16_t* text, int len)
{
    if (len <= 0 || len > 2)
        return -1;

    int val = 0;
    for (int i = 0; i < len; i++)
    {
        const char16_t ch = text[i];
        if (ch < u'0' || ch > u'9')
            return -1;
        val = val * 10 + (ch - u'0');
    }
    return val;
}

bool validateBirthdayDay(const char16_t* text, int len, void*)
{
    const int v = parseBirthdayNumber(text, len);
    return v >= 1 && v <= 31;
}

bool validateUserName(const char16_t*, int len, void*)
{
    return len > 0;
}

int maxDaysInMonth(int month)
{
    switch (month)
    {
        case 2: return 29;
        case 4:
        case 6:
        case 9:
        case 11: return 30;
        default: return 31;
    }
}

struct BirthdayMonthValidateCtx
{
    u8 day;
};

bool validateBirthdayMonth(const char16_t* text, int len, void* userData)
{
    auto* ctx = static_cast<BirthdayMonthValidateCtx*>(userData);
    const int v = parseBirthdayNumber(text, len);
    if (v < 1 || v > 12)
        return false;
    return ctx->day <= maxDaysInMonth(v);
}

BirthdayMonthValidateCtx sBirthdayMonthCtx;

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
        case IRomBrowserController::kFirmwareBirthdayField:
        {
            char dayStr[4];
            dayStr[0] = '0' + PersonalData->birthDay / 10;
            dayStr[1] = '0' + PersonalData->birthDay % 10;
            dayStr[2] = 0;

            char16_t initial16[4];
            for (int i = 0; i < 3; i++)
                initial16[i] = (char16_t)dayStr[i];

            auto kbd = std::make_unique<KeyboardBottomSheetView>(
                &_theme->GetMaterialColorScheme(), _theme->GetFontRepository(),
                u"Enter day (1-31)");
            kbd->SetMaxInputLength(2);
            kbd->SetInitialText(initial16);
            kbd->SetValidateFunc(validateBirthdayDay);
            kbd->SetNumericOnly(true);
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
        {
            if (!(editState.requestedField == IRomBrowserController::kFirmwareBirthdayField
                && editState.birthdayPhase == 0))
            {
                ApplyFirmwareUserSettingsEditResult(
                    editState.requestedField, kbd->GetInputText(), kbd->GetInputLength());
            }
        }

        if (kbd->IsSubmitted()
            && editState.requestedField == IRomBrowserController::kFirmwareBirthdayField
            && editState.birthdayPhase == 0)
        {
            editState.pendingBirthdayDay =
                (u8)parseBirthdayNumber(kbd->GetInputText(), kbd->GetInputLength());
            editState.birthdayPhase = 1;

            char monthStr[4];
            monthStr[0] = '0' + PersonalData->birthMonth / 10;
            monthStr[1] = '0' + PersonalData->birthMonth % 10;
            monthStr[2] = 0;
            char16_t initial16[4];
            for (int i = 0; i < 3; i++)
                initial16[i] = (char16_t)monthStr[i];

            sBirthdayMonthCtx.day = editState.pendingBirthdayDay;
            auto kbd2 = std::make_unique<KeyboardBottomSheetView>(
                &_theme->GetMaterialColorScheme(), _theme->GetFontRepository(),
                u"Enter month (1-12)");
            kbd2->SetMaxInputLength(2);
            kbd2->SetInitialText(initial16);
            kbd2->SetValidateFunc(validateBirthdayMonth, &sBirthdayMonthCtx);
            kbd2->SetNumericOnly(true);
            _dialogPresenter.ReplaceDialog(std::move(kbd2));
            return;
        }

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
        case IRomBrowserController::kFirmwareBirthdayField:
        {
            const int month = parseBirthdayNumber(text, len);
            if (month >= 1 && month <= 12 && _firmwareUserSettingsEditState.pendingBirthdayDay >= 1
                && _firmwareUserSettingsEditState.pendingBirthdayDay <= maxDaysInMonth(month))
            {
                PersonalData->birthDay = _firmwareUserSettingsEditState.pendingBirthdayDay;
                PersonalData->birthMonth = (u8)month;
                shouldWrite = true;
            }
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
