#include "program_patch.h"

#include "bytes.h"

#include <bit>
#include <cstdint>

namespace {

// The skip controller of an event's runner, in its state for a scene that allows Skip now, tests a flag here to choose
// between the prompt of a flowchart's skip window and that of a timeline or movie. The branch in its place goes to the
// code the Plus button's confirm runs, which sets the state of a confirmed skip and clears the prompt's flags, so the
// runner skips the scene as it does for a player. Every gate before this state stays, so a scene whose SkipSetting
// disables skip, or a flowchart scene outside its skip window, never reaches it.
constexpr uint32_t SkipPromptChoice = 0x572944;
constexpr uint32_t ConfirmSkip = 0x1400002E; // b 0x5729FC, the confirm, in place of tbnz w8, #0, 0x5729B8 (0x370003A8)

// The emulator patches the program as its 0x100-byte NSO header followed by its memory, so an IPS offset is an address
// plus 0x100.
constexpr uint32_t NsoHeaderSize = 0x100;

} // namespace

std::string ProgramPatch(bool cutscenesSkipped) {
    if (!cutscenesSkipped) {
        return "IPS32EEOF";
    }
    std::string record(sizeof(uint32_t) + sizeof(uint16_t) + sizeof(ConfirmSkip), '\0');
    WriteAt(record, 0, ToByteOrder(SkipPromptChoice + NsoHeaderSize, std::endian::big));
    WriteAt(record, sizeof(uint32_t), ToByteOrder(uint16_t(sizeof(ConfirmSkip)), std::endian::big));
    WriteAt(record, sizeof(uint32_t) + sizeof(uint16_t), ToByteOrder(ConfirmSkip, std::endian::little));
    return "IPS32" + record + "EEOF";
}
