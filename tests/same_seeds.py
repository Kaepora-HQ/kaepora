"""Write the spoiler log, the plan and the list of checks of every seed below under every group of settings below, so
that CI can compare the files Linux, Windows and macOS make.

Usage: python3 -I tests/same_seeds.py <kaepora-seedgen> <folder> [<part>/<parts>]
Writes <folder>/<settings>/<n>.spoiler.json, <n>.plan.json and <n>.checks.json, where n is the seed's place in SEEDS.
Stops at the first seed that fails. With <part>/<parts>, such as 1/2, writes only the seeds whose place leaves part - 1
when divided by parts, under every group of settings, so the runs of parts 1 to <parts> together write the files of one
run without a part.
"""

import concurrent.futures
import hashlib
import json
import os
import pathlib
import string
import subprocess
import sys

ALPHABET = string.ascii_uppercase + string.digits
FIXED_SEED = "6332265119"
# The window takes seeds of up to this many characters.
LONGEST_SEED = 255


# From hashes of n rather than Python's random, so the seeds are the same on every system and Python version.
def digest(n):
    return hashlib.sha256(f"kaepora {n}".encode()).digest()


def ten_digits(n):
    return str(int.from_bytes(digest(n), "big") % 10**10).zfill(10)


def letters_and_digits(n, length):
    return "".join(ALPHABET[byte % len(ALPHABET)] for byte in (digest(n) * 8)[:length])


SEEDS = ([FIXED_SEED, "0", "7", "OWL", "Z9"]
         + [ten_digits(n) for n in range(150)]
         + [letters_and_digits(n, 1 + n % 40) for n in range(150, 230)]
         + [letters_and_digits(n, LONGEST_SEED) for n in range(230, 235)])
EVERY_DUNGEON = ["Great Deku Tree", "Dodongo Cavern", "Lord Jabu-Jabu's Belly", "Forest Temple", "Fire Temple",
                 "Water Temple", "Shadow Temple", "Spirit Temple", "Bottom of the Well", "Ice Cavern",
                 "Gerudo Proving Grounds", "Inside Ganondorf's Castle"]
KEYS_IN_THEIR_OWN_CHESTS = {"Small keys": "Vanilla", "Boss keys": "Vanilla"}
SETTINGS = {
    "default": {},
    "chests-alone": {"Gifts": [], "Songs": "Vanilla", "Loose items": "Vanilla", "Dungeon rewards": "Vanilla"},
    "keys-in-their-own-chests": KEYS_IN_THEIR_OWN_CHESTS,
    "maps-and-compasses-in-their-own-chests": {"Maps and compasses": "Vanilla"},
    "lens-never-needed": {"Lens of Truth": "Never needed"},
    "songs-on-dungeon-rewards": {"Songs": "Dungeon rewards", "Kokiri Forest": "Open"},
    "songs-anywhere": {"Songs": "Anywhere", "Kokiri Forest": "Open", "Shop goods": "Four per shop shuffled",
                       "Gold Skulltulas": "All"},
    "one-dungeon": {"Shuffled dungeons": ["Inside Ganondorf's Castle"]},
    "three-dungeons": {"Shuffled dungeons": ["Great Deku Tree", "Fire Temple", "Spirit Temple"]},
    "child-dungeons-keys-in-their-own-chests": {
        "Shuffled dungeons": EVERY_DUNGEON[:3] + ["Bottom of the Well", "Ice Cavern"],
        **KEYS_IN_THEIR_OWN_CHESTS},
    "every-setting-changed": {
        "Shuffled dungeons": [name for name in EVERY_DUNGEON if name not in ("Water Temple", "Ice Cavern")],
        **KEYS_IN_THEIR_OWN_CHESTS, "Maps and compasses": "Vanilla", "Lens of Truth": "Never needed",
        "Shop goods": "A random number per shop", "Kokiri Sword": "Shuffled",
        "Ganon's boss key": "Anywhere in the castle",
        "Gifts": ["Minigames", "Characters", "House of Skulltula", "Great Fairies", "Story gifts", "Gerudo Pass",
                  "Biggoron Quest", "Deku Scrubs (One Time Rewards)"]},
}

# Groups of settings written for the fixed seed alone.
FIXED_SEED_ONLY = {"maps-and-compasses-anywhere": {"Maps and compasses": "Anywhere"},
                   "boss-keys-anywhere": {"Boss keys": "Anywhere", "Ganon's boss key": "Anywhere"},
                   "all-checks-reachable": {"All checks reachable": "On"},
                   "small-keys-anywhere": {"Small keys": "Anywhere"},
                   "any-key-fits-any-lock": {"Small keys": "Any key fits any lock (experimental)"}}


def main():
    seedgen, folder = sys.argv[1], pathlib.Path(sys.argv[2])
    part, parts = map(int, (sys.argv[3] if len(sys.argv) > 3 else "1/1").split("/"))
    places = range(part - 1, len(SEEDS), parts)
    runs = []
    for name, settings in SETTINGS.items():
        (folder / name).mkdir(parents=True)
        for n in places:
            out = folder / name / f"{n:03}"
            runs.append([seedgen, SEEDS[n], f"{out}.spoiler.json", f"{out}.plan.json", json.dumps(settings),
                         f"{out}.checks.json"])
    for name, settings in FIXED_SEED_ONLY.items():
        if 0 in places:
            (folder / name).mkdir(parents=True)
            out = folder / name / "000"
            runs.append([seedgen, FIXED_SEED, f"{out}.spoiler.json", f"{out}.plan.json", json.dumps(settings),
                         f"{out}.checks.json"])
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
        for _ in pool.map(lambda args: subprocess.run(args, check=True, stdout=subprocess.DEVNULL), runs):
            pass
    print(f"{len(places)} seeds under {len(SETTINGS)} groups of settings and the fixed seed under "
          f"{len(FIXED_SEED_ONLY)} more written to {folder}")


if __name__ == "__main__":
    main()
