#pragma once

#include "core/Settings.h"

// RaceMenu's movie ("the film": racesex_menu.swf, which RaceMenu puts in place of the game's) as Lodestar reads
// and drives it from behind (docs/contracts/racemenu.md, "Where the plugin gets it"). Game thread only: the film
// is the open RaceSex Menu's movie, and every call here goes into it.
namespace Lodestar::RaceMenu::Film
{
    // Where the film keeps its panels.
    inline constexpr const char* kBase = "_root.RaceSexMenuBaseInstance";
    inline constexpr const char* kPanels = "_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance";
    inline constexpr const char* kCharGen = "_global.skse.plugins.CharGen";

    // The open RaceSex Menu and its movie, or null.
    [[nodiscard]] RE::GPtr<RE::IMenu> Menu();
    [[nodiscard]] RE::GFxMovieView*   Movie();

    // Is a_movie RaceMenu's film (and not the game's own movie)?
    [[nodiscard]] bool IsFilm(RE::GFxMovieView& a_movie);

    // A value at a path of the film, or undefined.
    [[nodiscard]] RE::GFxValue Get(const char* a_path);
    [[nodiscard]] RE::GFxValue Get(const std::string& a_path);

    // The elements of an array, of a member array of an object, as values.
    [[nodiscard]] std::vector<RE::GFxValue> Elements(const RE::GFxValue& a_array);

    // An object's member, or undefined.
    [[nodiscard]] RE::GFxValue Member(const RE::GFxValue& a_object, const char* a_name);
    [[nodiscard]] double       Number(const RE::GFxValue& a_object, const char* a_name, double a_else = 0.0);
    [[nodiscard]] std::string  Text(const RE::GFxValue& a_object, const char* a_name);
    [[nodiscard]] bool         Flag(const RE::GFxValue& a_object, const char* a_name, bool a_else = false);

    // Calls a function an object has (an entry's hasColor()). Undefined when it has none.
    RE::GFxValue Call(RE::GFxValue& a_object, const char* a_function, std::span<const RE::GFxValue> a_arguments = {});

    // Calls one of skee's Scaleform functions, _global.skse.plugins.CharGen[a_function]. Undefined when skee has
    // none by that name (or the film is not open).
    RE::GFxValue CharGen(const char* a_function, std::span<const RE::GFxValue> a_arguments = {});

    // Calls one of the engine's callbacks as the film's GameDelegate.call does (ChangeRace, ZoomPC,
    // ConfirmDone, a slider's callback). False when the menu is not open.
    bool Delegate(const char* a_callback, std::span<const RE::GFxValue> a_arguments = {});

    // Sends a mod event as the film's skse.SendModEvent does.
    void ModEvent(const char* a_name, const std::string& a_text = {}, float a_number = 0.0f);

    // A '$' key in the game's translations, or the text without its '$' when there is none. Other text as it is.
    [[nodiscard]] std::string Translated(const std::string& a_text);

    // A colour the film keeps as a number (0xAARRGGBB) as '#AARRGGBB', and back.
    [[nodiscard]] std::string  Argb(double a_color);
    [[nodiscard]] std::uint32_t Argb(std::string_view a_text, std::uint32_t a_else = 0xFF808080);

    // Runs a_task on the thread the film runs on (SKSE's UI task queue), as every film and CharGen call must.
    void OnUI(std::function<void()> a_task);

    // The '|'-separated parts of a page message. The last part is taken whole when a_most is reached, so free
    // text (a name, a file) may hold '|'.
    [[nodiscard]] std::vector<std::string_view> Split(std::string_view a_message, std::size_t a_most = 64);

    // A number of a message part, or a_else.
    [[nodiscard]] double Number(std::string_view a_text, double a_else = 0.0);
}

namespace Lodestar::RaceMenu
{
    // An update for the page (MenuShell::Update): { "<member>": ... }. Dropped when the page is not up.
    using Send = std::function<void(const Core::Json&)>;
}
