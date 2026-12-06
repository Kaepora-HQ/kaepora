#include "spin_swirl.h"

#include "bytes.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <vector>

namespace {

// The swirl's color is three channels piecewise linear in its position, compiled into the pixel shader of each of its
// passes as move and fused multiply-add instructions with 32-bit immediates (read with nvdisasm). Each value below is
// one channel's key or slope and belongs to that channel alone, so an immediate's channel is known by its value.
struct Immediate {
    uint32_t bits;
    size_t channel;
};
constexpr std::array Gradient = {
    Immediate{ 0x3E78F8FC, 0 }, Immediate{ 0x3EE6E6E7, 0 }, Immediate{ 0x3E189898, 0 }, Immediate{ 0x3F850503, 0 },
    Immediate{ 0x3E9A9A9B, 0 }, Immediate{ 0x40A00000, 1 }, Immediate{ 0x40323232, 1 }, Immediate{ 0x3F038384, 1 },
    Immediate{ 0x3F139394, 1 }, Immediate{ 0x41314142, 1 }, Immediate{ 0x40115151, 1 }, Immediate{ 0x3E08B447, 1 },
    Immediate{ 0x3EE2CD05, 1 }, Immediate{ 0x3F79F9FA, 2 }, Immediate{ 0x40400000, 2 }, Immediate{ 0x3F800000, 2 },
    Immediate{ 0x4121E1E2, 2 }, Immediate{ 0x40000000, 2 },
};
// The two immediates that place the position in the middle segment, which are no color.
constexpr std::array<uint32_t, 2> Position = { 0x4041F07D, 0xBF1B26CB };
// A pass's gradient starts with a move of the first segment's red slope, 1.0392, an immediate found in no other
// instruction of the bundle, and spans 31 instructions of 16 bytes that hold 26 immediates of the two kinds. An
// instruction's form is its low 12 bits and its immediate the 4 bytes after its first 4.
constexpr uint32_t Anchor = 0x3F850503;
constexpr size_t InstructionSize = 16;
constexpr size_t BlockLength = 31;
constexpr size_t BlockImmediates = 26;
constexpr uint64_t FormMask = 0xFFF;
constexpr uint64_t Move = 0x802;
constexpr uint64_t FusedMultiplyAdd = 0x423;
// The passes in the bundle's order: the spin's two, then the improved spin's two.
constexpr size_t Passes = 4;
// The gradient's color at its end, where the swirl is brightest.
constexpr std::array Own = { 38 / 255.0, 147 / 255.0, 1.0 };
constexpr std::string_view Remedy = "Set Spin Attack and Improved Spin to Vanilla in Colors, then use the seed again.";

std::vector<std::vector<size_t>> ColorImmediatesOfEachPass(std::string_view bundle) {
    const auto bytes = std::bit_cast<std::array<char, 4>>(Anchor);
    const std::string_view anchor(bytes.data(), bytes.size());
    std::vector<std::vector<size_t>> blocks;
    for (size_t at = bundle.find(anchor); at != std::string_view::npos; at = bundle.find(anchor, at + 1)) {
        const size_t start = at - 4;
        if ((ReadAt<uint64_t>(bundle, start) & FormMask) != Move) {
            continue;
        }
        std::vector<size_t>& block = blocks.emplace_back();
        size_t immediates = 0;
        for (size_t instruction = start; instruction < start + InstructionSize * BlockLength;
             instruction += InstructionSize) {
            const uint64_t word = ReadAt<uint64_t>(bundle, instruction);
            const uint32_t value = uint32_t(word >> 32);
            if ((word & FormMask) != Move && (word & FormMask) != FusedMultiplyAdd) {
                continue;
            }
            if (std::ranges::find(Gradient, value, &Immediate::bits) != Gradient.end()) {
                block.push_back(instruction + 4);
                ++immediates;
            } else if (std::ranges::find(Position, value) != Position.end()) {
                ++immediates;
            }
        }
        if (immediates != BlockImmediates) {
            throw std::runtime_error(
                std::format("the spin attack's swirl in this game file is not the one Kaepora knows. {}", Remedy));
        }
    }
    if (blocks.size() != Passes) {
        throw std::runtime_error(std::format(
            "the spin attack's swirl is in {} places of this game file, where Kaepora knows {}. {}", blocks.size(),
            Passes, Remedy));
    }
    return blocks;
}

} // namespace

std::string SetSwirlColors(std::string bundle, const SwirlColors& colors) {
    const std::vector<std::vector<size_t>> blocks = ColorImmediatesOfEachPass(bundle);
    for (size_t pass = 0; pass < Passes; ++pass) {
        const std::optional<std::array<double, 3>>& color = pass < Passes / 2 ? colors.spin : colors.improvedSpin;
        if (!color) {
            continue;
        }
        for (const size_t at : blocks[pass]) {
            const uint32_t bits = ReadAt<uint32_t>(bundle, at);
            const size_t channel = std::ranges::find(Gradient, bits, &Immediate::bits)->channel;
            const double factor = (*color)[channel] / Own[channel];
            WriteAt(bundle, at, std::bit_cast<uint32_t>(float(std::bit_cast<float>(bits) * factor)));
        }
    }
    return bundle;
}
