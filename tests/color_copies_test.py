"""A color reaches every copy of a model that a seed's mod holds, as the window puts the seed in use. The patcher copies
an item's model for a scene that holds it up, into a project of its own under the model's own name.

Usage: python3 -I -B tests/color_copies_test.py kept-texture <kaepora-put-colors> <game.nup> <kaepora-make-seed>
"""

import pathlib
import sys
import tempfile
from compression import zstd

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import effect_colors_test  # noqa: E402
import patch_test  # noqa: E402

# At the default settings, seed 158's target in the Lost Woods gives the Golden Gauntlets, which its scene holds up.
SEED = "158"
GOLDEN_GAUNTLETS = "Model/Armor_Adult_Gauntlet_Gold.Armor_Adult_Gauntlet_Gold.bfres.zs"
HELD_GOLDEN_GAUNTLETS = "Model/Held_Item_Gauntlet_Gold.Armor_Adult_Gauntlet_Gold.bfres.zs"
SILVER_TEXTURE = (b"Mt_Silver_Armor_Adult_Gauntlet_Silver_Alb", b"Mt_Silver_Armor_Adult_Gauntlet_SilGld_Alb")


def model(game, data):
    return zstd.decompress(data, zstd_dict=game.zs_dictionary)


def kept_texture(program, game, make_seed):
    """With the Silver Gauntlets at a color, the Golden Gauntlets keep their silver band under the copy's name, worn
    and in the scene's copy of their model, which are otherwise the game's and the seed's."""
    with tempfile.TemporaryDirectory() as tmp:
        seed, mod = effect_colors_test.put_colors(
            program, game, make_seed, {"Gloves.SilverGauntlets": (0x80, 0x40, 0xC0)}, tmp, SEED)
    assert HELD_GOLDEN_GAUNTLETS in seed, "the seed's scene no longer holds up the Golden Gauntlets"
    for path, was in ((GOLDEN_GAUNTLETS, game.read(GOLDEN_GAUNTLETS)),
                      (HELD_GOLDEN_GAUNTLETS, seed[HELD_GOLDEN_GAUNTLETS])):
        was, now = model(game, was), model(game, mod[path])
        assert was.count(SILVER_TEXTURE[0]) == 1 and now == was.replace(*SILVER_TEXTURE), path


def main():
    test, program, nup, *rest = sys.argv[1:]
    tests = {"kept-texture": kept_texture}
    tests[test](program, patch_test.Game(nup), *rest)
    print(f"{test} passed")


if __name__ == "__main__":
    main()
