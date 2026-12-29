#include "surfaces/hud/Followers.h"

#include <atomic>
#include <unordered_map>

#include "core/Frame.h"
#include "core/Hud.h"
#include "core/Stillness.h"
#include "surfaces/hud/FollowerRules.h"
#include "surfaces/hud/Stage.h"
#include "surfaces/portraits/Portraits.h"
#include "surfaces/subtitles/Watch.h"

namespace Lodestar::Followers
{
    namespace
    {
        std::atomic<bool> g_on = false;

        struct SnapMember
        {
            std::uint32_t form = 0;
            std::string   name;
            std::string   file;
            bool          nearby = false;
            bool          beast = false;
            std::string   raceId;
            double        hp = 0.0;
            double        mp = 0.0;
            bool          talking = false;

            bool operator==(const SnapMember&) const = default;
        };

        struct CachedFollower
        {
            RE::ActorHandle handle;
            bool            beast = false;
            std::string     raceId;
        };

        std::unordered_map<RE::FormID, CachedFollower> g_actorCache;
        std::vector<Portraits::Portrait>               g_cachedPortraits;
        std::uint64_t                                  g_portraitsGen = 0;
        bool                                           g_hasPortraits = false;
        std::vector<SnapMember>                        g_lastParty;
        bool                                           g_lastStill = false;
        std::string                                    g_style = "frost";
        std::string                                    g_lastStyle;
        bool                                           g_hasLast = false;

        void ApplyStyle(const Core::Json& a_settings)
        {
            const std::string raw = a_settings.is_object() && a_settings.contains("style") && a_settings["style"].is_string() ?
                                        a_settings["style"].get<std::string>() :
                                        std::string{};
            g_style = FollowerRules::Style(raw);
        }

        // What kind of follower this is and their race, so one who is away (a dog told to wait has no 3D but
        // still has a race) is drawn right, and whether they are talking: in conversation with the player, or
        // speaking a live (non-lingering) line of their own (a_speakers). Then, for a nearby one, their health
        // and magicka, read as the player's are: what is left, and the most it can be now.
        void Read(FollowerRules::Member& a_member, const std::vector<std::uint32_t>& a_speakers)
        {
            RE::NiPointer<RE::Actor> actorPtr;
            RE::Actor*               actor = nullptr;
            auto                     it = g_actorCache.find(a_member.form);
            if (it != g_actorCache.end()) {
                actorPtr = it->second.handle.get();
                if (actorPtr && actorPtr->GetFormID() == a_member.form) {
                    actor = actorPtr.get();
                }
            }
            if (!actor) {
                actor = RE::TESForm::LookupByID<RE::Actor>(a_member.form);
                if (!actor) {
                    if (it != g_actorCache.end()) {
                        g_actorCache.erase(it);
                    }
                    a_member.nearby = false;
                    return;
                }
                if (g_actorCache.size() >= 64) {
                    g_actorCache.clear();
                }
                CachedFollower entry;
                entry.handle = actor->GetHandle();
                entry.beast = !actor->HasKeywordString("ActorTypeNPC");
                const auto* race = actor->GetRace();
                const char* raceId = race ? race->GetFormEditorID() : nullptr;
                entry.raceId = raceId ? raceId : "";
                it = g_actorCache.insert_or_assign(a_member.form, std::move(entry)).first;
            }
            const auto& cached = it->second;
            a_member.nearby = actor->Get3D(false) != nullptr;
            const auto* topics = RE::MenuTopicManager::GetSingleton();
            a_member.talking = (topics && topics->IsCurrentSpeaker(cached.handle)) ||
                               std::ranges::find(a_speakers, cached.handle.native_handle()) != a_speakers.end();
            a_member.beast = cached.beast;
            a_member.raceId = cached.raceId;
            const auto* values = a_member.nearby ? actor->AsActorValueOwner() : nullptr;
            if (!values) {
                return;
            }
            a_member.health = values->GetActorValue(RE::ActorValue::kHealth);
            a_member.healthMax = actor->GetActorValueMax(RE::ActorValue::kHealth);
            a_member.magicka = values->GetActorValue(RE::ActorValue::kMagicka);
            a_member.magickaMax = actor->GetActorValueMax(RE::ActorValue::kMagicka);
        }

        // Game thread, once a frame.
        void Update()
        {
            // The frame draws the party list of the portraits service, so it has nothing without it. It is drawn
            // where the game's health bar is, and in a conversation (FollowerRules::Shown).
            if (!HudStage::InPlay() || !Portraits::On() || !FollowerRules::Shown(Core::Hud::Mode())) {
                g_hasLast = false;
                HudStage::Set(HudStage::Part::kParty, {});
                return;
            }
            std::vector<FollowerRules::Member> party;
            std::vector<SnapMember>            snap;
            const auto                         speakers = Subtitles::Watch::ActiveSpeakers();
            const auto gen = Portraits::Generation();
            if (!g_hasPortraits || gen != g_portraitsGen) {
                g_cachedPortraits = Portraits::PartyPortraits();
                g_portraitsGen = gen;
                g_hasPortraits = true;
            }
            for (const auto& portrait : g_cachedPortraits) {
                if (portrait.form == FollowerRules::kPlayer) {
                    continue;
                }
                if (party.size() == FollowerRules::kMost) {
                    break;
                }
                FollowerRules::Member member{ portrait.form, portrait.name, portrait.file, portrait.nearby };
                Read(member, speakers);
                snap.push_back({ member.form, member.name, member.file, member.nearby, member.beast, member.raceId,
                    member.nearby ? FollowerRules::Share(member.health, member.healthMax) : 0.0,
                    member.nearby ? FollowerRules::Share(member.magicka, member.magickaMax) : 0.0, member.talking });
                party.push_back(std::move(member));
            }
            const bool still = Stillness::Still();
            if (g_hasLast && still == g_lastStill && g_style == g_lastStyle && snap == g_lastParty) {
                return;
            }
            g_lastParty = std::move(snap);
            g_lastStill = still;
            g_lastStyle = g_style;
            g_hasLast = true;
            HudStage::Set(HudStage::Part::kParty, FollowerRules::Message(party, still, g_style));
        }

        class Clock final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override { Update(); }
        };

        Clock g_clock;

        class FollowersSurface final : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "followers"; }
            Core::Json       Defaults() const override { return { { "style", "frost" } }; }

            // Off, the frame is hidden and the followers' pictures are no longer kept up
            // (Portraits::FollowerPictures).
            Core::Json Panel() const override
            {
                return { { "title", "Follower frame" },
                    { "fields", Core::Json::array({ Core::Json{ { "key", "style" }, { "label", "Style" },
                                    { "choices", Core::Json::array({ Core::Json{ { "value", "frost" }, { "label", "Frost Aperture" } },
                                                     Core::Json{ { "value", "chalkline" }, { "label", "Chalkline" } } }) } } }) } };
            }

            bool Enable(const Core::Json& a_settings) override
            {
                ApplyStyle(a_settings);
                if (!HudStage::Join(HudStage::Part::kParty)) {
                    return false;
                }
                Stillness::Use();
                Subtitles::Watch::Use();
                Core::Frame::Use(g_clock);
                g_on = true;
                Portraits::FollowerPictures(true);
                return true;
            }

            void Disable() override
            {
                g_on = false;
                g_hasLast = false;
                g_actorCache.clear();
                Portraits::FollowerPictures(false);
                Core::Frame::Unuse(g_clock);
                Subtitles::Watch::Unuse();
                Stillness::Unuse();
                HudStage::Leave(HudStage::Part::kParty);
            }

            void Configure(const Core::Json& a_settings) override { ApplyStyle(a_settings); }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<FollowersSurface>();
    }

    bool On()
    {
        return g_on;
    }

    void Reset()
    {
        g_actorCache.clear();
        g_cachedPortraits.clear();
        g_hasPortraits = false;
        g_lastParty.clear();
        g_hasLast = false;
    }

    void OnGameMessage(std::uint32_t a_type)
    {
        if (a_type == SKSE::MessagingInterface::kPreLoadGame || a_type == SKSE::MessagingInterface::kNewGame) {
            Reset();
        }
    }
}
