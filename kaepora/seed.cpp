#include "seed.h"

#include "generator/generate.h"
#include "mod.h"
#include "program_patch.h"

#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <system_error>

void MakeSeed(const std::string& seed, const SeedSettings& settings, const std::filesystem::path& nup,
              const std::filesystem::path& seedDir) {
    // A file left by another seed would stay in the mod, so the folder must be new.
    if (std::filesystem::exists(seedDir)) {
        throw std::runtime_error(std::format("{}: already exists", seedDir.string()));
    }
    const GeneratedSeed generated = Generate(seed, settings);
    const std::map<std::string, std::string> files = ModFiles(nup, ParsePlan(generated.plan));
    try {
        for (const auto& [path, data] : files) {
            WriteFile(seedDir / path, data);
        }
        WriteFile(seedDir / "checks.json", generated.checks);
        // The log makes the folder a whole seed, so it takes its name only once it is written in full.
        WriteFile(seedDir / "spoiler.json.part", generated.spoilerLog);
        std::filesystem::rename(seedDir / "spoiler.json.part", seedDir / "spoiler.json");
    } catch (...) {
        // The folder did not exist, so everything in it is this call's.
        std::error_code ignored;
        std::filesystem::remove_all(seedDir, ignored);
        throw;
    }
}

bool CodeHoldsMoreThanTheSkip(const std::filesystem::path& seedDir) {
    const std::filesystem::path skip = seedDir / "exefs" / std::format("{}.ips", PatchedBuildId);
    // A seed that skips no scene has no exefs folder.
    std::error_code none;
    for (const auto& file : std::filesystem::recursive_directory_iterator(seedDir / "exefs", none)) {
        if (file.path() != skip) {
            return true;
        }
    }
    if (!std::filesystem::exists(skip)) {
        return false;
    }
    std::ifstream patch(skip, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(patch), {}) != ProgramPatch();
}
