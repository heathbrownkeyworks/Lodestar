#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

// Pure rules for Survival Mode / Survival Control Panel sleep-to-level-up gating and locating
// the exact StatsMenu::ProcessMessage call site hooked by Survival Control Panel.
// No game or host headers so unit tests exercise it directly.
namespace Lodestar::Effects::SurvivalLevel
{
    [[nodiscard]] constexpr bool CanLevelUpNow(bool a_hasXp, bool a_sleepRequired, bool a_sleeping) noexcept
    {
        return a_hasXp && (!a_sleepRequired || a_sleeping);
    }

    [[nodiscard]] constexpr bool NeedsSleepToLevelUp(bool a_hasXp, bool a_sleepRequired, bool a_sleeping) noexcept
    {
        return a_hasXp && a_sleepRequired && !a_sleeping;
    }

    // Scans StatsMenu::ProcessMessage machine code for the Sleep-to-Level-Up check right after
    // PlayerSkills::CanLevelUp():
    //   test al, al; je rel8              (84 C0 74 ??)
    //   call rel32 (or 5-byte patch)      (E8 ?? ?? ?? ??  -- hooked by Survival Control Panel)
    //   test al, al; je rel8              (84 C0 74 ??)
    //   mov rax, [PlayerCharacter]        (48 8B 05 ?? ?? ?? ??)
    //   test byte ptr [rax+disp32], 4     (F6 80 ?? ?? 00 00 04)
    // Returns the byte offset of the 5-byte call/patch site, or nullopt if not found.
    [[nodiscard]] inline std::optional<std::size_t> FindStatsMenuSleepCheckOffset(
        std::span<const std::uint8_t> a_code) noexcept
    {
        constexpr std::size_t kPatternLen = 27;
        if (a_code.size() < kPatternLen) {
            return std::nullopt;
        }
        for (std::size_t i = 0; i + kPatternLen <= a_code.size(); ++i) {
            if (a_code[i] != 0x84 || a_code[i + 1] != 0xC0 || a_code[i + 2] != 0x74) {
                continue;
            }
            const std::uint8_t op = a_code[i + 4];
            if (op != 0xE8 && op != 0x30 && op != 0x31 && op != 0x32 && op != 0xB0 && op != 0x90) {
                continue;
            }
            if (a_code[i + 9] != 0x84 || a_code[i + 10] != 0xC0 || a_code[i + 11] != 0x74) {
                continue;
            }
            if (a_code[i + 13] != 0x48 || a_code[i + 14] != 0x8B || a_code[i + 15] != 0x05) {
                continue;
            }
            if (a_code[i + 20] != 0xF6 || a_code[i + 21] != 0x80 ||
                a_code[i + 24] != 0x00 || a_code[i + 25] != 0x00 || a_code[i + 26] != 0x04) {
                continue;
            }
            return i + 4;
        }
        return std::nullopt;
    }

    // Interprets the 5-byte call/patch site found by FindStatsMenuSleepCheckOffset.
    // Returns true/false when inline-patched (xor al,al / xor eax,eax / mov al,0/1),
    // or nullopt when it is a live `call rel32` that the caller should invoke.
    [[nodiscard]] constexpr std::optional<bool> DecodeStaticPatch(std::uint8_t a_b0, std::uint8_t a_b1) noexcept
    {
        if ((a_b0 == 0x30 || a_b0 == 0x32 || a_b0 == 0x31) && a_b1 == 0xC0) {
            return false;
        }
        if (a_b0 == 0xB0) {
            return a_b1 != 0;
        }
        return std::nullopt;
    }
}
