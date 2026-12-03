#pragma once

#include "seed_settings.h"
#include "soh/Enhancements/randomizer/randomizerEnums.h"

#include <set>
#include <span>
#include <vector>

void InitializeRandomizer();

// The options of the unmodified game into the seed context, then the settings the player chose over them. Generating a
// seed rewrites some options, so each seed starts with these, as in SoH's menu.
void SetOptions(const SeedSettings& settings);

// The stones and medallions Zelda waits for, held, before her escape past the castle's moat with the Door of Time's
// choice. None where she waits for King Dodongo and Barinade.
std::span<const RandomizerGet> RewardsAwaited(DoorOfTime door);

// SoH tricks whose rule is what the game asks. SoH's FinalizeSettings turns on these and no others.
extern const std::set<RandomizerTrick> enabledTricks;
