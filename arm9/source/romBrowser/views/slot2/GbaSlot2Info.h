#pragma once
#include "common.h"
#include "GbaSlot2Header.h"

constexpr int GBA_SLOT2_SAVE_TYPE_LABEL_LENGTH = 32;

enum class GbaSlot2SaveType : u8
{
    Unknown,
    None,
    Eeprom,
    Sram32K,
    Flash64K,
    Flash128K
};

struct GbaSlot2SaveTypeDetectionState
{
    u32 nextWordIndex = 0;
    bool hasPendingMatch = false;
    GbaSlot2SaveType pendingSaveType = GbaSlot2SaveType::Unknown;
};

struct GbaSlot2CartridgeInfo
{
    GbaSlot2HeaderInfo header;
    GbaSlot2SaveType saveType = GbaSlot2SaveType::Unknown;
    char saveTypeLabel[GBA_SLOT2_SAVE_TYPE_LABEL_LENGTH] = { 0 };
};

void ResetGbaSlot2SaveTypeDetection(GbaSlot2SaveTypeDetectionState& state);
bool AdvanceGbaSlot2SaveTypeDetection(
    GbaSlot2SaveTypeDetectionState& state,
    u32 maxWords,
    GbaSlot2SaveType& outSaveType,
    char outSaveTypeLabel[GBA_SLOT2_SAVE_TYPE_LABEL_LENGTH]);
const char* GetGbaSlot2SaveTypeLabel(GbaSlot2SaveType saveType);
