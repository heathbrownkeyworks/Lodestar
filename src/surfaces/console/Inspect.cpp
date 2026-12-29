#include "surfaces/console/Inspect.h"

#include "surfaces/console/Model.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>

#undef GetObject

namespace Lodestar::Console::Inspect
{
    namespace
    {
        constexpr float kRadToDeg = 180.0f / std::numbers::pi_v<float>;

        std::string SafeStr(const char* a_s)
        {
            return a_s ? std::string{ a_s } : std::string{};
        }

        std::string FormEditorId(const RE::TESForm* a_form)
        {
            if (!a_form) {
                return {};
            }
            const char* edid = a_form->GetFormEditorID();
            return edid ? std::string{ edid } : std::string{};
        }

        std::string FormDisplayName(const RE::TESForm* a_form)
        {
            if (!a_form) {
                return {};
            }
            if (const auto* ref = a_form->As<RE::TESObjectREFR>()) {
                if (const char* name = const_cast<RE::TESObjectREFR*>(ref)->GetDisplayFullName(); name && *name) {
                    return name;
                }
                if (const auto* base = ref->GetBaseObject()) {
                    if (const char* bname = base->GetName(); bname && *bname) {
                        return bname;
                    }
                    if (auto edid = FormEditorId(base); !edid.empty()) {
                        return edid;
                    }
                }
            }
            if (const char* name = a_form->GetName(); name && *name) {
                return name;
            }
            if (auto edid = FormEditorId(a_form); !edid.empty()) {
                return edid;
            }
            return std::format("[{}]", RE::FormTypeToString(a_form->GetFormType()));
        }

        std::string FileName(const RE::TESFile* a_file)
        {
            if (!a_file) {
                return {};
            }
            return SafeStr(a_file->GetFilename().data());
        }

        Core::Json ModChain(const RE::TESForm* a_form)
        {
            Core::Json chain = Core::Json::array();
            if (!a_form) {
                return chain;
            }
            if (const auto* files = a_form->sourceFiles.array) {
                for (const auto* file : *files) {
                    if (file) {
                        chain.push_back(FileName(file));
                    }
                }
            }
            return chain;
        }

        std::string DefinedIn(const RE::TESForm* a_form)
        {
            if (!a_form) {
                return {};
            }
            if (a_form->IsDynamicForm()) {
                return "Dynamic (Runtime)";
            }
            const auto* file = a_form->GetFile(0);
            return file ? FileName(file) : std::string{};
        }

        std::string LastModifiedBy(const RE::TESForm* a_form)
        {
            if (!a_form) {
                return {};
            }
            if (a_form->IsDynamicForm()) {
                return "Dynamic (Runtime)";
            }
            const auto* file = a_form->GetFile(-1);
            return file ? FileName(file) : std::string{};
        }

        Core::Json FormLink(const RE::TESForm* a_form)
        {
            if (!a_form) {
                return nullptr;
            }
            return {
                { "id", Model::FormatFormId(a_form->GetFormID()) },
                { "name", FormDisplayName(a_form) },
                { "editorId", FormEditorId(a_form) },
                { "type", std::string{ RE::FormTypeToString(a_form->GetFormType()) } },
                { "mod", LastModifiedBy(a_form) },
            };
        }

        Core::Json KeywordsOf(const RE::TESForm* a_form)
        {
            Core::Json out = Core::Json::array();
            if (!a_form) {
                return out;
            }
            const auto* kw = a_form->As<RE::BGSKeywordForm>();
            if (!kw) {
                return out;
            }
            kw->ForEachKeyword([&](RE::BGSKeyword* a_k) {
                if (a_k) {
                    out.push_back({
                        { "id", Model::FormatFormId(a_k->GetFormID()) },
                        { "editorId", FormEditorId(a_k) },
                        { "mod", LastModifiedBy(a_k) },
                    });
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
            return out;
        }

        Core::Json ModelOf(const RE::TESForm* a_form)
        {
            if (!a_form) {
                return nullptr;
            }
            const auto* model = a_form->As<RE::TESModel>();
            if (!model) {
                return nullptr;
            }
            const std::string path = SafeStr(model->GetModel());
            if (path.empty()) {
                return nullptr;
            }
            Core::Json swaps = Core::Json::array();
            if (const auto* swap = a_form->As<RE::TESModelTextureSwap>(); swap && swap->alternateTextures && swap->numAlternateTextures > 0) {
                for (std::uint32_t i = 0; i < swap->numAlternateTextures; ++i) {
                    const auto& alt = swap->alternateTextures[i];
                    swaps.push_back({
                        { "name", SafeStr(alt.name3D.c_str()) },
                        { "index", alt.index3D },
                        { "txst", FormLink(alt.textureSet) },
                    });
                }
            }
            return { { "path", path }, { "swaps", std::move(swaps) } };
        }

        const char* LockLevelName(RE::LOCK_LEVEL a_level)
        {
            switch (a_level) {
            case RE::LOCK_LEVEL::kUnlocked:
                return "Unlocked";
            case RE::LOCK_LEVEL::kVeryEasy:
                return "Novice";
            case RE::LOCK_LEVEL::kEasy:
                return "Apprentice";
            case RE::LOCK_LEVEL::kAverage:
                return "Adept";
            case RE::LOCK_LEVEL::kHard:
                return "Expert";
            case RE::LOCK_LEVEL::kVeryHard:
                return "Master";
            case RE::LOCK_LEVEL::kRequiresKey:
                return "Requires Key";
            default:
                return "Unknown";
            }
        }

        const char* HeadPartTypeName(RE::BGSHeadPart::HeadPartType a_type)
        {
            switch (a_type) {
            case RE::BGSHeadPart::HeadPartType::kMisc:
                return "Misc";
            case RE::BGSHeadPart::HeadPartType::kFace:
                return "Face";
            case RE::BGSHeadPart::HeadPartType::kEyes:
                return "Eyes";
            case RE::BGSHeadPart::HeadPartType::kHair:
                return "Hair";
            case RE::BGSHeadPart::HeadPartType::kFacialHair:
                return "Facial Hair";
            case RE::BGSHeadPart::HeadPartType::kScar:
                return "Scar";
            case RE::BGSHeadPart::HeadPartType::kEyebrows:
                return "Eyebrows";
            default:
                return "Part";
            }
        }

        double Round1(float a_v)
        {
            return std::round(static_cast<double>(a_v) * 10.0) / 10.0;
        }

        double Round2(float a_v)
        {
            return std::round(static_cast<double>(a_v) * 100.0) / 100.0;
        }

        struct AvSpec
        {
            const char*      group;
            const char*      name;
            RE::ActorValue   av;
        };

        constexpr AvSpec kActorValues[] = {
            // Vitals
            { "Vitals", "Health", RE::ActorValue::kHealth },
            { "Vitals", "Magicka", RE::ActorValue::kMagicka },
            { "Vitals", "Stamina", RE::ActorValue::kStamina },
            { "Vitals", "Heal Rate", RE::ActorValue::kHealRate },
            { "Vitals", "Magicka Rate", RE::ActorValue::kMagickaRate },
            { "Vitals", "Stamina Rate", RE::ActorValue::kStaminaRate },
            { "Vitals", "Carry Weight", RE::ActorValue::kCarryWeight },
            // Combat
            { "Combat", "Armor Rating", RE::ActorValue::kDamageResist },
            { "Combat", "Speed Mult", RE::ActorValue::kSpeedMult },
            { "Combat", "Attack Damage Mult", RE::ActorValue::kAttackDamageMult },
            { "Combat", "Weapon Speed Mult", RE::ActorValue::kWeaponSpeedMult },
            { "Combat", "Crit Chance", RE::ActorValue::kCriticalChance },
            { "Combat", "Unarmed Damage", RE::ActorValue::kMeleeDamage },
            { "Combat", "Shout Recovery Mult", RE::ActorValue::kShoutRecoveryMult },
            // Resistances
            { "Resistances", "Magic Resist", RE::ActorValue::kResistMagic },
            { "Resistances", "Fire Resist", RE::ActorValue::kResistFire },
            { "Resistances", "Frost Resist", RE::ActorValue::kResistFrost },
            { "Resistances", "Shock Resist", RE::ActorValue::kResistShock },
            { "Resistances", "Poison Resist", RE::ActorValue::kPoisonResist },
            { "Resistances", "Disease Resist", RE::ActorValue::kResistDisease },
            { "Resistances", "Spell Absorb", RE::ActorValue::kAbsorbChance },
            // Skills
            { "Skills", "One-Handed", RE::ActorValue::kOneHanded },
            { "Skills", "Two-Handed", RE::ActorValue::kTwoHanded },
            { "Skills", "Archery", RE::ActorValue::kArchery },
            { "Skills", "Block", RE::ActorValue::kBlock },
            { "Skills", "Smithing", RE::ActorValue::kSmithing },
            { "Skills", "Heavy Armor", RE::ActorValue::kHeavyArmor },
            { "Skills", "Light Armor", RE::ActorValue::kLightArmor },
            { "Skills", "Pickpocket", RE::ActorValue::kPickpocket },
            { "Skills", "Lockpicking", RE::ActorValue::kLockpicking },
            { "Skills", "Sneak", RE::ActorValue::kSneak },
            { "Skills", "Alchemy", RE::ActorValue::kAlchemy },
            { "Skills", "Speech", RE::ActorValue::kSpeech },
            { "Skills", "Alteration", RE::ActorValue::kAlteration },
            { "Skills", "Conjuration", RE::ActorValue::kConjuration },
            { "Skills", "Destruction", RE::ActorValue::kDestruction },
            { "Skills", "Illusion", RE::ActorValue::kIllusion },
            { "Skills", "Restoration", RE::ActorValue::kRestoration },
            { "Skills", "Enchanting", RE::ActorValue::kEnchanting },
            // AI
            { "AI", "Aggression", RE::ActorValue::kAggression },
            { "AI", "Confidence", RE::ActorValue::kConfidence },
            { "AI", "Energy", RE::ActorValue::kEnergy },
            { "AI", "Morality", RE::ActorValue::kMorality },
            { "AI", "Mood", RE::ActorValue::kMood },
            { "AI", "Assistance", RE::ActorValue::kAssistance },
        };

        Core::Json InspectActor(RE::Actor* a_actor)
        {
            auto* avOwner = a_actor->AsActorValueOwner();
            auto* npc = a_actor->GetActorBase();

            Core::Json vitals = Core::Json::object();
            if (avOwner) {
                vitals = {
                    { "health", Round1(avOwner->GetActorValue(RE::ActorValue::kHealth)) },
                    { "healthBase", Round1(avOwner->GetBaseActorValue(RE::ActorValue::kHealth)) },
                    { "healthMax", Round1(avOwner->GetPermanentActorValue(RE::ActorValue::kHealth)) },
                    { "magicka", Round1(avOwner->GetActorValue(RE::ActorValue::kMagicka)) },
                    { "magickaBase", Round1(avOwner->GetBaseActorValue(RE::ActorValue::kMagicka)) },
                    { "magickaMax", Round1(avOwner->GetPermanentActorValue(RE::ActorValue::kMagicka)) },
                    { "stamina", Round1(avOwner->GetActorValue(RE::ActorValue::kStamina)) },
                    { "staminaBase", Round1(avOwner->GetBaseActorValue(RE::ActorValue::kStamina)) },
                    { "staminaMax", Round1(avOwner->GetPermanentActorValue(RE::ActorValue::kStamina)) },
                };
            }

            Core::Json actorValues = Core::Json::array();
            if (avOwner) {
                for (const auto& spec : kActorValues) {
                    const double cur = Round1(avOwner->GetActorValue(spec.av));
                    const double base = Round1(avOwner->GetBaseActorValue(spec.av));
                    const double perm = Round1(avOwner->GetPermanentActorValue(spec.av));
                    actorValues.push_back({
                        { "group", spec.group },
                        { "name", spec.name },
                        { "current", cur },
                        { "base", base },
                        { "max", perm },
                    });
                }
            }

            // Factions
            Core::Json factions = Core::Json::array();
            a_actor->VisitFactions([&](RE::TESFaction* a_faction, std::int8_t a_rank) {
                if (a_faction) {
                    factions.push_back({
                        { "id", Model::FormatFormId(a_faction->GetFormID()) },
                        { "name", FormDisplayName(a_faction) },
                        { "editorId", FormEditorId(a_faction) },
                        { "rank", static_cast<int>(a_rank) },
                        { "mod", LastModifiedBy(a_faction) },
                    });
                }
                return false;  // continue
            });

            // Spells & Shouts
            Core::Json spells = Core::Json::array();
            auto       pushSpell = [&](const RE::SpellItem* a_spell, const char* a_source) {
                if (!a_spell) {
                    return;
                }
                spells.push_back({
                    { "id", Model::FormatFormId(a_spell->GetFormID()) },
                    { "name", FormDisplayName(a_spell) },
                    { "type", "SPEL" },
                    { "cost", static_cast<int>(a_spell->CalculateMagickaCost(a_actor)) },
                    { "source", a_source },
                    { "mod", LastModifiedBy(a_spell) },
                });
            };
            if (npc) {
                if (const auto* sl = npc->GetSpellList()) {
                    if (sl->spells) {
                        for (std::uint32_t i = 0; i < sl->numSpells; ++i) {
                            pushSpell(sl->spells[i], "Base");
                        }
                    }
                    if (sl->shouts) {
                        for (std::uint32_t i = 0; i < sl->numShouts; ++i) {
                            if (const auto* shout = sl->shouts[i]) {
                                spells.push_back({
                                    { "id", Model::FormatFormId(shout->GetFormID()) },
                                    { "name", FormDisplayName(shout) },
                                    { "type", "SHOU" },
                                    { "cost", 0 },
                                    { "source", "Base" },
                                    { "mod", LastModifiedBy(shout) },
                                });
                            }
                        }
                    }
                }
            }
            for (const auto* spell : a_actor->GetActorRuntimeData().addedSpells) {
                pushSpell(spell, "Added");
            }

            // Perks
            Core::Json perks = Core::Json::array();
            if (npc && npc->perks && npc->perkCount > 0) {
                for (std::uint32_t i = 0; i < npc->perkCount; ++i) {
                    if (const auto* perk = npc->perks[i].perk) {
                        perks.push_back({
                            { "id", Model::FormatFormId(perk->GetFormID()) },
                            { "name", FormDisplayName(perk) },
                            { "editorId", FormEditorId(perk) },
                            { "rank", static_cast<int>(npc->perks[i].currentRank) },
                            { "mod", LastModifiedBy(perk) },
                        });
                    }
                }
            }
            if (a_actor->IsPlayerRef()) {
                if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                    for (const auto& entry : player->GetPlayerRuntimeData().addedPerks) {
                        if (entry && entry->perk) {
                            perks.push_back({
                                { "id", Model::FormatFormId(entry->perk->GetFormID()) },
                                { "name", FormDisplayName(entry->perk) },
                                { "editorId", FormEditorId(entry->perk) },
                                { "rank", static_cast<int>(entry->currentRank) },
                                { "mod", LastModifiedBy(entry->perk) },
                            });
                        }
                    }
                }
            }

            // Active Magic Effects
            Core::Json activeEffects = Core::Json::array();
            if (auto* magicTarget = a_actor->AsMagicTarget()) {
                if (auto* list = magicTarget->GetActiveEffectList()) {
                    for (const auto* eff : *list) {
                        if (!eff) {
                            continue;
                        }
                        const auto* baseEff = eff->GetBaseObject();
                        const auto* spell = eff->spell;
                        const float dur = eff->duration;
                        const float rem = dur > 0.0f ? (std::max)(0.0f, dur - eff->elapsedSeconds) : 0.0f;
                        activeEffects.push_back({
                            { "id", baseEff ? Model::FormatFormId(baseEff->GetFormID()) : "" },
                            { "name", baseEff ? FormDisplayName(baseEff) : "Unknown Effect" },
                            { "spellId", spell ? Model::FormatFormId(spell->GetFormID()) : "" },
                            { "spellName", spell ? FormDisplayName(spell) : "" },
                            { "magnitude", Round1(eff->magnitude) },
                            { "duration", Round1(dur) },
                            { "remaining", Round1(rem) },
                            { "inactive", eff->flags.any(RE::ActiveEffect::Flag::kInactive) },
                            { "detrimental", baseEff && baseEff->IsDetrimental() },
                        });
                    }
                }
            }

            // Head parts (appearance)
            Core::Json headParts = Core::Json::array();
            if (npc && npc->headParts && npc->numHeadParts > 0) {
                for (std::int8_t i = 0; i < npc->numHeadParts; ++i) {
                    if (const auto* hp = npc->headParts[i]) {
                        headParts.push_back({
                            { "id", Model::FormatFormId(hp->GetFormID()) },
                            { "name", FormDisplayName(hp) },
                            { "editorId", FormEditorId(hp) },
                            { "partType", HeadPartTypeName(hp->type.get()) },
                            { "mod", LastModifiedBy(hp) },
                        });
                    }
                }
            }

            const bool isPcMult = npc && npc->HasPCLevelMult();
            const std::string sex = npc ? (npc->IsFemale() ? "Female" : "Male") : "Unknown";

            Core::Json out{
                { "level", static_cast<int>(a_actor->GetLevel()) },
                { "isPcLevelMult", isPcMult },
                { "levelMin", npc ? static_cast<int>(npc->actorData.calcLevelMin) : 0 },
                { "levelMax", npc ? static_cast<int>(npc->actorData.calcLevelMax) : 0 },
                { "sex", sex },
                { "height", Round2(a_actor->GetScale()) },
                { "weight", Round1(a_actor->GetWeight()) },
                { "essential", a_actor->IsEssential() },
                { "protected", npc && npc->IsProtected() },
                { "ghost", a_actor->IsGhost() },
                { "dead", a_actor->IsDead() },
                { "inCombat", a_actor->IsInCombat() },
                { "follower", a_actor->IsPlayerTeammate() },
                { "race", FormLink(a_actor->GetRace()) },
                { "classForm", npc ? FormLink(npc->npcClass) : Core::Json(nullptr) },
                { "combatStyle", npc ? FormLink(npc->combatStyle) : Core::Json(nullptr) },
                { "voiceType", npc ? FormLink(npc->voiceType) : Core::Json(nullptr) },
                { "outfit", npc ? FormLink(npc->defaultOutfit) : Core::Json(nullptr) },
                { "sleepOutfit", npc ? FormLink(npc->sleepOutfit) : Core::Json(nullptr) },
                { "crimeFaction", FormLink(a_actor->GetCrimeFaction()) },
                { "currentPackage", FormLink(a_actor->GetCurrentPackage()) },
                { "vitals", std::move(vitals) },
                { "actorValues", std::move(actorValues) },
                { "factions", std::move(factions) },
                { "spells", std::move(spells) },
                { "perks", std::move(perks) },
                { "activeEffects", std::move(activeEffects) },
                { "headParts", std::move(headParts) },
            };
            return out;
        }

        Core::Json InspectInventory(RE::TESObjectREFR* a_ref)
        {
            Core::Json items = Core::Json::array();
            if (!a_ref) {
                return items;
            }
            const auto inv = a_ref->GetInventory();
            struct Row
            {
                bool        equipped;
                std::string name;
                Core::Json  json;
            };
            std::vector<Row> rows;
            rows.reserve(inv.size());
            for (const auto& [obj, pair] : inv) {
                if (!obj || pair.first <= 0) {
                    continue;
                }
                const auto& entry = pair.second;
                const bool  equipped = entry && entry->IsWorn();
                const bool  enchanted = entry && entry->IsEnchanted();
                const bool  read = [&] {
                    const auto* book = obj->As<RE::TESObjectBOOK>();
                    return book && book->IsRead();
                }();
                std::string name = entry ? SafeStr(entry->GetDisplayName()) : FormDisplayName(obj);
                if (name.empty()) {
                    name = FormDisplayName(obj);
                }
                const int    value = entry ? entry->GetValue() : obj->GetGoldValue();
                const double weight = Round2(obj->GetWeight());
                rows.push_back(Row{
                    .equipped = equipped,
                    .name = name,
                    .json = {
                        { "id", Model::FormatFormId(obj->GetFormID()) },
                        { "name", name },
                        { "type", std::string{ RE::FormTypeToString(obj->GetFormType()) } },
                        { "count", pair.first },
                        { "value", value },
                        { "weight", weight },
                        { "equipped", equipped },
                        { "enchanted", enchanted },
                        { "read", read },
                        { "mod", LastModifiedBy(obj) },
                    },
                });
            }
            std::ranges::sort(rows, [](const Row& a, const Row& b) {
                if (a.equipped != b.equipped) {
                    return a.equipped > b.equipped;
                }
                return a.name < b.name;
            });
            constexpr std::size_t kCap = 400;
            const std::size_t     n = (std::min)(rows.size(), kCap);
            for (std::size_t i = 0; i < n; ++i) {
                items.push_back(std::move(rows[i].json));
            }
            return items;
        }

        void FormatVmVar(const RE::BSScript::Variable& a_var, std::string& a_typeOut, std::string& a_valOut,
            std::string& a_formIdOut, RE::BSScript::IObjectHandlePolicy* a_policy)
        {
            const auto rawType = a_var.GetType().GetUnmangledRawType();
            a_formIdOut.clear();
            if (a_var.IsNoneObject() || a_var.IsNoneArray()) {
                a_typeOut = "None";
                a_valOut = "None";
                return;
            }
            if (a_var.IsBool()) {
                a_typeOut = "Bool";
                a_valOut = a_var.GetBool() ? "true" : "false";
            } else if (a_var.IsInt()) {
                a_typeOut = "Int";
                a_valOut = std::to_string(a_var.GetSInt());
            } else if (a_var.IsFloat()) {
                a_typeOut = "Float";
                a_valOut = std::format("{:.3f}", a_var.GetFloat());
            } else if (a_var.IsString()) {
                a_typeOut = "String";
                a_valOut = std::format("\"{}\"", a_var.GetString());
            } else if (a_var.IsArray()) {
                a_typeOut = "Array";
                const auto arr = a_var.GetArray();
                a_valOut = arr ? std::format("[{} elements]", arr->size()) : "None[]";
            } else if (a_var.IsObject()) {
                const auto obj = a_var.GetObject();
                const auto* ti = obj ? obj->GetTypeInfo() : nullptr;
                a_typeOut = ti && ti->GetName() ? ti->GetName() : "Object";
                if (obj && a_policy) {
                    const auto handle = obj->GetHandle();
                    const auto formId = static_cast<RE::FormID>(handle & 0xFFFFFFFFu);
                    if (formId != 0) {
                        if (const auto* form = RE::TESForm::LookupByID(formId)) {
                            a_formIdOut = Model::FormatFormId(formId);
                            a_valOut = std::format("{} ({})", FormDisplayName(form), a_formIdOut);
                            return;
                        }
                    }
                }
                a_valOut = obj ? std::format("<{}>", a_typeOut) : "None";
            } else {
                a_typeOut = std::format("Type({})", static_cast<int>(rawType));
                a_valOut = "None";
            }
        }

        void CollectScriptsForHandle(RE::BSScript::Internal::VirtualMachine* a_vm, RE::VMHandle a_handle,
            const char* a_source, Core::Json& a_out)
        {
            if (!a_vm || !a_handle) {
                return;
            }
            std::vector<RE::BSTSmartPointer<RE::BSScript::Object>> objects;
            {
                RE::BSSpinLockGuard lock(a_vm->attachedScriptsLock);
                const auto          it = a_vm->attachedScripts.find(a_handle);
                if (it == a_vm->attachedScripts.end()) {
                    return;
                }
                objects.reserve(it->second.size());
                for (const auto& attached : it->second) {
                    if (auto* raw = attached.get()) {
                        objects.emplace_back(raw);
                    }
                }
            }
            auto* policy = a_vm->GetObjectHandlePolicy();
            for (const auto& attached : objects) {
                const auto* obj = attached.get();
                if (!obj || !obj->IsValid() || !obj->IsConstructed() || !obj->IsInitialized()) {
                    continue;
                }
                const auto* typeInfo = obj->GetTypeInfo();
                if (!typeInfo) {
                    continue;
                }
                Core::Json vars = Core::Json::array();
                // Walk type hierarchy (capped at 64 vars total for responsiveness)
                constexpr std::size_t kMaxVars = 64;
                for (const auto* ti = typeInfo; ti && vars.size() < kMaxVars; ti = ti->GetParent()) {
                    if (!ti->IsLinked() || !ti->data) {
                        continue;
                    }
                    const auto propCount = ti->GetNumProperties();
                    const auto* props = ti->GetPropertyIter();
                    if (props && propCount > 0) {
                        for (std::uint32_t i = 0; i < propCount && vars.size() < kMaxVars; ++i) {
                            const auto& propName = props[i].name;
                            if (const auto* var = obj->GetProperty(propName)) {
                                std::string t, v, fid;
                                FormatVmVar(*var, t, v, fid, policy);
                                vars.push_back({
                                    { "name", SafeStr(propName.c_str()) },
                                    { "type", std::move(t) },
                                    { "value", std::move(v) },
                                    { "formId", std::move(fid) },
                                    { "prop", true },
                                });
                            }
                        }
                    }
                    const auto varCount = ti->GetNumVariables();
                    const auto* viter = ti->GetVariableIter();
                    if (viter && varCount > 0) {
                        for (std::uint32_t i = 0; i < varCount && vars.size() < kMaxVars; ++i) {
                            const auto& vname = viter[i].name;
                            if (const auto* var = obj->GetVariable(vname)) {
                                std::string t, v, fid;
                                FormatVmVar(*var, t, v, fid, policy);
                                vars.push_back({
                                    { "name", SafeStr(vname.c_str()) },
                                    { "type", std::move(t) },
                                    { "value", std::move(v) },
                                    { "formId", std::move(fid) },
                                    { "prop", false },
                                });
                            }
                        }
                    }
                }
                a_out.push_back({
                    { "name", SafeStr(typeInfo->GetName()) },
                    { "state", SafeStr(obj->currentState.c_str()) },
                    { "source", a_source },
                    { "vars", std::move(vars) },
                });
            }
        }
    }

    Core::Json InspectRef(RE::TESObjectREFR* a_ref)
    {
        if (!a_ref) {
            return nullptr;
        }
        const auto* base = a_ref->GetBaseObject();
        const auto  pos = a_ref->GetPosition();
        const auto  rot = a_ref->GetAngle();

        Core::Json enableParent = nullptr;
        if (const auto* ep = a_ref->extraList.GetByType<RE::ExtraEnableStateParent>()) {
            const auto parentPtr = ep->parent.get();
            enableParent = {
                { "id", parentPtr ? Model::FormatFormId(parentPtr->GetFormID()) : "" },
                { "name", parentPtr ? FormDisplayName(parentPtr.get()) : "None" },
                { "opposite", (ep->flags & 1) != 0 },
            };
        }

        Core::Json lockInfo = nullptr;
        if (const auto* exLock = a_ref->extraList.GetByType<RE::ExtraLock>(); exLock && exLock->lock) {
            lockInfo = {
                { "locked", exLock->lock->IsLocked() },
                { "level", LockLevelName(exLock->lock->GetLockLevel(a_ref)) },
                { "key", FormLink(exLock->lock->key) },
            };
        }

        Core::Json owner = nullptr;
        if (const auto* exOwn = a_ref->extraList.GetByType<RE::ExtraOwnership>(); exOwn && exOwn->owner) {
            owner = FormLink(exOwn->owner);
        }

        auto* actor = a_ref->As<RE::Actor>();
        const bool isContainer = actor != nullptr || (base && base->GetFormType() == RE::FormType::Container);

        Core::Json out{
            { "isRef", true },
            { "id", Model::FormatFormId(a_ref->GetFormID()) },
            { "baseId", base ? Model::FormatFormId(base->GetFormID()) : "" },
            { "name", FormDisplayName(a_ref) },
            { "editorId", FormEditorId(a_ref) },
            { "baseEditorId", FormEditorId(base) },
            { "formType", base ? std::string{ RE::FormTypeToString(base->GetFormType()) } : std::string{ RE::FormTypeToString(a_ref->GetFormType()) } },
            { "refFormType", std::string{ RE::FormTypeToString(a_ref->GetFormType()) } },
            { "isActor", actor != nullptr },
            { "isContainer", isContainer },
            { "isPlayer", a_ref->IsPlayerRef() },
            { "disabled", a_ref->IsDisabled() },
            { "deleted", a_ref->IsDeleted() },
            { "dynamic", a_ref->IsDynamicForm() },
            { "definedIn", DefinedIn(a_ref) },
            { "lastModifiedBy", LastModifiedBy(a_ref) },
            { "baseDefinedIn", DefinedIn(base) },
            { "baseLastModifiedBy", LastModifiedBy(base) },
            { "modChain", ModChain(a_ref) },
            { "baseModChain", ModChain(base) },
            { "position", { { "x", Round1(pos.x) }, { "y", Round1(pos.y) }, { "z", Round1(pos.z) } } },
            { "rotation", { { "x", Round1(rot.x * kRadToDeg) }, { "y", Round1(rot.y * kRadToDeg) }, { "z", Round1(rot.z * kRadToDeg) } } },
            { "scale", Round2(a_ref->GetScale()) },
            { "cell", FormLink(a_ref->GetParentCell()) },
            { "location", FormLink(a_ref->GetCurrentLocation()) },
            { "worldspace", FormLink(a_ref->GetWorldspace()) },
            { "enableParent", std::move(enableParent) },
            { "lock", std::move(lockInfo) },
            { "owner", std::move(owner) },
            { "model", ModelOf(base) },
            { "keywords", KeywordsOf(base) },
        };

        if (actor) {
            out["actor"] = InspectActor(actor);
        }
        if (isContainer) {
            out["inventory"] = InspectInventory(a_ref);
        }
        return out;
    }

    Core::Json InspectForm(RE::TESForm* a_form)
    {
        if (!a_form) {
            return nullptr;
        }
        if (auto* ref = a_form->As<RE::TESObjectREFR>()) {
            return InspectRef(ref);
        }

        Core::Json details = Core::Json::array();
        auto       addField = [&](const char* k, std::string v, Core::Json link = nullptr) {
            details.push_back({ { "key", k }, { "value", std::move(v) }, { "link", std::move(link) } });
        };

        if (const auto* weap = a_form->As<RE::TESObjectWEAP>()) {
            addField("Damage", std::to_string(weap->GetAttackDamage()));
            addField("Crit Damage", std::to_string(weap->GetCritDamage()));
            addField("Speed", std::format("{:.2f}", weap->GetSpeed()));
            addField("Reach", std::format("{:.2f}", weap->GetReach()));
            addField("Weight", std::format("{:.2f}", weap->GetWeight()));
            addField("Value", std::to_string(weap->GetGoldValue()));
            if (weap->formEnchanting) {
                addField("Enchantment", FormDisplayName(weap->formEnchanting), FormLink(weap->formEnchanting));
            }
        } else if (auto* armo = a_form->As<RE::TESObjectARMO>()) {
            addField("Armor Rating", std::format("{:.1f}", armo->GetArmorRating()));
            addField("Weight", std::format("{:.2f}", armo->GetWeight()));
            addField("Value", std::to_string(armo->GetGoldValue()));
            if (armo->formEnchanting) {
                addField("Enchantment", FormDisplayName(armo->formEnchanting), FormLink(armo->formEnchanting));
            }
        } else if (const auto* magic = a_form->As<RE::MagicItem>()) {
            addField("Effects", std::to_string(magic->effects.size()));
            for (const auto* eff : magic->effects) {
                if (eff && eff->baseEffect) {
                    addField("Effect",
                        std::format("{} (Mag {:.1f}, Dur {}s)", FormDisplayName(eff->baseEffect), eff->GetMagnitude(), eff->GetDuration()),
                        FormLink(eff->baseEffect));
                }
            }
        } else if (const auto* mgef = a_form->As<RE::EffectSetting>()) {
            addField("Base Cost", std::format("{:.2f}", mgef->data.baseCost));
            addField("Hostile", mgef->IsHostile() ? "Yes" : "No");
            addField("Detrimental", mgef->IsDetrimental() ? "Yes" : "No");
        } else if (const auto* quest = a_form->As<RE::TESQuest>()) {
            addField("Running", quest->IsRunning() ? "Yes" : "No");
            addField("Completed", quest->IsCompleted() ? "Yes" : "No");
            addField("Enabled", quest->IsEnabled() ? "Yes" : "No");
            addField("Current Stage", std::to_string(quest->GetCurrentStageID()));
            addField("Priority", std::to_string(static_cast<int>(quest->data.priority)));
            addField("Aliases", std::to_string(quest->aliases.size()));
        } else if (const auto* glob = a_form->As<RE::TESGlobal>()) {
            addField("Value", std::format("{:.3f}", glob->value));
        } else if (const auto* faction = a_form->As<RE::TESFaction>()) {
            addField("Hidden From PC", faction->HiddenFromNPC() ? "Yes" : "No");
            addField("Tracks Crime", faction->TracksCrimes() ? "Yes" : "No");
            addField("Vendor", faction->IsVendor() ? "Yes" : "No");
        } else if (const auto* npc = a_form->As<RE::TESNPC>()) {
            addField("Sex", npc->IsFemale() ? "Female" : "Male");
            addField("Essential", npc->IsEssential() ? "Yes" : "No");
            addField("Protected", npc->IsProtected() ? "Yes" : "No");
            addField("Unique", npc->IsUnique() ? "Yes" : "No");
            addField("Weight", std::format("{:.1f}", npc->weight));
            if (npc->race) {
                addField("Race", FormDisplayName(npc->race), FormLink(npc->race));
            }
            if (npc->npcClass) {
                addField("Class", FormDisplayName(npc->npcClass), FormLink(npc->npcClass));
            }
            if (npc->defaultOutfit) {
                addField("Default Outfit", FormDisplayName(npc->defaultOutfit), FormLink(npc->defaultOutfit));
            }
        } else if (const auto* bound = a_form->As<RE::TESBoundObject>()) {
            addField("Weight", std::format("{:.2f}", bound->GetWeight()));
            addField("Value", std::to_string(bound->GetGoldValue()));
        }

        return {
            { "isRef", false },
            { "id", Model::FormatFormId(a_form->GetFormID()) },
            { "baseId", Model::FormatFormId(a_form->GetFormID()) },
            { "name", FormDisplayName(a_form) },
            { "editorId", FormEditorId(a_form) },
            { "baseEditorId", FormEditorId(a_form) },
            { "formType", std::string{ RE::FormTypeToString(a_form->GetFormType()) } },
            { "definedIn", DefinedIn(a_form) },
            { "lastModifiedBy", LastModifiedBy(a_form) },
            { "modChain", ModChain(a_form) },
            { "dynamic", a_form->IsDynamicForm() },
            { "model", ModelOf(a_form) },
            { "keywords", KeywordsOf(a_form) },
            { "details", std::move(details) },
        };
    }

    Core::Json InspectScriptsAndAliases(RE::TESForm* a_form)
    {
        Core::Json scripts = Core::Json::array();
        Core::Json aliases = Core::Json::array();
        if (!a_form) {
            return { { "scripts", std::move(scripts) }, { "aliases", std::move(aliases) } };
        }

        if (auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton()) {
            if (auto* policy = vm->GetObjectHandlePolicy()) {
                const auto handle = policy->GetHandleForObject(a_form->GetFormType(), a_form);
                CollectScriptsForHandle(vm, handle, a_form->As<RE::TESObjectREFR>() ? "Reference" : "Form", scripts);
                if (const auto* ref = a_form->As<RE::TESObjectREFR>()) {
                    if (auto* base = ref->GetBaseObject()) {
                        const auto baseHandle = policy->GetHandleForObject(base->GetFormType(), base);
                        if (baseHandle != handle) {
                            CollectScriptsForHandle(vm, baseHandle, "Base", scripts);
                        }
                    }
                }
            }
        }

        if (auto* ref = a_form->As<RE::TESObjectREFR>()) {
            const auto targetHandle = ref->GetHandle();
            if (targetHandle) {
                if (auto* dh = RE::TESDataHandler::GetSingleton()) {
                    for (auto* quest : dh->GetFormArray<RE::TESQuest>()) {
                        if (!quest || !quest->IsRunning()) {
                            continue;
                        }
                        RE::BSReadLockGuard lock(quest->aliasAccessLock);
                        for (const auto& [aliasId, handle] : quest->refAliasMap) {
                            if (handle != targetHandle) {
                                continue;
                            }
                            std::string aliasName;
                            for (const auto* alias : quest->aliases) {
                                if (alias && alias->aliasID == aliasId) {
                                    aliasName = SafeStr(alias->aliasName.c_str());
                                    break;
                                }
                            }
                            aliases.push_back({
                                { "questId", Model::FormatFormId(quest->GetFormID()) },
                                { "questName", FormDisplayName(quest) },
                                { "questEditorId", FormEditorId(quest) },
                                { "questStage", static_cast<int>(quest->GetCurrentStageID()) },
                                { "aliasId", aliasId },
                                { "aliasName", aliasName.empty() ? std::format("Alias #{}", aliasId) : aliasName },
                                { "mod", LastModifiedBy(quest) },
                            });
                        }
                    }
                }
            }
        }

        return {
            { "formId", Model::FormatFormId(a_form->GetFormID()) },
            { "scripts", std::move(scripts) },
            { "aliases", std::move(aliases) },
        };
    }

    Core::Json InspectWorld()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* cell = player ? player->GetParentCell() : nullptr;
        auto* ws = player ? player->GetWorldspace() : nullptr;
        auto* loc = player ? player->GetCurrentLocation() : nullptr;
        auto* sky = RE::Sky::GetSingleton();
        auto* cal = RE::Calendar::GetSingleton();

        Core::Json cellInfo = nullptr;
        if (cell) {
            const bool interior = cell->IsInteriorCell();
            const auto coords = cell->GetCoordinates();
            const auto* exAc = cell->extraList.GetByType<RE::ExtraCellAcousticSpace>();
            const auto* exMu = cell->extraList.GetByType<RE::ExtraCellMusicType>();
            const auto* exIm = cell->extraList.GetByType<RE::ExtraCellImageSpace>();
            cellInfo = {
                { "id", Model::FormatFormId(cell->GetFormID()) },
                { "name", FormDisplayName(cell) },
                { "editorId", FormEditorId(cell) },
                { "interior", interior },
                { "gridX", (!interior && coords) ? coords->cellX : 0 },
                { "gridY", (!interior && coords) ? coords->cellY : 0 },
                { "definedIn", DefinedIn(cell) },
                { "lastModifiedBy", LastModifiedBy(cell) },
                { "modChain", ModChain(cell) },
                { "lightingTemplate", FormLink(cell->GetRuntimeData().lightingTemplate) },
                { "acousticSpace", FormLink(exAc ? exAc->space : nullptr) },
                { "musicType", FormLink(exMu ? exMu->type : nullptr) },
                { "imageSpace", FormLink(exIm ? exIm->imageSpace : nullptr) },
            };
        }

        Core::Json locInfo = nullptr;
        if (loc) {
            locInfo = {
                { "id", Model::FormatFormId(loc->GetFormID()) },
                { "name", FormDisplayName(loc) },
                { "editorId", FormEditorId(loc) },
                { "cleared", loc->IsCleared() },
                { "parent", FormLink(loc->parentLoc) },
                { "mod", LastModifiedBy(loc) },
            };
        }

        Core::Json weather = nullptr;
        if (sky) {
            weather = {
                { "current", FormLink(sky->currentWeather) },
                { "last", FormLink(sky->lastWeather) },
                { "transition", Round2(sky->currentWeatherPct) },
                { "climate", FormLink(sky->currentClimate) },
            };
        }

        Core::Json time = nullptr;
        if (cal) {
            time = {
                { "hour", Round2(cal->GetHour()) },
                { "day", static_cast<int>(cal->GetDay()) },
                { "month", cal->GetMonthName() },
                { "year", static_cast<int>(cal->GetYear()) },
                { "timescale", Round1(cal->GetTimescale()) },
                { "daysPassed", Round1(cal->GetDaysPassed()) },
            };
        }

        Core::Json playerPos = nullptr;
        if (player) {
            const auto p = player->GetPosition();
            const auto r = player->GetAngle();
            playerPos = {
                { "x", Round1(p.x) },
                { "y", Round1(p.y) },
                { "z", Round1(p.z) },
                { "yaw", Round1(r.z * kRadToDeg) },
            };
        }

        return {
            { "cell", std::move(cellInfo) },
            { "worldspace", FormLink(ws) },
            { "location", std::move(locInfo) },
            { "weather", std::move(weather) },
            { "time", std::move(time) },
            { "playerPos", std::move(playerPos) },
        };
    }
}
