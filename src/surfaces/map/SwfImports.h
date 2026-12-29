#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Pure-C++ SWF ImportAssets / ImportAssets2 inspector (uncompressed FWS and zlib-compressed CWS).
// No game headers, no external compression dependency, unit-tested in tests/MapTests.cpp.
namespace Lodestar::Map
{
    namespace Detail
    {
        inline constexpr std::size_t kMaxSwfBody = 8u << 20;  // 8 MiB safety cap

        struct BitReader
        {
            std::span<const std::uint8_t> data;
            std::size_t                   bytePos = 0;
            std::uint32_t                 bitBuf = 0;
            int                           bitCount = 0;

            bool Ensure(int a_bits)
            {
                while (bitCount < a_bits) {
                    if (bytePos >= data.size()) {
                        return false;
                    }
                    bitBuf |= static_cast<std::uint32_t>(data[bytePos++]) << bitCount;
                    bitCount += 8;
                }
                return true;
            }

            std::optional<std::uint32_t> Read(int a_bits)
            {
                if (a_bits == 0) {
                    return 0u;
                }
                if (!Ensure(a_bits)) {
                    return std::nullopt;
                }
                const std::uint32_t value = bitBuf & ((1u << a_bits) - 1u);
                bitBuf >>= a_bits;
                bitCount -= a_bits;
                return value;
            }

            void AlignByte()
            {
                const int drop = bitCount & 7;
                bitBuf >>= drop;
                bitCount -= drop;
            }
        };

        struct Huffman
        {
            static constexpr int kMaxBits = 15;
            std::array<int, kMaxBits + 1> count{};
            std::vector<int>              symbols;

            bool Build(std::span<const std::uint8_t> a_lengths)
            {
                count.fill(0);
                for (const auto len : a_lengths) {
                    if (len > kMaxBits) {
                        return false;
                    }
                    if (len > 0) {
                        ++count[len];
                    }
                }
                std::array<int, kMaxBits + 1> offs{};
                int                           total = 0;
                for (int b = 1; b <= kMaxBits; ++b) {
                    offs[b] = total;
                    total += count[b];
                }
                symbols.assign(static_cast<std::size_t>(total), 0);
                for (std::size_t sym = 0; sym < a_lengths.size(); ++sym) {
                    if (const int len = a_lengths[sym]; len > 0) {
                        symbols[static_cast<std::size_t>(offs[len]++)] = static_cast<int>(sym);
                    }
                }
                return true;
            }

            std::optional<int> Decode(BitReader& a_reader) const
            {
                int code = 0;
                int first = 0;
                int index = 0;
                for (int len = 1; len <= kMaxBits; ++len) {
                    const auto bit = a_reader.Read(1);
                    if (!bit) {
                        return std::nullopt;
                    }
                    code |= static_cast<int>(*bit);
                    const int c = count[len];
                    if (code - c < first) {
                        return symbols[static_cast<std::size_t>(index + (code - first))];
                    }
                    index += c;
                    first = (first + c) << 1;
                    code <<= 1;
                }
                return std::nullopt;
            }
        };

        // Minimal RFC 1950 / 1951 zlib inflate for CWS SWF bodies.
        [[nodiscard]] inline std::optional<std::vector<std::uint8_t>> InflateZlib(
            std::span<const std::uint8_t> a_zlib, std::size_t a_maxOut = kMaxSwfBody)
        {
            if (a_zlib.size() < 2) {
                return std::nullopt;
            }
            const std::uint8_t cmf = a_zlib[0];
            const std::uint8_t flg = a_zlib[1];
            if ((cmf & 0x0F) != 8 || (((static_cast<unsigned>(cmf) << 8) | flg) % 31) != 0) {
                return std::nullopt;
            }
            std::size_t start = 2;
            if ((flg & 0x20) != 0) {  // FDICT
                if (a_zlib.size() < 6) {
                    return std::nullopt;
                }
                start = 6;
            }

            BitReader                  reader{ a_zlib.subspan(start) };
            std::vector<std::uint8_t>  out;

            constexpr std::array<int, 29> kLenBase{
                3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
                35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
            };
            constexpr std::array<int, 29> kLenExtra{
                0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
                3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
            };
            constexpr std::array<int, 30> kDistBase{
                1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
                257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
            };
            constexpr std::array<int, 30> kDistExtra{
                0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
                7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
            };
            constexpr std::array<int, 19> kOrder{
                16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
            };

            bool finalBlock = false;
            while (!finalBlock) {
                const auto bfinal = reader.Read(1);
                const auto btype = reader.Read(2);
                if (!bfinal || !btype) {
                    return std::nullopt;
                }
                finalBlock = (*bfinal != 0);

                if (*btype == 0) {
                    reader.AlignByte();
                    const auto lo = reader.Read(16);
                    const auto nlen = reader.Read(16);
                    if (!lo || !nlen || ((*lo ^ 0xFFFFu) != *nlen)) {
                        return std::nullopt;
                    }
                    if (out.size() + *lo > a_maxOut) {
                        return std::nullopt;
                    }
                    for (std::uint32_t i = 0; i < *lo; ++i) {
                        const auto b = reader.Read(8);
                        if (!b) {
                            return std::nullopt;
                        }
                        out.push_back(static_cast<std::uint8_t>(*b));
                    }
                    continue;
                }

                if (*btype != 1 && *btype != 2) {
                    return std::nullopt;
                }

                Huffman litLen;
                Huffman dist;
                if (*btype == 1) {
                    std::array<std::uint8_t, 288> ll{};
                    for (int i = 0; i <= 143; ++i) ll[i] = 8;
                    for (int i = 144; i <= 255; ++i) ll[i] = 9;
                    for (int i = 256; i <= 279; ++i) ll[i] = 7;
                    for (int i = 280; i <= 287; ++i) ll[i] = 8;
                    std::array<std::uint8_t, 32> dl{};
                    dl.fill(5);
                    if (!litLen.Build(ll) || !dist.Build(dl)) {
                        return std::nullopt;
                    }
                } else {
                    const auto hlit = reader.Read(5);
                    const auto hdist = reader.Read(5);
                    const auto hclen = reader.Read(4);
                    if (!hlit || !hdist || !hclen) {
                        return std::nullopt;
                    }
                    const std::size_t nlit = *hlit + 257;
                    const std::size_t ndist = *hdist + 1;
                    const std::size_t ncode = *hclen + 4;
                    if (nlit > 286 || ndist > 30) {
                        return std::nullopt;
                    }
                    std::array<std::uint8_t, 19> codeLens{};
                    for (std::size_t i = 0; i < ncode; ++i) {
                        const auto v = reader.Read(3);
                        if (!v) {
                            return std::nullopt;
                        }
                        codeLens[static_cast<std::size_t>(kOrder[i])] = static_cast<std::uint8_t>(*v);
                    }
                    Huffman codeTree;
                    if (!codeTree.Build(codeLens)) {
                        return std::nullopt;
                    }
                    std::vector<std::uint8_t> lengths(nlit + ndist, 0);
                    std::size_t               idx = 0;
                    while (idx < lengths.size()) {
                        const auto sym = codeTree.Decode(reader);
                        if (!sym) {
                            return std::nullopt;
                        }
                        if (*sym < 16) {
                            lengths[idx++] = static_cast<std::uint8_t>(*sym);
                        } else if (*sym == 16) {
                            const auto rep = reader.Read(2);
                            if (!rep || idx == 0) {
                                return std::nullopt;
                            }
                            const std::uint8_t prev = lengths[idx - 1];
                            const std::size_t  n = *rep + 3;
                            if (idx + n > lengths.size()) {
                                return std::nullopt;
                            }
                            for (std::size_t i = 0; i < n; ++i) lengths[idx++] = prev;
                        } else if (*sym == 17 || *sym == 18) {
                            const auto rep = reader.Read(*sym == 17 ? 3 : 7);
                            if (!rep) {
                                return std::nullopt;
                            }
                            const std::size_t n = *rep + (*sym == 17 ? 3u : 11u);
                            if (idx + n > lengths.size()) {
                                return std::nullopt;
                            }
                            for (std::size_t i = 0; i < n; ++i) lengths[idx++] = 0;
                        } else {
                            return std::nullopt;
                        }
                    }
                    if (!litLen.Build(std::span<const std::uint8_t>{ lengths.data(), nlit }) ||
                        !dist.Build(std::span<const std::uint8_t>{ lengths.data() + nlit, ndist })) {
                        return std::nullopt;
                    }
                }

                for (;;) {
                    const auto sym = litLen.Decode(reader);
                    if (!sym) {
                        return std::nullopt;
                    }
                    if (*sym < 256) {
                        if (out.size() >= a_maxOut) {
                            return std::nullopt;
                        }
                        out.push_back(static_cast<std::uint8_t>(*sym));
                    } else if (*sym == 256) {
                        break;
                    } else {
                        const int li = *sym - 257;
                        if (li < 0 || li >= static_cast<int>(kLenBase.size())) {
                            return std::nullopt;
                        }
                        const auto lextra = reader.Read(kLenExtra[static_cast<std::size_t>(li)]);
                        const auto dsym = dist.Decode(reader);
                        if (!lextra || !dsym || *dsym >= static_cast<int>(kDistBase.size())) {
                            return std::nullopt;
                        }
                        const auto dextra = reader.Read(kDistExtra[static_cast<std::size_t>(*dsym)]);
                        if (!dextra) {
                            return std::nullopt;
                        }
                        const std::size_t length = static_cast<std::size_t>(kLenBase[static_cast<std::size_t>(li)] + static_cast<int>(*lextra));
                        const std::size_t distance = static_cast<std::size_t>(kDistBase[static_cast<std::size_t>(*dsym)] + static_cast<int>(*dextra));
                        if (distance == 0 || distance > out.size() || out.size() + length > a_maxOut) {
                            return std::nullopt;
                        }
                        for (std::size_t i = 0; i < length; ++i) {
                            out.push_back(out[out.size() - distance]);
                        }
                    }
                }
            }
            return out;
        }

        [[nodiscard]] inline std::string NormalizeSlash(std::string_view a_path)
        {
            std::string out{ a_path };
            std::ranges::replace(out, '\\', '/');
            return out;
        }

        [[nodiscard]] inline std::string LowerAscii(std::string_view a_text)
        {
            std::string out{ a_text };
            std::ranges::transform(out, out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return out;
        }
    }

    // Extracts deduplicated ImportAssets (tag 57) and ImportAssets2 (tag 71) URLs from a raw SWF buffer (FWS or CWS).
    [[nodiscard]] inline std::vector<std::string> SwfImports(std::span<const std::uint8_t> a_swf)
    {
        std::vector<std::string> imports;
        if (a_swf.size() < 12) {
            return imports;
        }
        const bool uncompressed = (a_swf[0] == 'F' && a_swf[1] == 'W' && a_swf[2] == 'S');
        const bool compressed = (a_swf[0] == 'C' && a_swf[1] == 'W' && a_swf[2] == 'S');
        if (!uncompressed && !compressed) {
            return imports;
        }

        std::vector<std::uint8_t>     inflated;
        std::span<const std::uint8_t> body;
        if (uncompressed) {
            body = a_swf.subspan(8);
        } else {
            auto decoded = Detail::InflateZlib(a_swf.subspan(8));
            if (!decoded) {
                return imports;
            }
            inflated = std::move(*decoded);
            body = inflated;
        }

        if (body.empty()) {
            return imports;
        }
        const std::size_t nbits = body[0] >> 3;
        const std::size_t rectBytes = (5u + 4u * nbits + 7u) / 8u;
        std::size_t       pos = rectBytes + 4u;  // FrameSize RECT + FrameRate (2) + FrameCount (2)
        if (pos > body.size()) {
            return imports;
        }

        std::vector<std::string> seenLower;
        while (pos + 2u <= body.size()) {
            const std::uint16_t hdr = static_cast<std::uint16_t>(body[pos] | (static_cast<std::uint16_t>(body[pos + 1]) << 8));
            pos += 2u;
            const std::uint16_t tag = hdr >> 6;
            std::size_t         len = hdr & 0x3Fu;
            if (len == 0x3Fu) {
                if (pos + 4u > body.size()) {
                    break;
                }
                len = static_cast<std::size_t>(body[pos]) | (static_cast<std::size_t>(body[pos + 1]) << 8) |
                      (static_cast<std::size_t>(body[pos + 2]) << 16) | (static_cast<std::size_t>(body[pos + 3]) << 24);
                pos += 4u;
            }
            if (len > body.size() - pos) {
                break;
            }
            if (tag == 57u || tag == 71u) {
                const auto payload = body.subspan(pos, len);
                const auto nul = std::ranges::find(payload, std::uint8_t{ 0 });
                if (nul != payload.end() && nul != payload.begin()) {
                    const std::string url = Detail::NormalizeSlash(
                        std::string_view{ reinterpret_cast<const char*>(payload.data()), static_cast<std::size_t>(nul - payload.begin()) });
                    const std::string lower = Detail::LowerAscii(url);
                    if (std::ranges::find(seenLower, lower) == seenLower.end()) {
                        seenLower.push_back(lower);
                        imports.push_back(url);
                    }
                }
            }
            pos += len;
            if (tag == 0u) {
                break;
            }
        }
        return imports;
    }

    // Returns any SWF import URLs referenced by Interface/map.swf that cannot be found via a_exists("Interface/...").
    // Checks both Interface/<url> and Interface/Exported/<stem>.gfx to match BSScaleformManager::BuildFilePath.
    template <class ExistsFn>
    [[nodiscard]] std::vector<std::string> MissingSwfImports(std::span<const std::uint8_t> a_swf, const ExistsFn& a_exists)
    {
        std::vector<std::string> missing;
        for (const auto& url : SwfImports(a_swf)) {
            const std::string swfPath = "Interface/" + url;
            if (a_exists(swfPath)) {
                continue;
            }
            bool foundGfx = false;
            const std::string lower = Detail::LowerAscii(url);
            if (lower.ends_with(".swf")) {
                const std::string gfxPath = "Interface/Exported/" + url.substr(0, url.size() - 4) + ".gfx";
                foundGfx = a_exists(gfxPath);
            }
            if (!foundGfx) {
                missing.push_back(url);
            }
        }
        return missing;
    }
}
