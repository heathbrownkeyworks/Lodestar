#include "surfaces/console/Model.h"

#include <algorithm>
#include <cctype>
#include <format>

namespace Lodestar::Console::Model
{
    namespace
    {
        std::string_view Trim(std::string_view a_text)
        {
            while (!a_text.empty() && std::isspace(static_cast<unsigned char>(a_text.front()))) {
                a_text.remove_prefix(1);
            }
            while (!a_text.empty() && std::isspace(static_cast<unsigned char>(a_text.back()))) {
                a_text.remove_suffix(1);
            }
            return a_text;
        }

        std::string ToLower(std::string_view a_text)
        {
            std::string out;
            out.reserve(a_text.size());
            for (const char ch : a_text) {
                out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
            }
            return out;
        }

        bool IsHexDigit(char a_ch)
        {
            return (a_ch >= '0' && a_ch <= '9') || (a_ch >= 'a' && a_ch <= 'f') || (a_ch >= 'A' && a_ch <= 'F');
        }

        bool IsWordChar(char a_ch)
        {
            const auto u = static_cast<unsigned char>(a_ch);
            return std::isalnum(u) || a_ch == '_';
        }

        std::string ClassifyLine(std::string_view a_line)
        {
            const std::string lower = ToLower(a_line);
            if (lower.find("not found for parameter") != std::string::npos ||
                lower.find("script command") != std::string::npos && lower.find("not found") != std::string::npos ||
                lower.find("compiled script not saved") != std::string::npos ||
                lower.find("missing parameter") != std::string::npos ||
                lower.find("syntax error") != std::string::npos ||
                lower.find("expected end of line") != std::string::npos ||
                lower.find("invalid") != std::string::npos && lower.find("parameter") != std::string::npos) {
                return "error";
            }
            if (lower.find("warning") != std::string::npos ||
                lower.find("not found") != std::string::npos ||
                lower.find("unknown") != std::string::npos ||
                lower.find("cannot ") != std::string::npos ||
                lower.find("failed") != std::string::npos) {
                return "warn";
            }
            if (a_line.starts_with("----") || a_line.starts_with("====") || a_line.ends_with("----")) {
                return "header";
            }
            return "out";
        }
    }

    std::string FormatFormId(std::uint32_t a_id)
    {
        return std::format("{:08X}", a_id);
    }

    std::optional<std::uint32_t> ParseFormId(std::string_view a_text)
    {
        a_text = Trim(a_text);
        if (a_text.starts_with("0x") || a_text.starts_with("0X")) {
            a_text.remove_prefix(2);
        }
        if (a_text.empty() || a_text.size() > 8) {
            return std::nullopt;
        }
        std::uint32_t value = 0;
        for (const char ch : a_text) {
            if (!IsHexDigit(ch)) {
                return std::nullopt;
            }
            value <<= 4;
            if (ch >= '0' && ch <= '9') {
                value |= static_cast<std::uint32_t>(ch - '0');
            } else if (ch >= 'a' && ch <= 'f') {
                value |= static_cast<std::uint32_t>(ch - 'a' + 10);
            } else {
                value |= static_cast<std::uint32_t>(ch - 'A' + 10);
            }
        }
        return value;
    }

    std::vector<std::string> SplitCommands(std::string_view a_input)
    {
        std::vector<std::string> out;
        std::string              current;
        bool                     inQuotes = false;

        auto flush = [&] {
            const auto trimmed = Trim(current);
            if (!trimmed.empty() && !trimmed.starts_with('#')) {
                out.emplace_back(trimmed);
            }
            current.clear();
        };

        for (std::size_t i = 0; i < a_input.size(); ++i) {
            const char ch = a_input[i];
            if (ch == '"') {
                inQuotes = !inQuotes;
                current.push_back(ch);
            } else if (ch == '\r' || ch == '\n') {
                inQuotes = false;
                flush();
            } else if (ch == ';' && !inQuotes) {
                flush();
            } else {
                current.push_back(ch);
            }
        }
        flush();
        return out;
    }

    void History::Push(std::string_view a_command)
    {
        const auto trimmed = Trim(a_command);
        if (trimmed.empty()) {
            return;
        }
        std::erase(_entries, trimmed);
        _entries.emplace_back(trimmed);
        if (_entries.size() > kMaxHistory) {
            _entries.erase(_entries.begin(), _entries.begin() + static_cast<std::ptrdiff_t>(_entries.size() - kMaxHistory));
        }
    }

    void History::Clear()
    {
        _entries.clear();
    }

    std::vector<std::string> History::Search(std::string_view a_query, std::size_t a_limit) const
    {
        std::vector<std::string> result;
        const std::string        needle = ToLower(Trim(a_query));
        for (auto it = _entries.rbegin(); it != _entries.rend() && result.size() < a_limit; ++it) {
            if (needle.empty() || ToLower(*it).find(needle) != std::string::npos) {
                result.push_back(*it);
            }
        }
        return result;
    }

    Core::Json History::ToJson() const
    {
        Core::Json arr = Core::Json::array();
        for (const auto& entry : _entries) {
            arr.push_back(entry);
        }
        return arr;
    }

    void History::FromJson(const Core::Json& a_json)
    {
        _entries.clear();
        if (!a_json.is_array()) {
            return;
        }
        for (const auto& item : a_json) {
            if (item.is_string()) {
                Push(item.get_ref<const std::string&>());
            }
        }
    }

    std::string ExtractLineFormId(std::string_view a_line)
    {
        // Prefer parenthesized 8-hex-digit FormIDs like "(00013BBF)" (Skyrim's help command format).
        for (std::size_t i = 0; i + 9 < a_line.size(); ++i) {
            if (a_line[i] == '(' && a_line[i + 9] == ')') {
                bool ok = true;
                for (std::size_t k = 1; k <= 8; ++k) {
                    if (!IsHexDigit(a_line[i + k])) {
                        ok = false;
                        break;
                    }
                }
                if (ok) {
                    std::string id(a_line.substr(i + 1, 8));
                    std::ranges::transform(id, id.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
                    return id;
                }
            }
        }
        // Fallback: explicit 0xXXXXXXXX hex token.
        for (std::size_t i = 0; i + 9 < a_line.size(); ++i) {
            if (a_line[i] == '0' && (a_line[i + 1] == 'x' || a_line[i + 1] == 'X')) {
                if (i > 0 && IsWordChar(a_line[i - 1])) {
                    continue;
                }
                bool ok = true;
                for (std::size_t k = 2; k < 10; ++k) {
                    if (!IsHexDigit(a_line[i + k])) {
                        ok = false;
                        break;
                    }
                }
                if (ok && (i + 10 == a_line.size() || !IsWordChar(a_line[i + 10]))) {
                    std::string id(a_line.substr(i + 2, 8));
                    std::ranges::transform(id, id.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
                    return id;
                }
            }
        }
        return {};
    }

    std::vector<OutputLine> ParseOutputLines(std::string_view a_raw)
    {
        std::vector<OutputLine> out;
        std::size_t             start = 0;
        while (start < a_raw.size()) {
            std::size_t end = start;
            while (end < a_raw.size() && a_raw[end] != '\n' && a_raw[end] != '\r') {
                ++end;
            }
            const std::string_view line = a_raw.substr(start, end - start);
            if (!line.empty()) {
                out.push_back(OutputLine{
                    .text = std::string{ line },
                    .kind = ClassifyLine(line),
                    .formId = ExtractLineFormId(line),
                });
            }
            if (end < a_raw.size()) {
                if (a_raw[end] == '\r' && end + 1 < a_raw.size() && a_raw[end + 1] == '\n') {
                    start = end + 2;
                } else {
                    start = end + 1;
                }
            } else {
                start = end;
            }
        }
        return out;
    }

    std::pair<std::string_view, std::size_t> TailOutputSlice(std::string_view a_raw, std::size_t a_maxLines)
    {
        std::size_t kept = 0;
        std::size_t tailStart = a_raw.size();
        std::size_t omitted = 0;
        std::size_t pos = a_raw.size();
        while (pos > 0) {
            std::size_t sep = pos;
            while (sep > 0 && a_raw[sep - 1] != '\n' && a_raw[sep - 1] != '\r') {
                --sep;
            }
            const std::size_t      lineStart = sep;
            const std::string_view line = a_raw.substr(lineStart, pos - lineStart);
            if (!line.empty()) {
                if (kept < a_maxLines) {
                    ++kept;
                    tailStart = lineStart;
                } else {
                    ++omitted;
                }
            }
            if (sep == 0) {
                break;
            }
            if (a_raw[sep - 1] == '\n' && sep >= 2 && a_raw[sep - 2] == '\r') {
                pos = sep - 2;
            } else {
                pos = sep - 1;
            }
        }
        return { a_raw.substr(tailStart), omitted };
    }

    void AppendOutputBlock(std::vector<OutputLine>& a_dst, std::string_view a_raw, std::size_t a_maxLines)
    {
        if (a_raw.empty()) {
            return;
        }
        const auto [tail, omitted] = TailOutputSlice(a_raw, a_maxLines);
        if (omitted > 0) {
            a_dst.push_back(OutputLine{
                .text = std::format("... ({} earlier lines omitted)", omitted),
                .kind = "warn",
                .formId = {},
            });
        }
        auto parsed = ParseOutputLines(tail);
        a_dst.insert(a_dst.end(),
            std::make_move_iterator(parsed.begin()),
            std::make_move_iterator(parsed.end()));
    }

    void TrimLog(std::vector<OutputLine>& a_log, std::size_t a_maxLines)
    {
        if (a_log.size() > a_maxLines) {
            a_log.erase(a_log.begin(), a_log.begin() + static_cast<std::ptrdiff_t>(a_log.size() - a_maxLines));
        }
    }

    bool IsClearCommand(std::string_view a_cmd)
    {
        const std::string lower = ToLower(Trim(a_cmd));
        return lower == "clear" || lower == "cls";
    }

    bool IsSelectionCommand(std::string_view a_cmd)
    {
        std::string_view trimmed = Trim(a_cmd);
        const std::size_t end = trimmed.find_first_of(" \t");
        if (end != std::string_view::npos) {
            trimmed = trimmed.substr(0, end);
        }
        const std::string lower = ToLower(trimmed);
        return lower == "prid" || lower == "pickrefbyid" || lower == "bat";
    }

    std::optional<std::uint32_t> ParseSelectCommandFormId(std::string_view a_cmd)
    {
        const std::string_view trimmed = Trim(a_cmd);
        const std::size_t      space = trimmed.find_first_of(" \t");
        if (space == std::string_view::npos) {
            return std::nullopt;
        }
        const std::string verb = ToLower(trimmed.substr(0, space));
        if (verb != "prid" && verb != "pickrefbyid") {
            return std::nullopt;
        }
        std::string_view arg = Trim(trimmed.substr(space));
        if (const std::size_t nextSpace = arg.find_first_of(" \t"); nextSpace != std::string_view::npos) {
            arg = arg.substr(0, nextSpace);
        }
        return ParseFormId(arg);
    }

    std::vector<Completion> CompleteCommand(std::string_view a_input, const std::vector<CommandEntry>& a_commands,
        std::size_t a_limit)
    {
        std::vector<Completion> out;
        if (a_limit == 0) {
            return out;
        }

        // Skip leading whitespace.
        std::size_t start = 0;
        while (start < a_input.size() && std::isspace(static_cast<unsigned char>(a_input[start]))) {
            ++start;
        }
        if (start >= a_input.size()) {
            return out;
        }

        // If the user already typed a space after the first token, they're typing arguments, not a command name.
        const std::size_t space = a_input.find(' ', start);
        if (space != std::string_view::npos) {
            return out;
        }

        // Handle optional target prefix such as "player.add" or "14.mov".
        std::size_t tokenStart = start;
        bool        hasDot = false;
        if (const std::size_t dot = a_input.find('.', start); dot != std::string_view::npos) {
            tokenStart = dot + 1;
            hasDot = true;
        }

        const std::string_view rawToken = a_input.substr(tokenStart);
        const std::string      needle = ToLower(rawToken);
        if (needle.empty() && !hasDot) {
            return out;
        }

        struct Scored
        {
            int                 score;
            const CommandEntry* entry;
        };
        std::vector<Scored> matches;
        matches.reserve(64);

        for (const auto& cmd : a_commands) {
            if (cmd.name.empty()) {
                continue;
            }
            if (hasDot && !cmd.isRef) {
                continue;
            }
            if (needle.empty()) {
                matches.push_back({ 2, &cmd });
                continue;
            }
            const std::string lowerName = ToLower(cmd.name);
            const std::string lowerShort = ToLower(cmd.shortName);
            int               score = 100;
            if (lowerName == needle || (!lowerShort.empty() && lowerShort == needle)) {
                score = 0;
            } else if (lowerName.starts_with(needle)) {
                score = 1;
            } else if (!lowerShort.empty() && lowerShort.starts_with(needle)) {
                score = 2;
            } else if (lowerName.find(needle) != std::string::npos) {
                score = 3;
            } else {
                continue;
            }
            matches.push_back({ score, &cmd });
        }

        std::ranges::stable_sort(matches, [](const Scored& a, const Scored& b) {
            if (a.score != b.score) {
                return a.score < b.score;
            }
            if (a.entry->name.size() != b.entry->name.size()) {
                return a.entry->name.size() < b.entry->name.size();
            }
            return a.entry->name < b.entry->name;
        });

        const std::size_t count = (std::min)(matches.size(), a_limit);
        out.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            const auto& cmd = *matches[i].entry;
            out.push_back(Completion{
                .name = cmd.name,
                .shortName = cmd.shortName,
                .help = cmd.help,
                .params = cmd.params,
                .isRef = cmd.isRef,
                .replaceStart = tokenStart,
                .replaceEnd = a_input.size(),
            });
        }
        return out;
    }

    Core::Json QuickCommandsJson()
    {
        auto item = [](const char* id, const char* category, const char* label, const char* command, const char* desc,
                        bool needsRef = false, bool fillOnly = false) {
            return Core::Json{
                { "id", id },
                { "category", category },
                { "label", label },
                { "command", command },
                { "desc", desc },
                { "needsRef", needsRef },
                { "fillOnly", fillOnly },
            };
        };

        return Core::Json::array({
            // Player
            item("tgm", "Player", "Toggle God Mode", "tgm", "Invulnerability, infinite magicka, stamina, and carry weight."),
            item("tim", "Player", "Toggle Immortal Mode", "tim", "Take damage but never drop below 1 HP."),
            item("tcl", "Player", "Toggle Collision", "tcl", "Walk and fly freely through walls and terrain."),
            item("tdetect", "Player", "Toggle AI Detection", "tdetect", "NPCs will not detect you when sneaking or stealing."),
            item("tcai", "Player", "Toggle Combat AI", "tcai", "Freeze or resume combat behavior across all actors."),
            item("resethealth", "Player", "Full Restore Health", "player.resethealth", "Restore the player's health to maximum."),
            item("gold", "Player", "Add 10,000 Gold", "player.additem f 10000", "Give yourself 10,000 Septims."),
            item("lockpicks", "Player", "Add 50 Lockpicks", "player.additem a 50", "Give yourself 50 lockpicks."),
            item("racemenu", "Player", "Open RaceMenu", "showracemenu", "Open character appearance customization."),
            item("clearbounty", "Player", "Pay / Clear Crime Gold", "player.paycrimegold 0 0", "Clear active bounty without jail or confiscation."),

            // Selected Reference
            item("resurrect", "Target", "Resurrect Target", "resurrect", "Revive the selected dead actor.", true),
            item("kill", "Target", "Kill Target", "kill", "Immediately kill the selected actor.", true),
            item("unlock", "Target", "Unlock Door / Chest", "unlock", "Unlock the selected locked door or container.", true),
            item("openinv", "Target", "Open Target Inventory", "openactorcontainer 1", "Trade or inspect the selected actor's inventory.", true),
            item("resetinv", "Target", "Reset Target Inventory", "resetinventory", "Reset the selected actor or container to default inventory.", true),
            item("movetoplayer", "Target", "Summon Target Here", "moveto player", "Teleport the selected reference to the player.", true),
            item("disable", "Target", "Disable Reference", "disable", "Hide and disable the selected reference.", true),
            item("enable", "Target", "Enable Reference", "enable", "Re-enable a disabled reference.", true),
            item("tai", "Target", "Toggle Target AI", "tai", "Pause or resume AI processing on the selected actor.", true),
            item("recycle", "Target", "Recycle Actor", "recycleactor", "Reset the selected actor to their spawn state.", true),
            item("setscale", "Target", "Set Target Scale...", "setscale 1.0", "Edit scale multiplier for the selected reference.", true, true),

            // World & Camera
            item("tfc", "World", "Toggle Free Camera", "tfc", "Detach camera to fly freely around the scene."),
            item("tfc1", "World", "Free Camera (Frozen)", "tfc 1", "Detach camera and freeze world time for screenshots."),
            item("tm", "World", "Toggle Menus / HUD", "tm", "Hide all menus and HUD (remember to toggle back!)."),
            item("fwclear", "World", "Clear Weather", "fw 81a", "Force clear Skyrim weather immediately."),
            item("tmm1", "World", "Discover All Map Markers", "tmm 1", "Reveal and enable fast travel to all map markers."),
            item("tg", "World", "Toggle Grass", "tg", "Toggle grass rendering for performance or inspection."),
            item("coc_whiterun", "World", "Teleport: Whiterun", "coc WhiterunOrigin", "Center-on-cell teleport to Whiterun gate."),
            item("coc_riverwood", "World", "Teleport: Riverwood", "coc Riverwood", "Center-on-cell teleport to Riverwood."),
            item("coc_qasmoke", "World", "Teleport: QA Smoke", "coc qasmoke", "Teleport to the developer testing room."),

            // Debug & Search
            item("help", "Debug", "Search Forms (help)...", "help \"\" 0", "Search all game forms, items, spells, and NPCs.", false, true),
            item("additem", "Debug", "Add Item by FormID...", "player.additem ", "Give an item to the player by FormID and count.", false, true),
            item("addspell", "Debug", "Add Spell by FormID...", "player.addspell ", "Teach a spell to the player by FormID.", false, true),
            item("sqv", "Debug", "Show Quest Variables...", "sqv ", "Inspect stages and variables of a quest.", false, true),
            item("bat", "Debug", "Run Batch Script...", "bat ", "Execute a .txt batch file from the Skyrim folder.", false, true),
            item("tdt", "Debug", "Toggle Debug Text", "tdt", "Toggle engine debug overlay text."),
        });
    }
}
