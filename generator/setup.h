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
// choice, and before her scene in the Temple of Time with the Rainbow Bridge's. None where she waits for bosses.
std::span<const RandomizerGet> RewardsAwaited(DoorOfTime door);
std::span<const RandomizerGet> RewardsAwaited(Bridge bridge);

// Whether the choice waits for bosses beaten. At "Vanilla" the Door of Time waits for Zelda's escape, which follows
// King Dodongo and Barinade. The bridge waits for her scene in the Temple of Time, which follows Bongo Bongo and
// Twinrova at "Vanilla" and all eight bosses at "All dungeons".
inline bool WaitsForBosses(DoorOfTime door) {
    return door == DoorOfTime::Vanilla;
}
inline bool WaitsForBosses(Bridge bridge) {
    return bridge == Bridge::Vanilla || bridge == Bridge::AllDungeons;
}

// SoH tricks whose rule is what the game asks. SoH's FinalizeSettings turns on these and no others.
extern const std::set<RandomizerTrick> enabledTricks;
