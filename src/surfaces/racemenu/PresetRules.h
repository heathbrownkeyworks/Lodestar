#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Lodestar::RaceMenu::PresetRules
{
    struct RaceIdentity
    {
        std::string token;
        bool        vampire = false;
    };

    struct FaceHeadPartCandidate
    {
        std::uint32_t formId = 0;
        std::string   editorId;
        std::string   fullName;
        std::string   plugin;
        bool          playable = false;
        bool          extraPart = false;
        bool          matchesSex = false;
        bool          validForRace = false;
    };

    namespace Detail
    {
        [[nodiscard]] inline std::string ToLower(std::string_view a_text)
        {
            std::string out{ a_text };
            std::ranges::transform(out, out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return out;
        }

        [[nodiscard]] inline bool EqualsIgnoreCase(std::string_view a_left, std::string_view a_right)
        {
            return a_left.size() == a_right.size() &&
                   std::equal(a_left.begin(), a_left.end(), a_right.begin(), [](char a, char b) {
                       return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
                   });
        }

        [[nodiscard]] inline bool ContainsToken(std::string_view a_haystackLower, std::string_view a_tokenLower)
        {
            if (a_tokenLower.empty()) {
                return false;
            }
            return a_haystackLower.find(a_tokenLower) != std::string_view::npos;
        }

        inline constexpr std::array<std::string_view, 11> kKnownRaceTokens{
            "nord", "breton", "imperial", "redguard", "highelf", "woodelf", "darkelf", "orc", "khajiit", "argonian", "elder"
        };

        inline constexpr std::array<std::string_view, 6> kSpecialVariantTags{
            "afflicted", "astrid", "snow", "ulfric", "cicero", "child"
        };

        [[nodiscard]] inline bool ContainsKnownOtherRace(std::string_view a_textLower, std::string_view a_playerToken)
        {
            for (const auto token : kKnownRaceTokens) {
                if (token == a_playerToken) {
                    continue;
                }
                if (ContainsToken(a_textLower, token)) {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] inline bool HasVampireTag(std::string_view a_textLower)
        {
            return ContainsToken(a_textLower, "vampire");
        }

        [[nodiscard]] inline bool HasSpecialVariantTag(std::string_view a_textLower, std::string_view a_playerRaceLower)
        {
            for (const auto tag : kSpecialVariantTags) {
                if (ContainsToken(a_textLower, tag) && !ContainsToken(a_playerRaceLower, tag)) {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] inline std::string HeadPrefix(std::string_view a_editorIdLower)
        {
            for (const std::string_view marker : { "femalehead", "malehead", "head" }) {
                if (const auto pos = a_editorIdLower.find(marker); pos != std::string_view::npos && pos > 0) {
                    return std::string{ a_editorIdLower.substr(0, pos) };
                }
            }
            return {};
        }
    }

    // Strips trailing "Vampire" and "Race" and lowercases the core race token (e.g. "BretonRaceVampire" -> {"breton", true}).
    [[nodiscard]] inline RaceIdentity ExtractRaceIdentity(std::string_view a_raceEditorId)
    {
        std::string lower = Detail::ToLower(a_raceEditorId);
        RaceIdentity id;
        if (lower.ends_with("vampire")) {
            id.vampire = true;
            lower.resize(lower.size() - 7);
        }
        if (lower.ends_with("race")) {
            lower.resize(lower.size() - 4);
        }
        id.token = std::move(lower);
        return id;
    }

    // Picks the matching kFace headpart for the player's race/sex/vampirism, keeping the preset's exact
    // plugin family (e.g. High Poly Head) instead of letting RaceMenu fall back to a vanilla head.
    [[nodiscard]] inline std::uint32_t SelectMatchingFaceHeadPart(
        const FaceHeadPartCandidate&              a_presetFace,
        std::string_view                          a_playerRaceEditorId,
        const std::vector<FaceHeadPartCandidate>& a_candidates)
    {
        const auto        raceId = ExtractRaceIdentity(a_playerRaceEditorId);
        const std::string playerRaceLower = Detail::ToLower(a_playerRaceEditorId);
        const std::string presetTextLower = Detail::ToLower(a_presetFace.editorId) + " " + Detail::ToLower(a_presetFace.fullName);
        const std::string presetPrefix = Detail::HeadPrefix(Detail::ToLower(a_presetFace.editorId));

        const bool presetFitsExact =
            a_presetFace.formId != 0 &&
            a_presetFace.matchesSex &&
            a_presetFace.validForRace &&
            !Detail::ContainsKnownOtherRace(presetTextLower, raceId.token) &&
            !Detail::HasSpecialVariantTag(presetTextLower, playerRaceLower);

        if (presetFitsExact && Detail::HasVampireTag(presetTextLower) == raceId.vampire) {
            return a_presetFace.formId;
        }

        // Look for a better same-plugin sibling matching race + sex + vampire state (e.g. 00KLH_FemaleHeadBreton).
        std::uint32_t bestId = 0;
        int           bestScore = 0;
        std::size_t   bestEdidLen = std::string::npos;

        for (const auto& candidate : a_candidates) {
            if (candidate.formId == 0 || !candidate.playable || candidate.extraPart || !candidate.matchesSex || !candidate.validForRace) {
                continue;
            }
            if (!a_presetFace.plugin.empty() && !Detail::EqualsIgnoreCase(candidate.plugin, a_presetFace.plugin)) {
                continue;
            }

            const std::string edidLower = Detail::ToLower(candidate.editorId);
            const std::string textLower = edidLower + " " + Detail::ToLower(candidate.fullName);
            int               score = 0;

            if (!raceId.token.empty()) {
                if (Detail::ContainsToken(textLower, raceId.token)) {
                    score += 100;
                } else {
                    continue;
                }
            }

            if (Detail::HasVampireTag(textLower) == raceId.vampire) {
                score += 50;
            } else {
                score -= 50;
            }

            if (Detail::HasSpecialVariantTag(textLower, playerRaceLower)) {
                score -= 40;
            }

            if (!presetPrefix.empty() && Detail::HeadPrefix(edidLower) == presetPrefix) {
                score += 25;
            }

            const bool better =
                score > bestScore ||
                (score == bestScore && bestId != 0 &&
                    ((candidate.formId == a_presetFace.formId && bestId != a_presetFace.formId) ||
                     (candidate.formId != a_presetFace.formId && bestId != a_presetFace.formId &&
                      candidate.editorId.size() < bestEdidLen)));

            if (better) {
                bestId = candidate.formId;
                bestScore = score;
                bestEdidLen = candidate.editorId.size();
            }
        }

        if (bestScore > 0 && bestId != 0) {
            return bestId;
        }
        if (presetFitsExact) {
            return a_presetFace.formId;
        }
        if (a_presetFace.formId != 0 && a_presetFace.validForRace && a_presetFace.matchesSex) {
            return a_presetFace.formId;
        }
        return 0;
    }

    // Normalizes character weight to an exact integer in [0, 100] (prevents float truncation like 59.999996 -> 59).
    [[nodiscard]] inline double NormalizeWeight(double a_weight)
    {
        if (!std::isfinite(a_weight)) {
            return 50.0;
        }
        return std::round(std::clamp(a_weight, 0.0, 100.0));
    }

    // Maps an integer weight [0, 100] onto a slider range (either 0..1 normalized or 0..100 raw).
    [[nodiscard]] inline double WeightSliderPosition(double a_weight, double a_sliderMin, double a_sliderMax)
    {
        const double exact = NormalizeWeight(a_weight);
        const double mapped = a_sliderMax <= 1.5 ? exact / 100.0 : exact;
        return std::clamp(mapped, a_sliderMin, a_sliderMax);
    }

    // Converts a slider position (0..1 or 0..100) back to an exact integer weight [0, 100].
    [[nodiscard]] inline double WeightFromSlider(double a_position, double a_sliderMax)
    {
        const double scaled = a_sliderMax <= 1.5 ? a_position * 100.0 : a_position;
        return NormalizeWeight(scaled);
    }

    // True when a_text has a non-empty stem and a case-insensitive ".jslot" extension.
    [[nodiscard]] inline bool IsJslotName(std::string_view a_text)
    {
        constexpr std::string_view kExtension = ".jslot";
        if (a_text.size() <= kExtension.size()) {
            return false;
        }
        const auto tail = a_text.substr(a_text.size() - kExtension.size());
        return Detail::EqualsIgnoreCase(tail, kExtension);
    }

    // Validates and normalizes a preset path relative to Data\SKSE\Plugins\CharGen\Presets.
    // Converts '\' to '/', rejects absolute paths, drive prefixes, control/invalid chars, empty
    // segments, '.' / '..' traversal segments, and non-.jslot filenames.
    [[nodiscard]] inline std::optional<std::string> NormalizePresetRelativePath(std::string_view a_path)
    {
        if (a_path.empty()) {
            return std::nullopt;
        }
        std::string norm;
        norm.reserve(a_path.size());
        for (const char ch : a_path) {
            const auto u = static_cast<unsigned char>(ch);
            if (u < 0x20 || std::string_view{ ":*?\"<>|" }.find(ch) != std::string_view::npos) {
                return std::nullopt;
            }
            norm.push_back(ch == '\\' ? '/' : ch);
        }
        if (norm.front() == '/' || norm.back() == '/') {
            return std::nullopt;
        }
        std::size_t start = 0;
        while (start < norm.size()) {
            const std::size_t slash = norm.find('/', start);
            const std::string_view segment = slash == std::string_view::npos
                                                 ? std::string_view{ norm }.substr(start)
                                                 : std::string_view{ norm }.substr(start, slash - start);
            if (segment.empty() || segment == "." || segment == "..") {
                return std::nullopt;
            }
            if (slash == std::string_view::npos) {
                if (!IsJslotName(segment)) {
                    return std::nullopt;
                }
                break;
            }
            start = slash + 1;
        }
        return norm;
    }

    [[nodiscard]] inline std::string PresetFolderOf(std::string_view a_relPath)
    {
        const auto slash = a_relPath.find_last_of("/\\");
        return slash == std::string_view::npos ? std::string{} : std::string{ a_relPath.substr(0, slash) };
    }

    [[nodiscard]] inline std::string PresetLeafOf(std::string_view a_relPath)
    {
        const auto slash = a_relPath.find_last_of("/\\");
        return slash == std::string_view::npos ? std::string{ a_relPath } : std::string{ a_relPath.substr(slash + 1) };
    }

    [[nodiscard]] inline std::string ToWindowsRelativePath(std::string_view a_relPath)
    {
        std::string out{ a_relPath };
        std::ranges::replace(out, '/', '\\');
        return out;
    }

    // Best-effort playable race EditorID hint inferred from a face headpart's EditorID (e.g.
    // "00KLH_FemaleHeadDarkElf" -> "DarkElfRace", "FemaleHeadDunmer" -> "DarkElfRace"). Empty when generic.
    [[nodiscard]] inline std::string_view RaceHintFromEditorId(std::string_view a_editorId)
    {
        if (a_editorId.empty()) {
            return {};
        }
        const std::string lower = Detail::ToLower(a_editorId);
        static constexpr std::pair<std::string_view, std::string_view> kHints[]{
            { "darkelf", "DarkElfRace" },
            { "dunmer", "DarkElfRace" },
            { "highelf", "HighElfRace" },
            { "altmer", "HighElfRace" },
            { "woodelf", "WoodElfRace" },
            { "bosmer", "WoodElfRace" },
            { "redguard", "RedguardRace" },
            { "imperial", "ImperialRace" },
            { "khajiit", "KhajiitRace" },
            { "argonian", "ArgonianRace" },
            { "breton", "BretonRace" },
            { "orsimer", "OrcRace" },
            { "nord", "NordRace" },
            { "orc", "OrcRace" },
        };
        for (const auto& [token, raceEdid] : kHints) {
            if (lower.find(token) != std::string::npos) {
                return raceEdid;
            }
        }
        return {};
    }
}
