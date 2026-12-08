#pragma once

#include "seed_settings.h"
#include "soh/Enhancements/randomizer/randomizerEnums.h"
#include <nlohmann/json.hpp>

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// A saved value of the game that tells a place taken, and what it holds once the place is: a Bool true, an Int at or
// above a number, an Enum at none of some choices, or the per-actor key of a placed actor on. A key is named by the
// actor's hash, as the tables write it.
struct TakenBool {
    std::string name;
};
struct TakenInt {
    std::string name;
    int atLeast;
};
struct TakenEnum {
    std::string name;
    std::vector<std::string> noneOf;
};
struct TakenKey {
    std::string hash;
};
using Record = std::variant<TakenBool, TakenInt, TakenEnum, TakenKey>;

// A SoH location and the remake chest it is, or the item that lies loose there. Where the remake has no chest for a
// chest location, actors is empty.
struct RemakeChest {
    // One actor that places the chest or the loose item: its hash, and the romfs paths of the scene files that hold it,
    // all in one Banc folder.
    struct Actor {
        std::string hash;
        std::vector<std::string> files;

        std::string Folder() const;
    };

    RandomizerCheck location;
    // Usually one. The files keep a few chests twice, under two hashes, and both give the location's item: once in
    // each of two versions of a scene, once in each of two scenes that show the same spot, or as the two chests one
    // puzzle shows one of.
    std::vector<Actor> actors;
    // What the first actor gives, by its remake name (remake/README.md), empty when the table names nothing, and the
    // SoH item it stands for. RG_NONE means the logic sees nothing there.
    std::string item;
    RandomizerGet sohItem;
    bool shuffled;
    // The place is taken when any of these holds: each actor's chest opened, or the pickup's key, unless the table
    // names another record.
    std::vector<Record> records;

    // The first actor's Banc folder, the remake's name for the scene the chest stands in.
    std::string Folder() const;
};

// A SoH shop location and the remake shop slot it is: the slot's index in the goods list of each shopkeeper that sells
// it, and the shelf actor that shows it in each scene.
struct RemakeShopSlot {
    struct Shopkeeper {
        std::string actor;
        std::string goodsList; // the goods list in the shopkeeper's pack
    };
    struct Shelf {
        std::string file; // romfs path of the scene file
        std::string hash;
    };

    RandomizerCheck location;
    int number; // the location's item number in its shop, 1 to 8, as SoH numbers them; a shop's slots come in turn
    int slot;
    std::vector<Shopkeeper> shopkeepers;
    std::vector<Shelf> shelves;
    // Each shopkeeper's count of the slot's sales at 1. A shuffled slot sells once, whichever shopkeeper sells it.
    std::vector<Record> records;
};

// A SoH song location and the remake scene that teaches its song. The lesson's flow passes the song's melody type to
// the shared lesson in Dm_SY_Ocarina from each example event, for the tune the teacher plays after the line the event
// names, and from each follow event, for the notes Link plays. The gift event names the song.
struct RemakeSongPlace {
    RandomizerCheck location;
    // The song the place teaches in the game, by its remake name, and the SoH item it stands for.
    std::string item;
    RandomizerGet sohItem;
    int melody;
    std::string lesson; // romfs path of the lesson's event flow
    std::vector<std::string> examples;
    std::vector<std::string> follows;
    std::string line; // the message the example events show, by its file and label
    std::string giftFlow;
    std::string giftEvent;
    // The gift's scene played.
    std::vector<Record> records;
};

// The chests of remake/chests.tsv that stand for a location, read from the copy built into the program, one per
// location. Throws when a table names an unknown location or item, repeats a hash, repeats a location for anything but
// another copy of its chest, gives an unshuffled row no note, gives a location's rows two records, or leaves out a
// chest location of SoH's vanilla layouts.
std::vector<RemakeChest> LoadRemakeChests();

// The items of remake/loose_items.tsv, read from the copy built into the program, each one actor that gives its
// location's item, all of them shuffled. Throws, naming the row, on a table that is not in the form remake/README.md
// gives.
std::vector<RemakeChest> LoadRemakeLooseItems();

// The names remake/items.tsv gives SoH's items where the remake gives another amount than SoH's name says, as
// "Arrows (5)" for SoH's "Arrows (10)", read from the copy built into the program. The spoiler log names these by
// these names and every other item by SoH's. Throws when a named item has more than one row.
const std::map<RandomizerGet, std::string>& SpoilerNames();

// The pool's filler, and its remake name.
inline constexpr RandomizerGet Filler = RG_RED_RUPEE;
inline constexpr std::string_view FillerName = "TBox_Rupee_Red";

// The slots of remake/shops.tsv, read from the copy built into the program. Throws when a row names anything but a SoH
// shop location, repeats one, or gives a number outside 1 to 8 or a slot outside 0 to 7, or when the table leaves one
// out.
std::vector<RemakeShopSlot> LoadRemakeShops();

// One of the game's goods that SoH's shopsanity keeps on the shop slots a count leaves (remake/kept_goods.tsv): the
// goods actor that sells it in the remake, and its price there.
struct KeptGoods {
    std::string goods;
    int price;
};
// A row for every good of SoH's list, by its SoH item.
std::map<RandomizerGet, KeptGoods> LoadKeptGoods();
// The spoiler log's name for one of SoH's goods: SoH's own, without the price in brackets that tells apart goods the
// remake sells as one at one price, as "Buy Bombs (5) [25]" and "Buy Bombs (5) [35]".
std::string KeptGoodsName(RandomizerGet item);

// A seed's shop slots, as SoH's shopsanity splits them: the slots its count shuffles, and the slots it leaves, which
// sell SoH's list of the game's goods. "Shop goods" at "Vanilla" leaves every slot as the game has it, in neither list.
struct RemakeShops {
    std::vector<RemakeShopSlot> shuffled;
    std::vector<RemakeShopSlot> kept;
    std::map<RandomizerGet, KeptGoods> goods; // what a kept slot can sell
};

// A SoH location whose item a character hands over, and each string parameter of the remake's event flows that gives
// it. Every site gives the location's one item.
struct RemakeGift {
    struct Site {
        std::string flow; // romfs path of the event flow
        std::string event;
        std::string param;
    };

    RandomizerCheck location;
    std::vector<Site> sites;
    // What the sites give in the unmodified game, by its remake name, and the SoH item it stands for.
    std::string item;
    RandomizerGet sohItem;
    // A Great Fairy asks on a return visit whether Link has got her own item, and sells it again if not. So a saved
    // Bool of the mod's own, named by her claim, records her paid visit: her paid path's write, which sets a value
    // nothing reads, sets it, and her question asks it.
    struct Claim {
        std::string name;
        Site paid;
        Site question;
    };
    std::optional<Claim> claim;
    // A cow gives its item through a gate at the head of its milk entry in the cow flow, once by its claim, and milk
    // after. A cow of the plain cow's actor, which five cows share, gets a copy of it of its own, which its placed cows
    // name. The valley cow's milk is also the fortress cow's, and a child meets only the one, an adult only the other,
    // so each gives to Link of its age.
    struct Gate {
        struct Placed {
            std::string file;
            std::string hash;
        };
        std::string flow; // romfs path of the cow flow
        std::string entry;
        std::string claim;
        std::string age; // any, child or adult
        std::optional<std::string> copy;
        std::vector<Placed> placements;
    };
    std::optional<Gate> gate;
    // A reward's or a gift's scene shows its own item as an actor of its flow's cast, made by its name, which the plan
    // renames to the item placed there. None where the scene cannot show another item.
    std::optional<std::string> cast;
    // The table's record, a claim of the mod's own, or for a reward its scene played.
    std::vector<Record> records;
};

struct GroupedGift {
    GiftGroup group;
    RemakeGift gift;
};

// The gifts of remake/gifts.tsv, read from the copy built into the program, one per location, in table order, each with
// its cast and its claim of remake/fountain_claims.tsv if it has them, then the cows of remake/cows.tsv, each with its
// gate and the filler as what it adds to the pool, as SoH's pool takes junk for its cows. Throws when a row names an
// unknown location or group, a location of the chest table, a flow that is not an event flow under Event/EventFlow/, or
// an item that is not one SoH item of remake/items.tsv, when the rows of a location name different items, groups,
// places, casts or records, when a group of "Gifts" has no row, when a claim's location is no gift's or has a claim
// already, its flow is not its gift's, or its name is not Kaepora_Once_ and a number, when a cow's location is a
// gift's, its placements are not a file and a hash each, or it names no flow, entry or age of any, child or adult, or
// when a gift has no record or both a record and a claim.
std::vector<GroupedGift> LoadRemakeGifts(const std::vector<RemakeChest>& chests);

// The places of remake/rewards.tsv that hand over a Spiritual Stone or a medallion, read and checked as the gifts are,
// each with the actor of its cast column. The fill treats them as gifts.
std::vector<RemakeGift> LoadRemakeRewards(const std::vector<RemakeChest>& chests);

// Throws when an item a shop slot can hold has no row in remake/shop_goods.tsv, read from the copy built into the
// program, or a row names any other item. A slot can hold the item of a shuffled chest that KeptFromShops and
// KeptInChests let into shops, of a gift that those and KeptInChestsAndCalls let in, the token a shuffled skulltula
// adds, and the filler.
void CheckShopGoods(const std::vector<RemakeChest>& chests, const std::vector<RemakeGift>& gifts);

inline constexpr std::string_view TokenName = "Item_Token_Gold";
inline constexpr std::string_view PassName = "Item_Token_Gerudo";

// A shuffled skulltula adds its token to the pool, or the filler in its stead.
struct RemakeSkulltula {
    RandomizerCheck location;
    RemakeChest::Actor actor;
    std::string item{ TokenName };
    RandomizerGet sohItem = RG_GOLD_SKULLTULA_TOKEN;
    // The skulltula's key, which turns on as Link takes its token.
    std::vector<Record> records;
};

// The skulltulas of remake/skulltulas.tsv, read from the copy built into the program. A skulltula that stands outside
// its location's SoH area moves the location into the area of its place, so hints and the barren areas name where it
// is. Throws, naming the row, on a table that is not in the form remake/README.md gives.
std::vector<RemakeSkulltula> LoadRemakeSkulltulas();

// The places of remake/songs.tsv, read from the copy built into the program. Throws when a row names anything but a SoH
// song location, repeats one or its melody, names a song that is not the location's, or names a flow or a message
// outside the event flows' folders, or when the table leaves a song location out.
std::vector<RemakeSongPlace> LoadRemakeSongs();

// An area of remake/places.tsv: its SoH area, its name in the game, and the scenes of the game that make it up, as
// Sequence_CurrentBanc names them.
struct RemakeArea {
    RandomizerCheckArea area;
    std::string name;
    std::vector<std::string> scenes;
};

// The areas of remake/places.tsv, read from the copy built into the program, in its order. One scene can make up
// several areas.
std::vector<RemakeArea> LoadRemakeAreas();

struct RemakeStone {
    std::string label;
    RandomizerCheck location;
};

// How much text a message's box holds: the widest line in bytes, one for each character of plain English, and the lines
// in a box.
struct Fit {
    size_t lineLength;
    size_t boxLines;
};

// A message a seed adds under a label the game's files lack, as a copy of another, and the event parameter that shows
// it in place of the message that place showed.
struct MessageCopy {
    std::string of; // the label of the copied message
    std::string flow;
    std::string event;
    std::string param;
};

// An event of an event flow that goes on to another event of its flow: an action, a join or a sub-flow call by its next
// event, a switch by each of its cases. With no next, an action, a join or a sub-flow call ends its branch.
struct EventNext {
    std::string flow;
    std::string event;
    std::optional<std::string> next;
};

// A line in which a character names what places give, or that shuffling them makes untrue. A seed that shuffles one of
// the places rewrites it.
struct PrizeLine {
    std::vector<RandomizerCheck> places;
    std::string file; // the message file in the text packs
    std::string label;
    std::optional<MessageCopy> copy; // for a line under a label the file lacks
    std::string sentence;            // in SoH's markup, with slot [[n]] where the line names what the nth place gives
    Fit fit;
};

// A message in which a character tells where an item lies, or what places give, as SoH's hints of those kinds do.
struct CharacterHint {
    std::string name; // the spoiler log lists the hint under it
    // The items whose places the sentence names, or the places whose items it names, a slot each, in order.
    std::variant<std::vector<RandomizerGet>, std::vector<RandomizerCheck>> subject;
    // Of a hint about items, said only where the seed shuffles one of the places that hold them. Elsewhere each lies
    // where the game has it.
    bool shuffled;
    std::string file; // the message file in the text packs
    std::string label;
    std::optional<MessageCopy> copy; // for a message under a label the file lacks
    bool after;                      // the game's message stays, and the sentence follows it in a box of its own
    std::string sentence;            // in SoH's markup
    Fit fit;
};

// Places and items as a hint names them, with their article, the lines that name a prize, and the characters' hints.
struct RemakeHintTables {
    std::vector<RemakeStone> stones;
    std::map<RandomizerCheckArea, std::string> places;
    std::map<std::string, std::string> itemsByRemakeName;
    std::map<RandomizerCheck, std::string> chestSentences; // in SoH's markup, with [[1]] for the item
    std::vector<std::string> junk;
    std::vector<PrizeLine> prizeLines;
    std::vector<CharacterHint> characterHints;
    // What each place a prize line or a hint names gives in the game, by its remake name.
    std::map<RandomizerCheck, std::string> ownItems;
    // The line that tells a setting's rule, in SoH's markup, by the setting's name and its choice's.
    std::map<std::string, std::map<std::string, std::string>> ruleLines;
};

// The hint tables, read from the copies built into the program. Throws when a table names an unknown location, area or
// item, repeats one, or leaves out a shuffled chest of the chest table, its area or its item, a shop slot that can be
// shuffled or its area, a gift, its area or its item, a skulltula or its area, or a song place or its area, or when a
// prize line or a character's hint names a place that is no chest of the chest table, no gift and no song place, a
// character's hint has no name, names an unknown item, names both items and places or neither, or marks a hint about
// places shuffled, or when a sentence's slots are not those of what its row names.
RemakeHintTables LoadRemakeHintTables(const std::vector<RemakeChest>& chests, const std::vector<RemakeShopSlot>& shops,
                                      const std::vector<RemakeGift>& gifts,
                                      const std::vector<RemakeSkulltula>& skulltulas,
                                      const std::vector<RemakeSongPlace>& songs);

// A dungeon item named for the dungeon it counts for: its kind, the game's item after Item_Dungeon_, then the dungeon's
// folder, as Map_ForestTemple. A gift or a cow raises its item by at most 31 characters of the item's name, and each
// such name is shorter.
std::string NamedForItsDungeon(std::string_view item, std::string_view folder);

// The remake name of the item each shuffled chest, shop slot, gift, skulltula and song place gives. Where several
// remake names stand for one SoH item, the chests in table order, then the slots, the gifts and the skulltulas give the
// names the shuffled chests held, the slots' fillers, the gifts held and the skulltulas' tokens, each as often as it
// occurred.
std::map<RandomizerCheck, std::string> PlacedRemakeItems(const std::vector<RemakeChest>& chests,
                                                         const std::vector<RemakeShopSlot>& shops,
                                                         const std::vector<RemakeGift>& gifts,
                                                         const std::vector<RemakeSkulltula>& skulltulas,
                                                         const std::vector<RemakeSongPlace>& songs);

struct StoneHint {
    RemakeStone stone;
    std::string tagged;
    std::string plain;
};

// A message the seed rewrites, and its text in the patcher's tags.
struct MessageText {
    std::string file;
    std::string label;
    std::optional<MessageCopy> copy;
    bool after = false; // the game's message stays, and the text follows it in a box of its own
    std::string tagged;
};

// A new game that starts as an adult by the Master Sword's pedestal, with the sword and what Rauru's place holds: the
// remake item his film would give, which the start passes.
struct AdultStart {
    std::string raurusGift;
};

// The plan the patcher reads: each actor of each shuffled chest, in table order, with the remake item placed there, the
// Desert Colossus's ways out that wait for the carpenters' rescue and the fortress's gate wherever Link can reach the
// Colossus before the rescue (the songs shuffled, the Requiem started, or the Gerudo Pass shuffled or started), and
// with Malon's place shuffled the vine climb's hatch that waits for the Weird Egg's record. Then the event flow strings
// every seed changes, and each site of each shuffled gift with its item and the text that keeps the Stone of Agony's
// guide shut after the 20-token reward. Where Link can hold the Gerudo Pass apart from the rescue, the gatekeeper's
// talk and the Gerudo's questions, modules, schedules and expressions ask for the pass where the game's ask for the
// rescue, and the Light sage's quest follows the pass. With the songs shuffled, the windmill's and the Bolero's lessons
// then name their own lesson where they named their song, and each song place's lesson takes the melody type, the line
// and the gift of the song placed there.
// A song place that holds no song gives its item, with its lesson cut out by remake/lesson_cuts.tsv.
// Then the saved values a new game starts with that the rules or the settings count on, the gossip stones' texts, the
// messages the seed rewrites or adds, with the event that shows each one added and the event that brings each one the
// game says once on every talk, each shuffled shop slot with its item and price, each slot a count leaves with the
// game's goods it sells, each shuffled skulltula with its item, each shuffled loose item that gives another item than
// its own, with that item, and for each step the seed starts with the actors of the finds that bring a new game to it.
// An adult start also begins by the pedestal, past the opening and the first pull's films, with the sword and Rauru's
// gift.
nlohmann::ordered_json RemakePlan(const std::string& seed, const std::vector<RemakeChest>& chests,
                                  const std::vector<RemakeChest>& looseItems, const RemakeShops& shops,
                                  const std::vector<RemakeGift>& gifts,
                                  const std::vector<RemakeSkulltula>& skulltulas,
                                  const std::vector<RemakeSongPlace>& songs, const SeedSettings& settings,
                                  const std::map<RandomizerCheck, std::string>& items,
                                  const std::vector<StoneHint>& hints, const std::vector<MessageText>& messages,
                                  const std::optional<AdultStart>& adultStart);
