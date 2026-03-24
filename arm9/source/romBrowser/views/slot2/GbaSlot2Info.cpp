#include "common.h"
#include <cstring>
#include <nds/memory.h>
#include <nds/system.h>
#include "core/mini-printf.h"
#include "GbaSlot2EepromDatabase.h"
#include "GbaSlot2Info.h"

#define GBA_ROM_BASE8 ((const vu8*)0x08000000)
#define GBA_ROM_BASE32 ((const vu32*)0x08000000)

constexpr u32 kGbaSaveSearchWords = (32 * 1024 * 1024) / sizeof(u32);
constexpr u32 kMagicEepr = 0x52504545;
constexpr u32 kMagicSram = 0x4D415253;
constexpr u32 kMagicFlas = 0x53414C46;
constexpr u32 kMagicH1M_ = 0x5F4D3148;
constexpr u32 kGbaGameCodeOffset = 0xAC;
constexpr u32 kGbaGameCodeLength = 4;

namespace
{
enum class SaveTypeDetectionMatch : u8
{
    None,
    Generic,
    Exact
};

static void clearSaveTypeLabel(char* outSaveTypeLabel)
{
    if (!outSaveTypeLabel)
        return;

    outSaveTypeLabel[0] = 0;
}

static void readCurrentGameCode(char outGameCode[kGbaGameCodeLength + 1])
{
    if (!outGameCode)
        return;

    for (u32 i = 0; i < kGbaGameCodeLength; i++)
        outGameCode[i] = (char)GBA_ROM_BASE8[kGbaGameCodeOffset + i];

    outGameCode[kGbaGameCodeLength] = 0;
}

static bool isKnown64KbitEepromGameCode(const char gameCode[kGbaGameCodeLength + 1])
{
    if (!gameCode || gameCode[0] == 0)
        return false;

    constexpr u32 knownGameCodeCount =
        (sizeof(GBA_SLOT2_EEPROM_64K_GAME_CODES) - 1) / kGbaGameCodeLength;
    for (u32 i = 0; i < knownGameCodeCount; i++)
    {
        if (std::memcmp(
                &GBA_SLOT2_EEPROM_64K_GAME_CODES[i * kGbaGameCodeLength],
                gameCode,
                kGbaGameCodeLength) == 0)
        {
            return true;
        }
    }

    return false;
}

static void formatResolvedEepromSaveTypeLabel(
    const char* signature,
    char* outSaveTypeLabel,
    u32 outSaveTypeLabelLength)
{
    if (!outSaveTypeLabel || outSaveTypeLabelLength == 0)
        return;

    char gameCode[kGbaGameCodeLength + 1] = { 0 };
    readCurrentGameCode(gameCode);

    // The hardcoded database only stores known 64Kbit EEPROM titles.
    // Everything else falls back to 4Kbit.
    const char* sizeText = isKnown64KbitEepromGameCode(gameCode)
        ? "64Kbit"
        : "4Kbit";

    if (signature && signature[0] != 0)
    {
        mini_snprintf(outSaveTypeLabel, outSaveTypeLabelLength, "%s (%s)", signature, sizeText);
        return;
    }

    mini_snprintf(outSaveTypeLabel, outSaveTypeLabelLength, "EEPROM (%s)", sizeText);
}

static bool startsWith(const char* text, const char* prefix)
{
    if (!text || !prefix)
        return false;

    for (u32 i = 0; prefix[i] != 0; i++)
    {
        if (text[i] != prefix[i])
            return false;
    }

    return true;
}

static bool isDigit(char c)
{
    return c >= '0' && c <= '9';
}

static bool hasThreeDigitVersionSuffix(const char* signature, u32 prefixLength)
{
    if (!signature)
        return false;

    return isDigit(signature[prefixLength + 0])
        && isDigit(signature[prefixLength + 1])
        && isDigit(signature[prefixLength + 2])
        && signature[prefixLength + 3] == 0;
}

static bool isSaveTypeSignatureChar(char c)
{
    return (c >= 'A' && c <= 'Z')
        || (c >= '0' && c <= '9')
        || c == '_';
}

static bool extractSaveTypeSignature(u32 byteOffset, char* outSignature, u32 outSignatureLength)
{
    if (!outSignature || outSignatureLength == 0)
        return false;

    u32 length = 0;
    while (length + 1 < outSignatureLength)
    {
        char c = (char)GBA_ROM_BASE8[byteOffset + length];
        if (!isSaveTypeSignatureChar(c))
            break;

        outSignature[length++] = c;
    }

    outSignature[length] = 0;
    return length != 0;
}

static bool isRecognizedSaveTypeSignature(const char* signature)
{
    return (startsWith(signature, "EEPROM_V") && hasThreeDigitVersionSuffix(signature, 8))
        || (startsWith(signature, "SRAM_V") && hasThreeDigitVersionSuffix(signature, 6))
        || (startsWith(signature, "SRAM_F_V") && hasThreeDigitVersionSuffix(signature, 8))
        || (startsWith(signature, "FLASH_V") && hasThreeDigitVersionSuffix(signature, 7))
        || (startsWith(signature, "FLASH512_V") && hasThreeDigitVersionSuffix(signature, 10))
        || (startsWith(signature, "FLASH1M_V") && hasThreeDigitVersionSuffix(signature, 9));
}

static bool formatDetectedSaveTypeLabel(
    u32 byteOffset,
    GbaSlot2SaveType saveType,
    char* outSaveTypeLabel,
    u32 outSaveTypeLabelLength)
{
    if (!outSaveTypeLabel || outSaveTypeLabelLength == 0)
        return false;

    clearSaveTypeLabel(outSaveTypeLabel);

    char signature[GBA_SLOT2_SAVE_TYPE_LABEL_LENGTH] = { 0 };
    if (!extractSaveTypeSignature(byteOffset, signature, sizeof(signature))
        || !isRecognizedSaveTypeSignature(signature))
    {
        return false;
    }

    switch (saveType)
    {
        case GbaSlot2SaveType::Flash64K:
            mini_snprintf(outSaveTypeLabel, outSaveTypeLabelLength, "%s (512Kbit)", signature);
            return true;

        case GbaSlot2SaveType::Flash128K:
            mini_snprintf(outSaveTypeLabel, outSaveTypeLabelLength, "%s (1024Kbit)", signature);
            return true;

        case GbaSlot2SaveType::Sram32K:
            mini_snprintf(outSaveTypeLabel, outSaveTypeLabelLength, "%s (256Kbit)", signature);
            return true;

        case GbaSlot2SaveType::Eeprom:
            formatResolvedEepromSaveTypeLabel(signature, outSaveTypeLabel, outSaveTypeLabelLength);
            return true;

        case GbaSlot2SaveType::None:
        case GbaSlot2SaveType::Unknown:
        default:
            return false;
    }
}

static SaveTypeDetectionMatch TryDetectGbaSaveTypeAtWord(
    u32 wordIndex,
    GbaSlot2SaveType& outSaveType,
    char* outSaveTypeLabel,
    u32 outSaveTypeLabelLength)
{
    u32 value = GBA_ROM_BASE32[wordIndex];
    if (value == kMagicEepr)
    {
        outSaveType = GbaSlot2SaveType::Eeprom;
        return formatDetectedSaveTypeLabel(
                wordIndex * sizeof(u32), outSaveType, outSaveTypeLabel, outSaveTypeLabelLength)
            ? SaveTypeDetectionMatch::Exact
            : SaveTypeDetectionMatch::Generic;
    }

    if (value == kMagicSram)
    {
        outSaveType = GbaSlot2SaveType::Sram32K;
        return formatDetectedSaveTypeLabel(
                wordIndex * sizeof(u32), outSaveType, outSaveTypeLabel, outSaveTypeLabelLength)
            ? SaveTypeDetectionMatch::Exact
            : SaveTypeDetectionMatch::Generic;
    }

    if (value == kMagicFlas)
    {
        bool isFlash128 = (wordIndex + 1 < kGbaSaveSearchWords)
            && GBA_ROM_BASE32[wordIndex + 1] == kMagicH1M_;
        outSaveType = isFlash128 ? GbaSlot2SaveType::Flash128K : GbaSlot2SaveType::Flash64K;
        return formatDetectedSaveTypeLabel(
                wordIndex * sizeof(u32), outSaveType, outSaveTypeLabel, outSaveTypeLabelLength)
            ? SaveTypeDetectionMatch::Exact
            : SaveTypeDetectionMatch::Generic;
    }

    return SaveTypeDetectionMatch::None;
}

static const char* getSaveTypeLabel(GbaSlot2SaveType saveType)
{
    switch (saveType)
    {
        case GbaSlot2SaveType::None: return "None";
        case GbaSlot2SaveType::Eeprom: return "EEPROM";
        case GbaSlot2SaveType::Sram32K: return "SRAM (256Kbit)";
        case GbaSlot2SaveType::Flash64K: return "FLASH (512Kbit)";
        case GbaSlot2SaveType::Flash128K: return "FLASH1M (1024Kbit)";
        case GbaSlot2SaveType::Unknown:
        default:
            return "Detecting...";
    }
}

}

void ResetGbaSlot2SaveTypeDetection(GbaSlot2SaveTypeDetectionState& state)
{
    state = GbaSlot2SaveTypeDetectionState();
}

bool AdvanceGbaSlot2SaveTypeDetection(
    GbaSlot2SaveTypeDetectionState& state,
    u32 maxWords,
    GbaSlot2SaveType& outSaveType,
    char outSaveTypeLabel[GBA_SLOT2_SAVE_TYPE_LABEL_LENGTH])
{
    if (state.nextWordIndex >= kGbaSaveSearchWords)
    {
        outSaveType = state.hasPendingMatch ? state.pendingSaveType : GbaSlot2SaveType::None;
        if (outSaveType == GbaSlot2SaveType::Eeprom)
            formatResolvedEepromSaveTypeLabel(nullptr, outSaveTypeLabel, GBA_SLOT2_SAVE_TYPE_LABEL_LENGTH);
        else
            clearSaveTypeLabel(outSaveTypeLabel);
        return true;
    }

    u32 endWordIndex = state.nextWordIndex + maxWords;
    if (endWordIndex > kGbaSaveSearchWords || endWordIndex < state.nextWordIndex)
    {
        endWordIndex = kGbaSaveSearchWords;
    }

    for (u32 i = state.nextWordIndex; i < endWordIndex; i++)
    {
        switch (TryDetectGbaSaveTypeAtWord(
            i, outSaveType, outSaveTypeLabel, GBA_SLOT2_SAVE_TYPE_LABEL_LENGTH))
        {
            case SaveTypeDetectionMatch::Exact:
                state.nextWordIndex = i + 1;
                return true;

            case SaveTypeDetectionMatch::Generic:
                if (!state.hasPendingMatch)
                {
                    state.hasPendingMatch = true;
                    state.pendingSaveType = outSaveType;
                }
                clearSaveTypeLabel(outSaveTypeLabel);
                break;

            case SaveTypeDetectionMatch::None:
            default:
                break;
        }
    }

    state.nextWordIndex = endWordIndex;
    if (state.nextWordIndex >= kGbaSaveSearchWords)
    {
        outSaveType = state.hasPendingMatch ? state.pendingSaveType : GbaSlot2SaveType::None;
        if (outSaveType == GbaSlot2SaveType::Eeprom)
            formatResolvedEepromSaveTypeLabel(nullptr, outSaveTypeLabel, GBA_SLOT2_SAVE_TYPE_LABEL_LENGTH);
        else
            clearSaveTypeLabel(outSaveTypeLabel);
        return true;
    }

    outSaveType = GbaSlot2SaveType::Unknown;
    return false;
}

const char* GetGbaSlot2SaveTypeLabel(GbaSlot2SaveType saveType)
{
    return getSaveTypeLabel(saveType);
}
