#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/Settings.h"

// What the saved games' own files tell of them, for the lists of saves (Listing.h: the Journal's and the main
// menu's). The game fills a row of such a list with the save's place and number alone, and reads the rest (the
// character, the level, the time played, the screenshot) for one save at a time, when asked. Here every row
// is told at once by the name of its save's file, which the game writes the character and level into, and one
// save's screenshot is read from its file for the page to show.
//
// All but the last five functions have no game in them, so that the unit tests can build them (as
// core/HudModes.h); those five are the game's side (Saves.cpp).
namespace Lodestar::Saves
{
    enum class Kind
    {
        kSave,   // the player's: "Save22_..."
        kAuto,   // the game's: "Autosave1_..."
        kQuick,  // "Quicksave0_..."
    };

    // What the name of a save's file tells.
    struct Named
    {
        Kind          kind;
        std::uint32_t number;   // the save's among the character's, which the list shows for a save of the player's
        std::string   name;     // the character's, in the game's own bytes
        std::uint32_t level;
        std::uint32_t minutes;  // played
        std::string   made;     // "YYYYMMDDhhmmss", UTC
        std::uint32_t character = 0;  // the character's id, which every save of one character has; 0 when invalid or 00000000
        bool          hasCharacter = false;  // true when the 8-hex-digit id parsed cleanly (even if 00000000)
    };

    // The whole of a_text as a number.
    [[nodiscard]] inline std::optional<std::uint32_t> Number(std::string_view a_text)
    {
        std::uint32_t number = 0;
        const auto    read = std::from_chars(a_text.data(), a_text.data() + a_text.size(), number);
        return !a_text.empty() && read.ec == std::errc{} && read.ptr == a_text.data() + a_text.size() ? std::optional{ number } : std::nullopt;
    }

    // A save's file is named by the game (SE and AE), with or without its ".ess":
    //   Save22_F1AE59CF_0_56756C6B7573_WhiterunBreezehome_000009_20261121201327_1_1
    // the kind and number, the character's id, a flag, the character's name in hex, the place (an editor id,
    // which may have underscores of its own), the time played (days, two digits of hours, two digits of
    // minutes: DDHHMM), when it was made (UTC), the level, and a last number. All 118 saves of one install had
    // in their names what their headers say. Nothing for a name of another shape (a save named in the console,
    // one of the game before SE).
    [[nodiscard]] inline std::optional<Named> FromName(std::string_view a_file)
    {
        if (a_file.ends_with(".ess")) {
            a_file.remove_suffix(4);
        }
        // Four parts from the left and four from the right: what is left between them is the place.
        std::array<std::string_view, 4> left;
        std::array<std::string_view, 4> right;
        for (auto& part : left) {
            const auto bar = a_file.find('_');
            if (bar == std::string_view::npos) {
                return std::nullopt;
            }
            part = a_file.substr(0, bar);
            a_file.remove_prefix(bar + 1);
        }
        for (auto part = right.rbegin(); part != right.rend(); ++part) {
            const auto bar = a_file.rfind('_');
            if (bar == std::string_view::npos) {
                return std::nullopt;
            }
            *part = a_file.substr(bar + 1);
            a_file = a_file.substr(0, bar);
        }

        Named named{};
        auto  kind = left[0];
        if (kind.starts_with("Autosave")) {
            named.kind = Kind::kAuto;
            kind.remove_prefix(8);
        } else if (kind.starts_with("Quicksave")) {
            named.kind = Kind::kQuick;
            kind.remove_prefix(9);
        } else if (kind.starts_with("Save")) {
            named.kind = Kind::kSave;
            kind.remove_prefix(4);
        } else {
            return std::nullopt;
        }
        const auto number = Number(kind);
        const auto level = Number(right[2]);
        const auto played = right[0];
        const auto days = played.size() >= 6 ? Number(played.substr(0, played.size() - 4)) : std::nullopt;
        const auto hours = played.size() >= 6 ? Number(played.substr(played.size() - 4, 2)) : std::nullopt;
        const auto minutes = played.size() >= 6 ? Number(played.substr(played.size() - 2)) : std::nullopt;
        const auto digits = [](std::string_view a_text) { return a_text.find_first_not_of("0123456789") == std::string_view::npos; };
        if (!number || !level || !days || !hours || !minutes || *hours > 23 || *minutes > 59 || !digits(played) || right[1].size() != 14 ||
            !digits(right[1]) || left[1].size() != 8 || left[3].size() % 2 != 0 || a_file.empty()) {
            return std::nullopt;
        }
        for (std::size_t i = 0; i < left[3].size(); i += 2) {
            std::uint8_t byte = 0;
            const auto   read = std::from_chars(left[3].data() + i, left[3].data() + i + 2, byte, 16);
            if (read.ec != std::errc{} || read.ptr != left[3].data() + i + 2) {
                return std::nullopt;
            }
            named.name.push_back(static_cast<char>(byte));
        }
        // The id is eight hex digits. A name with other text there still tells the rest.
        const auto idRead = std::from_chars(left[1].data(), left[1].data() + left[1].size(), named.character, 16);
        if (idRead.ec == std::errc{} && idRead.ptr == left[1].data() + left[1].size()) {
            named.hasCharacter = true;
        } else {
            named.character = 0;
            named.hasCharacter = false;
        }
        named.number = *number;
        named.level = *level;
        named.minutes = (*days * 24 + *hours) * 60 + *minutes;
        named.made = right[1];
        return named;
    }

    // Whether a save named so can be the save of a row of the movie's list, by what the game puts in the row's
    // "fileNum": the save's number for a save of the player's and "AUTO" for one of the game's (AE 1.6.1170).
    // What it puts there for a quick save is not known: other text, or the quick save's number, pass for one.
    [[nodiscard]] inline bool Fits(const Named& a_named, const Core::Json& a_row)
    {
        const auto number = a_row.find("fileNum");
        if (number == a_row.end()) {
            return false;
        }
        if (number->is_number()) {
            return a_named.kind != Kind::kAuto && number->get<double>() == a_named.number;
        }
        return number->is_string() && a_named.kind == (number->get_ref<const std::string&>() == "AUTO" ? Kind::kAuto : Kind::kQuick);
    }

    // Which way the engine's list of saves runs against the movie's list. The movie's rows are newest first;
    // AE 1.6.1170 has the engine's list the other way, oldest first, while a list of one character's saves is
    // up in the Journal or the main menu (Lodestar.log, 2026-11-25: the rows 25, 24, 22, 17, 3, 2, 1 against
    // the engine's Save1, Save2, Save3, ...). Which way is found from the rows themselves (Tell).
    enum class Order
    {
        kUnknown,   // no row has told yet
        kSame,      // the engine's save a is the list's save a
        kReversed,  // the engine's save a is the list's save (size - 1 - a)
    };

    // The engine's save that is the list's save a_save (the row for a new save left out), the engine's list
    // a_size long and running a_order. Nothing when the engine's list has no such save.
    [[nodiscard]] inline std::optional<std::uint32_t> EngineIndex(std::uint32_t a_save, std::uint32_t a_size, Order a_order)
    {
        if (a_save >= a_size) {
            return std::nullopt;
        }
        return a_order == Order::kReversed ? a_size - 1 - a_save : a_save;
    }

    [[nodiscard]] inline std::optional<std::uint32_t> Minutes(std::string_view a_played);

    // Whether a save named so is the save the game has just read into a row of the movie's list: of the row's
    // kind and number (Fits), and of the character, level and time played the game wrote into the row ("name",
    // "level", "playTime").
    [[nodiscard]] inline bool IsRead(const Named& a_named, const Core::Json& a_row)
    {
        const auto name = a_row.find("name");
        const auto level = a_row.find("level");
        const auto played = a_row.find("playTime");
        if (!Fits(a_named, a_row) || name == a_row.end() || !name->is_string() || level == a_row.end() || !level->is_number() ||
            played == a_row.end() || !played->is_string()) {
            return false;
        }
        const auto minutes = Minutes(played->get_ref<const std::string&>());
        return name->get_ref<const std::string&>() == a_named.name && level->get<double>() == a_named.level && minutes == a_named.minutes;
    }

    // The minutes in a time played as the game writes it in a save's header and for the movie: "hhh.mm.ss".
    [[nodiscard]] inline std::optional<std::uint32_t> Minutes(std::string_view a_played)
    {
        const auto first = a_played.find('.');
        const auto second = a_played.find('.', first == std::string_view::npos ? first : first + 1);
        if (second == std::string_view::npos) {
            return std::nullopt;
        }
        const auto hours = Number(a_played.substr(0, first));
        const auto minutes = Number(a_played.substr(first + 1, second - first - 1));
        return hours && minutes ? std::optional{ *hours * 60 + *minutes } : std::nullopt;
    }

    // What the start of a save's file tells: "TESV_SAVEGAME", the size of the header, the header, and then the
    // screenshot's pixels, row after row from the top, none of it compressed.
    struct Header
    {
        std::uint32_t version;   // 12 for SE and AE, 7 to 9 for the game before them
        std::string   name;      // the character's
        std::uint32_t level;
        std::string   location;  // as the list shows it
        std::string   played;    // "hhh.mm.ss"
        std::string   race;      // the race's editor id
        std::uint16_t sex = 0;   // 0 male, 1 female
        std::uint32_t width;     // the screenshot's
        std::uint32_t height;
        std::uint32_t bytes;     // a pixel: 4 (red, green, blue, alpha) from version 12 on, 3 before
        std::size_t   pixels;    // where the pixels start in the file
    };

    inline constexpr std::string_view kMagic = "TESV_SAVEGAME";
    inline constexpr std::uint32_t    kWidest = 2048;  // a screenshot wider or higher than this is taken for a misread

    // The header of a save's file from the file's first bytes (a_file may end anywhere after the header).
    // Nothing unless every field is there and the header ends where its size says: a file that is read wrong
    // must tell nothing. The fields, in the file's order: the version, the save's number, the character's
    // name, the level, the place, the time played, the race, the sex (2 bytes), the experience and the
    // experience the next level needs (floats), the time of saving (8 bytes), the screenshot's width and
    // height, and from version 12 on how the rest of the file is compressed (2 bytes). A text is its length
    // in 2 bytes and its bytes; numbers are 4 bytes, low byte first.
    [[nodiscard]] inline std::optional<Header> ReadHeader(std::span<const std::uint8_t> a_file)
    {
        std::size_t at = 0;
        bool        cut = false;
        const auto  number = [&](std::size_t a_size) {
            std::uint32_t value = 0;
            if (a_file.size() - at < a_size) {
                cut = true;
                at = a_file.size();
                return value;
            }
            for (std::size_t i = 0; i < a_size; ++i) {
                value |= static_cast<std::uint32_t>(a_file[at + i]) << (8 * i);
            }
            at += a_size;
            return value;
        };
        const auto text = [&] {
            const std::size_t size = number(2);
            if (a_file.size() - at < size) {
                cut = true;
                at = a_file.size();
                return std::string{};
            }
            std::string value(reinterpret_cast<const char*>(a_file.data()) + at, size);
            at += size;
            return value;
        };

        if (a_file.size() < kMagic.size() || std::string_view{ reinterpret_cast<const char*>(a_file.data()), kMagic.size() } != kMagic) {
            return std::nullopt;
        }
        at = kMagic.size();
        const std::size_t size = number(4);
        const auto        start = at;

        Header header{};
        header.version = number(4);
        number(4);  // the save's number, which is not always the one in the file's name
        header.name = text();
        header.level = number(4);
        header.location = text();
        header.played = text();
        header.race = text();
        header.sex = static_cast<std::uint16_t>(number(2));
        number(4);
        number(4);
        number(4);
        number(4);
        header.width = number(4);
        header.height = number(4);
        if (header.version >= 12) {
            number(2);
        }
        header.bytes = header.version >= 12 ? 4 : 3;
        header.pixels = at;
        if (cut || at - start != size || header.width == 0 || header.height == 0 || header.width > kWidest || header.height > kWidest) {
            return std::nullopt;
        }
        return header;
    }

    // A picture: red, green, blue for every pixel, row after row from the top.
    struct Picture
    {
        std::uint32_t             width = 0;
        std::uint32_t             height = 0;
        std::vector<std::uint8_t> rgb;
    };

    // A save's screenshot made no wider than a_widest: each pixel is the mean of a square of the screenshot's,
    // the squares as small as will do (a screenshot that is narrow enough is copied). a_bytes is the bytes of
    // a pixel, of which the first three are red, green and blue. Empty when a_pixels is not all of it.
    [[nodiscard]] inline Picture Shrunk(std::span<const std::uint8_t> a_pixels, std::uint32_t a_width, std::uint32_t a_height, std::uint32_t a_bytes,
        std::uint32_t a_widest)
    {
        Picture picture;
        if (a_width == 0 || a_height == 0 || a_bytes < 3 || a_widest == 0 || a_pixels.size() / a_bytes / a_width < a_height) {
            return picture;
        }
        const auto side = (a_width + a_widest - 1) / a_widest;
        picture.width = a_width / side;
        picture.height = a_height / side;
        picture.rgb.reserve(std::size_t{ picture.width } * picture.height * 3);
        for (std::uint32_t y = 0; y < picture.height; ++y) {
            for (std::uint32_t x = 0; x < picture.width; ++x) {
                std::uint32_t sum[3]{};
                for (std::uint32_t dy = 0; dy < side; ++dy) {
                    const auto* pixel = a_pixels.data() + (std::size_t{ y * side + dy } * a_width + x * side) * a_bytes;
                    for (std::uint32_t dx = 0; dx < side; ++dx, pixel += a_bytes) {
                        sum[0] += pixel[0];
                        sum[1] += pixel[1];
                        sum[2] += pixel[2];
                    }
                }
                for (const auto colour : sum) {
                    picture.rgb.push_back(static_cast<std::uint8_t>(colour / (side * side)));
                }
            }
        }
        if (picture.height == 0) {
            picture = {};
        }
        return picture;
    }

    // A picture as a PNG file, its pixels stored as they are (nothing here can compress): 8 bits a colour, no
    // alpha. PNG because every page host decodes it.
    [[nodiscard]] inline std::string Png(const Picture& a_picture)
    {
        static constexpr auto kCrc = [] {
            std::array<std::uint32_t, 256> table{};
            for (std::uint32_t i = 0; i < 256; ++i) {
                auto crc = i;
                for (int bit = 0; bit < 8; ++bit) {
                    crc = crc & 1 ? 0xEDB88320u ^ (crc >> 1) : crc >> 1;
                }
                table[i] = crc;
            }
            return table;
        }();
        const auto big = [](std::string& a_to, std::uint32_t a_value) {
            for (int shift = 24; shift >= 0; shift -= 8) {
                a_to.push_back(static_cast<char>(a_value >> shift));
            }
        };

        std::string png{ "\x89PNG\r\n\x1a\n", 8 };
        // A chunk: the size of its data, its name and data, and the CRC-32 of the name and data.
        const auto chunk = [&](std::string_view a_name, std::string_view a_data) {
            big(png, static_cast<std::uint32_t>(a_data.size()));
            const auto from = png.size();
            png += a_name;
            png += a_data;
            std::uint32_t crc = 0xFFFFFFFFu;
            for (auto i = from; i < png.size(); ++i) {
                crc = kCrc[(crc ^ static_cast<std::uint8_t>(png[i])) & 0xFF] ^ (crc >> 8);
            }
            big(png, ~crc);
        };

        std::string head;
        big(head, a_picture.width);
        big(head, a_picture.height);
        head += std::string_view{ "\x08\x02\x00\x00\x00", 5 };  // 8 bits, red green blue, deflate, no filter set, not interlaced
        chunk("IHDR", head);

        // The rows, each after a 0 (no filter), as a zlib stream of stored blocks of at most 65535 bytes: each
        // block is a byte that says whether it is the last, its size and the size's complement (low byte
        // first), and the bytes. The stream ends with the Adler-32 of the rows.
        const std::size_t row = std::size_t{ a_picture.width } * 3;
        if (a_picture.rgb.empty() || a_picture.rgb.size() != row * a_picture.height) {
            return {};
        }
        std::string rows;
        rows.reserve((row + 1) * a_picture.height);
        for (std::uint32_t y = 0; y < a_picture.height; ++y) {
            rows.push_back('\0');
            rows.append(reinterpret_cast<const char*>(a_picture.rgb.data()) + y * row, row);
        }
        std::string data{ "\x78\x01", 2 };
        std::size_t at = 0;
        do {
            const auto size = (std::min)(rows.size() - at, std::size_t{ 65535 });
            data.push_back(at + size == rows.size() ? '\x01' : '\x00');
            data.push_back(static_cast<char>(size));
            data.push_back(static_cast<char>(size >> 8));
            data.push_back(static_cast<char>(~size));
            data.push_back(static_cast<char>(~size >> 8));
            data.append(rows, at, size);
            at += size;
        } while (at < rows.size());
        std::uint32_t low = 1;
        std::uint32_t high = 0;
        for (const auto byte : rows) {
            low = (low + static_cast<std::uint8_t>(byte)) % 65521;
            high = (high + low) % 65521;
        }
        big(data, high << 16 | low);
        chunk("IDAT", data);
        chunk("IEND", {});
        return png;
    }

    // Bytes as base64 text, for a data: URL.
    [[nodiscard]] inline std::string Base64(std::string_view a_bytes)
    {
        static constexpr std::string_view kDigits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string                       text;
        text.reserve((a_bytes.size() + 2) / 3 * 4);
        for (std::size_t i = 0; i < a_bytes.size(); i += 3) {
            const auto    left = a_bytes.size() - i;
            std::uint32_t three = static_cast<std::uint8_t>(a_bytes[i]) << 16;
            three |= left > 1 ? static_cast<std::uint8_t>(a_bytes[i + 1]) << 8 : 0;
            three |= left > 2 ? static_cast<std::uint8_t>(a_bytes[i + 2]) : 0;
            text.push_back(kDigits[three >> 18]);
            text.push_back(kDigits[(three >> 12) & 63]);
            text.push_back(left > 1 ? kDigits[(three >> 6) & 63] : '=');
            text.push_back(left > 2 ? kDigits[three & 63] : '=');
        }
        return text;
    }

    // A save as a row for a page, from its file alone: { "text" (the place), "file": { "name", "level",
    // "played" (minutes), "saved" } }, as the rows of a list of saves have them. What the file's name tells
    // when it tells anything (a_named), and otherwise what the header says, which has no time of saving.
    // a_saved is when the save was made as the page shows it, for a_named.
    [[nodiscard]] inline Core::Json RowOf(const Header& a_header, const std::optional<Named>& a_named, std::string_view a_saved)
    {
        Core::Json file{ { "name", a_named ? a_named->name : a_header.name }, { "level", a_named ? a_named->level : a_header.level } };
        if (a_named) {
            file["played"] = a_named->minutes;
            file["saved"] = a_saved;
        } else if (const auto minutes = Minutes(a_header.played)) {
            file["played"] = *minutes;
        }
        return { { "text", a_header.location }, { "file", std::move(file) } };
    }

    // Summary of saves on disk for one character, keyed by the character ID parsed from save filenames.
    struct CharacterStat
    {
        std::uint32_t id = 0;
        std::uint32_t count = 0;
        std::int64_t  newestTick = 0;  // file_time_type::duration::rep (matches Saves::Last ordering)
        std::string   newestMade;      // "YYYYMMDDhhmmss" UTC tie-breaker
    };

    struct CharacterListSummary
    {
        std::uint32_t              totalSaves = 0;
        std::vector<CharacterStat> stats;
    };

    // Builds the Main Menu character sidebar JSON from the game's PopulateCharacterList rows and disk stats.
    // Strips any "everyone" row ($ShowAllSave / 0xFFFFFFFF / missing id), attaches per-character counts when
    // matched in a_summary, and sorts most-recently-played first.
    [[nodiscard]] inline Core::Json BuildCharacterSidebar(const Core::Json& a_gameRows, const CharacterListSummary& a_summary, bool a_dropEmpty = false)
    {
        struct Entry
        {
            std::uint32_t        id = 0;
            std::string          text;
            const CharacterStat* stat = nullptr;
        };

        std::vector<Entry> entries;
        if (a_gameRows.is_array()) {
            entries.reserve(a_gameRows.size());
            for (const auto& row : a_gameRows) {
                if (!row.is_object()) {
                    continue;
                }
                const auto textIt = row.find("text");
                const std::string text = textIt != row.end() && textIt->is_string() ? textIt->get<std::string>() : std::string{};
                if (text == "$ShowAllSave") {
                    continue;
                }
                const auto idIt = row.find("id");
                if (idIt == row.end() || !idIt->is_number()) {
                    continue;
                }
                const auto rawId = static_cast<std::int64_t>(idIt->get<double>());
                if (rawId < 0 || static_cast<std::uint64_t>(rawId) == 0xFFFFFFFFu || static_cast<std::uint64_t>(rawId) > 0xFFFFFFFFu) {
                    continue;
                }
                const auto id = static_cast<std::uint32_t>(rawId);
                const CharacterStat* matched = nullptr;
                for (const auto& stat : a_summary.stats) {
                    if (stat.id == id) {
                        matched = &stat;
                        break;
                    }
                }
                if (a_dropEmpty && a_summary.totalSaves > 0 && (!matched || matched->count == 0)) {
                    continue;
                }
                entries.push_back(Entry{ id, text, matched });
            }
        }

        std::stable_sort(entries.begin(), entries.end(), [](const Entry& a_lhs, const Entry& a_rhs) {
            const bool lhsHas = a_lhs.stat != nullptr;
            const bool rhsHas = a_rhs.stat != nullptr;
            if (lhsHas != rhsHas) {
                return lhsHas;
            }
            if (!lhsHas) {
                return false;
            }
            if (a_lhs.stat->newestTick != a_rhs.stat->newestTick) {
                return a_lhs.stat->newestTick > a_rhs.stat->newestTick;
            }
            return a_lhs.stat->newestMade > a_rhs.stat->newestMade;
        });

        Core::Json items = Core::Json::array();
        for (const auto& entry : entries) {
            Core::Json item{ { "id", entry.id }, { "text", entry.text } };
            if (entry.stat) {
                item["count"] = entry.stat->count;
            }
            items.push_back(std::move(item));
        }
        return { { "total", a_summary.totalSaves }, { "items", std::move(items) } };
    }

    // The game's side. The first three on the thread a list of saves is kept on (Listing.h), while its menu is
    // up.
    //
    // The rows of the movie's list are taken to be the engine's own list of saves (BGSSaveLoadManager), after
    // the row for a new save when the list is to save in (a_saving), in its order or the other way (Order: AE
    // 1.6.1170 has it oldest first, the movie newest first). Which way is found from the first batch of rows,
    // and none of it is known from the game's code, so it is checked for every row told: the file the engine's
    // list names for the row must be of the kind and number the game wrote into the row ("fileNum"). When one
    // is not, nothing is told of that batch of rows or of the rest of the list.

    // Adds to each of the movie's rows what its save's file name tells: "file": { "name", "level", "played"
    // (minutes), "saved" ("YYYY-MM-DD hh:mm" on this machine's clock) }. a_rows are the rows as the page gets
    // them, from row a_from on; a_total is the saves the game says there are. No file is opened. A row whose
    // save's name tells nothing (see FromName) gets nothing.
    void Tell(Core::Json& a_rows, std::uint32_t a_from, bool a_saving, double a_total);

    // Whether what Tell tells of a row is what the game has read of that row's save: a_detail is the row as
    // the game left it ("name", "level", "playTime"). Says so in the log either way. When it is not, nothing
    // more is told of this list and the page should drop what it was told. True when there is nothing to
    // compare.
    bool Agrees(std::uint32_t a_row, bool a_saving, const Core::Json& a_detail);

    // The screenshot of a row's save, read from the save's file now (the start of the file: the header and the
    // pixels, a quarter of a megabyte for the game's own 320 by 192): { "row", "src", "width", "height" }, "src"
    // a data: URL of a PNG no wider than a_widest. a_entry is the row as the game has just read it ("fileNum",
    // "text", "name", "level", "playTime"). The file is found in the saves' folder by its name (IsRead), the
    // newest when more than one has that name's facts, and its header must name the place the row shows. The
    // engine's own list of saves is not used: it holds every character's saves, oldest first, and the movie's
    // rows are one character's, newest first. Null when no file is surely the row's or it cannot be read.
    [[nodiscard]] Core::Json Shot(std::uint32_t a_row, const Core::Json& a_entry, std::uint32_t a_widest = 320);

    // Asynchronous counterpart to Shot: reads the .ess thumbnail on a single managed worker thread, superseding
    // any earlier pending request for a_channel, and delivers the result back to the game thread via SKSE's task
    // interface.
    void ShotAsync(const void* a_channel, std::uint32_t a_row, Core::Json a_entry, std::function<void(Core::Json)> a_onDone,
        std::uint32_t a_widest = 320);

    // Cancels any pending ShotAsync request for a_channel.
    void CancelShot(const void* a_channel);

    // The save made last, which is the one the main menu's Continue loads: a row as RowOf makes it, with
    // "raceName" when the game knows the race and "shot" ({ "src", "width", "height" }, or null), and in
    // a_character the id of the character whose save it is (0 when its file's name does not tell). Null when
    // there is no save. It is found in the folder of saves by the time its file was written, and read from
    // the file. Any thread.
    [[nodiscard]] Core::Json Last(std::uint32_t& a_character, std::uint32_t a_widest = 320, bool* a_hasCharacter = nullptr);

    // Per-character save counts and recency read from the cached Saves directory index. Any thread.
    [[nodiscard]] CharacterListSummary CharacterStats();

    // Clears the cached directory index and last-save snapshot (call after saving or deleting a save). Any thread.
    void Invalidate();

    // The header of the save whose file in the saves' folder is a_file, with or without its ".ess": the name
    // the game hands SKSE as it starts to load a save (kPreLoadGame). Nothing when there is no such file or it
    // does not start as a save does. Reads the start of one file. Any thread.
    [[nodiscard]] std::optional<Header> HeaderOf(std::string_view a_file);
}
