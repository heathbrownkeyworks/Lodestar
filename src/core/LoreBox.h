#pragma once

#include <memory>
#include <string>

#include "core/Surfaces.h"

namespace RE
{
    class ExtraDataList;
    class TESForm;
}

// Native LoreBox tooltip engine: reads $LoreBox_* entries directly from Data\Interface\Translations\*_<lang>.txt
// and resolves LoreBox_* keywords (from KID or plugins) on items, enchantments, potions, scrolls, spells, and
// shouts — with zero dependency on lorebox_inject.swf or Untarnished UI reskins.
namespace Lodestar::LoreBox
{
    std::unique_ptr<Core::Surface> MakeSurface();

    // Whether the LoreBox surface is enabled in Lodestar Settings.
    [[nodiscard]] bool Enabled();

    // Whether lore excerpts should also appear on 3D world crosshair prompts.
    [[nodiscard]] bool ShowOnWorldPrompt();

    // Resolves lore text for any item, spell, shout, enchantment, or magic effect (or empty if none / disabled).
    [[nodiscard]] std::string ForForm(const RE::TESForm* a_form, const RE::ExtraDataList* a_extra = nullptr);
}
