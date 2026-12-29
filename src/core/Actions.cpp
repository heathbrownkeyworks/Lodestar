#include "core/Actions.h"

#include <map>
#include <utility>

namespace Lodestar::Core::Actions
{
    namespace
    {
        using Deeds = std::map<std::pair<std::string, std::string>, std::function<void()>, std::less<>>;

        Deeds& All()
        {
            static Deeds deeds;
            return deeds;
        }
    }

    void Add(std::string a_section, std::string a_key, std::function<void()> a_deed)
    {
        All().insert_or_assign({ std::move(a_section), std::move(a_key) }, std::move(a_deed));
    }

    bool Run(std::string_view a_section, std::string_view a_key)
    {
        // The pair is looked up by copy: std::less<> does not compare a pair of strings with a pair of views.
        const auto it = All().find(std::pair<std::string, std::string>{ a_section, a_key });
        if (it == All().end() || !it->second) {
            return false;
        }
        // A copy: the deed may add a deed, which would move the map's nodes under the one running.
        const auto deed = it->second;
        deed();
        return true;
    }
}
