#pragma once

#include <cstdint>
#include <format>
#include <string>
#include <string_view>

// The saved count of a shopkeeper's sales of the slot of its goods list.
inline std::string SoldCount(std::string_view shopkeeper, uint32_t slot) {
    return std::format("Shop_SoldNum.{}.{}", shopkeeper, slot);
}
