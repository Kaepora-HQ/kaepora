#include "materials.h"

#include "bfres.h"
#include "bytes.h"

#include <algorithm>
#include <format>
#include <span>
#include <stdexcept>

namespace {

// Every model file of the game holds one model, whose materials follow one another. A material names its shading
// model's table of parameters through its shader info; each parameter's value lies in the material's own buffer.
constexpr std::string_view FresMagic = "FRES";
constexpr size_t FresName = 0x20;
constexpr std::string_view FmdlMagic = "FMDL";
constexpr size_t FmdlMaterials = 0x38;
constexpr size_t FmdlMaterialCount = 0x6C;
constexpr std::string_view FmatMagic = "FMAT";
constexpr size_t FmatSize = 0xB0;
constexpr size_t FmatName = 0x08;
constexpr size_t FmatShaderInfo = 0x10;
constexpr size_t FmatTextures = 0x20;
constexpr size_t FmatValues = 0x58;
constexpr size_t FmatTextureCount = 0xA3;
constexpr size_t ShadingParameters = 0x20;
constexpr size_t ShadingParameterCount = 0x4A;
constexpr size_t ParameterSize = 0x18;
constexpr size_t ParameterHash = 0x08;
constexpr size_t ParameterValue = 0x10;
constexpr size_t ParameterType = 0x12;
constexpr uint8_t FourFloats = 0x0F;

std::vector<size_t> MaterialsAt(std::string_view model) {
    const uint64_t fmdl = ReadAt<uint64_t>(model, FresModel);
    if (!model.starts_with(FresMagic) || model.substr(fmdl, 4) != FmdlMagic) {
        throw std::runtime_error("not a model");
    }
    const uint64_t first = ReadAt<uint64_t>(model, fmdl + FmdlMaterials);
    std::vector<size_t> materials;
    for (uint16_t i = 0; i < ReadAt<uint16_t>(model, fmdl + FmdlMaterialCount); ++i) {
        materials.push_back(first + i * FmatSize);
        if (model.substr(materials.back(), 4) != FmatMagic) {
            throw std::runtime_error(
                std::format("{}: material {} is not where the model says", NameAt(model, FresName), i));
        }
    }
    return materials;
}

struct Parameter {
    uint64_t hash;
    size_t valueAt;
};

std::vector<Parameter> FourFloatParameters(std::string_view model, size_t fmat) {
    const uint64_t shading = ReadAt<uint64_t>(model, ReadAt<uint64_t>(model, fmat + FmatShaderInfo));
    const uint64_t table = ReadAt<uint64_t>(model, shading + ShadingParameters);
    const uint64_t values = ReadAt<uint64_t>(model, fmat + FmatValues);
    std::vector<Parameter> parameters;
    for (uint16_t i = 0; i < ReadAt<uint16_t>(model, shading + ShadingParameterCount); ++i) {
        const size_t entry = table + i * ParameterSize;
        if (ReadAt<uint8_t>(model, entry + ParameterType) == FourFloats) {
            parameters.push_back({ .hash = ReadAt<uint64_t>(model, entry + ParameterHash),
                                   .valueAt = values + ReadAt<uint16_t>(model, entry + ParameterValue) });
        }
    }
    return parameters;
}

} // namespace

std::vector<Material> ReadMaterials(std::string_view model) {
    std::vector<Material> materials;
    for (const size_t fmat : MaterialsAt(model)) {
        Material& material = materials.emplace_back(Material{ .name = std::string(NameAt(model, fmat + FmatName)) });
        const uint64_t textures = ReadAt<uint64_t>(model, fmat + FmatTextures);
        for (uint8_t i = 0; i < ReadAt<uint8_t>(model, fmat + FmatTextureCount); ++i) {
            material.textures.emplace_back(NameAt(model, textures + 8 * i));
        }
        for (const Parameter& parameter : FourFloatParameters(model, fmat)) {
            material.parameters[parameter.hash] = ReadAt<std::array<float, 4>>(model, parameter.valueAt);
        }
    }
    return materials;
}

static std::string SetFloats(std::string_view model, std::string_view material, uint64_t parameter,
                             std::span<const float> value) {
    std::string written(model);
    bool found = false;
    for (const size_t fmat : MaterialsAt(model)) {
        if (NameAt(model, fmat + FmatName) != material) {
            continue;
        }
        found = true;
        const std::vector<Parameter> parameters = FourFloatParameters(model, fmat);
        const auto named = std::ranges::find(parameters, parameter, &Parameter::hash);
        if (named == parameters.end()) {
            throw std::runtime_error(std::format("{}: material {} has no parameter {:016x} of four floats",
                                                 NameAt(model, FresName), material, parameter));
        }
        for (size_t i = 0; i < value.size(); ++i) {
            WriteAt(written, named->valueAt + i * sizeof(float), value[i]);
        }
    }
    if (!found) {
        throw std::runtime_error(std::format("{}: no material {}", NameAt(model, FresName), material));
    }
    return written;
}

std::string SetMaterialParameter(std::string_view model, std::string_view material, uint64_t parameter,
                                 const std::array<float, 4>& value) {
    return SetFloats(model, material, parameter, value);
}

std::string SetMaterialParameter(std::string_view model, std::string_view material, uint64_t parameter,
                                 const std::array<float, 3>& value) {
    return SetFloats(model, material, parameter, value);
}

std::string RenameModelTexture(std::string_view model, std::string_view from, std::string_view to) {
    if (to.size() != from.size()) {
        throw std::runtime_error(
            std::format("{}: {} cannot be renamed {}, a name of another length", NameAt(model, FresName), from, to));
    }
    // The address of each string of the name, and how many of the materials' texture slots point at it.
    std::map<uint64_t, size_t> strings;
    for (const size_t fmat : MaterialsAt(model)) {
        const uint64_t textures = ReadAt<uint64_t>(model, fmat + FmatTextures);
        for (uint8_t i = 0; i < ReadAt<uint8_t>(model, fmat + FmatTextureCount); ++i) {
            if (NameAt(model, textures + 8 * i) == from) {
                ++strings[ReadAt<uint64_t>(model, textures + 8 * i)];
            }
        }
    }
    if (strings.empty()) {
        throw std::runtime_error(std::format("{}: no material names the texture {}", NameAt(model, FresName), from));
    }
    std::string written(model);
    for (const auto [address, slots] : strings) {
        size_t pointers = 0;
        for (size_t at = 0; at + sizeof(uint64_t) <= model.size(); at += sizeof(uint64_t)) {
            pointers += ReadAt<uint64_t>(model, at) == address;
        }
        if (pointers != slots) {
            throw std::runtime_error(std::format("{}: the string of the texture name {} names something else too",
                                                 NameAt(model, FresName), from));
        }
        written.replace(address + 2, to.size(), to);
    }
    return written;
}
