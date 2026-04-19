#pragma once
#include "common.h"
#include "core/String.h"

/// @brief In-memory representation of state.bin (/_pico/extras/state.bin).
/// Holds runtime state that persists across sessions but is NOT stored in settings.json:
struct AppStateBin
{
    /// Name of the theme that was loaded at last startup (e.g. "material").
    String<char, 64> appliedThemeName;

    /// Primary color of the applied theme (from theme.json at load time).
    u8 primaryColorR = 0xFF;
    u8 primaryColorG = 0xFF;
    u8 primaryColorB = 0xFF;

    /// Dark-theme flag of the applied theme (from theme.json at load time).
    u8 darkTheme = 0;

    /// Currently selected layout slot (1-based).
    u32 layoutSlot = 1;

    /// File logging toggle for launcher debug messages.
    u8 debugLogFileEnabled = 0;

    /// Backlight brightness level (0=Low, 1=Medium, 2=High, 3=Max). 0xFF = not set.
    u8 backlightLevel = 0xFF;
};
