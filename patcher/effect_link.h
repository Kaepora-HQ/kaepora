// The effect link file, an XLNK resource of version 0x24: for each user, an actor or anything else of the program's
// that plays effects, the calls that play the effect sets of the Effect/ bundles, each with a record of parameters that
// other calls may share.
#pragma once

#include <span>
#include <string>
#include <string_view>

// The game plays its effects from the update's file.
constexpr std::string_view EffectLinkPath = "ELink2/elink2.Product.110.belnk.zs";

// The color the game multiplies the colors of an effect set by, channel by channel, wherever this user plays it: 1
// keeps a channel as the effect set draws it, and a value above 1 brightens it.
struct EffectColor {
    // As the program names the user, such as Player.
    std::string user;
    // As its calls name it in their RuntimeAssetName, such as Ply_Attack_Rotation_00.
    std::string effectSet;
    float red;
    float green;
    float blue;
};

// The file, decompressed, with every call of each user that plays each effect set given that color in its Red, Green
// and Blue. The file grows, so its size table row must grow with it: each record a colored call uses is copied with the
// color to the end of the records, once for each color it takes, and a value the file lacks is added to the end of its
// values. Throws, naming the user, when the file has no user of the name, and naming the effect set too when the user
// plays it from no call.
std::string SetEffectColors(std::string_view link, std::span<const EffectColor> colors);
