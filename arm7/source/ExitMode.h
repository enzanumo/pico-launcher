#pragma once

/// @brief Enum representing the exit mode of launcher.
enum class ExitMode
{
    /// @brief Reset the system (DSi mode only).
    Reset,
    /// @brief Power off the system.
    PowerOff,
    /// @brief Launch an application through pico loader.
    PicoLoader,
    /// @brief Boot the inserted Slot-2 cartridge in GBA mode.
    Slot2GbaCartridge,
};
