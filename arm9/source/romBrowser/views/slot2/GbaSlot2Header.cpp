#include "common.h"
#include <cstring>
#include <nds/arm9/peripherals/slot2.h>
#include <nds/memory.h>
#include <nds/system.h>
#include "GbaSlot2Database.h"
#include "GbaSlot2Header.h"

#define GBA_ROM_BASE8 ((const vu8*)0x08000000)
#define GBA_ROM_BASE16 ((const vu16*)0x08000000)

namespace
{
    constexpr u32 kGbaLogoSize = 156;
    constexpr u32 kLogoDebugOffset = 0x98;
    constexpr u32 kLogoKeyOffset = 0x9A;
    constexpr u32 kSlot2PeripheralMaskWithoutExtraRam =
        SLOT2_PERIPHERAL_ANY & ~SLOT2_PERIPHERAL_EXTRAM;

    constexpr u8 sGbaNintendoLogo[kGbaLogoSize] =
    {
        0x24, 0xFF, 0xAE, 0x51, 0x69, 0x9A, 0xA2, 0x21,
        0x3D, 0x84, 0x82, 0x0A, 0x84, 0xE4, 0x09, 0xAD,
        0x11, 0x24, 0x8B, 0x98, 0xC0, 0x81, 0x7F, 0x21,
        0xA3, 0x52, 0xBE, 0x19, 0x93, 0x09, 0xCE, 0x20,
        0x10, 0x46, 0x4A, 0x4A, 0xF8, 0x27, 0x31, 0xEC,
        0x58, 0xC7, 0xE8, 0x33, 0x82, 0xE3, 0xCE, 0xBF,
        0x85, 0xF4, 0xDF, 0x94, 0xCE, 0x4B, 0x09, 0xC1,
        0x94, 0x56, 0x8A, 0xC0, 0x13, 0x72, 0xA7, 0xFC,
        0x9F, 0x84, 0x4D, 0x73, 0xA3, 0xCA, 0x9A, 0x61,
        0x58, 0x97, 0xA3, 0x27, 0xFC, 0x03, 0x98, 0x76,
        0x23, 0x1D, 0xC7, 0x61, 0x03, 0x04, 0xAE, 0x56,
        0xBF, 0x38, 0x84, 0x00, 0x40, 0xA7, 0x0E, 0xFD,
        0xFF, 0x52, 0xFE, 0x03, 0x6F, 0x95, 0x30, 0xF1,
        0x97, 0xFB, 0xC0, 0x85, 0x60, 0xD6, 0x80, 0x25,
        0xA9, 0x63, 0xBE, 0x03, 0x01, 0x4E, 0x38, 0xE2,
        0xF9, 0xA2, 0x34, 0xFF, 0xBB, 0x3E, 0x03, 0x44,
        0x78, 0x00, 0x90, 0xCB, 0x88, 0x11, 0x3A, 0x94,
        0x65, 0xC0, 0x7C, 0x63, 0x87, 0xF0, 0x3C, 0xAF,
        0xD6, 0x25, 0xE4, 0x8B, 0x38, 0x0A, 0xAC, 0x72,
        0x21, 0xD4, 0xF8, 0x07
    };

    static void copyHeaderTextField(char* dst, u32 dstSize, const char* src, u32 srcLength)
    {
        if (!dst || dstSize == 0)
            return;

        u32 count = srcLength;
        if (count >= dstSize)
            count = dstSize - 1;

        memcpy(dst, src, count);
        dst[count] = 0;
    }

    static void copyCStringToField(char* dst, u32 dstSize, const char* text)
    {
        if (!text)
            return;

        copyHeaderTextField(dst, dstSize, text, std::strlen(text));
    }

    static u8 computeHeaderComplement()
    {
        u8 chk = 0;
        for (int i = 0xA0; i <= 0xBC; i++)
            chk -= GBA_ROM_BASE8[i];
        return (u8)(chk - 0x19);
    }

    static bool isUnusedHeaderDataValid()
    {
        for (int i = 0; i < 7; i++)
        {
            if (GBA_ROM_BASE8[0xB5 + i] != 0)
                return false;
        }

        return true;
    }

    static u16 packAsciiU16(const char text[2])
    {
        return ((u16)(u8)text[0] << 8)
            | (u16)(u8)text[1];
    }

    static bool isBranchOpcode(u32 opcode)
    {
        return (opcode & 0x0E000000) == 0x0A000000;
    }

    static bool isEmptySlot2RomWindow()
    {
        const u16 firstValue = GBA_ROM_BASE16[0];

        bool sequentialPattern = true;
        bool allHighZ = true;
        for (u32 i = 0; i < 16; i++)
        {
            const u16 value = GBA_ROM_BASE16[i];

            if ((u16)(value - firstValue) != i)
                sequentialPattern = false;

            if (value != 0xFFFF)
                allHighZ = false;
        }

        return sequentialPattern || allHighZ;
    }

    static bool isNintendoLogoValid()
    {
        const vu8* logo = &GBA_ROM_BASE8[0x04];

        for (u32 i = 0; i < kGbaLogoSize; i++)
        {
            u8 actual = logo[i];
            u8 expected = sGbaNintendoLogo[i];

            if (i == kLogoDebugOffset)
            {
                if ((actual & ~0x84) != (expected & ~0x84))
                    return false;
                continue;
            }

            if (i == kLogoKeyOffset)
            {
                if ((actual & ~0x03) != (expected & ~0x03))
                    return false;
                continue;
            }

            if (actual != expected)
                return false;
        }

        return true;
    }

    static const char* findMakerNameByCode(const char makerCode[3])
    {
        if (!makerCode || makerCode[0] == 0 || makerCode[1] == 0)
            return nullptr;

        for (const auto& entry : sGbaMakerCodeNames)
        {
            if (entry.code[0] == makerCode[0] && entry.code[1] == makerCode[1] && entry.code[2] == 0)
                return entry.name;
        }

        return nullptr;
    }

    static bool tryDetectKnownSlot2Peripheral(GbaSlot2HeaderInfo& outInfo)
    {
        if (!peripheralSlot2Init(kSlot2PeripheralMaskWithoutExtraRam))
            return false;

        const bool detected = peripheralSlot2IsDetected();
        if (detected)
        {
            const char* peripheralName = peripheralSlot2GetName();
            if (peripheralName)
                copyCStringToField(outInfo.deviceName, sizeof(outInfo.deviceName), peripheralName);
        }

        peripheralSlot2Exit();
        return detected;
    }

}

void ReadGbaSlot2HeaderInfo(GbaSlot2HeaderInfo& outInfo)
{
    if (isDSiMode())
    {
        outInfo = GbaSlot2HeaderInfo();
        return;
    }

    sysSetCartOwner(BUS_OWNER_ARM9);
    peripheralSlot2DisableCache();

    outInfo = GbaSlot2HeaderInfo();
    const tGBAHeader& header = GBA_HEADER;
    outInfo.logoValid = isNintendoLogoValid();
    outInfo.entryPoint = header.entryPoint;
    outInfo.fixedValue = header.is96h;
    outInfo.unitCode = header.unitcode;
    outInfo.deviceCode = header.devicecode;
    outInfo.unusedDataValid = isUnusedHeaderDataValid();
    outInfo.version = header.version;
    outInfo.complement = header.complement;
    outInfo.computedComplement = computeHeaderComplement();

    copyHeaderTextField(outInfo.title, sizeof(outInfo.title), header.title, 12);
    copyHeaderTextField(outInfo.gameCode, sizeof(outInfo.gameCode), header.gamecode, 4);

    const char* makerCodeSrc = reinterpret_cast<const char*>(&header.makercode);
    copyHeaderTextField(outInfo.makerCode, sizeof(outInfo.makerCode), makerCodeSrc, 2);
    outInfo.makerCodeRaw = packAsciiU16(outInfo.makerCode);
    outInfo.checksum = ((u16)GBA_ROM_BASE8[0xBE] << 8) | (u16)GBA_ROM_BASE8[0xBF];

    outInfo.inserted = !isEmptySlot2RomWindow();
    outInfo.present = outInfo.inserted
        && outInfo.logoValid
        && outInfo.fixedValue == 0x96
        && isBranchOpcode(outInfo.entryPoint);
}

const char* GetGbaMakerName(const char makerCode[3])
{
    return findMakerNameByCode(makerCode);
}

bool TryDetectSlot2PeripheralInfo(GbaSlot2HeaderInfo& outInfo)
{
    if (isDSiMode())
    {
        outInfo = GbaSlot2HeaderInfo();
        return false;
    }

    sysSetCartOwner(BUS_OWNER_ARM9);
    peripheralSlot2DisableCache();

    outInfo.deviceName[0] = 0;

    const bool detected = tryDetectKnownSlot2Peripheral(outInfo);

    if (detected)
    {
        outInfo.inserted = true;
        outInfo.present = false;
    }

    return detected;
}
