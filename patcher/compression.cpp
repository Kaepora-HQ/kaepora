#include "compression.h"

#include "parallel.h"

#include <zstd.h>

#include <format>
#include <memory>
#include <stdexcept>
#include <vector>

// Level 19 is zstd's highest level whose window is 8 MiB, the game's own: a frame of up to 8 MiB of content is a single
// segment, as the game's are.
constexpr int Level = 19;
// A file of more content takes level 19 a quarter to half a second per MiB on one thread. Level 9 takes the effect
// bundle, 50 MiB, in half a second for a fifth more bytes, and its window of 4 MiB is within the game's.
constexpr size_t LargeFile = 8 << 20;
constexpr int LargeFileLevel = 9;

static size_t Check(size_t result) {
    if (ZSTD_isError(result)) {
        throw std::runtime_error(std::string("zstd: ") + ZSTD_getErrorName(result));
    }
    return result;
}

size_t FrameContentSize(std::string_view frame) {
    const unsigned long long size = ZSTD_getFrameContentSize(frame.data(), frame.size());
    if (size == ZSTD_CONTENTSIZE_UNKNOWN || size == ZSTD_CONTENTSIZE_ERROR) {
        throw std::runtime_error("not a zstd frame with its size in the header");
    }
    return size;
}

std::string Decompress(std::string_view frame, std::string_view dictionary) {
    std::string data(FrameContentSize(frame), '\0');
    const std::unique_ptr<ZSTD_DCtx, decltype(&ZSTD_freeDCtx)> context(ZSTD_createDCtx(), ZSTD_freeDCtx);
    Check(ZSTD_decompress_usingDict(context.get(), data.data(), data.size(), frame.data(), frame.size(),
                                    dictionary.data(), dictionary.size()));
    return data;
}

std::optional<std::string> DecompressExactly(std::string_view frame, size_t size) {
    std::string data(size, '\0');
    const size_t decoded = ZSTD_decompress(data.data(), data.size(), frame.data(), frame.size());
    if (ZSTD_isError(decoded) || decoded != size) {
        return std::nullopt;
    }
    return data;
}

static std::string Compress(std::string_view data, std::string_view dictionary) {
    std::string frame(ZSTD_compressBound(data.size()), '\0');
    const std::unique_ptr<ZSTD_CCtx, decltype(&ZSTD_freeCCtx)> context(ZSTD_createCCtx(), ZSTD_freeCCtx);
    if (!context) {
        throw std::runtime_error("zstd: no memory for a compression context");
    }
    // libzstd's defaults give the frame header the game's files have: the content size, the dictionary ID when there
    // is a dictionary, and no checksum.
    frame.resize(Check(ZSTD_compress_usingDict(context.get(), frame.data(), frame.size(), data.data(), data.size(),
                                               dictionary.data(), dictionary.size(),
                                               data.size() > LargeFile ? LargeFileLevel : Level)));
    return frame;
}

std::map<std::string, std::string> Compress(const std::map<std::string, Uncompressed>& files) {
    std::vector<const std::pair<const std::string, Uncompressed>*> queue;
    for (const auto& file : files) {
        queue.push_back(&file);
    }
    std::vector<std::string> frames(queue.size());
    ForEachInParallel(queue.size(), [&](size_t i) {
        try {
            frames[i] = Compress(queue[i]->second.data, queue[i]->second.dictionary);
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("{}: {}", queue[i]->first, e.what()));
        }
    });
    std::map<std::string, std::string> compressed;
    for (size_t i = 0; i < queue.size(); ++i) {
        compressed.emplace(queue[i]->first, std::move(frames[i]));
    }
    return compressed;
}

unsigned FrameDictionaryId(std::string_view frame) {
    return ZSTD_getDictID_fromFrame(frame.data(), frame.size());
}

unsigned DictionaryId(std::string_view dictionary) {
    return ZSTD_getDictID_fromDict(dictionary.data(), dictionary.size());
}
