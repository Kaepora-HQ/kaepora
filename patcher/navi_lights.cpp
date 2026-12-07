#include "navi_lights.h"

#include "bytes.h"

#include <cstdint>
#include <format>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

// A light emitter holds its color in line as a property: a descriptor of 16 bytes, the property's name hash, its type
// and place, and its table, then four floats. Navi's three lights at a target are the only places in the game's
// Effect/static that hold this descriptor with her lock-on light's color, in the bundle's order the person's light,
// then the enemy's inside Jabu-Jabu, then the enemy's elsewhere (read).
constexpr size_t Descriptor = 16;
constexpr uint64_t ColorProperty = 0xD7A7E2F196D1AE04;
constexpr uint32_t InLineColor = 0x5809;
constexpr uint32_t InLineTable = 0x0C0D;
constexpr size_t Lights = 3;
constexpr std::string_view Remedy =
    "Set At a Person or Thing and At an Enemy to Vanilla in Colors, then use the seed again.";

std::string HeldLight() {
    std::string held(Descriptor + 16, '\0');
    WriteAt(held, 0, ColorProperty);
    WriteAt(held, 8, InLineColor);
    WriteAt(held, 12, InLineTable);
    for (size_t channel = 0; channel < NaviLockOnLight.size(); ++channel) {
        WriteAt(held, Descriptor + 4 * channel, NaviLockOnLight[channel]);
    }
    return held;
}

} // namespace

std::string SetNaviLights(std::string bundle, const NaviLights& lights) {
    const std::vector<size_t> places = FindAll(bundle, HeldLight());
    if (places.size() != Lights) {
        throw std::runtime_error(
            std::format("Navi's light at a target is in {} places of this game file, where Kaepora knows {}. {}",
                        places.size(), Lights, Remedy));
    }
    const std::optional<std::array<float, 3>>* const written[] = { &lights.person, &lights.enemy, &lights.enemy };
    for (size_t light = 0; light < Lights; ++light) {
        if (*written[light]) {
            for (size_t channel = 0; channel < 3; ++channel) {
                WriteAt(bundle, places[light] + Descriptor + 4 * channel, (**written[light])[channel]);
            }
        }
    }
    return bundle;
}
