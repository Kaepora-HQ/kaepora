#include "new_actor.h"

#include "bytes.h"
#include "compression.h"
#include "held_model.h"
#include "song_notes.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <ranges>
#include <stdexcept>

// The goods actor of the Zora Tunic, for adult Link's shelf. A new goods actor is its pack without these members,
// which are the tunic's own.
constexpr std::string_view GoodsTemplate = "Shop_Armor_Zora";
constexpr std::string_view TemplateTable =
    "GameParameter/GameParameterTable/Obj_Armor_Zora.engine__actor__GameParameterTable.bgyml";
constexpr std::array<std::string_view, 10> TemplateOwn = {
    "Actor/Shop_Armor_Zora.engine__actor__ActorParam.bgyml",
    "Component/AnimationParam/Obj_Armor_Zora.engine__component__AnimationParam.bgyml",
    "Component/ModelInfo/Obj_Armor_Zora.engine__component__ModelInfo.bgyml",
    "Component/PouchContentParam/Obj_Armor_Zora.game__component__PouchContentParam.bgyml",
    "Component/PouchContentParam/Obj_Armor_Goron.game__component__PouchContentParam.bgyml",
    "Component/PouchContentParam/ArmorDefault.game__component__PouchContentParam.bgyml",
    "Component/PouchContentParam/ArmorGetTypeMedium.game__component__PouchContentParam.bgyml",
    TemplateTable,
    "GameParameter/PlayerEquipmentActor/Obj_Armor_Zora.game__actor__PlayerEquipmentActor.bgyml",
    "GameParameter/PriceParam/Obj_Armor_Zora.game__pouchcontent__PriceParam.bgyml",
};
constexpr std::string_view ZeroPricePack = "Shop_Mask_Gerudo";
constexpr std::string_view ZeroPrice = "GameParameter/PriceParam/Item_Mask_Gerudo.game__pouchcontent__PriceParam.bgyml";

static std::string ActorMember(std::string_view actor) {
    return std::format("Actor/{}.engine__actor__ActorParam.bgyml", actor);
}

std::string WorkPath(std::string_view actor) {
    return std::format("Work/Actor/{}.engine__actor__ActorParam.gyml", actor);
}

std::string WorkPathActor(std::string_view path) {
    constexpr std::string_view prefix = "Work/Actor/";
    constexpr std::string_view suffix = ".engine__actor__ActorParam.gyml";
    if (!path.starts_with(prefix) || !path.ends_with(suffix)) {
        throw std::runtime_error(std::format("\"{}\" names no actor", path));
    }
    return std::string(path.substr(prefix.size(), path.size() - prefix.size() - suffix.size()));
}

static std::string PouchMember(std::string_view actor) {
    return std::format("Component/PouchContentParam/{}.game__component__PouchContentParam.bgyml", actor);
}

// The pack member a reference names: "?Component/X.bgyml" names Component/X.bgyml, and a $parent
// "Work/Actor/X.gyml" names Actor/X.bgyml.
static std::string Member(std::string_view ref) {
    if (ref.starts_with('?')) {
        return std::string(ref.substr(1));
    }
    if (!ref.starts_with("Work/") || !ref.ends_with(".gyml")) {
        throw std::runtime_error(std::format("\"{}\" names no pack member", ref));
    }
    return std::format("{}.bgyml", ref.substr(5, ref.size() - 10));
}

// The reference by which a $parent or a path names a pack member: Component/X.bgyml is Work/Component/X.gyml.
static std::string WorkRef(std::string_view member) {
    return std::format("Work/{}.gyml", member.substr(0, member.size() - std::string_view(".bgyml").size()));
}

bool IsOcarina(std::string_view actor) {
    return actor == "Item_Ocarina_Fairy" || actor == "Item_Ocarina_Time";
}

static void BuildOnItemBase(GameFile& game, const std::string& dictionary, sarc::Files& pack, std::string_view ocarina);

sarc::Files ActorPack(GameFile& game, const std::string& dictionary, std::string_view actor) {
    const std::string path = std::format("Pack/Actor/{}.pack.zs", actor);
    try {
        sarc::Files pack = sarc::Parse(Decompress(game.Read(path), dictionary));
        if (IsSong(actor)) {
            ShowNote(pack, actor);
        }
        if (IsOcarina(actor)) {
            BuildOnItemBase(game, dictionary, pack, actor);
        }
        return pack;
    } catch (const std::exception& e) {
        throw std::runtime_error(std::format("{}: {}", path, e.what()));
    }
}

byml::Node& Value(byml::Node& dict, std::string_view key) {
    byml::Node* value = byml::Find(dict, key);
    if (value == nullptr) {
        throw std::runtime_error(std::format("no {}", key));
    }
    return *value;
}

static byml::Node Merged(byml::Node parent, const byml::Node& child) {
    for (const byml::Entry& entry : child.dict) {
        byml::Node* value = byml::Find(parent, entry.key);
        if (value != nullptr && value->type == byml::Type::Dict && entry.value.type == byml::Type::Dict) {
            *value = Merged(*value, entry.value);
        } else {
            byml::FindOrAdd(parent, entry.key, entry.value.type) = entry.value;
        }
    }
    return parent;
}

// Every $parent chain ends at a parent that no pack holds.
static byml::Node Resolved(const sarc::Files& pack, const std::string& member) {
    byml::Node node = byml::Parse(pack.at(member)).root;
    const byml::Node* parent = byml::Find(node, "$parent");
    if (parent == nullptr) {
        return node;
    }
    const std::string path = Member(parent->string);
    std::erase_if(node.dict, [](const byml::Entry& entry) { return entry.key == "$parent"; });
    return pack.contains(path) ? Merged(Resolved(pack, path), node) : node;
}

std::string RecordActor(GameFile& game, const std::string& packDictionary, std::string_view item) {
    constexpr std::string_view prefix = "?ActorSystem/ActorName/";
    constexpr std::string_view suffix = ".engine__actor__ActorName.bgyml";
    byml::Node actor = Resolved(ActorPack(game, packDictionary, item), ActorMember(item));
    const std::string& name = Value(Value(actor, "Components"), "ActorNameRef").string;
    if (!name.starts_with(prefix) || !name.ends_with(suffix)) {
        throw std::runtime_error(std::format("{}'s ActorNameRef \"{}\" names no actor", item, name));
    }
    return name.substr(prefix.size(), name.size() - prefix.size() - suffix.size());
}

static void Add(sarc::Files& pack, const std::string& member, const std::string& data) {
    const auto [at, added] = pack.emplace(member, data);
    if (!added && at->second != data) {
        throw std::runtime_error(std::format("the new pack already holds another {}", member));
    }
}

static void AddWithParents(sarc::Files& pack, const sarc::Files& from, std::string member) {
    while (from.contains(member)) {
        Add(pack, member, from.at(member));
        byml::Node node = byml::Parse(from.at(member)).root;
        const byml::Node* parent = byml::Find(node, "$parent");
        if (parent == nullptr) {
            return;
        }
        member = Member(parent->string);
    }
}

// A reference to an actor names that actor, not a member to carry.
static void NamedMembers(const byml::Node& node, std::vector<std::string>& members) {
    if (node.type == byml::Type::String &&
        (node.string.starts_with('?') || (node.string.starts_with("Work/") && node.string.ends_with(".gyml"))) &&
        !Member(node.string).starts_with("Actor/")) {
        members.push_back(Member(node.string));
    }
    for (const byml::Node& item : node.array) {
        NamedMembers(item, members);
    }
    for (const byml::Entry& entry : node.dict) {
        NamedMembers(entry.value, members);
    }
}

static void AddTree(sarc::Files& pack, const sarc::Files& from, const std::string& member) {
    if (!from.contains(member)) {
        return;
    }
    const bool carried = pack.contains(member);
    Add(pack, member, from.at(member));
    if (carried || !member.ends_with(".bgyml")) {
        return;
    }
    std::vector<std::string> named;
    NamedMembers(byml::Parse(from.at(member)).root, named);
    for (const std::string& name : named) {
        AddTree(pack, from, name);
    }
}

// The game builds the Goron's Bracelet, an item Link also wears, on the item base most items are built on, and its pack
// holds the base and what the base names.
constexpr std::string_view ItemBase = "Item_EventObject_Base";
constexpr std::string_view ItemBasePack = "Item_Gauntlet_Goron";
// An ocarina's own parts that it keeps on the item base: its name, model, pouch content, parameters and links, and its
// accessory and capture parts, as the bracelet keeps its own. Without the accessory part Link plays another ocarina's
// model (seen). Of its other parts, the base has one of each kind, and the bracelet has none of the rest.
constexpr std::array<std::string_view, 9> OcarinaParts = {
    "AccessoryRef", "ActorNameRef",    "CaptureRef", "ELinkRef", "GameParameterTableRef",
    "ModelInfoRef", "PouchContentRef", "SLinkRef",   "XLinkRef",
};

// The pack holds only what its actor names, as the game's own packs do.
static void BuildOnItemBase(GameFile& game, const std::string& dictionary, sarc::Files& pack,
                            std::string_view ocarina) {
    byml::Document param = byml::Parse(pack.at(ActorMember(ocarina)));
    std::erase_if(Value(param.root, "Components").dict, [](const byml::Entry& entry) {
        return std::ranges::find(OcarinaParts, entry.key) == OcarinaParts.end();
    });
    byml::FindOrAdd(param.root, "$parent", byml::Type::String).string = WorkRef(ActorMember(ItemBase));
    pack[ActorMember(ocarina)] = byml::Write(param);
    AddTree(pack, ActorPack(game, dictionary, ItemBasePack), ActorMember(ItemBase));
    sarc::Files named;
    for (const std::string& member : { ActorMember(ocarina), ActorMember(ItemBase) }) {
        AddTree(named, pack, member);
    }
    pack = std::move(named);
}

const std::string& RowId(const byml::Node& row) {
    const auto id = std::ranges::find(row.dict, "__RowId", &byml::Entry::key);
    if (id == row.dict.end()) {
        throw std::runtime_error("an actor table row has no __RowId");
    }
    return id->value.string;
}

byml::Node& Row(byml::Node& table, std::string_view actor) {
    const auto row = std::ranges::find(table.array, actor, RowId);
    if (row == table.array.end()) {
        throw std::runtime_error(std::format("the actor table has no row for {}", actor));
    }
    return *row;
}

static byml::Node& Row(ActorTables& tables, std::string_view table, std::string_view actor) {
    return Row(tables.find(table)->second.root, actor);
}

// A song's note is built on the rupee's skeleton, so a copy of a song is animated as the rupee. A song's own actor
// names no animation, as in the game: with one, a chest that holds the song shows no "Open" prompt (seen).
static std::string_view AnimatedAs(std::string_view item) {
    return IsSong(item) ? "TBox_Rupee_Green" : item;
}

struct Animation {
    byml::Node ref;
    sarc::Files pack; // holds the member the reference names
};

static Animation AnimationOf(GameFile& game, const std::string& dictionary, std::string_view item,
                             const sarc::Files& own) {
    const std::string_view actor = AnimatedAs(item);
    sarc::Files pack = actor == item ? own : ActorPack(game, dictionary, actor);
    byml::Node param = Resolved(pack, ActorMember(actor));
    return { .ref = Value(Value(param, "Components"), "AnimationRef"), .pack = std::move(pack) };
}

// A copy of a template actor under a name of its own: the template's pack, and its actor parameter, which the copy's
// own member takes when the copy is done.
struct Copy {
    NewActor actor;
    byml::Document param;
};

// Throws when the game already has an actor of the name.
static Copy CopyOf(GameFile& game, const std::string& dictionary, std::string_view shownOn, std::string name) {
    if (game.Files().contains(std::format("Pack/Actor/{}.pack.zs", name))) {
        throw std::runtime_error(std::format("the game already has an actor {}", name));
    }
    Copy copy{ .actor = { .name = std::move(name), .pack = ActorPack(game, dictionary, shownOn) } };
    copy.param = byml::Parse(copy.actor.pack.at(ActorMember(shownOn)));
    return copy;
}

// Shows the item on a copy: the item's name and model, posed by the animation AnimationOf gives it, with the members
// they name. Answers the item's own components.
static byml::Node ShowItem(GameFile& game, const std::string& dictionary, const ItemActor& given, Copy& copy) {
    byml::Node ownActor = Resolved(given.pack, ActorMember(given.name));
    byml::Node& ownComponents = Value(ownActor, "Components");
    byml::Node& components = Value(copy.param.root, "Components");
    for (const std::string_view key : { "ActorNameRef", "ModelInfoRef" }) {
        Value(components, key) = Value(ownComponents, key);
    }
    AddTree(copy.actor.pack, given.pack, Member(Value(components, "ModelInfoRef").string));
    const Animation animation = AnimationOf(game, dictionary, given.name, given.pack);
    Value(components, "AnimationRef") = animation.ref;
    AddTree(copy.actor.pack, animation.pack, Member(animation.ref.string));
    return ownComponents;
}

// The copy's own pouch content under its own name, which its actor gives itself by.
static void OwnPouch(Copy& copy, const byml::Document& pouch) {
    Add(copy.actor.pack, PouchMember(copy.actor.name), byml::Write(pouch));
    Value(Value(copy.param.root, "Components"), "PouchContentRef").string = "?" + PouchMember(copy.actor.name);
}

// The copy done: its actor parameter under its own name, and its rows, each named for it.
static NewActor Done(Copy copy, std::map<std::string, byml::Node, std::less<>> rows) {
    Add(copy.actor.pack, ActorMember(copy.actor.name), byml::Write(copy.param));
    copy.actor.rows = std::move(rows);
    for (auto& [_, row] : copy.actor.rows) {
        Value(row, "__RowId").string = copy.actor.name;
    }
    return std::move(copy.actor);
}

float DepthUnderOrigin(byml::Node& actorInfoRow) {
    return std::max(0.0f, -byml::FloatOf(Value(Value(actorInfoRow, "ModelAabbMin"), "Y")));
}

// The heaps of an actor the patcher builds on a frame's parts, written into the row: the frame's, or the item's own
// sizes plus half again where larger, since a goods actor needs less than the item's own actor with the same model
// (85,672 bytes for the Hylian Shield's goods against 93,432 for its chest item).
static void SizeHeaps(byml::Node& row, byml::Node frame, byml::Node item) {
    for (const std::string_view key : { "InstanceHeapSize", "PreActorRenderInfoHeapSize" }) {
        Value(row, key).scalar = AlignUp(std::max(Value(frame, key).scalar, Value(item, key).scalar * 3 / 2), 8);
    }
}

void ShowOcarina(ActorTables& tables, std::string_view ocarina) {
    byml::Node& row = Row(tables, ActorInfoPath, ocarina);
    std::erase_if(row.dict, [](const byml::Entry& entry) { return entry.key == "CalcPriority"; });
    SizeHeaps(row, Row(tables, ActorInfoPath, ItemBasePack), row);
}

// The template's row, showing the item: its name, model, animation and bounds, its heaps sized as SizeHeaps says, and
// its radii the larger of the two.
static byml::Node ActorInfoRow(ActorTables& tables, std::string_view shownOn, const ItemActor& item) {
    byml::Node row = Row(tables, ActorInfoPath, shownOn);
    byml::Node own = item.actorInfo;
    for (const std::string_view key : { "ActorName", "FmdbName", "ModelProjectName", "ModelAabbMax", "ModelAabbMin" }) {
        Value(row, key) = Value(own, key);
    }
    const std::string_view animated = AnimatedAs(item.name);
    Value(row, "AnimationResources") =
        Value(animated == item.name ? own : Row(tables, ActorInfoPath, animated), "AnimationResources");
    SizeHeaps(row, row, own);
    for (const std::string_view key : { "CalcRadius", "DisplayRadius", "LoadRadius" }) {
        byml::Node& radius = Value(row, key);
        radius = byml::FloatOf(Value(own, key)) > byml::FloatOf(radius) ? Value(own, key) : radius;
    }
    return row;
}

ItemActor GameItem(GameFile& game, const std::string& packDictionary, ActorTables& tables, const std::string& item) {
    return { .name = item,
             .pack = ActorPack(game, packDictionary, item),
             .actorInfo = Row(tables, ActorInfoPath, item),
             .pouchActorInfo = Row(tables, PouchActorInfoPath, item) };
}

NewActor GoodsActor(GameFile& game, const std::string& packDictionary, ActorTables& tables, const std::string& item) {
    Copy copy = CopyOf(game, packDictionary, GoodsTemplate, std::format("Shop_{}", item));
    const ItemActor given = GameItem(game, packDictionary, tables, item);
    const sarc::Files& own = given.pack;
    sarc::Files& pack = copy.actor.pack;
    byml::Document table = byml::Parse(pack.at(std::string(TemplateTable)));
    for (const std::string_view member : TemplateOwn) {
        pack.erase(std::string(member));
    }

    byml::Node ownComponents = ShowItem(game, packDictionary, given, copy);
    byml::Node& components = Value(copy.param.root, "Components");

    // The item's pouch content, under the goods actor's name, gives the item where the item's actor gives itself.
    const std::string ownPouch = Member(Value(ownComponents, "PouchContentRef").string);
    byml::Document pouch = byml::Parse(own.at(ownPouch));
    if (const byml::Node* parent = byml::Find(pouch.root, "$parent")) {
        AddWithParents(pack, own, Member(parent->string));
    }
    byml::Node gives = Resolved(own, ownPouch);
    if (byml::Find(gives, "PouchActor") == nullptr && byml::Find(gives, "BundleActor") == nullptr) {
        byml::FindOrAdd(pouch.root, "PouchActor", byml::Type::String).string = WorkPath(item);
    }
    byml::FindOrAdd(pouch.root, "IsNotOpenStockNumDisplay", byml::Type::Bool).scalar = 1;
    OwnPouch(copy, pouch);

    // The tunic's table, without what Link wears, and a price of 0.
    const std::string price =
        std::format("GameParameter/PriceParam/{}.game__pouchcontent__PriceParam.bgyml", copy.actor.name);
    byml::Node& tableComponents = Value(table.root, "Components");
    std::erase_if(tableComponents.dict, [](const byml::Entry& entry) { return entry.key == "PlayerEquipmentActor"; });
    Value(tableComponents, "PriceParam").string = "?" + price;
    Add(pack, price, ActorPack(game, packDictionary, ZeroPricePack).at(std::string(ZeroPrice)));
    const std::string tableMember =
        std::format("GameParameter/GameParameterTable/{}.engine__actor__GameParameterTable.bgyml", copy.actor.name);
    Add(pack, tableMember, byml::Write(table));
    Value(components, "GameParameterTableRef").string = "?" + tableMember;

    // The item's pouch row with no BuyingPrice, as the Megaton Hammer's has none, so the base price is 0 there too.
    byml::Node pouchRow = given.pouchActorInfo;
    std::erase_if(pouchRow.dict, [](const byml::Entry& entry) { return entry.key == "BuyingPrice"; });
    return Done(std::move(copy), { { std::string(ActorInfoPath), ActorInfoRow(tables, GoodsTemplate, given) },
                                   { std::string(GameActorInfoPath), Row(tables, GameActorInfoPath, GoodsTemplate) },
                                   { std::string(PouchActorInfoPath), pouchRow } });
}

constexpr std::string_view Token = "Obj_Token_Gold";
constexpr std::string_view TokenEffects = "ELinkRef";
constexpr std::array<std::string_view, 5> TokenPickUp = {
    "DefaultAutoGet", "GetDemoOffsetPos", "IsPickedUpEmitXlinkKey", "PickedUpEmitXlinkKey", "PlayGetEventManyTimes",
};

NewActor TokenCopy(GameFile& game, const std::string& packDictionary, ActorTables& tables, const ItemActor& given) {
    const std::string& item = given.name;
    Copy copy = CopyOf(game, packDictionary, Token, std::format("{}_{}", Token, item));
    const sarc::Files& own = given.pack;
    sarc::Files& pack = copy.actor.pack;
    byml::Document pouch = byml::Parse(pack.at(PouchMember(Token)));
    pack.erase(ActorMember(Token));
    pack.erase(PouchMember(Token));

    byml::Node& components = Value(copy.param.root, "Components");
    for (const std::string_view key : { "ModelInfoRef", "AnimationRef" }) {
        pack.erase(Member(Value(components, key).string));
    }
    // The token's effect link draws its golden ring and glow around whatever model the copy shows.
    pack.erase(Member(Value(components, TokenEffects).string));
    std::erase_if(components.dict, [](const byml::Entry& entry) { return entry.key == TokenEffects; });
    byml::Node ownComponents = ShowItem(game, packDictionary, given, copy);
    const std::string ownPouch = Member(Value(ownComponents, "PouchContentRef").string);
    AddWithParents(pack, own, ownPouch);

    std::erase_if(pouch.root.dict, [](const byml::Entry& entry) {
        return std::ranges::find(TokenPickUp, entry.key) == TokenPickUp.end();
    });
    byml::FindOrAdd(pouch.root, "$parent", byml::Type::String).string = WorkRef(ownPouch);
    byml::Node gives = Resolved(own, ownPouch);
    if (const byml::Node* named = byml::Find(gives, "PouchActor")) {
        byml::FindOrAdd(pouch.root, "PouchActor", byml::Type::String) = *named;
    } else if (byml::Find(gives, "BundleActor") == nullptr) {
        byml::FindOrAdd(pouch.root, "PouchActor", byml::Type::String).string = WorkPath(item);
    }
    OwnPouch(copy, pouch);

    byml::Node actorInfo = ActorInfoRow(tables, Token, given);
    std::erase_if(actorInfo.dict, [](const byml::Entry& entry) { return entry.key == "ELinkUserName"; });
    return Done(std::move(copy), { { std::string(ActorInfoPath), actorInfo },
                                   { std::string(GameActorInfoPath), Row(tables, GameActorInfoPath, Token) },
                                   { std::string(PouchActorInfoPath), given.pouchActorInfo } });
}

struct PickupTemplate {
    std::string_view actor;
    std::string_view copyPrefix;
    std::array<std::string_view, 7> ownMembers;
    std::array<std::string_view, 4> takeKeys;
};

// The game's Hylian Shield pickup, which Link takes by touch as he takes a rupee or a small key. Seen in the game with
// another item: no glow and no sound, taken by touch, and recorded as taken. A get plays once for each item unless its
// pouch content has PlayGetEventManyTimes, so a copy keeps the pickup's and shows its item to a Link who holds it.
constexpr PickupTemplate Pickup{
    .actor = "Obj_Shield_Hylian",
    .copyPrefix = "Obj_PickupShield_",
    .ownMembers = {
        "Actor/Obj_Shield_Hylian.engine__actor__ActorParam.bgyml",
        "Component/AnimationParam/Obj_Shield_Hylian.engine__component__AnimationParam.bgyml",
        "Component/ModelInfo/Obj_Shield_Hylian.engine__component__ModelInfo.bgyml",
        "Component/PouchContentParam/AutoPickShield.game__component__PouchContentParam.bgyml",
        "Component/PouchContentParam/Obj_Shield_Hylian.game__component__PouchContentParam.bgyml",
        "GameParameter/GameParameterTable/Obj_Shield_Hylian.engine__actor__GameParameterTable.bgyml",
        "GameParameter/PlayerEquipmentActor/Obj_Shield_Hylian.game__actor__PlayerEquipmentActor.bgyml",
    },
    .takeKeys = { "DefaultAutoGet", "IsPickedUpEmitXlinkKey", "PickedUpEmitXlinkKey", "PlayGetEventManyTimes" },
};
// Bundles and dungeon items have no parameter table of their own. Their pickup takes the pickup base's, which the small
// key's pack holds.
constexpr std::string_view BaseTablePack = "Obj_Dungeon_SmallKey";
constexpr std::string_view BaseTable =
    "GameParameter/GameParameterTable/Obj_Item_Base.engine__actor__GameParameterTable.bgyml";

// The points of a shape: a sphere's center, a cylinder's two ends, and the bounds of the shape.
constexpr std::array<std::string_view, 5> ShapePoints = { "Center", "CenterA", "CenterB", "Min", "Max" };

static void MoveShapeUp(byml::Node& node, float height) {
    for (byml::Node& item : node.array) {
        MoveShapeUp(item, height);
    }
    for (byml::Entry& entry : node.dict) {
        if (std::ranges::find(ShapePoints, entry.key) == ShapePoints.end()) {
            MoveShapeUp(entry.value, height);
            continue;
        }
        byml::Node& y = Value(entry.value, "Y");
        y.scalar = std::bit_cast<uint32_t>(byml::FloatOf(y) + height);
    }
}

// The template names its physics parameters, controller set and shapes after itself. The copy takes them under its own
// name, with every shape moved up by the height. Returns the member of its physics parameters.
static std::string OwnBody(sarc::Files& pack, const std::string& physics, std::string_view copy, float height) {
    const auto renamed = [&](std::string member) {
        member.replace(member.find(Pickup.actor), Pickup.actor.size(), copy);
        return member;
    };
    byml::Document param = byml::Parse(pack.at(physics));
    byml::Node& setRef = Value(param.root, "ControllerSetPath");
    const std::string set = Member(setRef.string);
    byml::Document controllers = byml::Parse(pack.at(set));
    for (byml::Node& shape : Value(controllers.root, "ShapeNamePathAry").array) {
        byml::Node& shapeRef = Value(shape, "FilePath");
        const std::string member = Member(shapeRef.string);
        byml::Document moved = byml::Parse(pack.at(member));
        MoveShapeUp(moved.root, height);
        pack.erase(member);
        Add(pack, renamed(member), byml::Write(moved));
        shapeRef.string = WorkRef(renamed(member));
    }
    setRef.string = WorkRef(renamed(set));
    pack.erase(set);
    pack.erase(physics);
    Add(pack, renamed(set), byml::Write(controllers));
    Add(pack, renamed(physics), byml::Write(param));
    return renamed(physics);
}

NewActor PickupCopy(GameFile& game, const std::string& packDictionary, ActorTables& tables, const ItemActor& given) {
    const std::string& item = given.name;
    Copy copy = CopyOf(game, packDictionary, Pickup.actor, std::format("{}{}", Pickup.copyPrefix, item));
    const sarc::Files& own = given.pack;
    sarc::Files& pack = copy.actor.pack;
    byml::Node& components = Value(copy.param.root, "Components");
    byml::Node taken = Resolved(pack, Member(Value(components, "PouchContentRef").string));
    for (const std::string_view member : Pickup.ownMembers) {
        pack.erase(std::string(member));
    }

    byml::Node ownComponents = ShowItem(game, packDictionary, given, copy);
    // The copy's body lies under its model as the template's lies under a model whose lowest point is its origin.
    byml::Node& physics = Value(components, "PhysicsRef");
    byml::Node ownRow = given.actorInfo;
    physics.string = "?" + OwnBody(pack, Member(physics.string), copy.actor.name, -DepthUnderOrigin(ownRow));
    if (const byml::Node* table = byml::Find(ownComponents, "GameParameterTableRef")) {
        Value(components, "GameParameterTableRef") = *table;
        AddTree(pack, own, Member(table->string));
    } else {
        std::erase_if(components.dict, [](const byml::Entry& entry) { return entry.key == "GameParameterTableRef"; });
        AddTree(pack, ActorPack(game, packDictionary, BaseTablePack), std::string(BaseTable));
    }

    // A child of the item's pouch content, which gives the item where the item's actor gives itself.
    const std::string ownPouch = Member(Value(ownComponents, "PouchContentRef").string);
    AddTree(pack, own, ownPouch);
    byml::Document pouch{ .order = copy.param.order, .root = { .type = byml::Type::Dict } };
    byml::FindOrAdd(pouch.root, "$parent", byml::Type::String).string = WorkRef(ownPouch);
    for (const std::string_view key : Pickup.takeKeys) {
        const byml::Node& value = Value(taken, key);
        byml::FindOrAdd(pouch.root, std::string(key), value.type) = value;
    }
    byml::Node gives = Resolved(own, ownPouch);
    if (byml::Find(gives, "PouchActor") == nullptr && byml::Find(gives, "BundleActor") == nullptr) {
        byml::FindOrAdd(pouch.root, "PouchActor", byml::Type::String).string = WorkPath(item);
    }
    OwnPouch(copy, pouch);

    // A pickup's PouchActorInfo row is its item's, as Obj_Arrow_Fire's is Item_Arrow_Fire's.
    return Done(std::move(copy), { { std::string(ActorInfoPath), ActorInfoRow(tables, Pickup.actor, given) },
                                   { std::string(GameActorInfoPath), Row(tables, GameActorInfoPath, Pickup.actor) },
                                   { std::string(PouchActorInfoPath), given.pouchActorInfo } });
}

// The pouch add's case for the map, the compass and the boss key, which keeps no count of them. A copy gives itself
// there, where the program patch reads the copy's name. A PouchActorInfo row names the case, and a pouch content holds
// the hash of its name.
constexpr std::string_view NotPushToPouch = "NotPushToPouch";

NewActor ItemCopy(GameFile& game, const std::string& packDictionary, ActorTables& tables, const std::string& item,
                  const std::string& name) {
    Copy copy = CopyOf(game, packDictionary, item, name);
    sarc::Files& pack = copy.actor.pack;
    pack.erase(ActorMember(item));
    byml::Node& components = Value(copy.param.root, "Components");
    Value(components, "ActorNameRef").string =
        std::format("?ActorSystem/ActorName/{}.engine__actor__ActorName.bgyml", name);
    byml::Node pouchRow = Row(tables, PouchActorInfoPath, item);
    // The small key gives itself through the case that counts it for the dungeon Link stands in, and its pouch content
    // names the game's key. Its copy takes the map's case, with a pouch content that names the copy and keeps no stock,
    // as the map's does. Its row is not stockable, as the map's is not: with the small key's row stockable, a key and a
    // 0 showed over Link after the copy's get (seen in the game).
    if (byml::Node& deal = Value(pouchRow, "PouchSpecialDeal"); deal.string != NotPushToPouch) {
        deal.string = NotPushToPouch;
        Value(pouchRow, "PouchStockable").scalar = 0;
        const std::string ownPouch = Member(Value(components, "PouchContentRef").string);
        byml::Node own = Resolved(pack, ownPouch);
        byml::Document pouch{ .order = copy.param.order, .root = { .type = byml::Type::Dict } };
        byml::FindOrAdd(pouch.root, "$parent", byml::Type::String).string = WorkRef(ownPouch);
        byml::FindOrAdd(pouch.root, "PouchActor", byml::Type::String).string = WorkPath(name);
        byml::FindOrAdd(pouch.root, "SpecialDeal", Value(own, "SpecialDeal").type).scalar = Murmur3(NotPushToPouch);
        byml::FindOrAdd(pouch.root, "EnableStock", byml::Type::Bool).scalar = 0;
        OwnPouch(copy, pouch);
    }
    byml::Node actorInfo = Row(tables, ActorInfoPath, item);
    Value(actorInfo, "ActorName").string = name;
    return Done(std::move(copy), { { std::string(ActorInfoPath), actorInfo },
                                   { std::string(GameActorInfoPath), Row(tables, GameActorInfoPath, item) },
                                   { std::string(PouchActorInfoPath), pouchRow } });
}

// The Boomerang's actor, an event object with no body, as most items' actors are. A prop is its pack without these
// members, which are the Boomerang's own.
constexpr std::string_view PropTemplate = "Item_Boomerang";
constexpr std::array<std::string_view, 9> PropTemplateOwn = {
    "Actor/Item_Boomerang.engine__actor__ActorParam.bgyml",
    "Component/AnimationParam/Item_Boomerang.engine__component__AnimationParam.bgyml",
    "Component/ModelInfo/Item_Boomerang.engine__component__ModelInfo.bgyml",
    "Component/PouchContentParam/Item_Boomerang.game__component__PouchContentParam.bgyml",
    "GameBalance/AttackParam/Item_Boomerang.game__gamebalance__AttackParam.bgyml",
    "GameParameter/AssginableItemParam/Item_Boomerang.game__actor__AssginableItemParam.bgyml",
    "GameParameter/Boomerang/Item_Boomerang.game__player__Boomerang.bgyml",
    "GameParameter/GameParameterTable/Item_Boomerang.engine__actor__GameParameterTable.bgyml",
    "GameParameter/MenuActorParam/ItemMenuActorBase.game__ui__MenuActorParam.bgyml",
};

bool HasBody(const ItemActor& item) {
    return std::ranges::any_of(item.pack | std::views::keys, [](const std::string& member) {
        return member.starts_with("Phive/RigidBodyEntityParam/");
    });
}

static Copy Prop(GameFile& game, const std::string& packDictionary, const ItemActor& given, std::string name) {
    Copy copy = CopyOf(game, packDictionary, PropTemplate, std::move(name));
    for (const std::string_view member : PropTemplateOwn) {
        copy.actor.pack.erase(std::string(member));
    }

    byml::Node ownComponents = ShowItem(game, packDictionary, given, copy);
    byml::Node& components = Value(copy.param.root, "Components");
    // The item's own poses, its hold-up's among them, and what it gives, as a scene shows and names it.
    for (const std::string_view key : { "ASRef", "ASInfoRef", "PouchContentRef" }) {
        if (const byml::Node* ref = byml::Find(ownComponents, key)) {
            Value(components, key) = *ref;
            AddTree(copy.actor.pack, given.pack, Member(ref->string));
        }
    }
    std::erase_if(components.dict, [](const byml::Entry& entry) { return entry.key == "GameParameterTableRef"; });
    return copy;
}

static NewActor PropDone(Copy copy, ActorTables& tables, const ItemActor& given, byml::Node actorInfo) {
    return Done(std::move(copy), { { std::string(ActorInfoPath), std::move(actorInfo) },
                                   { std::string(GameActorInfoPath), Row(tables, GameActorInfoPath, PropTemplate) },
                                   { std::string(PouchActorInfoPath), given.pouchActorInfo } });
}

NewActor PropCopy(GameFile& game, const std::string& packDictionary, ActorTables& tables, const ItemActor& given) {
    return PropDone(Prop(game, packDictionary, given, std::format("Prop_{}", given.name)), tables, given,
                    ActorInfoRow(tables, PropTemplate, given));
}

static std::string ModelPath(byml::Node& actorInfoRow) {
    return std::format("Model/{}.{}.bfres.zs", Value(actorInfoRow, "ModelProjectName").string,
                       Value(actorInfoRow, "FmdbName").string);
}

// Half the height of a stone's close-up at the stone, in meters: the Blue Rupee, 0.38 m tall, fills 0.69 of the
// picture's height at the hold-up in Ruto's scene (measured), so the picture shows about 0.55 m there.
constexpr float CloseUpReach = 0.28f;

bool RestsOffRoot(GameFile& game, const std::string& zsDictionary, const ItemActor& item) {
    byml::Node row = item.actorInfo;
    const std::array<float, 3> root = SklRootAtRest(Decompress(game.Read(ModelPath(row)), zsDictionary));
    float distance = 0;
    for (size_t i = 0; i < 3; ++i) {
        const std::string_view axis = std::array{ "X", "Y", "Z" }[i];
        const float middle = (byml::FloatOf(Value(Value(row, "ModelAabbMin"), axis)) +
                              byml::FloatOf(Value(Value(row, "ModelAabbMax"), axis))) /
                             2;
        distance = std::hypot(distance, middle - root[i]);
    }
    return distance > CloseUpReach;
}

NewActor HeldCopy(GameFile& game, const std::string& packDictionary, const std::string& zsDictionary,
                  ActorTables& tables, const ItemActor& given) {
    Copy copy = Prop(game, packDictionary, given, std::format("Held_{}", given.name));
    byml::Node& modelRef = Value(Value(copy.param.root, "Components"), "ModelInfoRef");
    const std::string ownInfo = Member(modelRef.string);
    byml::Document info = byml::Parse(copy.actor.pack.at(ownInfo));
    Value(info.root, "ModelProjectName").string = copy.actor.name;
    copy.actor.pack.erase(ownInfo);
    const std::string heldInfo =
        std::format("Component/ModelInfo/{}.engine__component__ModelInfo.bgyml", copy.actor.name);
    Add(copy.actor.pack, heldInfo, byml::Write(info));
    modelRef.string = "?" + heldInfo;

    byml::Node own = given.actorInfo;
    std::vector<std::string> animations;
    for (byml::Node& resource : Value(own, "AnimationResources").array) {
        const std::string path = std::format("Model/{}.anim.bfres.zs", Value(resource, "ModelProjectName").string);
        if (game.Files().contains(path)) {
            animations.push_back(Decompress(game.Read(path), zsDictionary));
        }
    }
    byml::Node actorInfo = ActorInfoRow(tables, PropTemplate, given);
    Value(actorInfo, "ModelProjectName").string = copy.actor.name;
    AddedModel model{ .path = ModelPath(actorInfo),
                      .data = HeldModel(Decompress(game.Read(ModelPath(own)), zsDictionary), animations),
                      .madeFrom = ModelPath(own) };
    NewActor held = PropDone(std::move(copy), tables, given, std::move(actorInfo));
    held.model = std::move(model);
    return held;
}
