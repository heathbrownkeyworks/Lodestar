#include "surfaces/portraits/Fingerprint.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <string_view>

namespace Lodestar::Portraits
{
    namespace
    {
        constexpr std::uint64_t kOffset = 0xCBF29CE484222325ull;
        constexpr std::uint64_t kPrime = 0x100000001B3ull;
        constexpr char          kField = 0x1F;  // between fields
        constexpr char          kItem = 0x1E;   // between a list's items

        class Hash
        {
        public:
            void Add(std::string_view a_text)
            {
                for (const char c : a_text) {
                    Byte(static_cast<std::uint8_t>(c));
                }
            }

            void Add(char a_mark) { Byte(static_cast<std::uint8_t>(a_mark)); }

            void Add(std::vector<std::string> a_items)
            {
                std::ranges::sort(a_items);
                for (const auto& item : a_items) {
                    Add(item);
                    Add(kItem);
                }
                Add(kField);
            }

            [[nodiscard]] std::uint64_t Value() const { return _value; }

        private:
            void Byte(std::uint8_t a_byte)
            {
                _value ^= a_byte;
                _value *= kPrime;
            }

            std::uint64_t _value = kOffset;
        };
    }

    std::uint64_t Fingerprint(const LookParts& a_look)
    {
        Hash hash;
        hash.Add(a_look.race);
        hash.Add(kField);
        hash.Add(std::to_string(a_look.sex));
        hash.Add(kField);
        hash.Add(std::to_string(std::lround(a_look.weight * 100.0f)));
        hash.Add(kField);
        hash.Add(a_look.worn);
        hash.Add(a_look.headParts);
        hash.Add(a_look.shapes);
        return hash.Value();
    }

    std::string Hex(std::uint64_t a_value)
    {
        return std::format("{:016x}", a_value);
    }

    bool WornWeaponNode(std::string_view a_name)
    {
        std::string name{ a_name };
        std::ranges::transform(name, name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return name.starts_with("weapon") || name.starts_with("quiver") || name.starts_with("shield");
    }
}
