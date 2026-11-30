#include "program_patch.h"

#include "bytes.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <span>
#include <vector>

namespace {

struct Code {
    uint32_t address;
    std::span<const uint32_t> instructions;
};

// The program's code ends at 0x3C461D0 and its read-only data starts at 0x3C47000. The emulator maps the space between
// as code and fills it with zeros, and the routines below live there. Its own built-in patches use this space too, and
// it skips a built-in patch whose bytes a mod's patch has changed (Lichii's src/core/file_sys/patch_manager.cpp), so
// the routines stand.

// The function that adds an item to Link's pouch writes the lift level here. For an item whose PouchActorInfo row has
// the ExpansionAvility LiftGradeUP, it calls the game's set-enum function at 0x9B3BA0 with the GameData manager in x0,
// the hash of the row's LiftableGrade in w1, the PlayerStatus handle in x2 and the hash of "LiftGrade" in w3.
constexpr uint32_t LiftLevelWrite = 0x11103C0;
constexpr std::array CallKeepHigher{
    0x94ACDAD5u, // bl   0x3C46F14            KeepHigher, in place of bl 0x9B3BA0
};

constexpr std::array KeepHigherInstructions{
    0xA9BC7BFDu, // stp  x29, x30, [sp, #-0x40]!
    0x910003FDu, // mov  x29, sp
    0xA90107E0u, // stp  x0, x1, [sp, #0x10]   keeps the set-enum arguments
    0xA9020FE2u, // stp  x2, x3, [sp, #0x20]
    0xB90033FFu, // str  wzr, [sp, #0x30]
    0x9100C3E1u, // add  x1, sp, #0x30         where the get-enum function puts the level's hash
    0x9714D419u, // bl   0x17BF90              get enum, with the same manager, handle and member; true when it reads
    0xB94033E4u, // ldr  w4, [sp, #0x30]       w4 is the level's hash
    0x7200001Fu, // tst  w0, #0x1
    0xA9420FE2u, // ldp  x2, x3, [sp, #0x20]
    0xA94107E0u, // ldp  x0, x1, [sp, #0x10]
    0xA8C47BFDu, // ldp  x29, x30, [sp], #0x40  x30 returns to 0x11103C4, after the call it replaces
    0x54000200u, // b.eq set                   a level it cannot read is set, as the game sets it
    0x90001585u, // adrp x5, 0x3EF6000
    0x910540A5u, // add  x5, x5, #0x150        the game's hashes of None, Low, Middle and High, in that order
    0xAA1F03E6u, // mov  x6, xzr               x6 counts through them
    0x2A1F03E7u, // mov  w7, wzr               w7 becomes the level's rank
    0x2A1F03E8u, // mov  w8, wzr               w8 becomes the item's rank
    0xB86678A9u, // rank: ldr w9, [x5, x6, lsl #2]
    0x6B04013Fu, // cmp  w9, w4
    0x1A8700C7u, // csel w7, w6, w7, eq
    0x6B01013Fu, // cmp  w9, w1
    0x1A8800C8u, // csel w8, w6, w8, eq
    0x910004C6u, // add  x6, x6, #0x1
    0xF10010DFu, // cmp  x6, #0x4
    0x54FFFF21u, // b.ne rank
    0x6B0800FFu, // cmp  w7, w8
    0x54000048u, // b.hi keep                  a level above the item's grade stays
    0x1735B307u, // set: b 0x9B3BA0            set enum, with the arguments of the call it replaces
    0xD65F03C0u, // keep: ret
};

// The same function writes the dive depth here. For an item whose PouchActorInfo row has the ExpansionAvility
// DiveDepthUP, it calls the game's set-float function at 0x44C5D0 with the GameData manager in x0, the PlayerStatus
// handle in x1, the hash of "DiveDepth" in w2 and the row's DiveDepth in s0.
constexpr uint32_t DiveDepthWrite = 0x1110480;
constexpr std::array CallKeepDeeper{
    0x94ACD9E0u, // bl   0x3C46C00            KeepDeeper, in place of bl 0x44C5D0
};

constexpr std::array KeepDeeperInstructions{
    0xA9BD7BFDu, // stp  x29, x30, [sp, #-0x30]!
    0x910003FDu, // mov  x29, sp
    0xA90107E0u, // stp  x0, x1, [sp, #0x10]   keeps the set-float arguments
    0xB90023E2u, // str  w2, [sp, #0x20]
    0xBD0027E0u, // str  s0, [sp, #0x24]
    0x2A0203E3u, // mov  w3, w2
    0xAA0103E2u, // mov  x2, x1
    0x9100A3E1u, // add  x1, sp, #0x28         where the get-float function puts the depth Link has
    0x972704D4u, // bl   0x607F70              get float, with the same manager, handle and member; true when it reads
    0x2A0003E4u, // mov  w4, w0
    0xBD402BE1u, // ldr  s1, [sp, #0x28]       s1 is the depth Link has
    0xBD4027E0u, // ldr  s0, [sp, #0x24]
    0xB94023E2u, // ldr  w2, [sp, #0x20]
    0xA94107E0u, // ldp  x0, x1, [sp, #0x10]
    0xA8C37BFDu, // ldp  x29, x30, [sp], #0x30  x30 returns to 0x1110484, after the call it replaces
    0x36000064u, // tbz  w4, #0, set           a depth it cannot read is set, as the game sets it
    0x1E202020u, // fcmp s1, s0
    0x5400004Cu, // b.gt keep                  a depth deeper than the item's stays
    0x17201662u, // set: b 0x44C5D0            set float, with the arguments of the call it replaces
    0xD65F03C0u, // keep: ret
};

// The same function branches on the item's PouchSpecialDeal. The map, compass and boss key are NotPushToPouch, whose
// case starts here and records the item as got with no call for its dungeon. A small chest gives every item through
// this function. A large chest gives none of these three through it, so it does not set a value twice: its event flow
// calls the game's OneShotDungeonGetMap, OneShotDungeonGetCompass or OneShotDungeonGetBossKey instead.
constexpr uint32_t NotPushToPouchCase = 0x110ED88;
constexpr std::array JumpToAwardDungeonItem{
    0x14ACE00Au, // b    0x3C46DB0            AwardDungeonItem, in place of ldp x20, x8, [sp, #0x90]
};

// For the map, compass and boss key, does what the item's OneShot node does, and nothing for any other item. The jump
// lands inside the function, so the routine keeps x0 to x19, x30 and the flags, and the game functions it calls keep
// x20 to x29. It keeps no floating point register, as none is live at the jump.
constexpr std::array AwardDungeonItemInstructions{
    0xD10303FFu, // sub  sp, sp, #0xC0
    0xA90007E0u, // stp  x0, x1, [sp]
    0xA9010FE2u, // stp  x2, x3, [sp, #0x10]
    0xA90217E4u, // stp  x4, x5, [sp, #0x20]
    0xA9031FE6u, // stp  x6, x7, [sp, #0x30]
    0xA90427E8u, // stp  x8, x9, [sp, #0x40]
    0xA9052FEAu, // stp  x10, x11, [sp, #0x50]
    0xA90637ECu, // stp  x12, x13, [sp, #0x60]
    0xA9073FEEu, // stp  x14, x15, [sp, #0x70]
    0xA90847F0u, // stp  x16, x17, [sp, #0x80]
    0xA9097BF2u, // stp  x18, x30, [sp, #0x90]
    0xD53B4209u, // mrs  x9, nzcv
    0xA90A27F3u, // stp  x19, x9, [sp, #0xA0]
    0xF940AFF3u, // ldr  x19, [sp, #0x158]      the item's name, at [sp, #0x98] in the function's frame
    0xD0000D01u, // adrp x1, 0x3DE8000
    0x911DA421u, // add  x1, x1, #0x769         the game's string Item_Dungeon_Map
    0x9400002Eu, // bl   name_is
    0x350002A0u, // cbnz w0, map
    0xD503201Fu, // nop
    0x706966A1u, // adr  x1, 0x3D19AD3          Item_Dungeon_Compass
    0x9400002Au, // bl   name_is
    0x350002C0u, // cbnz w0, compass
    0x900008A1u, // adrp x1, 0x3D5A000
    0x911FFC21u, // add  x1, x1, #0x7FF         Item_Dungeon_BossKey
    0x94000026u, // bl   name_is
    0x340002C0u, // cbz  w0, done
    0x9400002Eu, // bl   dungeon
    0xB4000060u, // cbz  x0, boss_key_bool
    0x52800021u, // mov  w1, #0x1
    0x97D8F0AFu, // bl   0x32830E0              sets the dungeon's IsGetBossKey
    0x900081C8u, // boss_key_bool: adrp x8, 0x4C7E000
    0xF940C108u, // ldr  x8, [x8, #0x180]
    0xF9400100u, // ldr  x0, [x8]               the GameData manager
    0x52800021u, // mov  w1, #0x1
    0x52953702u, // mov  w2, #0xA9B8
    0x72BF5322u, // movk w2, #0xFA99, lsl #16   an unsaved Bool the boss key node sets too
    0x9728EF38u, // bl   0x682B20               set bool, by its hash
    0x1400000Au, // b    done
    0x94000022u, // map: bl dungeon
    0xB4000100u, // cbz  x0, done
    0x52800021u, // mov  w1, #0x1
    0x97D8F063u, // bl   0x3282FE0              sets the dungeon's IsGetMap
    0x14000005u, // b    done
    0x9400001Du, // compass: bl dungeon
    0xB4000060u, // cbz  x0, done
    0x52800021u, // mov  w1, #0x1
    0x97D8F07Eu, // bl   0x3283060              sets the dungeon's IsGetCompass
    0xA94A27F3u, // done: ldp x19, x9, [sp, #0xA0]
    0xD51B4209u, // msr  nzcv, x9
    0xA94007E0u, // ldp  x0, x1, [sp]
    0xA9410FE2u, // ldp  x2, x3, [sp, #0x10]
    0xA94217E4u, // ldp  x4, x5, [sp, #0x20]
    0xA9431FE6u, // ldp  x6, x7, [sp, #0x30]
    0xA94427E8u, // ldp  x8, x9, [sp, #0x40]
    0xA9452FEAu, // ldp  x10, x11, [sp, #0x50]
    0xA94637ECu, // ldp  x12, x13, [sp, #0x60]
    0xA9473FEEu, // ldp  x14, x15, [sp, #0x70]
    0xA94847F0u, // ldp  x16, x17, [sp, #0x80]
    0xA9497BF2u, // ldp  x18, x30, [sp, #0x90]
    0x910303FFu, // add  sp, sp, #0xC0
    0xA94923F4u, // ldp  x20, x8, [sp, #0x90]   the instruction the jump replaced
    0x17531FBAu, // b    0x110ED8C              the rest of the case
    0xAA1303E0u, // name_is: mov x0, x19        w0 = 1 when the string at x1 is the item's name
    0x38401402u, // next: ldrb w2, [x0], #0x1
    0x38401423u, // ldrb w3, [x1], #0x1
    0x6B03005Fu, // cmp  w2, w3
    0x54000081u, // b.ne differ
    0x35FFFF82u, // cbnz w2, next
    0x52800020u, // mov  w0, #0x1
    0xD65F03C0u, // ret
    0x2A1F03E0u, // differ: mov w0, wzr
    0xD65F03C0u, // ret
    0xA9BF7BFDu, // dungeon: stp x29, x30, [sp, #-0x10]!   x0 = the dungeon Link stands in, or 0, found as the nodes do
    0x910003FDu, // mov  x29, sp
    0x900081C8u, // adrp x8, 0x4C7E000
    0xF940BD08u, // ldr  x8, [x8, #0x178]
    0xF9400100u, // ldr  x0, [x8]
    0x973B900Fu, // bl   0xB2AF20
    0xB4000040u, // cbz  x0, found
    0x973B9035u, // bl   0xB2AFC0
    0xA8C17BFDu, // found: ldp x29, x30, [sp], #0x10
    0xD65F03C0u, // ret
};

// For a seed whose dungeon items may be found outside their dungeon, AwardDungeonItem's branch for an item that is
// none of those three goes to NamedDungeonItem instead of the end of the routine.
constexpr uint32_t NoneOfTheThree = 0x3C46E14;
constexpr std::array BranchToNamedDungeonItem{
    0x34FFB760u, // cbz  w0, 0x3C46500        NamedDungeonItem, in place of cbz w0, done
};

// For an item named for its kind, Map or Compass, then _ and a place of the saved struct DungeonInfo, as
// Map_ForestTemple, sets the place's IsGetMap or IsGetCompass. Any other item it leaves. It builds the saved value's
// name, such as DungeonInfo.ForestTemple.IsGetMap, in a buffer on the stack, hashes it with the game's function, and
// sets the Bool by that hash, as the game's own flow action that sets a value by its name does. It runs inside
// AwardDungeonItem, with the item's name in x19, and goes back to its end, which restores x0 to x19, x30 and the flags;
// of the callee-saved registers it uses only x20 and x21, and keeps them.
constexpr std::array NamedDungeonItemInstructions{
    0xD101C3FFu, // sub  sp, sp, #0x70
    0xA90657F4u, // stp  x20, x21, [sp, #0x60]
    0x910003F5u, // mov  x21, sp                0x60 bytes for the saved value's name
    0xAA1303E0u, // mov  x0, x19                the item's name, as Map_ForestTemple
    0x100005E1u, // adr  x1, s_map
    0x94000013u, // bl   after_prefix
    0x70000661u, // adr  x1, s_is_get_map
    0xB50000C0u, // cbnz x0, bool
    0xAA1303E0u, // mov  x0, x19
    0x30000561u, // adr  x1, s_compass
    0x9400000Eu, // bl   after_prefix
    0x10000621u, // adr  x1, s_is_get_compass
    0xB4000120u, // cbz  x0, out
    0xAA0003F4u, // bool: mov x20, x0           the place; x1 names the member
    0x94000011u, // bl   flat_hash
    0x2A0003E2u, // mov  w2, w0
    0x900081C8u, // adrp x8, 0x4C7E000
    0xF940C108u, // ldr  x8, [x8, #0x180]
    0xF9400100u, // ldr  x0, [x8]               the GameData manager
    0x52800021u, // mov  w1, #0x1
    0x9728F174u, // bl   0x682B20               set bool, by its hash
    0xA94657F4u, // out: ldp x20, x21, [sp, #0x60]
    0x9101C3FFu, // add  sp, sp, #0x70
    0x14000244u, // b    0x3C46E6C              AwardDungeonItem's done
    0x38401422u, // after_prefix: ldrb w2, [x1], #0x1     x0 = the string at x0 after the prefix at x1, or 0
    0x340000A2u, // cbz  w2, after_prefix_end
    0x38401403u, // ldrb w3, [x0], #0x1
    0x6B03005Fu, // cmp  w2, w3
    0x54FFFF80u, // b.eq after_prefix
    0xAA1F03E0u, // mov  x0, xzr
    0xD65F03C0u, // after_prefix_end: ret
    0xF81F0FFEu, // flat_hash: str x30, [sp, #-0x10]!     w0 = the game's hash of DungeonInfo.<x20>.<x1>
    0xAA1503E2u, // mov  x2, x21
    0x500002A3u, // adr  x3, s_dungeon_info
    0x9400000Cu, // bl   copy
    0xAA1403E3u, // mov  x3, x20
    0x9400000Au, // bl   copy
    0x528005C4u, // mov  w4, #0x2E              '.'
    0x38001444u, // strb w4, [x2], #0x1
    0xAA0103E3u, // mov  x3, x1
    0x94000006u, // bl   copy
    0xAA1503E0u, // mov  x0, x21
    0x2A1F03E1u, // mov  w1, wzr
    0x9714B50Du, // bl   0x1739E0               the game's mmh3
    0xF84107FEu, // ldr  x30, [sp], #0x10
    0xD65F03C0u, // ret
    0x38401464u, // copy: ldrb w4, [x3], #0x1   copies the string at x3 to x2 and leaves x2 at its NUL
    0x38001444u, // strb w4, [x2], #0x1
    0x35FFFFC4u, // cbnz w4, copy
    0xD1000442u, // sub  x2, x2, #0x1
    0xD65F03C0u, // ret
};

// The routine's strings, right after its code: s_map, s_compass, s_dungeon_info, s_is_get_map and s_is_get_compass,
// each with its NUL.
constexpr std::string_view NamedDungeonItemStrings{ "Map_\0Compass_\0DungeonInfo.\0IsGetMap\0IsGetCompass", 49 };

// For a seed with a boss key named for its dungeon, NamedDungeonItem's branch for a name that is neither a map nor a
// compass goes to NamedBossKey instead of out.
constexpr uint32_t CompassMiss = 0x3C46530;
constexpr std::array BranchToNamedBossKey{
    0xB4000680u, // cbz  x0, 0x3C46600        NamedBossKey, in place of cbz x0, out
};

// For an item named BossKey_ and a place of DungeonInfo, as BossKey_ForestTemple, sets the place's IsGetBossKey and
// then the unsaved Bool the game's boss key node sets after it, as the large chest does for the game's boss key. Any
// other item it leaves. It runs as part of NamedDungeonItem, calls its after_prefix and flat_hash, and goes back to its
// out.
constexpr std::array NamedBossKeyInstructions{
    0xAA1303E0u, // mov  x0, x19                the item's name
    0x10000221u, // adr  x1, s_boss_key
    0x97FFFFD6u, // bl   0x3C46560              after_prefix
    0xB4FFFA40u, // cbz  x0, 0x3C46554          out
    0xAA0003F4u, // mov  x20, x0                the place
    0x300001E1u, // adr  x1, s_is_get_boss_key
    0x97FFFFD9u, // bl   0x3C4657C              flat_hash
    0x2A0003E2u, // mov  w2, w0
    0x94000005u, // bl   set_bool_true
    0x52953702u, // mov  w2, #0xA9B8
    0x72BF5322u, // movk w2, #0xFA99, lsl #16   the unsaved Bool the boss key node sets too
    0x94000002u, // bl   set_bool_true
    0x17FFFFC9u, // b    0x3C46554              out
    0x900081C8u, // set_bool_true: adrp x8, 0x4C7E000     sets the Bool whose hash is w2
    0xF940C108u, // ldr  x8, [x8, #0x180]
    0xF9400100u, // ldr  x0, [x8]               the GameData manager
    0x52800021u, // mov  w1, #0x1
    0x1728F137u, // b    0x682B20               set bool, by its hash
};

// The boss key part's strings, right after its code: s_boss_key and s_is_get_boss_key, each with its NUL.
constexpr std::string_view NamedBossKeyStrings{ "BossKey_\0IsGetBossKey", 22 };
// What starts the name of a boss key named for its dungeon, as the part reads it.
constexpr std::string_view BossKeyPrefix = NamedBossKeyStrings.substr(0, NamedBossKeyStrings.find('\0'));

// For a seed with a small key named for its dungeon, the branch for a name the part before NamedSmallKey does not take
// goes to NamedSmallKey instead of out: NamedDungeonItem's after the compass, or NamedBossKey's after the boss key in a
// seed that names a boss key too.
constexpr uint32_t BossKeyMiss = 0x3C4660C;
constexpr std::array CompassMissToNamedSmallKey{
    0xB4000980u, // cbz  x0, 0x3C46660        NamedSmallKey, in place of cbz x0, out
};
constexpr std::array BossKeyMissToNamedSmallKey{
    0xB40002A0u, // cbz  x0, 0x3C46660        NamedSmallKey, in place of cbz x0, out
};

// For an item named SmallKey_ and a place of DungeonInfo, as SmallKey_ForestTemple, does what the game's key counter
// does for a key found (0x3283160): adds 1 to the place's SmallKeyNum and SmallKeyTotalNum, by their hashes as the
// game's flow action that adds to a value by its name does (0xFC42D0), and sets its IsGetSmallKeyOnce. Unlike the pouch
// add's key credit (0x33AC500) it sets no UI_RequestSmallKeyCountUpDemo, so the key panel, which shows the count of the
// place Link stands in, stays hidden. Any other item it leaves. It runs as part of NamedDungeonItem, calls its
// after_prefix and flat_hash, and goes back to its out.
constexpr std::array NamedSmallKeyInstructions{
    0xAA1303E0u, // mov  x0, x19                the item's name
    0x10000381u, // adr  x1, s_small_key
    0x97FFFFBEu, // bl   0x3C46560              after_prefix
    0xB4FFF740u, // cbz  x0, 0x3C46554          out
    0xAA0003F4u, // mov  x20, x0                the place
    0x50000341u, // adr  x1, s_num
    0x97FFFFC1u, // bl   0x3C4657C              flat_hash
    0x2A0003E2u, // mov  w2, w0
    0x52800021u, // mov  w1, #0x1
    0x9400000Bu, // bl   add_int
    0x50000301u, // adr  x1, s_total
    0x97FFFFBCu, // bl   0x3C4657C              flat_hash
    0x2A0003E2u, // mov  w2, w0
    0x52800021u, // mov  w1, #0x1
    0x94000006u, // bl   add_int
    0x700002E1u, // adr  x1, s_once
    0x97FFFFB7u, // bl   0x3C4657C              flat_hash
    0x2A0003E2u, // mov  w2, w0
    0x94000006u, // bl   set_bool_true
    0x17FFFFAAu, // b    0x3C46554              out
    0x900081C8u, // add_int: adrp x8, 0x4C7E000           adds w1 to the Int whose hash is w2
    0xF940C108u, // ldr  x8, [x8, #0x180]
    0xF9400100u, // ldr  x0, [x8]               the GameData manager
    0x174DF705u, // b    0xFC42D0               add int, by its hash
    0x900081C8u, // set_bool_true: adrp x8, 0x4C7E000     sets the Bool whose hash is w2
    0xF940C108u, // ldr  x8, [x8, #0x180]
    0xF9400100u, // ldr  x0, [x8]               the GameData manager
    0x52800021u, // mov  w1, #0x1
    0x1728F114u, // b    0x682B20               set bool, by its hash
};

// The small key part's strings, right after its code: s_small_key, s_num, s_total and s_once, each with its NUL.
constexpr std::string_view NamedSmallKeyStrings{ "SmallKey_\0SmallKeyNum\0SmallKeyTotalNum\0IsGetSmallKeyOnce", 57 };
// What starts the name of a small key named for its dungeon, as the part reads it.
constexpr std::string_view SmallKeyPrefix = NamedSmallKeyStrings.substr(0, NamedSmallKeyStrings.find('\0'));

// For a seed whose small keys each fit every lock, every small key counts in one shared count, and every lock reads and
// spends it: DungeonInfo.FinalBattleField's SmallKeyNum and SmallKeyTotalNum, a saved place of Ganon's last
// battlefield that no lock or key of the game counts. Six words of the game go to SharedSmallKeys. The pouch add's
// credit of a small key to the dungeon Link stands in (0x33AC500), and the large chest's key node's search for that
// dungeon, which both credit nothing outside every dungeon, go to its key found. The key counter (0x3283160), which
// adds a found key to a dungeon and takes a spent one, and the getters of a dungeon's count and total, which a lock and
// the map page read, go to the shared count. The counter and the getters are reached only by calls, never through a
// pointer in the program's data.
constexpr uint32_t PouchAddKeyCredit = 0x1110758;
constexpr std::array CallKeyFound{
    0x94ACD7C2u, // bl   0x3C46660            key_found, in place of bl 0x33AC500
};
constexpr uint32_t LargeChestKeyNode = 0x28CB3B0;
constexpr std::array LargeChestKeyFound{
    0x944DECACu, // bl   0x3C46660            key_found, in place of bl 0xB2AF20
    0x14000005u, // b    0x28CB3C8            the node's end, in place of cbz x0, 0x28CB3C8
};
constexpr uint32_t KeyCounter = 0x3283160;
constexpr std::array JumpToSharedCounter{
    0x14270D54u, // b    0x3C466B0            counter, in place of ldr x8, [x0, #0x268]
};
constexpr uint32_t KeyCountGetter = 0xB2B260;
constexpr std::array JumpToSharedCount{
    0x14C46D20u, // b    0x3C466E0            count, in place of ldr x8, [x0, #0x268]
};
constexpr uint32_t KeyTotalGetter = 0x3282D00;
constexpr std::array JumpToSharedTotal{
    0x14270E7Au, // b    0x3C466E8            total, in place of ldr x8, [x0, #0x268]
};

// The shared count. A key found adds 1 to the count and its total, sets IsGetSmallKeyOnce of every place with locks,
// the mark the map page asks before it shows a dungeon's keys, and sets UI_RequestSmallKeyCountUpDemo, as the game's
// own credit does. The counter sends a key added to key_found, and takes a key spent from the count while it holds
// one, as the game's counter does for a dungeon. It keeps x19 and x20, the only callee-saved registers it uses.
constexpr std::array SharedSmallKeysInstructions{
    0xA9BE7BFDu, // key_found: stp x29, x30, [sp, #-0x20]!
    0xA90153F3u, // stp  x19, x20, [sp, #0x10]
    0x52800021u, // mov  w1, #0x1
    0x180006A2u, // ldr  w2, count_hash
    0x94000030u, // bl   add_int
    0x52800021u, // mov  w1, #0x1
    0x18000662u, // ldr  w2, total_hash
    0x9400002Du, // bl   add_int
    0x10000653u, // adr  x19, once_hashes
    0x52800134u, // mov  w20, #0x9
    0xB8404662u, // once: ldr w2, [x19], #0x4
    0x94000024u, // bl   set_bool_true
    0x71000694u, // subs w20, w20, #0x1
    0x54FFFFA1u, // b.ne once
    0x5290C8E2u, // mov  w2, #0x8647
    0x72B90E22u, // movk w2, #0xC871, lsl #16   UI_RequestSmallKeyCountUpDemo
    0x9400001Fu, // bl   set_bool_true
    0xA94153F3u, // ldp  x19, x20, [sp, #0x10]
    0xA8C27BFDu, // ldp  x29, x30, [sp], #0x20
    0xD65F03C0u, // ret
    0x7100003Fu, // counter: cmp w1, #0x0      x0 a dungeon, w1 the keys added or spent
    0x54FFFD6Cu, // b.gt key_found
    0xA9BE7BFDu, // stp  x29, x30, [sp, #-0x20]!
    0xB90013E1u, // str  w1, [sp, #0x10]
    0x94000008u, // bl   count
    0xB94013E1u, // ldr  w1, [sp, #0x10]
    0x2B01001Fu, // cmn  w0, w1
    0x54000064u, // b.mi kept                 a count that would fall below 0 stays
    0x18000382u, // ldr  w2, count_hash
    0x94000017u, // bl   add_int
    0xA8C27BFDu, // kept: ldp x29, x30, [sp], #0x20
    0xD65F03C0u, // ret
    0x18000302u, // count: ldr w2, count_hash
    0x14000002u, // b    get_int
    0x180002E2u, // total: ldr w2, total_hash
    0xA9BE7BFDu, // get_int: stp x29, x30, [sp, #-0x20]!   w0 = the Int whose hash is w2, or 0 when it cannot be read
    0xB90013FFu, // str  wzr, [sp, #0x10]
    0x900081C8u, // adrp x8, 0x4C7E000
    0xF940C108u, // ldr  x8, [x8, #0x180]
    0xF9400100u, // ldr  x0, [x8]               the GameData manager
    0x910043E1u, // add  x1, sp, #0x10
    0x972FC25Bu, // bl   0x837070               get int, by its hash; true when it reads
    0xB94013E8u, // ldr  w8, [sp, #0x10]
    0x7200001Fu, // tst  w0, #0x1
    0x1A9F1100u, // csel w0, w8, wzr, ne
    0xA8C27BFDu, // ldp  x29, x30, [sp], #0x20
    0xD65F03C0u, // ret
    0x900081C8u, // set_bool_true: adrp x8, 0x4C7E000     sets the Bool whose hash is w2
    0xF940C108u, // ldr  x8, [x8, #0x180]
    0xF9400100u, // ldr  x0, [x8]               the GameData manager
    0x52800021u, // mov  w1, #0x1
    0x1728F0FDu, // b    0x682B20               set bool, by its hash
    0x900081C8u, // add_int: adrp x8, 0x4C7E000           adds w1 to the Int whose hash is w2
    0xF940C108u, // ldr  x8, [x8, #0x180]
    0xF9400100u, // ldr  x0, [x8]               the GameData manager
    0x174DF6E5u, // b    0xFC42D0               add int, by its hash
    0xA04BFD48u, // count_hash: DungeonInfo.FinalBattleField.SmallKeyNum
    0xA2EED388u, // total_hash: DungeonInfo.FinalBattleField.SmallKeyTotalNum
    0x1AB3A75Fu, // once_hashes: DungeonInfo.ForestTemple.IsGetSmallKeyOnce
    0x7D5F5E11u, // DungeonInfo.FireTemple.IsGetSmallKeyOnce
    0x3A83324Eu, // DungeonInfo.WaterTemple.IsGetSmallKeyOnce
    0xA0C80BB5u, // DungeonInfo.ShadowTemple.IsGetSmallKeyOnce
    0xC80561F5u, // DungeonInfo.SpiritTemple.IsGetSmallKeyOnce
    0x9E76CB62u, // DungeonInfo.BottomOfTheWell.IsGetSmallKeyOnce
    0xBDACBE20u, // DungeonInfo.GerudoTrainingGround.IsGetSmallKeyOnce
    0x6DECC59Fu, // DungeonInfo.InsideGanonCastle.IsGetSmallKeyOnce
    0x1237B28Eu, // DungeonInfo.GerudoFortress.IsGetSmallKeyOnce
};

// The skip controller of an event's runner, in its state for a scene that allows Skip now, tests a flag here to choose
// between the prompt of a flowchart's skip window and that of a timeline or movie. The branch in its place goes to the
// code the Plus button's confirm runs, which sets the state of a confirmed skip and clears the prompt's flags, so the
// runner skips the scene as it does for a player. Every gate before this state stays, so a scene whose SkipSetting
// disables skip, or a flowchart scene outside its skip window, never reaches it.
constexpr uint32_t SkipPromptChoice = 0x572944;
constexpr std::array ConfirmSkip{
    0x1400002Eu, // b    0x5729FC             the confirm, in place of tbnz w8, #0, 0x5729B8 (0x370003A8)
};

// The routines lie in four pieces of the zero space after the program's code, around places they leave alone. In the
// order of the checks below, the pieces run from Lichii's second solver steps routine to its sound gate, from its FPS
// Unlock movie routine to the code tomvita's cheats write after the game loads, from that code to Lichii's text speed
// routine, and from the text speed routine to Lichii's Epona jump routine (src/core/file_sys/patch_manager.cpp and
// docs/nx2/ocarina-dynamic-fps.md, for the cheats, at nx2 b1510716d3).
constexpr uint32_t NamedDungeonItem = 0x3C46500;
constexpr uint32_t NamedBossKey = 0x3C46600;
constexpr uint32_t NamedSmallKey = 0x3C46660;
// A seed whose small keys fit any lock names none for its dungeon, so the shared count takes NamedSmallKey's place.
constexpr uint32_t SharedSmallKeys = 0x3C46660;
constexpr uint32_t KeepDeeper = 0x3C46C00;
constexpr uint32_t AwardDungeonItem = 0x3C46DB0;
constexpr uint32_t KeepHigher = 0x3C46F14;
static_assert(0x3C464FC <= NamedDungeonItem &&
              NamedDungeonItem + 4 * NamedDungeonItemInstructions.size() + NamedDungeonItemStrings.size() <= NamedBossKey &&
              NamedBossKey + 4 * NamedBossKeyInstructions.size() + NamedBossKeyStrings.size() <= NamedSmallKey &&
              NamedSmallKey + 4 * NamedSmallKeyInstructions.size() + NamedSmallKeyStrings.size() <= 0x3C46800 &&
              NamedSmallKey <= SharedSmallKeys && SharedSmallKeys + 4 * SharedSmallKeysInstructions.size() <= 0x3C46800);
static_assert(0x3C46BFC <= KeepDeeper && KeepDeeper + 4 * KeepDeeperInstructions.size() <= 0x3C46CC0);
static_assert(0x3C46DB0 <= AwardDungeonItem && AwardDungeonItem + 4 * AwardDungeonItemInstructions.size() <= 0x3C46F00);
static_assert(0x3C46F14 <= KeepHigher && KeepHigher + 4 * KeepHigherInstructions.size() <= 0x3C46FB4);

// The emulator patches the program as its 0x100-byte NSO header followed by its memory, so an IPS offset is an address
// plus 0x100. These offsets pass 0xFFFFFF, the most plain IPS holds, so the file is IPS32.
constexpr uint32_t NsoHeaderSize = 0x100;

constexpr std::array Records{
    Code{ LiftLevelWrite, CallKeepHigher },
    Code{ KeepHigher, KeepHigherInstructions },
    Code{ DiveDepthWrite, CallKeepDeeper },
    Code{ KeepDeeper, KeepDeeperInstructions },
    Code{ NotPushToPouchCase, JumpToAwardDungeonItem },
    Code{ AwardDungeonItem, AwardDungeonItemInstructions },
};

} // namespace

std::string ProgramPatch(bool cutscenesSkipped, const std::vector<std::string>& dungeonItemCopies,
                         bool smallKeysFitAnyLock) {
    std::vector<Code> records(Records.begin(), Records.end());
    if (cutscenesSkipped) {
        records.push_back({ SkipPromptChoice, ConfirmSkip });
    }
    if (!dungeonItemCopies.empty()) {
        records.push_back({ NoneOfTheThree, BranchToNamedDungeonItem });
        records.push_back({ NamedDungeonItem, NamedDungeonItemInstructions });
    }
    const auto named = [&](std::string_view prefix) {
        return std::ranges::any_of(dungeonItemCopies,
                                   [&](const std::string& copy) { return copy.starts_with(prefix); });
    };
    const bool bossKeysNamed = named(BossKeyPrefix);
    const bool smallKeysNamed = named(SmallKeyPrefix);
    if (bossKeysNamed) {
        records.push_back({ CompassMiss, BranchToNamedBossKey });
        records.push_back({ NamedBossKey, NamedBossKeyInstructions });
    }
    if (smallKeysNamed) {
        records.push_back(bossKeysNamed ? Code{ BossKeyMiss, BossKeyMissToNamedSmallKey }
                                        : Code{ CompassMiss, CompassMissToNamedSmallKey });
        records.push_back({ NamedSmallKey, NamedSmallKeyInstructions });
    }
    if (smallKeysFitAnyLock) {
        records.push_back({ PouchAddKeyCredit, CallKeyFound });
        records.push_back({ LargeChestKeyNode, LargeChestKeyFound });
        records.push_back({ KeyCounter, JumpToSharedCounter });
        records.push_back({ KeyCountGetter, JumpToSharedCount });
        records.push_back({ KeyTotalGetter, JumpToSharedTotal });
        records.push_back({ SharedSmallKeys, SharedSmallKeysInstructions });
    }
    std::string ips = "IPS32";
    const auto write = [&](uint32_t address, std::string_view data) {
        const uint32_t offset = address + NsoHeaderSize;
        const uint16_t size = uint16_t(data.size());
        const size_t record = ips.size();
        ips.resize(record + sizeof(offset) + sizeof(size));
        WriteAt(ips, record, ToByteOrder(offset, std::endian::big));
        WriteAt(ips, record + sizeof(offset), ToByteOrder(size, std::endian::big));
        ips.append(data);
    };
    for (const Code& code : records) {
        write(code.address,
              { reinterpret_cast<const char*>(code.instructions.data()), code.instructions.size_bytes() });
    }
    if (!dungeonItemCopies.empty()) {
        write(NamedDungeonItem + 4 * NamedDungeonItemInstructions.size(), NamedDungeonItemStrings);
    }
    if (bossKeysNamed) {
        write(NamedBossKey + 4 * NamedBossKeyInstructions.size(), NamedBossKeyStrings);
    }
    if (smallKeysNamed) {
        write(NamedSmallKey + 4 * NamedSmallKeyInstructions.size(), NamedSmallKeyStrings);
    }
    return ips + "EEOF";
}
