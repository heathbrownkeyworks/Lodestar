#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/Settings.h"

namespace Lodestar::Console::Model
{
    inline constexpr std::size_t kMaxHistory = 200;

    // Formats a FormID as uppercase 8-character hex ("00013BBF").
    [[nodiscard]] std::string FormatFormId(std::uint32_t a_id);

    // Parses an optional 0x-prefixed or plain hex FormID (1..8 hex digits).
    [[nodiscard]] std::optional<std::uint32_t> ParseFormId(std::string_view a_text);

    // Splits multi-line or semicolon-delimited console input into individual trimmed commands,
    // preserving semicolons inside double-quoted strings.
    [[nodiscard]] std::vector<std::string> SplitCommands(std::string_view a_input);

    // Persistent command history ring (deduplicated, newest at back).
    class History
    {
    public:
        void Push(std::string_view a_command);
        void Clear();

        [[nodiscard]] const std::vector<std::string>& Entries() const { return _entries; }
        [[nodiscard]] std::vector<std::string>        Search(std::string_view a_query, std::size_t a_limit = 50) const;

        [[nodiscard]] Core::Json ToJson() const;
        void                     FromJson(const Core::Json& a_json);

    private:
        std::vector<std::string> _entries;
    };

    struct OutputLine
    {
        std::string text;
        std::string kind;    // "out", "error", "warn", "header"
        std::string formId;  // first 8-hex FormID detected on the line, if any
    };

    // Parses raw ConsoleLog / Scaleform output text into classified lines with detected clickable FormIDs.
    // Handles LF (\n), CRLF (\r\n), and standalone CR (\r) line breaks.
    [[nodiscard]] std::vector<OutputLine> ParseOutputLines(std::string_view a_raw);

    // Returns the tail slice containing at most a_maxLines non-empty lines and the count of earlier
    // non-empty lines omitted, without allocating for skipped lines. Handles \n, \r\n, and \r.
    [[nodiscard]] std::pair<std::string_view, std::size_t> TailOutputSlice(std::string_view a_raw, std::size_t a_maxLines);

    // Slices a_raw to at most a_maxLines non-empty lines, prepends an omission warning if truncated,
    // parses the lines, and appends them to a_dst.
    void AppendOutputBlock(std::vector<OutputLine>& a_dst, std::string_view a_raw, std::size_t a_maxLines);

    // Keeps at most the newest a_maxLines entries in a_log.
    void TrimLog(std::vector<OutputLine>& a_log, std::size_t a_maxLines);

    // True for local clear commands ("clear" or "cls", trimmed and case-insensitive).
    [[nodiscard]] bool IsClearCommand(std::string_view a_cmd);

    // True for commands that intentionally change the console's selected reference ("prid", "pickrefbyid").
    [[nodiscard]] bool IsSelectionCommand(std::string_view a_cmd);

    // Extracts the hex FormID argument from a selection command ("prid 13488", "pickrefbyid 0x3D004E89").
    // Returns nullopt for non-selection commands, bare "prid", or non-FormID arguments (e.g. EditorIDs).
    [[nodiscard]] std::optional<std::uint32_t> ParseSelectCommandFormId(std::string_view a_cmd);

    // Extracts the first FormID from a single console output line (e.g. "(00013BBF)" or "0x00013BBF").
    [[nodiscard]] std::string ExtractLineFormId(std::string_view a_line);

    struct CommandEntry
    {
        std::string name;
        std::string shortName;
        std::string help;
        std::string params;
        bool        isRef = false;
    };

    struct Completion
    {
        std::string name;
        std::string shortName;
        std::string help;
        std::string params;
        bool        isRef = false;
        std::size_t replaceStart = 0;
        std::size_t replaceEnd = 0;
    };

    // Completes the command token at the start of a_input (handling optional "target." prefixes like "player.add").
    [[nodiscard]] std::vector<Completion> CompleteCommand(std::string_view a_input,
        const std::vector<CommandEntry>& a_commands, std::size_t a_limit = 14);

    // Curated controller-friendly quick commands catalog.
    [[nodiscard]] Core::Json QuickCommandsJson();
}
