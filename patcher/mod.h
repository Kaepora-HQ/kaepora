// A plan as a mod. Under romfs/, at their paths in the game's RomFS, are each placement file, event flow, schedule and
// actor pack the plan changes, the pack of each actor it adds and the actor tables with their rows, the two English
// text packs if the plan gives texts to gossip stones or other messages, the stones' flow if it gives gossip stones
// texts, the opening's flow if it skips the opening, the Kokiri Sword chest's flow if the chest holds another item,
// each logic module the plan copies or changes, the start sequence's module if the start holds a Heart Container or
// an item that brings magic, the size table if a file outgrows its entry or is new, the game data list if the plan
// names start values, start items or shop slots or skips the opening, the actor packs that let a bomb out of the bag
// with no strength, the logic module that lets every adult put the Master Sword back, the Temple of Time's placement
// with Sheik waiting behind the sword, Dodongo's Cavern's placement with its Lizalfos waiting for no scene, and the
// pouch table in which the Fairy Bow and the Fairy Slingshot bring their quiver and bullet bag. Under exefs/ is the
// patch to the game's program (program_patch.h).
#pragma once

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

struct PlannedChest {
    uint64_t hash;
    std::vector<std::string> files; // RomFS paths of the placement files that hold the chest
    std::string dropActor;
};

// A string parameter of an event in an event flow, and the text it takes. A gift names its item this way.
struct PlannedEventText {
    std::string flow; // RomFS path of the event flow
    std::string event;
    std::string param;
    std::string text;
};

// An integer parameter of an event in an event flow, and the value it takes. A song's lesson names its melody this way.
struct PlannedEventNumber {
    std::string flow; // RomFS path of the event flow
    std::string event;
    std::string param;
    int32_t value;
};

// A question of an event flow on a saved true-or-false value, made to ask an expression of the game data list or of
// the plan instead. The two questions answer true as the same case, so its cases keep their events. The Prelude of
// Light's arrival in the Temple of Time asks the bridge's expression this way.
struct PlannedEventExpression {
    std::string flow; // RomFS path of the event flow
    std::string event;
    std::string expression;
};

// An event of an event flow that goes on to another event of its flow: an action, a join or a sub-flow call by its next
// event, a switch by each of its cases. With no next, an action, a join or a sub-flow call ends its branch.
struct PlannedEventNext {
    std::string flow; // RomFS path of the event flow
    std::string event;
    std::optional<std::string> next;
};

// An entry point of an event flow that starts at an event of its flow.
struct PlannedEventEntry {
    std::string flow; // RomFS path of the event flow
    std::string entry;
    std::string event;
};

// A saved true-or-false value of the game data list that an event of an event flow sets true as it ends: an action, a
// join or a sub-flow call. Talon goes home to the ranch as Epona's escape writes her quest Complete this way.
struct PlannedEventWrite {
    std::string flow; // RomFS path of the event flow
    std::string event;
    std::string flag;
};

// An actor of an event flow's cast, which the flow makes by its name, made under another name. A reward's scene shows
// the item its place gives this way. When the flow binds the actor to a locator and plays nothing on it, an item with a
// hold-up pose plays it after the bind, as the game's own scenes hold up an item they bind.
struct PlannedCastName {
    std::string flow; // RomFS path of the event flow
    std::string actor;
    std::string name;
};

// A logic module whose bytes are another module's of the game, before the plan swaps its strings. It is no larger than
// the module it replaces, so the game's size table holds it. Zelda's scene in the Temple of Time waits for an
// expression of the mod's own this way, in a copy of the Prelude lesson's module, which reads an expression where hers
// reads a quest step.
struct PlannedModuleCopy {
    std::string file;   // RomFS path of the module
    std::string copyOf; // RomFS path of the game's module it takes the bytes of
};

// A string of a logic or sequence module, which the game reads uncompressed, and the string that takes its place. The
// new string is no longer than the old, and NUL bytes fill the rest, so the module keeps its size. The Door of Time
// opens on another quest's step this way, and an adult start names its first scene.
struct PlannedModuleText {
    std::string file; // RomFS path of the module
    std::string from;
    std::string to;
};

// A string of a member of an actor or schedule pack, swapped as a module's string is. The archery attendant's
// schedule at the archery's Ready step follows the Gerudo Pass this way.
struct PlannedPackText {
    std::string pack; // RomFS path of the pack
    std::string member;
    std::string from;
    std::string to;
};

// A gossip stone says the message whose label is its name.
struct PlannedStoneText {
    std::string label;
    std::string text; // the message as a text pack stores it
};

// A message of a text pack, and the text it says after the control codes the game's message opens with. A copy is a
// new message under a label the file lacks, opening with the codes the copied message opens with, in every language's
// pack; outside English it says the copied message whole.
struct PlannedMessageText {
    std::string file; // the message file in the text pack, e.g. EventFlowMsg/SignboardWood.msbt
    std::string label;
    std::optional<std::string> copyOf; // the label of the copied message
    std::string text;                  // as a text pack stores it
    bool after = false;                // the game's message stays whole and the text follows in a box of its own
};

// A shopkeeper actor, and the goods list in its pack that it sells from.
struct Shopkeeper {
    std::string actor;
    std::string goodsList;
};

// A placed actor, by the RomFS path of its placement file and its hash there.
struct PlacedActor {
    std::string file;
    uint64_t hash;
};

// A placed actor that stands only while a saved true-or-false value or expression of the game data list holds, as the
// game's own placements gate actors on quest steps. The Desert Colossus's ways out wait for the Spirit quest this way.
// A presence that names the flag it replaces points the actor's own presence on that flag at this one instead, and
// keeps its negation. A new presence that is negated stands only while its flag is false.
struct PlannedPresence {
    PlacedActor actor;
    std::string flag;
    std::optional<std::string> replaces;
    bool negated = false;
};

// An expression of the mod's own, or one of the game's that it redefines, true while every Bool and expression of
// allOf is and none of noneOf: each one of the game data list or a claim of the plan. An expression query can name it,
// and none can name a Bool. A redefined expression keeps the game's entry and hash, so whatever names it reads the
// plan's. The prison guards' expression asks for a Link being taken to the prison without the Gerudo Pass this way.
struct PlannedExpression {
    std::string name;
    std::vector<std::string> allOf;
    std::vector<std::string> noneOf;
    bool redefines = false;
};

// The entry of an NPC's schedule that holds on a flag in the game, made to hold on another and to start another
// talk. It keeps its reversal. An entry that is a copy first takes its actions and events from the default entry of a
// participant schedule. The talk is a row of the event setting table.
struct PlannedScheduleEntry {
    std::string file; // RomFS path of the schedule
    std::string replaces;
    std::string flag;
    std::optional<std::string> copyOf; // the participant schedule's path in its pack
    std::string talk;
};

// A step of a quest that moves on to the quest's next step once a saved true-or-false value or expression holds, from
// that step only, as the game moves the Forest quest on from Step03 once Link holds the Hookshot. The quest table names
// the value on the step. The Light sage's quest follows the Gerudo Pass this way.
struct PlannedForcedStep {
    std::string quest; // the quest's name, as SageOfLight
    std::string step;
    std::string flag;
};

// An item a shop slot sells at a price, once.
struct ItemSale {
    std::string item;
    int32_t price;
};

// One of the game's goods actors, which a shop slot sells at its base price as often as Link likes, as the game's own
// slots sell their goods.
struct GoodsSale {
    std::string goods;
};

// A shop slot and what it sells. Each shelf shows the slot in one scene.
struct PlannedShopSlot {
    std::vector<Shopkeeper> shopkeepers;
    uint32_t slot; // the index in each shopkeeper's goods list
    std::vector<PlacedActor> shelves;
    std::variant<ItemSale, GoodsSale> sale;
};

// An item a placed actor gives: the actor's hash, every placement file that places it, and the item. A Gold Skulltula
// drops it; a loose item is it.
struct PlannedActorItem {
    uint64_t hash;
    std::vector<std::string> files;
    std::string item;
};

// The age of the Link a gate gives to.
enum class GateAge { Any, Child, Adult };

// A place that gives once: the head of an entry point of an event flow gives the item the first time it runs, and the
// entry point's own events every time after. A claim of the plan records the first time. A cow's milk takes one. The
// entry point of two cows that one age each meets takes two, a child's and an adult's.
struct PlannedGate {
    std::string flow; // RomFS path of the event flow
    std::string entry;
    std::string claim;
    std::string item;
    GateAge age;
};

// A copy of the plain cow under a name of its own, Animal_Cow_ and more, which the placed cows name in its stead. A
// gate on its milk, its entry point PushToBottleMilk_ and the name's end in the cow flow, gives once for these cows
// alone.
struct PlannedCowCopy {
    std::string name;
    std::vector<PlacedActor> placements;
};

// A dungeon item under a name of its own: the item's kind, then the DungeonInfo place it counts for, as
// Map_ForestTemple. A chest, a loose spot or a gift gives it by that name, and the program patch counts it for that
// place wherever it is found: it sets the saved value counts names, as DungeonInfo.ForestTemple.IsGetMap, and for a
// small key adds 1 to the place's two key counts too. It is a copy of the game's item.
struct PlannedDungeonItemCopy {
    std::string name;
    std::string item;
    std::string counts;
};

// An Enum's value, by its name.
struct Choice {
    std::string name;

    auto operator<=>(const Choice&) const = default;
};

// A saved value as a new game starts with it: a Bool, an Int, a Float, an Enum or a String64 of the game data list.
using StartValue = std::variant<bool, int32_t, float, Choice, std::string>;

struct Plan {
    std::vector<PlannedChest> chests;
    std::vector<PlannedPresence> presences;
    std::vector<PlannedEventText> eventTexts;
    std::vector<PlannedEventNumber> eventNumbers;
    std::vector<PlannedEventExpression> eventExpressions;
    std::vector<PlannedEventNext> eventNexts;
    std::vector<PlannedModuleCopy> moduleCopies;
    std::vector<PlannedModuleText> moduleTexts;
    std::vector<PlannedPackText> packTexts;
    std::vector<PlannedEventEntry> eventEntries;
    std::vector<PlannedEventWrite> eventWrites;
    std::vector<PlannedCastName> castNames;
    // By name, or for a value the save names only by its hash, by 0x and its eight hex digits.
    std::map<std::string, StartValue> startValues;
    std::vector<PlannedStoneText> stoneTexts;
    std::vector<PlannedMessageText> messageTexts;
    std::vector<PlannedShopSlot> shops;
    // Schedule files that lose their last entry, the one on the castle quest complete.
    std::vector<std::string> castleEntriesRemoved;
    std::vector<PlannedScheduleEntry> scheduleEntries;
    std::vector<PlannedForcedStep> forcedSteps;
    bool openingSkipped;
    bool cutscenesSkipped;
    std::vector<PlannedActorItem> skulltulas;
    std::vector<PlannedActorItem> looseItems;
    // Items a new game holds, as a chest or a gift names them, with the records a find of each in turn writes. An item
    // listed again is found again. A start does not put a sword or a shield in Link's hand, count the items in the menu
    // or put one on a button, as a find does.
    std::vector<std::string> startItems;
    int32_t startHearts = 3;             // before the Heart Containers among the start items
    std::vector<std::string> claims;     // saved Bools of the mod's own, false in a new game
    std::vector<PlannedExpression> expressions;
    std::vector<PlannedCowCopy> cowCopies;
    std::vector<PlannedGate> gates;
    std::vector<PlannedDungeonItemCopy> dungeonItemCopies;
    // Every small key counts in one shared count that every lock reads and spends.
    bool smallKeysFitAnyLock = false;
    // The ocarinas the seed hands over at a place other than the game's own: Saria's gift gives the Fairy Ocarina and
    // the moat the Ocarina of Time. A start is no place.
    std::vector<std::string> movedOcarinas;
};

// Throws, naming the part, when the plan is not the shape the generator writes.
Plan ParsePlan(const nlohmann::json& json);

// The mod's files by their path in the mod's folder. Throws when the game file holds another version of the game, or
// when its files do not hold what the plan changes.
std::map<std::string, std::string> ModFiles(const std::filesystem::path& nup, const Plan& plan);

// Writes the data to the file at the path, making its folders.
void WriteFile(const std::filesystem::path& path, std::string_view data);
