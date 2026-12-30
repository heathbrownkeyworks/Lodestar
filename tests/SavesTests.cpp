#include <catch2/catch_test_macros.hpp>

#include "surfaces/saves/Saves.h"

using namespace Lodestar::Saves;
using Lodestar::Core::Json;

namespace
{
    // The start of a save's file as the game writes it: the header's fields, then a_pixels.
    std::vector<std::uint8_t> File(std::uint32_t a_version, std::uint32_t a_width, std::uint32_t a_height, const std::vector<std::uint8_t>& a_pixels)
    {
        std::vector<std::uint8_t> header;
        const auto                number = [&](std::uint64_t a_value, int a_size) {
            for (int i = 0; i < a_size; ++i) {
                header.push_back(static_cast<std::uint8_t>(a_value >> (8 * i)));
            }
        };
        const auto text = [&](std::string_view a_text) {
            number(a_text.size(), 2);
            header.insert(header.end(), a_text.begin(), a_text.end());
        };
        number(a_version, 4);
        number(20, 4);
        text("Lydia");
        number(31, 4);
        text("Temple of Kynareth");
        text("012.34.56");
        text("NordRace");
        number(1, 2);
        number(0, 4);
        number(0, 4);
        number(0x01DD5B0000000000, 8);
        number(a_width, 4);
        number(a_height, 4);
        if (a_version >= 12) {
            number(2, 2);
        }

        std::vector<std::uint8_t> file(kMagic.begin(), kMagic.end());
        for (int i = 0; i < 4; ++i) {
            file.push_back(static_cast<std::uint8_t>(header.size() >> (8 * i)));
        }
        file.insert(file.end(), header.begin(), header.end());
        file.insert(file.end(), a_pixels.begin(), a_pixels.end());
        return file;
    }
}

// The names are of the shape the game gave the 118 saves of one install (AE 1.6.1170), where every name said
// what its file's header says.
TEST_CASE("a save's file name tells the kind, number, character, level, time played and time of saving")
{
    const auto save = FromName("Save22_F1AE59CF_0_4C79646961_WhiterunBreezehome_000009_20261121201327_31_1.ess");
    REQUIRE(save);
    CHECK(save->kind == Kind::kSave);
    CHECK(save->number == 22);
    CHECK(save->name == "Lydia");
    CHECK(save->level == 31);
    CHECK(save->minutes == 9);
    CHECK(save->made == "20261121201327");

    const auto automatic = FromName("Autosave3_4ACC223F_0_4A656E61737361204F662054686520526966_V4Room02_012320_20261116161628_1_1");
    REQUIRE(automatic);
    CHECK(automatic->kind == Kind::kAuto);
    CHECK(automatic->number == 3);
    CHECK(automatic->name == "Jenassa Of The Rif");
    CHECK(automatic->minutes == (1u * 24 + 23) * 60 + 20);  // DDHHMM: 1 day, 23 hours, 20 minutes

    const auto longPlay = FromName("Save963_00000000_1_476F6F626572_DLC1DimHollowCrypt02_101849_20261206151010_10_1");
    REQUIRE(longPlay);
    CHECK(longPlay->name == "Goober");
    CHECK(longPlay->level == 10);
    CHECK(longPlay->minutes == (10u * 24 + 18) * 60 + 49);  // 258h 49m
    CHECK(IsRead(*longPlay, Json{ { "fileNum", 963.0 }, { "name", "Goober" }, { "level", 10.0 }, { "playTime", "258.49.32" } }));

    const auto hundredDays = FromName("Save1_00000000_1_476F6F626572_Tamriel_1000530_20261206151010_10_1");
    REQUIRE(hundredDays);
    CHECK(hundredDays->minutes == (100u * 24 + 5) * 60 + 30);

    const auto quick = FromName("Quicksave0_F1AE59CF_1_4C79646961_Tamriel_000547_20261029015203_7_1.ess");
    REQUIRE(quick);
    CHECK(quick->kind == Kind::kQuick);
    CHECK(quick->level == 7);
}

TEST_CASE("a place with underscores of its own, and a character with no name, are read")
{
    const auto save = FromName("Save4_0A0B0C0D_0_C386_aaa_My_Cell_01_000100_20260101000000_12_1.ess");
    REQUIRE(save);
    CHECK(save->name == "\xC3\x86");
    CHECK(save->level == 12);
    CHECK(save->minutes == 60);

    const auto nameless = FromName("Save1_0A0B0C0D_0__Tamriel_000001_20260101000000_1_1.ess");
    REQUIRE(nameless);
    CHECK(nameless->name.empty());
}

TEST_CASE("a file name of another shape tells nothing")
{
    CHECK_FALSE(FromName(""));
    CHECK_FALSE(FromName("mysave.ess"));
    CHECK_FALSE(FromName("Save 12 - Lydia  Whiterun  01.02.03.ess"));
    CHECK_FALSE(FromName("Save_F1AE59CF_0_4C79646961_Tamriel_000009_20261121201327_1_1.ess"));    // no number
    CHECK_FALSE(FromName("Save22_F1AE59CF_0_4C7964696_Tamriel_000009_20261121201327_1_1.ess"));   // half a byte of name
    CHECK_FALSE(FromName("Save22_F1AE59CF_0_4C79646Z61_Tamriel_000009_20261121201327_1_1.ess"));  // not hex
    CHECK_FALSE(FromName("Save22_F1AE59CF_0_4C79646961_Tamriel_000099_20261121201327_1_1.ess"));  // 99 minutes
    CHECK_FALSE(FromName("Save22_F1AE59CF_0_4C79646961_Tamriel_002400_20261121201327_1_1.ess"));  // 24 hours
    CHECK_FALSE(FromName("Save22_F1AE59CF_0_4C79646961_Tamriel_00009_20261121201327_1_1.ess"));   // short DDHHMM
    CHECK_FALSE(FromName("Save22_F1AE59CF_0_4C79646961_Tamriel_000009_2026112120132_1_1.ess"));   // a short date
    CHECK_FALSE(FromName("Save22_F1AE59CF_0_4C79646961_Tamriel_000009_20261121201327_x_1.ess"));  // no level
    CHECK_FALSE(FromName("Save22_F1AE59_0_4C79646961_Tamriel_000009_20261121201327_1_1.ess"));    // a short id
    CHECK_FALSE(FromName("Backup22_F1AE59CF_0_4C79646961_Tamriel_000009_20261121201327_1_1.ess"));
    CHECK_FALSE(FromName("Save22_F1AE59CF_0_4C79646961_000009_20261121201327_1_1.ess"));  // no place
}

TEST_CASE("a save fits a row of the list by the kind and number the game wrote into the row")
{
    const auto save = *FromName("Save22_F1AE59CF_0_4C79646961_Tamriel_000009_20261121201327_1_1");
    const auto automatic = *FromName("Autosave1_F1AE59CF_0_4C79646961_Tamriel_000009_20261121201327_1_1");
    const auto quick = *FromName("Quicksave0_F1AE59CF_0_4C79646961_Tamriel_000009_20261121201327_1_1");

    CHECK(Fits(save, Json{ { "fileNum", 22.0 }, { "text", "Skyrim" } }));
    CHECK_FALSE(Fits(save, Json{ { "fileNum", 21.0 } }));
    CHECK_FALSE(Fits(save, Json{ { "fileNum", "AUTO" } }));
    CHECK(Fits(automatic, Json{ { "fileNum", "AUTO" } }));
    CHECK_FALSE(Fits(automatic, Json{ { "fileNum", 1.0 } }));
    CHECK_FALSE(Fits(automatic, Json{ { "fileNum", "QUICK" } }));
    CHECK(Fits(quick, Json{ { "fileNum", "QUICK" } }));
    CHECK_FALSE(Fits(quick, Json{ { "fileNum", "AUTO" } }));
    CHECK(Fits(quick, Json{ { "fileNum", 0.0 } }));
    CHECK_FALSE(Fits(quick, Json{ { "fileNum", 22.0 } }));
    CHECK_FALSE(Fits(save, Json{ { "text", "Skyrim" } }));
    CHECK_FALSE(Fits(save, Json{ { "fileNum", true } }));
    CHECK_FALSE(Fits(save, Json{}));
}

TEST_CASE("the list's save is found in the engine's list the same way or the other way, and not past its end")
{
    // AE 1.6.1170: the movie's rows 25, 24, 22, 17, 3, 2, 1 and the engine's Save1, Save2, Save3, Save17, ...
    CHECK(EngineIndex(0, 7, Order::kSame) == 0u);
    CHECK(EngineIndex(6, 7, Order::kSame) == 6u);
    CHECK(EngineIndex(0, 7, Order::kReversed) == 6u);
    CHECK(EngineIndex(6, 7, Order::kReversed) == 0u);
    CHECK(EngineIndex(3, 7, Order::kReversed) == 3u);
    CHECK_FALSE(EngineIndex(7, 7, Order::kSame));
    CHECK_FALSE(EngineIndex(7, 7, Order::kReversed));
    CHECK_FALSE(EngineIndex(0, 0, Order::kReversed));
}

TEST_CASE("a save is the one the game read into a row by its kind, number, character, level and time played")
{
    // Sample save list: row 5 Breezehome, read by the game as Vulkus, level 1, 9 minutes 51 played.
    const auto save = *FromName("Save22_F1AE59CF_0_56756C6B7573_WhiterunBreezehome_000009_20261121201327_1_1.ess");
    const Json read{ { "fileNum", 22.0 }, { "text", "Breezehome" }, { "name", "Vulkus" }, { "level", 1.0 }, { "playTime", "000.09.51" } };
    CHECK(IsRead(save, read));

    auto other = read;
    other["fileNum"] = 23.0;
    CHECK_FALSE(IsRead(save, other));
    other = read;
    other["name"] = "Lydia";
    CHECK_FALSE(IsRead(save, other));
    other = read;
    other["level"] = 2.0;
    CHECK_FALSE(IsRead(save, other));
    other = read;
    other["playTime"] = "000.10.02";
    CHECK_FALSE(IsRead(save, other));
    // A row the game has not read yet has none of these.
    CHECK_FALSE(IsRead(save, Json{ { "fileNum", 22.0 }, { "text", "Breezehome" } }));

    const auto automatic = *FromName("Autosave3_F1AE59CF_0_56756C6B7573_DLC2SolstheimWorld_000013_20261124192154_1_1.ess");
    CHECK(IsRead(automatic, Json{ { "fileNum", "AUTO" }, { "text", "Solstheim" }, { "name", "Vulkus" }, { "level", 1.0 }, { "playTime", "000.13.38" } }));
}

TEST_CASE("the time played as the game writes it gives its minutes")
{
    CHECK(Minutes("000.10.47") == 10u);
    CHECK(Minutes("012.34.56") == 12u * 60 + 34);
    CHECK(Minutes("1234.05.00") == 1234u * 60 + 5);
    CHECK_FALSE(Minutes(""));
    CHECK_FALSE(Minutes("10.47"));
    CHECK_FALSE(Minutes("aaa.10.47"));
}

TEST_CASE("the header of a save of SE or AE is read, and its pixels are four bytes each")
{
    const auto file = File(12, 320, 192, {});
    const auto header = ReadHeader(file);
    REQUIRE(header);
    CHECK(header->version == 12);
    CHECK(header->name == "Lydia");
    CHECK(header->level == 31);
    CHECK(header->location == "Temple of Kynareth");
    CHECK(header->played == "012.34.56");
    CHECK(header->race == "NordRace");
    CHECK(header->sex == 1);
    CHECK(header->width == 320);
    CHECK(header->height == 192);
    CHECK(header->bytes == 4);
    CHECK(header->pixels == file.size());
}

TEST_CASE("the header of a save of the game before SE has no word on compression, and three bytes a pixel")
{
    const auto file = File(9, 256, 192, { 1, 2, 3 });
    const auto header = ReadHeader(file);
    REQUIRE(header);
    CHECK(header->bytes == 3);
    CHECK(header->pixels == file.size() - 3);
}

TEST_CASE("a file that is not a save's, is cut short, or says a wrong size tells nothing")
{
    const auto file = File(12, 320, 192, {});
    CHECK_FALSE(ReadHeader({}));
    bool none = true;
    for (std::size_t size = 0; size < file.size(); ++size) {
        none = none && !ReadHeader(std::span{ file }.first(size));
    }
    CHECK(none);

    auto other = file;
    other[0] = 'X';
    CHECK_FALSE(ReadHeader(other));

    auto longer = file;
    ++longer[kMagic.size()];  // the header says it is a byte longer than its fields are
    longer.push_back(0);
    CHECK_FALSE(ReadHeader(longer));

    CHECK_FALSE(ReadHeader(File(12, 0, 192, {})));
    CHECK_FALSE(ReadHeader(File(12, 320, kWidest + 1, {})));
    CHECK(ReadHeader(File(12, kWidest, kWidest, {})));
}

TEST_CASE("a screenshot that is narrow enough is copied without its alpha")
{
    const std::vector<std::uint8_t> pixels{ 1, 2, 3, 255, 4, 5, 6, 255, 7, 8, 9, 255, 10, 11, 12, 255 };
    const auto                      picture = Shrunk(pixels, 2, 2, 4, 2);
    CHECK(picture.width == 2);
    CHECK(picture.height == 2);
    CHECK(picture.rgb == std::vector<std::uint8_t>{ 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 });
}

TEST_CASE("a wider screenshot is shrunk by whole squares to their mean")
{
    // 4 by 2, three bytes a pixel: the left square is 10s and 30s, the right one 100s.
    const std::vector<std::uint8_t> pixels{
        10, 10, 10, 30, 30, 30, 100, 100, 100, 100, 100, 100,  //
        30, 30, 30, 10, 10, 10, 100, 100, 100, 100, 100, 100,  //
    };
    const auto picture = Shrunk(pixels, 4, 2, 3, 2);
    CHECK(picture.width == 2);
    CHECK(picture.height == 1);
    CHECK(picture.rgb == std::vector<std::uint8_t>{ 20, 20, 20, 100, 100, 100 });

    // 5 wide into at most 2: squares of 3, and the columns left over are dropped.
    const std::vector<std::uint8_t> wide(5 * 3 * 3, 60);
    const auto                      narrow = Shrunk(wide, 5, 3, 3, 2);
    CHECK(narrow.width == 1);
    CHECK(narrow.height == 1);
    CHECK(narrow.rgb == std::vector<std::uint8_t>{ 60, 60, 60 });
}

TEST_CASE("pixels that are not all there, or a picture too flat to shrink, give no picture")
{
    const std::vector<std::uint8_t> pixels(2 * 2 * 4 - 1, 0);
    CHECK(Shrunk(pixels, 2, 2, 4, 2).rgb.empty());
    CHECK(Shrunk({}, 0, 0, 4, 320).rgb.empty());
    const std::vector<std::uint8_t> flat(8 * 1 * 3, 0);
    CHECK(Shrunk(flat, 8, 1, 3, 2).width == 0);
    CHECK(Png({}).empty());
}

TEST_CASE("a picture is a PNG whose stored rows are the picture's")
{
    // 300 by 80 makes more rows than one stored block holds.
    Picture picture{ 300, 80, {} };
    for (std::uint32_t i = 0; i < 300 * 80 * 3; ++i) {
        picture.rgb.push_back(static_cast<std::uint8_t>(i * 7 + i / 300));
    }
    const auto png = Png(picture);
    const auto byte = [&](std::size_t a_at) { return static_cast<std::uint32_t>(static_cast<std::uint8_t>(png[a_at])); };
    const auto big = [&](std::size_t a_at) { return byte(a_at) << 24 | byte(a_at + 1) << 16 | byte(a_at + 2) << 8 | byte(a_at + 3); };

    REQUIRE(png.size() > 8 + 25);
    CHECK(png.substr(0, 8) == std::string{ "\x89PNG\r\n\x1a\n", 8 });
    CHECK(big(8) == 13);
    CHECK(png.substr(12, 4) == "IHDR");
    CHECK(big(16) == 300);
    CHECK(big(20) == 80);
    CHECK(png.substr(24, 5) == std::string{ "\x08\x02\x00\x00\x00", 5 });
    // The CRC-32 of an IHDR for 300 by 80, as Python's zlib.crc32 gives it.
    CHECK(big(29) == 0x2C88DF2C);

    // The CRC-32 of "IEND" with no data is the same in every PNG.
    CHECK(png.substr(png.size() - 12, 8) == std::string{ "\0\0\0\0IEND", 8 });
    CHECK(big(png.size() - 4) == 0xAE426082);

    const std::size_t size = big(33);
    CHECK(png.substr(37, 4) == "IDAT");
    REQUIRE(41 + size + 4 + 12 == png.size());
    CHECK(byte(41) == 0x78);
    CHECK(byte(42) == 0x01);
    std::string rows;
    std::size_t at = 43;
    for (bool last = false; !last;) {
        last = byte(at) == 1;
        const std::size_t block = byte(at + 1) | byte(at + 2) << 8;
        CHECK((byte(at + 3) | byte(at + 4) << 8) == (~block & 0xFFFF));
        rows += png.substr(at + 5, block);
        at += 5 + block;
    }
    CHECK(at + 4 == 41 + size);  // the Adler-32 is what is left
    REQUIRE(rows.size() == (300 * 3 + 1) * 80);
    bool same = true;
    for (std::size_t y = 0; y < 80; ++y) {
        same = same && rows[y * 901] == 0;
        for (std::size_t x = 0; x < 900; ++x) {
            same = same && picture.rgb[y * 900 + x] == static_cast<std::uint8_t>(rows[y * 901 + 1 + x]);
        }
    }
    CHECK(same);
}

TEST_CASE("the smallest PNG holds the stored stream zlib itself writes for a black pixel")
{
    // zlib.compress(b'\0\0\0\0', 0) is 78 01 01 04 00 fb ff 00 00 00 00 00 04 00 01.
    const auto png = Png(Picture{ 1, 1, { 0, 0, 0 } });
    REQUIRE(png.size() == 8 + 25 + 12 + 15 + 12);
    CHECK(png.substr(41, 15) == std::string{ "\x78\x01\x01\x04\x00\xfb\xff\x00\x00\x00\x00\x00\x04\x00\x01", 15 });
}

TEST_CASE("bytes become base64 text")
{
    CHECK(Base64("") == "");
    CHECK(Base64("f") == "Zg==");
    CHECK(Base64("fo") == "Zm8=");
    CHECK(Base64("foo") == "Zm9v");
    CHECK(Base64("foobar") == "Zm9vYmFy");
    CHECK(Base64(std::string{ "\xff\xfe\x00", 3 }) == "//4A");
}

TEST_CASE("a save's file name tells whose save it is, by the character's id")
{
    const auto save = FromName("Save22_F1AE59CF_0_4C79646961_WhiterunBreezehome_000009_20261121201327_31_1.ess");
    REQUIRE(save);
    CHECK(save->character == 0xF1AE59CFu);
    const auto other = FromName("Autosave3_4ACC223F_0_4A656E61737361_V4Room02_012320_20261116161628_1_1");
    REQUIRE(other);
    CHECK(other->character == 0x4ACC223Fu);

    // An id that is not a number tells no character, and the rest of the name is still read.
    const auto odd = FromName("Save22_F1AE59CX_0_4C79646961_Tamriel_000009_20261121201327_31_1.ess");
    REQUIRE(odd);
    CHECK(odd->character == 0u);
    CHECK_FALSE(odd->hasCharacter);
    CHECK(odd->name == "Lydia");

    // ISS-0097: valid hex id 00000000 is distinguished from an invalid id (hasCharacter == true).
    const auto zeroId = FromName("Save284_00000000_0_476F6F626572_ThalmorEmbassy01_132153_20261229042041_12_1.ess");
    REQUIRE(zeroId);
    CHECK(zeroId->character == 0u);
    CHECK(zeroId->hasCharacter);
    CHECK(zeroId->name == "Goober");
    CHECK(zeroId->level == 12u);
}

TEST_CASE("a save is a row for a page by its file's name, and by its header when the name tells nothing")
{
    const auto header = ReadHeader(File(12, 320, 192, {}));
    REQUIRE(header);

    const auto named = FromName("Save22_F1AE59CF_0_4C79646961_WhiterunBreezehome_000009_20261121201327_31_1.ess");
    const auto row = RowOf(*header, named, "2026-11-21 20:13");
    CHECK(row["text"] == "Temple of Kynareth");
    CHECK(row["file"]["name"] == "Lydia");
    CHECK(row["file"]["level"] == 31);
    CHECK(row["file"]["played"] == 9);
    CHECK(row["file"]["saved"] == "2026-11-21 20:13");

    // A save named in the console: the header's character, level and time played, and no time of saving.
    const auto plain = RowOf(*header, std::nullopt, "");
    CHECK(plain["text"] == "Temple of Kynareth");
    CHECK(plain["file"]["name"] == "Lydia");
    CHECK(plain["file"]["level"] == 31);
    CHECK(plain["file"]["played"] == 12 * 60 + 34);
    CHECK_FALSE(plain["file"].contains("saved"));
}

TEST_CASE("character sidebar strips everyone rows, attaches counts, sorts newest first, and drops empty after delete")
{
    const Json gameRows = Json::array({
        { { "text", "$ShowAllSave" }, { "id", 4294967295.0 }, { "flags", 4294967295.0 } },
        { { "text", "UnnamedAll" } },
        { { "text", "Rowan" }, { "id", 0x11111111 } },
        { { "text", "Averie" }, { "id", 0x22222222 } },
        { { "text", "Averie" }, { "id", 0x33333333 } },
        { { "text", "ConsoleChar" }, { "id", 0x44444444 } },
        { { "text", "Myra" }, { "id", 0x55555555 } },
    });

    CharacterListSummary summary;
    summary.totalSaves = 25;
    summary.stats = {
        { 0x11111111u, 5, 200, "20261220120000" },
        { 0x22222222u, 18, 500, "20261221120000" },
        { 0x33333333u, 1, 500, "20261221180000" },  // same tick, newer made timestamp -> before 0x22222222
        { 0x55555555u, 0, 100, "20261219120000" },
    };

    const auto sidebar = BuildCharacterSidebar(gameRows, summary, false);
    CHECK(sidebar["total"] == 25);
    REQUIRE(sidebar["items"].size() == 5);
    CHECK(sidebar["items"][0] == Json{ { "id", 0x33333333u }, { "text", "Averie" }, { "count", 1 } });
    CHECK(sidebar["items"][1] == Json{ { "id", 0x22222222u }, { "text", "Averie" }, { "count", 18 } });
    CHECK(sidebar["items"][2] == Json{ { "id", 0x11111111u }, { "text", "Rowan" }, { "count", 5 } });
    CHECK(sidebar["items"][3] == Json{ { "id", 0x55555555u }, { "text", "Myra" }, { "count", 0 } });
    CHECK(sidebar["items"][4] == Json{ { "id", 0x44444444u }, { "text", "ConsoleChar" } });
    CHECK_FALSE(sidebar["items"][4].contains("count"));

    const auto pruned = BuildCharacterSidebar(gameRows, summary, true);
    CHECK(pruned["total"] == 25);
    REQUIRE(pruned["items"].size() == 3);
    CHECK(pruned["items"][0]["id"] == 0x33333333u);
    CHECK(pruned["items"][1]["id"] == 0x22222222u);
    CHECK(pruned["items"][2]["id"] == 0x11111111u);
}

TEST_CASE("character sidebar preserves game order when recency ties and handles missing disk stats")
{
    const Json gameRows = Json::array({
        { { "text", "First" }, { "id", 0x0A } },
        { { "text", "Second" }, { "id", 0x0B } },
        { { "text", "Third" }, { "id", 0x0C } },
    });

    CharacterListSummary empty;
    const auto           noStats = BuildCharacterSidebar(gameRows, empty, false);
    CHECK(noStats["total"] == 0);
    REQUIRE(noStats["items"].size() == 3);
    CHECK(noStats["items"][0]["text"] == "First");
    CHECK(noStats["items"][1]["text"] == "Second");
    CHECK(noStats["items"][2]["text"] == "Third");

    // When totalSaves is 0, a_dropEmpty does not wipe entries.
    CHECK(BuildCharacterSidebar(gameRows, empty, true)["items"].size() == 3);

    CharacterListSummary tied;
    tied.totalSaves = 2;
    tied.stats = {
        { 0x0Bu, 1, 100, "20261201000000" },
        { 0x0Cu, 1, 100, "20261201000000" },
    };
    const auto ordered = BuildCharacterSidebar(gameRows, tied, false);
    REQUIRE(ordered["items"].size() == 3);
    CHECK(ordered["items"][0]["text"] == "Second");
    CHECK(ordered["items"][1]["text"] == "Third");
    CHECK(ordered["items"][2]["text"] == "First");
}

TEST_CASE("character sidebar keeps id 0 rows and attaches counts from disk stats (ISS-0097)")
{
    const Json gameRows = Json::array({
        { { "text", "$ShowAllSave" }, { "id", 4294967295.0 }, { "flags", 4294967295.0 } },
        { { "text", "Goober" }, { "id", 0 } },
    });
    CharacterListSummary summary;
    summary.totalSaves = 54;
    summary.stats = {
        { 0u, 54, 900, "20261229042041" },
    };
    const auto sidebar = BuildCharacterSidebar(gameRows, summary, false);
    CHECK(sidebar["total"] == 54);
    REQUIRE(sidebar["items"].size() == 1);
    CHECK(sidebar["items"][0] == Json{ { "id", 0u }, { "text", "Goober" }, { "count", 54 } });
}
