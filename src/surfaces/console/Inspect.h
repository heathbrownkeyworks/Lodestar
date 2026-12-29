#pragma once

#include "core/Settings.h"

namespace Lodestar::Console::Inspect
{
    // Builds a full More Informative Console style JSON payload for a world reference.
    // Returns null JSON if a_ref is null.
    [[nodiscard]] Core::Json InspectRef(RE::TESObjectREFR* a_ref);

    // Builds an inspection payload for any arbitrary TESForm (drill-down view).
    // Delegates to InspectRef if a_form is a TESObjectREFR.
    [[nodiscard]] Core::Json InspectForm(RE::TESForm* a_form);

    // Lazy-loads attached Papyrus scripts (with live variables/properties) and matching Quest RefAliases.
    [[nodiscard]] Core::Json InspectScriptsAndAliases(RE::TESForm* a_form);

    // Builds the current world / cell / weather / time / audio environment summary.
    [[nodiscard]] Core::Json InspectWorld();
}
