#include "surfaces/portraits/Party.h"

#include <algorithm>

namespace Lodestar::Portraits
{
    std::vector<std::uint32_t> Party::Join(std::span<const std::uint32_t> a_followersNow)
    {
        std::vector<std::uint32_t> joined;
        for (const auto form : a_followersNow) {
            if (!Find(form)) {
                _members.push_back({ form, _next++, 0 });
                joined.push_back(form);
            }
        }
        return joined;
    }

    std::vector<std::uint32_t> Party::Prune(const std::function<Standing(std::uint32_t)>& a_standing)
    {
        std::vector<std::uint32_t> left;
        std::erase_if(_members, [&](const Member& a_member) {
            const auto standing = a_standing(a_member.form);
            const bool leaves = !standing.found || !standing.teammate || standing.dead;
            if (leaves) {
                left.push_back(a_member.form);
            }
            return leaves;
        });
        return left;
    }

    const std::vector<Member>& Party::Members() const
    {
        return _members;
    }

    Member* Party::Find(std::uint32_t a_form)
    {
        const auto found = std::ranges::find(_members, a_form, &Member::form);
        return found != _members.end() ? &*found : nullptr;
    }

    void Party::Restore(std::vector<Member> a_members)
    {
        std::ranges::sort(a_members, {}, &Member::joined);
        _members = std::move(a_members);
        _next = _members.empty() ? 0 : _members.back().joined + 1;
    }

    void Party::Clear()
    {
        _members.clear();
        _next = 0;
    }
}
