#include "compression.h"

#include <zdict.h>

#include <cstdint>
#include <cstdio>
#include <exception>
#include <format>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

constexpr size_t KiB = 1024;

static std::string Content(size_t size, uint32_t state) {
    constexpr std::string_view Words[] = { "Link",  "Navi",  "Saria", "Mido",  "Zelda",  "Impa",   "Ganon", "Epona",
                                           "chest", "rupee", "heart", "sword", "shield", "bottle", "song",  "key" };
    std::string content;
    while (content.size() < size) {
        state = state * 1664525 + 1013904223;
        content += Words[state >> 28];
        content += ' ';
    }
    content.resize(size);
    return content;
}

static std::string Dictionary() {
    const std::string samples = Content(1024 * KiB, 1);
    const std::vector<size_t> sizes(samples.size() / (4 * KiB), 4 * KiB);
    std::string dictionary(16 * KiB, '\0');
    const size_t size = ZDICT_trainFromBuffer(dictionary.data(), dictionary.size(), samples.data(), sizes.data(),
                                              static_cast<unsigned>(sizes.size()));
    if (ZDICT_isError(size)) {
        throw std::runtime_error(ZDICT_getErrorName(size));
    }
    dictionary.resize(size);
    return dictionary;
}

int main() {
    int failures = 0;
    const auto check = [&](bool ok, const std::string& what) {
        if (!ok) {
            std::printf("failed: %s\n", what.c_str());
            ++failures;
        }
    };
    const std::string dictionary = Dictionary();
    std::map<std::string, Uncompressed> files{ { "empty", {} } };
    for (uint32_t i = 0; i < 40; ++i) {
        files.emplace(std::format("file {:02}", i),
                      Uncompressed{ Content(KiB << (i % 9), i), i % 2 == 0 ? std::string_view() : dictionary });
    }
    const std::map<std::string, std::string> together = Compress(files);
    check(together.size() == files.size(), "a frame for every file");
    for (const auto& [name, file] : files) {
        const std::string& frame = together.at(name);
        check(frame == Compress({ { name, file } }).at(name), name + " has the bytes it has alone");
        check(Decompress(frame, file.dictionary) == file.data, name + " holds its own content");
    }

    // A dictionary's magic number and ID followed by too little of its entropy tables.
    files.emplace("file with a broken dictionary",
                  Uncompressed{ Content(KiB, 0), std::string_view(dictionary).substr(0, 64) });
    try {
        Compress(files);
        check(false, "a broken dictionary stops the batch");
    } catch (const std::exception& e) {
        check(std::string_view(e.what()).starts_with("file with a broken dictionary: "),
              std::format("the error names the file: {}", e.what()));
    }
    std::printf("%s\n", failures == 0 ? "all passed" : "some failed");
    return failures == 0 ? 0 : 1;
}
