#include "surfaces/portraits/Look.h"

#include <format>

namespace Lodestar::Portraits::Look
{
    namespace
    {
        constexpr float kCalmFace = 0.05f;

        // "<plugin>|<local id>", or "runtime|<id>" for a form made while playing.
        std::string FormText(const RE::TESForm* a_form)
        {
            if (!a_form) {
                return "-";
            }
            const auto* file = a_form->GetFile(0);
            if (!file) {
                return std::format("runtime|{:08x}", a_form->GetFormID());
            }
            return std::format("{}|{:06x}", file->GetFilename(), a_form->GetLocalFormID());
        }

        std::string TextureName(const RE::NiPointer<RE::NiSourceTexture>& a_texture)
        {
            return a_texture && !a_texture->name.empty() ? a_texture->name.c_str() : "";
        }

        std::string Colour(float a_r, float a_g, float a_b)
        {
            return std::format("{:.2f},{:.2f},{:.2f}", a_r, a_g, a_b);
        }

        // Below the root only: the game culls the whole third-person root in first person. Worn weapons count as
        // hidden: the portrait leaves them out (Render.cpp).
        bool Hidden(const RE::NiAVObject* a_object, const RE::NiAVObject* a_root)
        {
            for (auto* at = a_object; at && at != a_root; at = at->parent) {
                if (at->GetFlags().any(RE::NiAVObject::Flag::kHidden) || at->GetAppCulled() ||
                    (kHideWornWeapons && at != a_object && WornWeaponNode(at->name.c_str()))) {
                    return true;
                }
            }
            return false;
        }

        float Most(const RE::BSFaceGenKeyframeMultiple& a_keys, std::uint32_t a_from, std::uint32_t a_to)
        {
            float most = 0.0f;
            for (std::uint32_t i = a_from; i < a_to && i < a_keys.count && a_keys.values; ++i) {
                most = (std::max)(most, a_keys.values[i]);
            }
            return most;
        }

        // A shape as text: its name, its textures and its tint.
        std::string ShapeText(RE::BSGeometry& a_geometry, RE::BSLightingShaderMaterialBase& a_material)
        {
            std::string tint = "1.00,1.00,1.00";
            std::string tintTexture;
            switch (a_material.GetFeature()) {
            case RE::BSShaderMaterial::Feature::kHairTint:
                {
                    const auto& c = static_cast<RE::BSLightingShaderMaterialHairTint&>(a_material).tintColor;
                    tint = Colour(c.red, c.green, c.blue);
                    break;
                }
            case RE::BSShaderMaterial::Feature::kFaceGenRGBTint:
                {
                    const auto& c = static_cast<RE::BSLightingShaderMaterialFacegenTint&>(a_material).tintColor;
                    tint = Colour(c.red, c.green, c.blue);
                    break;
                }
            case RE::BSShaderMaterial::Feature::kFaceGen:
                tintTexture = TextureName(static_cast<RE::BSLightingShaderMaterialFacegen&>(a_material).tintTexture);
                break;
            default:
                break;
            }
            // The sections the game switched off (the hair under a wig): a change there is a change of look.
            std::string hidden;
            if (const auto* dismember = netimmerse_cast<RE::BSDismemberSkinInstance*>(a_geometry.GetGeometryRuntimeData().skinInstance.get())) {
                const auto& sections = dismember->GetRuntimeData();
                for (std::int32_t i = 0; sections.partitions && i < sections.numPartitions; ++i) {
                    if (!sections.partitions[i].editorVisible) {
                        hidden += std::format("{},", sections.partitions[i].slot);
                    }
                }
            }
            return std::format("{}|{};{};{}|{}|{}", a_geometry.name.c_str(), TextureName(a_material.diffuseTexture), TextureName(a_material.normalTexture),
                tintTexture, tint, hidden);
        }
    }

    bool JoinsParty(RE::Actor& a_actor)
    {
        return !a_actor.IsPlayerRef() && a_actor.IsPlayerTeammate() && !a_actor.IsCommandedActor() && !a_actor.IsHorse() && !a_actor.IsDead();
    }

    LookParts Read(RE::Actor& a_actor)
    {
        LookParts look;
        auto*     base = a_actor.GetActorBase();
        look.race = FormText(a_actor.GetRace());
        look.sex = base && base->GetSex() == RE::SEX::kFemale ? 1 : 0;
        look.weight = base ? base->weight : 0.0f;

        // Worn armour as the game shows it: each armour addon on the body once, in one pass over the biped (asking
        // slot by slot builds the whole inventory each time). Shields stay out with the worn weapons.
        if (const auto& biped = a_actor.GetBiped2()) {
            std::vector<const RE::TESObjectARMA*> addons;
            for (const auto& object : biped->objects) {
                const auto* armor = object.item ? object.item->As<RE::TESObjectARMO>() : nullptr;
                if (!armor || !object.addon || (kHideWornWeapons && armor->IsShield()) || std::ranges::find(addons, object.addon) != addons.end()) {
                    continue;
                }
                addons.push_back(object.addon);
                const char* model = object.addon->bipedModels[look.sex].GetModel();
                look.worn.push_back(std::format("{}|{}|{}", FormText(armor), FormText(object.addon), model ? model : ""));
            }
        }

        // Head parts and face sliders, from the NPC that gives the face (a levelled one's template).
        const RE::TESNPC* face = base ? base->GetRootFaceNPC() : nullptr;
        face = face ? face : base;
        if (face && face->headParts) {
            for (std::int8_t i = 0; i < face->numHeadParts; ++i) {
                look.headParts.push_back(FormText(face->headParts[i]));
            }
        }
        if (face && face->faceData) {
            std::string sliders = "face|";
            for (const float morph : face->faceData->morphs) {
                sliders += std::format("{:.2f},", morph);
            }
            for (const auto part : face->faceData->parts) {
                sliders += std::format("{},", part);
            }
            look.shapes.push_back(std::move(sliders));
        }

        // The player's tint layers: skin tone, makeup and warpaint (their face tint has no file of its own).
        if (a_actor.IsPlayerRef()) {
            for (const auto* mask : RE::PlayerCharacter::GetSingleton()->GetPlayerRuntimeData().tintMasks) {
                if (mask && mask->alpha > 0.0f) {
                    look.shapes.push_back(std::format("tint|{}|{},{},{}|{:.2f}", mask->texture ? mask->texture->textureName.c_str() : "",
                        mask->color.red, mask->color.green, mask->color.blue, mask->alpha));
                }
            }
        }

        // What the 3D shows: Tailor's wig and hair colour, RaceMenu overlays, dyes, anything that changes a look
        // without an event.
        if (auto* root = a_actor.Get3D(false)) {
            RE::BSVisit::TraverseScenegraphGeometries(root, [&](RE::BSGeometry* a_geometry) {
                auto* lighting = netimmerse_cast<RE::BSLightingShaderProperty*>(a_geometry->GetGeometryRuntimeData().shaderProperty.get());
                if (lighting && lighting->material && !Hidden(a_geometry, root)) {
                    look.shapes.push_back(ShapeText(*a_geometry, *static_cast<RE::BSLightingShaderMaterialBase*>(lighting->material)));
                }
                return RE::BSVisit::BSVisitControl::kContinue;
            });
        }
        return look;
    }

    bool Calm(RE::Actor& a_actor)
    {
        return a_actor.Get3D(false) != nullptr && !a_actor.IsDead() && !a_actor.IsInCombat();
    }

    Face ReadFace(RE::Actor& a_actor)
    {
        Face  face;
        auto* data = a_actor.GetFaceGenAnimationData();
        if (!data) {
            return face;
        }
        face.blink = Most(data->modifier3, 0, 2);  // modifiers 0 and 1: blink left, blink right
        face.speech = Most(data->phoneme3, 0, 0xFFFF);
        face.calm = face.blink <= kCalmFace && face.speech <= kCalmFace;
        return face;
    }

    std::string FaceValues(RE::Actor& a_actor)
    {
        auto* data = a_actor.GetFaceGenAnimationData();
        if (!data) {
            return "no face animation";
        }
        const std::pair<const char*, const RE::BSFaceGenKeyframeMultiple*> arrays[] = {
            { "expression", &data->expressionKeyFrame },
            { "expression2", &data->expressionKeyFrame2 },
            { "modifier", &data->modifierKeyFrame },
            { "phoneme", &data->phenomeKeyFrame },
            { "custom", &data->customKeyFrame },
            { "expression3", &data->expression3 },
            { "modifier1", &data->modifier1 },
            { "modifier3", &data->modifier3 },
            { "phoneme1", &data->phoneme1 },
            { "phoneme3", &data->phoneme3 },
            { "custom1", &data->custom1 },
            { "custom3", &data->custom3 },
        };
        std::string told;
        for (const auto& [name, keys] : arrays) {
            told += std::format("{}{} {}:{:.2f}", told.empty() ? "" : ", ", name, keys->count, Most(*keys, 0, 0xFFFF));
        }
        return told;
    }
}
