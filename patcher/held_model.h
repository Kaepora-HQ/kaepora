// A Spiritual Stone's scene plays clips of its own on its cast, which move only the model's Root and Skl_Root bones
// (read from the three scenes' clips), so every bone under Skl_Root keeps its rest.
#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

// Where the model's Skl_Root bone stands at rest, from the model's origin, in meters. The model is decompressed.
std::array<float, 3> SklRootAtRest(std::string_view model);

// The model with the item's hold-up pose as its rest, hung on Skl_Root. Each bone that hangs on Skl_Root takes its
// place in the pose relative to the model's origin, and each bone below them its place in the pose. Only those bones'
// records change. The game skins with the inverse bind matrices the model keeps, so a scene that moves Skl_Root alone
// draws the item as the pose does about the origin (seen in Ruto's scene).
//
// The pose is the one Rotate_GetDemo plays: Pose_GetDemo of one of the animation files, or else their Pose_Common
// (read from the items' animation set, which names both; which one it takes first is inferred). The model and the
// animation files are decompressed. Throws when they hold neither pose, or when it moves in time.
std::string HeldModel(std::string_view model, const std::vector<std::string>& animations);
