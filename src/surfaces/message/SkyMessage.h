#pragma once

#include <cstdint>

namespace Lodestar::Message::SkyMessage
{
    // Binds SkyrimScripting Papyrus MessageBox's native functions on script "SkyMessage" unless
    // the real upstream SkyrimScripting.MessageBox.dll is loaded.
    bool RegisterNatives(RE::BSScript::IVirtualMachine* a_vm);

    // Clears pending message boxes on kPreLoadGame / kNewGame while keeping IDs monotonic.
    void OnGameMessage(std::uint32_t a_type);

    // True when a non-Lodestar SkyrimScripting.MessageBox.dll is loaded in the process.
    [[nodiscard]] bool RealDllLoaded();
}
