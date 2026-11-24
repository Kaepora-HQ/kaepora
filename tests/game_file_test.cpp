// This writes the container from Lichii's layout (src/core/file_sys/nup_container.cpp), not from GameFile's constants.

#include "bytes.h"
#include "game_file.h"

#include <zstd.h>

#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

struct Member {
    std::string name;
    std::string content;
    bool compressed;
};

template <typename T>
void Append(std::string& out, T value) {
    const auto bytes = std::bit_cast<std::array<char, sizeof(T)>>(value);
    out.append(bytes.data(), bytes.size());
}

// Lichii's packer makes one frame at level 3, with the content size in its header and no checksum, which are zstd's
// defaults.
std::string Frame(std::string_view content) {
    std::string frame(ZSTD_compressBound(content.size()), '\0');
    const size_t size = ZSTD_compress(frame.data(), frame.size(), content.data(), content.size(), 3);
    if (ZSTD_isError(size)) {
        throw std::runtime_error(ZSTD_getErrorName(size));
    }
    frame.resize(size);
    return frame;
}

std::string Program() {
    std::string program = "NSO0";
    program.resize(0x40, '\0');
    program += "0123456789ABCDEF";
    program.resize(0x100, '\0');
    return program;
}

void WriteContainer(const std::filesystem::path& path, const std::vector<Member>& romfs) {
    std::vector<Member> files{ { "main", Program(), false } };
    files.insert(files.end(), romfs.begin(), romfs.end());

    constexpr uint32_t Root = 0;
    constexpr uint32_t Exefs = 1;
    constexpr uint32_t Romfs = 2;
    constexpr uint32_t Folders = 3;
    const auto fileCount = uint32_t(files.size());
    // Child 0 is the root folder, children 1 and 2 are exefs and romfs, and file i is child Folders + i.
    const uint32_t children = Folders - 1 + fileCount;
    size_t poolSize = std::string_view("exefsromfs").size();
    for (const Member& file : files) {
        poolSize += file.name.size();
    }
    const uint64_t tocOffset = 0x80;
    const uint64_t poolOffset = 0x30 + 0x40 + Folders * 0x18 + fileCount * 0x50 + children * 4;
    const uint64_t blobOffset = AlignUp(tocOffset + poolOffset + poolSize, 0x10);

    const uint32_t packages = 1;
    std::string toc = "TOC\x01";
    Append(toc, packages);
    Append<uint64_t>(toc, Folders);
    Append<uint64_t>(toc, fileCount);
    Append(toc, poolOffset);
    Append<uint64_t>(toc, poolSize);
    toc.resize(0x30, '\0');

    const uint64_t titleId = 0;
    const uint32_t version = 0;
    const uint8_t basePackage = 0;
    Append(toc, titleId);
    Append(toc, Root);
    Append(toc, Exefs);
    Append(toc, Romfs);
    Append(toc, version);
    Append(toc, basePackage);
    toc.resize(0x30 + 0x40, '\0');

    std::string pool;
    const auto name = [&](std::string_view text) {
        Append(toc, uint32_t(pool.size()));
        Append(toc, uint32_t(text.size()));
        pool += text;
    };
    const auto folder = [&](std::string_view text, uint32_t firstChild, uint32_t childCount) {
        const size_t record = toc.size();
        name(text);
        Append(toc, firstChild);
        Append(toc, childCount);
        toc.resize(record + 0x18, '\0');
    };
    folder("", 0, 2);
    folder("exefs", 2, 1);
    folder("romfs", 3, fileCount - 1);

    const std::array<char, 0x20> sha256{};
    std::string blob;
    for (const Member& file : files) {
        const std::string stored = file.compressed ? Frame(file.content) : file.content;
        const auto codec = uint8_t(file.compressed ? 1 : 0);
        const size_t record = toc.size();
        name(file.name);
        Append<uint64_t>(toc, file.content.size());
        Append<uint64_t>(toc, blobOffset + blob.size());
        Append<uint64_t>(toc, stored.size());
        Append(toc, sha256);
        Append(toc, codec);
        toc.resize(record + 0x50, '\0');
        blob += stored;
        blob.resize(AlignUp(blob.size(), 0x10), '\0');
    }
    for (uint32_t child = 1; child <= children; ++child) {
        Append(toc, child);
    }
    toc += pool;

    std::string container = "NUP\x01";
    container.resize(0x08, '\0');
    Append(container, tocOffset);
    Append<uint64_t>(container, toc.size());
    container.resize(tocOffset, '\0');
    container += toc;
    container.resize(blobOffset, '\0');
    container += blob;
    std::ofstream(path, std::ios::binary).write(container.data(), std::streamsize(container.size()));
}

} // namespace

int main() {
    std::string repeated;
    while (repeated.size() < 64 * 1024) {
        repeated += "A file the container stores as a zstd frame, since the frame is smaller. ";
    }
    const std::vector<Member> files{ { "raw.txt", "A file the container stores as it is.", false },
                                     { "compressed.txt", repeated, true } };
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / std::format("kaepora-game-file-test-{}.nup", std::random_device()());
    WriteContainer(path, files);

    int failures = 0;
    try {
        GameFile game(path);
        for (const Member& file : files) {
            if (game.Read(file.name) != file.content) {
                std::printf("failed: %s reads back other content\n", file.name.c_str());
                ++failures;
            }
            if (game.ReadStart(file.name, 16) != file.content.substr(0, 16)) {
                std::printf("failed: %s's start reads back other content\n", file.name.c_str());
                ++failures;
            }
        }
    } catch (const std::exception& e) {
        std::printf("failed: %s\n", e.what());
        ++failures;
    }
    std::filesystem::remove(path);
    std::printf("%s\n", failures == 0 ? "all passed" : "some failed");
    return failures == 0 ? 0 : 1;
}
