"""The effect link writer, SetEffectColors, on the game's own effect link file, through kaepora-effect-colors.

Usage: python3 -I -B tests/effect_colors_test.py unchanged|spin-colors|refused|size-table <kaepora-effect-colors> \
           <game.nup>
       python3 -I -B tests/effect_colors_test.py tested-mod <kaepora-effect-colors> <game.nup> \
           <tested mod's romfs folder>
       python3 -I -B tests/effect_colors_test.py seed-colors|no-effect-colors|swirl-colors|navi-lights \
           <kaepora-put-colors> <game.nup> <kaepora-make-seed>

The file is read back by a reader written apart from the patcher's, after the public reproduction of the xlink2 library
at resource version 36 (github.com/shadowninja108/WoomLink). The spin's swirls are read in the effect bundle's shader
binary through its program table, where the patcher looks for them by their content.
"""

import csv
import math
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib
from compression import zstd

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import patch_test  # noqa: E402

EFFECT_LINK = "ELink2/elink2.Product.110.belnk.zs"
EFFECT_TABLE = pathlib.Path(__file__).resolve().parent.parent / "remake" / "effect_colors.tsv"
LINEAR_STEP = 1 / 4096
EFFECT_BUNDLE = "Effect/static.Nin_Ounce_NVN2.vsetb.byml.zs"
# The swirl's color: three channels piecewise linear in its position, compiled into the pixel shader of each of its
# passes as 26 immediates of MOV (form 0x802) and FFMA (form 0x423) instructions in the 31 from the MOV of 1.0392. Each
# value below is one channel's key or slope; the two others place the position in the middle segment. Read with
# nvdisasm in the programs of the spin's two passes, 551 and 552, and the improved spin's, 555 and 556.
SWIRL_GRADIENT = {0x3E78F8FC: 0, 0x3EE6E6E7: 0, 0x3E189898: 0, 0x3F850503: 0, 0x3E9A9A9B: 0,
                  0x40A00000: 1, 0x40323232: 1, 0x3F038384: 1, 0x3F139394: 1, 0x41314142: 1, 0x40115151: 1,
                  0x3E08B447: 1, 0x3EE2CD05: 1,
                  0x3F79F9FA: 2, 0x40400000: 2, 0x3F800000: 2, 0x4121E1E2: 2, 0x40000000: 2}
SWIRL_POSITION = {0x4041F07D, 0xBF1B26CB}
SWIRL_PROGRAMS = {"SpinAttack.Level1Secondary": (551, 552), "SpinAttack.Level2Secondary": (555, 556)}
SWIRL_END = (38 / 255, 147 / 255, 1)
# The game's in-line color of the light of each of Navi's lock-on sets.
NAVI_LIGHT = (1.0, 0.6, 0.45)
NAVI_LIGHTS = {"Navi.NPCPrimary": ("Npc_Navi_LockOn_Gimmick_00",),
               "Navi.EnemyPrimary": ("Npc_Navi_LockOn_Enemy_00", "Npc_Navi_LockOn_Enemy_01")}
GREEN = (0.0, 2.0, 0.0)
# Three values the game's direct value table lacks, each exact as a float.
ABSENT = (0.4375, 0.8125, 1.875)
SPIN_AND_CHARGE = re.compile(r"Ply_(Attack_Rotation|ChargeLv[23]_(Omen|Start|Loop))_\d\d")
# Beside the spin's and the charge's sets, the spin's light and its push on the ground's mist and the water.
TESTED_MOD_SETS = re.compile(r"Ply_(ChargeLv[23]_(Loop|Omen|Start)|Attack_Rotation(_Light)?)_0\d"
                             r"|Env_(2dVolumeInteraction|WaterSurfaceInteraction)_RotationCut_00")


class EffectLink:
    """An XLNK file of version 0x24: its users by the CRC-32 of their names, their calls, and each asset call's
    parameters by name."""

    def __init__(self, data):
        assert data[:4] == b"XLNK" and struct.unpack_from("<I", data, 8)[0] == 0x24, data[:12]
        self.data = data
        self.size, = struct.unpack_from("<I", data, 0x04)
        self.param_count, self.record_count = struct.unpack_from("<II", data, 0x0C)
        self.records_end, local_names_at = struct.unpack_from("<QQ", data, 0x18)
        # After the local property and enum names come the direct values (4 bytes each), the random ranges (8), the
        # curves (0x18) and their points (8), and then the users.
        local_names, local_enums, self.direct_count, randoms, curves, points = struct.unpack_from("<6I", data, 0x28)
        self.directs_at = local_names_at + 8 * (local_names + local_enums)
        self.randoms_at = self.directs_at + 4 * self.direct_count
        self.tables_end = self.randoms_at + 8 * randoms + 0x18 * curves + 8 * points
        self.users_at, user_count = struct.unpack_from("<QI", data, 0x40)
        self.conditions_at, self.names_at = struct.unpack_from("<QQ", data, 0x50)
        hashes = struct.unpack_from(f"<{user_count}I", data, 0x60)
        offsets_at = (0x60 + 4 * user_count + 7) // 8 * 8
        self.users = dict(zip(hashes, struct.unpack_from(f"<{user_count}Q", data, offsets_at)))
        # The parameter definitions: their size, the user, asset, user asset and trigger parameter counts, then 0x18
        # bytes each.
        defines_at = offsets_at + 8 * user_count
        size, self.user_params, assets, _, triggers = struct.unpack_from("<5I", data, defines_at)
        pool = defines_at + 0x18 + 0x18 * (self.user_params + assets + triggers)
        self.asset_params = [self.string(pool + struct.unpack_from("<Q", data, at)[0])
                             for at in range(defines_at + 0x18 + 0x18 * self.user_params,
                                             defines_at + 0x18 + 0x18 * (self.user_params + assets), 0x18)]
        self.records_at = (defines_at + size + 7) // 8 * 8

    def string(self, at):
        return self.data[at:self.data.index(b"\0", at)].decode()

    def calls(self, user):
        """The user's calls in order, each as its offset and, for an asset call, its parameters. A user's header holds
        its local property count at 4 and its call count at 8, then, from 0x38 on, a name offset for each local
        property, a value for each user parameter, a u16 for each call, and from the next multiple of 4 the calls,
        0x30 bytes each: flags at 0x0A, whose bit 0 marks a container, and the parameters' offset at 0x20."""
        at = self.users[user]
        local, = struct.unpack_from("<H", self.data, at + 4)
        count, = struct.unpack_from("<I", self.data, at + 8)
        first = (at + 0x38 + 8 * local + 4 * self.user_params + 2 * count + 3) // 4 * 4
        calls = []
        for call in range(first, first + 0x30 * count, 0x30):
            flags, = struct.unpack_from("<H", self.data, call + 0x0A)
            offset, = struct.unpack_from("<Q", self.data, call + 0x20)
            calls.append((call, None if flags & 1 else self.parameters(offset)))
        return calls

    def parameters(self, offset):
        """A record of the asset parameter table: a 64-bit mask of the parameters it sets, then a 32-bit value for each,
        its kind in the top byte. A direct value (kind 0) reads as its 32 bits in the direct value table, a string
        (kind 1) as itself in the name table, and any other kind as its kind and index."""
        at = self.records_at + offset
        mask, = struct.unpack_from("<Q", self.data, at)
        values = {}
        for k, bit in enumerate(b for b in range(64) if mask >> b & 1):
            raw, = struct.unpack_from("<I", self.data, at + 8 + 4 * k)
            kind, value = raw >> 24, raw & 0xFFFFFF
            values[self.asset_params[bit]] = (struct.unpack_from("<I", self.data, self.directs_at + 4 * value)[0]
                                              if kind == 0 else self.string(self.names_at + value) if kind == 1
                                              else (kind, value))
        return values

    def user_bytes(self, user):
        """The user's bytes, up to the next user or the conditions, with its asset calls' parameter offsets zeroed."""
        start = self.users[user]
        end = min([at for at in self.users.values() if at > start] + [self.conditions_at])
        data = bytearray(self.data[start:end])
        for call, parameters in self.calls(user):
            if parameters is not None:
                data[call - start + 0x20:call - start + 0x28] = bytes(8)
        return bytes(data)

    def record_of(self, call):
        return struct.unpack_from("<Q", self.data, call + 0x20)[0]

    def direct_values(self):
        return struct.unpack_from(f"<{self.direct_count}I", self.data, self.directs_at)

    def records(self):
        """How many records the asset parameter table holds, one after another to where the header says it ends, and
        how many values they hold, one per bit of their masks."""
        at, records, values = self.records_at, 0, 0
        while at < self.records_end:
            mask, = struct.unpack_from("<Q", self.data, at)
            at, records, values = at + 8 + 4 * mask.bit_count(), records + 1, values + mask.bit_count()
        assert at == self.records_end, (at, self.records_end)
        return records, values


def user_hash(name):
    return zlib.crc32(name.encode())


def float_bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


def as_float(value):
    return struct.unpack("<f", struct.pack("<f", value))[0]


def linear(channel):
    value = channel / 255
    return value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4


def expected_tints(colors):
    """The Red, Green and Blue each call of remake/effect_colors.tsv takes for these colors, by its user's hash and its
    effect set: the color in linear light divided by the set's own, in steps of 1/4096."""
    tints = {}
    with open(EFFECT_TABLE, newline="") as table:
        for row in csv.DictReader(table, delimiter="\t"):
            if row["entry"] not in colors:
                continue
            chosen = [linear(channel) for channel in colors[row["entry"]]]
            own = [as_float(float(row[channel])) for channel in ("red", "green", "blue")]
            values = [math.floor(c / o / LINEAR_STEP + 0.5) * LINEAR_STEP for c, o in zip(chosen, own)]
            tints[user_hash(row["user"]), row["effect_set"]] = dict(zip(("Red", "Green", "Blue"),
                                                                         map(float_bits, values)))
    return tints


class EffectBundle:
    """The Vfx3 resource of an effect bundle, after its BFFH header, as far as a light's color: an effect set's record
    is the one place that points at its name in the resource's string pool, the pool's offset 0x14 bytes before the name
    of its section, StringPool. A set's emitters are an array at 8 of its record, an emitter's property descriptors an
    array at 8 and its renderers an array at 0x48, each array a u64 position and a u32 count. A renderer's name's
    position is at 0x20. A descriptor of a color held in line is 16 bytes, the four floats right after it, table 0x0C0D
    and type 9. Positions count from the header."""

    def __init__(self, data):
        self.data = data
        self.base = data.index(b"BFFH")
        pool_name = data.index(b"StringPool", self.base)
        self.pool, = struct.unpack_from("<I", data, pool_name - 0x14)

    def u64(self, at):
        return struct.unpack_from("<Q", self.data, self.base + at)[0]

    def array(self, at):
        start, count = struct.unpack_from("<QI", self.data, self.base + at)
        return [self.u64(start + 8 * k) for k in range(count)]

    def text(self, at):
        start = self.base + at
        return self.data[start:self.data.index(b"\0", start)].decode()

    def light(self, effect_set):
        """The position in the data of the in-line color of the set's light, and that color."""
        name = self.data.index(b"\0" + effect_set.encode() + b"\0", self.base + self.pool) + 1 - self.base
        pointer = struct.pack("<Q", name)
        records = []
        at = self.data.find(pointer)
        while at >= 0:
            records.append(at - self.base)
            at = self.data.find(pointer, at + 1)
        assert len(records) == 1, (effect_set, records)
        lights = []
        for emitter in self.array(records[0] + 8):
            if [self.text(self.u64(r + 0x20)) for r in self.array(emitter + 0x48)] != ["LightRenderer"]:
                continue
            for descriptor in self.array(emitter + 8):
                kind, table = struct.unpack_from("<II", self.data, self.base + descriptor + 8)
                if table == 0x0C0D and kind & 0xFF == 9:
                    at = self.base + descriptor + 16
                    lights.append((at, struct.unpack_from("<3f", self.data, at)))
        assert len(lights) == 1, (effect_set, lights)
        return lights[0]


def luminance(rgb):
    return 0.2126 * rgb[0] + 0.7152 * rgb[1] + 0.0722 * rgb[2]


def game_link(game):
    return zstd.decompress(game.read(EFFECT_LINK), zstd_dict=game.zs_dictionary)


def pixel_shader(bundle, program):
    """The code of a graphics program's pixel shader, as its offset in the bundle and its size. The bundle's first
    shader binary holds the offset of its program table at 0x80, from the binary's start as every offset in it. A
    program's entry in the table is 0x40 bytes with its record at 0x10, which holds a stage's record for each of six
    stages from 8, the pixel stage's fifth. A stage's record holds its code at 0x10 and its size at 0x18."""
    binary = bundle.index(b"BNSH")
    table, = struct.unpack_from("<Q", bundle, binary + 0x80)
    record, = struct.unpack_from("<Q", bundle, binary + table + 0x40 * program + 0x10)
    stage, = struct.unpack_from("<Q", bundle, binary + record + 8 + 8 * 4)
    code, = struct.unpack_from("<Q", bundle, binary + stage + 0x10)
    size, = struct.unpack_from("<I", bundle, binary + stage + 0x18)
    return binary + code, size


def swirl_immediates(bundle, program):
    start, size = pixel_shader(bundle, program)
    words = [(at, struct.unpack_from("<Q", bundle, at)[0]) for at in range(start, start + size, 16)]
    first = next(n for n, (_, word) in enumerate(words) if word & 0xFFF == 0x802 and word >> 32 == 0x3F850503)
    found = [(at + 4, word >> 32) for at, word in words[first:first + 31]
             if word & 0xFFF in (0x802, 0x423) and (word >> 32 in SWIRL_GRADIENT or word >> 32 in SWIRL_POSITION)]
    assert len(found) == 26, (program, found)
    return [(at, SWIRL_GRADIENT[value]) for at, value in found if value in SWIRL_GRADIENT]


def swirl_end(rgb):
    most = max(rgb)
    full = [(channel * 255 + most // 2) // most for channel in rgb] if most else [255, 255, 255]
    return [math.floor(linear(channel) / LINEAR_STEP + 0.5) * LINEAR_STEP for channel in full]


def own_colors():
    """Each call's own color in remake/effect_colors.tsv, as the floats the patcher reads, by entry and effect set."""
    with open(EFFECT_TABLE, newline="") as table:
        return {(row["entry"], row["effect_set"]): tuple(as_float(float(row[c])) for c in ("red", "green", "blue"))
                for row in csv.DictReader(table, delimiter="\t")}


def navi_light(own):
    """The in-line color Navi's light at a target is written with: the lock-on glow's own color at the game light's
    luminance, in steps of 1/4096."""
    held = luminance(tuple(map(as_float, NAVI_LIGHT)))
    return [math.floor(channel * held / LINEAR_STEP + 0.5) * LINEAR_STEP for channel in own]


def assert_effect_bundle(game, frame, colors):
    """The effect bundle written for these colors is the game's with each colored spin's swirl scaled to end at its
    color and the light of each of Navi's lock-on sets whose target entry is colored at the color navi_light gives,
    and nothing else changed."""
    stored = game.read(EFFECT_BUNDLE)
    patch_test.assert_same_frame_header(frame, stored)
    bundle = zstd.decompress(stored, zstd_dict=game.zs_dictionary)
    expected = bytearray(bundle)
    for entry, programs in SWIRL_PROGRAMS.items():
        if entry in colors:
            end = swirl_end(colors[entry])
            for at, channel in (immediate for program in programs for immediate in swirl_immediates(bundle, program)):
                value, = struct.unpack_from("<f", bundle, at)
                struct.pack_into("<f", expected, at, value * (end[channel] / SWIRL_END[channel]))
    lights, owns = EffectBundle(bundle), own_colors()
    for entry, sets in NAVI_LIGHTS.items():
        for effect_set in sets:
            at, held = lights.light(effect_set)
            assert held == tuple(map(as_float, NAVI_LIGHT)), (effect_set, held)
            if entry in colors:
                struct.pack_into("<3f", expected, at, *navi_light(owns[entry, effect_set]))
    assert zstd.decompress(frame, zstd_dict=game.zs_dictionary) == expected, "the effect bundle is not as expected"


def write(program, game, colors):
    """The effect link file and the size table kaepora-effect-colors writes for these (user, effect set, color)."""
    with tempfile.TemporaryDirectory() as tmp:
        link, table = pathlib.Path(tmp, "link"), pathlib.Path(tmp, "table")
        args = [str(arg) for user, effect_set, color in colors for arg in (user, effect_set, *color)]
        result = subprocess.run([program, game.nup, link, table, *args], capture_output=True, text=True)
        assert result.returncode == 0, result.stderr
        return link.read_bytes(), table.read_bytes()


def effect_sets(link, user, pattern):
    """Every effect set whose name matches the pattern that a call of the user plays, and how many calls play them."""
    played = [p.get("RuntimeAssetName", "") for _, p in link.calls(user_hash(user)) if p is not None]
    matching = [name for name in played if pattern.fullmatch(name)]
    return sorted(set(matching)), len(matching)


def assert_header_agrees(link):
    """The header's file size, its counts of records and values, and its count of direct values, by which the tables
    after them end where the users start, agree with what the file holds."""
    assert link.size == len(link.data), (link.size, len(link.data))
    assert (link.record_count, link.param_count) == link.records(), (link.record_count, link.param_count)
    assert link.tables_end == link.users_at, (link.tables_end, link.users_at)


def unchanged(program, game):
    link, _ = write(program, game, [])
    assert link == game_link(game)


def spin_colors(program, game):
    """The child's spin and charge sets in green, whose values the game's table holds, and the adult's in a color whose
    values it lacks. Four records are shared by calls of both."""
    old = EffectLink(game_link(game))
    assert not set(map(float_bits, ABSENT)) & set(old.direct_values())
    colors, records = [], []
    for user, color, sets, calls in (("Player", GREEN, 9, 29), ("Player_Adult", ABSENT, 11, 31)):
        names, count = effect_sets(old, user, SPIN_AND_CHARGE)
        assert (len(names), count) == (sets, calls), (user, names, count)
        colors += [(user, name, color) for name in names]
        records.append({old.record_of(call) for call, p in old.calls(user_hash(user))
                        if p is not None and p.get("RuntimeAssetName") in names})
    assert len(records[0] & records[1]) == 4
    new = EffectLink(write(program, game, colors)[0])
    assert_only_asked_changed(old, new, {(user_hash(user), name): dict(zip(("Red", "Green", "Blue"),
                                                                           map(float_bits, color)))
                                         for user, name, color in colors})


def assert_only_asked_changed(old, new, asked):
    """Every call asked holds its color, and every other call, parameter and table reads back as the game's."""
    assert new.users.keys() == old.users.keys()
    for user in old.users:
        assert new.user_bytes(user) == old.user_bytes(user), user
        for (_, was), (_, now) in zip(old.calls(user), new.calls(user), strict=True):
            if was is not None and (user, was.get("RuntimeAssetName")) in asked:
                was = was | asked[user, was["RuntimeAssetName"]]
            assert now == was, (user, was, now)
    assert new.data[new.randoms_at:new.users_at] == old.data[old.randoms_at:old.users_at]
    assert new.data[new.conditions_at:] == old.data[old.conditions_at:]
    assert_header_agrees(new)


def refused(program, game):
    for user, effect_set, named in (("Player_Nobody", "Ply_Attack_Rotation_00", ["Player_Nobody"]),
                                    ("Player", "Ply_Nothing_00", ["Player", "Ply_Nothing_00"])):
        with tempfile.TemporaryDirectory() as tmp:
            result = subprocess.run([program, game.nup, pathlib.Path(tmp, "link"), pathlib.Path(tmp, "table"), user,
                                     effect_set, "0", "2", "0"], capture_output=True, text=True)
        assert result.returncode == 1 and all(name in result.stderr for name in named), (named, result.stderr)


def size_table(program, game):
    old = game_link(game)
    names, _ = effect_sets(EffectLink(old), "Player", SPIN_AND_CHARGE)
    link, table = write(program, game, [("Player", name, GREEN) for name in names])
    key = patch_test.size_key(EFFECT_LINK)
    header, entries, rest = patch_test.read_size_table(zstd.decompress(game.read(patch_test.SIZE_TABLE)))
    assert dict(entries)[key] == patch_test.load_size(len(old)) < patch_test.load_size(len(link))
    raised = [(k, patch_test.load_size(len(link)) if k == key else size) for k, size in entries]
    assert patch_test.read_size_table(table) == (header, raised, rest)


def tested_mod(program, game, romfs):
    """The mod seen in the game gave the spin's and the charge's effect sets of the child green. Its count of values
    at 0x0C holds 3 for each record it added, where the game's own files count every value their records hold."""
    romfs = pathlib.Path(romfs)
    names, _ = effect_sets(EffectLink(game_link(game)), "Player", TESTED_MOD_SETS)
    link, table = write(program, game, [("Player", name, GREEN) for name in names])
    tested = zstd.decompress((romfs / EFFECT_LINK).read_bytes(), zstd_dict=game.zs_dictionary)
    assert link[:0x0C] + link[0x10:] == tested[:0x0C] + tested[0x10:]
    assert_header_agrees(EffectLink(link))
    key = patch_test.size_key(EFFECT_LINK)
    tested_table = zstd.decompress((romfs / patch_test.SIZE_TABLE).read_bytes())
    assert dict(patch_test.read_size_table(table)[1])[key] == dict(patch_test.read_size_table(tested_table)[1])[key]


def put_colors(program, game, make_seed, colors, tmp, seed_text="COLORS"):
    """A seed made by kaepora-make-seed at the default settings, and a copy of it with the colors put in, each as its
    files by path."""
    seed, mod = pathlib.Path(tmp, "seed"), pathlib.Path(tmp, "mod")
    subprocess.run([make_seed, seed_text, game.nup, seed], check=True, capture_output=True)
    shutil.copytree(seed, mod)
    args = [arg for entry, rgb in colors.items() for arg in (entry, "%02x%02x%02x" % rgb)]
    result = subprocess.run([program, game.nup, mod, *args], capture_output=True, text=True)
    assert result.returncode == 0, result.stderr
    files = [{path.relative_to(root / "romfs").as_posix(): path.read_bytes() for path in (root / "romfs").rglob("*")
              if path.is_file()} for root in (seed, mod)]
    assert files[0], "the seed has no files"
    return files


def seed_colors(program, game, make_seed):
    """Every effect entry at a color. The mod gains the effect link file, its size table row and the effect bundle,
    which keeps its size, and nothing else changes."""
    colors = {"Trails.KokiriSword": (0x20, 0xC0, 0x40), "Trails.MasterSword": (0x40, 0x60, 0xFF),
              "Trails.BiggoronSword": (0xFF, 0xFF, 0xFF), "SpinAttack.Level1Secondary": (0xFF, 0x40, 0x00),
              "SpinAttack.Level2Secondary": (0x00, 0x80, 0xFF), "Navi.IdleSecondary": (0x00, 0x40, 0xFF),
              "Navi.NPCPrimary": (0xFF, 0xFF, 0xFF), "Navi.EnemyPrimary": (0x00, 0xFF, 0x00)}
    asked = expected_tints(colors)
    with open(EFFECT_TABLE, newline="") as table:
        assert {row["entry"] for row in csv.DictReader(table, delimiter="\t")} == colors.keys()
    with tempfile.TemporaryDirectory() as tmp:
        seed, mod = put_colors(program, game, make_seed, colors, tmp)
    assert mod.keys() - seed.keys() == {EFFECT_LINK, EFFECT_BUNDLE}
    assert [path for path in seed if mod[path] != seed[path]] == [patch_test.SIZE_TABLE]
    assert_effect_bundle(game, mod[EFFECT_BUNDLE], colors)
    link = zstd.decompress(mod[EFFECT_LINK], zstd_dict=game.zs_dictionary)
    new = EffectLink(link)
    assert_only_asked_changed(EffectLink(game_link(game)), new, asked)
    assert_header_agrees(new)
    key = patch_test.size_key(EFFECT_LINK)
    header, entries, rest = patch_test.read_size_table(zstd.decompress(seed[patch_test.SIZE_TABLE]))
    raised = [(k, patch_test.load_size(len(link)) if k == key else size) for k, size in entries]
    assert patch_test.read_size_table(zstd.decompress(mod[patch_test.SIZE_TABLE])) == (header, raised, rest)


def no_effect_colors(program, game, make_seed):
    """With a texture's entry at a color and every effect's at Vanilla, the mod has no effect link file and no effect
    bundle."""
    with tempfile.TemporaryDirectory() as tmp:
        seed, mod = put_colors(program, game, make_seed, {"Link.Hair": (0x80, 0x40, 0xC0)}, tmp)
    assert EFFECT_LINK not in mod and EFFECT_BUNDLE not in mod and mod.keys() != seed.keys()


def swirl_colors(program, game, make_seed):
    """The improved spin at a dark color, two of whose channels stay between 0 and 255 at full brightness, and the spin
    at Vanilla: the improved spin's swirl takes the color and the spin's stays the game's."""
    colors = {"SpinAttack.Level2Secondary": (0x20, 0x80, 0x40)}
    with tempfile.TemporaryDirectory() as tmp:
        seed, mod = put_colors(program, game, make_seed, colors, tmp)
    assert mod.keys() - seed.keys() == {EFFECT_LINK, EFFECT_BUNDLE}
    assert_effect_bundle(game, mod[EFFECT_BUNDLE], colors)


def call_tint(link, user, effect_set):
    """The Red, Green and Blue a call of the user that plays the effect set holds."""
    parameters = next(p for _, p in link.calls(user_hash(user)) if p and p.get("RuntimeAssetName") == effect_set)
    return [struct.unpack("<f", struct.pack("<I", parameters[channel]))[0] for channel in ("Red", "Green", "Blue")]


def navi_lights(program, game, make_seed):
    """At an Enemy at yellow, then At a Person or Thing at white, the other at Vanilla: the colored target's lock-on
    lights are written, so that with the call's tint the light draws the chosen color at the game light's luminance at
    most, and the other's keep the game's color. With both at Vanilla no light is written."""
    for colors in ({"Navi.EnemyPrimary": (0xFF, 0xFF, 0x00)}, {"Navi.NPCPrimary": (0xFF, 0xFF, 0xFF)}):
        with tempfile.TemporaryDirectory() as tmp:
            seed, mod = put_colors(program, game, make_seed, colors, tmp)
        assert mod.keys() - seed.keys() == {EFFECT_LINK, EFFECT_BUNDLE}, (colors, mod.keys() - seed.keys())
        assert_effect_bundle(game, mod[EFFECT_BUNDLE], colors)
        bundle = EffectBundle(zstd.decompress(mod[EFFECT_BUNDLE], zstd_dict=game.zs_dictionary))
        link = EffectLink(zstd.decompress(mod[EFFECT_LINK], zstd_dict=game.zs_dictionary))
        held = luminance(NAVI_LIGHT)
        for entry, sets in NAVI_LIGHTS.items():
            for effect_set in sets:
                _, light = bundle.light(effect_set)
                if entry not in colors:
                    assert light == tuple(map(as_float, NAVI_LIGHT)), (effect_set, light)
                    continue
                tint = call_tint(link, "Npc_Navi", effect_set)
                drawn = [own * channel for own, channel in zip(light, tint)]
                chosen = [linear(channel) * held for channel in colors[entry]]
                # The light and the tint are each written in steps of 1/4096, half a step off at most.
                rounding = [(own + channel) * LINEAR_STEP / 2 for own, channel in zip(light, tint)]
                assert all(abs(d - c) <= r for d, c, r in zip(drawn, chosen, rounding)), (effect_set, drawn, chosen)
                assert luminance(drawn) <= held + luminance(rounding), (effect_set, drawn)
    with tempfile.TemporaryDirectory() as tmp:
        seed, mod = put_colors(program, game, make_seed, {"Trails.KokiriSword": (0x20, 0xC0, 0x40)}, tmp)
    assert mod.keys() - seed.keys() == {EFFECT_LINK}


def main():
    test, program, nup, *rest = sys.argv[1:]
    tests = {"unchanged": unchanged, "spin-colors": spin_colors, "refused": refused, "size-table": size_table,
             "tested-mod": tested_mod, "seed-colors": seed_colors, "no-effect-colors": no_effect_colors,
             "swirl-colors": swirl_colors, "navi-lights": navi_lights}
    tests[test](program, patch_test.Game(nup), *rest)
    print(f"{test} passed")


if __name__ == "__main__":
    main()
