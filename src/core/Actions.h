#pragma once

#include <functional>
#include <string>
#include <string_view>

// The deeds the settings panel's action fields run (a field of kind "action": a button with no value, such as
// the followers' Retake portraits). A surface adds the deed for the section and key of its field; the Lodestar
// Settings page's `act|` message runs it. Game thread only, so there is no locking. No game headers: the unit
// tests build this on its own.
namespace Lodestar::Core::Actions
{
    // The deed for a_section's a_key; an add for a pair already added replaces its deed.
    void Add(std::string a_section, std::string a_key, std::function<void()> a_deed);

    // Runs the deed of a_section's a_key: false, and nothing run, for a pair nothing added.
    bool Run(std::string_view a_section, std::string_view a_key);
}
