#include "effect_link.h"

#include "bytes.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <format>
#include <map>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

constexpr std::string_view Magic = "XLNK";
constexpr uint32_t Version = 0x24;

// The header's fields. The value count is how many values the asset parameter records hold. The records end where the
// trigger overwrite parameters start.
constexpr size_t FileSize = 0x04;
constexpr size_t ValueCount = 0x0C;
constexpr size_t RecordCount = 0x10;
constexpr size_t RecordsEnd = 0x18;
constexpr size_t LocalNames = 0x20;
constexpr size_t LocalNameCount = 0x28;
constexpr size_t LocalEnumCount = 0x2C;
constexpr size_t DirectCount = 0x30;
constexpr size_t Users = 0x40;
constexpr size_t UserCount = 0x48;
constexpr size_t Conditions = 0x50;
constexpr size_t Names = 0x58;
// The positions the header holds, from the start of the file.
constexpr std::array Positions = { RecordsEnd, LocalNames, Users, Conditions, Names };
// The CRC-32 of each user's name, then from the next multiple of 8 each user's position, then the parameter
// definitions: their size, the user parameter count at 4, the asset parameter count at 8 and the trigger parameter
// count at 16, and from 0x18 on 0x18 bytes for each parameter, its name's offset first, in a pool after the last. The
// asset parameter records start at the next multiple of 8 after the definitions.
constexpr size_t UserHashes = 0x60;
constexpr size_t DefinitionsSize = 0x18;
constexpr size_t DefinitionSize = 0x18;
// A user: its local property count at 4 and its call count at 8, and from 0x38 on an 8-byte name offset for each
// local property, a 4-byte value for each user parameter, a 2-byte entry for each call, and from the next multiple of 4
// the calls. A call's flags mark a container in bit 0, and an asset call's parameters are a record at an offset from
// the first record.
constexpr size_t UserHeaderSize = 0x38;
constexpr size_t CallSize = 0x30;
constexpr size_t CallFlags = 0x0A;
constexpr size_t CallParameters = 0x20;
constexpr uint16_t ContainerFlag = 1;
// A record is a 64-bit mask of the parameters it sets, then a 4-byte value for each, in the order of the bits. A
// value's top byte is its kind: 0 for an index in the direct value table, 1 for an offset in the name table, and others
// for curves, random ranges and the like.
constexpr uint32_t DirectValue = 0;
constexpr uint32_t StringValue = 1;

size_t ValueIndex(uint64_t mask, int bit) {
    return size_t(std::popcount(mask & ((uint64_t(1) << bit) - 1)));
}

} // namespace

std::string SetEffectColors(std::string_view link, std::span<const EffectColor> colors) {
    if (!link.starts_with(Magic) || ReadAt<uint32_t>(link, 0x08) != Version) {
        throw std::runtime_error(std::format("not an XLNK file of version {:#x}", Version));
    }
    const uint32_t userCount = ReadAt<uint32_t>(link, UserCount);
    const size_t userPositions = AlignUp(UserHashes + 4 * size_t(userCount), 8);
    const size_t definitions = userPositions + 8 * size_t(userCount);
    const uint32_t userParameters = ReadAt<uint32_t>(link, definitions + 4);
    const uint32_t assetParameters = ReadAt<uint32_t>(link, definitions + 8);
    const size_t pool = definitions + DefinitionsSize +
                        DefinitionSize * (userParameters + assetParameters + ReadAt<uint32_t>(link, definitions + 16));
    const size_t records = AlignUp(definitions + ReadAt<uint32_t>(link, definitions), 8);
    const size_t recordsEnd = ReadAt<uint64_t>(link, RecordsEnd);
    const size_t directs = ReadAt<uint64_t>(link, LocalNames) + 8 * (size_t(ReadAt<uint32_t>(link, LocalNameCount)) +
                                                                     ReadAt<uint32_t>(link, LocalEnumCount));
    const uint32_t directCount = ReadAt<uint32_t>(link, DirectCount);
    const size_t directsEnd = directs + 4 * size_t(directCount);
    const size_t names = ReadAt<uint64_t>(link, Names);

    const auto bit = [&](std::string_view name) {
        for (uint32_t parameter = 0; parameter < assetParameters; ++parameter) {
            const size_t definition = definitions + DefinitionsSize + DefinitionSize * (userParameters + parameter);
            if (StringAt(link, pool + ReadAt<uint64_t>(link, definition)) == name) {
                return int(parameter);
            }
        }
        throw std::runtime_error(std::format("the effect link file defines no asset parameter {}", name));
    };
    const int effectSetBit = bit("RuntimeAssetName");
    const std::array channelBits = { bit("Red"), bit("Green"), bit("Blue") };
    const uint64_t channelMask =
        (uint64_t(1) << channelBits[0]) | (uint64_t(1) << channelBits[1]) | (uint64_t(1) << channelBits[2]);

    std::vector<uint32_t> directValues(directCount);
    for (size_t value = 0; value < directValues.size(); ++value) {
        directValues[value] = ReadAt<uint32_t>(link, directs + 4 * value);
    }
    const auto direct = [&](float value) {
        const uint32_t bits = std::bit_cast<uint32_t>(value);
        const auto found = std::ranges::find(directValues, bits);
        if (found == directValues.end()) {
            directValues.push_back(bits);
            return uint32_t(directValues.size() - 1);
        }
        return uint32_t(found - directValues.begin());
    };

    std::vector<uint32_t> hashes(userCount);
    for (uint32_t user = 0; user < userCount; ++user) {
        hashes[user] = ReadAt<uint32_t>(link, UserHashes + 4 * size_t(user));
    }
    std::map<std::pair<uint32_t, std::string_view>, std::array<uint32_t, 3>> asked;
    for (const EffectColor& color : colors) {
        const uint32_t hash = Crc32(color.user);
        if (std::ranges::find(hashes, hash) == hashes.end()) {
            throw std::runtime_error(std::format("{}: the effect link file has no user of this name", color.user));
        }
        asked[{ hash, color.effectSet }] = { direct(color.red), direct(color.green), direct(color.blue) };
    }

    std::map<std::pair<size_t, std::array<uint32_t, 3>>, size_t> copies;
    std::string added;
    uint32_t addedValues = 0;
    std::vector<std::pair<size_t, size_t>> colored;
    std::set<std::pair<uint32_t, std::string_view>> played;
    for (uint32_t user = 0; user < userCount; ++user) {
        const size_t at = ReadAt<uint64_t>(link, userPositions + 8 * size_t(user));
        const uint32_t calls = ReadAt<uint32_t>(link, at + 8);
        const size_t callTable = AlignUp(at + UserHeaderSize + 8 * size_t(ReadAt<uint16_t>(link, at + 4)) +
                                             4 * size_t(userParameters) + 2 * size_t(calls),
                                         4);
        for (size_t call = callTable; call < callTable + CallSize * calls; call += CallSize) {
            if ((ReadAt<uint16_t>(link, call + CallFlags) & ContainerFlag) != 0) {
                continue;
            }
            const size_t offset = ReadAt<uint64_t>(link, call + CallParameters);
            const uint64_t mask = ReadAt<uint64_t>(link, records + offset);
            std::array<uint32_t, 64> recordValues{};
            for (int parameter = 0; parameter < 64; ++parameter) {
                if ((mask >> parameter & 1) != 0) {
                    recordValues[parameter] =
                        ReadAt<uint32_t>(link, records + offset + 8 + 4 * ValueIndex(mask, parameter));
                }
            }
            const uint32_t effectSet = recordValues[effectSetBit];
            if ((mask >> effectSetBit & 1) == 0 || effectSet >> 24 != StringValue) {
                continue;
            }
            const std::pair<uint32_t, std::string_view> key = { hashes[user],
                                                                StringAt(link, names + (effectSet & 0xFFFFFF)) };
            const auto color = asked.find(key);
            if (color == asked.end()) {
                continue;
            }
            played.insert(key);
            const auto [copy, isNew] =
                copies.try_emplace({ offset, color->second }, recordsEnd - records + added.size());
            if (isNew) {
                for (size_t channel = 0; channel < channelBits.size(); ++channel) {
                    recordValues[channelBits[channel]] = DirectValue << 24 | color->second[channel];
                }
                const uint64_t withColor = mask | channelMask;
                std::string record(8 + 4 * size_t(std::popcount(withColor)), '\0');
                WriteAt(record, 0, withColor);
                for (int parameter = 0; parameter < 64; ++parameter) {
                    if ((withColor >> parameter & 1) != 0) {
                        WriteAt(record, 8 + 4 * ValueIndex(withColor, parameter), recordValues[parameter]);
                    }
                }
                added += record;
                addedValues += uint32_t(std::popcount(withColor));
            }
            colored.emplace_back(call, copy->second);
        }
    }
    for (const EffectColor& color : colors) {
        if (!played.contains({ Crc32(color.user), color.effectSet })) {
            throw std::runtime_error(
                std::format("{}: no call of this user plays the effect set {}", color.user, color.effectSet));
        }
    }

    const size_t addedDirects = directValues.size() - directCount;
    std::string written(link.substr(0, recordsEnd));
    written += added;
    written += link.substr(recordsEnd, directsEnd - recordsEnd);
    for (size_t value = directCount; value < directValues.size(); ++value) {
        written.append(4, '\0');
        WriteAt(written, written.size() - 4, directValues[value]);
    }
    written += link.substr(directsEnd);

    const auto moved = [&](size_t position) {
        return position >= directsEnd   ? position + added.size() + 4 * addedDirects
               : position >= recordsEnd ? position + added.size()
                                        : position;
    };
    WriteAt(written, FileSize, uint32_t(written.size()));
    WriteAt(written, ValueCount, ReadAt<uint32_t>(link, ValueCount) + addedValues);
    WriteAt(written, RecordCount, ReadAt<uint32_t>(link, RecordCount) + uint32_t(copies.size()));
    WriteAt(written, DirectCount, uint32_t(directValues.size()));
    for (const size_t position : Positions) {
        WriteAt(written, position, uint64_t(moved(ReadAt<uint64_t>(link, position))));
    }
    for (uint32_t user = 0; user < userCount; ++user) {
        const size_t position = userPositions + 8 * size_t(user);
        WriteAt(written, position, uint64_t(moved(ReadAt<uint64_t>(link, position))));
    }
    for (const auto [call, offset] : colored) {
        WriteAt(written, moved(call) + CallParameters, uint64_t(offset));
    }
    return written;
}
