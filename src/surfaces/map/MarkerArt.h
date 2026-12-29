#pragma once

#include <iterator>
#include <string_view>

// Which of Lodestar's painted icons the map movie draws for each of its marker types, loaded from
// Data/Interface/Lodestar/markers/<name>.dds (cut by tools/icons/dds.py). The places are the compass's
// (web/packages/ui/src/places.js); the rest are numbered as the movie numbers them. No game headers here, so the
// unit tests build it on its own.
namespace Lodestar::Map
{
    // The icon's name for a marker of a_type as the movie numbers its markers (SkyUI's MapMarker.ICON_MAP:
    // 1 to 59 as RE::MARKER_TYPE, then 61 a door, 62 to 64 a quest's target, 65 the player's own marker and 66
    // the player). Empty for a type the movie draws nothing for (0, 60), which keeps the movie's own.
    // Believed, not seen: the numbers past 59.
    [[nodiscard]] constexpr std::string_view MarkerArt(int a_type)
    {
        constexpr std::string_view kPalaces[] = { "map-palace-riften", "map-palace-windhelm", "map-palace-whiterun",
            "map-palace-solitude", "map-palace-markarth", "map-palace-winterhold", "map-palace-morthal", "map-palace-falkreath",
            "map-palace-dawnstar" };
        constexpr std::string_view kCities[] = { "map-city-riften", "map-city-windhelm", "map-city-whiterun", "map-city-solitude",
            "map-city-markarth", "map-city-winterhold", "map-city-morthal", "map-city-falkreath", "map-city-dawnstar" };
        static_assert(std::size(kPalaces) == 9 && std::size(kCities) == 9);

        // 35 to 52: each hold's castle (its jarl's palace), then its capitol (the city).
        if (a_type >= 35 && a_type <= 52) {
            const int hold = (a_type - 35) / 2;
            return (a_type - 35) % 2 == 0 ? kPalaces[hold] : kCities[hold];
        }
        switch (a_type) {
        case 1: return "map-city";
        case 2: return "map-town";
        case 3: return "map-settlement";
        case 4: return "map-cave";
        case 5: return "map-camp";
        case 6: return "map-fort";
        case 7: return "map-ruin";
        case 8: return "map-dwarven";
        case 9: return "map-shipwreck";
        case 10: return "map-grove";
        case 11: return "map-landmark";
        case 12: return "map-dragon-lair";
        case 13: return "map-farm";
        case 14: return "map-wood-mill";
        case 15: return "map-mine";
        case 16: return "map-imperial-camp";
        case 17: return "map-stormcloak-camp";
        case 18: return "map-standing-stone";
        case 19: return "map-wheat-mill";
        case 20: return "map-smelter";
        case 21: return "map-stable";
        case 22: return "map-imperial-tower";
        case 23: return "map-clearing";
        case 24: return "map-pass";
        case 25: return "map-altar";
        case 26: return "map-rock";
        case 27: return "map-lighthouse";
        case 28: return "map-stronghold";
        case 29: return "map-giant-camp";
        case 30: return "map-shack";
        case 31: return "map-nordic-tower";
        case 32: return "map-nordic-dwelling";
        case 33: return "map-dock";
        case 34: return "map-daedric-shrine";
        case 53: return "map-miraak-temple";
        case 54: return "map-raven-rock";
        case 55: return "map-all-maker-stone";
        case 56: return "map-telvanni-tower";
        case 57:
        case 58: return "map-sea-route";
        case 59: return "map-castle-karstaag";
        case 61: return "map-door";
        case 62:
        case 63:
        case 64: return "quest-marker";
        case 65: return "map-custom";
        case 66: return "map-player";
        case 0:
        case 60: return {};
        default: return "map-landmark";  // a type a mod or a later game adds
        }
    }

    // Case-insensitive substring check for ASCII needles.
    [[nodiscard]] constexpr bool HasWordCI(std::string_view a_haystack, std::string_view a_needle)
    {
        if (a_needle.empty() || a_haystack.size() < a_needle.size()) {
            return false;
        }
        auto lower = [](unsigned char c) -> unsigned char {
            return (c >= 'A' && c <= 'Z') ? static_cast<unsigned char>(c + ('a' - 'A')) : c;
        };
        for (std::size_t i = 0; i + a_needle.size() <= a_haystack.size(); ++i) {
            bool match = true;
            for (std::size_t j = 0; j < a_needle.size(); ++j) {
                if (lower(static_cast<unsigned char>(a_haystack[i + j])) != lower(static_cast<unsigned char>(a_needle[j]))) {
                    match = false;
                    break;
                }
            }
            if (match) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] constexpr bool IsTempleName(std::string_view a_name)
    {
        return HasWordCI(a_name, "temple") || HasWordCI(a_name, "cathedral") || HasWordCI(a_name, "chapel") ||
               HasWordCI(a_name, "abbey") || HasWordCI(a_name, "chantry") || HasWordCI(a_name, "monastery");
    }

    [[nodiscard]] constexpr bool IsHighHrothgarName(std::string_view a_name)
    {
        return HasWordCI(a_name, "high hrothgar") && !HasWordCI(a_name, "dev aveza");
    }

    // Even types 35..51 are the nine hold castle/palace slots (35 Riften .. 51 Dawnstar).
    [[nodiscard]] constexpr bool IsHoldCastleType(int a_type)
    {
        return a_type >= 35 && a_type <= 51 && (a_type - 35) % 2 == 0;
    }

    // Vanilla and expansion Jarl palace/hall names. Minor-hold slots (45, 47, 49, 51) are unused in vanilla
    // Skyrim and are frequently reused by CC/player-home mods (e.g. Hendraheim uses 51).
    [[nodiscard]] constexpr bool IsKnownJarlPalaceName(std::string_view a_name)
    {
        return HasWordCI(a_name, "dragonsreach") || HasWordCI(a_name, "blue palace") ||
               HasWordCI(a_name, "palace of the kings") || HasWordCI(a_name, "understone keep") ||
               HasWordCI(a_name, "mistveil keep") || HasWordCI(a_name, "white hall") ||
               HasWordCI(a_name, "highmoon hall") || HasWordCI(a_name, "jarl's longhouse");
    }

    [[nodiscard]] constexpr bool IsBorrowedCastleMarker(int a_type, std::string_view a_name, bool a_fromSkyrimEsm)
    {
        if (!IsHoldCastleType(a_type)) {
            return false;
        }
        if (!a_name.empty() && IsKnownJarlPalaceName(a_name)) {
            return false;
        }
        if (!a_fromSkyrimEsm) {
            return true;
        }
        return a_type >= 45 && !a_name.empty();
    }

    [[nodiscard]] constexpr std::string_view BorrowedCastleArt(std::string_view a_name)
    {
        if (HasWordCI(a_name, "castle") || HasWordCI(a_name, "fort") || HasWordCI(a_name, "keep") || HasWordCI(a_name, "citadel")) {
            return "map-fort";
        }
        if (HasWordCI(a_name, "longhouse")) {
            return "map-nordic-dwelling";
        }
        if (HasWordCI(a_name, "palace") || HasWordCI(a_name, "manor") || HasWordCI(a_name, "estate") ||
            HasWordCI(a_name, "home") || HasWordCI(a_name, "house") || HasWordCI(a_name, "hendraheim")) {
            return "map-home";
        }
        return "map-nordic-dwelling";
    }

    [[nodiscard]] constexpr std::string_view BorrowedCastleKind(std::string_view a_name)
    {
        if (HasWordCI(a_name, "castle") || HasWordCI(a_name, "fort") || HasWordCI(a_name, "keep") || HasWordCI(a_name, "citadel")) {
            return "Castle";
        }
        if (HasWordCI(a_name, "longhouse")) {
            return "Nordic dwelling";
        }
        if (HasWordCI(a_name, "palace") || HasWordCI(a_name, "manor") || HasWordCI(a_name, "estate") ||
            HasWordCI(a_name, "home") || HasWordCI(a_name, "house") || HasWordCI(a_name, "hendraheim")) {
            return "Home";
        }
        return "Nordic dwelling";
    }

    // Named place override for compass place markers (already classified as kLocation/kUndiscovered, so any
    // type number—including CoMAP custom types >= 60—is a place marker). Empty when no override applies.
    [[nodiscard]] constexpr std::string_view CompassPlaceOverride(int a_type, std::string_view a_name)
    {
        if (a_name.empty()) {
            return {};
        }
        if (IsHighHrothgarName(a_name)) {
            return "map-high-hrothgar";
        }
        if ((a_type == 34 || a_type == 25 || a_type >= 60) && IsTempleName(a_name)) {
            return "map-temple";
        }
        if (IsBorrowedCastleMarker(a_type, a_name, true)) {
            return BorrowedCastleArt(a_name);
        }
        return {};
    }

    // Named place overrides for the world map: 0 and 60..66 are movie specials (door, quest, custom, player),
    // while 1..59 (vanilla) and > 66 (CoMAP / mod-added custom marker types such as HighHrothgarMarker and
    // AkaviriTempleMarker) are place markers.
    [[nodiscard]] constexpr std::string_view MarkerArt(int a_type, std::string_view a_name)
    {
        if (!a_name.empty()) {
            const bool isPlace = (a_type >= 1 && a_type <= 59) || a_type > 66;
            if (isPlace && IsHighHrothgarName(a_name)) {
                return "map-high-hrothgar";
            }
            if ((a_type == 34 || a_type == 25 || a_type > 66) && IsTempleName(a_name)) {
                return "map-temple";
            }
            if (IsBorrowedCastleMarker(a_type, a_name, true)) {
                return BorrowedCastleArt(a_name);
            }
        }
        return MarkerArt(a_type);
    }

    // Maps a CoMAP / custom icon name (e.g. "GlacialCaveMarker", "MineshaftMarker", "FortDawnguardMarker",
    // "LocalVanillaMarker15") to one of Lodestar's painted map icons. Empty when no specific match applies.
    [[nodiscard]] constexpr std::string_view CustomIconArt(std::string_view a_iconName)
    {
        if (a_iconName.empty()) {
            return {};
        }
        // CoMAP's LocalVanillaMarker<1..59> mirrors vanilla RE::MARKER_TYPE directly.
        constexpr std::string_view kLocalVanilla = "LocalVanillaMarker";
        if (a_iconName.starts_with(kLocalVanilla) && a_iconName.size() > kLocalVanilla.size()) {
            int n = 0;
            bool ok = true;
            for (const char ch : a_iconName.substr(kLocalVanilla.size())) {
                if (ch < '0' || ch > '9') {
                    ok = false;
                    break;
                }
                n = n * 10 + (ch - '0');
            }
            if (ok && n >= 1 && n <= 59) {
                return MarkerArt(n);
            }
        }
        if (HasWordCI(a_iconName, "highhrothgar")) {
            return "map-high-hrothgar";
        }
        if (HasWordCI(a_iconName, "karstaag")) {
            return "map-castle-karstaag";
        }
        if (HasWordCI(a_iconName, "temple") || HasWordCI(a_iconName, "chantry") || HasWordCI(a_iconName, "chapel")) {
            return "map-temple";
        }
        // Hold castles from COTN / Holds / Bruma
        if (HasWordCI(a_iconName, "dawnstarcastle")) return "map-palace-dawnstar";
        if (HasWordCI(a_iconName, "falkreathcastle")) return "map-palace-falkreath";
        if (HasWordCI(a_iconName, "morthalcastle")) return "map-palace-morthal";
        if (HasWordCI(a_iconName, "winterholdcastle")) return "map-palace-winterhold";
        if (HasWordCI(a_iconName, "bluepalace")) return "map-palace-solitude";
        if (HasWordCI(a_iconName, "palaceofthekings")) return "map-palace-windhelm";
        if (HasWordCI(a_iconName, "dragonsreach") || HasWordCI(a_iconName, "whiterunpalace")) return "map-palace-whiterun";
        if (HasWordCI(a_iconName, "palace")) return "map-home";
        if (HasWordCI(a_iconName, "city")) return "map-city";
        if (HasWordCI(a_iconName, "town")) return "map-town";
        if (HasWordCI(a_iconName, "fort") || HasWordCI(a_iconName, "castle") || HasWordCI(a_iconName, "outpost") ||
            HasWordCI(a_iconName, "checkpoint") || HasWordCI(a_iconName, "jail")) {
            return "map-fort";
        }
        if (HasWordCI(a_iconName, "dwemer")) return "map-dwarven";
        if (HasWordCI(a_iconName, "ruin") || HasWordCI(a_iconName, "crypt") || HasWordCI(a_iconName, "graveyard") ||
            HasWordCI(a_iconName, "soulcairn") || HasWordCI(a_iconName, "rootdungeon") || HasWordCI(a_iconName, "falmer")) {
            return "map-ruin";
        }
        if (HasWordCI(a_iconName, "mine")) return "map-mine";
        if (HasWordCI(a_iconName, "cave") || HasWordCI(a_iconName, "cavern") || HasWordCI(a_iconName, "animalden") ||
            HasWordCI(a_iconName, "hive") || HasWordCI(a_iconName, "riekling")) {
            return "map-cave";
        }
        if (HasWordCI(a_iconName, "clearing")) return "map-clearing";
        if (HasWordCI(a_iconName, "grove") || HasWordCI(a_iconName, "oasis") || HasWordCI(a_iconName, "forgottenvale")) {
            return "map-grove";
        }
        if (HasWordCI(a_iconName, "shipwreck") || HasWordCI(a_iconName, "pirate") || HasWordCI(a_iconName, "corsair") ||
            HasWordCI(a_iconName, "devaveza")) {
            return "map-shipwreck";
        }
        if (HasWordCI(a_iconName, "dock") || HasWordCI(a_iconName, "eastempire") || HasWordCI(a_iconName, "fishing")) {
            return "map-dock";
        }
        if (HasWordCI(a_iconName, "tower") || HasWordCI(a_iconName, "frostcrag")) return "map-nordic-tower";
        if (HasWordCI(a_iconName, "oblivion") || HasWordCI(a_iconName, "deadlands") || HasWordCI(a_iconName, "daedric") ||
            HasWordCI(a_iconName, "pentagram") || HasWordCI(a_iconName, "portal") || HasWordCI(a_iconName, "shrine")) {
            return "map-daedric-shrine";
        }
        if (HasWordCI(a_iconName, "coven") || HasWordCI(a_iconName, "altar") || HasWordCI(a_iconName, "nightingale") ||
            HasWordCI(a_iconName, "vigilant") || HasWordCI(a_iconName, "darkbrotherhood")) {
            return "map-altar";
        }
        if (HasWordCI(a_iconName, "camp") || HasWordCI(a_iconName, "caravan") || HasWordCI(a_iconName, "tribe") ||
            HasWordCI(a_iconName, "clan") || HasWordCI(a_iconName, "battle")) {
            return "map-camp";
        }
        if (HasWordCI(a_iconName, "smith") || HasWordCI(a_iconName, "smelter")) return "map-smelter";
        if (HasWordCI(a_iconName, "peak") || HasWordCI(a_iconName, "throatoftheworld") || HasWordCI(a_iconName, "volcano") ||
            HasWordCI(a_iconName, "rock") || HasWordCI(a_iconName, "island")) {
            return "map-rock";
        }
        if (HasWordCI(a_iconName, "border") || HasWordCI(a_iconName, "travelicon") || HasWordCI(a_iconName, "pass") ||
            HasWordCI(a_iconName, "skyrimmarker") || HasWordCI(a_iconName, "cyrodiil")) {
            return "map-pass";
        }
        if (HasWordCI(a_iconName, "settlement") || HasWordCI(a_iconName, "tavern") || HasWordCI(a_iconName, "manor") ||
            HasWordCI(a_iconName, "store") || HasWordCI(a_iconName, "bank") || HasWordCI(a_iconName, "tailor") ||
            HasWordCI(a_iconName, "alchemist") || HasWordCI(a_iconName, "fletcher") || HasWordCI(a_iconName, "book") ||
            HasWordCI(a_iconName, "jewel") || HasWordCI(a_iconName, "oven") || HasWordCI(a_iconName, "warehouse") ||
            HasWordCI(a_iconName, "fence") || HasWordCI(a_iconName, "thieves") || HasWordCI(a_iconName, "companions") ||
            HasWordCI(a_iconName, "college") || HasWordCI(a_iconName, "mage") || HasWordCI(a_iconName, "gallery") ||
            HasWordCI(a_iconName, "explorers") || HasWordCI(a_iconName, "penitus")) {
            return "map-settlement";
        }
        return {};
    }

    // Keyword fallback from a place's display name for custom marker types (> 66) not listed in Data/MapMarkers/*.json.
    [[nodiscard]] constexpr std::string_view NameFallbackArt(std::string_view a_name)
    {
        if (a_name.empty()) {
            return {};
        }
        if (HasWordCI(a_name, "cave") || HasWordCI(a_name, "cavern") || HasWordCI(a_name, "grotto") || HasWordCI(a_name, "hollow")) {
            return "map-cave";
        }
        if (HasWordCI(a_name, "mine")) return "map-mine";
        if (HasWordCI(a_name, "fort") || HasWordCI(a_name, "castle") || HasWordCI(a_name, "redoubt")) return "map-fort";
        if (HasWordCI(a_name, "barrow") || HasWordCI(a_name, "ruin") || HasWordCI(a_name, "crypt") || HasWordCI(a_name, "tomb")) {
            return "map-ruin";
        }
        if (HasWordCI(a_name, "tower") || HasWordCI(a_name, "watch")) return "map-nordic-tower";
        if (HasWordCI(a_name, "camp")) return "map-camp";
        if (HasWordCI(a_name, "farm") || HasWordCI(a_name, "plantation")) return "map-farm";
        if (HasWordCI(a_name, "mill")) return "map-wood-mill";
        if (HasWordCI(a_name, "stable")) return "map-stable";
        if (HasWordCI(a_name, "dock") || HasWordCI(a_name, "harbor") || HasWordCI(a_name, "port") || HasWordCI(a_name, "wharf")) {
            return "map-dock";
        }
        if (HasWordCI(a_name, "shack") || HasWordCI(a_name, "cabin") || HasWordCI(a_name, "cottage")) return "map-shack";
        if (HasWordCI(a_name, "shrine")) return "map-daedric-shrine";
        if (HasWordCI(a_name, "grove") || HasWordCI(a_name, "glade")) return "map-grove";
        if (HasWordCI(a_name, "clearing")) return "map-clearing";
        if (HasWordCI(a_name, "pass") || HasWordCI(a_name, "crossing") || HasWordCI(a_name, "gate")) return "map-pass";
        if (HasWordCI(a_name, "lighthouse")) return "map-lighthouse";
        if (HasWordCI(a_name, "wreck") || HasWordCI(a_name, "ship")) return "map-shipwreck";
        if (HasWordCI(a_name, "inn") || HasWordCI(a_name, "tavern") || HasWordCI(a_name, "meadery")) return "map-settlement";
        return {};
    }

    // Full map-icon resolution: named overrides -> borrowed hold-castle fallback -> CoMAP/custom icon name
    // (for custom types > 66) -> place-name keyword fallback (for custom types > 66) -> vanilla MarkerArt(a_type).
    [[nodiscard]] constexpr std::string_view ResolvedMarkerArt(int a_type, std::string_view a_name, std::string_view a_customIcon = {},
        bool a_fromSkyrimEsm = true)
    {
        if (!a_name.empty()) {
            const bool isPlace = (a_type >= 1 && a_type <= 59) || a_type > 66;
            if (isPlace && IsHighHrothgarName(a_name)) {
                return "map-high-hrothgar";
            }
            if ((a_type == 34 || a_type == 25 || a_type > 66) && IsTempleName(a_name)) {
                return "map-temple";
            }
        }
        if (IsBorrowedCastleMarker(a_type, a_name, a_fromSkyrimEsm)) {
            return BorrowedCastleArt(a_name);
        }
        if (a_type > 66) {
            if (const auto custom = CustomIconArt(a_customIcon); !custom.empty()) {
                return custom;
            }
            if (const auto byName = NameFallbackArt(a_name); !byName.empty()) {
                return byName;
            }
        }
        return MarkerArt(a_type);
    }

    // Per-icon scale multiplier on the world map (1.0 uses the marker tier's own bounds).
    [[nodiscard]] constexpr double MarkerScale(std::string_view)
    {
        return 1.0;
    }

    // Target icon size in 1280x720 map-stage units for vanilla map.swf.
    // Tier hierarchy: 14.7 small sites, 22 standard, 29.3 cities / custom / player, 30.8 all quest targets.
    [[nodiscard]] constexpr bool IsQuestTarget(int a_type)
    {
        return a_type >= 62 && a_type <= 64;
    }

    [[nodiscard]] constexpr double MarkerBaseSize(int a_type, std::string_view a_customIcon = {})
    {
        constexpr double kBase = 22.0;
        if (a_type > 66 && !a_customIcon.empty()) {
            if (HasWordCI(a_customIcon, "city") || HasWordCI(a_customIcon, "town") || HasWordCI(a_customIcon, "fortdawnguard") ||
                HasWordCI(a_customIcon, "castlevolkihar") || HasWordCI(a_customIcon, "peak") || HasWordCI(a_customIcon, "highhrothgar")) {
                return kBase * (4.0 / 3.0);
            }
            if (HasWordCI(a_customIcon, "cave") || HasWordCI(a_customIcon, "mine") || HasWordCI(a_customIcon, "clearing") ||
                HasWordCI(a_customIcon, "grove") || HasWordCI(a_customIcon, "tavern") || HasWordCI(a_customIcon, "camp") ||
                HasWordCI(a_customIcon, "settlement") || HasWordCI(a_customIcon, "jail") || HasWordCI(a_customIcon, "smith") ||
                HasWordCI(a_customIcon, "store") || HasWordCI(a_customIcon, "tailor") || HasWordCI(a_customIcon, "alchemist") ||
                HasWordCI(a_customIcon, "fletcher") || HasWordCI(a_customIcon, "oven") || HasWordCI(a_customIcon, "fence") ||
                HasWordCI(a_customIcon, "fishing") || HasWordCI(a_customIcon, "darkbrotherhood") || HasWordCI(a_customIcon, "nightingale") ||
                a_customIcon.starts_with("LocalVanillaMarker")) {
                return kBase * (2.0 / 3.0);
            }
        }
        switch (a_type) {
        // Small sites: 2/3 of base (16.0)
        case 3:   // Settlement
        case 4:   // Cave
        case 5:   // Camp
        case 10:  // Grove
        case 13:  // Farm
        case 14:  // WoodMill
        case 15:  // Mine
        case 19:  // WheatMill
        case 20:  // Smelter
        case 21:  // Stable
        case 23:  // Clearing
        case 25:  // Altar
        case 29:  // GiantCamp
        case 30:  // Shack
        case 32:  // NordicDwelling
            return kBase * (2.0 / 3.0);
        // Cities, towns, hold capitols, player-set destination, and the player: 4/3 of base (32.0)
        case 1:   // City
        case 2:   // Town
        case 36:  // RiftenCapitol
        case 38:  // WindhelmCapitol
        case 40:  // WhiterunCapitol
        case 42:  // SolitudeCapitol
        case 44:  // MarkarthCapitol
        case 46:  // WinterholdCapitol
        case 48:  // MorthalCapitol
        case 50:  // FalkreathCapitol
        case 52:  // DawnstarCapitol
        case 65:  // PlayerSetMarker
        case 66:  // PlayerMarker
            return kBase * (4.0 / 3.0);
        // All quest targets (single, door, and multiple): 1.4x base (30.8)
        case 62:  // QuestTargetMarker
        case 63:  // QuestTargetDoorMarker
        case 64:  // MultipleQuestTargetMarker
            return kBase * 1.4;
        default:
            return kBase;
        }
    }

    // The quest's targets and the player blink: the movie plays their icon clip's timeline, so Lodestar's icon
    // is looked for again at every refresh.
    [[nodiscard]] constexpr bool Blinks(int a_type)
    {
        return (a_type >= 62 && a_type <= 64) || a_type == 66;
    }

    inline constexpr int kPlayerMarkerType = 66;

    // On vanilla map.swf, RefreshMarkers rotates Marker<N>.Icon (a sibling of Lodestar's clip).
    // On SkyUI's map.swf, IconClip already parents iconHolder/lodestar, so rotating lodestar would double-rotate.
    [[nodiscard]] constexpr bool SyncsMarkerRotation(int a_type, bool a_gameMovie)
    {
        return a_gameMovie && a_type == kPlayerMarkerType;
    }
}
