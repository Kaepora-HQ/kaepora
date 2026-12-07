// The patch to the game's program that every mod carries. With cutscenes skipped, the game presses Skip by itself on
// each scene a player could skip, the moment the scene allows it.
#pragma once

#include <string>
#include <string_view>

// The build ID of the program the patch changes, in hex. It names the patch's file, as the emulator applies a patch
// file only to the program whose build ID its name gives.
constexpr std::string_view PatchedBuildId = "E0F3CCFAF50065AE4EA01EB5AEB13B1A45DA3348";

// The patch as the IPS32 file the emulator reads from a mod's exefs folder.
std::string ProgramPatch(bool cutscenesSkipped);
