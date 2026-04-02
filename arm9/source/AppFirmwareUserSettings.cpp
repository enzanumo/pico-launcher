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

bool validateUserName(const char16_t*, int len, void*)
{
    return len > 0;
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
