// The patch to the game's program that every mod carries.
//
// Link's lift level never drops. Picking up a strength item sets the level to the item's grade, so the bracelet
// after either pair of gauntlets, or the Silver Gauntlets after the Golden, would lower what Link can lift. With the
// patch the level takes an item's grade only when the grade is at least the level.
//
// Link's dive depth never drops. Picking up a scale sets the depth to the scale's, so the Silver Scale after the
// Golden would lower how deep Link can dive. With the patch the depth takes a scale's only when it is at least as deep.
//
// A boss key, map or compass counts from any chest. The large chest's event flow sets a dungeon's own value for one,
// and the small chest's does not, so from a small chest the boss door would stay chained and the map gray. With the
// patch the function that adds an item to Link's pouch sets the value for these three as the large chest does.
//
// A map, compass, boss key or small key named for its dungeon, as Map_ForestTemple, counts for that dungeon wherever it
// is found. The game counts a dungeon item for the dungeon Link stands in, and outside every dungeon for none, so with
// the patch the same function sets the values of the dungeon the item's name gives. Only a mod with such an item
// carries this part, and only a mod with such a boss key or small key the part for its kind.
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
#include <vector>

// The build ID of the program the patch changes, in hex. It names the patch's file, as the emulator applies a patch file
// only to the program whose build ID its name gives.
constexpr std::string_view PatchedBuildId = "E0F3CCFAF50065AE4EA01EB5AEB13B1A45DA3348";

// The patch as the IPS32 file the emulator reads from a mod's exefs folder.
// dungeonItemCopies are the names of the seed's dungeon items named for their dungeon, as Map_ForestTemple, and name no
// small key when smallKeysFitAnyLock.
std::string ProgramPatch(bool cutscenesSkipped, const std::vector<std::string>& dungeonItemCopies,
                         bool smallKeysFitAnyLock);
