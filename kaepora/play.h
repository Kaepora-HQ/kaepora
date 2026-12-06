#pragma once

#include "game_values.h"

#include <optional>
#include <span>
#include <vector>

inline const SavedValue MenuState{ "0x578d41e1", ValueType::Enum };
// Empty from the boot until a game's first scene, while the menu state already reads None.
inline const SavedValue Scene{ "Sequence_CurrentBanc", ValueType::String64 };

// What the game held the last time it was in play. A new game puts every value back to its default, so a read counts
// only in play: with no menu open and a scene named. The title drops what was held, and a menu or a load keeps it.
class InPlay {
public:
    // Takes one read of values that end with MenuState and Scene.
    void take(std::span<const quint32> read);
    // The last read in play, or none.
    const std::optional<std::vector<quint32>>& read() const;

private:
    std::optional<std::vector<quint32>> playing;
};
