#include "surfaces/hud/Aim.h"

#include "core/Hud.h"
#include "core/HudMovie.h"

namespace Lodestar::HudAim
{
    namespace
    {
        // Where Core's tap keeps the movie's own functions while it stands in for them (core/HudMovie.h).
        constexpr const char* kOwnTarget = "LodestarSetCrosshairTarget";
        constexpr const char* kOwnDoor = "LodestarSetLoadDoorInfo";

        // The game's crosshair clips, which the crosshair part veils (surfaces/hud/Crosshair.cpp).
        constexpr const char* kCrosshairAlphas[] = { "_root.HUDMovieBaseInstance.CrosshairInstance._alpha",
            "_root.HUDMovieBaseInstance.CrosshairAlert._alpha" };

        // Which parts are on. Written on the game thread, read wherever the game calls its movie.
        std::atomic_bool g_crosshair{ false };
        std::atomic_bool g_prompt{ false };

        std::mutex                 g_lock;  // g_told and g_logged
        Told                       g_told;
        std::string                g_logged;  // the last call written to the log
        std::atomic<std::uint64_t> g_serial{ 0 };

        // The reference the HUD message being handled on this thread is about, for the movie call the game
        // makes while it handles that message.
        thread_local RE::ObjectRefHandle t_reference;

        // The movie's own SetLoadDoorInfo is being run from OnDoor on this thread: what it passes on to
        // SetCrosshairTarget is not news.
        thread_local bool t_door = false;

        bool Flag(const RE::GFxFunctionHandler::Params& a_call, std::uint32_t a_at)
        {
            return a_at < a_call.argCount && a_call.args[a_at].IsBool() && a_call.args[a_at].GetBool();
        }

        std::string Text(const RE::GFxFunctionHandler::Params& a_call, std::uint32_t a_at)
        {
            const char* text = a_at < a_call.argCount && a_call.args[a_at].IsString() ? a_call.args[a_at].GetString() : nullptr;
            return text ? text : "";
        }

        std::optional<double> Number(const RE::GFxFunctionHandler::Params& a_call, std::uint32_t a_at)
        {
            if (a_at < a_call.argCount && a_call.args[a_at].IsNumber()) {
                return a_call.args[a_at].GetNumber();
            }
            return std::nullopt;
        }

        // Every argument of a call as the game passed it, for the log.
        std::string Written(const RE::GFxFunctionHandler::Params& a_call)
        {
            std::string line;
            for (std::uint32_t i = 0; i < a_call.argCount; ++i) {
                const RE::GFxValue& value = a_call.args[i];
                line += i ? ", " : "";
                if (value.IsBool()) {
                    line += value.GetBool() ? "true" : "false";
                } else if (value.IsNumber()) {
                    line += std::format("{}", value.GetNumber());
                } else if (value.IsString()) {
                    const char* text = value.GetString();
                    line += std::format("\"{}\"", text ? text : "");
                } else {
                    line += value.IsUndefined() ? "undefined" : value.IsNull() ? "null" : "an object";
                }
            }
            return line;
        }

        // Keeps what the game told its movie, and writes the call to the log when it is not the last one
        // over again. How the game words and marks up its rollover text has not been seen: these lines are
        // where it is first read.
        void Keep(const Told& a_told, const char* a_function, const RE::GFxFunctionHandler::Params& a_call)
        {
            const bool  logDebug = spdlog::should_log(spdlog::level::debug);
            std::string line;
            if (logDebug) {
                line = std::format("{}({}) about reference {:08X}", a_function, Written(a_call), t_reference.native_handle());
            }
            std::scoped_lock lock(g_lock);
            if (!(a_told == g_told)) {
                g_told = a_told;
                ++g_serial;
            }
            if (logDebug && line != g_logged) {
                SKSE::log::debug("[hud] {}", line);
                g_logged = std::move(line);
            }
        }

        Told Now()
        {
            std::scoped_lock lock(g_lock);
            return g_told;
        }

        // SetCrosshairTarget(abActivate, aName, abShowButton, abTextOnly, abFavorMode, abShowCrosshair,
        // aWeight, aCost, aFieldValue, aFieldText).
        bool OnTarget(const RE::GFxFunctionHandler::Params& a_call)
        {
            const bool activate = Flag(a_call, 0);
            const bool nameOnly = Flag(a_call, 3);
            if (!t_door) {
                Told told = Now();
                if (!nameOnly) {
                    told.activate = activate;  // a text alone leaves the crosshair's frame as it is
                }
                // The movie hides the crosshair only when it is handed exactly false.
                told.showCrosshair = !(a_call.argCount > 5 && a_call.args[5].IsBool() && !a_call.args[5].GetBool());
                told.words = activate || nameOnly ? Text(a_call, 1) : std::string{};
                told.text = !told.words.empty();
                told.nameOnly = nameOnly;
                told.button = Flag(a_call, 2);
                told.weight = Number(a_call, 6);
                told.cost = Number(a_call, 7);
                told.fieldValue = Number(a_call, 8);
                told.fieldLabel = Text(a_call, 9);
                told.reference = t_reference;
                Keep(told, "SetCrosshairTarget", a_call);
            }
            if (!a_call.thisPtr) {
                return false;
            }

            // The movie's own function runs in every case: it is what draws the game's crosshair. For the
            // prompt part it is handed no text, no key and no numbers, so it draws no rollover.
            bool ran = false;
            if (g_prompt) {
                std::vector<RE::GFxValue> bare(a_call.args, a_call.args + std::min<std::uint32_t>(a_call.argCount, 6));
                if (bare.size() > 1) {
                    bare[1] = RE::GFxValue{ "" };
                }
                if (bare.size() > 2) {
                    bare[2] = RE::GFxValue{ false };
                }
                ran = a_call.thisPtr->Invoke(kOwnTarget, a_call.retVal, bare.data(), bare.size());
            } else {
                ran = a_call.thisPtr->Invoke(kOwnTarget, a_call.retVal, a_call.args, a_call.argCount);
            }
            if (!ran) {
                return false;  // Core's tap runs it as it came, and says so if it cannot either
            }

            // Whether the movie's function sets the crosshair's _alpha is not known. If it does, the veil
            // would be off until the next HUD message, so it is laid again here.
            if (g_crosshair && a_call.movie) {
                for (const char* alpha : kCrosshairAlphas) {
                    a_call.movie->SetVariable(alpha, RE::GFxValue{ 0.0 });
                }
            }
            return true;
        }

        // SetLoadDoorInfo(abShow, aDoorName): where a door leads, which the movie shows as a rollover text
        // with no deed. It is believed to do so through its SetCrosshairTarget, which would bring the text
        // to OnTarget as well; this does not rely on it.
        bool OnDoor(const RE::GFxFunctionHandler::Params& a_call)
        {
            const bool show = Flag(a_call, 0);
            Told       told = Now();
            told.words = show ? Text(a_call, 1) : std::string{};
            told.text = !told.words.empty();
            told.nameOnly = true;
            told.button = false;
            told.weight.reset();
            told.cost.reset();
            told.fieldValue.reset();
            told.fieldLabel.clear();
            told.reference = t_reference;
            Keep(told, "SetLoadDoorInfo", a_call);

            if (!g_prompt || !a_call.thisPtr) {
                return false;
            }
            // For the prompt part the movie's own runs with no name, whichever way it shows one.
            const RE::GFxValue bare[]{ RE::GFxValue{ show }, RE::GFxValue{ "" } };
            t_door = true;
            const bool ran = a_call.thisPtr->Invoke(kOwnDoor, a_call.retVal, bare, std::size(bare));
            t_door = false;
            return ran;
        }

        // SetCrosshairEnabled(abFlag): the game's own switch for the crosshair. The movie keeps it too.
        bool OnEnabled(const RE::GFxFunctionHandler::Params& a_call)
        {
            Told told = Now();
            told.enabled = !(a_call.argCount > 0 && a_call.args[0].IsBool() && !a_call.args[0].GetBool());
            Keep(told, "SetCrosshairEnabled", a_call);
            return false;
        }

        Core::MovieTap g_tap{ "hud",
            { { "SetCrosshairTarget", OnTarget }, { "SetLoadDoorInfo", OnDoor }, { "SetCrosshairEnabled", OnEnabled } } };

        // Notes which reference a crosshair message is about, just before the game hands the message to its
        // HUD menu, which then calls the movie.
        class ReferenceEar final : public Core::Hud::Tap
        {
        public:
            bool OnHudMessage(RE::HUDMenu&, RE::UIMessage& a_message) override
            {
                using Type = RE::HUD_MESSAGE_TYPE;
                const auto* data = Core::Hud::AsHudData(a_message);
                const auto  type = data ? data->type.get() : Type::kNone;
                const bool  aimed = type == Type::kSetCrosshairTarget || type == Type::kSetCrosshairTargetTextOnly ||
                                    type == Type::kSetLoadDoorInfo;
                t_reference = aimed ? data->crosshairRef : RE::ObjectRefHandle{};
                return false;
            }
        };

        ReferenceEar g_ear;
    }

    bool Use(User a_user)
    {
        if (!g_crosshair && !g_prompt) {
            if (!g_tap.Install()) {
                return false;
            }
            if (!Core::Hud::Use(g_ear)) {
                g_tap.Remove();
                return false;
            }
            // What the game said while nobody listened is not known: start from nothing.
            std::scoped_lock lock(g_lock);
            g_told = {};
            ++g_serial;
        }
        (a_user == User::kCrosshair ? g_crosshair : g_prompt) = true;
        return true;
    }

    void Unuse(User a_user)
    {
        const bool was = g_crosshair || g_prompt;
        (a_user == User::kCrosshair ? g_crosshair : g_prompt) = false;
        if (was && !g_crosshair && !g_prompt) {
            g_tap.Remove();
            Core::Hud::Unuse(g_ear);
        }
    }

    std::uint64_t Serial()
    {
        return g_serial;
    }

    Told Read()
    {
        return Now();
    }

    void Reset()
    {
        std::scoped_lock lock(g_lock);
        g_told = {};
        ++g_serial;
    }
}
