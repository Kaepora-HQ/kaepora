// The materials of a model: a decompressed Model/*.bfres.zs file, BFRES version 10.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

struct Material {
    std::string name;
    std::vector<std::string> textures;
    // The values of four floats its shader reads, by the 64-bit hash of each one's name.
    std::map<uint64_t, std::array<float, 4>> parameters;
};

// Every material of the model, in the model's order.
std::vector<Material> ReadMaterials(std::string_view model);

// The model with the parameter of every material of this name set to the value. Only those 16 bytes of each material
// change. Throws, naming the model and the material, when the model has no material of the name or the material has no
// parameter of four floats by the hash.
std::string SetMaterialParameter(std::string_view model, std::string_view material, uint64_t parameter,
                                 const std::array<float, 4>& value);
