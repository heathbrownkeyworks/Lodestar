#pragma once

#include "core/Settings.h"
#include "core/Surfaces.h"

#include <memory>

namespace Lodestar::Book
{
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface(Core::SettingsStore& a_settings);

    // Opens a book in read-only mode (no world target reference, so it cannot be taken/stolen).
    // Returns false for null or spell-tome books. Game thread.
    bool OpenReadOnly(RE::TESObjectBOOK* a_book, const RE::ExtraDataList* a_extra = nullptr);
}
