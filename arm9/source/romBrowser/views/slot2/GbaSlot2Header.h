#pragma once
#include "common.h"

struct GbaSlot2HeaderInfo
{
    bool present = false;
    bool logoValid = false;
    bool unusedDataValid = false;
    char title[13] = { 0 };
    char gameCode[5] = { 0 };
    char makerCode[3] = { 0 };
    u16 makerCodeRaw = 0;
    u32 entryPoint = 0;
    u8 fixedValue = 0;
    u8 unitCode = 0;
    u8 deviceCode = 0;
    u8 version = 0;
    u8 complement = 0;
    u8 computedComplement = 0;
    u16 checksum = 0;
};

void ReadGbaSlot2HeaderInfo(GbaSlot2HeaderInfo& outInfo);
const char* GetGbaMakerName(const char makerCode[3]);
