#include "soh/Enhancements/randomizer/location_access.h"
#include "soh/Enhancements/randomizer/entrance.h"

using namespace Rando;

void RegionTable_Init_HyruleField() {
    // clang-format off
    areaTable[RR_HYRULE_FIELD] = Region("Hyrule Field", SCENE_HYRULE_FIELD, {
        //Events
        EVENT_ACCESS(LOGIC_BIG_POE_KILL,       logic->HasBottle() && logic->CanUse(RG_FAIRY_BOW) && (logic->SummonEpona() || ctx->GetTrickOption(RT_HF_BIG_POE_WITHOUT_EPONA))),
        // The running man comes with the mask quest's step after the hood is rented, which waits only for Link to
        // hold the hood (HappyMaskSaleMan_UntilRentMaskOfBunny), and no stone is asked for.
        EVENT_ACCESS(LOGIC_SOLD_BUNNY_HOOD,    logic->IsChild && logic->HasItem(RG_BUNNY_HOOD) && logic->HasItem(RG_CHILD_WALLET) && logic->HasItem(RG_SPEAK_HYLIAN)),
        // The Fairy Thought beside the heart piece chest stands only in the adult field.
        EVENT_ACCESS(LOGIC_READ_HF_CHEST_FAIRY_THOUGHT, logic->IsAdult),
        // So does the one that tells the password, on the tree beside the scrub's hole.
        EVENT_ACCESS(LOGIC_READ_HF_SCRUB_FAIRY_THOUGHT, logic->IsAdult),
        // A Skullwalltula hangs on the wall of the child field's south grotto. A bomb or the hammer opens the grotto
        // for both ages.
        EVENT_ACCESS(LOGIC_KILLED_HF_SOUTH_GROTTO_WALLTULA, logic->IsChild && AnyAgeTime([]{return logic->BlastOrSmash();}) && logic->CanKillEnemy(RE_WALLTULA)),
    }, {
        //Locations
        // The Door of Time's quest refuses the stones until Zelda is met, and takes them at Impa's send-off or as a
        // stone's dungeon ends. Zelda flees past the moat once the quest has both, or with "Stones" once Link holds
        // the three stones after the send-off.
        LOCATION(RC_HF_OCARINA_OF_TIME_ITEM,       logic->IsChild && logic->ZeldaCanFlee() && logic->Get(LOGIC_MET_ZELDA) && logic->HasItem(RG_BRONZE_SCALE)),
        LOCATION(RC_SONG_FROM_OCARINA_OF_TIME,     logic->IsChild && logic->ZeldaCanFlee() && logic->Get(LOGIC_MET_ZELDA) && logic->HasItem(RG_BRONZE_SCALE)),
        LOCATION(RC_HF_POND_STORMS_FAIRY,          logic->CanUse(RG_SONG_OF_STORMS)),
        // Only the adult field has the three chests with a Poe beside them. Reaching the one on Lake Hylia's shore may
        // take the refilled lake.
        LOCATION(RC_LH_POE_CHEST,                  logic->IsAdult && logic->Get(LOGIC_WATER_TEMPLE_CLEAR) && logic->HasItem(RG_OPEN_CHEST)),
        LOCATION(RC_HF_SOUTH_POE_CHEST,            logic->IsAdult && logic->HasItem(RG_OPEN_CHEST)),
        LOCATION(RC_HF_NORTH_POE_CHEST,            logic->IsAdult && logic->HasItem(RG_OPEN_CHEST)),
        // From the tower floor, the hookshot latches onto vines that end on the chest's terrace.
        LOCATION(RC_HF_TOWER_CHEST,                logic->CanUse(RG_HOOKSHOT) && logic->HasItem(RG_OPEN_CHEST)),
        // The Song of Storms opens the hole by the way to Kakariko. Below it, the chest appears once its two ReDeads
        // are dead.
        LOCATION(RC_HF_REDEAD_GROTTO_CHEST,        logic->CanOpenStormsGrotto() && logic->CanKillEnemy(RE_REDEAD, ED_CLOSE, true, 2) && logic->HasItem(RG_OPEN_CHEST)),
        // The chest opens only for child Link, once adult Link has read the Fairy Thought beside it.
        LOCATION(RC_HF_FAIRY_THOUGHT_CHEST,        logic->IsChild && logic->Get(LOGIC_READ_HF_CHEST_FAIRY_THOUGHT) && logic->HasItem(RG_OPEN_CHEST)),
        // The scrub in the grotto under the hole north of the moat, which a bomb opens, sells only to child Link and asks
        // for the password, which adult Link reads on the Fairy Thought outside.
        LOCATION(RC_HF_DEKU_SCRUB_GROTTO,          logic->IsChild && logic->BlastOrSmash() && logic->Get(LOGIC_READ_HF_SCRUB_FAIRY_THOUGHT) && logic->CanStunDeku() && logic->HasItem(RG_SPEAK_DEKU) && GetCheckPrice() <= GetWalletCapacity()),
        // In the grottos under the east and the south hole, which a bomb or the hammer opens.
        LOCATION(RC_HF_EAST_GROTTO_GOSSIP_STONE,   logic->BlastOrSmash()),
        LOCATION(RC_HF_SOUTH_GROTTO_GOSSIP_STONE,  logic->BlastOrSmash()),
        // The remake's cow grotto has no Gold Skulltula. The one that stands for it is in a box in the adult field's
        // south grotto, which holds it only once child Link has killed that grotto's Skullwalltula.
        LOCATION(RC_HF_GS_COW_GROTTO,              logic->IsAdult && logic->Get(LOGIC_KILLED_HF_SOUTH_GROTTO_WALLTULA) && logic->CanBreakCrates() && logic->CanKillEnemy(RE_GOLD_SKULLTULA)),
        // A roll into the tree by the Big Poe fences drops it, by day or night, in either age's field.
        LOCATION(RC_LLR_GS_BACK_WALL,              logic->CanBonkTrees() && logic->CanKillEnemy(RE_GOLD_SKULLTULA)),
        LOCATION(RC_HF_CENTRAL_GRASS_1,            logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_CENTRAL_GRASS_2,            logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_CENTRAL_GRASS_3,            logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_CENTRAL_GRASS_4,            logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_CENTRAL_GRASS_5,            logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_CENTRAL_GRASS_6,            logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_CENTRAL_GRASS_7,            logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_CENTRAL_GRASS_8,            logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_CENTRAL_GRASS_9,            logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_CENTRAL_GRASS_10,           logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_CENTRAL_GRASS_11,           logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_CENTRAL_GRASS_12,           logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_SOUTH_GRASS_1,              logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_SOUTH_GRASS_2,              logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_SOUTH_GRASS_3,              logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_SOUTH_GRASS_4,              logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_SOUTH_GRASS_5,              logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_SOUTH_GRASS_6,              logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_SOUTH_GRASS_7,              logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_SOUTH_GRASS_8,              logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_SOUTH_GRASS_9,              logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_SOUTH_GRASS_10,             logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_SOUTH_GRASS_11,             logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_SOUTH_GRASS_12,             logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_MARKET_GRASS_1,        logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_MARKET_GRASS_2,        logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_MARKET_GRASS_3,        logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_MARKET_GRASS_4,        logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_MARKET_GRASS_5,        logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_MARKET_GRASS_6,        logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_MARKET_GRASS_7,        logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_MARKET_GRASS_8,        logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_MARKET_GRASS_9,        logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_MARKET_GRASS_10,       logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_MARKET_GRASS_11,       logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_MARKET_GRASS_12,       logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_KF_GRASS_1,            logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_KF_GRASS_2,            logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_KF_GRASS_3,            logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_KF_GRASS_4,            logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_KF_GRASS_5,            logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_KF_GRASS_6,            logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_KF_GRASS_7,            logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_KF_GRASS_8,            logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_KF_GRASS_9,            logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_KF_GRASS_10,           logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_KF_GRASS_11,           logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_NEAR_KF_GRASS_12,           logic->CanCutShrubs() || logic->SummonEpona()),
        LOCATION(RC_HF_SILVER_BOULDER,             logic->CanUse(RG_SILVER_GAUNTLETS)),
        LOCATION(RC_HF_ROCK_1,                     logic->CanBreakRocks()),
        LOCATION(RC_HF_ROCK_2,                     logic->CanBreakRocks()),
        LOCATION(RC_HF_ROCK_3,                     logic->CanBreakRocks()),
        LOCATION(RC_HF_ROCK_4,                     logic->CanBreakRocks()),
        LOCATION(RC_HF_ROCK_5,                     logic->CanBreakRocks()),
        LOCATION(RC_HF_ROCK_6,                     logic->CanBreakRocks()),
        LOCATION(RC_HF_ROCK_7,                     logic->CanBreakRocks()),
        LOCATION(RC_HF_ROCK_8,                     logic->CanBreakRocks()),
        LOCATION(RC_HF_BOULDER_NORTH,              logic->BlastOrSmash()),
        LOCATION(RC_HF_BOULDER_BY_MARKET,          logic->BlastOrSmash()),
        LOCATION(RC_HF_BOULDER_SOUTH,              logic->BlastOrSmash()),
        LOCATION(RC_HF_BRONZE_BOULDER_1,           logic->IsAdult && logic->CanUse(RG_MEGATON_HAMMER)),
        LOCATION(RC_HF_BRONZE_BOULDER_2,           logic->IsAdult && logic->CanUse(RG_MEGATON_HAMMER)),
        LOCATION(RC_HF_BRONZE_BOULDER_3,           logic->IsAdult && logic->CanUse(RG_MEGATON_HAMMER)),
        LOCATION(RC_HF_BRONZE_BOULDER_4,           logic->IsAdult && logic->CanUse(RG_MEGATON_HAMMER)),
        LOCATION(RC_HF_NEAR_LLR_TREE,              logic->CanBonkTrees()),
        LOCATION(RC_HF_NEAR_LH_TREE,               logic->CanBonkTrees()),
        LOCATION(RC_HF_CHILD_NEAR_GV_TREE,         logic->IsChild && logic->CanBonkTrees()),
        LOCATION(RC_HF_ADULT_NEAR_GV_TREE,         logic->IsAdult && logic->CanBonkTrees()),
        LOCATION(RC_HF_NEAR_ZR_TREE,               logic->CanBonkTrees()),
        LOCATION(RC_HF_NEAR_KAK_TREE,              logic->CanBonkTrees()),
        LOCATION(RC_HF_NEAR_KAK_SMALL_TREE,        logic->CanBonkTrees()),
        LOCATION(RC_HF_NEAR_MARKET_TREE_1,         logic->CanBonkTrees()),
        LOCATION(RC_HF_NEAR_MARKET_TREE_2,         logic->CanBonkTrees()),
        LOCATION(RC_HF_NEAR_MARKET_TREE_3,         logic->CanBonkTrees()),
        LOCATION(RC_HF_NORTHWEST_TREE_1,           logic->CanBonkTrees()),
        LOCATION(RC_HF_NORTHWEST_TREE_2,           logic->CanBonkTrees()),
        LOCATION(RC_HF_NORTHWEST_TREE_3,           logic->CanBonkTrees()),
        LOCATION(RC_HF_NORTHWEST_TREE_4,           logic->CanBonkTrees()),
        LOCATION(RC_HF_NORTHWEST_TREE_5,           logic->CanBonkTrees()),
        LOCATION(RC_HF_NORTHWEST_TREE_6,           logic->CanBonkTrees()),
        LOCATION(RC_HF_EAST_TREE_1,                logic->CanBonkTrees()),
        LOCATION(RC_HF_EAST_TREE_2,                logic->CanBonkTrees()),
        LOCATION(RC_HF_EAST_TREE_3,                logic->CanBonkTrees()),
        LOCATION(RC_HF_EAST_TREE_4,                logic->CanBonkTrees()),
        LOCATION(RC_HF_EAST_TREE_5,                logic->CanBonkTrees()),
        LOCATION(RC_HF_EAST_TREE_6,                logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_1,           logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_2,           logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_3,           logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_4,           logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_5,           logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_6,           logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_7,           logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_8,           logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_9,           logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_10,          logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_11,          logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_12,          logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_13,          logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_14,          logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_15,          logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_16,          logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_17,          logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_18,          logic->CanBonkTrees()),
        LOCATION(RC_HF_SOUTHEAST_TREE_19,          logic->CanBonkTrees()),
        LOCATION(RC_HF_CHILD_SOUTHEAST_TREE_1,     logic->IsChild && logic->CanBonkTrees()),
        LOCATION(RC_HF_CHILD_SOUTHEAST_TREE_2,     logic->IsChild && logic->CanBonkTrees()),
        LOCATION(RC_HF_CHILD_SOUTHEAST_TREE_3,     logic->IsChild && logic->CanBonkTrees()),
        LOCATION(RC_HF_CHILD_SOUTHEAST_TREE_4,     logic->IsChild && logic->CanBonkTrees()),
        LOCATION(RC_HF_CHILD_SOUTHEAST_TREE_5,     logic->IsChild && logic->CanBonkTrees()),
        LOCATION(RC_HF_CHILD_SOUTHEAST_TREE_6,     logic->IsChild && logic->CanBonkTrees()),
        LOCATION(RC_HF_TEKTITE_GROTTO_TREE,        logic->CanBonkTrees()),
        LOCATION(RC_HF_BUSH_NEAR_LAKE_1,           true),
        LOCATION(RC_HF_BUSH_NEAR_LAKE_2,           true),
        LOCATION(RC_HF_BUSH_NEAR_LAKE_3,           true),
        LOCATION(RC_HF_BUSH_NEAR_LAKE_4,           true),
        LOCATION(RC_HF_BUSH_NEAR_LAKE_5,           true),
        LOCATION(RC_HF_BUSH_NEAR_LAKE_6,           true),
        LOCATION(RC_HF_BUSH_NEAR_LAKE_7,           true),
        LOCATION(RC_HF_BUSH_NEAR_LAKE_8,           true),
        LOCATION(RC_HF_BUSH_NEAR_LAKE_9,           true),
        LOCATION(RC_HF_BUSH_NEAR_LAKE_10,          true),
        LOCATION(RC_HF_BUSH_NEAR_LAKE_11,          true),
        LOCATION(RC_HF_NORTHERN_BUSH_1,            true),
        LOCATION(RC_HF_NORTHERN_BUSH_2,            true),
        LOCATION(RC_HF_NORTHERN_BUSH_3,            true),
        LOCATION(RC_HF_NORTHERN_BUSH_4,            true),
        LOCATION(RC_HF_NORTHERN_BUSH_5,            true),
        LOCATION(RC_HF_NORTHERN_BUSH_6,            true),
        LOCATION(RC_HF_CHILD_NORTHERN_BUSH_1,      logic->IsChild),
        LOCATION(RC_HF_CHILD_NORTHERN_BUSH_2,      logic->IsChild),
        LOCATION(RC_HF_CHILD_NORTHERN_BUSH_3,      logic->IsChild),
        LOCATION(RC_HF_CHILD_NORTHERN_BUSH_4,      logic->IsChild),
        LOCATION(RC_HF_CHILD_NORTHERN_BUSH_5,      logic->IsChild),
        LOCATION(RC_HF_CHILD_NORTHERN_BUSH_6,      logic->IsChild),
        LOCATION(RC_HF_CHILD_NORTHERN_BUSH_7,      logic->IsChild),
        LOCATION(RC_HF_CHILD_NORTHERN_BUSH_8,      logic->IsChild),
        LOCATION(RC_HF_CHILD_NORTHERN_BUSH_9,      logic->IsChild),
        LOCATION(RC_HF_CHILD_NORTHERN_BUSH_10,     logic->IsChild),
        LOCATION(RC_HF_CHILD_NORTHERN_BUSH_11,     logic->IsChild),
        LOCATION(RC_HF_BUSH_BY_ROCKY_PATH_1,       true),
        LOCATION(RC_HF_BUSH_BY_ROCKY_PATH_2,       true),
        LOCATION(RC_HF_BUSH_BY_ROCKY_PATH_3,       true),
        LOCATION(RC_HF_BUSH_BY_ROCKY_PATH_4,       true),
        LOCATION(RC_HF_BUSH_BY_ROCKY_PATH_5,       true),
        LOCATION(RC_HF_BUSH_BY_ROCKY_PATH_6,       true),
        LOCATION(RC_HF_SOUTHERN_BUSH_1,            true),
        LOCATION(RC_HF_SOUTHERN_BUSH_2,            true),
        LOCATION(RC_HF_SOUTHERN_BUSH_3,            true),
        LOCATION(RC_HF_SOUTHERN_BUSH_4,            true),
        LOCATION(RC_HF_SOUTHERN_BUSH_5,            true),
        LOCATION(RC_HF_SOUTHERN_BUSH_6,            true),
        LOCATION(RC_HF_SOUTHERN_BUSH_7,            true),
        LOCATION(RC_HF_SOUTHERN_BUSH_8,            true),
        LOCATION(RC_HF_SOUTHERN_BUSH_9,            true),
        LOCATION(RC_HF_SOUTHERN_BUSH_10,           true),
        LOCATION(RC_HF_SOUTHERN_BUSH_11,           true),
        LOCATION(RC_HF_SOUTHERN_BUSH_12,           true),
        LOCATION(RC_HF_CHILD_SOUTHERN_BUSH_1,      logic->IsChild),
        LOCATION(RC_HF_CHILD_SOUTHERN_BUSH_2,      logic->IsChild),
        LOCATION(RC_HF_CHILD_SOUTHERN_BUSH_3,      logic->IsChild),
        LOCATION(RC_HF_CHILD_SOUTHERN_BUSH_4,      logic->IsChild),
        LOCATION(RC_HF_CHILD_SOUTHERN_BUSH_5,      logic->IsChild),
        LOCATION(RC_HF_CHILD_SOUTHERN_BUSH_6,      logic->IsChild),
        LOCATION(RC_HF_CHILD_SOUTHERN_BUSH_7,      logic->IsChild),
        LOCATION(RC_HF_CHILD_SOUTHERN_BUSH_8,      logic->IsChild),
        LOCATION(RC_HF_CHILD_SOUTHERN_BUSH_9,      logic->IsChild),
        LOCATION(RC_HF_CHILD_SOUTHERN_BUSH_10,     logic->IsChild),
        LOCATION(RC_HF_CHILD_SOUTHERN_BUSH_11,     logic->IsChild),
        LOCATION(RC_HF_CHILD_SOUTHERN_BUSH_12,     logic->IsChild),
        LOCATION(RC_HF_CASTLE_EXIT_ARROW_SIGN,     logic->CanRead()),
        LOCATION(RC_HF_WOODED_EXIT_ARROW_SIGN,     logic->CanRead()),
        LOCATION(RC_HF_ROCKY_PATH_EXIT_ARROW_SIGN, logic->CanRead()),
        LOCATION(RC_HF_FENCED_ARROW_SIGN,          logic->CanRead()),
        LOCATION(RC_HF_CENTER_EXIT_ARROW_SIGN,     logic->CanRead()),
        LOCATION(RC_HF_RIVER_EXIT_ARROW_SIGN,      logic->CanRead()),
        LOCATION(RC_HF_STAIRS_EXIT_ARROW_SIGN,     logic->CanRead()),
        LOCATION(RC_HF_WONDER_BRIDGE_1,            logic->IsChild),
        LOCATION(RC_HF_WONDER_BRIDGE_2,            logic->IsChild),
        LOCATION(RC_HF_WONDER_BRIDGE_3,            logic->IsChild),
    }, {
        //Exits
        ENTRANCE(RR_LW_BRIDGE,              true),
        ENTRANCE(RR_GERUDO_VALLEY,          true),
        ENTRANCE(RR_MARKET_ENTRANCE,        true),
        ENTRANCE(RR_KAKARIKO_VILLAGE,       true),
        ENTRANCE(RR_ZR_FRONT,               true),
        ENTRANCE(RR_LON_LON_RANCH,          true),
        ENTRANCE(RR_HF_SOUTHEAST_GROTTO,    AnyAgeTime([]{return logic->BlastOrSmash();})),
        ENTRANCE(RR_HF_TO_LAKE_HYLIA,       logic->CanClimbLadder() || logic->SummonEpona() || (logic->IsAdult && (logic->CanMegajump(true) || logic->CanBombRecoilHover()))),
        ENTRANCE(RR_HF_OPEN_GROTTO,         true),
        ENTRANCE(RR_HF_INSIDE_FENCE_GROTTO, logic->CanOpenBombGrotto()),
        ENTRANCE(RR_HF_COW_GROTTO,          (logic->CanUse(RG_MEGATON_HAMMER) || logic->IsChild) && logic->CanOpenBombGrotto()),
        ENTRANCE(RR_HF_NEAR_MARKET_GROTTO,  AnyAgeTime([]{return logic->BlastOrSmash();})),
        ENTRANCE(RR_HF_FAIRY_GROTTO,        AnyAgeTime([]{return logic->BlastOrSmash();})),
        ENTRANCE(RR_HF_NEAR_KAK_GROTTO,     logic->CanOpenBombGrotto()),
        ENTRANCE(RR_HF_TEKTITE_GROTTO,      logic->CanOpenBombGrotto()),
    });

    areaTable[RR_HF_TO_LAKE_HYLIA] = Region("HF to Lake Hylia", SCENE_HYRULE_FIELD, {}, {}, {
        //Exits
        ENTRANCE(RR_LAKE_HYLIA,   true),
        ENTRANCE(RR_HYRULE_FIELD, logic->CanClimbLadder() || logic->SummonEpona()),
    });

    areaTable[RR_HF_SOUTHEAST_GROTTO] = Region("HF Southeast Grotto", SCENE_GROTTOS, grottoEvents, {
        //Locations
        LOCATION(RC_HF_SOUTHEAST_GROTTO_CHEST,                   logic->HasItem(RG_OPEN_CHEST)),
        LOCATION(RC_HF_SOUTHEAST_GROTTO_FISH,                    logic->HasBottle()),
        LOCATION(RC_HF_SOUTHEAST_GROTTO_GOSSIP_STONE_FAIRY,      logic->CallGossipFairy()),
        LOCATION(RC_HF_SOUTHEAST_GROTTO_GOSSIP_STONE_FAIRY_BIG,  logic->CanUse(RG_SONG_OF_STORMS)),
        LOCATION(RC_HF_SOUTHEAST_GROTTO_GOSSIP_STONE,            true),
        LOCATION(RC_HF_SOUTHEAST_GROTTO_BEEHIVE_LEFT,            logic->CanBreakLowerBeehives()),
        LOCATION(RC_HF_SOUTHEAST_GROTTO_BEEHIVE_RIGHT,           logic->CanBreakLowerBeehives()),
        LOCATION(RC_HF_SOUTHEAST_GROTTO_GRASS_1,                 logic->CanCutShrubs()),
        LOCATION(RC_HF_SOUTHEAST_GROTTO_GRASS_2,                 logic->CanCutShrubs()),
        LOCATION(RC_HF_SOUTHEAST_GROTTO_GRASS_3,                 logic->CanCutShrubs()),
        LOCATION(RC_HF_SOUTHEAST_GROTTO_GRASS_4,                 logic->CanCutShrubs()),
        LOCATION(RC_HF_SOUTHEAST_BOULDER_GROTTO_BUTTERFLY_FAIRY, logic->CanUse(RG_STICKS)),
    }, {
        //Exits
        ENTRANCE(RR_HYRULE_FIELD, true),
    });

    areaTable[RR_HF_OPEN_GROTTO] = Region("HF Open Grotto", SCENE_GROTTOS, grottoEvents, {
        //Locations
        LOCATION(RC_HF_OPEN_GROTTO_CHEST,                  logic->HasItem(RG_OPEN_CHEST)),
        LOCATION(RC_HF_OPEN_GROTTO_FISH,                   logic->HasBottle()),
        LOCATION(RC_HF_OPEN_GROTTO_GOSSIP_STONE_FAIRY,     logic->CallGossipFairy()),
        LOCATION(RC_HF_OPEN_GROTTO_GOSSIP_STONE_FAIRY_BIG, logic->CanUse(RG_SONG_OF_STORMS)),
        LOCATION(RC_HF_OPEN_GROTTO_GOSSIP_STONE,           true),
        LOCATION(RC_HF_OPEN_GROTTO_BEEHIVE_LEFT,           logic->CanBreakLowerBeehives()),
        LOCATION(RC_HF_OPEN_GROTTO_BEEHIVE_RIGHT,          logic->CanBreakLowerBeehives()),
        LOCATION(RC_HF_OPEN_GROTTO_GRASS_1,                logic->CanCutShrubs()),
        LOCATION(RC_HF_OPEN_GROTTO_GRASS_2,                logic->CanCutShrubs()),
        LOCATION(RC_HF_OPEN_GROTTO_GRASS_3,                logic->CanCutShrubs()),
        LOCATION(RC_HF_OPEN_GROTTO_GRASS_4,                logic->CanCutShrubs()),
        LOCATION(RC_HF_OPEN_GROTTO_BUTTERFLY_FAIRY,        logic->CanUse(RG_STICKS)),
    }, {
        //Exits
        ENTRANCE(RR_HYRULE_FIELD, true),
    });

    areaTable[RR_HF_INSIDE_FENCE_GROTTO] = Region("HF Inside Fence Grotto", SCENE_GROTTOS, {}, {
        //Locations
        LOCATION(RC_HF_INSIDE_FENCE_GROTTO_BEEHIVE, logic->CanBreakLowerBeehives()),
        LOCATION(RC_HF_FENCE_GROTTO_STORMS_FAIRY,   logic->CanUse(RG_SONG_OF_STORMS)),
    }, {
        //Exits
        ENTRANCE(RR_HYRULE_FIELD, true),
    });

    areaTable[RR_HF_COW_GROTTO] = Region("HF Cow Grotto", SCENE_GROTTOS, {}, {}, {
        //Exits
        ENTRANCE(RR_HYRULE_FIELD,              true),
        ENTRANCE(RR_HF_COW_GROTTO_BEHIND_WEBS, logic->HasFireSource() || logic->CanUse(RG_BOMB_BAG)),
    });

    areaTable[RR_HF_COW_GROTTO_BEHIND_WEBS] = Region("HF Cow Grotto Behind Webs", SCENE_GROTTOS, {
        //Events
        EVENT_ACCESS(LOGIC_BUG_ACCESS,   logic->CanCutShrubs()),
        EVENT_ACCESS(LOGIC_FAIRY_ACCESS, logic->CallGossipFairy()),
    }, {
        //Locations
        LOCATION(RC_HF_COW_GROTTO_COW,                    logic->CanUse(RG_EPONAS_SONG)),
        LOCATION(RC_HF_COW_GROTTO_GOSSIP_STONE_FAIRY,     logic->CallGossipFairy()),
        LOCATION(RC_HF_COW_GROTTO_GOSSIP_STONE_FAIRY_BIG, logic->CanUse(RG_SONG_OF_STORMS)),
        LOCATION(RC_HF_COW_GROTTO_GOSSIP_STONE,           true),
        LOCATION(RC_HF_COW_GROTTO_POT_1,                  logic->CanBreakPots()),
        LOCATION(RC_HF_COW_GROTTO_POT_2,                  logic->CanBreakPots()),
        LOCATION(RC_HF_COW_GROTTO_GRASS_1,                logic->CanCutShrubs()),
        LOCATION(RC_HF_COW_GROTTO_GRASS_2,                logic->CanCutShrubs()),
    }, {
        //Exits
        ENTRANCE(RR_HF_COW_GROTTO, true),
    });

    areaTable[RR_HF_NEAR_MARKET_GROTTO] = Region("HF Near Market Grotto", SCENE_GROTTOS, grottoEvents, {
        //Locations
        LOCATION(RC_HF_NEAR_MARKET_GROTTO_CHEST,                  logic->HasItem(RG_OPEN_CHEST)),
        LOCATION(RC_HF_NEAR_MARKET_GROTTO_FISH,                   logic->HasBottle()),
        LOCATION(RC_HF_NEAR_MARKET_GROTTO_GOSSIP_STONE_FAIRY,     logic->CallGossipFairy()),
        LOCATION(RC_HF_NEAR_MARKET_GROTTO_GOSSIP_STONE_FAIRY_BIG, logic->CanUse(RG_SONG_OF_STORMS)),
        LOCATION(RC_HF_NEAR_MARKET_GROTTO_GOSSIP_STONE,           true),
        LOCATION(RC_HF_NEAR_MARKET_GROTTO_BEEHIVE_LEFT,           logic->CanBreakLowerBeehives()),
        LOCATION(RC_HF_NEAR_MARKET_GROTTO_BEEHIVE_RIGHT,          logic->CanBreakLowerBeehives()),
        LOCATION(RC_HF_NEAR_MARKET_GROTTO_GRASS_1,                logic->CanCutShrubs()),
        LOCATION(RC_HF_NEAR_MARKET_GROTTO_GRASS_2,                logic->CanCutShrubs()),
        LOCATION(RC_HF_NEAR_MARKET_GROTTO_GRASS_3,                logic->CanCutShrubs()),
        LOCATION(RC_HF_NEAR_MARKET_GROTTO_GRASS_4,                logic->CanCutShrubs()),
        LOCATION(RC_HF_NEAR_MARKET_GROTTO_BUTTERFLY_FAIRY,        logic->CanUse(RG_STICKS)),
    }, {
        //Exits
        ENTRANCE(RR_HYRULE_FIELD, true),
    });

    areaTable[RR_HF_FAIRY_GROTTO] = Region("HF Fairy Grotto", SCENE_GROTTOS, {
        //Events
        EVENT_ACCESS(LOGIC_FAIRY_ACCESS, true),
    }, {
        //Locations
        LOCATION(RC_HF_FAIRY_GROTTO_FAIRY_1, true),
        LOCATION(RC_HF_FAIRY_GROTTO_FAIRY_2, true),
        LOCATION(RC_HF_FAIRY_GROTTO_FAIRY_3, true),
        LOCATION(RC_HF_FAIRY_GROTTO_FAIRY_4, true),
        LOCATION(RC_HF_FAIRY_GROTTO_FAIRY_5, true),
        LOCATION(RC_HF_FAIRY_GROTTO_FAIRY_6, true),
        LOCATION(RC_HF_FAIRY_GROTTO_FAIRY_7, true),
        LOCATION(RC_HF_FAIRY_GROTTO_FAIRY_8, true),
    }, {
        //Exits
        ENTRANCE(RR_HYRULE_FIELD, true),
    });

    areaTable[RR_HF_NEAR_KAK_GROTTO] = Region("HF Near Kak Grotto", SCENE_GROTTOS, {}, {
        //Locations
        LOCATION(RC_HF_GS_NEAR_KAK_GROTTO, logic->HookshotOrBoomerang()),
    }, {
        //Exits
        ENTRANCE(RR_HYRULE_FIELD, true),
    });

    areaTable[RR_HF_TEKTITE_GROTTO] = Region("HF Tektite Grotto", SCENE_GROTTOS, {}, {
        //Locations
        LOCATION(RC_HF_TEKTITE_GROTTO_FREESTANDING_POH, logic->HasItem(RG_GOLDEN_SCALE) || logic->CanUse(RG_IRON_BOOTS)),
    }, {
        //Exits
        ENTRANCE(RR_HYRULE_FIELD, true),
    });

    // clang-format on
}
