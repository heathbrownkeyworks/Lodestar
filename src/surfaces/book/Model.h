#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace Lodestar::Book::Model
{
    enum class Kind
    {
        Book,
        Journal,
        Note,
    };

    struct ClassifyInput
    {
        bool             menuIsNote = false;
        bool             isNoteScroll = false;
        bool             teachesSkill = false;
        bool             teachesSpell = false;
        std::uint32_t    pickupSoundFormID = 0;
        std::string_view worldModel;
        std::string_view inventoryModel;
        std::string_view title;
    };

    // Classifies a Skyrim TESObjectBOOK into Book, Journal, or Note (letter/note/bounty/recipe).
    [[nodiscard]] Kind ClassifyBook(const ClassifyInput& a_input);

    // Returns the wire identifier ("book", "journal", "note") for a Kind.
    [[nodiscard]] std::string_view KindName(Kind a_kind);

    // Normalizes text size preference ("sm", "md", "lg"), defaulting to "md".
    [[nodiscard]] std::string NormalizeTextSize(std::string_view a_size);

    // Normalizes paper tone preference ("warm", "night"), defaulting to "warm".
    [[nodiscard]] std::string NormalizePaperTone(std::string_view a_tone);

    // Maps a Skyrim ActorValue index (One-Handed .. Enchanting) to its readable skill name, or empty.
    [[nodiscard]] std::string_view SkillName(std::int32_t a_actorValue);

    // Strips NUL bytes and normalizes line endings while preserving Skyrim book markup tags.
    [[nodiscard]] std::string SanitizeBookText(std::string_view a_raw);

    // Normalizes a Skyrim book <img src='...'> attribute into a safe lowercase backslash path
    // (stripping img:// and leading slashes, rejecting '..' or ':', and returning empty for drop-cap letters).
    [[nodiscard]] std::string NormalizeBookImagePath(std::string_view a_src);

    // Extracts unique normalized non-dropcap image paths in order of appearance from Skyrim book markup.
    // Tolerates single quotes, double quotes, mismatched quotes (e.g. src='..."), and unquoted src values.
    [[nodiscard]] std::vector<std::string> ExtractBookImages(std::string_view a_raw);
}
