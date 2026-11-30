#include "compression.h"

#include <zstd.h>

#include <algorithm>
#include <atomic>
#include <format>
#include <future>
#include <memory>
#include <optional>
#include <stdexcept>
#include <thread>
#include <vector>

// Level 19 is zstd's highest level whose window is 8 MiB, the game's own: a frame of up to 8 MiB of content is a single
// segment, and a larger one has an 8 MiB window, as the game's frames are.
constexpr int Level = 19;

static size_t Check(size_t result) {
    if (ZSTD_isError(result)) {
        throw std::runtime_error(std::string("zstd: ") + ZSTD_getErrorName(result));
    }
    return result;
}

std::string Decompress(std::string_view frame, std::string_view dictionary) {
    const unsigned long long size = ZSTD_getFrameContentSize(frame.data(), frame.size());
    if (size == ZSTD_CONTENTSIZE_UNKNOWN || size == ZSTD_CONTENTSIZE_ERROR) {
        throw std::runtime_error("not a zstd frame with its size in the header");
    }
    std::string data(size, '\0');
    const std::unique_ptr<ZSTD_DCtx, decltype(&ZSTD_freeDCtx)> context(ZSTD_createDCtx(), ZSTD_freeDCtx);
    Check(ZSTD_decompress_usingDict(context.get(), data.data(), data.size(), frame.data(), frame.size(),
                                    dictionary.data(), dictionary.size()));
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
                                               dictionary.data(), dictionary.size(), Level)));
    return frame;
}

std::map<std::string, std::string> Compress(const std::map<std::string, Uncompressed>& files) {
    std::vector<const std::pair<const std::string, Uncompressed>*> queue;
    for (const auto& file : files) {
        queue.push_back(&file);
    }
    std::vector<std::string> frames(queue.size());
    std::vector<std::optional<std::string>> errors(queue.size());
    std::atomic<size_t> next = 0;
    const auto work = [&] {
        for (size_t i = next++; i < queue.size(); i = next++) {
            try {
                frames[i] = Compress(queue[i]->second.data, queue[i]->second.dictionary);
            } catch (const std::exception& e) { errors[i] = e.what(); }
        }
    };
    std::vector<std::future<void>> threads;
    for (size_t n = std::min<size_t>(std::max(std::thread::hardware_concurrency(), 1u), queue.size()); n > 0; --n) {
        threads.push_back(std::async(std::launch::async, work));
    }
    for (std::future<void>& thread : threads) {
        thread.get();
    }
    std::map<std::string, std::string> compressed;
    for (size_t i = 0; i < queue.size(); ++i) {
        if (errors[i]) {
            throw std::runtime_error(std::format("{}: {}", queue[i]->first, *errors[i]));
        }
        compressed.emplace(queue[i]->first, std::move(frames[i]));
    }
    return compressed;
}
