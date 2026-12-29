#pragma once

#include "core/Settings.h"
#include "surfaces/widgets/Places.h"

// What the widget host (Widgets.cpp) and the arrange view with Lodestar's parts (Arrange.cpp) share. Not for other
// surfaces.
namespace Lodestar::Widgets::Detail
{
    using Places = PlaceMap;

    // The surface is on: skins are drawn by the page and places are kept. Any thread.
    [[nodiscard]] bool On();

    // The screen's width in units. Any thread.
    [[nodiscard]] double Width();

    // The widgets' places in Lodestar.json now. Any thread.
    [[nodiscard]] Places Saved();

    // The widgets' shipped default places (the section "widgets", "places", by default).
    [[nodiscard]] Core::Json DefaultPlaces();

    // The places of Lodestar's own parts in Lodestar.json now (the section "arrange"), by part name. Any thread.
    [[nodiscard]] Places SavedParts();

    // The arrange view's state (docs/contracts/widgets.md, "show"): { screen, zones, widgets, preview }, with
    // a_places in place of the widgets' saved places and a_parts in place of the parts'. The widgets are left out
    // while the widgets surface is off. Any thread.
    [[nodiscard]] Core::Json ArrangeState(const Places& a_places, const Places& a_parts);

    // The size of the widget a_key names, in units: the meter's for a skinned one, its movie's bounds for the
    // others. Nullopt for a widget that is not registered and loaded now. Any thread.
    [[nodiscard]] std::optional<Size> SizeOf(std::string_view a_key);

    // Writes a_places to Lodestar.json and applies them, while the widgets surface is on. Game thread.
    void Save(const Places& a_places);

    // Measures every loaded Flash widget's bounds in the HUD movie, then calls a_then, both in an SKSE UI task.
    void Measure(void (*a_then)());
}
