#include "play.h"

#include "bytes.h"

void InPlay::take(std::span<const quint32> read) {
    const quint32 menu = read[read.size() - 2];
    if (menu == Murmur3("Title")) {
        playing.reset();
    } else if (menu == Murmur3("None") && read.back() != Murmur3("")) {
        playing.emplace(read.begin(), read.end());
    }
}

const std::optional<std::vector<quint32>>& InPlay::read() const {
    return playing;
}
