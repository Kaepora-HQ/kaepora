"""End-to-end tests of MakeSeed, the window's one call that makes a seed folder, through kaepora-make-seed.

Usage: python3 -I tests/make_seed_test.py <kaepora-make-seed> <kaepora-seedgen> <kaepora-patch> <game.nup> \
           [test name ...]
"""

import csv
import json
import pathlib
import subprocess
import sys
import tempfile
import unittest

MAKE_SEED = SEEDGEN = PATCH = NUP = None


def files(folder):
    return {p.relative_to(folder).as_posix(): p.read_bytes() for p in sorted(folder.rglob("*")) if p.is_file()}


class MakeSeedTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.tmp = pathlib.Path(tmp.name)

    def make_seeds(self, *seeds):
        """Makes each (seed, folder) in one process."""
        args = [arg for seed, folder in seeds for arg in (seed, NUP, folder)]
        return subprocess.run([MAKE_SEED, *args], capture_output=True, text=True)

    def test_same_files_as_the_two_programs(self):
        spoiler, plan, mod = self.tmp / "spoiler.json", self.tmp / "plan.json", self.tmp / "mod"
        checks = self.tmp / "checks.json"
        result = subprocess.run([SEEDGEN, "7", spoiler, plan, "{}", checks], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        result = subprocess.run([PATCH, NUP, plan, mod], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)

        result = self.make_seeds(("7", self.tmp / "seed"))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(files(self.tmp / "seed"),
                         {**files(mod), "spoiler.json": spoiler.read_bytes(), "checks.json": checks.read_bytes()})

    def test_a_seed_with_shop_goods_shuffled_is_patched(self):
        spoiler, plan, mod = self.tmp / "spoiler.json", self.tmp / "plan.json", self.tmp / "mod"
        settings = json.dumps({"Shop goods": "Five per shop shuffled"})
        result = subprocess.run([SEEDGEN, "19", spoiler, plan, settings], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        result = subprocess.run([PATCH, NUP, plan, mod], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        # Every shop slot is in the plan: forty sell an item, and the other twenty-four sell goods.
        slots = json.loads(plan.read_text())["shops"]
        self.assertEqual(sorted(len([slot for slot in slots if key in slot]) for key in ("item", "goods")), [24, 40])

    def test_a_seed_with_gifts_and_shop_goods_shuffled_is_patched(self):
        # Seed 12 sells the Giant's Wallet and the Light Arrows, which only gifts hold in the game, in shop slots.
        spoiler, plan, mod = self.tmp / "spoiler.json", self.tmp / "plan.json", self.tmp / "mod"
        settings = json.dumps({"Shop goods": "Four per shop shuffled", "Gifts": "Shuffled", "Songs": "Vanilla",
                               "Loose items": "Vanilla", "Dungeon rewards": "Vanilla"})
        result = subprocess.run([SEEDGEN, "12", spoiler, plan, settings], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        result = subprocess.run([PATCH, NUP, plan, mod], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        sold = {entry.get("item") for entry in json.loads(plan.read_text())["shops"]}
        for item in ("Item_Wallet_Large", "Item_Arrow_Light"):
            self.assertIn(item, sold)
            self.assertTrue((mod / f"romfs/Pack/Actor/Shop_{item}.pack.zs").is_file(), item)

    def test_a_seed_with_one_gift_group_shuffled_is_patched(self):
        mods = {}
        for name, gifts in (("minigames", ["Minigames"]), ("no gifts", [])):
            spoiler, plan, mods[name] = (self.tmp / f"{name}-{part}" for part in ("spoiler.json", "plan.json", "mod"))
            result = subprocess.run([SEEDGEN, "21", spoiler, plan, json.dumps({"Gifts": gifts})], capture_output=True,
                                    text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            result = subprocess.run([PATCH, NUP, plan, mods[name]], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
        with open(pathlib.Path(__file__).resolve().parent.parent / "remake" / "gifts.tsv", newline="") as f:
            rows = list(csv.DictReader(f, delimiter="\t"))
        added_by_minigames = {row["flow"] for row in rows if (mods["minigames"] / "romfs" / row["flow"]).is_file()
                              and not (mods["no gifts"] / "romfs" / row["flow"]).is_file()}
        self.assertTrue(added_by_minigames)
        self.assertEqual({row["group"] for row in rows if row["flow"] in added_by_minigames}, {"Minigames"})

    def test_a_seed_with_the_deku_scrubs_shuffled_is_patched(self):
        # The crater's scrub shows its offer from a copy of the field's under a label of its own.
        spoiler, plan, mod = self.tmp / "spoiler.json", self.tmp / "plan.json", self.tmp / "mod"
        settings = json.dumps({"Gifts": ["Deku Scrubs (One Time Rewards)"]})
        result = subprocess.run([SEEDGEN, "33", spoiler, plan, settings], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue([entry for entry in json.loads(plan.read_text())["message_texts"] if "copy_of" in entry])
        result = subprocess.run([PATCH, NUP, plan, mod], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue((mod / "romfs" / "Event/EventFlow/Enemy_Scrub_Business_Common.bfevfl.zs").is_file())

    def test_a_seed_with_gold_skulltulas_shuffled_is_patched(self):
        spoiler, plan, mod = self.tmp / "spoiler.json", self.tmp / "plan.json", self.tmp / "mod"
        settings = json.dumps({"Gold Skulltulas": "All"})
        result = subprocess.run([SEEDGEN, "21", spoiler, plan, settings], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        result = subprocess.run([PATCH, NUP, plan, mod], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        skulltulas = json.loads(plan.read_text())["skulltulas"]
        copies = {f"Obj_Token_Gold_{entry['item']}.pack.zs" for entry in skulltulas
                  if entry["item"] != "Item_Token_Gold"}
        self.assertEqual(len(skulltulas), 100)
        self.assertEqual({p.name for p in (mod / "romfs" / "Pack" / "Actor").glob("Obj_Token_Gold_*")}, copies)

    def test_a_seed_with_loose_items_shuffled_is_patched(self):
        spoiler, plan, mod = self.tmp / "spoiler.json", self.tmp / "plan.json", self.tmp / "mod"
        settings = json.dumps({"Loose items": "Shuffled"})
        result = subprocess.run([SEEDGEN, "21", spoiler, plan, settings], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        result = subprocess.run([PATCH, NUP, plan, mod], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue(json.loads(plan.read_text())["loose_items"])

    def test_a_seed_with_songs_shuffled_is_patched(self):
        spoiler, plan, mod = self.tmp / "spoiler.json", self.tmp / "plan.json", self.tmp / "mod"
        settings = json.dumps({"Songs": "Shuffled among themselves"})
        result = subprocess.run([SEEDGEN, "24", spoiler, plan, settings], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        result = subprocess.run([PATCH, NUP, plan, mod], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(len(json.loads(plan.read_text())["event_numbers"]), 26)

    def test_a_seed_with_the_songs_anywhere_is_patched(self):
        # Seed 1 puts a song in a chest, at a loose spot, on a shelf and at a Gold Skulltula. Each shows the song's note.
        spoiler, plan, mod = self.tmp / "spoiler.json", self.tmp / "plan.json", self.tmp / "mod"
        settings = json.dumps({"Songs": "Anywhere", "Kokiri Forest": "Open", "Shop goods": "Four per shop shuffled",
                               "Gold Skulltulas": "All"})
        result = subprocess.run([SEEDGEN, "1", spoiler, plan, settings], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        result = subprocess.run([PATCH, NUP, plan, mod], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        planned = json.loads(plan.read_text())
        songs = {kind: {entry[key] for entry in planned[kind] if entry.get(key, "").startswith("Item_Melody_")}
                 for kind, key in (("chests", "drop_actor"), ("loose_items", "item"), ("shops", "item"),
                                   ("skulltulas", "item"))}
        self.assertEqual({kind for kind, held in songs.items() if held}, {"chests", "loose_items", "shops", "skulltulas"})
        actors = mod / "romfs" / "Pack" / "Actor"
        for song in set().union(*songs.values()):
            self.assertTrue((mod / "romfs" / "Model" / f"{song}.Obj_Rupee.bfres.zs").is_file(), song)
        for kind, copy in (("loose_items", "Obj_PickupShield_"), ("shops", "Shop_"), ("skulltulas", "Obj_Token_Gold_")):
            for song in songs[kind]:
                self.assertTrue((actors / f"{copy}{song}.pack.zs").is_file(), song)

    def test_a_seed_with_dungeon_rewards_shuffled_is_patched(self):
        # A scene after a boss, or Rauru's in the Chamber of Sages, that gives another item than the game's is written.
        spoiler, plan, mod = self.tmp / "spoiler.json", self.tmp / "plan.json", self.tmp / "mod"
        settings = json.dumps({"Dungeon rewards": "Shuffled", "Gifts": "Shuffled"})
        result = subprocess.run([SEEDGEN, "31", spoiler, plan, settings], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        result = subprocess.run([PATCH, NUP, plan, mod], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        with open(pathlib.Path(__file__).resolve().parent.parent / "remake" / "rewards.tsv", newline="") as f:
            own = {row["flow"]: row["item"] for row in csv.DictReader(f, delimiter="\t")}
        placed = {entry["flow"]: entry["text"] for entry in json.loads(plan.read_text())["event_texts"]
                  if entry["flow"] in own}
        changed = {flow for flow, item in placed.items() if item != own[flow]}
        self.assertEqual(placed.keys(), own.keys())
        self.assertTrue(changed)
        self.assertEqual({flow for flow in own if (mod / "romfs" / flow).is_file()}, changed)

    def test_an_adult_seed_with_a_piece_of_heart_at_raurus_place_is_patched(self):
        # An adult start passes Rauru's film and gives what his place holds at the start. With the rewards shuffled
        # among every item, seed 8 puts a Piece of Heart there.
        spoiler, plan, mod = self.tmp / "spoiler.json", self.tmp / "plan.json", self.tmp / "mod"
        settings = json.dumps({"Door of Time": "Open", "Kokiri Forest": "Open", "Age": "Adult",
                               "Dungeon rewards": "Shuffled"})
        result = subprocess.run([SEEDGEN, "8", spoiler, plan, settings], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(plan.read_text())["start_items"], ["Weapon_Sword_Master", "Obj_Heart_Piece"])
        result = subprocess.run([PATCH, NUP, plan, mod], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_two_seeds_in_one_process(self):
        for seed in ["7", "8"]:
            result = self.make_seeds((seed, self.tmp / "alone" / seed))
            self.assertEqual(result.returncode, 0, result.stderr)
        result = self.make_seeds(("7", self.tmp / "together" / "7"), ("8", self.tmp / "together" / "8"))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(files(self.tmp / "together"), files(self.tmp / "alone"))

    def test_same_seed_twice_in_one_process(self):
        result = self.make_seeds(("7", self.tmp / "first"), ("7", self.tmp / "second"))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(files(self.tmp / "second"), files(self.tmp / "first"))

    def test_existing_folder_is_refused(self):
        seed = self.tmp / "seed"
        seed.mkdir()
        (seed / "kept").write_text("kept")
        result = self.make_seeds(("7", seed))
        self.assertEqual(result.returncode, 1)
        self.assertEqual(result.stderr, f"{seed}: already exists\n")
        self.assertEqual(files(seed), {"kept": b"kept"})

    def test_new_folder_in_a_missing_folder(self):
        seed = self.tmp / "library" / "seeds" / "7"
        result = self.make_seeds(("7", seed))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue((seed / "spoiler.json").is_file())
        self.assertTrue(any(name.startswith("romfs/") for name in files(seed)))


if __name__ == "__main__":
    MAKE_SEED, SEEDGEN, PATCH, NUP = sys.argv[1:5]
    unittest.main(argv=[sys.argv[0], *sys.argv[5:]])
