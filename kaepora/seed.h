#pragma once

#include "generator/seed_settings.h"

#include <filesystem>
#include <string>

// Generates the seed with the settings and writes its folder: the mod, which the emulator loads over the game, under
// romfs/ and, when the seed skips scenes, exefs/; checks.json; and spoiler.json. Throws when the folder exists or a
// step fails, and leaves no folder behind. The generator is one global state, so calls must not overlap.
void MakeSeed(const std::string& seed, const SeedSettings& settings, const std::filesystem::path& nup,
              const std::filesystem::path& seedDir);

// True when the seed's code, in exefs/, holds more than the skip of scenes that this version writes there: a seed from
// an older Kaepora, whose code only an emulator runs.
bool CodeHoldsMoreThanTheSkip(const std::filesystem::path& seedDir);
