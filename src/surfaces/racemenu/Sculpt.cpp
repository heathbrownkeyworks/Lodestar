#include "surfaces/racemenu/Sculpt.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <ctime>
#include <filesystem>

#include "core/Frame.h"
#include "core/Host.h"
#include "surfaces/racemenu/ImportRules.h"
#include "surfaces/racemenu/SculptRules.h"

// skee's head editor (docs/contracts/racemenu.md, "menu: sculpt"), driven the way the film's own WireframeDisplay
// drives it, with the film's windows left out. skee renders the head into a texture of its own every frame the
// RaceSex Menu draws (its PostDisplay hook), and only a clip of the film that loads img://headMesh puts that
// texture on the screen: so while the editor is made the film's _root is visible again, everything in it hidden
// but P.vertexEditor.wireframeDisplay, which is moved and scaled to the rect the page leaves (view). An opaque
// fill under the picture keeps the 3D character from showing through it.
//
// Every CharGen call below passes exactly what skee asserts (ScaleformCharGenFunctions.cpp); a missing or
// mistyped argument is a crash, not an error.
namespace Lodestar::RaceMenu::Sculpt
{
    namespace
    {
        using Json = Core::Json;
        using Clock = std::chrono::steady_clock;

        const std::string kVertexEditor = std::string{ Film::kPanels } + ".vertexEditor";
        const std::string kDisplay = kVertexEditor + ".wireframeDisplay";
        const std::string kForeground = kDisplay + ".foreground";
        const std::string kBackground = kDisplay + ".background";

        // The name of the fill clip earlier builds made under the picture (it drew over it): hidden if a film
        // still has one. The film's own background is under the picture now (Place).
        constexpr const char* kFill = "lodestarFill";

        // Where the film's own AddAction answer is kept while Lodestar's has its name (null: it had none).
        constexpr const char* kKeptAddAction = "LodestarAddAction";

        // Where skee's files are, as the film names the folder (VertexEditor.as).
        constexpr const char* kCharGenFolder = "Data\\SKSE\\Plugins\\CharGen\\";

        // The film's clips that are hidden while the picture is up (recipes 9.3). Children of P:
        constexpr const char* kPanelClips[]{ "racePanel", "bottomBar", "modeSelect", "raceDescription", "itemDescriptor",
            "textDisplay", "loadingIcon", "colorField", "makeupPanel", "partsPanel", "textEntry", "presetEditor",
            "cameraEditor" };
        // and of P.vertexEditor:
        constexpr const char* kEditorClips[]{ "bottomBar", "meshWindow", "historyWindow", "brushWindow", "tempText" };

        // A clip's display properties as they were before Lodestar first changed them, to put back.
        struct Kept
        {
            std::string           path;
            std::optional<bool>   visible;
            std::optional<double> alpha;
            std::optional<double> x;
            std::optional<double> y;
            std::optional<double> xscale;
            std::optional<double> yscale;
            std::optional<bool>   enabled;
        };

        struct Mesh
        {
            double      index = 0;  // skee's meshIndex: its place in the editor's world (the brush meshes are 0 and 1)
            std::string name;
            double      vertices = 0;
            bool        visible = true;
            bool        wireframe = false;
            bool        locked = false;
            bool        morphable = true;
            double      wfColor = 0xFFFFFFFF;  // what SetMeshData must be given back
        };

        struct Item
        {
            int         brush = -1;
            double      vertices = 0;
            bool        mirror = false;
            std::string part;
            std::string kind;
        };

        // The editor as Lodestar made it. UI thread only.
        struct Editor
        {
            bool              made = false;
            bool              loaded = false;  // the film's onLoadInit ran (the picture is in): its handlers are off
            bool              hidden = false;  // temporarily hidden for live-face preview without releasing skee's editor
            double            width = 0;       // skee's picture, in render-target pixels
            double            height = 0;
            std::vector<Kept> kept;
            std::vector<Mesh> meshes;        // as GetMeshes last said
            std::vector<Mesh> importMeshes;  // the meshes the file being imported was matched against, in order
            std::vector<Item> items;
            int               at = -1;
            int               limit = 512;
        };

        Editor g_editor;

        // Where the page leaves room for the picture, in screen pixels: left, top, width, height. Kept across
        // releases: the page sends it only when it changes.
        std::optional<std::array<double, 4>> g_view;
        bool                                 g_logPlace = false;  // the next placing is logged

        // How the page is told things from inside skee's AddAction, which has no a_send of its own.
        Send g_send;

        // Grows each time the editor is made or released: the keeper thread of an earlier editor stops.
        std::atomic<std::uint64_t> g_generation{ 0 };
        std::atomic<bool>          g_tickQueued{ false };

        RE::GPtr<RE::GFxFunctionHandler> g_addAction;

        // ---- Small helpers ----

        RE::GFxValue Num(double a_value)
        {
            return RE::GFxValue{ a_value };
        }

        RE::GFxValue CharGen(const char* a_function, std::span<const RE::GFxValue> a_arguments = {})
        {
            return Film::CharGen(a_function, a_arguments);
        }

        std::string Lower(std::string_view a_text)
        {
            std::string out{ a_text };
            std::ranges::transform(out, out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return out;
        }

        // The page's messages: Json goes out, and the film's _root is shown again after it. MenuShell::Update
        // hides the shadowed menu's _root whenever it finds it visible with the page up (Shadow::HideAgain),
        // which is the picture gone: within the same UI task nothing is drawn in between.
        void ShowRoot()
        {
            if (auto* movie = Film::Movie()) {
                movie->SetVariable("_root._visible", RE::GFxValue{ true }, RE::GFxMovie::SetVarType::kNormal);
            }
        }

        void Tell(const Send& a_send, const Json& a_message)
        {
            if (!a_send) {
                return;
            }
            a_send(a_message);
            if (g_editor.made) {
                ShowRoot();
            }
        }

        // ---- What the film shows ----

        Kept* Find(const std::string& a_path)
        {
            for (auto& one : g_editor.kept) {
                if (one.path == a_path) {
                    return &one;
                }
            }
            return nullptr;
        }

        // Notes a clip's display properties the first time Lodestar changes it.
        void Remember(const std::string& a_path, const RE::GFxValue& a_clip)
        {
            if (!a_clip.IsDisplayObject() || Find(a_path)) {
                return;
            }
            Kept kept{ .path = a_path };
            const auto number = [&](const char* a_name) -> std::optional<double> {
                const auto value = Film::Member(a_clip, a_name);
                return value.IsNumber() ? std::optional{ value.GetNumber() } : std::nullopt;
            };
            const auto flag = [&](const char* a_name) -> std::optional<bool> {
                const auto value = Film::Member(a_clip, a_name);
                return value.IsBool() ? std::optional{ value.GetBool() } : std::nullopt;
            };
            kept.visible = flag("_visible");
            kept.alpha = number("_alpha");
            kept.x = number("_x");
            kept.y = number("_y");
            kept.xscale = number("_xscale");
            kept.yscale = number("_yscale");
            kept.enabled = flag("enabled");
            g_editor.kept.push_back(std::move(kept));
        }

        void Hide(const std::string& a_path)
        {
            auto clip = Film::Get(a_path);
            if (!clip.IsDisplayObject()) {
                return;
            }
            Remember(a_path, clip);
            clip.SetMember("_visible", RE::GFxValue{ false });
            clip.SetMember("_alpha", Num(0));
        }

        // Every display object that is a direct child of a_parent but a_keep. Only direct children: a member
        // that only refers to a clip elsewhere (P.itemList, inside racePanel) is not one, and might be the picture's
        // own parent.
        void HideChildren(const std::string& a_parent, std::string_view a_keep)
        {
            const auto parent = Film::Get(a_parent);
            if (!parent.IsDisplayObject()) {
                return;
            }
            auto       target = Film::Text(parent, "_target");
            const auto prefix = target == "/" ? std::string{} : target;
            if (target.empty()) {
                return;
            }
            std::vector<std::string> names;
            parent.VisitMembers([&](const char* a_name, const RE::GFxValue& a_value) {
                if (a_name && *a_name && *a_name != '_' && a_name != a_keep && a_value.IsDisplayObject() &&
                    Film::Text(a_value, "_target") == prefix + "/" + a_name) {
                    names.emplace_back(a_name);
                }
            });
            for (const auto& name : names) {
                Hide(a_parent + "." + name);
            }
        }

        // The film's clips round the picture, hidden; the film's TweenLite tweens set _visible back when they end,
        // so this is said again on every tick.
        void HideAll()
        {
            HideChildren("_root", "RaceSexMenuBaseInstance");
            HideChildren(Film::kBase, "RaceSexPanelsInstance");
            for (const auto* name : kPanelClips) {
                Hide(std::string{ Film::kPanels } + "." + name);
            }
            for (const auto* name : kEditorClips) {
                Hide(kVertexEditor + "." + name);
            }
        }

        void Restore()
        {
            for (auto it = g_editor.kept.rbegin(); it != g_editor.kept.rend(); ++it) {
                auto clip = Film::Get(it->path);
                if (!clip.IsDisplayObject()) {
                    continue;
                }
                const auto put = [&](const char* a_name, const auto& a_value) {
                    if (a_value) {
                        clip.SetMember(a_name, RE::GFxValue{ *a_value });
                    }
                };
                put("_x", it->x);
                put("_y", it->y);
                put("_xscale", it->xscale);
                put("_yscale", it->yscale);
                put("_alpha", it->alpha);
                put("_visible", it->visible);
                put("enabled", it->enabled);
            }
            g_editor.kept.clear();
        }

        // ---- Where the picture goes ----

        struct Rect
        {
            double x = 0;
            double y = 0;
            double w = 0;
            double h = 0;
        };

        // The page's rect (screen pixels) in the film's stage units. The film is 1280x720 with scaleMode
        // "showAll"; Stage.visibleRect is the whole screen in stage units, and the movie's viewport is where on
        // the render target the movie is drawn, in pixels. The page's pixels are taken to be the render target's.
        std::optional<Rect> ToStage(RE::GFxMovieView& a_movie, const std::array<double, 4>& a_view)
        {
            RE::GViewport port;
            a_movie.GetViewport(&port);
            double left = port.left;
            double top = port.top;
            double wide = port.width;
            double tall = port.height;
            if (wide <= 0 || tall <= 0) {
                std::int32_t w = 0;
                std::int32_t h = 0;
                if (const auto* api = Core::Host::Api()) {
                    api->GetDisplaySize(&w, &h);
                }
                if ((w <= 0 || h <= 0) && RE::BSGraphics::State::GetSingleton()) {
                    w = static_cast<std::int32_t>(RE::BSGraphics::State::GetSingleton()->screenWidth);
                    h = static_cast<std::int32_t>(RE::BSGraphics::State::GetSingleton()->screenHeight);
                }
                left = 0;
                top = 0;
                wide = w;
                tall = h;
            }
            if (wide <= 0 || tall <= 0) {
                return std::nullopt;
            }

            RE::GFxValue visible;
            a_movie.GetVariable(&visible, "Stage.visibleRect");
            const double vx = Film::Number(visible, "x", 0);
            const double vy = Film::Number(visible, "y", 0);
            const double vw = Film::Number(visible, "width", 0);
            const double vh = Film::Number(visible, "height", 0);

            Rect out;
            if (vw > 0 && vh > 0) {
                const double sx = vw / wide;
                const double sy = vh / tall;
                out.x = vx + (a_view[0] - left) * sx;
                out.y = vy + (a_view[1] - top) * sy;
                out.w = a_view[2] * sx;
                out.h = a_view[3] * sy;
            } else {
                // showAll by hand: the stage fitted and centred.
                const double s = (std::min)(wide / 1280.0, tall / 720.0);
                out.x = (a_view[0] - left - (wide - 1280.0 * s) / 2) / s;
                out.y = (a_view[1] - top - (tall - 720.0 * s) / 2) / s;
                out.w = a_view[2] / s;
                out.h = a_view[3] / s;
            }
            if (g_logPlace) {
                SKSE::log::info("[racemenu] sculpt: the screen's {}x{} at {},{} is the stage's visible {},{} {}x{}", wide, tall, left, top,
                    vx, vy, vw, vh);
            }
            return out;
        }

        // A stage point in a clip's own coordinates.
        void Local(RE::GFxMovie& a_movie, RE::GFxValue& a_clip, double& a_x, double& a_y)
        {
            if (!a_clip.IsDisplayObject()) {
                return;
            }
            RE::GFxValue point;
            a_movie.CreateObject(&point);
            point.SetMember("x", Num(a_x));
            point.SetMember("y", Num(a_y));
            a_clip.Invoke("globalToLocal", nullptr, &point, 1);
            a_x = Film::Number(point, "x", a_x);
            a_y = Film::Number(point, "y", a_y);
        }

        void HideFill()
        {
            auto fill = Film::Member(Film::Get(kDisplay), kFill);
            if (fill.IsDisplayObject()) {
                fill.SetMember("_visible", RE::GFxValue{ false });
            }
        }

        // The fit recipe (recipes 9.3): the picture's centre is wireframeDisplay's origin once its foreground
        // is at -W/2, -H/2, scale 100; wireframeDisplay is scaled so the W x H picture fits the rect, and moved
        // to the rect's centre.
        void Place()
        {
            auto* movie = Film::Movie();
            auto  display = Film::Get(kDisplay);
            if (!movie || !display.IsDisplayObject() || g_editor.width <= 0 || g_editor.height <= 0) {
                return;
            }
            Remember(kDisplay, display);
            if (!SculptRules::ShouldDisplaySculptViewport(g_view.has_value(), g_editor.hidden)) {
                // Hidden until the page gives a rect, or while the live-face Preview mode hides the wireframe picture.
                display.SetMember("_visible", RE::GFxValue{ false });
                return;
            }
            const auto stage = ToStage(*movie, *g_view);
            if (!stage || stage->w <= 0 || stage->h <= 0) {
                return;
            }
            auto   editor = Film::Get(kVertexEditor);
            double x0 = stage->x;
            double y0 = stage->y;
            double x1 = stage->x + stage->w;
            double y1 = stage->y + stage->h;
            Local(*movie, editor, x0, y0);
            Local(*movie, editor, x1, y1);
            const double wide = x1 - x0;
            const double tall = y1 - y0;
            if (wide <= 0 || tall <= 0) {
                return;
            }
            const double k = (std::min)(wide / g_editor.width, tall / g_editor.height);

            display.SetMember("_x", Num((x0 + x1) / 2));
            display.SetMember("_y", Num((y0 + y1) / 2));
            display.SetMember("_xscale", Num(100 * k));
            display.SetMember("_yscale", Num(100 * k));
            display.SetMember("_alpha", Num(100));
            display.SetMember("_visible", RE::GFxValue{ true });

            auto foreground = Film::Get(kForeground);
            if (foreground.IsDisplayObject()) {
                Remember(kForeground, foreground);
                foreground.SetMember("_xscale", Num(100));
                foreground.SetMember("_yscale", Num(100));
                foreground.SetMember("_x", Num(-g_editor.width / 2));
                foreground.SetMember("_y", Num(-g_editor.height / 2));
                foreground.SetMember("_alpha", Num(100));
                foreground.SetMember("_visible", RE::GFxValue{ true });
            }
            // Under the picture, the film's own panel, as RaceMenu's sculpt has it behind the head, made as large
            // as the window. (A clip of Lodestar's own at depth -16384 drew over the picture in the game,
            // 2026-11-25: the window stayed dark while RaceMenu's own sculpt showed the head.)
            auto background = Film::Get(kBackground);
            if (background.IsDisplayObject()) {
                Remember(kBackground, background);
                background.SetMember("_x", Num(0));
                background.SetMember("_y", Num(0));
                background.SetMember("_width", Num(wide / k));
                background.SetMember("_height", Num(tall / k));
                background.SetMember("_alpha", Num(100));
                background.SetMember("_visible", RE::GFxValue{ true });
            }
            HideFill();

            if (g_logPlace) {
                g_logPlace = false;
                SKSE::log::info("[racemenu] sculpt: view {},{} {}x{} px is stage {:.1f},{:.1f} {:.1f}x{:.1f}: the picture at {:.1f},{:.1f} "
                                "scaled {:.4f}",
                    (*g_view)[0], (*g_view)[1], (*g_view)[2], (*g_view)[3], stage->x, stage->y, stage->w, stage->h, (x0 + x1) / 2,
                    (y0 + y1) / 2, k);
            }
        }

        // The film's own input on the picture is taken off (G17): its hover, paint, rotate and pan handlers on the
        // foreground (onLoadInit puts them back on the next load), and its wheel (disableInput). The background,
        // whose press drags the picture, stays hidden.
        void Neutralise()
        {
            auto foreground = Film::Get(kForeground);
            if (foreground.IsDisplayObject()) {
                for (const auto* name : { "onMouseMove", "onPress", "onPressAux", "onRelease", "onReleaseOutside", "onReleaseAux",
                         "onReleaseOutsideAux" }) {
                    foreground.DeleteMember(name);
                }
            }
            auto display = Film::Get(kDisplay);
            if (display.IsDisplayObject()) {
                display.SetMember("disableInput", RE::GFxValue{ true });
            }
        }

        // ---- The editor's state for the page ----

        std::vector<Mesh> ReadMeshes()
        {
            // GetMeshes(): [{name, meshIndex, wireframe, locked, visible, morphable, vertices, wfColor}], the
            // editable meshes only.
            std::vector<Mesh> out;
            for (const auto& one : Film::Elements(CharGen("GetMeshes"))) {
                Mesh mesh;
                mesh.index = Film::Number(one, "meshIndex", -1);
                mesh.name = Film::Text(one, "name");
                mesh.vertices = Film::Number(one, "vertices", 0);
                mesh.visible = Film::Flag(one, "visible", true);
                mesh.wireframe = Film::Flag(one, "wireframe", false);
                mesh.locked = Film::Flag(one, "locked", false);
                mesh.morphable = Film::Flag(one, "morphable", true);
                mesh.wfColor = Film::Number(one, "wfColor", 0xFFFFFFFF);
                if (mesh.index >= 0) {
                    out.push_back(std::move(mesh));
                }
            }
            g_editor.meshes = out;
            return out;
        }

        Json MeshesJson(const std::vector<Mesh>& a_meshes)
        {
            Json out = Json::array();
            for (const auto& mesh : a_meshes) {
                out.push_back({ { "index", static_cast<int>(mesh.index) }, { "name", mesh.name }, { "visible", mesh.visible },
                    { "wireframe", mesh.wireframe }, { "locked", mesh.locked }, { "morphable", mesh.morphable },
                    { "vertices", static_cast<std::int64_t>(mesh.vertices) } });
            }
            return out;
        }

        Json BrushesJson()
        {
            // GetBrushes(): [{type, radius, radiusMin, radiusMax, radiusInterval, strength…, falloff…, mirror (0 or 1)}].
            const auto range = [](const RE::GFxValue& a_brush, const std::string& a_name) {
                return Json{ { "value", Film::Number(a_brush, a_name.c_str()) }, { "min", Film::Number(a_brush, (a_name + "Min").c_str()) },
                    { "max", Film::Number(a_brush, (a_name + "Max").c_str()) },
                    { "step", Film::Number(a_brush, (a_name + "Interval").c_str()) } };
            };
            Json out = Json::array();
            for (const auto& brush : Film::Elements(CharGen("GetBrushes"))) {
                out.push_back({ { "type", static_cast<int>(Film::Number(brush, "type", -1)) }, { "radius", range(brush, "radius") },
                    { "strength", range(brush, "strength") }, { "falloff", range(brush, "falloff") },
                    { "mirror", Film::Number(brush, "mirror") > 0 } });
            }
            return out;
        }

        Json HistoryJson()
        {
            Json items = Json::array();
            for (const auto& item : g_editor.items) {
                items.push_back({ { "brush", item.brush }, { "vertices", static_cast<std::int64_t>(item.vertices) }, { "mirror", item.mirror },
                    { "part", item.part }, { "kind", item.kind } });
            }
            return { { "at", g_editor.at }, { "limit", g_editor.limit }, { "items", std::move(items) } };
        }

        Json SculptJson()
        {
            if (!g_editor.made) {
                return { { "on", false } };
            }
            Json brushes = BrushesJson();
            // GetCurrentBrush(): the type, or null when skee has none.
            const auto current = CharGen("GetCurrentBrush");
            int        brush = current.IsNumber() ? static_cast<int>(current.GetNumber()) : -1;
            if (brush < 0 && !brushes.empty()) {
                brush = brushes.front().value("type", -1);
            }
            return { { "on", true }, { "width", static_cast<int>(g_editor.width) }, { "height", static_cast<int>(g_editor.height) },
                { "brush", brush }, { "brushes", std::move(brushes) }, { "meshes", MeshesJson(ReadMeshes()) }, { "history", HistoryJson() } };
        }

        void SendSculpt(const Send& a_send)
        {
            Tell(a_send, { { "sculpt", SculptJson() } });
        }

        void SendHistory(const Send& a_send)
        {
            Tell(a_send, { { "history", HistoryJson() } });
        }

        // ---- History: skee's AddAction, heard on its way to the film ----

        // skee's action: {id, type, part} and, for a stroke, {stroke, vertices, mirror}. type 1 stroke, 2 the mask
        // reset, 3 the sculpt cleared, 4 an import. stroke 1 mask add, 2 mask subtract, 3 inflate, 4 deflate,
        // 5 move, 6 smooth: the page's brush types are those less one (HistoryWindow.as).
        void Push(const RE::GFxValue& a_action)
        {
            Item       item;
            const auto type = static_cast<int>(Film::Number(a_action, "type", 0));
            item.part = Film::Text(a_action, "part");
            item.mirror = Film::Flag(a_action, "mirror", false);
            switch (type) {
            case 2:
                item.kind = "mask";
                item.brush = 0;
                break;
            case 3:
                item.kind = "clear";
                break;
            case 4:
                item.kind = "import";
                break;
            default:
                {
                    item.kind = "stroke";
                    const auto stroke = static_cast<int>(Film::Number(a_action, "stroke", 0));
                    item.brush = stroke >= 1 && stroke <= 6 ? stroke - 1 : -1;
                }
                break;
            }
            item.vertices = Film::Number(a_action, "vertices", -1);
            if (item.vertices < 0) {
                // Only strokes say how many vertices: a clear or an import is of the whole part.
                item.vertices = 0;
                for (const auto& mesh : g_editor.meshes) {
                    if (mesh.name == item.part) {
                        item.vertices = mesh.vertices;
                        break;
                    }
                }
            }

            // As the film's HistoryWindow.onAddAction: the undone tail goes, the oldest goes at the limit.
            auto& items = g_editor.items;
            if (g_editor.at < static_cast<int>(items.size()) - 1) {
                items.erase(items.begin() + (g_editor.at + 1), items.end());
            }
            if (g_editor.limit > 0 && static_cast<int>(items.size()) >= g_editor.limit) {
                items.erase(items.begin());
            }
            items.push_back(std::move(item));
            g_editor.at = static_cast<int>(items.size()) - 1;

            const auto id = Film::Number(a_action, "id", -2);
            if (id > -2 && static_cast<int>(id) != g_editor.at) {
                SKSE::log::warn("[racemenu] sculpt: skee's action {} is at {} of its stack, Lodestar's history at {}", type, id, g_editor.at);
            }
        }

        RE::GFxValue CallBacks(RE::GFxMovie& a_movie)
        {
            RE::GFxValue calls;
            if ((!a_movie.GetVariable(&calls, "_global.gfx.io.GameDelegate.callBackHash") || !calls.IsObject()) &&
                (!a_movie.GetVariable(&calls, "gfx.io.GameDelegate.callBackHash") || !calls.IsObject())) {
                return {};
            }
            return calls;
        }

        // Stands in for the film's HistoryWindow.onAddAction (GameDelegate.receiveCall("AddAction", action)), which
        // skee calls in a UI task after a stroke, a clear or an import. The film's own runs too, so its list
        // stays in step.
        class AddActionHandler final : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                if (g_editor.made && a_params.argCount > 0 && a_params.args[0].IsObject()) {
                    Push(a_params.args[0]);  // before the film's, which adds its own members to the object
                }
                if (a_params.movie) {
                    RE::GFxValue kept;
                    auto         calls = CallBacks(*a_params.movie);
                    if (calls.IsObject() && calls.GetMember(kKeptAddAction, &kept) && kept.IsArray() && kept.GetArraySize() >= 2) {
                        RE::GFxValue scope;
                        RE::GFxValue name;
                        kept.GetElement(0, &scope);
                        kept.GetElement(1, &name);
                        if (scope.IsObject() && name.IsString()) {
                            const std::string function = name.GetString();
                            scope.Invoke(function.c_str(), nullptr, a_params.args, a_params.argCount);
                        }
                    }
                }
                if (g_editor.made) {
                    SendHistory(g_send);
                }
            }
        };

        bool Hook(RE::GFxMovie& a_movie)
        {
            auto calls = CallBacks(a_movie);
            if (!calls.IsObject()) {
                SKSE::log::warn("[racemenu] sculpt: the film has no GameDelegate.callBackHash: the history is not heard");
                return false;
            }
            RE::GFxValue kept;
            if (calls.GetMember(kKeptAddAction, &kept) && !kept.IsUndefined()) {
                return true;  // listened to already
            }
            RE::GFxValue own;
            calls.GetMember("AddAction", &own);
            if (!g_addAction) {
                g_addAction = RE::make_gptr<AddActionHandler>();
            }
            RE::GFxValue holder;
            RE::GFxValue take;
            RE::GFxValue entry;
            a_movie.CreateObject(&holder);
            a_movie.CreateFunction(&take, g_addAction.get());
            holder.SetMember("add", take);
            a_movie.CreateArray(&entry);
            entry.PushBack(holder);
            entry.PushBack(RE::GFxValue{ "add" });
            calls.SetMember(kKeptAddAction, own.IsUndefined() ? RE::GFxValue{ nullptr } : own);
            calls.SetMember("AddAction", entry);
            if (own.IsUndefined()) {
                SKSE::log::warn("[racemenu] sculpt: the film answers no AddAction of its own");
            }
            return true;
        }

        void Unhook(RE::GFxMovie& a_movie)
        {
            auto         calls = CallBacks(a_movie);
            RE::GFxValue kept;
            if (!calls.IsObject() || !calls.GetMember(kKeptAddAction, &kept) || kept.IsUndefined()) {
                return;
            }
            if (kept.IsNull()) {
                calls.DeleteMember("AddAction");
            } else {
                calls.SetMember("AddAction", kept);
            }
            calls.DeleteMember(kKeptAddAction);
        }

        // ---- Making and releasing ----

        void Forget()
        {
            ++g_generation;
            const auto view = g_view;
            g_editor = Editor{};
            g_view = view;
        }

        // What the film shows of the picture, once, a second after the editor is made: to find out in the game why
        // the window stays empty (2026-11-25, the first run).
        int g_keeps = 0;

        void DumpFilm()
        {
            auto* movie = Film::Movie();
            if (!movie) {
                return;
            }
            const auto clip = [&](const std::string& a_path) {
                RE::GFxValue value;
                movie->GetVariable(&value, a_path.c_str());
                if (!value.IsDisplayObject()) {
                    return std::format("{}: {}", a_path, value.IsUndefined() ? "undefined" : "not a clip");
                }
                const auto number = [&](const char* a_name) { return Film::Number(value, a_name, -1); };
                const auto shown = Film::Member(value, "_visible");
                const auto depth = Film::Call(value, "getDepth");
                return std::format("{}: visible {}, alpha {:.0f}, at {:.1f},{:.1f}, scale {:.1f}x{:.1f}, size {:.1f}x{:.1f}, depth {}", a_path,
                    shown.IsBool() ? (shown.GetBool() ? "yes" : "no") : "?", number("_alpha"), number("_x"), number("_y"), number("_xscale"),
                    number("_yscale"), number("_width"), number("_height"), depth.IsNumber() ? std::format("{:.0f}", depth.GetNumber()) : "?");
            };
            SKSE::log::info("[racemenu] sculpt, the film a second on: {}", clip("_root"));
            SKSE::log::info("[racemenu] sculpt: {}", clip("_root.RaceSexMenuBaseInstance"));
            SKSE::log::info("[racemenu] sculpt: {}", clip(std::string{ Film::kPanels }));
            SKSE::log::info("[racemenu] sculpt: {}", clip(kVertexEditor));
            SKSE::log::info("[racemenu] sculpt: {}", clip(kDisplay));
            SKSE::log::info("[racemenu] sculpt: {}", clip(kDisplay + ".background"));
            SKSE::log::info("[racemenu] sculpt: {}", clip(kForeground));
            SKSE::log::info("[racemenu] sculpt: {}", clip(kForeground + ".wireframe"));
            SKSE::log::info("[racemenu] sculpt: {}", clip(kDisplay + "." + kFill));
            RE::GFxValue rect;
            movie->GetVariable(&rect, "Stage.visibleRect");
            SKSE::log::info("[racemenu] sculpt: the movie is {}; Stage.visibleRect {:.0f},{:.0f} {:.0f}x{:.0f}", movie->GetVisible() ? "visible" : "not visible",
                Film::Number(rect, "x", -1), Film::Number(rect, "y", -1), Film::Number(rect, "width", -1), Film::Number(rect, "height", -1));
        }

        // Said again on every tick while the editor is made: the film's root shown (the shell hides it), its
        // clips hidden (its tweens show them), the picture placed (onLoadInit moves and resizes it).
        void Keep()
        {
            if (g_editor.made && ++g_keeps == 20) {
                DumpFilm();
            }
            if (!g_editor.made) {
                return;
            }
            auto* movie = Film::Movie();
            if (!movie) {
                SKSE::log::warn("[racemenu] sculpt: the film went with the editor made: skee's editor is not released");
                Forget();
                return;
            }
            ShowRoot();
            HideAll();
            auto editor = Film::Get(kVertexEditor);
            if (editor.IsDisplayObject()) {
                Remember(kVertexEditor, editor);
                editor.SetMember("_visible", RE::GFxValue{ true });
                editor.SetMember("_alpha", Num(100));
                editor.SetMember("enabled", RE::GFxValue{ false });  // P.handleInput routes no keys to it
            }
            Place();
            const auto fixed = Film::Get(kForeground + ".fixedWidth");
            if (fixed.IsNumber()) {
                if (!g_editor.loaded) {
                    g_editor.loaded = true;
                    SKSE::log::info("[racemenu] sculpt: the film has the picture (img://headMesh, {} px): its input on it is taken off",
                        fixed.GetNumber());
                }
                Neutralise();
            }
        }

        // Schedules Keep() on the UI thread via Core::Frame::After: every 50 ms for two seconds, then every 100 ms,
        // until the editor is released (no detached thread).
        void ScheduleTick(std::uint64_t a_generation, Clock::time_point a_start)
        {
            if (g_generation != a_generation) {
                return;
            }
            const bool early = Clock::now() - a_start < std::chrono::seconds{ 2 };
            Core::Frame::After(std::chrono::milliseconds{ early ? 50 : 100 }, [a_generation, a_start] {
                if (g_generation != a_generation) {
                    return;
                }
                if (!g_tickQueued.exchange(true)) {
                    Film::OnUI([a_generation] {
                        g_tickQueued = false;
                        if (g_generation == a_generation) {
                            Keep();
                        }
                    });
                }
                ScheduleTick(a_generation, a_start);
            });
        }

        void StartTicks(std::uint64_t a_generation)
        {
            ScheduleTick(a_generation, Clock::now());
        }

        // Lets skee's editor go and puts the film back as it was. a_hideRoot: the page is in front, the film's root
        // is hidden again.
        void Unmake(bool a_hideRoot)
        {
            auto* movie = Film::Movie();
            if (!movie) {
                SKSE::log::warn("[racemenu] sculpt: released with the film gone: skee's editor could not be released");
                Forget();
                return;
            }
            // End any in-progress stroke or camera drag and release any imported head before unloading skee's editor.
            CharGen("EndPaintMesh");
            CharGen("EndRotateMesh");
            CharGen("EndPanMesh");
            if (!g_editor.importMeshes.empty()) {
                CharGen("ReleaseImportedHead");
                g_editor.importMeshes.clear();
            }
            auto display = Film::Get(kDisplay);
            auto history = Film::Get(kVertexEditor + ".historyWindow");
            // WireframeDisplay.unloadAssets: the picture's clip removed, CharGen.ReleaseMorphEditor().
            Film::Call(display, "unloadAssets");
            Film::Call(history, "unloadAssets");
            if (display.IsDisplayObject()) {
                display.SetMember("disableInput", RE::GFxValue{ false });
            }
            HideFill();
            Unhook(*movie);
            Restore();
            if (a_hideRoot) {
                movie->SetVariable("_root._visible", RE::GFxValue{ false }, RE::GFxMovie::SetVarType::kNormal);
            }
            SKSE::log::info("[racemenu] sculpt: the editor is released");
            Forget();
        }

        bool Make()
        {
            auto* movie = Film::Movie();
            auto  chargen = Film::Get(Film::kCharGen);
            if (!movie || !chargen.IsObject() || !chargen.HasMember("CreateMorphEditor")) {
                SKSE::log::warn("[racemenu] sculpt: skee has no CreateMorphEditor here");
                return false;
            }
            if (!Film::Flag(chargen, "bEnableSculpting", true)) {
                SKSE::log::info("[racemenu] sculpt: skee64.ini has sculpting off (bEnableSculpting)");
                return false;
            }
            auto editor = Film::Get(kVertexEditor);
            auto display = Film::Get(kDisplay);
            auto history = Film::Get(kVertexEditor + ".historyWindow");
            if (!editor.IsDisplayObject() || !display.IsDisplayObject()) {
                SKSE::log::warn("[racemenu] sculpt: the film has no vertexEditor.wireframeDisplay");
                return false;
            }

            Hook(*movie);
            Film::Call(history, "loadAssets");  // the film's own history list, cleared, as the film's sculpt mode does
            // WireframeDisplay.loadAssets: editorData = CharGen.CreateMorphEditor() ({width, height}), and a clip that
            // loads img://headMesh. onLoadInit comes later.
            const auto loaded = Film::Call(display, "loadAssets");
            const auto data = Film::Member(display, "editorData");
            const double width = Film::Number(data, "width", 0);
            const double height = Film::Number(data, "height", 0);
            if (width <= 0 || height <= 0) {
                SKSE::log::warn("[racemenu] sculpt: CreateMorphEditor made no editor (loadAssets {}): released again",
                    loaded.IsBool() ? (loaded.GetBool() ? "true" : "false") : "undefined");
                Film::Call(display, "unloadAssets");
                Film::Call(history, "unloadAssets");
                Unhook(*movie);
                return false;
            }

            g_editor = Editor{};
            g_editor.made = true;
            g_keeps = 0;
            g_editor.width = width;
            g_editor.height = height;
            // GetActionLimit(): skee's undo stack's size (512).
            const auto limit = CharGen("GetActionLimit");
            g_editor.limit = limit.IsNumber() && limit.GetNumber() > 0 ? static_cast<int>(limit.GetNumber()) : 512;
            g_logPlace = true;
            Keep();
            StartTicks(++g_generation);
            SKSE::log::info("[racemenu] sculpt: skee's editor is made, its picture {}x{}, its history {} steps", width, height,
                g_editor.limit);
            return true;
        }

        // ---- The page's pointer, as skee's render-target pixels ----

        // A fraction of the picture, as the film passes _xmouse (clamped to the picture for hover and paint).
        std::optional<double> Pixel(std::string_view a_fraction, double a_size, bool a_inside)
        {
            auto value = Film::Number(a_fraction, std::numeric_limits<double>::quiet_NaN());
            if (!std::isfinite(value)) {
                return std::nullopt;
            }
            if (a_inside) {
                value = std::clamp(value, 0.0, 1.0);
            }
            return std::round(value * a_size);
        }

        std::string_view PartAt(const std::vector<std::string_view>& a_parts, std::size_t a_at)
        {
            return a_at < a_parts.size() ? a_parts[a_at] : std::string_view{};
        }

        // ---- Export and import ----

        std::string GameRootFolder()
        {
            wchar_t exe[MAX_PATH]{};
            const DWORD len = GetModuleFileNameW(nullptr, exe, MAX_PATH);
            if (len == 0 || len >= MAX_PATH) {
                return {};
            }
            const auto parent = std::filesystem::path(exe).parent_path().u8string();
            return std::string{ reinterpret_cast<const char*>(parent.data()), parent.size() };
        }

        Json BrowseImportFolder(std::string_view a_requested)
        {
            namespace fs = std::filesystem;
            const auto utf8 = [](const fs::path& a_path) {
                const auto text = a_path.u8string();
                return std::string{ reinterpret_cast<const char*>(text.data()), text.size() };
            };
            const auto toPath = [](std::string_view a_text) {
                return fs::path{ std::u8string{ reinterpret_cast<const char8_t*>(a_text.data()), a_text.size() } };
            };
            const auto        gameRoot = GameRootFolder();
            const std::string defaultFolder = gameRoot.empty()
                                                  ? std::string{ SculptRules::Import::kDefaultFolder }
                                                  : SculptRules::Import::NormalizeSeparators(gameRoot + "\\" + std::string{ SculptRules::Import::kDefaultFolder });

            std::string requested = SculptRules::Import::NormalizeSeparators(a_requested);
            if (requested.empty()) {
                requested = defaultFolder;
            }
            fs::path target = toPath(requested);
            if (target.is_relative() && !gameRoot.empty()) {
                target = toPath(gameRoot) / target;
            }
            target = target.lexically_normal();
            std::error_code ec;
            const std::string folder = SculptRules::Import::NormalizeSeparators(utf8(target));
            const std::string parent = SculptRules::Import::ParentFolder(folder);

            struct DirItem
            {
                std::string name;
                std::string path;
            };
            struct FileItem
            {
                std::string  name;
                std::string  path;
                std::int64_t modified = 0;
            };
            std::vector<DirItem>  dirs;
            std::vector<FileItem> files;
            std::string           errorText;

            if (!fs::exists(target, ec) || ec) {
                errorText = "Folder not found.";
            } else if (!fs::is_directory(target, ec) || ec) {
                errorText = "Not a folder.";
            } else {
                for (fs::directory_iterator it{ target, fs::directory_options::skip_permission_denied, ec }, end; !ec && it != end;
                     it.increment(ec)) {
                    std::error_code itemEc;
                    const auto&     path = it->path();
                    if (it->is_directory(itemEc) && !itemEc) {
                        dirs.push_back({ utf8(path.filename()), SculptRules::Import::NormalizeSeparators(utf8(path)) });
                        continue;
                    }
                    if (!it->is_regular_file(itemEc) || itemEc) {
                        continue;
                    }
                    auto name = utf8(path.filename());
                    if (!SculptRules::EndsWithNif(name)) {
                        continue;
                    }
                    std::int64_t modified = 0;
                    const auto   written = fs::last_write_time(path, itemEc);
                    if (!itemEc) {
                        const auto system = std::chrono::clock_cast<std::chrono::system_clock>(written);
                        modified = std::chrono::duration_cast<std::chrono::seconds>(system.time_since_epoch()).count();
                    }
                    files.push_back({ std::move(name), SculptRules::Import::NormalizeSeparators(utf8(path)), modified });
                }
                if (ec) {
                    errorText = "Could not read folder.";
                }
            }

            std::ranges::sort(dirs, [](const DirItem& a, const DirItem& b) { return Lower(a.name) < Lower(b.name); });
            std::ranges::sort(files, [](const FileItem& a, const FileItem& b) {
                return a.modified != b.modified ? a.modified > b.modified : Lower(a.name) < Lower(b.name);
            });

            Json outDirs = Json::array();
            for (const auto& d : dirs) {
                outDirs.push_back({ { "name", d.name }, { "path", d.path } });
            }
            Json outFiles = Json::array();
            for (const auto& f : files) {
                outFiles.push_back({ { "name", f.name }, { "path", f.path }, { "modified", f.modified } });
            }
            return {
                { "folder", folder },
                { "defaultFolder", defaultFolder },
                { "parent", parent },
                { "dirs", std::move(outDirs) },
                { "files", std::move(outFiles) },
                { "error", std::move(errorText) },
            };
        }

        Json ListExportFiles()
        {
            namespace fs = std::filesystem;
            struct Item
            {
                std::string  file;
                std::string  name;
                std::int64_t modified = 0;
            };
            const auto utf8 = [](const fs::path& a_path) {
                const auto text = a_path.u8string();
                return std::string{ reinterpret_cast<const char*>(text.data()), text.size() };
            };
            std::vector<Item> items;
            std::error_code   error;
            for (fs::directory_iterator it{ fs::path{ kCharGenFolder }, error }, end; !error && it != end; it.increment(error)) {
                std::error_code fileError;
                if (!it->is_regular_file(fileError) || fileError) {
                    continue;
                }
                const auto& path = it->path();
                auto        file = utf8(path.filename());
                if (!SculptRules::EndsWithNif(file)) {
                    continue;
                }
                std::int64_t modified = 0;
                const auto   written = fs::last_write_time(path, fileError);
                if (!fileError) {
                    const auto system = std::chrono::clock_cast<std::chrono::system_clock>(written);
                    modified = std::chrono::duration_cast<std::chrono::seconds>(system.time_since_epoch()).count();
                }
                items.push_back({ std::move(file), utf8(path.stem()), modified });
            }
            if (error && error != std::errc::no_such_file_or_directory) {
                SKSE::log::warn("[racemenu] sculpt: the folder {} could not be read: {}", kCharGenFolder, error.message());
            }
            std::ranges::sort(items, [](const Item& a, const Item& b) {
                return a.modified != b.modified ? a.modified > b.modified : Lower(a.name) < Lower(b.name);
            });
            Json out = Json::array();
            for (const auto& item : items) {
                out.push_back({ { "file", item.file }, { "name", item.name }, { "modified", item.modified } });
            }
            return out;
        }

        void Export(bool a_overwrite, std::optional<std::string_view> a_requestedName, const Send& a_send)
        {
            namespace fs = std::filesystem;
            const auto chargen = Film::Get(Film::kCharGen);
            if (!Film::Flag(chargen, "bEnableHeadExport") || !chargen.HasMember("ExportHead")) {
                SKSE::log::info("[racemenu] sculpt: export asked with skee's bEnableHeadExport off");
                Tell(a_send, { { "exported", { { "ok", false }, { "path", "" }, { "why", "Head export is disabled in RaceMenu." } } } });
                return;
            }
            std::string name;
            if (a_requestedName) {
                name = SculptRules::CleanSculptName(*a_requestedName);
                if (name.empty()) {
                    Tell(a_send, { { "exported", { { "ok", false }, { "path", "" }, { "why", "name" } } } });
                    return;
                }
                const auto file = name + ".nif";
                const auto nifPath = fs::path{ kCharGenFolder } /
                                     fs::path{ std::u8string{ reinterpret_cast<const char8_t*>(file.data()), file.size() } };
                std::error_code ec;
                if (!a_overwrite && fs::exists(nifPath, ec)) {
                    Tell(a_send,
                        { { "exported", { { "ok", false }, { "name", name }, { "path", "SKSE\\Plugins\\CharGen\\" + file }, { "why", "exists" } } } });
                    return;
                }
            } else {
                const auto now = std::time(nullptr);
                std::tm    local{};
                localtime_s(&local, &now);
                name = SculptRules::DefaultSculptName(local.tm_mon + 1, local.tm_mday, local.tm_year + 1900, local.tm_hour, local.tm_min,
                    local.tm_sec);
            }
            const auto full = std::string{ kCharGenFolder } + name;
            // ExportHead(pathWithoutExtension:String): writes .nif and .dds on a task of skee's.
            const std::array<RE::GFxValue, 1> arguments{ RE::GFxValue{ full.c_str() } };
            CharGen("ExportHead", arguments);
            SKSE::log::info("[racemenu] sculpt: skee exports the head as {}.nif", full);
            Tell(a_send, { { "exported", { { "ok", true }, { "name", name }, { "path", "SKSE\\Plugins\\CharGen\\" + name + ".nif" } } } });
        }

        void Import(const std::string& a_path, const Send& a_send)
        {
            Json shapes = Json::array();
            Json meshes = Json::array();
            if (g_editor.made) {
                if (!g_editor.importMeshes.empty()) {
                    CharGen("ReleaseImportedHead");
                    g_editor.importMeshes.clear();
                }
                // ImportHead(path:String): [{name, vertices, gIndex}], the file's shapes under BSFaceGenNiNodeSkinned;
                // undefined when the file could not be read. skee keeps the file until ReleaseImportedHead.
                const std::string skeePath = SculptRules::Import::ToSkeePath(a_path, GameRootFolder());
                const std::array<RE::GFxValue, 1> arguments{ RE::GFxValue{ skeePath.c_str() } };
                const auto imported = CharGen("ImportHead", arguments);
                const bool readOk = imported.IsArray();
                struct Shape
                {
                    double index;
                    double vertices;
                };
                std::vector<Shape> read;
                if (readOk) {
                    for (const auto& one : Film::Elements(imported)) {
                        const auto index = Film::Number(one, "gIndex", -1);
                        const auto vertices = Film::Number(one, "vertices", 0);
                        shapes.push_back({ { "index", static_cast<int>(index) }, { "name", Film::Text(one, "name") },
                            { "vertices", static_cast<std::int64_t>(vertices) } });
                        read.push_back({ index, vertices });
                    }
                } else {
                    SKSE::log::warn("[racemenu] sculpt: skee ImportHead could not read '{}' (sent '{}')", a_path, skeePath);
                }
                // Every editable mesh, in skee's order: LoadImportedHead takes one index for each. A mesh is paired
                // with the first shape not yet taken that has as many vertices; one that is not morphable with none,
                // as the film's dialog does.
                g_editor.importMeshes = ReadMeshes();
                std::vector<bool> taken(read.size(), false);
                for (const auto& mesh : g_editor.importMeshes) {
                    int match = -1;
                    if (mesh.morphable) {
                        for (std::size_t i = 0; i < read.size(); ++i) {
                            if (!taken[i] && read[i].vertices == mesh.vertices) {
                                taken[i] = true;
                                match = static_cast<int>(read[i].index);
                                break;
                            }
                        }
                    }
                    meshes.push_back({ { "index", static_cast<int>(mesh.index) }, { "match", match } });
                }
                SKSE::log::info("[racemenu] sculpt: {} read: {} shapes for {} meshes (ok={})", a_path, shapes.size(), meshes.size(), readOk);
                Json payload{ { "path", a_path }, { "shapes", std::move(shapes) }, { "meshes", std::move(meshes) }, { "ok", readOk } };
                if (!readOk) {
                    payload["error"] =
                        "RaceMenu could not read this .nif file. Keep head files inside Data\\SKSE\\Plugins\\CharGen or verify the file is a valid FaceGen NIF.";
                }
                Tell(a_send, { { "importing", std::move(payload) } });
                return;
            }
            Tell(a_send, { { "importing", { { "path", a_path }, { "shapes", std::move(shapes) }, { "meshes", std::move(meshes) }, { "ok", false },
                                             { "error", "The sculpt editor is not active." } } } });
        }

        void ImportMatch(const std::vector<std::string_view>& a_parts)
        {
            auto* movie = Film::Movie();
            if (!g_editor.made || !movie) {
                return;
            }
            // LoadImportedHead(Array of Number): one shape gIndex (or -1) for each of the editor's meshes in order.
            RE::GFxValue picks;
            movie->CreateArray(&picks);
            int chosen = 0;
            for (std::size_t i = 0; i < g_editor.importMeshes.size(); ++i) {
                auto pick = Film::Number(PartAt(a_parts, i + 1), -1);
                if (!g_editor.importMeshes[i].morphable || pick < 0) {
                    pick = -1;
                } else {
                    ++chosen;
                }
                picks.PushBack(Num(pick));
            }
            if (chosen > 0) {
                const std::array<RE::GFxValue, 1> arguments{ picks };
                CharGen("LoadImportedHead", arguments);
            }
            // ReleaseImportedHead(): the file let go, as the film's dialog does when it closes.
            CharGen("ReleaseImportedHead");
            g_editor.importMeshes.clear();
            SKSE::log::info("[racemenu] sculpt: imported onto {} meshes", chosen);
        }
    }

    bool OnPage(const std::vector<std::string_view>& a_parts, const Send& a_send)
    {
        if (a_parts.empty()) {
            return false;
        }
        const auto verb = a_parts[0];
        const auto part = [&](std::size_t a_at) { return PartAt(a_parts, a_at); };
        const auto number = [&](std::size_t a_at, double a_else = 0) { return Film::Number(part(a_at), a_else); };
        if (a_send) {
            g_send = a_send;
        }

        if (verb == "sculpt") {
            if (part(1) == "1") {
                if (!g_editor.made && !Make()) {
                    Tell(a_send, { { "sculpt", { { "on", false } } } });
                    return true;
                }
                SendSculpt(a_send);
            } else {
                Release(a_send);
            }
            return true;
        }

        if (verb == "view") {
            const std::array<double, 4> view{ number(1), number(2), number(3), number(4) };
            if (view[2] > 0 && view[3] > 0) {
                g_view = view;
                g_logPlace = true;
                if (g_editor.made) {
                    Place();
                } else {
                    SKSE::log::debug("[racemenu] sculpt: view {},{} {}x{} kept for the editor", view[0], view[1], view[2], view[3]);
                }
            }
            return true;
        }

        if (verb == "sculptVisible") {
            const bool visible = part(1) != "0";
            g_editor.hidden = !visible;
            if (g_editor.made) {
                if (!visible) {
                    CharGen("EndPaintMesh");
                    CharGen("EndRotateMesh");
                    CharGen("EndPanMesh");
                }
                Place();
                ShowRoot();
            }
            return true;
        }

        if (verb == "hover" || verb == "paint" || verb == "orbit" || verb == "pan" || verb == "distance" || verb == "brush" ||
            verb == "brushData" || verb == "mesh" || verb == "history" || verb == "undo" || verb == "redo" || verb == "clear" ||
            verb == "importMatch" || verb == "importCancel") {
            if (!g_editor.made) {
                if (verb == "paint" && part(1) == "begin") {
                    Tell(a_send, { { "hit", false } });
                }
                return true;
            }
        }

        const double width = g_editor.width;
        const double height = g_editor.height;

        if (verb == "hover") {
            // DoHoverMesh(x:Number, y:Number): the brush's ring drawn where the pointer is.
            const auto x = Pixel(part(1), width, true);
            const auto y = Pixel(part(2), height, true);
            if (x && y) {
                const std::array<RE::GFxValue, 2> at{ Num(*x), Num(*y) };
                CharGen("DoHoverMesh", at);
            }
            return true;
        }

        if (verb == "paint") {
            const auto step = part(1);
            if (step == "end") {
                // EndPaintMesh(): the stroke written to the game's head; skee's AddAction follows in a UI task.
                CharGen("EndPaintMesh");
                return true;
            }
            const auto x = Pixel(part(2), width, true);
            const auto y = Pixel(part(3), height, true);
            if (!x || !y) {
                if (step == "begin") {
                    Tell(a_send, { { "hit", false } });
                }
                return true;
            }
            const std::array<RE::GFxValue, 2> at{ Num(*x), Num(*y) };
            if (step == "begin") {
                // BeginPaintMesh(x:Number, y:Number): true when the brush met a mesh and a stroke began.
                CharGen("DoHoverMesh", at);
                const auto hit = CharGen("BeginPaintMesh", at);
                Tell(a_send, { { "hit", hit.IsBool() && hit.GetBool() } });
            } else if (step == "move") {
                // As the film's doPaintMesh: DoHoverMesh, then DoPaintMesh(x:Number, y:Number).
                CharGen("DoHoverMesh", at);
                CharGen("DoPaintMesh", at);
            }
            return true;
        }

        if (verb == "orbit" || verb == "pan") {
            const bool orbit = verb == "orbit";
            const auto step = part(1);
            if (step == "end") {
                // EndRotateMesh() / EndPanMesh()
                CharGen(orbit ? "EndRotateMesh" : "EndPanMesh");
                return true;
            }
            // A drag may leave the picture: not clamped.
            const auto x = Pixel(part(2), width, false);
            const auto y = Pixel(part(3), height, false);
            if (!x || !y) {
                return true;
            }
            // Begin/DoRotateMesh(x:Number, y:Number), Begin/DoPanMesh(x:Number, y:Number).
            const std::array<RE::GFxValue, 2> at{ Num(*x), Num(*y) };
            if (step == "begin") {
                CharGen(orbit ? "BeginRotateMesh" : "BeginPanMesh", at);
            } else if (step == "move") {
                CharGen(orbit ? "DoRotateMesh" : "DoPanMesh", at);
            }
            return true;
        }

        if (verb == "distance") {
            // GetMeshCameraRadius(): Number. SetMeshCameraRadius(radius:Number).
            const auto now = CharGen("GetMeshCameraRadius");
            if (now.IsNumber()) {
                const std::array<RE::GFxValue, 1> radius{ Num((std::max)(1.0, now.GetNumber() + number(1))) };
                CharGen("SetMeshCameraRadius", radius);
            }
            return true;
        }

        if (verb == "brush") {
            // SetCurrentBrush(type:Number): false when skee has no such brush.
            const std::array<RE::GFxValue, 1> type{ Num(number(1, -1)) };
            const auto                        ok = CharGen("SetCurrentBrush", type);
            if (!ok.IsBool() || !ok.GetBool()) {
                SKSE::log::warn("[racemenu] sculpt: skee has no brush {}", part(1));
                SendSculpt(a_send);
            }
            return true;
        }

        if (verb == "brushData") {
            // SetBrushData(type:Number, {radius:Number, strength:Number, falloff:Number, mirror:Number}): each member
            // read with GetNumber, the mirror on when over 0.
            auto* movie = Film::Movie();
            if (!movie) {
                return true;
            }
            RE::GFxValue data;
            movie->CreateObject(&data);
            data.SetMember("radius", Num(number(2)));
            data.SetMember("strength", Num(number(3)));
            data.SetMember("falloff", Num(number(4)));
            data.SetMember("mirror", Num(part(5) == "1" ? 1.0 : 0.0));
            const std::array<RE::GFxValue, 2> arguments{ Num(number(1, -1)), data };
            const auto                        ok = CharGen("SetBrushData", arguments);
            if (!ok.IsBool() || !ok.GetBool()) {
                SKSE::log::warn("[racemenu] sculpt: SetBrushData refused brush {}", part(1));
                SendSculpt(a_send);
            }
            return true;
        }

        if (verb == "mesh") {
            // SetMeshData(index:Number, {wireframe:Boolean, locked:Boolean, visible:Boolean, wfColor:Number}): all
            // four read, the colour as GetMeshes gave it.
            auto* movie = Film::Movie();
            if (!movie) {
                return true;
            }
            const double index = number(1, -1);
            const auto   find = [&]() -> Mesh* {
                for (auto& mesh : g_editor.meshes) {
                    if (mesh.index == index) {
                        return &mesh;
                    }
                }
                return nullptr;
            };
            if (!find()) {
                ReadMeshes();
            }
            auto* mesh = find();
            if (!mesh) {
                SKSE::log::warn("[racemenu] sculpt: no mesh {}", part(1));
                SendSculpt(a_send);
                return true;
            }
            mesh->visible = part(2) == "1";
            mesh->wireframe = part(3) == "1";
            mesh->locked = part(4) == "1";
            RE::GFxValue data;
            movie->CreateObject(&data);
            data.SetMember("wireframe", RE::GFxValue{ mesh->wireframe });
            data.SetMember("locked", RE::GFxValue{ mesh->locked });
            data.SetMember("visible", RE::GFxValue{ mesh->visible });
            data.SetMember("wfColor", Num(mesh->wfColor));
            const std::array<RE::GFxValue, 2> arguments{ Num(index), data };
            const auto                        ok = CharGen("SetMeshData", arguments);
            if (!ok.IsBool() || !ok.GetBool()) {
                SKSE::log::warn("[racemenu] sculpt: SetMeshData refused mesh {}", part(1));
                SendSculpt(a_send);
            }
            return true;
        }

        if (verb == "history" || verb == "undo" || verb == "redo") {
            const int last = static_cast<int>(g_editor.items.size()) - 1;
            const int was = g_editor.at;
            if (verb == "history") {
                // GoToAction(index:Number): undoes or redoes to it, refreshes the game's face, returns where it is.
                const int target = std::clamp(static_cast<int>(number(1, was)), -1, last);
                if (target != was) {
                    const std::array<RE::GFxValue, 1> at{ Num(target) };
                    const auto                        result = CharGen("GoToAction", at);
                    g_editor.at = result.IsNumber() ? std::clamp(static_cast<int>(result.GetNumber()), -1, last) : target;
                }
            } else if (verb == "undo") {
                // UndoAction(): the new place, -1 at the bottom.
                if (was >= 0) {
                    const auto result = CharGen("UndoAction");
                    g_editor.at = result.IsNumber() ? std::clamp(static_cast<int>(result.GetNumber()), -1, last) : was - 1;
                }
            } else if (was < last) {
                // RedoAction(): the new place, or -1 when there was nothing to redo.
                const auto result = CharGen("RedoAction");
                if (result.IsNumber() && result.GetNumber() >= 0) {
                    g_editor.at = std::clamp(static_cast<int>(result.GetNumber()), -1, last);
                } else if (!result.IsNumber()) {
                    g_editor.at = was + 1;
                }
            }
            SendHistory(a_send);
            return true;
        }

        if (verb == "clear") {
            // ClearSculptData(Array of Number): the meshes not locked, as the film's Clear does. One AddAction for each
            // mesh that had sculpt follows.
            auto* movie = Film::Movie();
            if (!movie) {
                return true;
            }
            RE::GFxValue meshes;
            movie->CreateArray(&meshes);
            int count = 0;
            for (const auto& mesh : ReadMeshes()) {
                if (!mesh.locked) {
                    meshes.PushBack(Num(mesh.index));
                    ++count;
                }
            }
            const std::array<RE::GFxValue, 1> arguments{ meshes };
            CharGen("ClearSculptData", arguments);
            SKSE::log::info("[racemenu] sculpt: cleared {} meshes", count);
            return true;
        }

        if (verb == "exportFiles") {
            Tell(a_send, { { "exportFiles", ListExportFiles() } });
            return true;
        }

        if (verb == "export") {
            if (a_parts.size() >= 3) {
                std::string rawName;
                for (std::size_t i = 2; i < a_parts.size(); ++i) {
                    if (i > 2) {
                        rawName += '|';
                    }
                    rawName += a_parts[i];
                }
                Export(part(1) == "1", rawName, a_send);
            } else {
                Export(true, std::nullopt, a_send);
            }
            return true;
        }

        if (verb == "importFiles") {
            std::string folder;
            for (std::size_t i = 1; i < a_parts.size(); ++i) {
                if (i > 1) {
                    folder += '|';
                }
                folder += a_parts[i];
            }
            Tell(a_send, { { "importFiles", BrowseImportFolder(folder) } });
            return true;
        }

        if (verb == "import") {
            // The path is the rest of the message, '|' and all.
            std::string path;
            for (std::size_t i = 1; i < a_parts.size(); ++i) {
                if (i > 1) {
                    path += '|';
                }
                path += a_parts[i];
            }
            Import(path, a_send);
            return true;
        }

        if (verb == "importMatch") {
            ImportMatch(a_parts);
            return true;
        }

        if (verb == "importCancel") {
            CharGen("ReleaseImportedHead");
            g_editor.importMeshes.clear();
            return true;
        }

        return false;
    }

    bool Made()
    {
        return g_editor.made;
    }

    void Release(const Send& a_send)
    {
        if (g_editor.made) {
            // Told: the page is in front, and the film's root goes back to hidden. Not told (the menu ending, the page
            // leaving for RaceMenu's own menu, which Shadow::Reveal has just shown): the root is left as it is.
            Unmake(static_cast<bool>(a_send));
        }
        if (a_send) {
            a_send({ { "sculpt", { { "on", false } } } });
        }
    }
}
