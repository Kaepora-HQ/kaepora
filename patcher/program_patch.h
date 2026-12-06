// The patch to the game's program that every mod carries.
//
// Link's lift level never drops. Picking up a strength item sets the level to the item's grade, so the bracelet
// after either pair of gauntlets, or the Silver Gauntlets after the Golden, would lower what Link can lift. With the
// patch the level takes an item's grade only when the grade is at least the level.
//
// Link's dive depth never drops. Picking up a scale sets the depth to the scale's, so the Silver Scale after the
// Golden would lower how deep Link can dive. With the patch the depth takes a scale's only when it is at least as deep.
//
// With small keys that fit any lock, every small key counts in one shared count, wherever it is found, and every lock
// reads and spends that count, a cell of the Gerudo Fortress too. The game counts a key for the dungeon Link stands in,
// outside every dungeon for none, and a lock spends only its own dungeon's.
//
// With cutscenes skipped, the game presses Skip by itself on each scene a player could skip, the moment the scene
// allows it.
#pragma once

#include <string>
#include <string_view>

// The build ID of the program the patch changes, in hex. It names the patch's file, as the emulator applies a patch file
// only to the program whose build ID its name gives.
constexpr std::string_view PatchedBuildId = "E0F3CCFAF50065AE4EA01EB5AEB13B1A45DA3348";

// The patch as the IPS32 file the emulator reads from a mod's exefs folder.
std::string ProgramPatch(bool cutscenesSkipped, bool smallKeysFitAnyLock);
