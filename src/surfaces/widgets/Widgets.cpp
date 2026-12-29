#include "surfaces/widgets/Widgets.h"

#include "core/Frame.h"
#include "core/Host.h"
#include "core/Hud.h"
#include "core/HudView.h"
#include "core/SettingsFile.h"
#include "core/Stillness.h"
#include "surfaces/hud/Followers.h"
#include "surfaces/widgets/Ids.h"
#include "surfaces/widgets/Internal.h"
#include "surfaces/widgets/Skins.h"

#include <array>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <format>
#include <mutex>
#include <optional>
#include <string>
#include <variant>
#include <vector>

// Every touch of the HUD movie happens in an SKSE UI task, where the game's own UI.Invoke calls from Papyrus run
// (the mods' widget scripts call their movies that way). The movie calls back (a loaded movie, a failed load, a
// HUD mode change, a mod's call on a skinned widget) on the same thread.
namespace Lodestar::Widgets
{
    namespace
    {
        constexpr auto kClass = "SKI_WidgetBase";
        constexpr auto kContainer = "_root.WidgetContainer";
        constexpr auto kLoader = "_lodestarLoader";  // the MovieClipLoader, kept on the container
        constexpr auto kExported = "exported/";      // SkyUI's loader's root when it is installed as SkyUI ships it

        // A skinned widget's movie: the mark that its functions are Lodestar's, and where the movie's own are
        // kept meanwhile (the name with this before it).
        constexpr auto kSkinned = "LodestarSkin";
        constexpr auto kKept = "Lodestar_";

        // The box a meter is drawn in, in units (docs/contracts/widgets.md).
        // 304 wide: from the vitals' left edge (56) a meter ends short of the subtitles' room (370), so the column
        // can sit right on the vitals.
        constexpr double kMeterWidth = 304.0;
        constexpr double kMeterHeight = 64.0;

        // The box the arrange view is given for a Flash widget whose movie draws nothing yet.
        constexpr Box kNoBounds{ 0.0, 0.0, 240.0, 64.0 };

        enum class State
        {
            kWaiting,  // to be loaded at the next pump
            kLoading,
            kLoaded,
            kFailed
        };

        struct Widget
        {
            std::string  client;  // its script as Papyrus names it: "[Script <Quest (05001234)>]"
            std::string  script;  // its script's name, to call OnWidgetLoad on
            std::string  source;  // its movie, below widgets/
            RE::VMHandle handle = 0;
            State        state = State::kWaiting;
            bool         plain = false;  // loading from widgets/, after exported/widgets/ had no such movie
            std::uint64_t order = 0;     // when it registered: the widget column's order

            // Its skin, while its movie is loaded.
            int                      skin = -1;         // in g_skins; -1 for none
            bool                     standIns = false;  // the skin's functions are Lodestar's in the loaded movie
            bool                     clear = false;     // its holder is clear: the page draws it
            Meter                    meter;
            std::vector<std::string> modes;
            double                   alpha = 1.0;  // 0 to 1
            std::optional<Fade>      fade;

            // Its place.
            std::optional<Box>         bounds;          // its movie's box on the screen, as last measured
            bool                       moved = false;   // its holder stands at a place the player gave it
            double                     originX = 0.0;   // where the holder stood before
            double                     originY = 0.0;
            std::optional<std::string> hAnchor;         // the mod's last anchors and position, sent again
            std::optional<std::string> vAnchor;         // when a place is taken away
            std::optional<double>      positionX;
            std::optional<double>      positionY;
            bool                       placedAfterLoad = false;  // re-measured after its first setModes following load

            [[nodiscard]] std::string BaseKey() const { return script + "|" + source; }
        };

        std::mutex                                     g_lock;
        Ids                                            g_ids;
        std::array<std::optional<Widget>, Ids::kCount> g_widgets;
        const RE::GFxMovieView*                        g_movie = nullptr;  // the HUD movie they are in; compared only
        std::uint64_t                                  g_order = 0;
        std::atomic<std::uint64_t>                     g_generation{ 0 };  // incremented on each Clear()
        std::string                                    g_mode;  // the HUD's mode, as the holders are told it
        Detail::Places                                 g_places;  // the saved places, while the surface is on

        // Computes a widget's placement key under g_lock: "<script>|<source>" when unique, or disambiguated by
        // its quest tag when multiple widgets share the same script and movie (e.g. OStim's three OSexBar quests).
        std::string KeyOfLocked(const Widget& a_widget)
        {
            int count = 0;
            for (const auto& other : g_widgets) {
                if (other && other->script == a_widget.script && other->source == a_widget.source) {
                    if (++count > 1) {
                        break;
                    }
                }
            }
            return WidgetKeyOf(a_widget.script, a_widget.source, a_widget.client, count > 1);
        }

        std::vector<Skin>    g_skins;  // read once, at kDataLoaded; not changed after
        std::atomic_bool     g_on{ false };
        std::atomic_bool     g_dirty{ false };  // the page's list is to be sent again
        Core::SettingsStore* g_settings = nullptr;

        double Now()
        {
            using namespace std::chrono;
            return duration<double>(steady_clock::now().time_since_epoch()).count();
        }

        // The screen's width in units: 1080 x width / height.
        double ScreenWidth()
        {
            std::int32_t wide = 0;
            std::int32_t tall = 0;
            if (const auto* api = Core::Host::Api()) {
                api->GetDisplaySize(&wide, &tall);
            }
            if (wide <= 0 || tall <= 0) {
                if (const auto* state = RE::BSGraphics::State::GetSingleton()) {
                    wide = static_cast<std::int32_t>(state->screenWidth);
                    tall = static_cast<std::int32_t>(state->screenHeight);
                }
            }
            return wide > 0 && tall > 0 ? kScreenHeight * wide / tall : kScreenHeight * 16.0 / 9.0;
        }

        // ---- Skins ----------------------------------------------------------------------------------------------

        std::filesystem::path SkinFolder()
        {
            wchar_t exe[1024]{};
            REX::W32::GetModuleFileNameW(nullptr, exe, static_cast<std::uint32_t>(std::size(exe)));
            return std::filesystem::path(exe).parent_path() / L"Data" / L"SKSE" / L"Plugins" / L"Lodestar" / L"Widgets";
        }

        void ReadSkins()
        {
            static std::once_flag read;
            std::call_once(read, [] {
                const auto      folder = SkinFolder();
                std::error_code ec;
                if (!std::filesystem::is_directory(folder, ec)) {
                    SKSE::log::info("[widgets] no skins: {} is not there", folder.string());
                    return;
                }
                std::vector<std::filesystem::path> files;
                for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
                    std::error_code fileEc;
                    if (entry.is_regular_file(fileEc) && !fileEc && entry.path().extension() == L".json") {
                        files.push_back(entry.path());
                    }
                }
                std::ranges::sort(files);
                for (const auto& path : files) {
                    std::ifstream file(path, std::ios::binary);
                    const std::string text{ std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
                    std::string              problem;
                    std::vector<std::string> notes;
                    auto                     skin = ParseSkin(text, problem, &notes);
                    const auto               name = path.filename().string();
                    for (const auto& note : notes) {
                        SKSE::log::warn("[widgets] skin {}: {}", name, note);
                    }
                    if (!skin) {
                        SKSE::log::warn("[widgets] skin {} is not used: {}", name, problem);
                        continue;
                    }
                    const auto key = MovieKey(skin->movie);
                    if (std::ranges::any_of(g_skins, [&](const Skin& a_skin) { return MovieKey(a_skin.movie) == key; })) {
                        SKSE::log::warn("[widgets] skin {} is not used: another skin is for {} already", name, skin->movie);
                        continue;
                    }
                    SKSE::log::info("[widgets] skin {}: {} as a {} named \"{}\", {} function(s)", name, skin->movie, skin->kind, skin->name,
                        skin->calls.size());
                    g_skins.push_back(std::move(*skin));
                }
            });
        }

        int SkinFor(const std::string& a_source)
        {
            const auto key = MovieKey(a_source);
            for (std::size_t i = 0; i < g_skins.size(); ++i) {
                if (MovieKey(g_skins[i].movie) == key) {
                    return static_cast<int>(i);
                }
            }
            return -1;
        }

        // ---- Talking to the game ------------------------------------------------------------------------------

        void SendModEvent(const char* a_name, const std::string& a_text, float a_number)
        {
            SKSE::ModCallbackEvent event{ a_name, a_text.c_str(), a_number, nullptr };
            if (auto* source = SKSE::GetModCallbackEventSource()) {
                source->SendEvent(&event);
            }
        }

        // "[_JSW_SUB_WidgetCycle <_JSW_SUB_WidgetQuest (0D0012C4)>]" -> "_JSW_SUB_WidgetCycle"
        std::string ScriptOf(const std::string& a_client)
        {
            if (a_client.size() < 2 || a_client.front() != '[') {
                return kClass;
            }
            const auto end = a_client.find(' ');
            return end == std::string::npos ? std::string{ kClass } : a_client.substr(1, end - 1);
        }

        void ApplyPlaces();

        // Re-measures and positions placed Flash widgets once OnWidgetLoad / OnWidgetReset has finished queueing
        // its initial drawing calls, so tr/bl/br anchors use the widget's real visual bounds.
        class OnWidgetLoadCallback final : public RE::BSScript::IStackCallbackFunctor
        {
        public:
            void operator()(RE::BSScript::Variable) override
            {
                if (auto* tasks = SKSE::GetTaskInterface()) {
                    tasks->AddUITask([] { ApplyPlaces(); });
                }
            }

            void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}
        };

        void CallOnWidgetLoad(RE::VMHandle a_handle, std::string a_script)
        {
            SKSE::GetTaskInterface()->AddTask([a_handle, script = std::move(a_script)] {
                auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
                RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
                callback.reset(new OnWidgetLoadCallback());
                if (!vm || !vm->DispatchMethodCall(a_handle, script, "OnWidgetLoad", RE::MakeFunctionArguments(), callback)) {
                    SKSE::log::warn("[widgets] {}: its OnWidgetLoad could not be called", script);
                }
            });
        }

        RE::GFxMovieView* HudMovie()
        {
            auto* ui = RE::UI::GetSingleton();
            const auto menu = ui ? ui->GetMenu(RE::HUDMenu::MENU_NAME) : nullptr;
            return menu ? menu->uiMovie.get() : nullptr;
        }

        // Whether the SKI_WidgetBase the game runs is Lodestar's.
        bool Ours()
        {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            RE::BSTSmartPointer<RE::BSScript::ObjectTypeInfo> type;
            if (!vm || !vm->GetScriptObjectType(kClass, type) || !type) {
                return false;
            }
            const auto* functions = type->GetMemberFuncIter();
            for (std::uint32_t i = 0; functions && i < type->GetNumMemberFuncs(); ++i) {
                if (functions[i].func && functions[i].func->GetName() == "Lodestar_RegisterWidget") {
                    return true;
                }
            }
            return false;
        }

        // ---- The screen in the HUD movie ----------------------------------------------------------------------

        // The part of the HUD movie's stage that is on the screen (Stage.visibleRect), which is what places in
        // units are measured on.
        struct StageRect
        {
            double x = 0.0;
            double y = 0.0;
            double w = 0.0;
            double h = 0.0;

            [[nodiscard]] bool   Valid() const { return w > 0.0 && h > 0.0; }
            [[nodiscard]] double PerUnit() const { return h / kScreenHeight; }
        };

        StageRect StageOf(RE::GFxMovie& a_movie)
        {
            const auto number = [&](const char* a_path) {
                RE::GFxValue value;
                return a_movie.GetVariable(&value, a_path) && value.IsNumber() ? value.GetNumber() : 0.0;
            };
            return { number("Stage.visibleRect.x"), number("Stage.visibleRect.y"), number("Stage.visibleRect.width"),
                number("Stage.visibleRect.height") };
        }

        // A point through one of a clip's localToGlobal or globalToLocal.
        std::pair<double, double> Convert(RE::GFxMovie& a_movie, RE::GFxValue& a_clip, const char* a_method, double a_x, double a_y)
        {
            RE::GFxValue point;
            a_movie.CreateObject(&point);
            point.SetMember("x", RE::GFxValue{ a_x });
            point.SetMember("y", RE::GFxValue{ a_y });
            a_clip.Invoke(a_method, nullptr, &point, 1);
            RE::GFxValue x;
            RE::GFxValue y;
            point.GetMember("x", &x);
            point.GetMember("y", &y);
            return { x.IsNumber() ? x.GetNumber() : a_x, y.IsNumber() ? y.GetNumber() : a_y };
        }

        // The holder's drawn box in the stage's coordinates. Nullopt when it draws nothing.
        std::optional<std::array<double, 4>> StageBounds(RE::GFxMovie& a_movie, RE::GFxValue& a_holder)
        {
            RE::GFxValue root;
            RE::GFxValue bounds;
            if (!a_movie.GetVariable(&root, "_root") || !a_holder.Invoke("getBounds", &bounds, &root, 1) || !bounds.IsObject()) {
                return std::nullopt;
            }
            const auto number = [&](const char* a_name) {
                RE::GFxValue value;
                return bounds.GetMember(a_name, &value) && value.IsNumber() ? value.GetNumber() : std::nan("");
            };
            const double xMin = number("xMin");
            const double xMax = number("xMax");
            const double yMin = number("yMin");
            const double yMax = number("yMax");
            // A clip that draws nothing has bounds far off the stage, maximum below minimum.
            if (!std::isfinite(xMin) || !std::isfinite(yMin) || !(xMax >= xMin) || !(yMax >= yMin) || std::abs(xMin) > 1e6 || std::abs(yMin) > 1e6) {
                return std::nullopt;
            }
            const auto [left, top] = Convert(a_movie, root, "localToGlobal", xMin, yMin);
            const auto [right, bottom] = Convert(a_movie, root, "localToGlobal", xMax, yMax);
            return std::array{ left, top, right, bottom };
        }

        std::optional<Box> BoundsOf(RE::GFxMovie& a_movie, RE::GFxValue& a_holder, const StageRect& a_stage)
        {
            const auto bounds = StageBounds(a_movie, a_holder);
            if (!bounds || !a_stage.Valid()) {
                return std::nullopt;
            }
            const double per = a_stage.PerUnit();
            return Box{ ((*bounds)[0] - a_stage.x) / per, ((*bounds)[1] - a_stage.y) / per, ((*bounds)[2] - (*bounds)[0]) / per,
                ((*bounds)[3] - (*bounds)[1]) / per };
        }

        double NumberMember(RE::GFxValue& a_clip, const char* a_name)
        {
            RE::GFxValue value;
            return a_clip.GetMember(a_name, &value) && value.IsNumber() ? value.GetNumber() : 0.0;
        }

        // Moves the holder so its drawn box's top left is at a_target (units); its own top left when it draws
        // nothing.
        void MoveTo(RE::GFxMovie& a_movie, RE::GFxValue& a_container, RE::GFxValue& a_holder, const StageRect& a_stage, const Box& a_target)
        {
            const double per = a_stage.PerUnit();
            const double targetX = a_stage.x + a_target.x * per;
            const double targetY = a_stage.y + a_target.y * per;
            double       fromX = 0.0;
            double       fromY = 0.0;
            if (const auto bounds = StageBounds(a_movie, a_holder)) {
                fromX = (*bounds)[0];
                fromY = (*bounds)[1];
            } else {
                std::tie(fromX, fromY) = Convert(a_movie, a_container, "localToGlobal", NumberMember(a_holder, "_x"), NumberMember(a_holder, "_y"));
            }
            const auto [toLocalX, toLocalY] = Convert(a_movie, a_container, "globalToLocal", targetX, targetY);
            const auto [fromLocalX, fromLocalY] = Convert(a_movie, a_container, "globalToLocal", fromX, fromY);
            a_holder.SetMember("_x", RE::GFxValue{ NumberMember(a_holder, "_x") + toLocalX - fromLocalX });
            a_holder.SetMember("_y", RE::GFxValue{ NumberMember(a_holder, "_y") + toLocalY - fromLocalY });
        }

        // ---- The movie ----------------------------------------------------------------------------------------

        enum class Fn : std::uintptr_t
        {
            kLoadInit,
            kLoadError,
            kModeChange
        };

        void Fetch(int a_id);
        void OnLoaded(RE::GFxMovie& a_movie, RE::GFxValue& a_holder);
        void OnLoadError(const RE::GFxValue& a_holder);
        void OnModeChange(RE::GFxValue& a_holder, const RE::GFxValue* a_args, std::uint32_t a_count);

        class Handler final : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_call) override
            {
                switch (static_cast<Fn>(reinterpret_cast<std::uintptr_t>(a_call.userData))) {
                case Fn::kLoadInit:
                    if (a_call.argCount >= 1 && a_call.movie) {
                        OnLoaded(*a_call.movie, a_call.args[0]);
                    }
                    break;
                case Fn::kLoadError:
                    if (a_call.argCount >= 1) {
                        OnLoadError(a_call.args[0]);
                    }
                    break;
                case Fn::kModeChange:
                    if (a_call.thisPtr) {
                        OnModeChange(*a_call.thisPtr, a_call.args, a_call.argCount);
                    }
                    break;
                }
            }
        };

        RE::GPtr<Handler> g_handler;

        RE::GFxValue Function(RE::GFxMovie& a_movie, Fn a_fn)
        {
            if (!g_handler) {
                g_handler = RE::make_gptr<Handler>();
            }
            RE::GFxValue function;
            a_movie.CreateFunction(&function, g_handler.get(), reinterpret_cast<void*>(static_cast<std::uintptr_t>(a_fn)));
            return function;
        }

        int IdOf(const RE::GFxValue& a_holder)
        {
            RE::GFxValue name;
            if (!a_holder.IsDisplayObject() || !a_holder.GetMember("_name", &name) || !name.IsString()) {
                return -1;
            }
            const std::string text = name.GetString();
            int               id = -1;
            std::from_chars(text.data(), text.data() + text.size(), id);
            return id >= 0 && id < Ids::kCount ? id : -1;
        }

        // ---- Skinned widgets: the mod's calls on the movie ----------------------------------------------------

        Value ValueOf(const RE::GFxValue& a_value)
        {
            Value value;
            if (a_value.IsNumber()) {
                value.number = true;
                value.amount = a_value.GetNumber();
                value.text = std::format("{}", value.amount);
            } else if (a_value.IsBool()) {
                value.number = true;
                value.amount = a_value.GetBool() ? 1.0 : 0.0;
                value.text = a_value.GetBool() ? "true" : "false";
            } else if (a_value.IsString() && a_value.GetString()) {
                value.text = a_value.GetString();
                value.amount = std::atof(value.text.c_str());
            }
            return value;
        }

        // Stands in for one function a skin names, on any widget with that skin (the widget's ID is the call's
        // user data). The movie's own runs first, so the movie is up to date if it is shown again.
        class SkinCall final : public RE::GFxFunctionHandler
        {
        public:
            SkinCall(int a_skin, std::size_t a_call) :
                _skin(a_skin), _call(a_call), _kept(std::string{ kKept } + g_skins[a_skin].calls[a_call].first)
            {}

            void Call(Params& a_params) override
            {
                if (a_params.thisPtr) {
                    a_params.thisPtr->Invoke(_kept.c_str(), a_params.retVal, a_params.args, a_params.argCount);
                }
                std::vector<Value> values;
                for (std::uint32_t i = 0; a_params.args && i < a_params.argCount; ++i) {
                    values.push_back(ValueOf(a_params.args[i]));
                }
                const int              id = static_cast<int>(reinterpret_cast<std::uintptr_t>(a_params.userData));
                const auto&            skin = g_skins[_skin];
                const std::scoped_lock lock{ g_lock };
                if (id < 0 || id >= Ids::kCount || !g_widgets[id] || g_widgets[id]->skin != _skin || !g_widgets[id]->standIns) {
                    return;
                }
                if (Apply(skin, g_widgets[id]->meter, skin.calls[_call].second, values) && g_widgets[id]->clear) {
                    g_dirty = true;
                }
            }

        private:
            int         _skin;
            std::size_t _call;
            std::string _kept;
        };

        // One handler for each function of each skin, made as first needed. UI tasks only.
        std::map<std::pair<int, std::size_t>, RE::GPtr<SkinCall>> g_skinCalls;

        SkinCall* SkinCallOf(int a_skin, std::size_t a_call)
        {
            auto& handler = g_skinCalls[{ a_skin, a_call }];
            if (!handler) {
                handler = RE::make_gptr<SkinCall>(a_skin, a_call);
            }
            return handler.get();
        }

        // Puts Lodestar's functions in a skinned widget's movie, once for each movie. False, with the reason
        // logged, when the movie lacks one of the functions the skin names: then none is put in.
        bool PutStandIns(RE::GFxMovie& a_movie, RE::GFxValue& a_widget, int a_id, int a_skin, const std::string& a_client)
        {
            RE::GFxValue marked;
            if (a_widget.GetMember(kSkinned, &marked) && !marked.IsUndefined()) {
                return true;
            }
            const auto&               skin = g_skins[a_skin];
            std::vector<RE::GFxValue> own(skin.calls.size());
            for (std::size_t i = 0; i < skin.calls.size(); ++i) {
                if (!a_widget.GetMember(skin.calls[i].first.c_str(), &own[i]) || own[i].IsUndefined()) {
                    SKSE::log::warn("[widgets] {} (widget {}): its movie has no {}, which the skin for {} names: it is drawn as its own movie",
                        a_client, a_id, skin.calls[i].first, skin.movie);
                    return false;
                }
            }
            for (std::size_t i = 0; i < skin.calls.size(); ++i) {
                const auto&  function = skin.calls[i].first;
                RE::GFxValue standIn;
                a_movie.CreateFunction(&standIn, SkinCallOf(a_skin, i), reinterpret_cast<void*>(static_cast<std::uintptr_t>(a_id)));
                if (!a_widget.SetMember((kKept + function).c_str(), own[i]) || !a_widget.SetMember(function.c_str(), standIn)) {
                    SKSE::log::warn("[widgets] {} (widget {}): could not stand in for {}", a_client, a_id, function);
                }
            }
            a_widget.SetMember(kSkinned, RE::GFxValue{ true });
            return true;
        }

        // ---- Loading ----------------------------------------------------------------------------------------

        // _root.WidgetContainer, made as SkyUI's loader made it (depth -16384, locked to the top left), with the
        // loader that fills it.
        RE::GFxValue Container(RE::GFxMovieView& a_movie)
        {
            RE::GFxValue container;
            if (!a_movie.GetVariable(&container, kContainer) || !container.IsDisplayObject()) {
                RE::GFxValue root;
                a_movie.GetVariable(&root, "_root");
                const RE::GFxValue args[]{ RE::GFxValue{ "WidgetContainer" }, RE::GFxValue{ -16384.0 } };
                if (!root.IsDisplayObject() || !root.Invoke("createEmptyMovieClip", &container, args, 2) || !container.IsDisplayObject()) {
                    SKSE::log::error("[widgets] the HUD movie would not take a WidgetContainer: no widget can be shown");
                    return {};
                }
                const RE::GFxValue corner{ "TL" };
                if (!container.Invoke("Lock", nullptr, &corner, 1)) {
                    SKSE::log::warn("[widgets] the HUD movie has no Lock: the widgets are not held to the screen's top left");
                }
                SKSE::log::info("[widgets] the HUD movie's WidgetContainer is made");
            }
            if (!container.HasMember(kLoader)) {
                RE::GFxValue loader;
                RE::GFxValue listener;
                a_movie.CreateObject(&loader, "MovieClipLoader");
                a_movie.CreateObject(&listener);
                listener.SetMember("onLoadInit", Function(a_movie, Fn::kLoadInit));
                listener.SetMember("onLoadError", Function(a_movie, Fn::kLoadError));
                loader.Invoke("addListener", nullptr, &listener, 1);
                container.SetMember(kLoader, loader);
            }
            return container;
        }

        // A holder out of sight and out of the HUD's list of elements, as SkyUI's loader did before each load.
        void Remove(RE::GFxMovieView& a_movie, RE::GFxValue& a_container, RE::GFxValue& a_holder)
        {
            RE::GFxValue loader;
            if (a_container.GetMember(kLoader, &loader)) {
                loader.Invoke("unloadClip", nullptr, &a_holder, 1);
            }
            RE::GFxValue elements;
            if (a_movie.GetVariable(&elements, "_root.HUDMovieBaseInstance.HudElements") && elements.IsArray()) {
                for (std::uint32_t i = elements.GetArraySize(); i-- > 0;) {
                    RE::GFxValue el;
                    if (elements.GetElement(i, &el) && el == a_holder) {
                        const RE::GFxValue args[]{ RE::GFxValue{ static_cast<double>(i) }, RE::GFxValue{ 1.0 } };
                        elements.Invoke("splice", nullptr, args, 2);
                    }
                }
            }
            a_holder.Invoke("removeMovieClip");
        }

        void Load(RE::GFxMovieView& a_movie, RE::GFxValue& a_container, int a_id, const std::string& a_source, bool a_plain)
        {
            const std::string name = std::to_string(a_id);
            RE::GFxValue      holder;
            if (a_container.GetMember(name.c_str(), &holder) && holder.IsDisplayObject()) {
                Remove(a_movie, a_container, holder);
            }
            RE::GFxValue depth;
            a_container.Invoke("getNextHighestDepth", &depth);
            const RE::GFxValue args[]{ RE::GFxValue{ name.c_str() }, depth };
            a_container.Invoke("createEmptyMovieClip", &holder, args, 2);

            const std::string  path = std::string{ a_plain ? "" : kExported } + "widgets/" + a_source;
            RE::GFxValue       loader;
            const RE::GFxValue load[]{ RE::GFxValue{ path.c_str() }, holder };
            if (!holder.IsDisplayObject() || !a_container.GetMember(kLoader, &loader) || !loader.Invoke("loadClip", nullptr, load, 2)) {
                SKSE::log::error("[widgets] widget {}: its movie {} could not be asked for", a_id, path);
            }
        }

        // What a widget whose movie is (loaded) again knows of the last one: nothing of its movie.
        void Unload(Widget& a_widget)
        {
            a_widget.standIns = false;
            a_widget.clear = false;
            a_widget.moved = false;
            a_widget.placedAfterLoad = false;
            a_widget.bounds.reset();
        }

        // Loads every widget that waits, into the HUD movie as it is now.
        void Pump()
        {
            auto* movie = HudMovie();
            if (!movie) {
                return;  // again when the HUD menu opens
            }
            std::vector<std::pair<int, Widget>> load;
            {
                const std::scoped_lock lock{ g_lock };
                if (movie != g_movie) {
                    // A new HUD movie has no container: everything in the old one is loaded again.
                    g_movie = movie;
                    for (auto& widget : g_widgets) {
                        if (widget && (widget->state == State::kLoading || widget->state == State::kLoaded)) {
                            widget->state = State::kWaiting;
                            widget->plain = false;
                            Unload(*widget);
                        }
                    }
                    g_dirty = true;
                }
                for (int id = 0; id < Ids::kCount; ++id) {
                    if (auto& widget = g_widgets[id]; widget && widget->state == State::kWaiting) {
                        widget->state = State::kLoading;
                        load.emplace_back(id, *widget);
                    }
                }
            }
            if (load.empty()) {
                return;
            }
            auto container = Container(*movie);
            if (!container.IsDisplayObject()) {
                return;
            }
            for (const auto& [id, widget] : load) {
                Load(*movie, container, id, widget.source, widget.plain);
            }
        }

        void Fetch(int a_id)
        {
            auto* movie = HudMovie();
            if (!movie) {
                return;
            }
            std::string source;
            bool        plain = false;
            {
                const std::scoped_lock lock{ g_lock };
                const auto&            widget = g_widgets[a_id];
                if (!widget || widget->state != State::kLoading || movie != g_movie) {
                    return;
                }
                source = widget->source;
                plain = widget->plain;
            }
            if (auto container = Container(*movie); container.IsDisplayObject()) {
                Load(*movie, container, a_id, source, plain);
            }
        }

        // The screen's safe area in _root's coordinates, as SkyUI's loader worked it out.
        RE::GFxValue HudMetrics(RE::GFxMovie& a_movie)
        {
            const auto number = [&](const char* a_path) {
                RE::GFxValue value;
                return a_movie.GetVariable(&value, a_path) && value.IsNumber() ? value.GetNumber() : 0.0;
            };
            const double safeX = number("Stage.safeRect.x");
            const double safeY = number("Stage.safeRect.y");
            const double width = number("Stage.visibleRect.width");
            const double height = number("Stage.visibleRect.height");

            RE::GFxValue root;
            a_movie.GetVariable(&root, "_root");
            const auto local = [&](double a_x, double a_y) {
                RE::GFxValue point;
                a_movie.CreateObject(&point);
                point.SetMember("x", RE::GFxValue{ a_x });
                point.SetMember("y", RE::GFxValue{ a_y });
                root.Invoke("globalToLocal", nullptr, &point, 1);
                return point;
            };
            auto min = local(safeX, safeY);
            auto max = local(width - safeX, height - safeY);

            RE::GFxValue metrics;
            a_movie.CreateObject(&metrics);
            const auto copy = [&](const char* a_to, RE::GFxValue& a_from, const char* a_member) {
                RE::GFxValue value;
                a_from.GetMember(a_member, &value);
                metrics.SetMember(a_to, value);
            };
            copy("hMin", min, "x");
            copy("hMax", max, "x");
            copy("vMin", min, "y");
            copy("vMax", max, "y");
            return metrics;
        }

        void Fail(int a_id, const char* a_reason, const std::string& a_why)
        {
            std::string client;
            {
                const std::scoped_lock lock{ g_lock };
                if (auto& widget = g_widgets[a_id]) {
                    widget->state = State::kFailed;
                    client = widget->client;
                }
            }
            SKSE::log::error("[widgets] {} (widget {}): {}", client, a_id, a_why);
            SendModEvent("SKIWF_widgetError", a_reason, static_cast<float>(a_id));
        }

        // The HUD's mode now, as SkyUI's widgets read it: the last of the HUD movie's HUDModes.
        std::string HudModeOf(RE::GFxMovie& a_movie)
        {
            RE::GFxValue modes;
            if (!a_movie.GetVariable(&modes, "_root.HUDMovieBaseInstance.HUDModes") || !modes.IsArray() || modes.GetArraySize() == 0) {
                return {};
            }
            RE::GFxValue mode;
            return modes.GetElement(modes.GetArraySize() - 1, &mode) && mode.IsString() && mode.GetString() ? mode.GetString() : std::string{};
        }

        // ---- Places of Flash widgets --------------------------------------------------------------------------

        // Each loaded Flash widget's holder at the place the player gave it, and each that had one and has it
        // no more back where its mod put it. Skinned widgets are the page's and are left alone. UI task.
        void ApplyPlaces()
        {
            auto*        movie = HudMovie();
            RE::GFxValue container;
            if (!movie || !movie->GetVariable(&container, kContainer) || !container.IsDisplayObject()) {
                return;
            }
            const auto   stage = StageOf(*movie);
            const double width = ScreenWidth();
            for (int id = 0; id < Ids::kCount; ++id) {
                std::optional<Place> place;
                bool                 moved = false;
                Widget               copy;
                {
                    const std::scoped_lock lock{ g_lock };
                    auto&                  widget = g_widgets[id];
                    if (!widget || widget->state != State::kLoaded || movie != g_movie) {
                        continue;
                    }
                    if (g_on && !widget->clear) {
                        if (const auto found = g_places.find(KeyOfLocked(*widget)); found != g_places.end()) {
                            place = found->second;
                        }
                    }
                    moved = widget->moved;
                    if (!place && !moved) {
                        continue;
                    }
                    copy = *widget;
                }
                RE::GFxValue holder;
                if (!container.GetMember(std::to_string(id).c_str(), &holder) || !holder.IsDisplayObject()) {
                    continue;
                }
                if (place) {
                    if (!stage.Valid()) {
                        continue;
                    }
                    if (!moved) {
                        copy.originX = NumberMember(holder, "_x");
                        copy.originY = NumberMember(holder, "_y");
                    }
                    const auto bounds = BoundsOf(*movie, holder, stage);
                    const Box  target = BoxAt(*place, bounds ? bounds->w : 0.0, bounds ? bounds->h : 0.0, width);
                    MoveTo(*movie, container, holder, stage, target);
                    const auto             afterBounds = BoundsOf(*movie, holder, stage);
                    const std::scoped_lock lock{ g_lock };
                    if (auto& widget = g_widgets[id]) {
                        if (!widget->moved) {
                            widget->originX = copy.originX;
                            widget->originY = copy.originY;
                        }
                        widget->moved = true;
                        widget->bounds = afterBounds;
                    }
                } else if (moved) {
                    // Back where the mod put it: the holder where it was, then the mod's last anchors and position
                    // again, which its movie took no notice of while the widget had a place.
                    holder.SetMember("_x", RE::GFxValue{ copy.originX });
                    holder.SetMember("_y", RE::GFxValue{ copy.originY });
                    const auto call = [&](const char* a_function, const RE::GFxValue& a_value) {
                        const std::string path = std::format("{}.{}.widget.{}", kContainer, id, a_function);
                        movie->Invoke(path.c_str(), nullptr, &a_value, 1);
                    };
                    if (copy.hAnchor) {
                        call("setHAnchor", RE::GFxValue{ copy.hAnchor->c_str() });
                    }
                    if (copy.vAnchor) {
                        call("setVAnchor", RE::GFxValue{ copy.vAnchor->c_str() });
                    }
                    if (copy.positionX) {
                        call("setPositionX", RE::GFxValue{ *copy.positionX });
                    }
                    if (copy.positionY) {
                        call("setPositionY", RE::GFxValue{ *copy.positionY });
                    }
                    const std::scoped_lock lock{ g_lock };
                    if (auto& widget = g_widgets[id]) {
                        widget->moved = false;
                    }
                }
            }
        }

        // Every loaded widget's skin as the surface wants it: a skinned widget's holder clear while the surface
        // is on (its functions made Lodestar's first, if they are not yet), and drawn by its own movie again
        // while it is off. Then the places. UI task.
        void ApplySkins()
        {
            auto*        movie = HudMovie();
            RE::GFxValue container;
            if (!movie || !movie->GetVariable(&container, kContainer) || !container.IsDisplayObject()) {
                return;
            }
            const bool on = g_on;
            for (int id = 0; id < Ids::kCount; ++id) {
                int         skin = -1;
                bool        standIns = false;
                bool        clear = false;
                std::string client;
                {
                    const std::scoped_lock lock{ g_lock };
                    const auto&            widget = g_widgets[id];
                    if (!widget || widget->state != State::kLoaded || movie != g_movie || widget->skin < 0) {
                        continue;
                    }
                    skin = widget->skin;
                    standIns = widget->standIns;
                    clear = widget->clear;
                    client = widget->client;
                }
                if (clear == (on && standIns) && (standIns || !on)) {
                    continue;
                }
                RE::GFxValue holder;
                RE::GFxValue clip;
                if (!container.GetMember(std::to_string(id).c_str(), &holder) || !holder.IsDisplayObject() || !holder.GetMember("widget", &clip)) {
                    continue;
                }
                if (on && !standIns) {
                    standIns = PutStandIns(*movie, clip, id, skin, client);
                }
                const bool wanted = on && standIns;
                holder.SetMember("_alpha", RE::GFxValue{ wanted ? 0.0 : 100.0 });
                const std::scoped_lock lock{ g_lock };
                if (auto& widget = g_widgets[id]) {
                    widget->standIns = standIns;
                    widget->clear = wanted;
                }
                g_dirty = true;
            }
            ApplyPlaces();
        }

        void OnLoaded(RE::GFxMovie& a_movie, RE::GFxValue& a_holder)
        {
            const int id = IdOf(a_holder);
            if (id < 0) {
                return;
            }
            Widget widget;
            {
                const std::scoped_lock lock{ g_lock };
                if (!g_widgets[id] || g_widgets[id]->state != State::kLoading) {
                    return;  // cleared or loaded again since it was asked for
                }
                widget = *g_widgets[id];
            }
            RE::GFxValue movie;
            if (!a_holder.GetMember("widget", &movie) || movie.IsUndefined()) {
                Fail(id, "WidgetInitFailure", std::format("its movie {} has no clip named widget at its root", widget.source));
                return;
            }
            a_holder.SetMember("onModeChange", Function(a_movie, Fn::kModeChange));
            const auto         metrics = HudMetrics(a_movie);
            const RE::GFxValue rootPath{ widget.plain ? "" : kExported };
            movie.Invoke("setHudMetrics", nullptr, &metrics, 1);
            movie.Invoke("setRootPath", nullptr, &rootPath, 1);

            // Its skin: Lodestar's functions in the movie before the script sends it anything, and its holder clear.
            const int  skin = SkinFor(widget.source);
            const bool standIns = skin >= 0 && PutStandIns(a_movie, movie, id, skin, widget.client);
            const bool clear = standIns && g_on;
            if (clear) {
                a_holder.SetMember("_alpha", RE::GFxValue{ 0.0 });
            }
            const auto mode = HudModeOf(a_movie);
            {
                const std::scoped_lock lock{ g_lock };
                if (auto& loaded = g_widgets[id]) {
                    loaded->state = State::kLoaded;
                    Unload(*loaded);
                    loaded->skin = skin;
                    loaded->standIns = standIns;
                    loaded->clear = clear;
                }
                if (!mode.empty()) {
                    g_mode = mode;
                }
            }
            g_dirty = true;
            SKSE::log::info("[widgets] {} (widget {}): {}widgets/{} is loaded{}", widget.client, id, widget.plain ? "" : kExported, widget.source,
                clear ? ", drawn by Lodestar's page" : standIns ? ", skinned but the surface is off" : "");
            SendModEvent("SKIWF_widgetLoaded", std::to_string(id), 0.0f);
            CallOnWidgetLoad(widget.handle, widget.script);
            ApplyPlaces();
        }

        void OnLoadError(const RE::GFxValue& a_holder)
        {
            const int id = IdOf(a_holder);
            if (id < 0) {
                return;
            }
            std::string source;
            {
                const std::scoped_lock lock{ g_lock };
                auto&                  widget = g_widgets[id];
                if (!widget || widget->state != State::kLoading) {
                    return;
                }
                if (!widget->plain) {
                    // As SkyUI tried its two roots: exported/widgets/, then widgets/.
                    widget->plain = true;
                    SKSE::GetTaskInterface()->AddUITask([id] { Fetch(id); });
                    return;
                }
                source = widget->source;
            }
            Fail(id, "WidgetLoadFailure", std::format("no movie {} in Interface\\exported\\widgets or Interface\\widgets", source));
        }

        // As SkyUI's loader: the HUD tells the holder, the holder tells its widget. Lodestar notes the mode for
        // the widgets it draws, and puts back what the HUD may have changed: a skinned holder's clearness, and a
        // placed holder's place.
        void OnModeChange(RE::GFxValue& a_holder, const RE::GFxValue* a_args, std::uint32_t a_count)
        {
            RE::GFxValue widget;
            if (a_holder.GetMember("widget", &widget) && widget.HasMember("onModeChange")) {
                widget.Invoke("onModeChange", nullptr, a_args, a_count);
            }
            const int id = IdOf(a_holder);
            bool      clear = false;
            bool      moved = false;
            {
                const std::scoped_lock lock{ g_lock };
                if (a_count >= 1 && a_args[0].IsString() && a_args[0].GetString()) {
                    if (g_mode != a_args[0].GetString()) {
                        g_mode = a_args[0].GetString();
                        g_dirty = true;
                    }
                }
                if (id >= 0 && g_widgets[id] && g_widgets[id]->state == State::kLoaded) {
                    clear = g_widgets[id]->clear;
                    moved = g_widgets[id]->moved;
                }
            }
            if (clear) {
                a_holder.SetMember("_alpha", RE::GFxValue{ 0.0 });
            }
            if (moved) {
                SKSE::GetTaskInterface()->AddUITask([] { ApplyPlaces(); });
            }
        }

        // Every widget out of the HUD movie and every ID free: before a game loads, and at the main menu.
        void Clear(const char* a_when)
        {
            bool any = false;
            {
                const std::scoped_lock lock{ g_lock };
                ++g_generation;
                any = std::ranges::any_of(g_widgets, [](const auto& a_widget) { return a_widget.has_value(); });
                g_ids.Clear();
                g_widgets = {};
            }
            g_dirty = true;
            if (!any) {
                return;
            }
            SKSE::log::info("[widgets] {}: the widgets are cleared, and register again as their scripts start", a_when);
            SKSE::GetTaskInterface()->AddUITask([] {
                auto*        movie = HudMovie();
                RE::GFxValue container;
                if (!movie || !movie->GetVariable(&container, kContainer) || !container.IsDisplayObject()) {
                    return;
                }
                for (int id = 0; id < Ids::kCount; ++id) {
                    RE::GFxValue holder;
                    if (container.GetMember(std::to_string(id).c_str(), &holder) && holder.IsDisplayObject()) {
                        Remove(*movie, container, holder);
                    }
                }
            });
        }

        // ---- SKI_WidgetBase's natives ---------------------------------------------------------------------------

        bool IsRegistered(RE::TESQuest* a_self)
        {
            if (!a_self) {
                return false;
            }
            auto*      vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto*      policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            const auto handle = policy ? policy->GetHandleForObject(RE::TESQuest::FORMTYPE, a_self) : 0;
            if (!handle) {
                return false;
            }
            const std::scoped_lock lock{ g_lock };
            return std::ranges::any_of(g_widgets, [handle](const auto& a_widget) { return a_widget && a_widget->handle == handle; });
        }

        std::int32_t RegisterWidget(RE::TESQuest* a_self, std::int32_t a_saved, std::string a_source, std::string a_client)
        {
            if (!a_self) {
                return -1;
            }
            if (REL::Module::IsVR()) {
                SKSE::log::info("[widgets] {}: no widgets on VR yet", a_client);
                return -1;
            }
            if (a_source.empty()) {
                SKSE::log::warn("[widgets] {}: it names no movie (GetWidgetSource), so it gets no ID", a_client);
                return -1;
            }
            auto*      policy = RE::BSScript::Internal::VirtualMachine::GetSingleton()->GetObjectHandlePolicy();
            const auto handle = policy ? policy->GetHandleForObject(RE::TESQuest::FORMTYPE, a_self) : 0;

            int  id = -1;
            bool again = false;
            {
                const std::scoped_lock lock{ g_lock };
                id = g_ids.Take(a_client, a_saved);
                if (id < 0) {
                    SKSE::log::error("[widgets] {}: all {} widget IDs are taken, as SkyUI allowed no more", a_client, Ids::kCount);
                    return -1;
                }
                auto& widget = g_widgets[id];
                if (widget && widget->source == a_source && widget->state != State::kFailed) {
                    again = widget->state == State::kLoaded;  // its movie is there: it gets its settings again
                } else {
                    widget = Widget{ a_client, ScriptOf(a_client), a_source, handle };
                    widget->order = ++g_order;
                }
            }
            SKSE::log::info("[widgets] {} is widget {} ({})", a_client, id, a_source);
            if (again) {
                CallOnWidgetLoad(handle, ScriptOf(a_client));
            } else {
                SKSE::GetTaskInterface()->AddUITask([] { Pump(); });
            }
            return id;
        }

        using Argument = std::variant<double, std::string>;

        double NumberAt(const std::vector<Argument>& a_arguments, std::size_t a_index, double a_default = 0.0)
        {
            const auto* number = a_index < a_arguments.size() ? std::get_if<double>(&a_arguments[a_index]) : nullptr;
            return number ? *number : a_default;
        }

        // What the plugin keeps of a setter's call before it goes to the movie. False when the call is not to
        // go: a placed Flash widget takes no position from its mod.
        bool Heard(Widget& a_widget, const std::string& a_function, const std::vector<Argument>& a_arguments)
        {
            const auto text = [&](std::size_t a_index) {
                const auto* value = a_index < a_arguments.size() ? std::get_if<std::string>(&a_arguments[a_index]) : nullptr;
                return value ? *value : std::string{};
            };
            // Kept for every widget, so a skinned one has them when the surface is switched on.
            if (a_function == "setAlpha") {
                a_widget.alpha = std::clamp(NumberAt(a_arguments, 0, 100.0) / 100.0, 0.0, 1.0);
                SKSE::log::debug("[widgets] {}: setAlpha {}", a_widget.client, a_widget.alpha);
                a_widget.fade.reset();
                g_dirty = g_dirty || a_widget.clear;
                return true;
            }
            if (a_function == "fadeTo") {
                const double now = Now();
                const double from = a_widget.fade ? a_widget.fade->At(now) : a_widget.alpha;
                a_widget.fade = Fade{ from, std::clamp(NumberAt(a_arguments, 0, 100.0) / 100.0, 0.0, 1.0), now, (std::max)(0.0, NumberAt(a_arguments, 1)) };
                a_widget.alpha = a_widget.fade->to;
                g_dirty = g_dirty || a_widget.clear;
                return true;
            }
            if (a_function == "setModes") {
                a_widget.modes.clear();
                for (std::size_t i = 0; i < a_arguments.size(); ++i) {
                    a_widget.modes.push_back(text(i));
                }
                g_dirty = g_dirty || a_widget.clear;
                return true;
            }
            // A skinned widget's movie is clear: its position goes to the movie, which no one sees.
            const bool placed = !a_widget.clear && g_on && g_places.contains(KeyOfLocked(a_widget));
            if (a_function == "setHAnchor") {
                a_widget.hAnchor = text(0);
            } else if (a_function == "setVAnchor") {
                a_widget.vAnchor = text(0);
            } else if (a_function == "setPositionX") {
                a_widget.positionX = NumberAt(a_arguments, 0);
            } else if (a_function == "setPositionY") {
                a_widget.positionY = NumberAt(a_arguments, 0);
            } else if (a_function == "tweenTo") {
                a_widget.positionX = NumberAt(a_arguments, 0);
                a_widget.positionY = NumberAt(a_arguments, 1);
            } else {
                return true;
            }
            return !placed;
        }

        // a_function on the widget's movie, as SkyUI's UI.Invoke* calls made it. Dropped while the movie is not
        // loaded, as SkyUI's calls went nowhere then: OnWidgetLoad sends everything again.
        void Send(std::int32_t a_id, std::string a_function, std::vector<Argument> a_arguments)
        {
            if (a_id < 0 || a_id >= Ids::kCount || a_function.empty()) {
                return;
            }
            a_function = SetterName(a_function);  // "SetAlpha" from Papyrus: the movie's casing
            bool reApplyPlaces = false;
            {
                const std::scoped_lock lock{ g_lock };
                if (!g_widgets[a_id] || g_widgets[a_id]->state != State::kLoaded) {
                    SKSE::log::debug("[widgets] widget {}: {} dropped, its movie is not loaded", a_id, a_function);
                    return;
                }
                if (!Heard(*g_widgets[a_id], a_function, a_arguments)) {
                    return;
                }
                auto& widget = *g_widgets[a_id];
                if (a_function == "setModes" && !widget.placedAfterLoad && !widget.clear && g_on && g_places.contains(KeyOfLocked(widget))) {
                    widget.placedAfterLoad = true;
                    reApplyPlaces = true;
                }
            }
            SKSE::GetTaskInterface()->AddUITask([a_id, function = std::move(a_function), arguments = std::move(a_arguments), reApplyPlaces] {
                auto* movie = HudMovie();
                {
                    const std::scoped_lock lock{ g_lock };
                    if (!movie || movie != g_movie || !g_widgets[a_id] || g_widgets[a_id]->state != State::kLoaded) {
                        return;
                    }
                }
                std::vector<RE::GFxValue> values;
                for (const auto& argument : arguments) {
                    if (const auto* number = std::get_if<double>(&argument)) {
                        values.emplace_back(*number);
                    } else {
                        values.emplace_back(std::get<std::string>(argument).c_str());
                    }
                }
                const std::string path = std::format("{}.{}.widget.{}", kContainer, a_id, function);
                movie->Invoke(path.c_str(), nullptr, values.data(), static_cast<std::uint32_t>(values.size()));
                if (reApplyPlaces) {
                    ApplyPlaces();
                }
            });
        }

        void SendFloat(RE::TESQuest*, std::int32_t a_id, std::string a_function, float a_value)
        {
            Send(a_id, std::move(a_function), { static_cast<double>(a_value) });
        }

        void SendFloats(RE::TESQuest*, std::int32_t a_id, std::string a_function, std::vector<float> a_values)
        {
            std::vector<Argument> arguments;
            for (const float value : a_values) {
                arguments.emplace_back(static_cast<double>(value));
            }
            Send(a_id, std::move(a_function), std::move(arguments));
        }

        void SendString(RE::TESQuest*, std::int32_t a_id, std::string a_function, std::string a_value)
        {
            Send(a_id, std::move(a_function), { std::move(a_value) });
        }

        void SendStrings(RE::TESQuest*, std::int32_t a_id, std::string a_function, std::vector<std::string> a_values)
        {
            std::vector<Argument> arguments;
            for (auto& value : a_values) {
                arguments.emplace_back(std::move(value));
            }
            Send(a_id, std::move(a_function), std::move(arguments));
        }

        // ---- Where widgets stand ------------------------------------------------------------------------------

        // A loaded widget as it is laid out on the screen.
        struct Laid
        {
            std::string key;
            std::string name;
            bool        skinned = false;
            bool        placed = false;
            Box         box;
            Meter       meter;
            double      alpha = 1.0;
            bool        shown = true;
        };

        // Lodestar's parts where they stand with a_parts, the places the player gave them (Moved).
        std::vector<Zone> PartsAt(const Detail::Places& a_parts)
        {
            return Moved(ZonesOf(Core::Host::Layouts()), a_parts, ScreenWidth());
        }

        // Every loaded widget where it stands with a_places: a placed one at its place, a skinned one without a
        // place in the column above the vitals (beside the follower frame's room while the frame is on), kept out of
        // Lodestar's parts (a_zones, where they stand) and the placed widgets, and a Flash one where its movie is. In
        // the order they registered.
        std::vector<Laid> LayOut(const Detail::Places& a_places, const std::vector<Zone>& a_zones, double a_now, bool a_hudShown)
        {
            const double width = ScreenWidth();
            const auto   surroundings = ColumnSurroundings(a_zones, Followers::On());
            const auto&  vitals = surroundings.vitals;
            const auto&  left = surroundings.left;
            auto         obstacles = surroundings.obstacles;

            std::vector<std::pair<std::uint64_t, Laid>> laid;
            {
                const std::scoped_lock lock{ g_lock };
                for (const auto& widget : g_widgets) {
                    if (!widget || widget->state != State::kLoaded) {
                        continue;
                    }
                    Laid entry;
                    entry.key = KeyOfLocked(*widget);
                    entry.skinned = widget->clear;
                    entry.name = widget->clear && !g_skins[widget->skin].name.empty() ? g_skins[widget->skin].name : widget->script;
                    entry.meter = widget->meter;
                    entry.alpha = widget->fade ? widget->fade->At(a_now) : widget->alpha;
                    entry.shown = a_hudShown && ShowsIn(widget->modes, g_mode);
                    const auto place = a_places.find(entry.key);
                    entry.placed = place != a_places.end();
                    if (entry.skinned) {
                        entry.box = { 0.0, 0.0, kMeterWidth, kMeterHeight };
                    } else {
                        entry.box = widget->bounds.value_or(kNoBounds);
                    }
                    if (entry.placed) {
                        entry.box = BoxAt(place->second, entry.box.w, entry.box.h, width);
                        obstacles.push_back(entry.box);
                    }
                    laid.emplace_back(widget->order, std::move(entry));
                }
            }
            std::ranges::sort(laid, {}, &std::pair<std::uint64_t, Laid>::first);

            std::vector<Size> sizes;
            for (const auto& [order, entry] : laid) {
                if (entry.skinned && !entry.placed) {
                    sizes.push_back({ entry.box.w, entry.box.h });
                }
            }
            const auto column = Column(vitals, left, sizes, obstacles, width);

            std::vector<Laid> result;
            std::size_t       next = 0;
            for (auto& [order, entry] : laid) {
                if (entry.skinned && !entry.placed && next < column.size()) {
                    entry.box = column[next++];
                }
                result.push_back(std::move(entry));
            }
            return result;
        }

        double Rounded(double a_value)
        {
            return std::round(a_value * 10.0) / 10.0;
        }

        // The view's list (docs/contracts/widgets.md, "widgets"). a_preview: for the arrange view, where every
        // skinned widget is drawn as it looks, whatever the HUD's mode.
        // a_still: the player stands still (Stillness), so the page fades the widgets with the compass and the
        // crosshair. Never in the arrange view's preview.
        Core::Json Drawn(const std::vector<Laid>& a_laid, bool a_preview, bool a_still = false)
        {
            Core::Json list = Core::Json::array();
            for (const Laid& entry : a_laid) {
                if (!entry.skinned) {
                    continue;
                }
                Core::Json& drawn = list.emplace_back(Core::Json{ { "key", entry.key },
                    { "kind", "meter" },
                    { "name", entry.name },
                    { "x", Rounded(entry.box.x) },
                    { "y", Rounded(entry.box.y) },
                    { "w", Rounded(entry.box.w) },
                    { "h", Rounded(entry.box.h) },
                    { "alpha", std::round(entry.alpha * 1000.0) / 1000.0 },
                    { "shown", a_preview || entry.shown },
                    { "fill", std::round(entry.meter.fill * 10000.0) / 10000.0 },
                    { "color", entry.meter.color },
                    { "color2", entry.meter.color2 },
                    { "direction", entry.meter.direction },
                    { "flash", entry.meter.flash },
                    { "text", entry.meter.text },
                    { "icon", entry.meter.icon } });
                if (a_still && !a_preview) {
                    drawn["still"] = true;
                }
            }
            return list;
        }

        std::string Text(const Core::Json& a_json)
        {
            return a_json.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
        }

        Detail::Places SavedPlaces()
        {
            const std::scoped_lock lock{ g_lock };
            return g_places;
        }

        // ---- The page -----------------------------------------------------------------------------------------

        // The whole screen, so the page can put each widget where the plugin says. Shown while a skinned widget
        // is loaded.
        Core::HudView g_view{ "widgets", { .fullscreen = true, .clickThrough = true } };
        std::string   g_sent;  // what the page has now. Game thread.

        // Once a frame while the surface is on: fades stepped, and the list sent when it has changed (a mod's
        // call, a HUD mode, the HUD hidden or shown, a page's layout, the screen's size).
        class Tick final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override
            {
                const double now = Now();
                auto*        ui = RE::UI::GetSingleton();
                const bool   visible = ui && !ui->GameIsPaused() && Core::Hud::Visible();
                const bool   still = Stillness::Still();
                const bool   frameOn = Followers::On();
                const auto   layouts = Core::Host::LayoutsChanged() + Core::Host::ShiftsChanged();
                const double width = ScreenWidth();
                bool         due = g_dirty.exchange(false) || _retry;
                if (visible != _visible || still != _still || frameOn != _frameOn || layouts != _layouts || width != _width) {
                    if (width != _width) {
                        SKSE::GetTaskInterface()->AddUITask([] { ApplyPlaces(); });
                    }
                    _visible = visible;
                    _still = still;
                    _frameOn = frameOn;
                    _layouts = layouts;
                    _width = width;
                    due = true;
                }
                {
                    const std::scoped_lock lock{ g_lock };
                    for (auto& widget : g_widgets) {
                        if (widget && widget->fade) {
                            due = true;
                            if (widget->fade->Done(now)) {
                                widget->fade.reset();
                            }
                        }
                    }
                }
                if (!due) {
                    return;
                }
                const auto laid = LayOut(SavedPlaces(), PartsAt(Detail::SavedParts()), now, visible);
                const bool anyShown = visible && std::ranges::any_of(laid, [](const Laid& a_entry) { return a_entry.skinned && a_entry.shown; });
                const auto list = anyShown ? Drawn(laid, false, still) : Core::Json::array();
                std::string text = list.empty() ? std::string{} : Text(list);
                _retry = false;
                if (text == g_sent) {
                    return;
                }
                if (text.empty()) {
                    g_sent.clear();
                    g_view.Hide();
                } else if (g_view.Show("widgets", text)) {
                    if (g_sent.empty()) {
                        SKSE::log::debug("[widgets] up: {}", text);
                    }
                    g_sent = std::move(text);
                } else {
                    _retry = true;  // the page is not up yet
                }
            }

        private:
            bool          _visible = false;
            bool          _still = false;
            bool          _frameOn = false;  // the follower frame's surface: the column's left edge follows it
            std::uint64_t _layouts = 0;
            double        _width = 0.0;
            bool          _retry = false;
        };

        Tick g_tick;

        void TakePlaces(const Core::Json& a_settings)
        {
            auto places = PlacesOf(a_settings.contains("places") ? a_settings["places"] : Core::Json::object());
            {
                const std::scoped_lock lock{ g_lock };
                g_places = std::move(places);
            }
            g_dirty = true;
        }

        class WidgetsSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "widgets"; }
            Core::Json       Defaults() const override { return { { "places", Detail::DefaultPlaces() } }; }
            Core::Json       Panel() const override { return { { "title", "HUD widgets in Lodestar's look" } }; }

            bool Enable(const Core::Json& a_settings) override
            {
                ReadSkins();
                if (!g_view.Create()) {
                    return false;
                }
                TakePlaces(a_settings);
                g_on = true;
                Stillness::Use();
                Core::Frame::Use(g_tick);
                SKSE::GetTaskInterface()->AddUITask([] { ApplySkins(); });
                return true;
            }

            // Every skinned widget back to its own movie, and every placed one back where its mod put it.
            void Disable() override
            {
                g_on = false;
                Core::Frame::Unuse(g_tick);
                Stillness::Unuse();
                g_sent.clear();
                g_view.Hide();
                SKSE::GetTaskInterface()->AddUITask([] { ApplySkins(); });
            }

            void Configure(const Core::Json& a_settings) override
            {
                TakePlaces(a_settings);
                SKSE::GetTaskInterface()->AddUITask([] { ApplyPlaces(); });
            }
        };

        // ---- Menus ----------------------------------------------------------------------------------------------

        class Ear final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (a_event && a_event->opening) {
                    if (a_event->menuName == RE::HUDMenu::MENU_NAME) {
                        SKSE::GetTaskInterface()->AddUITask([] { Pump(); });
                    } else if (a_event->menuName == RE::MainMenu::MENU_NAME) {
                        Clear("at the main menu");
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };
        Ear g_ear;
    }

    // ---- Internal.h ---------------------------------------------------------------------------------------------

    namespace Detail
    {
        bool On()
        {
            return g_on;
        }

        double Width()
        {
            return ScreenWidth();
        }

        Places Saved()
        {
            return SavedPlaces();
        }

        // Default layout: Fertility Mode's meter above the vitals at the lower left.
        // A widget not here stands in the column.
        Core::Json DefaultPlaces()
        {
            return Core::Json::parse(R"({
                "_JSW_SUB_WidgetCycle|Fertility Mode/BeeingFemaleWid1.swf": { "corner": "bl", "dx": 8.0, "dy": 144.0 }
            })");
        }

        Core::Json ArrangeState(const Places& a_places, const Places& a_parts)
        {
            // With the surface off the widgets are their mods' own business: only the parts are arranged.
            const auto zones = ZonesShown(PartsAt(a_parts), Followers::On());
            const auto laid = g_on ? LayOut(a_places, zones, Now(), true) : std::vector<Laid>{};
            Core::Json widgets = Core::Json::array();
            for (const Laid& entry : laid) {
                widgets.push_back({ { "key", entry.key },
                    { "name", entry.name },
                    { "skinned", entry.skinned },
                    { "x", Rounded(entry.box.x) },
                    { "y", Rounded(entry.box.y) },
                    { "w", Rounded(entry.box.w) },
                    { "h", Rounded(entry.box.h) },
                    { "placed", entry.placed } });
            }
            Core::Json parts = Core::Json::array();
            for (const Zone& zone : zones) {
                parts.push_back({ { "name", zone.name },
                    { "x", Rounded(zone.box.x) },
                    { "y", Rounded(zone.box.y) },
                    { "w", Rounded(zone.box.w) },
                    { "h", Rounded(zone.box.h) },
                    { "placed", zone.placed },
                    { "fixed", !Movable(zone) } });
            }
            return { { "screen", { { "w", Rounded(ScreenWidth()) }, { "h", kScreenHeight } } },
                { "zones", std::move(parts) },
                { "widgets", std::move(widgets) },
                { "preview", Drawn(laid, true) } };
        }

        std::optional<Size> SizeOf(std::string_view a_key)
        {
            const std::scoped_lock lock{ g_lock };
            for (const auto& widget : g_widgets) {
                if (widget && widget->state == State::kLoaded && KeyOfLocked(*widget) == a_key) {
                    if (widget->clear) {
                        return Size{ kMeterWidth, kMeterHeight };
                    }
                    const Box box = widget->bounds.value_or(kNoBounds);
                    return Size{ box.w, box.h };
                }
            }
            return std::nullopt;
        }

        void Save(const Places& a_places)
        {
            if (!g_settings || !g_on) {
                return;
            }
            // The store calls the surface's Configure when this changes it, which takes the places and moves the
            // Flash widgets.
            if (g_settings->Set("widgets", "places", ToJson(a_places))) {
                Core::SettingsFile::Save();
                SKSE::log::info("[widgets] {} place(s) kept", a_places.size());
            }
        }

        void Measure(void (*a_then)())
        {
            SKSE::GetTaskInterface()->AddUITask([a_then] {
                auto*        movie = HudMovie();
                RE::GFxValue container;
                if (movie && movie->GetVariable(&container, kContainer) && container.IsDisplayObject()) {
                    const auto stage = StageOf(*movie);
                    for (int id = 0; id < Ids::kCount; ++id) {
                        {
                            const std::scoped_lock lock{ g_lock };
                            if (!g_widgets[id] || g_widgets[id]->state != State::kLoaded || movie != g_movie) {
                                continue;
                            }
                        }
                        RE::GFxValue holder;
                        if (!container.GetMember(std::to_string(id).c_str(), &holder) || !holder.IsDisplayObject()) {
                            continue;
                        }
                        const auto bounds = BoundsOf(*movie, holder, stage);
                        const std::scoped_lock lock{ g_lock };
                        if (g_widgets[id]) {
                            g_widgets[id]->bounds = bounds;
                        }
                    }
                }
                if (a_then) {
                    a_then();
                }
            });
        }
    }

    namespace
    {
        bool ScriptDerivesFrom(const RE::BSScript::Object& a_script, const char* a_base)
        {
            for (const auto* type = a_script.GetTypeInfo(); type; type = type->GetParent()) {
                if (_stricmp(type->GetName(), a_base) == 0) {
                    return true;
                }
            }
            return false;
        }

        // Heals saves where a running SKI_WidgetBase quest without SKI_PlayerLoadGameAlias (such as OStim
        // Standalone's three OSexBar quests) previously unregistered SKIWF_widgetManagerReady under an older
        // Lodestar SKI_WidgetBase.psc. Dispatches OnGameReload so the widget registers and re-subscribes.
        void RecoverOrphanedWidgets(std::uint64_t a_generation)
        {
            if (g_generation.load() != a_generation || !Ours()) {
                return;
            }
            auto* data = RE::TESDataHandler::GetSingleton();
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            if (!data || !vm || !policy) {
                return;
            }

            std::vector<std::pair<RE::VMHandle, std::string>> registered;
            {
                const std::scoped_lock lock{ g_lock };
                if (g_generation.load() != a_generation) {
                    return;
                }
                for (const auto& widget : g_widgets) {
                    if (widget && widget->handle != 0) {
                        registered.emplace_back(widget->handle, widget->script);
                    }
                }
            }

            const auto isRegistered = [&](RE::VMHandle a_handle, const char* a_script) {
                return std::ranges::any_of(registered, [&](const auto& a_entry) {
                    return a_entry.first == a_handle && _stricmp(a_entry.second.c_str(), a_script) == 0;
                });
            };

            struct Orphan
            {
                RE::VMHandle handle;
                std::string  script;
                std::string  quest;
            };
            std::vector<Orphan> orphans;
            {
                RE::BSSpinLockGuard lock(vm->attachedScriptsLock);
                for (auto* quest : data->GetFormArray<RE::TESQuest>()) {
                    if (!quest || !quest->IsRunning()) {
                        continue;
                    }
                    const RE::VMHandle handle = policy->GetHandleForObject(RE::TESQuest::FORMTYPE, quest);
                    if (!handle || handle == policy->EmptyHandle()) {
                        continue;
                    }
                    const auto it = vm->attachedScripts.find(handle);
                    if (it == vm->attachedScripts.end()) {
                        continue;
                    }
                    for (const auto& script : it->second) {
                        if (!script || !ScriptDerivesFrom(*script, kClass)) {
                            continue;
                        }
                        const auto* typeInfo = script->GetTypeInfo();
                        const char* scriptName = typeInfo ? typeInfo->GetName() : nullptr;
                        if (!scriptName || _stricmp(scriptName, kClass) == 0 || isRegistered(handle, scriptName)) {
                            continue;
                        }
                        const char* edid = quest->GetFormEditorID();
                        orphans.push_back({ handle, scriptName, edid && *edid ? edid : std::format("{:08X}", quest->GetFormID()) });
                    }
                }
            }

            for (const auto& orphan : orphans) {
                SKSE::log::info("[widgets] recovering unregistered widget {} ({})", orphan.script, orphan.quest);
                RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> none;
                if (!vm->DispatchMethodCall(orphan.handle, orphan.script, "OnGameReload", RE::MakeFunctionArguments(), none)) {
                    SKSE::log::warn("[widgets] {} ({}): recovery OnGameReload could not be called", orphan.script, orphan.quest);
                }
            }
        }
    }

    bool RegisterNatives(RE::BSScript::IVirtualMachine* a_vm)
    {
        if (!a_vm) {
            return false;
        }
        a_vm->RegisterFunction("Lodestar_IsRegistered", kClass, IsRegistered);
        a_vm->RegisterFunction("Lodestar_RegisterWidget", kClass, RegisterWidget);
        a_vm->RegisterFunction("Lodestar_SendFloat", kClass, SendFloat);
        a_vm->RegisterFunction("Lodestar_SendFloats", kClass, SendFloats);
        a_vm->RegisterFunction("Lodestar_SendString", kClass, SendString);
        a_vm->RegisterFunction("Lodestar_SendStrings", kClass, SendStrings);
        return true;
    }

    void Start()
    {
        if (auto* ui = RE::UI::GetSingleton()) {
            ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_ear);
        }
        ReadSkins();
    }

    void OnGameMessage(std::uint32_t a_type)
    {
        using Message = SKSE::MessagingInterface;
        if (a_type == Message::kPreLoadGame) {
            Clear("a game is loading");
        } else if (a_type == Message::kPostLoadGame || a_type == Message::kNewGame) {
            // moreHUD and widget quests without SKI_PlayerLoadGameAlias (e.g. OStim's three OSexBar quests)
            // listen for SKIWF_widgetManagerReady to register and load their widgets after every load.
            if (Ours()) {
                SKSE::GetTaskInterface()->AddUITask([] { SendModEvent("SKIWF_widgetManagerReady", "", 0.0f); });
                if (a_type == Message::kPostLoadGame) {
                    const auto gen = g_generation.load();
                    Core::Frame::After(std::chrono::milliseconds(500), [gen] { RecoverOrphanedWidgets(gen); });
                }
            }
        }
    }

    std::unique_ptr<Core::Surface> MakeSurface(Core::SettingsStore& a_settings)
    {
        g_settings = &a_settings;
        return std::make_unique<WidgetsSurface>();
    }
}
