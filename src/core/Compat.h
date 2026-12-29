#pragma once

#include <vector>

#include "core/CompatRules.h"

namespace Lodestar::Core::Compat
{
    // Inspects active plugins, DLLs, and archives once at kDataLoaded, logs any conflicts, and caches
    // the warnings for the Main Menu UI.
    void Check();

    [[nodiscard]] std::vector<Warning> Warnings();
    [[nodiscard]] Json                 WarningsJson();
}
