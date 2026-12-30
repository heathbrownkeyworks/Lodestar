#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <vector>

#include "core/CompatRules.h"

using namespace Lodestar::Core::Compat;

namespace
{
    std::vector<std::uint8_t> MakeTes4Header(std::string_view a_author)
    {
        std::vector<std::uint8_t> body;
        // HEDR subrecord (12 bytes)
        body.insert(body.end(), { 'H', 'E', 'D', 'R', 12, 0 });
        body.insert(body.end(), 12, 0);
        // CNAM subrecord (author + NUL)
        const auto cnamSize = static_cast<std::uint16_t>(a_author.size() + 1);
        body.insert(body.end(), { 'C', 'N', 'A', 'M', static_cast<std::uint8_t>(cnamSize & 0xFF), static_cast<std::uint8_t>(cnamSize >> 8) });
        body.insert(body.end(), a_author.begin(), a_author.end());
        body.push_back(0);

        std::vector<std::uint8_t> out(24, 0);
        out[0] = 'T';
        out[1] = 'E';
        out[2] = 'S';
        out[3] = '4';
        const auto dataSize = static_cast<std::uint32_t>(body.size());
        out[4] = static_cast<std::uint8_t>(dataSize & 0xFF);
        out[5] = static_cast<std::uint8_t>((dataSize >> 8) & 0xFF);
        out[6] = static_cast<std::uint8_t>((dataSize >> 16) & 0xFF);
        out[7] = static_cast<std::uint8_t>((dataSize >> 24) & 0xFF);
        out.insert(out.end(), body.begin(), body.end());
        return out;
    }
}

TEST_CASE("compat: clean Lodestar setup produces no warnings")
{
    Environment env;
    env.skyuiStandInPlugin = true;
    const auto warnings = Evaluate(env);
    CHECK(warnings.empty());
    CHECK(ToJson(warnings).empty());
}

TEST_CASE("compat: full SkyUI plugin and BSA are flagged as an error")
{
    Environment env;
    env.skyuiStandInPlugin = true;
    env.skyuiFullPlugin = true;
    env.skyuiBsaPresent = true;
    const auto warnings = Evaluate(env);
    REQUIRE(warnings.size() == 1);
    CHECK(warnings[0].id == "skyui");
    CHECK(warnings[0].severity == "error");
    CHECK(warnings[0].detail.find("SkyUI_SE.bsa") != std::string::npos);
}

TEST_CASE("compat: SkyUI BSA alone (even when Lodestar stand-in ESP wins) is flagged")
{
    Environment env;
    env.skyuiStandInPlugin = true;
    env.skyuiBsaPresent = true;
    const auto warnings = Evaluate(env);
    REQUIRE(warnings.size() == 1);
    CHECK(warnings[0].id == "skyui");
    CHECK(warnings[0].severity == "error");
}

TEST_CASE("compat: missing SkyUI_SE.esp stand-in produces a warning")
{
    Environment env;
    env.skyuiStandInPlugin = false;
    const auto warnings = Evaluate(env);
    REQUIRE(warnings.size() == 1);
    CHECK(warnings[0].id == "skyui-missing");
    CHECK(warnings[0].severity == "warning");
}

TEST_CASE("compat: MCMHelper.dll and MCMRecorder.esp are each flagged and serialized cleanly")
{
    Environment env;
    env.skyuiStandInPlugin = true;
    env.mcmHelperDllLoaded = true;
    env.mcmRecorderPlugin = true;
    const auto warnings = Evaluate(env);
    REQUIRE(warnings.size() == 2);
    CHECK(warnings[0].id == "mcmhelper");
    CHECK(warnings[0].severity == "error");
    CHECK(warnings[1].id == "mcmrecorder");
    CHECK(warnings[1].severity == "warning");

    const auto json = ToJson(warnings);
    REQUIRE(json.is_array());
    REQUIRE(json.size() == 2);
    CHECK(json[0]["id"] == "mcmhelper");
    CHECK(json[1]["id"] == "mcmrecorder");
}

TEST_CASE("compat: SkyUI stand-in TES4 header detection distinguishes Lodestar from full SkyUI")
{
    CHECK(IsSkyUIStandInHeader(MakeTes4Header("Lodestar")));
    CHECK_FALSE(IsSkyUIStandInHeader(MakeTes4Header("SkyUI Team and Community")));
    CHECK_FALSE(IsSkyUIStandInHeader(MakeTes4Header("schlangster")));
    CHECK_FALSE(IsSkyUIStandInHeader({}));

    const auto standInPath = std::filesystem::path(LODESTAR_SOURCE_DIR) / "data" / "SkyUI_SE.esp";
    std::ifstream stream{ standInPath, std::ios::binary };
    REQUIRE(stream.is_open());
    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    CHECK(IsSkyUIStandInHeader(bytes));
}

TEST_CASE("compat: loose Interface\\craftingmenu.swf is flagged as a warning")
{
    Environment env;
    env.skyuiStandInPlugin = true;
    env.looseCraftingSwf = true;
    const auto warnings = Evaluate(env);
    REQUIRE(warnings.size() == 1);
    CHECK(warnings[0].id == "crafting-swf");
    CHECK(warnings[0].severity == "warning");
    CHECK(warnings[0].detail.find("craftingmenu.swf") != std::string::npos);
}

TEST_CASE("compat: real TrueHUD.dll is flagged as a warning")
{
    Environment env;
    env.skyuiStandInPlugin = true;
    env.trueHudDllPresent = true;
    const auto warnings = Evaluate(env);
    REQUIRE(warnings.size() == 1);
    CHECK(warnings[0].id == "truehud");
    CHECK(warnings[0].severity == "warning");
    CHECK(warnings[0].detail.find("TrueHUD.dll") != std::string::npos);
}

TEST_CASE("compat: real SkyrimScripting.MessageBox.dll is flagged as a warning")
{
    Environment env;
    env.skyuiStandInPlugin = true;
    env.skyMessageRealDllLoaded = true;
    const auto warnings = Evaluate(env);
    REQUIRE(warnings.size() == 1);
    CHECK(warnings[0].id == "skymessage");
    CHECK(warnings[0].severity == "warning");
    CHECK(warnings[0].detail.find("SkyrimScripting.MessageBox.dll") != std::string::npos);
}

TEST_CASE("compat: MoreInformativeConsole.dll is flagged as a warning")
{
    Environment env;
    env.skyuiStandInPlugin = true;
    env.moreInformativeConsoleDllLoaded = true;
    const auto warnings = Evaluate(env);
    REQUIRE(warnings.size() == 1);
    CHECK(warnings[0].id == "mic");
    CHECK(warnings[0].severity == "warning");
    CHECK(warnings[0].detail.find("MoreInformativeConsole.dll") != std::string::npos);
}

TEST_CASE("compat: loose SkyUI menu SWFs are flagged as an error (ISS-0092)")
{
    Environment single;
    single.skyuiStandInPlugin = true;
    single.looseSkyUiSwfs = { "inventorymenu.swf" };
    const auto w1 = Evaluate(single);
    REQUIRE(w1.size() == 1);
    CHECK(w1[0].id == "skyui-swfs");
    CHECK(w1[0].severity == "error");
    CHECK(w1[0].detail.find("inventorymenu.swf") != std::string::npos);

    Environment multi;
    multi.skyuiStandInPlugin = true;
    multi.looseSkyUiSwfs = { "inventorymenu.swf", "magicmenu.swf" };
    const auto w2 = Evaluate(multi);
    REQUIRE(w2.size() == 1);
    CHECK(w2[0].id == "skyui-swfs");
    CHECK(w2[0].detail.find("inventorymenu.swf") != std::string::npos);
    CHECK(w2[0].detail.find("magicmenu.swf") != std::string::npos);
}

TEST_CASE("compat: AHZmoreHUDInventory.dll is flagged as a warning (ISS-0092)")
{
    Environment env;
    env.skyuiStandInPlugin = true;
    env.moreHudInventoryDllLoaded = true;
    const auto warnings = Evaluate(env);
    REQUIRE(warnings.size() == 1);
    CHECK(warnings[0].id == "morehud-inventory");
    CHECK(warnings[0].severity == "warning");
    CHECK(warnings[0].detail.find("AHZmoreHUDInventory.dll") != std::string::npos);
}
