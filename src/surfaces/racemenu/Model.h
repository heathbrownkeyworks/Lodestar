#pragma once

#include "core/Settings.h"

// The film's lists as the page's model (docs/contracts/racemenu.md, "The model"). Game thread.
namespace Lodestar::RaceMenu::Model
{
    // What the plugin keeps of each control and layer it sent, to find the film's entry again for the page's
    // edits.
    struct Control
    {
        std::uint32_t entry = 0;  // its place in the film's item list
        std::string   callback;   // the engine or mod callback the film calls with [value, sliderID]
        double        sliderId = 0;
        std::string   kind;       // as the page has it
        bool          skeePart = false;  // a head part slider of skee's: its value is the part's place + 1, 0 the race's own
    };

    struct Layer
    {
        std::uint32_t entry = 0;
        int           type = 0;      // the film's entry type: 3 war paint, 4 body, 5 hand, 6 feet, 7 face
        int           listType = 0;  // its catalog: 0 war paint, 1 body, 2 hand, 3 feet, 4 face
        double        tintType = 0;
        double        tintIndex = 0;
    };

    struct Index
    {
        std::map<std::string, Control> controls;  // by the page's id
        std::map<std::string, Layer>   layers;
    };

    // The model as the film holds it now, and the index of what it holds. a_stage is the page's stage as the
    // plugin keeps it; a_pending whether mod sliders are still expected.
    [[nodiscard]] Core::Json Read(Index& a_index, const Core::Json& a_stage, bool a_pending);

    // A summary of the film's lists that changes whenever their shape does (an entry added, removed or renamed,
    // a race or sex change): when it differs from the last, the page is sent the model anew.
    [[nodiscard]] std::uint64_t Shape();

    // The catalog of a paint area ('warpaint', 'body', 'hand', 'feet', 'face'): [{name, texture}].
    [[nodiscard]] Core::Json Catalog(std::string_view a_area);

    // A head part control's parts: [{name, editorId, plugin}], in the slider's order: the value is the place in
    // the list. A head part slider of skee's starts with the race's own part, its value 0.
    [[nodiscard]] Core::Json Parts(const Control& a_control);

    // The area of a catalog number and back.
    [[nodiscard]] const char* AreaOf(int a_listType);
    [[nodiscard]] int         ListTypeOf(std::string_view a_area);
}
