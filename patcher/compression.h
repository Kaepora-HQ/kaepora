// zstd frames as the game stores its .zs files.
#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>

// A frame whose header names a dictionary needs that dictionary.
std::string Decompress(std::string_view frame, std::string_view dictionary = {});

// The most bytes a frame's magic number and header take in zstd's format; they hold its decompressed size.
constexpr size_t FrameHeaderLimit = 18;

// The decompressed size a frame's header gives. Throws unless the header gives it.
size_t FrameContentSize(std::string_view frame);

// The content of a frame that should hold `size` bytes, whether or not its header gives its size. Nothing when it does
// not decode to exactly that many.
std::optional<std::string> DecompressExactly(std::string_view frame, size_t size);

struct Uncompressed {
    std::string data;
    std::string_view dictionary;
};

// Compresses each file into one frame with the header the game's own files have, on up to as many threads as the
// machine has. Throws, naming the file, when one cannot be compressed.
std::map<std::string, std::string> Compress(const std::map<std::string, Uncompressed>& files);

// The ID of the dictionary a frame's header names, or 0 when it names none.
unsigned FrameDictionaryId(std::string_view frame);

// The ID a dictionary gives the frames made with it.
unsigned DictionaryId(std::string_view dictionary);
