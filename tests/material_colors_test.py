"""The material rows of the colors list, written into a seed's mod as the window does when the seed is put in use.

Usage: python3 -I -B tests/material_colors_test.py seed-colors|navi-copy <kaepora-put-colors> <game.nup> \
           <kaepora-make-seed>

Each model is read back by a reader written apart from the patcher's.
"""

import csv
import math
import pathlib
import struct
import sys
import tempfile
from compression import zstd

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import effect_colors_test  # noqa: E402
import patch_test  # noqa: E402

MATERIAL_TABLE = pathlib.Path(__file__).resolve().parent.parent / "remake" / "material_colors.tsv"
STEP = 1 / 4096
FOUR_FLOATS = 0x0F
NAVI_PACK = "Pack/Actor/Npc_Navi.pack.zs"
NAVI_MODEL_INFO = "Component/ModelInfo/Npc_Navi.engine__component__ModelInfo.bgyml"
FAIRIES = ("Npc_Fairy", "Npc_Fairy_Saria", "Dm_Npc_Fairy")


def rows():
    with open(MATERIAL_TABLE, newline="") as table:
        return list(csv.DictReader(table, delimiter="\t"))


def model_path(model):
    return f"Model/{model}.bfres.zs"


def four_float_values(model):
    """Where each material holds the value of each of its parameters of four floats, and the value, by the material's
    name and the parameter's hash. A material reaches its shading model's table of parameters through its shader info,
    and each value lies in the material's own buffer."""
    def u16(at):
        return struct.unpack_from("<H", model, at)[0]

    def u64(at):
        return struct.unpack_from("<Q", model, at)[0]

    assert model[:4] == b"FRES"
    fmdl = u64(0x28)
    values = {}
    for i in range(u16(fmdl + 0x6C)):
        fmat = u64(fmdl + 0x38) + 0xB0 * i
        name_at = u64(fmat + 0x08)
        name = model[name_at + 2:name_at + 2 + u16(name_at)].decode()
        shading = u64(u64(fmat + 0x10))
        held = values.setdefault(name, {})
        for j in range(u16(shading + 0x4A)):
            entry = u64(shading + 0x20) + 0x18 * j
            if model[entry + 0x12] == FOUR_FLOATS:
                at = u64(fmat + 0x58) + u16(entry + 0x10)
                held.setdefault(u64(entry + 0x08), []).append((at, struct.unpack_from("<4f", model, at)))
    return values


def as_float(value):
    return struct.unpack("<f", struct.pack("<f", value))[0]


def written(color, strength):
    return [as_float(math.floor(patch_test.linear(channel) * strength / STEP + 0.5) * STEP) for channel in color]


def peak(row):
    return max(as_float(float(row[channel])) for channel in ("red", "green", "blue"))


def expected_models(colors):
    """Each written model's path in the mod, with the game's model it is made from and, by material and parameter, the
    red, green and blue it holds."""
    strongest = {}
    for row in rows():
        strongest[row["entry"]] = max(strongest.get(row["entry"], 0), peak(row))
    models = {}
    for row in rows():
        if row["entry"] not in colors:
            continue
        fmdb = row["model"].split(".")[1]
        path = model_path(f"{row['copy']}.{fmdb}" if row["copy"] else row["model"])
        models.setdefault(path, (row["model"], {}))[1][row["material"], int(row["parameter"], 16)] = \
            written(colors[row["entry"]], peak(row) / strongest[row["entry"]])
    return models


def assert_only_values_changed(game_model, model, asked):
    assert len(model) == len(game_model)
    values = four_float_values(game_model)
    assert all(parameter in values.get(material, {}) for material, parameter in asked), asked
    slots = {at: rgb + [value[3]] for (material, parameter), rgb in asked.items()
             for at, value in values[material][parameter]}
    ours = bytearray(model)
    for at, value in slots.items():
        assert list(struct.unpack_from("<4f", model, at)) == value, (at, value)
        ours[at:at + 16] = game_model[at:at + 16]
    assert bytes(ours) == game_model


def model(game, data):
    return zstd.decompress(data, zstd_dict=game.zs_dictionary)


def seed_colors(program, game, make_seed):
    """Every material entry at a color of its own. Each written model holds the values the rule gives and is otherwise
    the game's, and its size-table row is the seed's, or for a copy, its game model's."""
    colors = {"Navi.IdlePrimary": (0x20, 0x60, 0xFF), "World.RedIce": (0x30, 0xD0, 0x50),
              "Swords.MasterHilt": (0xFF, 0x80, 0x00), "Remake.BraceletGem": (0x00, 0x90, 0xFF),
              "Equipment.BoomerangGem": (0xFF, 0x00, 0xFF)}
    assert {row["entry"] for row in rows()} == colors.keys()
    with tempfile.TemporaryDirectory() as tmp:
        seed, mod = effect_colors_test.put_colors(program, game, make_seed, colors, tmp)
    models = expected_models(colors)
    assert set(models) <= mod.keys() - seed.keys(), sorted(set(models) - mod.keys())
    for path, (game_model, asked) in models.items():
        assert_only_values_changed(model(game, game.read(model_path(game_model))), model(game, mod[path]), asked)
    ours, theirs = (dict(patch_test.read_size_table(zstd.decompress(table))[1])
                    for table in (mod[patch_test.SIZE_TABLE], seed[patch_test.SIZE_TABLE]))
    for path, (game_model, _) in models.items():
        key = patch_test.size_key(path)
        assert ours[key] == theirs.get(key, theirs[patch_test.size_key(model_path(game_model))]), path


def navi_copy(program, game, make_seed):
    """Navi alone at a color. Her actor draws a copy of her model, in a project of its own, with the project's
    animations, and the Kokiri's fairies draw the game's model. Every other file is the seed's, so a material row at
    Vanilla writes no file, and every other entry of the size table and row of the actor table is the seed's too."""
    colors = {"Navi.IdlePrimary": (0x20, 0x60, 0xFF)}
    copy = next(row["copy"] for row in rows() if row["entry"] == "Navi.IdlePrimary")
    model_copy, animations = f"Model/{copy}.Npc_Navi.bfres.zs", f"Model/{copy}.anim.bfres.zs"
    with tempfile.TemporaryDirectory() as tmp:
        seed, mod = effect_colors_test.put_colors(program, game, make_seed, colors, tmp)
    assert mod.keys() - seed.keys() == {model_copy, animations, NAVI_PACK}, sorted(mod.keys() - seed.keys())
    assert sorted(path for path in seed if mod[path] != seed[path]) == sorted([patch_test.ACTOR_INFO,
                                                                              patch_test.SIZE_TABLE])
    assert model(game, mod[animations]) == model(game, game.read("Model/Npc_Navi.anim.bfres.zs"))

    pack, game_pack = game.pack(mod[NAVI_PACK]), game.pack(game.read(NAVI_PACK))
    assert pack.keys() == game_pack.keys()
    assert [name for name in pack if pack[name] != game_pack[name]] == [NAVI_MODEL_INFO]
    info = patch_test.byml(pack[NAVI_MODEL_INFO])
    assert info == patch_test.byml(game_pack[NAVI_MODEL_INFO]) | {"ModelProjectName": copy}

    rows_of = {name: {row["__RowId"]: row for row in patch_test.byml(zstd.decompress(files[patch_test.ACTOR_INFO]))}
               for name, files in (("seed", seed), ("mod", mod))}
    assert rows_of["mod"].keys() == rows_of["seed"].keys()
    assert [actor for actor in rows_of["seed"] if rows_of["mod"][actor] != rows_of["seed"][actor]] == ["Npc_Navi"]
    assert rows_of["mod"]["Npc_Navi"] == rows_of["seed"]["Npc_Navi"] | {"ModelProjectName": copy}
    for fairy in FAIRIES:
        assert (rows_of["mod"][fairy]["ModelProjectName"], rows_of["mod"][fairy]["FmdbName"]) == ("Npc_Navi",
                                                                                                  "Npc_Navi")
        assert f"Pack/Actor/{fairy}.pack.zs" not in mod

    ours, theirs = (patch_test.read_size_table(zstd.decompress(files[patch_test.SIZE_TABLE])) for files in (mod, seed))
    sizes = dict(theirs[1])
    raised = {patch_test.size_key(path): max(sizes[patch_test.size_key(path)], patch_test.load_size(size, overhead))
              for path, size, overhead in (
                  (NAVI_PACK, len(zstd.decompress(mod[NAVI_PACK], zstd_dict=game.pack_dictionary)),
                   patch_test.PACK_OVERHEAD),
                  (NAVI_MODEL_INFO, len(pack[NAVI_MODEL_INFO]), sizes[patch_test.size_key(NAVI_MODEL_INFO)]
                   - patch_test.load_size(len(game_pack[NAVI_MODEL_INFO]), 0)),
                  (patch_test.ACTOR_INFO, len(zstd.decompress(mod[patch_test.ACTOR_INFO])),
                   patch_test.ACTOR_INFO_OVERHEAD))}
    added = {patch_test.size_key(model_copy): sizes[patch_test.size_key("Model/Npc_Navi.Npc_Navi.bfres.zs")],
             patch_test.size_key(animations): sizes[patch_test.size_key("Model/Npc_Navi.anim.bfres.zs")]}
    # Bytes 14 to 18 of the header count the rows, which grow; read_size_table reads the rows by that count.
    assert ours[0][:14] + ours[0][18:] == theirs[0][:14] + theirs[0][18:] and ours[2] == theirs[2]
    assert dict(ours[1]) == sizes | raised | added
    assert [key for key, _ in ours[1]] == sorted(key for key, _ in ours[1])


def main():
    test, program, nup, *rest = sys.argv[1:]
    tests = {"seed-colors": seed_colors, "navi-copy": navi_copy}
    tests[test](program, patch_test.Game(nup), *rest)
    print(f"{test} passed")


if __name__ == "__main__":
    main()
