#include "program_patch.h"

#include "bytes.h"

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

// The routines lie in three pieces of the zero space after the program's code, around places they leave alone: from
// Lichii's second solver steps routine to its sound gate, from its FPS Unlock movie routine to the code tomvita's cheats
// write after the game loads, and from its text speed routine to its Epona jump routine
// (src/core/file_sys/patch_manager.cpp and docs/nx2/ocarina-dynamic-fps.md, for the cheats, at nx2 b1510716d3).
constexpr uint32_t SharedSmallKeys = 0x3C46660;
constexpr uint32_t KeepDeeper = 0x3C46C00;
constexpr uint32_t KeepHigher = 0x3C46F14;
static_assert(0x3C464FC <= SharedSmallKeys && SharedSmallKeys + 4 * SharedSmallKeysInstructions.size() <= 0x3C46800);
static_assert(0x3C46BFC <= KeepDeeper && KeepDeeper + 4 * KeepDeeperInstructions.size() <= 0x3C46CC0);
static_assert(0x3C46F14 <= KeepHigher && KeepHigher + 4 * KeepHigherInstructions.size() <= 0x3C46FB4);

// The emulator patches the program as its 0x100-byte NSO header followed by its memory, so an IPS offset is an address
// plus 0x100. These offsets pass 0xFFFFFF, the most plain IPS holds, so the file is IPS32.
constexpr uint32_t NsoHeaderSize = 0x100;

constexpr std::array Records{
    Code{ LiftLevelWrite, CallKeepHigher },
    Code{ KeepHigher, KeepHigherInstructions },
    Code{ DiveDepthWrite, CallKeepDeeper },
    Code{ KeepDeeper, KeepDeeperInstructions },
};

} // namespace

std::string ProgramPatch(bool cutscenesSkipped, bool smallKeysFitAnyLock) {
    std::vector<Code> records(Records.begin(), Records.end());
    if (cutscenesSkipped) {
        records.push_back({ SkipPromptChoice, ConfirmSkip });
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
    for (const Code& code : records) {
        const uint32_t offset = code.address + NsoHeaderSize;
        const auto size = uint16_t(code.instructions.size_bytes());
        const size_t record = ips.size();
        ips.resize(record + sizeof(offset) + sizeof(size));
        WriteAt(ips, record, ToByteOrder(offset, std::endian::big));
        WriteAt(ips, record + sizeof(offset), ToByteOrder(size, std::endian::big));
        ips.append(reinterpret_cast<const char*>(code.instructions.data()), code.instructions.size_bytes());
    }
    return ips + "EEOF";
}
