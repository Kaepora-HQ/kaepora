#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace sarc {

// Each file's data by its name.
using Files = std::map<std::string, std::string>;

// Of files that share a name, the first.
Files Parse(std::string_view data);

// Where a file's data starts and ends in the archive.
struct FileRange {
    size_t start;
    size_t end;
};

// Every file of this name: an archive can hold several under one name.
std::vector<FileRange> FileRanges(std::string_view data, std::string_view name);

// Each file of an actor pack starts on a multiple of this from the start of the files' data.
constexpr size_t ActorPackAlignment = 8;

// A text pack's files lie back to back.
constexpr size_t TextPackAlignment = 1;

// The archive laid out as the game's are: the files in the order of their names' hashes, each starting on a multiple of
// the alignment.
std::string Write(const Files& files, size_t alignment);

} // namespace sarc
