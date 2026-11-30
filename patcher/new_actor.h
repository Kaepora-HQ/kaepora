// Actors the mod adds to the game. Each has its own pack and a row in each of the game's actor tables.
#pragma once

#include "byml.h"
#include "game_file.h"
#include "sarc.h"

#include <array>
#include <map>
#include <optional>
#include <string>
#include <string_view>

// Every actor that a scene places has a row in each of these, sorted by __RowId.
constexpr std::string_view ActorInfoPath = "RSDB/ActorInfo.Product.111.rstbl.byml.zs";
constexpr std::string_view GameActorInfoPath = "RSDB/GameActorInfo.Product.111.rstbl.byml.zs";
constexpr std::string_view PouchActorInfoPath = "RSDB/PouchActorInfo.Product.111.rstbl.byml.zs";
constexpr std::array<std::string_view, 3> ActorTablePaths = { ActorInfoPath, GameActorInfoPath, PouchActorInfoPath };

const std::string& RowId(const byml::Node& row);

// How the game's tables and packs name an actor.
std::string WorkPath(std::string_view actor);

// The actor a work path names. Throws when the path names none.
std::string WorkPathActor(std::string_view path);

// The actor whose records a find of the item writes: the one its actor's ActorNameRef names. A chest's or a drop's
// form of an item names another actor than its own, as Item_Range_Bow names Weapon_Range_Bow.
std::string RecordActor(GameFile& game, const std::string& packDictionary, std::string_view item);

// The dict's value at the key. Throws when it has none.
byml::Node& Value(byml::Node& dict, std::string_view key);

// The table's row whose __RowId is the actor. Throws when the table has none.
byml::Node& Row(byml::Node& table, std::string_view actor);

// The actor's pack as a mod writes it: the game's, with a song's model its note and an ocarina built on the item base.
sarc::Files ActorPack(GameFile& game, const std::string& dictionary, std::string_view actor);

// Whether the actor is one of the two ocarinas, the pieces Link plays. The game builds them on no item base, and a
// chest's raise or a gift's hold-up of one shows empty hands (seen).
bool IsOcarina(std::string_view actor);

// The actor tables by path.
using ActorTables = std::map<std::string, byml::Document, std::less<>>;

// The ActorInfo row of an ocarina built on the item base: the base's calc order, and heaps for the base's parts.
void ShowOcarina(ActorTables& tables, std::string_view ocarina);

// A model the mod adds for an actor. Its data is as large as the game's model it is made from, whose size table entry
// it takes.
struct AddedModel {
    std::string path;
    std::string data;
    std::string madeFrom;
};

struct NewActor {
    std::string name;
    sarc::Files pack;
    std::map<std::string, byml::Node, std::less<>> rows; // by the table's path
    std::optional<AddedModel> model;
};

// A goods actor that sells the item: the item's model, animation and name on a goods actor's shelf, and what the
// item's own actor gives when bought. Its base price is 0, so a slot's PriceOffset is its whole price.
NewActor GoodsActor(GameFile& game, const std::string& packDictionary, ActorTables& tables, const std::string& item);

// An item's own actor, as a copy that shows and gives the item reads it. A map or compass named for its dungeon is an
// actor the mod adds, and every other item the game's.
struct ItemActor {
    std::string name;
    sarc::Files pack;
    byml::Node actorInfo;
    byml::Node pouchActorInfo;
};

ItemActor GameItem(GameFile& game, const std::string& packDictionary, ActorTables& tables, const std::string& item);

// A copy of the Gold Skulltula token that gives the item: the token's sound, pick-up and record of the skulltula's
// kill, with the item's name, model and animation and without the token's golden ring and glow, and what the item's
// own actor gives.
NewActor TokenCopy(GameFile& game, const std::string& packDictionary, ActorTables& tables, const ItemActor& given);

// A copy of the game's Hylian Shield pickup that gives the item: taken by touch, with the pickup's record of being
// taken and its body sunk by the model's depth under its origin, the item's name, model, animation and parameters, and
// what the item's own actor gives.
NewActor PickupCopy(GameFile& game, const std::string& packDictionary, ActorTables& tables, const ItemActor& given);

// Whether the item's actor has a body, which Link can walk into where a scene shows the item: the Piece of Heart's
// stopped him in Zelda's courtyard (seen). Read from its pack.
bool HasBody(const ItemActor& item);

// A copy of the item's actor that only shows it, for a scene's cast: the item's name, model, animations, poses and
// pouch content on the Boomerang's actor, which has no body.
NewActor PropCopy(GameFile& game, const std::string& packDictionary, ActorTables& tables, const ItemActor& given);

// Whether the middle of the item's model at rest, by its ActorInfo row's bounds, lies farther from its Skl_Root bone
// than a stone's close-up shows around the stone, so that a stone's scene draws it out of the picture (see HeldModel).
bool RestsOffRoot(GameFile& game, const std::string& zsDictionary, const ItemActor& item);

// A copy that only shows the item, as PropCopy's does, whose model rests in the item's hold-up pose about Skl_Root (see
// HeldModel): a model of its own, made from the item's.
NewActor HeldCopy(GameFile& game, const std::string& packDictionary, const std::string& zsDictionary,
                  ActorTables& tables, const ItemActor& given);

// How far an actor's model reaches under its origin, in meters, from its ActorInfo row's bounds, and 0 for a model
// whose bounds start above it. The bounds are trusted only that way: seen in the game, they put a copy of the token,
// the map and the Megaton Hammer on the floor, and one of the Lens of Truth, whose bounds start 0.92 m above its
// origin, out of sight under it.
float DepthUnderOrigin(byml::Node& actorInfoRow);

// A copy of an item under a name of its own, which names it in both of the game's name sources: its ActorInfo row's
// ActorName and its pack's ActorNameRef. The copy gives itself through the case of the function that adds an item to
// Link's pouch for the map, the compass and the boss key, where that function sees the copy's name.
NewActor ItemCopy(GameFile& game, const std::string& packDictionary, ActorTables& tables, const std::string& item,
                  const std::string& name);
