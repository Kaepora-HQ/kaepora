#include "hints.h"

#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/Enhancements/randomizer/rng.h"
#include "soh/Enhancements/randomizer/3drando/fill.hpp"
#include "overloaded.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <set>
#include <string_view>
#include <variant>

namespace {

enum class Kind { WayOfTheHero, Foolish, Song, Overworld, Dungeon, NamedItem, RandomItem };

struct Draw {
    std::optional<Kind> kind;
    uint32_t weight;
};

enum class Break { Space, Line, Box };

struct Piece {
    std::string text;
    bool colored;
};

struct Word {
    std::vector<Piece> pieces;
    Break before;

    size_t Length() const {
        size_t length = 0;
        for (const Piece& piece : pieces) {
            length += piece.text.size();
        }
        return length;
    }
};

} // namespace

constexpr std::nullopt_t Junk = std::nullopt;

// SoH's balanced distribution.
constexpr std::array<Draw, 8> BalancedDistribution = { {
    { Kind::WayOfTheHero, 7 },
    { Kind::Foolish, 4 },
    { Kind::Song, 2 },
    { Kind::Overworld, 4 },
    { Kind::Dungeon, 3 },
    { Kind::NamedItem, 10 },
    { Kind::RandomItem, 12 },
    { Junk, 6 },
} };

// The most the game's own English rumors put in a stone's text box.
constexpr Fit StoneFit{ .lineLength = 65, .boxLines = 2 };

// Key words are orange, as the game's own text colors them, and then the box's color again.
constexpr std::string_view KeyColor = "{color:0}";
constexpr std::string_view BoxColor = "{color:65535}";

static Draw& WeightedDraw(std::array<Draw, BalancedDistribution.size()>& draws) {
    uint32_t total = 0;
    for (const Draw& draw : draws) {
        total += draw.weight;
    }
    uint32_t roll = Random(0, total);
    auto draw = draws.begin();
    while (roll >= draw->weight) {
        roll -= draw->weight;
        ++draw;
    }
    return *draw;
}

static bool Fits(Kind kind, RandomizerCheck loc) {
    const Rando::ItemLocation* placed = Rando::Context::GetInstance()->GetItemLocation(loc);
    switch (kind) {
        case Kind::WayOfTheHero:
            return placed->IsWothCandidate();
        case Kind::Foolish:
            return placed->IsFoolishCandidate();
        case Kind::Song:
            return Rando::StaticData::GetLocation(loc)->GetRCType() == RCTYPE_SONG_LOCATION;
        case Kind::Overworld:
            return Rando::StaticData::GetLocation(loc)->IsOverworld();
        case Kind::Dungeon:
            return Rando::StaticData::GetLocation(loc)->IsDungeon();
        case Kind::NamedItem:
            return placed->GetPlacedItem().IsMajorItem();
        case Kind::RandomItem:
            return true;
    }
    return false;
}

// The sentence of SoH's markup with the names in its slots, the first name in [[1]].
static std::string Filled(std::string markup, const std::vector<std::string>& names) {
    for (size_t slot = 1; slot <= names.size(); ++slot) {
        const std::string mark = std::format("[[{}]]", slot);
        if (const size_t at = markup.find(mark); at != std::string::npos) {
            markup.replace(at, mark.size(), names[slot - 1]);
        }
    }
    return markup;
}

// The sentence with the seed's line for the rule of each setting a slot names, as [[Door of Time]], and for Ganon's boss
// key the line of where it lies.
static std::string Ruled(std::string markup, const SeedSettings& settings, const RemakeHintTables& tables) {
    SeedSettings told = settings;
    told.ganonsBossKey = GanonsBossKeyPlace(settings);
    const nlohmann::ordered_json chosen = ToJson(told);
    for (const auto& [setting, lines] : tables.ruleLines) {
        const std::string slot = std::format("[[{}]]", setting);
        if (const size_t at = markup.find(slot); at != std::string::npos) {
            markup.replace(at, slot.size(), lines.at(chosen.at(setting).get<std::string>()));
        }
    }
    return markup;
}

static std::string StoneSentence(Kind kind, RandomizerCheck loc, const RemakeHintTables& tables,
                                 const std::map<RandomizerCheck, std::string>& items) {
    const Rando::Location* location = Rando::StaticData::GetLocation(loc);
    const std::string& place = tables.places.at(location->GetArea());
    const std::string& item = tables.itemsByRemakeName.at(items.at(loc));
    switch (kind) {
        case Kind::WayOfTheHero:
            return "They say that #" + place + "# is on #the way of the hero#.";
        case Kind::Foolish:
            return "They say that plundering #" + place + "# is #a foolish choice#.";
        case Kind::Song:
        case Kind::Overworld:
        case Kind::Dungeon: {
            return Filled(tables.chestSentences.at(loc), { item });
        }
        case Kind::NamedItem:
        case Kind::RandomItem:
            break;
    }
    return location->IsDungeon() ? "They say that #" + place + "# hoards #" + item + "#."
                                 : "They say that #" + item + "# can be found at #" + place + "#.";
}

// SoH's markup: # starts and ends a colored run, & starts a new line, ^ a new box, and @ is the player's name.
static std::vector<Word> Words(std::string_view markup) {
    std::vector<Word> words;
    bool colored = false;
    bool inWord = false;
    Break next = Break::Space;
    for (const char c : markup) {
        if (c == '#') {
            colored = !colored;
            continue;
        }
        if (c == ' ' || c == '&' || c == '^') {
            next = std::max(next, c == '^' ? Break::Box : c == '&' ? Break::Line : Break::Space);
            inWord = false;
            continue;
        }
        if (!inWord) {
            words.push_back({ {}, next });
            next = Break::Space;
            inWord = true;
        }
        std::vector<Piece>& pieces = words.back().pieces;
        if (pieces.empty() || pieces.back().colored != colored) {
            pieces.push_back({ "", colored });
        }
        // The remake asks for no name and calls the player Link.
        pieces.back().text += c == '@' ? "Link" : std::string(1, c);
    }
    return words;
}

static std::string Plain(const std::vector<Word>& words) {
    std::string plain;
    for (const Word& word : words) {
        plain += plain.empty() ? "" : " ";
        for (const Piece& piece : word.pieces) {
            plain += piece.text;
        }
    }
    return plain;
}

static std::string Layout(const std::vector<Word>& words, const Fit& fit) {
    std::string text;
    size_t length = 0;
    size_t lines = 1;
    bool colored = false;
    for (const Word& word : words) {
        if (!text.empty()) {
            Break before = word.before;
            if (before == Break::Space && length + 1 + word.Length() > fit.lineLength) {
                before = Break::Line;
            }
            if (before == Break::Line && lines == fit.boxLines) {
                before = Break::Box;
            }
            if (colored && !word.pieces.front().colored) {
                text += BoxColor;
                colored = false;
            }
            if (before == Break::Space) {
                text += ' ';
                ++length;
            } else if (before == Break::Line) {
                text += '\n';
                ++lines;
                length = 0;
            } else {
                // A new box starts in the box's color. The patcher sets a stone's own color again after a new box.
                text += "{page}";
                lines = 1;
                length = 0;
                colored = false;
            }
        }
        for (const Piece& piece : word.pieces) {
            if (piece.colored != colored) {
                text += piece.colored ? KeyColor : BoxColor;
                colored = piece.colored;
            }
            text += piece.text;
        }
        length += word.Length();
    }
    if (colored) {
        text += BoxColor;
    }
    return text;
}

std::string Layout(std::string_view markup, const Fit& fit) {
    return Layout(Words(markup), fit);
}

static std::vector<RandomizerCheck> StonesReachableWithout(RandomizerCheck loc,
                                                           const std::vector<RandomizerCheck>& stones) {
    auto ctx = Rando::Context::GetInstance();
    Rando::ItemLocation* hinted = ctx->GetItemLocation(loc);
    hinted->DelayItem();
    ctx->GetLogic()->Reset();
    std::vector<RandomizerCheck> reachable = ReachabilitySearch(stones);
    hinted->SaveDelayedItem();
    return reachable;
}

std::vector<StoneHint> PickHints(const RemakeHintTables& tables, const std::map<RandomizerCheck, std::string>& items,
                                 const std::set<RandomizerCheck>& named) {
    auto ctx = Rando::Context::GetInstance();
    std::map<RandomizerCheck, std::string> sentences;
    const auto emptyStones = [&] {
        std::vector<RandomizerCheck> stones;
        for (const RemakeStone& stone : tables.stones) {
            if (!sentences.contains(stone.location)) {
                stones.push_back(stone.location);
            }
        }
        return stones;
    };
    std::set<RandomizerCheck> givenAway = named;
    std::array<Draw, BalancedDistribution.size()> draws = BalancedDistribution;
    // A song hint names a shuffled song place, and with the songs where the game teaches them there is none to draw.
    if (std::ranges::none_of(ctx->allLocations, [&](RandomizerCheck loc) {
            return Fits(Kind::Song, loc) && ctx->GetItemLocation(loc)->IsHintable();
        })) {
        std::ranges::find(draws, std::optional(Kind::Song), &Draw::kind)->weight = 0;
    }
    while (sentences.size() < tables.stones.size()) {
        Draw& draw = WeightedDraw(draws);
        if (draw.kind == Junk) {
            sentences[RandomElement(emptyStones())] = RandomElement(tables.junk);
            continue;
        }
        std::vector<RandomizerCheck> candidates;
        for (RandomizerCheck loc : ctx->allLocations) {
            if (ctx->GetItemLocation(loc)->IsHintable() && !givenAway.contains(loc) && Fits(*draw.kind, loc)) {
                candidates.push_back(loc);
            }
        }
        std::vector<RandomizerCheck> stones;
        RandomizerCheck hinted = RC_UNKNOWN_CHECK;
        while (stones.empty() && !candidates.empty()) {
            hinted = RandomElement(candidates, true);
            stones = StonesReachableWithout(hinted, emptyStones());
        }
        if (stones.empty()) {
            draw.weight = 0;
            continue;
        }
        sentences[RandomElement(stones)] = StoneSentence(*draw.kind, hinted, tables, items);
        givenAway.insert(hinted);
        if (*draw.kind == Kind::Foolish) {
            const RandomizerCheckArea area = Rando::StaticData::GetLocation(hinted)->GetArea();
            for (RandomizerCheck loc : ctx->allLocations) {
                if (Rando::StaticData::GetLocation(loc)->GetArea() == area) {
                    givenAway.insert(loc);
                }
            }
        }
    }

    std::vector<StoneHint> hints;
    for (const RemakeStone& stone : tables.stones) {
        const std::vector<Word> words = Words(sentences.at(stone.location));
        hints.push_back({ stone, Layout(words, StoneFit), Plain(words) });
    }
    return hints;
}

// What the places give, as a hint names it: the item the seed places at each, or its own at a place the seed keeps.
// None unless the seed shuffles one of them.
static std::vector<std::string> PlacedItems(const std::vector<RandomizerCheck>& places, const RemakeHintTables& tables,
                                            const std::map<RandomizerCheck, std::string>& items) {
    if (std::ranges::none_of(places, [&](RandomizerCheck place) { return items.contains(place); })) {
        return {};
    }
    std::vector<std::string> names;
    for (RandomizerCheck place : places) {
        const auto placed = items.find(place);
        names.push_back(
            tables.itemsByRemakeName.at(placed != items.end() ? placed->second : tables.ownItems.at(place)));
    }
    return names;
}

std::vector<MessageText> PrizeLines(const RemakeHintTables& tables,
                                    const std::map<RandomizerCheck, std::string>& items) {
    std::vector<MessageText> lines;
    for (const PrizeLine& line : tables.prizeLines) {
        if (const std::vector<std::string> names = PlacedItems(line.places, tables, items); !names.empty()) {
            lines.push_back({ .file = line.file,
                              .label = line.label,
                              .copy = line.copy,
                              .tagged = Layout(Filled(line.sentence, names), line.fit) });
        }
    }
    return lines;
}

// A cursed child hangs in the house only while Link holds fewer tokens than his reward asks for (read from the logic
// module KakarikoVillage_Common_Level_GatheringTokenGold_01_18ce). The father's talk with 100 tokens gives every reward
// left and lifts his curse, so he names his own reward only to a Link with fewer (read from GatheringTokenGold).
constexpr std::pair<RandomizerCheck, int> TokenRewards[] = {
    { RC_KAK_10_GOLD_SKULLTULA_REWARD, 10 }, { RC_KAK_20_GOLD_SKULLTULA_REWARD, 20 },
    { RC_KAK_30_GOLD_SKULLTULA_REWARD, 30 }, { RC_KAK_40_GOLD_SKULLTULA_REWARD, 40 },
    { RC_KAK_50_GOLD_SKULLTULA_REWARD, 50 }, { RC_KAK_100_GOLD_SKULLTULA_REWARD, 100 },
};

// The name the spoiler log lists Sheik's hint in the Temple of Time under, SoH's location for it.
constexpr std::string_view SheikHint = "Market Ocarina of Time Hint";

// The name the spoiler log lists Saria's hint about the ocarinas under.
constexpr std::string_view SariaHint = "KF Saria Ocarina Hint";

// The name the spoiler log lists Ganondorf's hint under, SoH's location for it.
constexpr std::string_view GanondorfHint = "Ganon's Castle Ganondorf Hint";

// Whether a character says a hint about items in the seed, which names the places that hold them. Saria names the
// ocarinas only where the seed shuffles one of those places: else they lie where the game has them. Ganondorf says his
// in a scene that a seed skipping the player's skippable scenes skips.
static bool HeardOfItems(const CharacterHint& hint, const std::vector<RandomizerCheck>& places,
                         const SeedSettings& settings, const std::map<RandomizerCheck, std::string>& items) {
    if (hint.name == GanondorfHint) {
        return !settings.skips.contains(Skip::SkippableScenes);
    }
    if (hint.name == SariaHint) {
        return std::ranges::any_of(places, [&](RandomizerCheck place) { return items.contains(place); });
    }
    return true;
}

// Whether a character says a hint about the places he gives from in the seed. Sheik stands in the Temple of Time from
// adult Link's first visit until the Prelude of Light's lesson. With the Door of Time at Vanilla or Stones the door
// opens only after the moat's scene, which hands over both of the places his hint names. A hint about a House of
// Skulltula reward goes unheard by a Link who starts with its tokens.
static bool HeardOfPlaces(const CharacterHint& hint, const std::vector<RandomizerCheck>& places,
                          const SeedSettings& settings) {
    if (hint.name == SheikHint) {
        return settings.doorOfTime == DoorOfTime::SongOnly || settings.doorOfTime == DoorOfTime::Open;
    }
    return std::ranges::none_of(TokenRewards, [&](const auto& reward) {
        const auto& [place, tokens] = reward;
        return settings.tokens >= tokens && std::ranges::find(places, place) != places.end();
    });
}

namespace {

// The places a hint names, and the words it names them by in the order of its slots, none where it names nothing.
struct NamedPlaces {
    std::vector<RandomizerCheck> places;
    std::vector<std::string> names;
};

} // namespace

// Where a hint names the place of an item: by its area, but Rauru's place by the game's name for his room, and in an
// adult start, which hands over what his place holds, a reward there as Link's already. Nothing for another item there,
// which Link starts with.
static std::optional<std::string> Where(RandomizerCheck place, RandomizerGet item, const RemakeHintTables& tables,
                                        bool adultStart) {
    if (place != RC_GIFT_FROM_RAURU) {
        return tables.places.at(Rando::StaticData::GetLocation(place)->GetArea());
    }
    if (!adultStart) {
        return "the Chamber of Sages";
    }
    if (Rando::StaticData::RetrieveItem(item).GetItemType() == ITEMTYPE_DUNGEONREWARD) {
        return "already yours";
    }
    return std::nullopt;
}

// The places of the items: the first location in SoH's order that holds each item, as SoH's hints find one, and for an
// item named again the next, each with where a hint names it. Nothing unless each item has one.
static NamedPlaces ItemPlaces(const std::vector<RandomizerGet>& wanted, const RemakeHintTables& tables,
                              bool adultStart) {
    auto ctx = Rando::Context::GetInstance();
    NamedPlaces named;
    for (RandomizerGet item : wanted) {
        const auto place = std::ranges::find_if(ctx->allLocations, [&](RandomizerCheck loc) {
            return ctx->GetItemLocation(loc)->GetPlacedRandomizerGet() == item &&
                   std::ranges::find(named.places, loc) == named.places.end();
        });
        const std::optional<std::string> where =
            place == ctx->allLocations.end() ? std::nullopt : Where(*place, item, tables, adultStart);
        if (!where) {
            return {};
        }
        named.places.push_back(*place);
        named.names.push_back(*where);
    }
    return named;
}

std::vector<CharacterHintText> CharacterHints(const RemakeHintTables& tables, const SeedSettings& settings,
                                              const std::map<RandomizerCheck, std::string>& items, bool adultStart) {
    std::vector<CharacterHintText> texts;
    for (const CharacterHint& hint : tables.characterHints) {
        const auto [places, names] =
            std::visit(Overloaded{ [&](const std::vector<RandomizerGet>& wanted) {
                                      NamedPlaces named = ItemPlaces(wanted, tables, adultStart);
                                      return HeardOfItems(hint, named.places, settings, items) ? named : NamedPlaces{};
                                  },
                                   [&](const std::vector<RandomizerCheck>& listed) {
                                       return HeardOfPlaces(hint, listed, settings)
                                                  ? NamedPlaces{ listed, PlacedItems(listed, tables, items) }
                                                  : NamedPlaces{};
                                   } },
                       hint.subject);
        if (names.empty()) {
            continue;
        }
        const std::string markup = Filled(Ruled(hint.sentence, settings, tables), names);
        // Sheik leaves once the Prelude of Light's lesson plays, which can come before a player reaches him, so the
        // stones may still name his places.
        texts.push_back({ .name = hint.name,
                          .places = hint.name == SheikHint ? std::vector<RandomizerCheck>{} : places,
                          .message = { .file = hint.file,
                                       .label = hint.label,
                                       .copy = hint.copy,
                                       .after = hint.after,
                                       .tagged = Layout(markup, hint.fit) },
                          .plain = Plain(Words(markup)) });
    }
    return texts;
}
