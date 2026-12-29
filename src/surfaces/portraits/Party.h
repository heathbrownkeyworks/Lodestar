#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

// Lodestar's party list: every follower the
// game has seen join, in the order they joined. A follower who waits somewhere or was left behind keeps their slot;
// one leaves only when dismissed, dead, or their reference is gone (the mod that added them was removed).
//
// No game headers, so it is unit tested (tests/PortraitsTests.cpp). The game side keeps it in the cosave.
namespace Lodestar::Portraits
{
    struct Member
    {
        std::uint32_t form = 0;
        std::uint32_t joined = 0;       // the order of joining: only grows
        std::uint64_t fingerprint = 0;  // the look of the saved picture; 0 before the first one
        std::uint32_t retakes = 0;      // per-follower retake counter (Portraits::Retake)
        bool          locked = false;   // locked: no automatic or retake captures until unlocked
        bool          custom = false;   // imported by the player via Custom Portraits
    };

    // A member as the game has them now, loaded or not.
    struct Standing
    {
        bool found = false;  // the reference still resolves
        bool teammate = false;
        bool dead = false;
    };

    class Party
    {
    public:
        // a_followersNow: the followers the game shows now (Look::JoinsParty). Those not yet in the list join at its
        // end, in the order given. Returns who joined.
        std::vector<std::uint32_t> Join(std::span<const std::uint32_t> a_followersNow);

        // Takes out every member who is gone, dead or no longer a teammate. Returns who left.
        std::vector<std::uint32_t> Prune(const std::function<Standing(std::uint32_t)>& a_standing);

        // In the order they joined.
        [[nodiscard]] const std::vector<Member>& Members() const;

        [[nodiscard]] Member* Find(std::uint32_t a_form);

        // The list from the cosave, put in its order of joining; later joins go after it.
        void Restore(std::vector<Member> a_members);

        void Clear();

    private:
        std::vector<Member> _members;
        std::uint32_t       _next = 0;  // the next member's `joined`
    };
}
