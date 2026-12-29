#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/Surfaces.h"
#include "surfaces/portraits/CustomImport.h"

// The portrait service: one studio portrait PNG for
// the player and each follower, taken when they join and again only when their look changes, and Lodestar's party
// list, kept in the cosave so a follower who isn't nearby keeps their slot.
namespace Lodestar::Portraits
{
    // Always on, "portraits" in the settings file, with no settings of its own: the settings screen offers its
    // Retake portraits button under HUD, as Portraits. The followers' pictures are kept up only while the follower
    // frame is shown (FollowerPictures).
    std::unique_ptr<Core::Surface> MakeSurface();

    // The cosave: record 'PRTR'.
    void Save(SKSE::SerializationInterface* a_save);
    bool Load(SKSE::SerializationInterface* a_save, std::uint32_t a_type, std::uint32_t a_version);
    void Revert();

    // SKSE's messages: kPostLoad finds Tailor, kPreLoadGame drops the capture under way.
    void OnGameMessage(std::uint32_t a_type);

    struct Portrait
    {
        std::uint32_t form = 0;
        std::string   name;
        std::string   file;  // "Lodestar/portraits/<key>-<fingerprint>.png", under Data\Magelight; "" before the first picture
        bool          nearby = false;
        bool          pending = false;
        bool          locked = false;
        bool          custom = false;
    };

    // The player first, then the party in the order they joined. Game thread.
    [[nodiscard]] std::vector<Portrait> PartyPortraits();

    // The player's alone, as PartyPortraits gives it first, for the player's frame beside the bars; its file is ""
    // while the portraits surface is off. Game thread.
    [[nodiscard]] Portrait PlayerPortrait();

    // The portraits surface is on: the follower frame draws nothing without the party list. Any thread.
    [[nodiscard]] bool On();

    // Monotonic counter bumped whenever player/party portrait state, membership, lock, or pending status changes. Any thread.
    [[nodiscard]] std::uint64_t Generation();

    // The follower frame is shown (its surface on) or hidden (hiding it saves GPU work by skipping follower
    // captures). Hidden, no follower's look is read or picture taken, and their gear changes are not
    // heard: the player's picture alone is kept up. Shown again, a follower whose look changed meanwhile is taken
    // again. The party list is kept either way. Any thread.
    void FollowerPictures(bool a_on);

    // One character's picture (the player, 0x14, or a follower in the party) taken again. Returns false if a_form
    // is unknown or currently locked. Game thread.
    bool Retake(std::uint32_t a_form);

    // The player's picture alone taken again. Game thread.
    bool RetakePlayer();

    // Locks or unlocks a character's portrait (player 0x14 or a party follower). Locked portraits are never
    // overwritten by appearance changes or RetakeAll. Returns false if a_form is unknown. Game thread.
    bool SetLocked(std::uint32_t a_form, bool a_locked);

    // Every unlocked character's picture taken again. Game thread.
    void RetakeAll();

    // Unlocks a character's portrait (clearing custom status as well) and queues a fresh live-camera retake.
    // Returns false if a_form is unknown. Game thread.
    bool UnlockAndRetake(std::uint32_t a_form);

    struct ImportResult
    {
        bool          ok = false;
        std::uint32_t form = 0;
        std::string   file;
        std::string   error;
    };

    // Decodes, crops, resizes (512x512 sRGB PNG), and imports a user-supplied image from disk to replace
    // a_form's portrait (player 0x14 or a party follower). Automatically locks the portrait as custom until
    // replaced again via ImportCustom or unlocked via Retake / SetLocked. Game thread; callback runs on game thread.
    void ImportCustom(std::uint32_t a_form, std::filesystem::path a_sourcePath, ImportCrop a_crop,
        std::function<void(ImportResult)> a_onDone);

    // Folder where portrait PNGs and index.json are stored ("Data/Magelight/Lodestar/portraits"). Any thread.
    [[nodiscard]] std::filesystem::path PortraitsFolder();
}
