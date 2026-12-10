"""End-to-end tests of kaepora-seedgen against the tables in remake/.

Usage: python3 -I -B tests/seedgen_test.py <kaepora-seedgen> <kaepora-reach> <Kaepora's version> [test name ...]
Writes its seeds into a temporary folder under the current directory.
"""

import collections
import csv
import itertools
import json
import pathlib
import re
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import reach  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parent.parent
FIXTURES = ROOT / "tests" / "fixtures"
FIXED_SEED = "6332265119"
SEEDGEN = None
VERSION = None


def read_tsv(name):
    with open(ROOT / "remake" / name, newline="") as f:
        return list(csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE))


SHUFFLED = [row for row in read_tsv("chests.tsv") if row["shuffled"] == "yes"]
FIRST_ROWS = {}
for row in SHUFFLED:
    FIRST_ROWS.setdefault(row["location"], row)
POOL = collections.Counter(row["item"] for row in FIRST_ROWS.values())
# Locations whose chest the files keep twice, under two hashes.
KEPT_TWICE = {location for location, rows in collections.Counter(row["location"] for row in SHUFFLED).items()
              if rows > 1}
ITEM_PAIRS = {(row["remake_item"], row["spoiler_name"] or row["soh_item"]) for row in read_tsv("items.tsv")}
DUNGEONS = ["Great Deku Tree", "Dodongo Cavern", "Lord Jabu-Jabu's Belly", "Forest Temple", "Fire Temple",
            "Water Temple", "Shadow Temple", "Spirit Temple", "Bottom of the Well", "Ice Cavern",
            "Gerudo Proving Grounds", "Inside Ganondorf's Castle"]
RELEASED_DUNGEON_NAMES = {"Deku Tree": "Great Deku Tree", "Dodongo's Cavern": "Dodongo Cavern",
                          "Jabu-Jabu's Belly": "Lord Jabu-Jabu's Belly",
                          "Gerudo Training Ground": "Gerudo Proving Grounds",
                          "Ganon's Castle": "Inside Ganondorf's Castle"}
SKIPS = ["Opening movie", "Player skippable scenes", "Tutorial messages", "Saria's greeting"]
DEFAULT_SETTINGS = {"Shuffled dungeons": DUNGEONS, "Small keys": "Own dungeon", "Boss keys": "Own dungeon",
                    "Ganon's boss key": "Vanilla", "Maps and compasses": "Own dungeon",
                    "Kokiri Forest": "Closed",
                    "Door of Time": "Vanilla",
                    "Gerudo Fortress": "Vanilla",
                    "Rainbow Bridge": "All dungeons", "Ganon's trials": "All six", "Age": "Child", "Skip": SKIPS,
                    "Start with": [], "Hearts": 3, "Tokens": 0,
                    "Shop goods": "Vanilla", "Gold Skulltulas": "Vanilla",
                    "Gifts": ["Minigames", "Characters", "House of Skulltula", "Great Fairies", "Story gifts",
                              "Biggoron Quest", "Deku Scrubs (One Time Rewards)"],
                    "Songs": "Shuffled among themselves", "Loose items": "Shuffled",
                    "Dungeon rewards": "Shuffled among themselves", "Kokiri Sword": "Vanilla",
                    "Lens of Truth": "Needed", "All checks reachable": "Off", "Gossip stones": "Give hints",
                    "Hints from characters": "Give hints"}
# The settings that shuffle the chests alone, every chest among them.
CHESTS_ALONE = {"Ganon's boss key": "Anywhere in the castle", "Gifts": [], "Songs": "Vanilla", "Loose items": "Vanilla",
                "Kokiri Sword": "Shuffled", "Dungeon rewards": "Vanilla"}
NO_HINTS = {"Gossip stones": "Vanilla"}
NO_CHARACTER_HINTS = {"Hints from characters": "Vanilla"}
EVERY_SETTING_CHANGED = {
    "Shuffled dungeons": [name for name in DUNGEONS if name not in ("Water Temple", "Ice Cavern")],
    "Small keys": "Vanilla", "Boss keys": "Vanilla", "Ganon's boss key": "Anywhere in the castle",
    "Maps and compasses": "Vanilla", "Kokiri Forest": "Open",
    "Door of Time": "Open",
    "Gerudo Fortress": "Free",
    "Rainbow Bridge": "Always open", "Ganon's trials": "None", "Skip": [],
    "Start with": ["Hover Boots", "Megaton Hammer"],
    "Shop goods": "Four per shop shuffled", "Gold Skulltulas": "All",
    "Gifts": ["Minigames", "Characters", "House of Skulltula", "100 Gold Skulltulas", "Story gifts", "Gerudo Pass",
              "Malon's Egg",
              "Zelda's Letter", "Ocarinas", "Biggoron Quest", "Deku Scrubs (One Time Rewards)"],
    "Songs": "Shuffled among themselves", "Loose items": "Shuffled", "Kokiri Sword": "Shuffled",
    "Dungeon rewards": "Shuffled", "Lens of Truth": "Never needed"}
# In every seed the Fire Temple's lowest locked door, the Water Temple's west middle-floor door, the west door of the
# Forest Temple's bow chest room and the Spirit Temple's door between the statue room and the child climb room start
# open, the Fire Temple's nine chests in Goron cells start unlocked, the world's time runs from the start and through
# the night, the quest log is open, Dodongo's Cavern's two Lizalfos rooms create their Lizalfos, and Pierre stands at
# each of his 16 places.
PIERRES_SPOTS = ["LAKE_HYLIA_01", "LAKE_HYLIA_02", "LAKE_HYLIA_03", "ZORA_FOUNTAIN_01", "SACRED_FOREST_MEADOW_01",
                 "DEATH_MOUNTAIN_CRATER_01", "DEATH_MOUNTAIN_CRATER_02", "GERUDO_FORTRESS_01", "DODONGO_CAVERN_01",
                 "FOREST_TEMPLE_01", "FIRE_TEMPLE_01", "WATER_TEMPLE_01", "SHADOW_TEMPLE_01", "SHADOW_TEMPLE_02",
                 "GERUDO_TRAINING_GROUND_01", "SPIRIT_TEMPLE_01"]
# The game's areas, as its RSDB/Location lists them.
AREAS = ["BottomOfTheWell", "DeathMountainCrater", "DeathMountainTrail", "DesertColossus", "DodongoCavern", "DreamWorld",
         "FireTemple", "ForestTemple", "GanonCastle", "GerudoFortress", "GerudoTrainingGround", "GerudoValley",
         "GoronCity", "Graveyard", "HountedWasteland", "HyruleCastle", "HyruleField", "IceCavern", "IngoRanch",
         "InsideGanonCastle", "InsideJabuJabuBelly", "InsideTheDekuTree", "KakarikoVillage", "KokiriForest", "LakeHylia",
         "LonLonRanch", "LostWood", "Market", "SacredForestMeadow", "ShadowTemple", "SpiritTemple", "TimeTemple",
         "WaterTemple", "ZoraDomain", "ZoraFountain", "ZoraRiver"]
# Every scene the game plays on a first arrival starts played in every seed but Kokiri Forest's, which "Saria's
# greeting" decides, Dodongo's Cavern's, whose flag also keeps its first wall gone, and Jabu-Jabu's Belly's, which asks
# no flag. Beside them start the flags of the field owl's talk and of the lobby's shutter, which play a scene with no
# test of its own flag, and of the ranch's arrival, which Malon reads.
FIRST_VISITS_PLAYED = ["Dm_HrlField_0000", "Dm_HrlField_0010", "Dm_HrlCastle_0005", "Dm_TimeTemple_0000",
                       "Dm_HrlCastle_0000", "Dm_LonLon_0010", "Entry_LonLonRanch", "Dm_Kakariko_0000",
                       "Dm_Graveyard_0000", "Dm_DeathMtTrail_0000", "Dm_Goron_0000", "Dm_DeathMtCrater_0000_FromTop",
                       "Dm_DeathMtCrater_0000", "Goto_ZoraRiver", "Dm_Zora_0000", "Dm_ZoraFountain_0000",
                       "Dm_LakeHrl_0000", "Dm_LakeHrl_0003", "Dm_LakeHrl_0005", "Dm_GerudoValley_0000",
                       "Dm_Gerudo_0000", "Goto_GerudoTrainingGround", "Dm_DesertColossus_0000", "Goto_SpritTemple",
                       "Goto_SacredForest", "Dm_Deku_0000", "Dm_ForestTemple_0000", "Goto_FireTemple",
                       "Goto_WaterTemple", "Goto_IceCave", "Goto_KakarikoWells", "Goto_ShadowTemple",
                       "Dm_GanonCastle_0000", "Dm_InsideGanonCastle_0003", "GanonCastle_Dungeon_SeeTowerBarrier",
                       "Dm_TimeTemple_0065", "SageOfFire_CityIn"]
EVERY_SEED = {"IsChainLockDoorOpen.4189300454150217955": True, "IsChainLockDoorOpen.2202807660383340401": True,
              "Gimmick_DefeatEnemy_Open_ForestTemple_03": True, "SpiritTemple_Room07_Unlocked": True,
              **{f"Npc_Goron_{goron:03}_Delete": True for goron in (1, 2, 3, 4, 5, 7, 8, 9, 10)},
              "HyruleField_ArriveEntrance": True, "HavePlayedEvent.Dm_HrlField_0020": True,
              "UI_IsFinishChallengeMenuOpenEvent": True, "DodongoCavern_AppearLizalfos_1F": True,
              "DodongoCavern_AppearLizalfos_2F": True,
              **{f"Appear_SCARECROW_{spot}": True for spot in PIERRES_SPOTS},
              **{f"IsVisitLocation.{area}": True for area in AREAS},
              **{f"HavePlayedEvent.{event}": True for event in FIRST_VISITS_PLAYED}, "ActionGuide_IsEnd.Navi": True,
              "SageOfFire_GenerateDaruniaJr": True, "IsGet.Pouch_Amiibo": True, "PouchData.Pouch_Amiibo.StockNum": 1}
SARIAS_GREETING = {"HavePlayedEvent.Dm_Kokiri_0045": True, "HavePlayedEvent.Dm_Kokiri_0050": True,
                   "HavePlayedEvent.Dm_Kokiri_0060": True}
TUTORIALS = {row["value"]: row["start"] == "true" for row in read_tsv("tutorials.tsv")}
TUTORIAL_NEXTS = [{"flow": "Event/EventFlow/Dm_FairyFountain_Power.bfevfl.zs", "event": "Event141", "next": None}]
# The default bridge, "All dungeons", counts Rauru's scene after the last sage as played.
DEFAULT_START_VALUES = EVERY_SEED | TUTORIALS | SARIAS_GREETING | {"HavePlayedEvent.Dm_SageRoom_0010": True}
SHOP_SLOTS = read_tsv("shops.tsv")
# SoH's shopsanity takes a shop's items in this order.
SHOPSANITY_ORDER = [7, 5, 8, 6, 3, 1, 4]
SHOP_COUNTS = {"Goods shuffled among the shops": 0, "One per shop shuffled": 1, "Two per shop shuffled": 2,
               "Three per shop shuffled": 3, "Four per shop shuffled": 4, "Five per shop shuffled": 5,
               "Six per shop shuffled": 6, "Seven per shop shuffled": 7}
# SoH's goods for the shelves a count leaves, the most needed first (`3drando/shops.cpp`, `GetMinVanillaShopItems`). A
# count of N leaves 64 - 8N shelves, and the fill puts the first 64 - 8N goods on them.
SOH_KEPT_GOODS = [
    "Buy Deku Shield", "Buy Hylian Shield", "Buy Goron Tunic", "Buy Zora Tunic", "Buy Deku Nut (5)",
    "Buy Bombs (20)", "Buy Bombchu (10)", "Buy Deku Stick (1)", "Buy Fairy's Spirit", "Buy Deku Seeds (30)",
    "Buy Arrows (10)", "Buy Blue Fire", "Buy Red Potion [30]", "Buy Green Potion", "Buy Deku Nut (10)",
    "Buy Bombchu (10)", "Buy Bombchu (10)", "Buy Bombchu (20)", "Buy Bombs (5) [25]", "Buy Bombs (5) [35]",
    "Buy Bombs (10)", "Buy Deku Nut (5)", "Buy Arrows (30)", "Buy Arrows (50)", "Buy Arrows (10)",
    "Buy Fairy's Spirit", "Buy Bottle Bug", "Buy Fish", "Buy Hylian Shield", "Buy Bottle Bug",
    "Buy Deku Stick (1)", "Buy Deku Stick (1)", "Buy Blue Fire", "Buy Fish", "Buy Bombchu (10)",
    "Buy Deku Nut (5)", "Buy Arrows (10)", "Buy Bombchu (20)", "Buy Bombs (5) [35]", "Buy Red Potion [30]",
    "Buy Bombs (30)", "Buy Bombchu (20)", "Buy Deku Nut (5)", "Buy Arrows (10)", "Buy Deku Nut (5)",
    "Buy Arrows (30)", "Buy Red Potion [40]", "Buy Fish", "Buy Bombchu (20)", "Buy Arrows (30)",
    "Buy Red Potion [50]", "Buy Arrows (30)", "Buy Deku Nut (5)", "Buy Arrows (50)", "Buy Arrows (50)",
    "Buy Green Potion", "Buy Poe", "Buy Poe", "Buy Heart", "Buy Heart", "Buy Heart", "Buy Heart", "Buy Heart",
    "Buy Heart"
]


def goods_name(item):
    """The spoiler log's name for one of SoH's goods: SoH's own, without the price SoH tells some goods apart by, as
    "Buy Bombs (5) [25]"."""
    return re.sub(r" \[\d+\]$", "", item)


# By the spoiler log's names. Goods SoH tells apart by a price are the same goods at one price in the remake.
KEPT_GOODS = {goods_name(row["item"]): row for row in read_tsv("kept_goods.tsv")}
# SoH's goods by the goods actor that sells them.
GOODS_ITEMS = {row["goods"]: name for name, row in KEPT_GOODS.items()}


def shuffled_shop_slots(count):
    return [row for row in SHOP_SLOTS if int(row["number"]) in SHOPSANITY_ORDER[:count]]


SHOPS_SHUFFLED = {"Shop goods": "Four per shop shuffled"}
SHOPS_AT_RANDOM = {"Shop goods": "A random number per shop"}
SEVEN_PER_SHOP = {"Shop goods": "Seven per shop shuffled"}
# A seed whose hints name a slot that only five per shop shuffle, and one for six and seven.
HINT_SEED_AT_FIVE = "2"
HINT_SEED_AT_SEVEN = "4"
WEAPONS_WITH_CONTAINERS = {"Item_Range_Bow", "Item_Range_SlingShot"}
KEPT_FROM_SHOPS = WEAPONS_WITH_CONTAINERS | {"Item_BombBag_Small", "Item_BombchuBundle_Small",
                                             "Item_BombchuBundle_Large", "Item_Bottle", "Item_Bottle_Milk"}
GIFT_SITES = read_tsv("gifts.tsv")
GIFT_LOCATIONS = {(row["flow"], row["event"], row["param"]): row["location"] for row in GIFT_SITES}
# With adult trade off, SoH's pool holds the Claim Check and no Pocket Egg, and its own list gives adult Anju's place
# the Claim Check.
POOLED_AS_SOH = {"Kak Anju as Adult": "Item_ClaimCheck"}
GIFT_POOL = collections.Counter(POOLED_AS_SOH.get(row["location"], row["item"])
                                for row in {row["location"]: row for row in GIFT_SITES}.values())
GIFT_GROUPS = ["Minigames", "Characters", "House of Skulltula", "100 Gold Skulltulas", "Great Fairies", "Story gifts",
               "Gerudo Pass",
               "Malon's Egg", "Zelda's Letter", "Ocarinas", "Biggoron Quest", "Deku Scrubs (One Time Rewards)"]
# The groups "Shuffled" names, in a seed's settings and in the settings a window remembers.
RELEASED_GIFT_GROUPS = ["Minigames", "Characters", "House of Skulltula", "Story gifts"]
GIFTS_SHUFFLED = {"Gifts": GIFT_GROUPS}
DEKU_SCRUBS_SHUFFLED = {"Gifts": ["Deku Scrubs (One Time Rewards)"]}
# The ten places whose prize or sale makes a bag bigger, and the bigger bag each adds to the shuffle, by SoH's name and
# the remake's.
BAG_PRIZES = {"Market Shooting Gallery": ("Big Deku Seed Bullet Bag", "Item_BulletBag_Medium"),
              "LW Target in Woods": ("Biggest Deku Seed Bullet Bag", "Item_BulletBag_Large"),
              "Kak Shooting Gallery Reward": ("Big Quiver", "Item_Quiver_Medium"),
              "GF HBA 1500 Points": ("Biggest Quiver", "Item_Quiver_Large"),
              "Market Bombchu Bowling First Prize": ("Big Bomb Bag", "Item_BombBag_Medium"),
              "GC Rolling Goron as Child": ("Biggest Bomb Bag", "Item_BombBag_Large"),
              "LW Deku Theater Skull Mask": ("Deku Stick Capacity (20)", "Item_StickBag_Medium"),
              "LW Deku Theater Mask of Truth": ("Deku Nut Capacity (30)", "Item_NutBag_Medium"),
              "LW Deku Scrub Near Bridge": ("Deku Stick Capacity (30)", "Item_StickBag_Large"),
              "LW Deku Scrub Grotto Front": ("Deku Nut Capacity (40)", "Item_NutBag_Large")}
BIGGER_BAGS = dict(BAG_PRIZES.values())
# Each Great Fairy's saved Bool of the mod's own, and the two events of her flow that name it.
FOUNTAIN_CLAIMS = read_tsv("fountain_claims.tsv")
# What the six Great Fairies give in the game, by their remake names.
FAIRY_ITEMS = {"Item_FairyBless_MP", "Item_DinFire", "Item_FairyBless_MPDouble", "Item_FairyBless_DefenseDouble",
               "Item_FaroreWind", "Item_NayruLove"}
# Three gifts where the story moves, and what each gives in the game.
STORY_GIFTS = {"GF Freed All Carpenters": "Item_Token_Gerudo", "ZD King Zora Thawed": "Obj_Armor_Zora",
               "Market ToT Light Arrow Cutscene": "Item_Arrow_Light"}
# The gifts of Goron City where the story moves, and what each gives in the game.
GORON_GIFTS = {"GC Darunias Joy": "Item_Gauntlet_Goron", "GC Rolling Goron as Adult": "Obj_Armor_Goron"}
GIFT_GROUP = {row["location"]: row["group"] for row in GIFT_SITES}
# What a shuffled group adds that only a chest, a gift's call or a reward's place gives: each item with its group and
# the place that holds it in SoH's own list.
KEPT_IN_CHESTS_AND_CALLS = {"Item_WeirdEgg": ("Malon's Egg", "HC Malon Egg"),
                            "Item_ZeldaLetter": ("Zelda's Letter", "HC Zeldas Letter"),
                            "Item_Ocarina_Fairy": ("Ocarinas", "LW Gift From Saria"),
                            "Item_Ocarina_Time": ("Ocarinas", "HF Ocarina of Time Item"),
                            "Item_ClaimCheck": ("Biggoron Quest", "Kak Anju as Adult"),
                            "Item_Sword_Biggoron": ("Biggoron Quest", "DMT Trade Claim Check")}
SCRUB_FLOW = "Event/EventFlow/Enemy_Scrub_Business_Common.bfevfl.zs"
REWARD_SITES = read_tsv("rewards.tsv")
REWARD_LOCATIONS = {(row["flow"], row["event"], row["param"]): row["location"] for row in REWARD_SITES}
REWARDS = {row["item"] for row in REWARD_SITES}
REWARDS_SHUFFLED = {"Dungeon rewards": "Shuffled"}
REWARDS_AMONG_THEMSELVES = {"Dungeon rewards": "Shuffled among themselves"}
# The SoH area a hint names each reward place by. Their names have no area in front.
REWARD_AREAS = {"Queen Gohma": "Deku Tree", "King Dodongo": "Dodongos Cavern", "Barinade": "Jabu Jabus Belly",
                "Phantom Ganon": "Forest Temple", "Volvagia": "Fire Temple", "Morpha": "Water Temple",
                "Twinrova": "Spirit Temple", "Bongo Bongo": "Shadow Temple", "Gift from Rauru": "Market"}
AGONY_GUIDE_SHUT = {"flow": "Event/EventFlow/GatheringTokenGold.bfevfl.zs", "event": "Event371",
                    "param": "GameDataName", "text": "KakarikoVillage_GatheringTokenGold_ActionGuide_AgonyStone_True"}
KEYS_NOT_NEEDED = {"Small keys": "Not needed", "Boss keys": "Not needed", "Ganon's boss key": "Not needed"}
KEYS_IN_THEIR_OWN_CHESTS = {"Small keys": "Vanilla", "Boss keys": "Vanilla"}
MAPS_GIVEN = {"Maps and compasses": "Given at the start"}
WARPS_A_CHILD_WALKS_OUT_OF = ("Minuet of Forest", "Serenade of Water", "Nocturne of Shadow", "Prelude of Light")
SKULLTULAS = read_tsv("skulltulas.tsv")
SKULLTULA_AT = {row["hash"]: row["location"] for row in SKULLTULAS}
SKULLTULA_PLACES = {row["location"]: row["place"] for row in SKULLTULAS if row["place"]}
GIFT_PLACES = {row["location"]: row["place"] for row in GIFT_SITES if row["place"]}
SKULLTULAS_SHUFFLED = {"Gold Skulltulas": "All"}
TOKEN = "Item_Token_Gold"
LOOSE_ITEMS = read_tsv("loose_items.tsv")
LOOSE_SHUFFLED = {"Loose items": "Shuffled"}
SONG_PLACES = read_tsv("songs.tsv")
LESSON_CUTS = read_tsv("lesson_cuts.tsv")
SONGS_SHUFFLED = {"Songs": "Shuffled among themselves"}
SONGS_ON_REWARDS = {"Songs": "Dungeon rewards", "Kokiri Forest": "Open"}
SONGS_ANYWHERE = {"Songs": "Anywhere", "Kokiri Forest": "Open"}
# SoH's places for the songs at "Dungeon Rewards", and the dungeons that hold the first ten.
SONG_REWARD_PLACES = ["Deku Tree Queen Gohma Heart Container", "Dodongos Cavern King Dodongo Heart Container",
                      "Jabu Jabus Belly Barinade Heart Container", "Forest Temple Phantom Ganon Heart Container",
                      "Fire Temple Volvagia Heart Container", "Water Temple Morpha Heart Container",
                      "Shadow Temple Bongo Bongo Heart Container", "Spirit Temple Twinrova Heart Container",
                      "Bottom of the Well Lens of Truth Chest", "Gerudo Training Ground Maze Path Final Chest",
                      "Sheik in Ice Cavern", "Song from Impa"]
SONG_REWARD_DUNGEONS = ["Great Deku Tree", "Dodongo Cavern", "Lord Jabu-Jabu's Belly", "Forest Temple", "Fire Temple",
                        "Water Temple", "Shadow Temple", "Spirit Temple", "Bottom of the Well",
                        "Gerudo Proving Grounds"]
# A seed starts with a warp song that lands outside the forest only with the forest's way out open.
CLOSED_DEKU = {"Kokiri Forest": "Closed Deku"}
SOH_NAMES = {row["remake_item"]: row["soh_item"] for row in read_tsv("items.tsv")}
SONGS = {SOH_NAMES[row["song"]]: row for row in SONG_PLACES}
# SoH's area of each song place, whose name names none.
SONG_PLACE_AREAS = {"Song from Impa": "HC", "Song from Malon": "LLR", "Song from Saria": "SFM",
                    "Song from Royal Family's Tomb": "Graveyard", "Song from Ocarina of Time": "HF",
                    "Song from Windmill": "Kak", "Sheik in Forest": "SFM", "Sheik in Crater": "DMC",
                    "Sheik in Ice Cavern": "Ice Cavern", "Sheik at Colossus": "Colossus", "Sheik in Kakariko": "Kak",
                    "Sheik at Temple": "Market"}
# The event texts every plan carries.
QUEST_TEXTS = [
    {"flow": "Event/EventFlow/Dm_SY_BancChange_EscapeDungeon.bfevfl.zs", "event": "Event4", "param": "ChallengeName",
     "text": "Get_StoneOfForest"},
    {"flow": "Event/EventFlow/Dm_SY_BancChange_EscapeDungeon.bfevfl.zs", "event": "Event4", "param": "StepName",
     "text": "Complete"},
    {"flow": "Event/EventFlow/Dm_SY_BancChange_EscapeDungeon.bfevfl.zs", "event": "Event208", "param": "ChallengeName",
     "text": "SageOfForest"},
    {"flow": "Event/EventFlow/Dm_SY_BancChange_EscapeDungeon.bfevfl.zs", "event": "Event208", "param": "StepName",
     "text": "Complete"},
    {"flow": "Event/EventFlow/Get_StoneOfWater.bfevfl.zs", "event": "Event80", "param": "ChallengeName",
     "text": "Get_StoneOfFire"},
    {"flow": "Event/EventFlow/Get_StoneOfWater.bfevfl.zs", "event": "Event80", "param": "StepName", "text": "Complete"},
    {"flow": "Event/EventFlow/Get_StoneOfWater.bfevfl.zs", "event": "Event293", "param": "GameDataName",
     "text": "Sequence_IsAlternative_ZoraDomainAdult"},
    {"flow": "Event/EventFlow/Npc_Hylia_Zelda_Child.bfevfl.zs", "event": "Event42", "param": "ChallengeName",
     "text": "Get_StoneOfFire"},
    {"flow": "Event/EventFlow/Npc_Hylia_Zelda_Child.bfevfl.zs", "event": "Event42", "param": "StepName",
     "text": "Complete"},
    {"flow": "Event/EventFlow/Dm_SY_Ocarina_SariaSong.bfevfl.zs", "event": "Event172", "param": "ChallengeName",
     "text": "Get_StoneOfFire"},
    {"flow": "Event/EventFlow/Dm_SY_Ocarina_SariaSong.bfevfl.zs", "event": "Event172", "param": "StepName",
     "text": "Complete"},
    {"flow": "Event/EventFlow/DoorOfTime.bfevfl.zs", "event": "Event38", "param": "GameDataName",
     "text": "Kaepora_BothStones_AND_DoorOfTime_IsAfter_Step01_Exp"},
    {"flow": "Event/EventFlow/DoorOfTime.bfevfl.zs", "event": "Event148", "param": "ChallengeName",
     "text": "Get_StoneOfWater"},
    {"flow": "Event/EventFlow/DoorOfTime.bfevfl.zs", "event": "Event148", "param": "StepName", "text": "Complete"},
    {"flow": "Event/EventFlow/Npc_Hylia_Malon_Adult.bfevfl.zs", "event": "Event179", "param": "GameDataName",
     "text": "Get_Epona_IsAfter_Ready_Exp"},
    {"flow": "Event/EventFlow/Npc_Hylia_Malon_Child.bfevfl.zs", "event": "Event79", "param": "GameDataName",
     "text": "HavePlayedEvent.Dm_MelodyGet_Epona"},
    {"flow": "Event/EventFlow/Get_StoneOfFire.bfevfl.zs", "event": "Event39", "param": "GameDataName",
     "text": "Kaepora_HavePlayedEvent_Dm_Goron_0030_Exp"},
    {"flow": "Event/EventFlow/MiniGame_DampeRace.bfevfl.zs", "event": "Event295", "param": "InstanceName",
     "text": "ExitLookPos"}]
# The next events every plan carries, in Dampé's race.
DAMPES_RACE_NEXTS = [{"flow": "Event/EventFlow/MiniGame_DampeRace.bfevfl.zs", "event": event, "next": next_event}
                     for event, next_event in (("Event442", "Event33"), ("Event201", "Event35"),
                                               ("Event200", "Event35"), ("Event112", "Event20"),
                                               ("Event121", "Event198"), ("Event277", "Event276"),
                                               ("Event276", "Event353"), ("Event86", "Event56"),
                                               ("Event129", "Event131"), ("Event98", "Event99"),
                                               ("Event226", "Event158"), ("Event415", "Event221"),
                                               ("Event207", "Event221"))]
# The expression of every plan's own that Darunia's switch after his dance asks: his gift's scene played.
DANCE_EXPRESSION = {"name": "Kaepora_HavePlayedEvent_Dm_Goron_0030_Exp", "all_of": ["HavePlayedEvent.Dm_Goron_0030"]}
# The expression the Door of Time's stone check asks in every seed.
STONE_CHECK = {"name": "Kaepora_BothStones_AND_DoorOfTime_IsAfter_Step01_Exp",
               "all_of": ["Get_StoneOfFire_IsCompleted_Exp", "Get_StoneOfWater_IsCompleted_Exp",
                          "DoorOfTime_IsAfter_Step01_Exp"]}
ALL_DUNGEONS = {"Rainbow Bridge": "All dungeons"}
BOSSES = ["Queen Gohma", "King Dodongo", "Barinade", "Phantom Ganon", "Volvagia", "Morpha", "Bongo Bongo", "Twinrova"]
# Zelda's scene in the Temple of Time, as a route names it.
ZELDA = "Market ToT Light Arrow Cutscene"
# With "All dungeons" Zelda's module is a copy of the Prelude lesson's, with her own area and request, reading an
# expression of the plan's own over the eight bosses' quests. Her area stands until AllSage is complete.
ZELDAS_MODULE = "Logic/Market_Adult_Prefab_c668.logic.module.ainb"
EIGHT_BOSSES = {"name": "Kaepora_EightBosses_Exp",
                "all_of": [*(f"Get_StoneOf{stone}_IsCompleted_Exp" for stone in ("Forest", "Fire", "Water")),
                           *(f"SageOf{sage}_IsCompleted_Exp"
                             for sage in ("Forest", "Fire", "Water", "Shadow", "Spirit"))]}
ZELDAS_MODULE_COPY = [{"file": ZELDAS_MODULE, "copy_of": "Logic/Market_Adult_Prefab_edc2.logic.module.ainb"}]
ZELDAS_MODULE_TEXTS = [
    {"file": ZELDAS_MODULE, "from": "Market_Adult_Prefab_edc2.logic.module",
     "to": "Market_Adult_Prefab_c668.logic.module"},
    {"file": ZELDAS_MODULE, "from": "Area_4729", "to": "Area_a3ca"},
    {"file": ZELDAS_MODULE, "from": "EventRequestActor_8fbc", "to": "EventRequestActor_1b60"},
    {"file": ZELDAS_MODULE, "from": "SageOfForest_IsCompleted_Exp", "to": EIGHT_BOSSES["name"]}]
ZELDAS_AREA = {"file": "Banc/Market/Market_Adult_Static.bcett.byml.zs", "hash": "11085071794120779663",
               "flag": "AllSage_IsCompleted_Exp", "negated": True}
# The Prelude's arrival in the Temple of Time starts her scene once the eight bosses are beaten and it has not played.
PRELUDE_ARRIVAL = {"flow": "Event/EventFlow/Dm_SY_Ocarina.bfevfl.zs", "event": "Event290",
                   "expression": EIGHT_BOSSES["name"]}
# The Shadow and the Spirit sages' scenes go on past the game's last-sage check, which plays Rauru's scene and moves
# AllSage to Step02, both sending Link to the temple. His scene counts as played.
ESCAPE_FLOW = "Event/EventFlow/Dm_SY_BancChange_EscapeDungeon.bfevfl.zs"
PAST_THE_LAST_SAGE_CHECK = [{"flow": ESCAPE_FLOW, "event": "Event126", "next": "Event110"},
                            {"flow": ESCAPE_FLOW, "event": "Event177", "next": "Event267"}]
RAURUS_SCENE_PLAYED = {"HavePlayedEvent.Dm_SageRoom_0010": True}
FOREST_MEDALLION_HELD = {"name": "Kaepora_ForestMedallion_Exp", "all_of": ["IsGet.Item_Medal_Forest"]}
PRELUDE_READS_THE_MEDALLION = {"file": "Logic/Market_Adult_Prefab_edc2.logic.module.ainb",
                               "from": "SageOfForest_IsCompleted_Exp", "to": FOREST_MEDALLION_HELD["name"]}
KAKARIKO_BURNS_BY_THE_MEDALLIONS = {"name": "SageOfShadow_Kakariko_Burning",
                                    "all_of": [f"IsGet.Item_Medal_{sage}" for sage in ("Forest", "Fire", "Water")],
                                    "redefines": True}
STONES_DOOR = {"Door of Time": "Stones"}
SPIRITUAL_STONES = ["Item_Stone_Forest", "Item_Stone_Fire", "Item_Stone_Water"]
MEDALLIONS = [f"Item_Medal_{sage}" for sage in ("Forest", "Fire", "Water", "Shadow", "Spirit", "Light")]
SOH_ITEMS = {row["remake_item"]: row["soh_item"] for row in read_tsv("items.tsv")}
# With "Stones" Zelda's escape asks for the Door of Time's quest at Step02, which Impa's send-off writes, in place of
# Step03, and its area stands only while Link holds the three stones. The stone check writes no step.
THREE_STONES = {"name": "Kaepora_MoatRewards_Exp", "all_of": [f"IsGet.{stone}" for stone in SPIRITUAL_STONES]}
ESCAPE_AT_THE_SEND_OFF = {"file": "Logic/HyruleField_Child_Prefab_0ce5.logic.module.ainb", "from": "Step03",
                          "to": "Step02"}
ESCAPE_AREA = {"file": "Banc/HyruleField/HyruleField_Child_Static.bcett.byml.zs", "hash": "5374506228817442823",
               "flag": THREE_STONES["name"]}
STONE_CHECK_WRITES_NO_STEP = {"flow": "Event/EventFlow/DoorOfTime.bfevfl.zs", "event": "Event38", "next": "Event4"}
SONG_ONLY = {"Door of Time": "Song only"}
DOOR_FLOW = "Event/EventFlow/DoorOfTime.bfevfl.zs"
DOOR_OPENED = "Market_Child_TimeTempleDoor_Opened"
ALTAR_IGNORES_THE_SONG = {"name": "Market_Child_TimeTempleDoor_OcarinaReacts", "all_of": [DOOR_OPENED],
                          "redefines": True}
SCENE_KEEPS_THE_QUEST = [{"flow": DOOR_FLOW, "event": "Event92", "next": "Event69"},
                         {"flow": DOOR_FLOW, "event": "Event145", "next": None}]
DOORS_UNTIL_OPENED = [{"file": f"Banc/Market/Market_{age}_Static.bcett.byml.zs", "hash": hash, "flag": DOOR_OPENED,
                       "negated": True}
                      for age, hash in (("Child", "6160701382657199989"), ("Adult", "1938092608882373604"))]
RAURU_NAMES_THE_LIGHT_SAGE = {"flow": DOOR_FLOW, "event": "Event93", "param": "ChallengeName", "text": "SageOfLight"}
# The lines that with "Stones" would send Link to the Gorons or the Zora for a stone that may lie elsewhere, or tell him
# how many stones he holds, which the game counts by the bosses beaten: Impa's send-off, Saria's talk on her song,
# Zelda's in the courtyard, Impa's and Navi's outside Kakariko, Navi's after King Dodongo, and the pages of the Goron
# Ruby's and the Zora Sapphire's get windows.
STONES_LINES = {*(("EventFlowMsg/Dm_HrlField_0020.msbt", f"Dm_HrlField_0020_{number}")
                  for number in ("0001", "0003", "0010", "0011", "0013")),
                ("EventFlowMsg/Dm_SY_Ocarina.msbt", "Talk_16"),
                *(("EventFlowMsg/Npc_Hylia_Zelda_Child.msbt", f"Talk_{number}")
                  for number in (18, 22, 23, 25, 26, 27, 28, 29, 31, 32, 33)),
                *(("EventFlowMsg/Get_StoneOfWater.msbt", f"StoneOfWater_Talk_{number}")
                  for number in (9904, 9907, 9909)),
                *(("EventFlowMsg/Get_StoneOfFire.msbt", label)
                  for label in ("NaviRepeat_00_01", "NaviRepeat_00_02", "NaviRepeat_01_01")),
                *((f"EventFlowMsg/{flow}.msbt", f"{flow}_{number}")
                  for flow, numbers in (("Dm_DeathMtTrail_0025", ("0013", "0014")),
                                        ("Dm_ZoraFountain_0030", ("0009", "0010")))
                  for number in numbers)}
# The lines that say the sages were awakened, which with "Medallions" or "Stones and medallions" Zelda's scene can come
# before: her words in the scene and the quest log's page on it. The Prelude lesson can come before any sage is
# awakened, and Phantom Ganon does not bring Sheik: Navi's and Sheik's words in the lesson, and Navi's at the Forest
# Temple's exit.
MEDALLIONS_LINES = {("EventFlowMsg/Dm_TimeTemple_0090.msbt", "Dm_TimeTemple_0090_Text_001_b"),
                    ("ChallengeMsg/Info_AllSage.msbt", "Complete"),
                    *(("EventFlowMsg/Dm_MelodyGet_Shine.msbt", f"Dm_MelodyGet_Shine_{number}")
                      for number in ("0025", "0026", "0000")),
                    ("EventFlowMsg/SageOfForest.msbt", "NaviRepeat_00_01")}
# The lines that say the door needs the three stones and the Ocarina of Time, or that it is shut.
SONG_ONLY_LINES = {*(("EventFlowMsg/Dm_HrlCastle_0050.msbt", f"Dm_HrlCastle_0050_{number}")
                     for number in ("0006", "0007", "0008", "0010", "0016")),
                   ("EventFlowMsg/Npc_Hylia_Zelda_Child.msbt", "Talk_06"),
                   ("EventFlowMsg/Npc_Hylia_Zelda_Child.msbt", "Talk_09"),
                   ("ChallengeMsg/Info_Goto_HyruleCastle.msbt", "Complete")}
# The expressions of every plan's own that Darunia's son's entries for the Fire quest complete ask: each holds while
# the entry's own flag and his door's flag both do.
SON_EXPRESSIONS = [{"name": f"Kaepora_{flag.removesuffix('_Exp')}_AND_DoorOpen_Exp",
                    "all_of": [flag, "SageOfFire_Step02_DoorOpen"]}
                   for flag in ("SageOfFire_IsCompleted_Exp", "SageOfFire_FromCrater", "SageOfFire_FromCrater_FarJr",
                                "SageOfFire_FromDeathMt", "SageOfFire_FromDeathMt2")]
# Where Link can hold the Gerudo Pass apart from the rescue, the gatekeeper's question whether the quest is past the
# desert asks her talked flag instead, through an expression of the plan's own.
GATEKEEPER_EXPRESSION = {"name": "Kaepora_HaveTalked_Special_Npc_Gerudo_006_Talk_Event8_Exp",
                         "all_of": ["HaveTalked_Special.Npc_Gerudo_006_Talk_Event8"]}
# King Zora's ice in the domain an adult sees once the Water quest is complete stands there until his thaw has played,
# in every seed.
# The area at the top of the vine climb, which stands only for a Link whose save says he got the Weird Egg while Malon's
# place is shuffled.
VINE_HATCH = {"file": "Banc/HyruleCastle/HyruleCastle_Static.bcett.byml.zs", "hash": "4190489777303842820",
              "flag": "IsGet.Item_WeirdEgg"}
KING_ZORA_ICE = {"file": "Banc/ZoraDomain/ZoraDomain_Adult_Alternative_Static.bcett.byml.zs",
                 "hash": "3341274640047764997", "flag": "HavePlayedEvent.SageOfWater_KingZora_IsMelted_Ice",
                 "replaces": "SageOfWater_IsCompleted_Exp"}
# The seven invisible walls at Zora's River's boulders stand in neither river in every seed: in the adult's river only
# for a child, in the child's only for an adult. They stand while both boulders are whole and the Water quest is below
# Step03, and SoH lets an adult by with nothing and a child down the river with the Bronze Scale.
ADULT_RIVER_WALLS = [{"file": "Banc/ZoraRiver/ZoraRiver_Adult_Static.bcett.byml.zs", "hash": hash,
                      "flag": "Sequence_IsChildhood"}
                     for hash in ("7850395794748438732", "13781426553798151043", "7982339630050931435",
                                  "14077907143773739344", "9371429508151251838", "11266001672277786960",
                                  "4565321854739336115")]
CHILD_RIVER_WALLS = [{"file": "Banc/ZoraRiver/ZoraRiver_Child_Static.bcett.byml.zs", "hash": hash,
                      "flag": "Sequence_IsChildhood", "negated": True}
                     for hash in ("8855423962460166888", "2863011381430310501", "4942866467657729468",
                                  "12374977777450469396", "15623121253783701078", "14519305071033520687",
                                  "1671256346243721333")]
RIVER_WALLS = ADULT_RIVER_WALLS + CHILD_RIVER_WALLS
# The invisible wall around the Hookshot target above the Water Temple's gate stands for no adult in every seed. It
# stands while the Water quest is not past Step03, and from outside the temple only Sheik's lesson in the Ice Cavern
# takes the quest past it. SoH's lock waits for the Hookshot alone.
WATER_TEMPLE_LOCK_WALL = {"file": "Banc/HyruleField/HyruleField_Adult_Dynamic.bcett.byml.zs",
                          "hash": "2935529029587700987", "flag": "AllSage_IsAfter_Ready_Exp",
                          "replaces": "SageOfWater_IsAfter_Step03_Exp"}
# The invisible wall that stops the hook in front of the vines on Lake Hylia's big tree stands for no adult in every
# seed. It stands until the Water Temple Longshot Chest is opened, whatever the chest holds. SoH gives the tree's
# Gold Skulltula to an adult with the Longshot.
HYLIA_TREE_WALL = {"file": "Banc/HyruleField/HyruleField_Adult_Dynamic.bcett.byml.zs",
                   "hash": "9829790505452123995", "flag": "AllSage_IsAfter_Ready_Exp",
                   "replaces": "WaterTemple_Room07_00"}
EVERY_PLANS_PRESENCES = [KING_ZORA_ICE] + RIVER_WALLS + [WATER_TEMPLE_LOCK_WALL, HYLIA_TREE_WALL]
# In every seed that shuffles the songs, or lets the Gerudo Pass come apart from the rescue, the Desert Colossus's way
# into the Wasteland stands only once the fortress's gate is open, and the Spirit Temple's front entrance only once the
# carpenters are free, in both ages' files.
COLOSSUS_GATES = [{"file": f"Banc/DesertColossus/DesertColossus_{age}_Static.bcett.byml.zs", "hash": hash, "flag": flag}
                  for age, hash, flag in (("Adult", "12141577802165947392", "Gerudo_phantomdesert_gate"),
                                          ("Adult", "13187812046230253833", "SageOfSpirit_IsAfter_Step01_Exp"),
                                          ("Child", "18409754566529742762", "Gerudo_phantomdesert_gate"),
                                          ("Child", "15448624735210695325", "SageOfSpirit_IsAfter_Step01_Exp"))]
# With the temple open before the desert, or the pass before the rescue, the gatekeeper's first talk writes no Step02.
SPIRIT_STEPS_KEPT = [{"flow": "Event/EventFlow/Npc_Gerudo_006.bfevfl.zs", "event": "Event6", "next": "Event59"}]
# Where Link can hold the Gerudo Pass apart from the rescue, the Gerudo ask the pass where the game asks the rescue (read
# from the game's files). The Light sage's quest, which nothing else reads, moves on from Ready once Link holds the pass.
SPIRIT_QUEST = "Work/Challenge/SageOfSpirit.game__challenge__Challenge.gyml"
RESCUED = "SageOfSpirit_IsAfter_Step01_Exp"
PASS_HELD = "Kaepora_GerudoPass_Exp"
LIGHT_FOLLOWS_THE_PASS = [{"quest": "SageOfLight", "step": "Ready", "flag": "IsGet.Item_Token_Gerudo"}]
# The guards outside, in rooms 2, 5 and 6, the archery attendant, the gatekeeper and her partner on the wall.
GERUDO_STEP_MODULES = [f"Logic/{name}.logic.module.ainb" for name in (
    "GerudoFortress_Level_Exterior_01_a401", "GerudoFortress_Level_Room_02_5d06", "GerudoFortress_Level_Room_05_ee1c",
    "GerudoFortress_Level_Room_06_ade9", "MiniGame_HorsebackArchery_8380", "GerudoFortress_Common_1d80",
    "GerudoFortress_Common_178b")]
# Room 6's jail door and its Gerudo once Link is accepted, and the schedules of the Gerudo who guard or talk once he is.
GERUDO_EXPRESSION_FILES = [
    "Logic/GerudoFortress_Level_Room_06_ade9.logic.module.ainb",
    "Logic/GerudoFortress_Level_Room_06_1561.logic.module.ainb",
    *(f"Component/AIScheduleParam/Npc_Gerudo_{number}.game__component__AIScheduleParam.bgyml"
      for number in ("003_Adult", "004", "006", "007", "009", "010", "011", "012", "013", "014", "015", "016", "017",
                     "018"))]
GERUDO_MODULE_TEXTS = [{"file": file, "from": old, "to": new} for file in GERUDO_STEP_MODULES
                       for old, new in ((SPIRIT_QUEST, "Work/Challenge/SageOfLight.game__challenge__Challenge.gyml"),
                                        ("Step01", "Ready"))] + [
    {"file": file, "from": RESCUED, "to": PASS_HELD} for file in GERUDO_EXPRESSION_FILES]
# The archery attendant's schedule at the archery's Ready step, which has no talk until Link is accepted.
GERUDO_PACK_TEXTS = [{"pack": "Pack/AIScheduleParam.pack.zs",
                      "member": "Component/AIScheduleParam/Minigame_HorsebackArchery_Ready_Npc_Gerudo_008"
                                ".game__component__AIScheduleParam.bgyml",
                      "from": RESCUED, "to": PASS_HELD}]
# The catch's questions, the jail scene's and a room 2 guard's balloon.
GERUDO_QUESTIONS = [{"flow": f"Event/EventFlow/{flow}.bfevfl.zs", "event": event, "param": "GameDataName",
                     "text": PASS_HELD}
                    for flow, event in (("SageOfSpirit", "Event99"), ("SageOfSpirit", "Event123"),
                                        ("SageOfSpirit", "Event389"), ("Dm_Gerudo_0010", "Event40"),
                                        ("Dm_Gerudo_0010", "Event93"), ("Npc_Gerudo_013", "Event20"))]
# The pass, and the game's expressions that join the rescue with another value, each with the pass in its place.
GERUDO_EXPRESSIONS = [
    {"name": PASS_HELD, "all_of": ["IsGet.Item_Token_Gerudo"]},
    {"name": "GerudoFortress_GoToPrison_AND_Step01_Exp", "all_of": ["GerudoFortress_GoToPrison"],
     "none_of": ["IsGet.Item_Token_Gerudo"], "redefines": True},
    {"name": "NPC_Gerudo_005_HaveNotFirstTalk", "all_of": ["IsGet.Item_Token_Gerudo"],
     "none_of": ["GerudoFortress_IsAfterFirstTalk_Npc_Gerudo_005"], "redefines": True},
    {"name": "GerudoFortress_Npc_Gerudo_018_LookPrison_After_Step01",
     "all_of": ["GerudoFortress_NPCGerudo018_LookPrison", "IsGet.Item_Token_Gerudo"], "redefines": True}]
# The first pull's last scene goes on past its write of the Light sage's quest complete.
FIRST_PULL_LEAVES_THE_LIGHT_QUEST = {"flow": "Event/EventFlow/AllSage.bfevfl.zs", "event": "Event153",
                                     "next": "Event18"}


def pass_edits(plan):
    return {"forced_steps": plan.get("forced_steps", []),
            "module_texts": [text for text in plan["module_texts"] if text["from"] in (SPIRIT_QUEST, "Step01", RESCUED)],
            "pack_texts": plan.get("pack_texts", []),
            "event_texts": [text for text in plan["event_texts"] if text["text"] == PASS_HELD],
            "expressions": [expression for expression in plan["expressions"]
                            if expression in GERUDO_EXPRESSIONS],
            "event_nexts": [next_event for next_event in plan["event_nexts"]
                            if next_event == FIRST_PULL_LEAVES_THE_LIGHT_QUEST]}


GERUDO_FOLLOW_THE_PASS = {"forced_steps": LIGHT_FOLLOWS_THE_PASS, "module_texts": GERUDO_MODULE_TEXTS,
                          "pack_texts": GERUDO_PACK_TEXTS, "event_texts": GERUDO_QUESTIONS,
                          "expressions": GERUDO_EXPRESSIONS, "event_nexts": [FIRST_PULL_LEAVES_THE_LIGHT_QUEST]}
GERUDO_FOLLOW_THE_RESCUE = {kind: [] for kind in GERUDO_FOLLOW_THE_PASS}
# The windmill man starts his lesson while it has not played, and the Bolero's scene marks itself played, not the
# Bolero known, in every seed that shuffles the songs.
SONG_FIXES = [
    {"flow": "Event/EventFlow/Npc_Hylia_009_Adult.bfevfl.zs", "event": "Event17", "param": "GameDataName",
     "text": "HavePlayedEvent.Dm_MelodyGet_Storm"},
    {"flow": "Event/EventFlow/Npc_Hylia_009_Adult.bfevfl.zs", "event": "Event69", "param": "GameDataName",
     "text": "HavePlayedEvent.Dm_MelodyGet_Storm"},
    {"flow": "Event/EventFlow/Dm_MelodyGet_Fire.bfevfl.zs", "event": "Event1", "param": "GameDataName",
     "text": "HavePlayedEvent.Dm_MelodyGet_Fire"}]
# What a seed can start with, by the game's names, and the actor a new game holds for each.
START_ITEMS = {"Kokiri Sword": "Weapon_Sword_Kokiri", "Deku Shield": "Weapon_Shield_Deku",
               "Hylian Shield": "Weapon_Shield_Hylian", "Mirror Shield": "Weapon_Shield_Mirror",
               "Iron Boots": "Armor_Adult_HeavyBoot", "Hover Boots": "Armor_Adult_HoverBoot",
               "Goron Tunic": "Armor_Adult_Goron", "Zora Tunic": "Armor_Adult_Zora", "Megaton Hammer": "Item_Hammer",
               "Boomerang": "Item_Boomerang"}
# The shuffled chest copies a started item leaves out of the pool. Every Deku Shield stays, as in SoH's pool.
START_COPIES = {"Kokiri Sword": "Item_Sword_Kokiri", "Hylian Shield": "TBox_Shield_Hylian",
                "Mirror Shield": "Item_Shield_Mirror", "Iron Boots": "Item_HeavyBoot", "Hover Boots": "Item_HoverBoot",
                "Megaton Hammer": "Item_Hammer", "Boomerang": "Item_Boomerang"}
START_STEPS = {
    "Fairy Slingshot (50 seeds)": ["Weapon_Range_SlingShot", "Item_BulletBag_Medium", "Item_BulletBag_Large"],
    "Fairy Bow (50 arrows)": ["Weapon_Range_Bow", "Item_Quiver_Medium", "Item_Quiver_Large"],
    "Bomb Bag (40 bombs)": ["Item_BombBag_Small", "Item_BombBag_Medium", "Item_BombBag_Large"],
    "Longshot": ["Item_Hookshot", "Item_Longshot"],
    "Golden Gauntlets": ["Armor_Child_Gauntlet_Goron", "Armor_Adult_Gauntlet_Silver",
                         "Armor_Adult_Gauntlet_Gold"],
    "Golden Scale": ["Item_Scale_Silver", "Item_Scale_Gold"],
    "Giant's Wallet": ["Item_Wallet_Medium", "Item_Wallet_Large"],
    "Deku Sticks (30)": ["Item_DekuStick", "Item_StickBag_Medium", "Item_StickBag_Large"],
    "Deku Nuts (40)": ["Item_DekuNut", "Item_NutBag_Medium", "Item_NutBag_Large"],
    "Fairy Ocarina": ["Item_Ocarina_Fairy"],
}
STRENGTH_STEPS = {"Item_Gauntlet_Goron": 1, "Item_Gauntlet_Silver": 2, "Item_Gauntlet_Gold": 3}
STARTED_STRENGTH = {"Goron Bracelet": 1, "Silver Gauntlets": 2, "Golden Gauntlets": 3}
# The Silver Gauntlets' chest stands in the Desert Colossus, so every seed shuffles it.
KEPT_STRENGTH = {"GC Darunias Joy": ("Item_Gauntlet_Goron", "Gifts", "Story gifts"),
                 "Ganon's Castle Shadow Trial Golden Gauntlets Chest": ("Item_Gauntlet_Gold", "Shuffled dungeons",
                                                                        "Inside Ganondorf's Castle")}
# The items that shuffled places name for those steps: chests, and with gifts shuffled Darunia's bracelet, the scales,
# the wallets, the bigger and biggest bags and Saria's Fairy Ocarina.
STEP_COPIES = ["Item_Range_SlingShot", "Item_Range_Bow", "Item_BombBag_Small", "Item_Hookshot", "Item_Longshot",
               "Item_Gauntlet_Goron", "Item_Gauntlet_Silver", "Item_Gauntlet_Gold", "Item_Scale_Silver",
               "Item_Scale_Gold", "Item_Wallet_Medium", "Item_Wallet_Large", "Item_BulletBag_Medium",
               "Item_BulletBag_Large", "Item_Quiver_Medium", "Item_Quiver_Large", "Item_BombBag_Medium",
               "Item_BombBag_Large", "Item_StickBag_Medium", "Item_StickBag_Large", "Item_NutBag_Medium",
               "Item_NutBag_Large", "Item_Ocarina_Fairy"]
# More items of one step, in the list's order, by the game's names: the actor a new game holds, the item its usual
# place names, and that place, which the default groups shuffle with the Gerudo Pass, Malon's Egg and Zelda's Letter.
START_ITEMS_FROM_PLACES = {
    "Biggoron Sword": ("Weapon_Sword_Biggoron", "Item_Sword_Biggoron", "DMT Trade Claim Check"),
    "Din's Fire": ("Item_DinFire", "Item_DinFire", "DMT Great Fairy Din's Fire"),
    "Farore's Wind": ("Item_FaroreWind", "Item_FaroreWind", "ZF Great Fairy Reward"),
    "Nayru's Love": ("Item_NayruLove", "Item_NayruLove", "Colossus Great Fairy Reward"),
    "Fire Arrow": ("Item_Arrow_Fire", "Item_Arrow_Fire", "LH Sun"),
    "Ice Arrow": ("Item_Arrow_Ice", "Item_Arrow_Ice", "Gerudo Training Ground Maze Path Final Chest"),
    "Light Arrow": ("Item_Arrow_Light", "Item_Arrow_Light", "Market ToT Light Arrow Cutscene"),
    "Lenses of Truth": ("Armor_GlassTruth", "Item_GlassTruth", "Bottom of the Well Lens of Truth Chest"),
    "Echo Gem": ("Item_AgonyStone", "Item_AgonyStone", "Kak 20 Gold Skulltula Reward"),
    "Gerudo Pass": ("Item_Token_Gerudo", "Item_Token_Gerudo", "GF Freed All Carpenters"),
    "Ruto's Letter": ("Item_Bottle_Letter", "Item_Bottle_Letter", "LH Underwater Item"),
    "Weird Egg": ("Item_WeirdEgg", "Item_WeirdEgg", "HC Malon Egg"),
    "Zelda's Letter": ("Item_ZeldaLetter", "Item_ZeldaLetter", "HC Zeldas Letter"),
    "Biggoron Receipt": ("Item_ClaimCheck", "Item_ClaimCheck", "Kak Anju as Adult"),
}
GROUPS_STARTED_ITEMS_NEED = {"Weird Egg": "Malon's Egg", "Zelda's Letter": "Zelda's Letter",
                             "Biggoron Receipt": "Biggoron Quest"}
# The songs a seed can start with, in the game's order, by the game's names, and the actor a new game knows for each.
START_SONGS = {"Zelda's Lullaby": "Item_Melody_ZeldaLullaby", "Epona's Song": "Item_Melody_EponaSong",
               "Saria's Song": "Item_Melody_SariaSong", "Sun's Song": "Item_Melody_SunSong",
               "Song of Time": "Item_Melody_TimeSong", "Song of Storms": "Item_Melody_StormSong",
               "Minuet of the Forest": "Item_Melody_ForestMinuet", "Bolero of Fire": "Item_Melody_FireBolero",
               "Serenade of Water": "Item_Melody_WaterSerenade", "Requiem of Spirit": "Item_Melody_SpiritRequiem",
               "Nocturne of Shadow": "Item_Melody_ShadowNocturne", "Prelude of Light": "Item_Melody_LightPrelude"}
MAP_DUNGEONS = ["InsideTheDekuTree", "DodongoCavern", "InsideJabuJabuBelly", "ForestTemple", "FireTemple", "WaterTemple",
                "ShadowTemple", "SpiritTemple", "BottomOfTheWell", "IceCavern"]
SMALL_KEY_DOORS = [
    "1163369963105284964", "2293725469462648563", "3225055400115517869", "5481916789431949409", "17124821462463640959",
    "530640766699404174", "8886594954069367001", "8924322743887267313", "17520323088057735070",
    "17586687124735290487", "17649976694470179290", "18033163985131850496",
    "8936252369722474095", "14915175233807466033", "15319553007255647544",
    "3785621893886752067", "7859741725793759796", "14964409186081456860", "15639855627873906140",
    "17286348970163505298",
    "1239725692126790626", "1598277279179137240", "5866554311248263901", "8208400900970984454",
    "14562151304140999752",
    "3180753716225647997", "15964434394101837654",
    "1782957447756991766", "4054769999674403462", "4861722785202029276", "9161635131903213609",
    "11215020957634035781", "11279749999185960905", "13610050855796186379", "13961115460808423078",
    "16099041652987252990",
    "2559901135200913892"]
BOSS_KEY_DUNGEONS = ["ForestTemple", "FireTemple", "WaterTemple", "ShadowTemple", "SpiritTemple", "InsideGanonCastle"]
SMALL_KEY_DUNGEONS = [*BOSS_KEY_DUNGEONS, "BottomOfTheWell", "GerudoTrainingGround"]
KEYS = {"Item_Dungeon_SmallKey", "Item_Dungeon_BossKey"}
MAPS_AND_COMPASSES = {"Item_Dungeon_Map", "Item_Dungeon_Compass"}
MAPS_IN_ANY_DUNGEON = {"Maps and compasses": "Any dungeon"}
MAPS_IN_THE_OVERWORLD = {"Maps and compasses": "Overworld"}
MAPS_ANYWHERE = {"Maps and compasses": "Anywhere"}
BOSS_KEYS_ANYWHERE = {"Boss keys": "Anywhere", "Ganon's boss key": "Anywhere"}
SMALL_KEYS_IN_ANY_DUNGEON = {"Small keys": "Any dungeon"}
SMALL_KEYS_IN_THE_OVERWORLD = {"Small keys": "Overworld"}
SMALL_KEYS_ANYWHERE = {"Small keys": "Anywhere"}
ANY_KEY_FITS_ANY_LOCK = {"Small keys": "Any key fits any lock (experimental)"}
SMALL_KEY = "Item_Dungeon_SmallKey"
# The thieves' keys of the Gerudo Fortress, each where the game has it, by the cell it opens.
THIEVES_KEYS = ["GF 1 Torch Carpenter", "GF Double Cell Carpenter", "GF Dead End Carpenter", "GF Steep Slope Carpenter"]
FORTRESS_FREE = {"Gerudo Fortress": "Free"}
FORTRESS_FAST = {"Gerudo Fortress": "Fast"}
PASS_SHUFFLED = {"Gifts": DEFAULT_SETTINGS["Gifts"] + ["Gerudo Pass"]}
CARPENTERS = [("013", "3863558049542520938", 1), ("014", "12201947902126135747", 2),
              ("015", "13654920463841843247", 3), ("016", "13796324535605592497", 4)]


def start_values_freeing(carpenters):
    values = {"GerudoFortress_Meet_FourCarpenter_NumOfCarpenterHelped": len(carpenters),
              "GerudoFortress_Meet_FourCarpenter_NumOfCarpenterHelped_02": len(CARPENTERS) - len(carpenters)}
    for number, shutter, thief_key in carpenters:
        values |= {f"GerudoFortress_Saved_Npc_Hylia_{number}_Adult": True,
                   f"GerudoFortress_DestroyGerudoThief_Npc_Hylia_{number}_Adult": True,
                   f"GerudoFortress_Npc_Hylia_{number}_Adult_IsCallingHelp": False,
                   f"IsGet_SmallKey_GerudoFortress.SmallKey{thief_key:02}": True,
                   f"IsChainLockDoorOpen.{shutter}": True}
    return values


FREE_FORTRESS_START = start_values_freeing(CARPENTERS) | {
    "Step_SageOfSpirit": {"choice": "Step02"}, "GerudoValley_Npc_Hylia_012_Adult_GarudoIntroduce": True,
    "HavePlayedEvent.Dm_Gerudo_0023": True}
# Every kind of holder in the shuffle: Gold Skulltulas, cows, the ocarinas, the rewards' places and song places among
# them.
EVERY_HOLDER = {"Gold Skulltulas": "All", "Gifts": DEFAULT_SETTINGS["Gifts"] + ["Cows", "Ocarinas"],
                "Dungeon rewards": "Shuffled"}
# Three songs started, which leave their places to the pool.
SONGS_STARTED = {"Start with": ["Sun's Song", "Song of Time", "Song of Storms"]}
# The parameters by which a gift names its item that a map or compass named for its dungeon was seen given by, counted
# and shown in Link's hands.
SEEN_GIFT_PARAMS = {"ActorName", "TakenRewardActor"}
# Seeds that show each choice's case.
ANY_DUNGEON_SEED, OVERWORLD_SEED, ANYWHERE_SEED = "1", "1", "1"
BOSS_KEYS_IN_ANY_DUNGEON_SEED, BOSS_KEYS_IN_THE_OVERWORLD_SEED, BOSS_KEYS_ANYWHERE_SEED = "1", "1", "1"
SMALL_KEYS_IN_ANY_DUNGEON_SEED, SMALL_KEYS_IN_THE_OVERWORLD_SEED, SMALL_KEYS_ANYWHERE_SEED = "1", "1", "1"
# Seeds whose stones name Ganon's boss key with only its own row at Anywhere.
GANONS_KEY_HINTED_SEEDS = ["3", "18", "20"]
GANON_IN_REACH_AT_THE_START = {"Ganon's boss key": "Not needed", "Rainbow Bridge": "Always open",
                               "Ganon's trials": "None", "Door of Time": "Open", "Kokiri Forest": "Open",
                               "Start with": ["Light Arrow", "Fairy Bow (30 arrows)", "Gift of Improved Spin",
                                              "Longshot", "Golden Gauntlets", "Megaton Hammer", "Bomb Bag (20 bombs)",
                                              "Hover Boots"]}
ALL_CHECKS_REACHABLE = {"All checks reachable": "On"}
# Songs anywhere can put a warp song in the forest, which then must be open.
EVERY_PLACE_SHUFFLED = {"Gifts": DEFAULT_SETTINGS["Gifts"] + ["100 Gold Skulltulas", "Gerudo Pass", "Malon's Egg",
                                                             "Zelda's Letter", "Ocarinas", "Cows"],
                        "Shop goods": "Seven per shop shuffled", "Gold Skulltulas": "All", "Songs": "Anywhere",
                        "Dungeon rewards": "Shuffled", "Kokiri Sword": "Shuffled", "Kokiri Forest": "Open"}

STONES = {row["label"]: row["location"] for row in read_tsv("stones.tsv")}
PLACE_BY_AREA_PREFIX = {row["area"]: row["says"] for row in read_tsv("places.tsv")}
# Every place of the remake's tables, shuffled or kept as the game has it.
EVERY_PLACE = {row["location"] for table in (read_tsv("chests.tsv"), SHOP_SLOTS, GIFT_SITES, REWARD_SITES, SKULLTULAS,
                                             LOOSE_ITEMS, SONG_PLACES) for row in table}
DUNGEON_PLACES = {"Deku Tree", "Dodongos Cavern", "Jabu Jabus Belly", "Forest Temple", "Fire Temple", "Water Temple",
                  "Shadow Temple", "Spirit Temple", "Bottom of the Well", "Ice Cavern", "Gerudo Training Ground",
                  "Ganon's Castle"}
# Each map and compass by the spoiler log's name, with the area of its own dungeon: the area whose name its name ends in
# but for its last word, as "Great Deku Tree Map" is the Deku Tree's.
MAP_AND_COMPASS_HOMES = {
    item: next(area for area in DUNGEON_PLACES
               if re.sub("[^a-z]", "", item.rsplit(" ", 1)[0].lower()).endswith(re.sub("[^a-z]", "", area.lower())))
    for remake, item in ITEM_PAIRS if remake in MAPS_AND_COMPASSES}
ITEM_NAMES = {row["remake_item"]: f"{row['article']} {row['name']}".strip() for row in read_tsv("item_names.tsv")}
# A hint names a map, a compass or a boss key named for its dungeon as its get line does, with the dungeon as the game's
# sentences name it.
ITEM_NAMES |= {f"{kind}_{row['label']}": f"the {word} for {row['says']}" for row in read_tsv("places.tsv")
               for kind, word, dungeons in (("Map", "dungeon map", MAP_DUNGEONS), ("Compass", "compass", MAP_DUNGEONS),
                                            ("BossKey", "boss key", BOSS_KEY_DUNGEONS))
               if row["label"] in dungeons}
# The boss keys by the spoiler log's name, with the area of their own dungeon.
BOSS_KEY_HOMES = {item: item.removesuffix(" Boss Key") for remake, item in ITEM_PAIRS
                  if remake == "Item_Dungeon_BossKey"}
# A hint names a small key named for its dungeon as its get line does.
ITEM_NAMES |= {f"SmallKey_{row['label']}": f"a small key for {row['says']}" for row in read_tsv("places.tsv")
               if row["label"] in SMALL_KEY_DUNGEONS}
# The small keys by the spoiler log's name, with the area of their own dungeon: the one whose name ends in the key's name
# but for "Small Key", as "Training Ground Small Key" is the Gerudo Training Ground's.
SMALL_KEY_HOMES = {
    item: next(area for area in DUNGEON_PLACES
               if re.sub("[^a-z]", "", area.lower()).endswith(re.sub("[^a-z]", "", item.lower()[:-len(" small key")])))
    for remake, item in ITEM_PAIRS if remake == "Item_Dungeon_SmallKey"}
# Every small key of the pool with the chests and loose spots shuffled, by its dungeon's area.
SMALL_KEYS = collections.Counter(next(area for area in DUNGEON_PLACES if row["location"].startswith(area + " "))
                                 for row in SHUFFLED + LOOSE_ITEMS if row["item"] == "Item_Dungeon_SmallKey")
# A dungeon's folder by its area.
DUNGEON_FOLDERS = {row["area"]: row["label"] for row in read_tsv("places.tsv") if row["area"] in DUNGEON_PLACES}
CHEST_SENTENCES = {row["location"]: row["sentence"] for row in read_tsv("chest_hints.tsv")}
JUNK = [row["hint"] for row in read_tsv("junk_hints.tsv")]
PRIZE_LINES = read_tsv("prize_lines.tsv")
CHARACTER_HINTS = read_tsv("character_hints.tsv")
RULE_LINES = collections.defaultdict(dict)
for rule in read_tsv("rule_lines.tsv"):
    RULE_LINES[rule["setting"]][rule["choice"]] = rule["line"]
# What a place a line names gives in the game, as a hint names it.
OWN_NAMES = ({row["location"]: ITEM_NAMES[row["item"]] for row in GIFT_SITES}
             | {row["location"]: ITEM_NAMES[row["song"]] for row in SONG_PLACES})
ALTAR_FLOW = "Event/EventFlow/DoorOfTime.bfevfl.zs"
# The edits a plan carries for the characters' hints: the altar's question that asks the age, and the events that show
# the hints that are copies of the game's messages; the altar's camera on to that question, and Navi's line after the
# adult's sign left out.
HINT_TEXTS = [{"flow": ALTAR_FLOW, "event": "Event41", "param": "GameDataName", "text": "Sequence_IsChildhood"}] + [
    {"flow": flow, "event": event, "param": param, "text": row["file"].removesuffix(".msbt") + ":" + row["label"]}
    for row in CHARACTER_HINTS if row["shown_at"] for flow, event, param in [row["shown_at"].split(":")]]
HINT_NEXTS = [{"flow": ALTAR_FLOW, "event": "Event172", "next": "Event41"},
              {"flow": ALTAR_FLOW, "event": "Event35", "next": None}]
SHEIK_HINT = "Market Ocarina of Time Hint"
SARIA_HINT = "KF Saria Ocarina Hint"
CHILD_ALTAR, ADULT_ALTAR = "Market ToT Child Altar Hint", "Market ToT Adult Altar Hint"
DIARY = "EventFlowMsg/Diary_Hylia_Dampe_Adult.msbt"
DIARY_HINT = "Graveyard Diary Hint"
GANONDORF_HINT = "Ganon's Castle Ganondorf Hint"
# The message files of characters whose lines name the prizes of shuffled places: those of the minigames, the House of
# Skulltula's sons, adult Anju, Talon and Dampé's digging tour, and those a search of every English message found.
RETOLD = {f"EventFlowMsg/{name}.msbt" for name in (
    "Npc_Hylia_067_Shop_Child", "Npc_Hylia_019_Shop_Child", "Npc_Hylia_019_Shop_Adult", "MiniGame_Diving",
    "MiniGame_Fishing", "Npc_Goron_006_Child", "Npc_Goron_012_Child", "SageOfFire", "Npc_Goron_DaruniaJr_Adult",
    "Npc_Hylia_029", "Npc_Hylia_028", "Npc_Hylia_027", "Npc_Hylia_026", "Npc_Hylia_049_Adult",
    "Npc_Hylia_Talon_Child", "Npc_Hylia_Dampe_001", "BottomOfTheWell", "Dm_DesertColossus_0025", "Dm_Ending_0000",
    "Dm_FairyFountain_Courage", "Dm_FairyFountain_Din", "Dm_FairyFountain_Frore", "Dm_FairyFountain_Nayru",
    "Dm_FairyFountain_Power", "Dm_FairyFountain_Wisdom", "Dm_Gerudo_0025", "Dm_HrlCastle_0050", "Dm_HrlField_0020",
    "Dm_Kokiri_0150", "Dm_LostWood_0010", "Dm_MelodyGet_Fire", "Dm_MelodyGet_Forest", "Dm_MelodyGet_Saria",
    "Dm_MelodyGet_Shadow", "Dm_MelodyGet_Shine", "Dm_MelodyGet_Spilit", "Dm_MelodyGet_Time", "Dm_MelodyGet_Water",
    "Dm_MelodyGet_Zelda", "Dm_SY_Ocarina", "Dm_TimeTemple_0120", "Dm_TimeTemple_0125", "Enemy_Event",
    "Get_StoneOfFire", "MiniGame_HorseRace", "NaviChat", "Npc_Gerudo_004", "Npc_Gerudo_009", "Npc_Gerudo_012",
    "Npc_Goron_005_Child", "Npc_Goron_008_Adult", "Npc_Goron_010_Child", "Npc_Goron_011_Shop_Child",
    "Npc_Hylia_005_Adult", "Npc_Hylia_010_Child", "Npc_Hylia_Malon_Adult", "Npc_Hylia_Malon_Child",
    "Npc_Hylia_Zelda_Child", "Npc_Kokiri_010_Child", "Npc_Kokiri_Saria_Child_SacredForestMeadow",
    "Npc_Zora_002_Adult", "SageOfForest", "SageOfSpirit", "SageOfWater", "SignboardWood")}
# Every skip but the player's skippable scenes, so Ganondorf's scene plays before his fight.
SCENES_PLAYED = {"Skip": ["Opening movie", "Tutorial messages", "Saria's greeting"]}
# Rewards anywhere, and other choices of the three settings whose rules the altar tells.
ALTAR_SETTINGS = {"Dungeon rewards": "Shuffled", "Door of Time": "Song only", "Rainbow Bridge": "Medallions",
                  "Ganon's boss key": "Anywhere"}
OCARINAS = {"Gifts": DEFAULT_SETTINGS["Gifts"] + ["Ocarinas"]}
CHEST_GAME_PRIZE = "Market Treasure Chest Game Reward"
# The defaults with every group whose places a character names: the cows and the 100-token reward.
EVERY_HINTED_PLACE = {"Gifts": DEFAULT_SETTINGS["Gifts"] + ["100 Gold Skulltulas", "Cows"]}
# With every hint written: Sheik's, Saria's, the gatekeepers', and the altar's with the rewards anywhere.
EVERY_HINT = {"Gifts": EVERY_HINTED_PLACE["Gifts"] + ["Ocarinas", "Zelda's Letter", "Gerudo Pass"],
              "Door of Time": "Song only", "Dungeon rewards": "Shuffled"}
CHARACTER_PLACES_SEED = "1"
SHEIK_SEED = "1"
# At "Song only" a stone names one of the moat's two places beside Sheik's hint.
SHEIK_STONE_SEED = "7"
SARIA_SEED = "1"
ALTAR_SEED = "1"
# Dampé's grave holds no hookshot.
DIARY_SEED = "1"
GATE_GUARD_HINT = "Kak Gate Guard Hint"
KING_ZORA_HINT = "ZD King Zora Hint"
GERUDO_HINT = "GF Gerudo Hint"
LETTER_SHUFFLED = {"Gifts": DEFAULT_SETTINGS["Gifts"] + ["Zelda's Letter"]}
# With no hints from characters a stone names the place of Zelda's Letter.
GATE_GUARD_SEED = "12"
# With no hints from characters a stone names the place of Ruto's Letter.
KING_ZORA_SEED = "33"
# With no hints from characters a stone names the place of the Gerudo Pass.
GERUDO_SEED = "7"
# The tokens each House of Skulltula reward asks for. A cursed child hangs in the house only while Link holds fewer, and
# the father names his own reward only while Link does.
TOKENS_ASKED = {f"Kak {tokens} Gold Skulltula Reward": tokens for tokens in (10, 20, 30, 40, 50, 100)}
LENS_NEVER_NEEDED = {"Lens of Truth": "Never needed"}
FOREST_OPEN = {"Kokiri Forest": "Open"}
SWORD_SHUFFLED = {"Kokiri Sword": "Shuffled"}
# The Kokiri Sword lies at a House of Skulltula reward, which the father hands over to a Link who starts with 100 tokens.
SWORD_AT_A_TOKEN_REWARD_SEED = "44"
KEPT_BY_DEFAULT = {"KF Kokiri Sword Chest", "Ganon's Castle Tower Boss Key Chest"}
DOOR_MODULE = "Logic/Market_Common_f252.logic.module.ainb"
FIRST_PULL_MODULE = "Logic/Market_Child_Prefab_e700.logic.module.ainb"
DOOR_OF_TIME_QUEST = "Work/Challenge/DoorOfTime.game__challenge__Challenge.gyml"
ALL_SAGE_QUEST = "Work/Challenge/AllSage.game__challenge__Challenge.gyml"
FIRST_PULL_AT_READY = [{"file": FIRST_PULL_MODULE, "from": DOOR_OF_TIME_QUEST, "to": ALL_SAGE_QUEST},
                       {"file": FIRST_PULL_MODULE, "from": "Step06", "to": "Ready"}]
DOOR_OPEN = [{"file": DOOR_MODULE, "from": DOOR_OF_TIME_QUEST, "to": ALL_SAGE_QUEST},
             {"file": DOOR_MODULE, "from": "Step06", "to": "Ready"}, *FIRST_PULL_AT_READY]
# An adult start: the door open and the forest's exit open.
ADULT_START = {"Door of Time": "Open", "Kokiri Forest": "Closed Deku", "Age": "Adult"}
# A new game begins in the Chamber of Sages with Rauru's scene, which goes on past his two films to the move to the
# Temple of Time. That move starts the first pull's last scene, which goes on past Sheik's two films to standing Link by
# the pedestal.
FIRST_SCENE = "Work/Banc/GameBancParam/KokiriForest_Child.game__banc__GameBancParam.gyml"
ADULT_FIRST_SCENE = [{"file": f"Sequence/{name}.ainb", "from": FIRST_SCENE,
                      "to": FIRST_SCENE.replace("KokiriForest_Child", "SageRoom")}
                     for name in ("FormalSequence.root", "Title.module", "NormalTitle.module", "Opening.module")]
ADULT_FIRST_SCENE.append({"file": "Sequence/Opening.module.ainb", "from": "Opening_Introduction",
                          "to": "SageRoom_MeetRauru"})
PAST_RAURUS_FILMS = {"flow": "Event/EventFlow/DoorOfTime.bfevfl.zs", "event": "Event142", "next": "Event96"}
PAST_SHEIKS_FILMS = {"flow": "Event/EventFlow/AllSage.bfevfl.zs", "entry": "Market_Adult_AllSage_Start",
                     "event": "Event2"}
# Every skip but the opening movie.
OPENING_PLAYED = {"Skip": [skip for skip in SKIPS if skip != "Opening movie"]}
GREETING_PLAYED = {"Skip": [skip for skip in SKIPS if skip != "Saria's greeting"]}
# What the first pull and the films left out would have written.
ADULT_VALUES = {"Sequence_IsChildhood": False, "HavePlayedEvent.Dm_TimeTemple_0030": True,
                "HavePlayedEvent.Dm_TimeTemple_0040": True}
SOH_MAJOR_ITEMS = {"Boomerang", "Progressive Bow", "Progressive Slingshot", "Progressive Hookshot",
                   "Megaton Hammer", "Iron Boots", "Hover Boots", "Lens of Truth", "Strength Upgrade",
                   "Mirror Shield", "Kokiri Sword", "Progressive Bomb Bag", "Ice Arrows"}
BOX_LINES = 2
LINE_LENGTH = 65


def folder(path):
    return path.split("/")[1]


def without_skip(log):
    return log | {"settings": {key: value for key, value in log["settings"].items() if key != "Skip"}}


def held_before(log, number):
    """What Link holds as he starts a route's sphere: he follows the route sphere by sphere, holding what the spheres
    before gave him, and a shuffled location off the route, or in this sphere or a later one, holds nothing that
    counts. A shop slot keeps its price."""
    spheres = [list(steps) for steps in log["playthrough"].values()]
    route = {step for steps in spheres for step in steps}

    def nothing(location):
        placed = log["locations"].get(location)
        return {"item": "Green Rupee", "price": placed["price"]} if isinstance(placed, dict) else "Green Rupee"

    placed = [(location, item if location in route else nothing(location))
              for location, item in log["locations"].items()]
    return placed + [(step, nothing(step)) for sphere in spheres[number:] for step in sphere]


def without_version(log):
    """The spoiler log's text without the line of Kaepora's version, which changes with every release."""
    return re.sub(rb'^    "kaepora": ".*",\n', b"", log, count=1, flags=re.MULTILINE)


def shop_slot(row):
    return {"shopkeepers": [dict(zip(("actor", "goods_list"), cell.split(":")))
                            for cell in row["shopkeepers"].split(",")],
            "slot": int(row["slot"]),
            "shelves": [dict(zip(("file", "hash"), cell.split(":"))) for cell in row["shelves"].split(",")]}


def playthrough_steps(log):
    return {location: item for sphere in log["playthrough"].values() for location, item in sphere.items()}


def soh_area(location):
    """The SoH area of a location: the prefix of its name, or for a song place or a reward place, whose names name
    none, its area."""
    if location in SONG_PLACE_AREAS:
        return SONG_PLACE_AREAS[location]
    prefixes = [area for area in PLACE_BY_AREA_PREFIX if location.startswith(area + " ")]
    return max(prefixes, key=len) if prefixes else REWARD_AREAS.get(location)


def place_of(location):
    """Where the remake has a location: the place remake/skulltulas.tsv or remake/gifts.tsv gives one that stands
    elsewhere, or its SoH area."""
    return SKULLTULA_PLACES.get(location) or GIFT_PLACES.get(location) or soh_area(location)


def plain(text):
    text = re.sub(r"\{page\}|[\n^&]", " ", text).replace("@", "Link")
    return " ".join(re.sub(r"\{[^}]*\}|#", "", text).split())


def places_of(row):
    """The places a row of remake/prize_lines.tsv or remake/character_hints.tsv names, in the order of its slots."""
    return row["places"].split(",") if row["places"] else []


def filled(sentence, names):
    """The sentence with the names in its slots, the first in [[1]]."""
    return re.sub(r"\[\[(\d+)\]\]", lambda slot: names[int(slot[1]) - 1], sentence)


def sales(plan):
    """The plan's shop slots that sell an item, once."""
    return [entry for entry in plan["shops"] if "item" in entry]


def kept_goods(plan):
    """The plan's shop slots that sell the game's goods."""
    return [entry for entry in plan["shops"] if "goods" in entry]


def shop_rows(entries):
    """The shops.tsv row of each of the plan's shop slots given, in their order."""
    rows = {json.dumps(shop_slot(row), sort_keys=True): row for row in SHOP_SLOTS}
    return [rows[json.dumps({key: entry[key] for key in ("shopkeepers", "slot", "shelves")}, sort_keys=True)]
            for entry in entries]


def shop_of(row):
    return row["location"].rsplit(" Item ", 1)[0]


def gift_sites(plan, locations=GIFT_LOCATIONS):
    return [(locations[site], entry["text"]) for entry in plan["event_texts"]
            if (site := (entry["flow"], entry["event"], entry["param"])) in locations]


def reward_sites(plan):
    return gift_sites(plan, REWARD_LOCATIONS)


COWS = read_tsv("cows.tsv")
# Each cow's claim is Kaepora_Once_ and the lowest hash of its placed cows.
COW_CLAIMS = {f"Kaepora_Once_{min(int(placed.split('#')[1]) for placed in row['placements'].split(','))}": row["location"]
              for row in COWS}


def cow_gifts(plan):
    return {COW_CLAIMS[gate["claim"]]: gate["item"] for gate in plan["gates"]}


# How each shuffled place gives its item.
HOLDERS = ({row["location"]: "chest" for row in SHUFFLED} | {row["location"]: "loose spot" for row in LOOSE_ITEMS}
           | {row["location"]: "shelf" for row in SHOP_SLOTS}
           | {row["location"]: "Gold Skulltula" for row in SKULLTULAS}
           | {row["location"]: "gift" for row in GIFT_SITES} | {row["location"]: "cow" for row in COWS}
           | {row["location"]: "stone or medallion" for row in REWARD_SITES}
           | {row["location"]: "song place" for row in SONG_PLACES})


def placed_remake_items(spoiler, plan):
    rows = {row["hash"]: row["location"] for row in SHUFFLED}
    placed = {rows[entry["hash"]]: entry["drop_actor"] for entry in plan["chests"]}
    loose = {entry["hash"]: entry["item"] for entry in plan["loose_items"]}
    placed |= {row["location"]: loose.get(row["hash"], row["item"]) for row in LOOSE_ITEMS
               if row["location"] in spoiler["locations"]}
    placed |= {row["location"]: entry["item"] for row, entry in zip(shop_rows(sales(plan)), sales(plan))}
    lessons = {tuple(row["gift"].split(":")): row["location"] for row in SONG_PLACES}
    placed |= {lessons[text["flow"], text["event"]]: text["text"] for text in plan["event_texts"]
               if (text["flow"], text["event"]) in lessons}
    placed |= dict(gift_sites(plan)) | dict(reward_sites(plan)) | cow_gifts(plan)
    return placed | {SKULLTULA_AT[entry["hash"]]: entry["item"] for entry in plan["skulltulas"]}


def places_holding(spoiler, item):
    """The places of the seed that hold the item, by SoH's name, with the places the seed keeps, which hold their own."""
    places = [location for location, placed in spoiler["locations"].items() if spoiler_item(placed) == item]
    kept = [row["location"] for row in SHUFFLED + REWARD_SITES
            if row["location"] not in spoiler["locations"] and SOH_NAMES[row["item"]] == item]
    shelves = [row["location"] for row in SHOP_SLOTS
               if row["location"] not in spoiler["locations"] and GOODS_ITEMS.get(row["goods"]) == item]
    return places + kept + shelves


def adult_start(spoiler):
    return spoiler.get("age", spoiler["settings"]["Age"]) == "Adult"


def where(spoiler, location, item):
    """Where a hint names an item's place: its area, but Rauru's place by his room, and in an adult start, which hands
    over what it holds, a reward there as Link's already. None for another item there."""
    if location != "Gift from Rauru":
        return PLACE_BY_AREA_PREFIX[place_of(location)]
    if not adult_start(spoiler):
        return "the Chamber of Sages"
    return "already yours" if item in {SOH_NAMES[reward] for reward in REWARDS} else None


def told(settings):
    """The settings as the altar tells them: Ganon's boss key in its tower's chest where "Shuffled dungeons" leaves Ganon's
    Castle out, which keeps the castle's chests, unless it is given at the start."""
    if "Inside Ganondorf's Castle" in settings["Shuffled dungeons"] or settings["Ganon's boss key"] == "Not needed":
        return settings
    return settings | {"Ganon's boss key": "Vanilla"}


def ruled(sentence, spoiler):
    """The sentence with the seed's rule line for each setting a slot names, as [[Door of Time]]."""
    return re.sub(r"\[\[([^\]\d][^\]]*)\]\]", lambda slot: RULE_LINES[slot[1]][told(spoiler["settings"])[slot[1]]],
                  sentence)


def item_lines(row, spoiler):
    """What a row of remake/character_hints.tsv about items may say: where each item's place is, an item named again
    at another of its places, in any order. None where an item has too few places."""
    items = row["items"].split(",")
    choices = [[(item, order) for order in itertools.permutations(places_holding(spoiler, item), items.count(item))]
               for item in dict.fromkeys(items)]
    lines = set()
    for picked in itertools.product(*choices):
        orders = {item: iter(order) for item, order in picked}
        names = [where(spoiler, next(orders[item]), item) for item in items]
        if None not in names:
            lines.add(plain(filled(ruled(row["sentence"], spoiler), names)))
    return lines


def held_names(spoiler, plan):
    """Each place the seed shuffles, with the name a hint gives the item the seed places there."""
    return {location: ITEM_NAMES[item] for location, item in placed_remake_items(spoiler, plan).items()}


def in_a_dungeon(location):
    return soh_area(location) in DUNGEON_PLACES


def song_lessons(spoiler, placed=None):
    """The event texts and numbers a plan carries for its song places: each place's lesson takes the melody and the
    line of the song placed there, and its gift the song. A place that holds no song gives the item placed there, by
    its remake name in placed."""
    texts, numbers = [], []
    for place in SONG_PLACES:
        song = SONGS.get(spoiler["locations"][place["location"]])
        for event in place["examples"].split(",") if song else ():
            texts.append({"flow": place["lesson"], "event": event, "param": "MessageId", "text": song["line"]})
        flow, event = place["gift"].split(":")
        gift = song["song"] if song else placed[place["location"]]
        texts.append({"flow": flow, "event": event, "param": "ActorName", "text": gift})
        for event in place["examples"].split(",") + place["follows"].split(",") if song else ():
            numbers.append({"flow": place["lesson"], "event": event, "param": "MelodyType",
                            "value": int(song["melody"])})
    return texts, numbers


def lesson_cuts(locations):
    rows = [row for row in LESSON_CUTS if row["location"] in locations]
    return ([{"flow": row["flow"], "entry": row["from"], "event": row["to"]} for row in rows if row["kind"] == "entry"],
            [{"flow": row["flow"], "event": row["from"], "next": row["to"] or None} for row in rows
             if row["kind"] == "next"])


def spoiler_item(placed):
    """The item of a spoiler log's location, which for a shop slot comes with its price."""
    return placed["item"] if isinstance(placed, dict) else placed


class SeedgenTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(dir=".")
        self.addCleanup(self.tmp.cleanup)

    def run_seedgen(self, seed, settings=None):
        out = pathlib.Path(self.tmp.name) / seed
        out.mkdir(exist_ok=True)
        spoiler, plan = out / "spoiler.json", out / "plan.json"
        args = [] if settings is None else [json.dumps(settings)]
        result = subprocess.run([SEEDGEN, seed, spoiler, plan, *args], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        return spoiler.read_bytes(), plan.read_bytes()

    def generate(self, seed, settings=None):
        spoiler, plan = self.run_seedgen(seed, settings)
        return json.loads(spoiler), json.loads(plan)

    def assert_kept_in_place(self, kept, settings, seeds, *, on_route):
        rows = {row["hash"]: row for row in SHUFFLED}
        kept_locations = {row["location"] for row in kept}
        pool = collections.Counter(row["item"] for location, row in FIRST_ROWS.items()
                                   if location not in kept_locations)
        items = {row["location"]: row["item"] for row in kept}
        stepped = set()
        for seed in seeds:
            spoiler, plan = self.generate(seed, settings)
            planned = {rows[entry["hash"]]["location"]: entry["drop_actor"] for entry in plan["chests"]}
            self.assertFalse(kept_locations & planned.keys())
            self.assertFalse(kept_locations & spoiler["locations"].keys())
            self.assertEqual(collections.Counter(planned.values()), pool)
            for location, item in playthrough_steps(spoiler).items():
                if location in items:
                    self.assertIn((items[location], item), ITEM_PAIRS, location)
                    stepped.add(location)
        self.assertEqual(bool(stepped), on_route)

    def test_only_shuffled_chests_change(self):
        first, _ = self.generate("1", CHESTS_ALONE)
        second, _ = self.generate("2", CHESTS_ALONE)
        shuffled = {row["location"] for row in SHUFFLED}
        self.assertEqual(first["locations"].keys(), second["locations"].keys())
        self.assertLessEqual(shuffled, first["locations"].keys())
        # The log names an unshuffled location only where the playthrough steps on it.
        first_steps, second_steps = playthrough_steps(first), playthrough_steps(second)
        unshuffled = (first_steps.keys() & second_steps.keys()) - shuffled
        self.assertTrue(unshuffled)
        for location in unshuffled:
            self.assertEqual(first_steps[location], second_steps[location], location)
        self.assertTrue(any(first["locations"][name] != second["locations"][name] for name in shuffled))

    def test_plan_lists_each_shuffled_chest(self):
        _, plan = self.generate("3", CHESTS_ALONE)
        self.assertEqual(plan["seed"], "3")
        planned = {entry["hash"]: entry for entry in plan["chests"]}
        self.assertEqual(len(planned), len(plan["chests"]))
        self.assertEqual(planned.keys(), {row["hash"] for row in SHUFFLED})
        for row in SHUFFLED:
            self.assertEqual(planned[row["hash"]]["files"], row["files"].split(","))
        # A location whose chest the files keep twice writes its one item to both, so names count once per location.
        rows = {row["hash"]: row for row in SHUFFLED}
        by_location = {rows[entry["hash"]]["location"]: entry["drop_actor"] for entry in plan["chests"]}
        self.assertEqual(collections.Counter(by_location.values()), POOL)

    def test_plan_matches_spoiler(self):
        spoiler, plan = self.generate("4", CHESTS_ALONE)
        rows = {row["hash"]: row for row in SHUFFLED}
        for entry in plan["chests"]:
            location = rows[entry["hash"]]["location"]
            self.assertIn((entry["drop_actor"], spoiler["locations"][location]), ITEM_PAIRS, location)
        # A remake dungeon item names no dungeon, so it must stay in the dungeon it came from.
        dungeon_names = {name for name, _ in ITEM_PAIRS if sum(pair[0] == name for pair in ITEM_PAIRS) > 1}
        self.assertEqual(
            collections.Counter((folder(e["files"][0]), e["drop_actor"]) for e in plan["chests"]
                                if e["drop_actor"] in dungeon_names),
            collections.Counter((folder(row["files"]), row["item"]) for row in SHUFFLED
                                if row["item"] in dungeon_names))

    def test_spoiler_log_lists_the_shuffled_locations_and_the_route(self):
        spoiler, _ = self.generate("KAEPORA")
        self.assertEqual(list(spoiler), ["kaepora", "seed", "settings", "locations", "playthrough", "hints",
                                         "hints from characters"])
        self.assertEqual(spoiler["kaepora"], VERSION)
        self.assertEqual(spoiler["seed"], "KAEPORA")
        self.assertEqual(spoiler["settings"], DEFAULT_SETTINGS)
        self.assertEqual(list(spoiler["settings"]), list(DEFAULT_SETTINGS))
        # The chests come first, and a location whose chest the files keep twice is listed once.
        chests = list(dict.fromkeys(row["location"] for row in SHUFFLED if row["location"] not in KEPT_BY_DEFAULT))
        self.assertEqual(list(spoiler["locations"])[:len(chests)], chests)
        self.assertEqual(list(spoiler["playthrough"].values())[-1], {"Ganon": "Triforce"})

    def test_a_seed_with_no_settings_shuffles_what_sohs_default_seed_shuffles(self):
        # SoH's default seed shuffles every gift place but the carpenters' rescue, Malon's, Zelda's, the ocarinas' and
        # the 100-token reward, whose own settings start at Vanilla or off, the loose items, the songs among the song
        # places and the dungeon rewards among the places that hand one over. It leaves the Gold Skulltulas, the shops'
        # goods, the Kokiri Sword and Ganon's boss key where the game has them.
        spoiler, plan = self.generate("1")
        listed = spoiler["locations"].keys()
        kept_gifts = {row["location"] for row in GIFT_SITES
                      if row["group"] in ("Gerudo Pass", "Malon's Egg", "Zelda's Letter", "Ocarinas",
                                          "100 Gold Skulltulas")}
        self.assertLessEqual({row["location"] for row in GIFT_SITES} - kept_gifts, listed)
        self.assertLessEqual({row["location"] for row in LOOSE_ITEMS}, listed)
        self.assertLessEqual({row["location"] for row in SONG_PLACES}, listed)
        self.assertEqual(sorted(dict(reward_sites(plan)).values()), sorted(REWARDS))
        for kept in (kept_gifts, KEPT_BY_DEFAULT, {row["location"] for row in SKULLTULAS},
                     {row["location"] for row in SHOP_SLOTS}):
            self.assertFalse(kept & listed, kept)
        at = {row["hash"]: row["location"] for row in SHUFFLED}
        self.assertFalse(KEPT_BY_DEFAULT & {at[entry["hash"]] for entry in plan["chests"]})
        self.assertEqual((plan["skulltulas"], plan["shops"]), ([], []))

    def test_route_names_no_gold_skulltula_token(self):
        # Any ten tokens buy the same Skulltula House reward, so the route names no token.
        self.assertNotIn("Gold Skulltula Token", playthrough_steps(self.generate(FIXED_SEED)[0]).values())

    def test_route_takes_what_link_is_handed_over_what_he_buys(self):
        # The stored seed's route needs a Goron Tunic, which the rolling Goron gives adult Link. The Goron City shop sells
        # one for 600 rupees, which take both wallets the Skulltula House gives.
        steps = playthrough_steps(self.generate(FIXED_SEED, CHESTS_ALONE)[0])
        self.assertEqual(steps["GC Rolling Goron as Adult"], "Goron Tunic")
        self.assertNotIn("GC Shop Item 5", steps)
        self.assertNotIn("Kak 10 Gold Skulltula Reward", steps)
        self.assertNotIn("Kak 30 Gold Skulltula Reward", steps)

    def test_route_names_each_boss_before_the_steps_that_wait_for_it(self):
        # The game's gates wait for the bosses, not for their rewards. The stored seed's route takes the Ocarina of
        # Time, the Nocturne and the Light Arrows, so it names in an earlier sphere each boss their rules ask for.
        log, _ = self.generate(FIXED_SEED, CHESTS_ALONE)
        sphere = {step: number for number, steps in enumerate(log["playthrough"].values()) for step in steps}
        waits = {"HF Ocarina of Time Item": ("King Dodongo", "Barinade"),
                 "Song from Ocarina of Time": ("King Dodongo", "Barinade"),
                 "Sheik in Kakariko": ("Phantom Ganon", "Volvagia", "Morpha"),
                 "Market ToT Light Arrow Cutscene": ("Bongo Bongo", "Twinrova")}
        for step, bosses in waits.items():
            for boss in bosses:
                self.assertIn(boss, sphere, step)
                self.assertLess(sphere[boss], sphere[step], (boss, step))

    def test_with_all_dungeons_the_route_takes_every_boss_before_zelda(self):
        # Ganon's bridge follows Zelda's scene, which waits for every boss. So the route takes the eight bosses before
        # her scene, and her scene before any step past the bridge.
        for seed in map(str, range(660, 680)):
            log, _ = self.generate(seed, ALL_DUNGEONS | GIFTS_SHUFFLED)
            self.assertEqual(log["settings"]["Rainbow Bridge"], "All dungeons")
            sphere = {step: number for number, steps in enumerate(log["playthrough"].values()) for step in steps}
            # A step the route does not take comes at no sphere: a boss after them all, Zelda before them all.
            zelda = sphere.get(ZELDA, -1)
            for boss in BOSSES:
                self.assertLess(sphere.get(boss, len(log["playthrough"])), zelda, (seed, boss))
            for step, number in sphere.items():
                if step.startswith("Ganon's Castle") or step == "Ganon":
                    self.assertLess(zelda, number, (seed, step))

    def test_with_all_dungeons_zelda_waits_for_every_boss_in_the_game(self):
        _, plan = self.generate("12", CHESTS_ALONE | ALL_DUNGEONS)
        self.assertEqual(plan["expressions"], [DANCE_EXPRESSION, STONE_CHECK, *SON_EXPRESSIONS, EIGHT_BOSSES])
        self.assertEqual(plan["module_copies"], ZELDAS_MODULE_COPY)
        self.assertEqual(plan["module_texts"], ZELDAS_MODULE_TEXTS)
        self.assertEqual(plan["presences"][-1], ZELDAS_AREA)
        for settings in (CHESTS_ALONE | {"Rainbow Bridge": "Vanilla"}, CHESTS_ALONE | {"Rainbow Bridge": "Always open"}):
            _, other = self.generate("12", settings)
            self.assertNotIn("module_copies", other, settings)
            self.assertEqual(other["module_texts"], [], settings)
            self.assertNotIn(ZELDAS_AREA, other["presences"], settings)
            self.assertNotIn(EIGHT_BOSSES, other["expressions"], settings)

    def test_with_all_dungeons_the_prelude_brings_zelda_after_every_boss(self):
        # The Prelude lands Link inside her area, which asks only as he walks into it, so the arrival asks for her.
        _, plan = self.generate("12", CHESTS_ALONE | ALL_DUNGEONS)
        self.assertEqual(plan.get("event_expressions"), [PRELUDE_ARRIVAL])
        self.assertEqual(plan["event_texts"], QUEST_TEXTS + HINT_TEXTS)
        for settings in (CHESTS_ALONE | {"Rainbow Bridge": "Vanilla"}, CHESTS_ALONE | {"Rainbow Bridge": "Always open"}):
            _, other = self.generate("12", settings)
            self.assertNotIn("event_expressions", other, settings)

    def test_with_all_dungeons_no_scene_sends_link_to_zelda_early(self):
        _, plan = self.generate("12", CHESTS_ALONE | ALL_DUNGEONS)
        for next_event in PAST_THE_LAST_SAGE_CHECK:
            self.assertIn(next_event, plan["event_nexts"])
        self.assertLessEqual(RAURUS_SCENE_PLAYED.items(), plan["start_values"].items())
        for settings in (CHESTS_ALONE | {"Rainbow Bridge": "Vanilla"}, CHESTS_ALONE | {"Rainbow Bridge": "Always open"}):
            _, other = self.generate("12", settings)
            for next_event in PAST_THE_LAST_SAGE_CHECK:
                self.assertNotIn(next_event, other["event_nexts"], settings)
            self.assertNotIn("HavePlayedEvent.Dm_SageRoom_0010", other["start_values"], settings)

    def test_with_stones_the_route_takes_the_three_stones_before_the_moat(self):
        stones = {SOH_ITEMS[stone] for stone in SPIRITUAL_STONES}
        for seed in map(str, range(1, 21)):
            log, _ = self.generate(seed, STONES_DOOR | REWARDS_SHUFFLED)
            self.assertEqual(log["settings"]["Door of Time"], "Stones")
            sphere = {step: number for number, steps in enumerate(log["playthrough"].values()) for step in steps}
            held = [step for step, item in playthrough_steps(log).items() if spoiler_item(item) in stones]
            self.assertEqual(len(held), 3, seed)
            for step in held:
                self.assertLess(sphere[step], sphere["HF Ocarina of Time Item"], (seed, step))

    def test_with_stones_a_child_reaches_the_three_stones(self):
        # No Link grows up before the moat's scene, which waits for the stones, so the fill leaves them where a child
        # takes them. With the rewards shuffled among themselves those are the three bosses a child beats.
        stones = {SOH_ITEMS[stone] for stone in SPIRITUAL_STONES}
        for seed in map(str, range(1, 21)):
            log, _ = self.generate(seed, STONES_DOOR | REWARDS_AMONG_THEMSELVES)
            self.assertEqual({location for location, item in log["locations"].items() if spoiler_item(item) in stones},
                             {"Queen Gohma", "King Dodongo", "Barinade"}, seed)

    def test_with_stones_zelda_flees_once_link_holds_the_three_stones_in_the_game(self):
        _, plan = self.generate("12", CHESTS_ALONE | STONES_DOOR)
        self.assertIn(THREE_STONES, plan["expressions"])
        self.assertIn(ESCAPE_AT_THE_SEND_OFF, plan["module_texts"])
        self.assertIn(ESCAPE_AREA, plan["presences"])
        self.assertIn(STONE_CHECK_WRITES_NO_STEP, plan["event_nexts"])
        for door in ("Vanilla", "Open"):
            _, other = self.generate("12", CHESTS_ALONE | {"Door of Time": door})
            self.assertNotIn(THREE_STONES, other["expressions"], door)
            self.assertNotIn(ESCAPE_AT_THE_SEND_OFF, other["module_texts"], door)
            self.assertNotIn(ESCAPE_AREA, other["presences"], door)
            self.assertNotIn(STONE_CHECK_WRITES_NO_STEP, other["event_nexts"], door)

    def test_a_door_or_bridge_choice_rewrites_its_lines_alone(self):
        lines = {"Stones": STONES_LINES, "Song only": SONG_ONLY_LINES, "Medallions": MEDALLIONS_LINES,
                 "Stones and medallions": MEDALLIONS_LINES}
        for setting, choices in (("Door of Time", ("Vanilla", "Stones", "Song only", "Open")),
                                 ("Rainbow Bridge", ("Vanilla", "All dungeons", "Medallions", "Stones and medallions",
                                                     "Always open"))):
            for choice in choices:
                _, plan = self.generate("12", CHESTS_ALONE | {setting: choice})
                written = {(entry["file"], entry["label"]) for entry in plan["message_texts"]}
                self.assertEqual(written & (STONES_LINES | SONG_ONLY_LINES | MEDALLIONS_LINES), lines.get(choice, set()),
                                 choice)

    def test_with_stones_a_hint_may_name_a_stone_and_no_medallion(self):
        stones = {ITEM_NAMES[item] for item in SPIRITUAL_STONES}
        medallions = {ITEM_NAMES[item] for item in MEDALLIONS}
        named = set()
        for seed in range(620, 640):
            # The altar names every reward's place, and with it no stone does.
            spoiler, _ = self.generate(str(seed), STONES_DOOR | REWARDS_SHUFFLED | GIFTS_SHUFFLED | NO_CHARACTER_HINTS)
            for hint in spoiler["hints"].values():
                if found := (re.fullmatch(r"They say that (.+) can be found at .+\.", hint)
                             or re.fullmatch(r"They say that .+ hoards (.+)\.", hint)):
                    named.add(found[1])
        self.assertTrue(named & stones)
        self.assertFalse(named & medallions)

    def test_with_medallions_or_all_nine_the_route_takes_each_reward_before_zelda(self):
        for bridge, read in (("Medallions", MEDALLIONS), ("Stones and medallions", SPIRITUAL_STONES + MEDALLIONS)):
            names = {SOH_ITEMS[reward] for reward in read}
            for rewards in (REWARDS_SHUFFLED, REWARDS_AMONG_THEMSELVES):
                for seed in map(str, range(1, 11)):
                    log, _ = self.generate(seed, {"Rainbow Bridge": bridge} | rewards)
                    self.assertEqual(log["settings"]["Rainbow Bridge"], bridge)
                    sphere = {step: number for number, steps in enumerate(log["playthrough"].values()) for step in steps}
                    held = [step for step, item in playthrough_steps(log).items() if spoiler_item(item) in names]
                    self.assertEqual(len(held), len(read), (bridge, seed))
                    for step in held:
                        self.assertLess(sphere[step], sphere["Market ToT Light Arrow Cutscene"], (bridge, seed, step))

    def test_with_medallions_or_all_nine_zelda_waits_for_the_rewards_in_the_game(self):
        for bridge, read in (("Medallions", MEDALLIONS), ("Stones and medallions", SPIRITUAL_STONES + MEDALLIONS)):
            _, plan = self.generate("12", CHESTS_ALONE | {"Rainbow Bridge": bridge})
            held = {"name": "Kaepora_TempleRewards_Exp", "all_of": [f"IsGet.{reward}" for reward in read]}
            self.assertEqual(plan["expressions"],
                             [DANCE_EXPRESSION, STONE_CHECK, *SON_EXPRESSIONS, held, FOREST_MEDALLION_HELD,
                              KAKARIKO_BURNS_BY_THE_MEDALLIONS], bridge)
            self.assertEqual(plan["module_copies"], ZELDAS_MODULE_COPY, bridge)
            reads = ZELDAS_MODULE_TEXTS[-1] | {"to": held["name"]}
            self.assertEqual(plan["module_texts"], [*ZELDAS_MODULE_TEXTS[:-1], reads, PRELUDE_READS_THE_MEDALLION],
                             bridge)
            self.assertEqual(plan["presences"][-1], ZELDAS_AREA, bridge)
            self.assertEqual(plan["event_expressions"], [PRELUDE_ARRIVAL | {"expression": held["name"]}], bridge)
            for next_event in PAST_THE_LAST_SAGE_CHECK:
                self.assertIn(next_event, plan["event_nexts"], bridge)
            self.assertLessEqual(RAURUS_SCENE_PLAYED.items(), plan["start_values"].items(), bridge)

    def test_only_a_bridge_that_reads_the_medallions_has_the_prelude_and_the_nocturne_wait_for_them(self):
        for bridge in ("Vanilla", "All dungeons", "Medallions", "Stones and medallions", "Always open"):
            _, plan = self.generate("12", CHESTS_ALONE | {"Rainbow Bridge": bridge})
            reads = bridge in ("Medallions", "Stones and medallions")
            prelude = [text for text in plan["module_texts"] if text["file"] == PRELUDE_READS_THE_MEDALLION["file"]]
            self.assertEqual(prelude, [PRELUDE_READS_THE_MEDALLION] if reads else [], bridge)
            lessons = [expression for expression in plan["expressions"]
                       if expression["name"] in (FOREST_MEDALLION_HELD["name"], KAKARIKO_BURNS_BY_THE_MEDALLIONS["name"])]
            self.assertEqual(lessons, [FOREST_MEDALLION_HELD, KAKARIKO_BURNS_BY_THE_MEDALLIONS] if reads else [], bridge)

    def test_with_medallions_sheiks_two_places_teach_their_songs_or_hand_over_with_no_lesson(self):
        places = ("Sheik at Temple", "Sheik in Kakariko")
        lessons = {row["lesson"] for row in SONG_PLACES if row["location"] in places}
        for bridge in ("Medallions", "Stones and medallions"):
            spoiler, plan = self.generate("21", CHESTS_ALONE | SONGS_SHUFFLED | {"Rainbow Bridge": bridge})
            _, numbers = song_lessons(spoiler)
            taught = [number for number in plan["event_numbers"] if number["flow"] in lessons]
            self.assertEqual(taught, [number for number in numbers if number["flow"] in lessons], bridge)
            self.assertEqual(len(taught), 4, bridge)
            self.assertFalse([cut for cut in plan["event_nexts"] if cut["flow"] in lessons], bridge)
            spoiler, plan = self.generate("41", SONGS_ANYWHERE | {"Rainbow Bridge": bridge})
            self.assert_song_places_hand_over_with_no_lesson(spoiler, plan)

    def test_with_medallions_a_hint_may_name_a_medallion_and_no_stone(self):
        stones = {ITEM_NAMES[item] for item in SPIRITUAL_STONES}
        medallions = {ITEM_NAMES[item] for item in MEDALLIONS}
        named = set()
        for seed in range(620, 640):
            # The altar names every reward's place, and with it no stone does.
            spoiler, _ = self.generate(str(seed), {"Rainbow Bridge": "Medallions"} | REWARDS_SHUFFLED | GIFTS_SHUFFLED
                                       | NO_CHARACTER_HINTS)
            for hint in spoiler["hints"].values():
                if found := (re.fullmatch(r"They say that (.+) can be found at .+\.", hint)
                             or re.fullmatch(r"They say that .+ hoards (.+)\.", hint)):
                    named.add(found[1])
        self.assertTrue(named & medallions)
        self.assertFalse(named & stones)

    def test_a_route_with_the_forest_exit_open_may_never_enter_the_deku_tree(self):
        # Closed Deku opens the way out of the forest. With the Vanilla bridge Zelda waits for no child's boss but the
        # two the moat waits for.
        steps = playthrough_steps(self.generate("1", CHESTS_ALONE | {"Kokiri Forest": "Closed Deku",
                                                                     "Rainbow Bridge": "Vanilla"})[0])
        self.assertIn("HF Ocarina of Time Item", steps)
        self.assertEqual([step for step in steps if step == "Queen Gohma" or step.startswith("Deku Tree ")], [])

    def test_a_route_passes_the_deku_tree_scrubs_with_no_shield(self):
        # The Boomerang, the slingshot, Din's Fire or a bomb beats the Deku Tree's scrubs. With shop goods shuffled and
        # the forest open, seed 15's route takes the slingshot room's chest before any shield.
        log, _ = self.generate("15", SHOPS_SHUFFLED | FOREST_OPEN)
        self.assertIn("Deku Tree Slingshot Chest", playthrough_steps(log))
        spheres = list(log["playthrough"].values())
        reached = next(number for number, steps in enumerate(spheres) if "Deku Tree Slingshot Chest" in steps)
        self.assertEqual([item for steps in spheres[:reached] for item in map(spoiler_item, steps.values())
                          if "Shield" in item], [])

    def test_a_route_opens_dodongos_cavern_with_gauntlets_a_child_holds(self):
        # Seed 1's route takes one Strength Upgrade before its first place in Dodongo's Cavern, a place it does not
        # reach without it, and the plan has that Strength Upgrade's place give a pair of gauntlets.
        log, plan = self.generate("1")
        placed = placed_remake_items(log, plan)
        spheres = list(log["playthrough"].values())
        cavern, place = next((number, step) for number, steps in enumerate(spheres) for step in steps
                             if step.startswith("Dodongos Cavern"))
        found = [location for steps in spheres[:cavern] for location, item in steps.items()
                 if spoiler_item(item) == "Strength Upgrade"]
        self.assertEqual(len(found), 1)
        self.assertIn(placed[found[0]], ("Item_Gauntlet_Silver", "Item_Gauntlet_Gold"))
        held = held_before(log, cavern)
        self.assertTrue(reach.reachable(place, *held, settings=log["settings"]))
        self.assertFalse(reach.reachable(place, *held, (found[0], "Green Rupee"), settings=log["settings"]))

    def test_a_route_takes_the_hyrule_field_cow_grotto_cow_with_no_fire(self):
        # A bomb breaks the cow grotto's webs. With "Cows" ticked, seed 9's route takes the grotto's cow before any
        # Din's Fire or Fire Arrows.
        log, _ = self.generate("9", {"Gifts": [*DEFAULT_SETTINGS["Gifts"], "Cows"]})
        self.assertIn("HF Cow Grotto Cow", playthrough_steps(log))
        spheres = list(log["playthrough"].values())
        reached = next(number for number, steps in enumerate(spheres) if "HF Cow Grotto Cow" in steps)
        self.assertEqual([item for steps in spheres[:reached] for item in map(spoiler_item, steps.values())
                          if item in ("Din's Fire", "Fire Arrows")], [])

    def route_out_of_reach(self, log):
        """The route's steps Link cannot reach in their sphere."""
        return [f"sphere {number:02}: {step}" for number, steps in enumerate(log["playthrough"].values())
                for step in steps if not reach.reachable(step, *held_before(log, number), settings=log["settings"])]

    def placed_out_of_reach(self, log):
        placed = list(log["locations"].items())
        return [(location, spoiler_item(item)) for location, item in placed
                if not reach.reachable(location, *placed, settings=log["settings"])]

    def test_all_checks_reachable_leaves_no_placed_item_out_of_reach(self):
        off, _ = self.generate("1", GANON_IN_REACH_AT_THE_START)
        self.assertIn(("Water Temple Morpha Heart Container", "Water Temple Boss Key"), self.placed_out_of_reach(off))
        on, _ = self.generate("1", GANON_IN_REACH_AT_THE_START | ALL_CHECKS_REACHABLE)
        self.assertEqual(self.placed_out_of_reach(on), [])

    def test_songs_at_vanilla_with_ganon_in_reach_at_the_start_end_at_ganon(self):
        # With Ganon in reach, the fill places a temple's keys with no logic, so they can shut its boss's door. Sheik's
        # place in Kakariko waits for three temples, and with songs at "Vanilla" his song there is the only way into
        # the Shadow Temple. Seed 2 leaves his place out of reach, and the fill still places the Shadow Temple's keys.
        settings = {"Rainbow Bridge": "Always open", "Ganon's trials": "None", "Door of Time": "Open",
                    "Kokiri Forest": "Open", "Start with": ["Light Arrow", "Fairy Bow (30 arrows)"], "Songs": "Vanilla"}
        log, _ = self.generate("2", settings)
        self.assertFalse(reach.reachable("Sheik in Kakariko", *log["locations"].items(), settings=log["settings"]))
        self.assert_ends_at_ganon_with_true_hints("2", settings)

    def test_route_steps_are_in_reach_in_their_sphere(self):
        # Paring a route keeps what each later step counts on.
        log, _ = self.generate("1")
        self.assertEqual(self.route_out_of_reach(log), [])

    def test_a_route_buys_what_fills_a_bottle_after_a_bottle(self):
        # A shop sells goods that fill a bottle only to a Link with an empty bottle. With the Door of Time open, seed
        # 192's route buys Blue Fire in the Kakariko Potion Shop in a sphere after its first bottle.
        log, _ = self.generate("192", {"Door of Time": "Open"})
        sphere = {step: number for number, steps in enumerate(log["playthrough"].values()) for step in steps}
        steps = playthrough_steps(log)
        self.assertEqual(spoiler_item(steps["Kak Potion Shop Item 2"]), "Buy Blue Fire")
        bottles = [sphere[step] for step, item in steps.items()
                   if "Bottle" in spoiler_item(item) and not spoiler_item(item).startswith("Buy")]
        self.assertLess(min(bottles), sphere["Kak Potion Shop Item 2"])

    def test_a_seller_left_off_the_route_stands_in_for_no_step(self):
        # The route names one seller of each purchase, the first it reaches. With the Door of Time open and the dungeon
        # rewards shuffled, seed 19's route buys Bombchus at the Market's Bombchu Shop, which opens after Dodongo's
        # Cavern. The Haunted Wasteland's carpet merchant, who does not wait for the cavern, sells them too.
        log, _ = self.generate("19", CHESTS_ALONE | {"Door of Time": "Open", "Dungeon rewards": "Shuffled"})
        self.assertTrue([step for step in playthrough_steps(log) if step.startswith("Market Bombchu Shop")])
        self.assertNotIn("Wasteland Carpet Salesman", playthrough_steps(log))
        self.assertEqual(list(log["playthrough"].values())[-1], {"Ganon": "Triforce"})
        self.assertEqual(self.route_out_of_reach(log), [])

    def test_a_route_that_goes_back_to_child_before_the_forest_temple_is_in_reach_in_its_sphere(self):
        # Only child Link drains the well, with the Song of Storms that only adult Link learns. Seed 2's route takes a
        # chest in the well before Phantom Ganon.
        log, _ = self.generate("2", CHESTS_ALONE)
        spheres = list(log["playthrough"].values())
        forest_temple = next(number for number, steps in enumerate(spheres) if "Phantom Ganon" in steps)
        self.assertTrue(any(step.startswith("Bottom of the Well") for steps in spheres[:forest_temple] for step in steps))
        self.assertEqual(self.route_out_of_reach(log), [])

    def test_a_route_warps_a_child_to_the_colossus_only_after_a_song_that_takes_him_out(self):
        # A child cannot walk out of the Desert Colossus, and only the Requiem takes him there. With songs vanilla,
        # adult Link walks to the Colossus to learn it, so the first step that needs the song is the child's. With keys
        # not needed, seed 18's route takes steps that need the Requiem.
        log, _ = self.generate("18", CHESTS_ALONE | KEYS_NOT_NEEDED)
        spheres = [list(steps) for steps in log["playthrough"].values()]
        given = {spoiler_item(item): number for number, steps in enumerate(log["playthrough"].values())
                 for item in steps.values()}
        requiem = next(location for location, item in playthrough_steps(log).items() if item == "Requiem of Spirit")
        without_requiem = [*log["locations"].items(), (requiem, "Green Rupee")]
        by_child = [number for number, steps in enumerate(spheres) if number > given["Requiem of Spirit"]
                    for step in steps if not reach.reachable(step, *without_requiem, settings=log["settings"])]
        self.assertTrue(by_child)
        way_out = min(given.get(song, len(spheres)) for song in WARPS_A_CHILD_WALKS_OUT_OF)
        self.assertLess(way_out, min(by_child))

    def test_a_route_may_free_epona_before_malons_lesson(self):
        # An adult who knows Epona's Song from another place frees Epona without child Malon's lesson. With the Door of
        # Time open and Malon's Egg shuffled, seed 208's route takes horseback archery, which needs Epona, in a sphere
        # where her lesson is still out of reach.
        log, _ = self.generate("208", {"Door of Time": "Open", "Gifts": [*DEFAULT_SETTINGS["Gifts"], "Malon's Egg"]})
        sphere = {step: number for number, steps in enumerate(log["playthrough"].values()) for step in steps}
        self.assertIn("GF HBA 1500 Points", sphere)
        held = held_before(log, sphere["GF HBA 1500 Points"])
        self.assertFalse(reach.reachable("Song from Malon", *held, settings=log["settings"]))
        self.assertEqual(self.route_out_of_reach(log), [])

    def test_a_route_that_buys_from_shops_is_in_reach_in_its_sphere(self):
        # Seed 3's route buys at shop slots.
        log, _ = self.generate("3", SHOPS_SHUFFLED)
        self.assertTrue(any(isinstance(log["locations"].get(step), dict)
                            for steps in log["playthrough"].values() for step in steps))
        self.assertEqual(self.route_out_of_reach(log), [])

    def test_plan_starts_what_every_seed_starts(self):
        _, plan = self.generate("6", CHESTS_ALONE)
        self.assertEqual(plan["start_values"], DEFAULT_START_VALUES)

    def test_plan_keeps_quests_from_going_back(self):
        _, plan = self.generate("12", CHESTS_ALONE)
        self.assertEqual(plan["event_texts"], QUEST_TEXTS + HINT_TEXTS)
        self.assertEqual(plan["event_numbers"], [])
        self.assertEqual(plan["expressions"], [DANCE_EXPRESSION, STONE_CHECK, *SON_EXPRESSIONS, EIGHT_BOSSES])

    def test_plan_keeps_king_zoras_ice_until_he_is_thawed(self):
        # The game's ice in the domain after the Water Temple never stands, so a Link who finished the temple first
        # would never get what King Zora hands over.
        for settings, presences in ((CHESTS_ALONE, EVERY_PLANS_PRESENCES + [ZELDAS_AREA]),
                                    (CHESTS_ALONE | {"Gifts": GIFT_GROUPS},
                                     EVERY_PLANS_PRESENCES + COLOSSUS_GATES + [ZELDAS_AREA, VINE_HATCH])):
            _, plan = self.generate("12", settings)
            self.assertEqual(plan["presences"], presences, settings)

    def test_an_adult_passes_zoras_rivers_boulders_before_the_water_quest(self):
        # With the Door of Time open, an adult can reach the river before the child's Water quest, and the walls would
        # then ask him for a bomb or the hammer.
        for settings in (None, {"Door of Time": "Open"}):
            _, plan = self.generate("12", settings)
            self.assertEqual(plan["presences"][1:8], ADULT_RIVER_WALLS, settings)

    def test_a_child_rides_zoras_river_down_past_its_boulders(self):
        # SoH lets a child who reached the upper river from the Lost Woods leave it by its front, and with a "Closed"
        # forest that can be his way out before Queen Gohma. The walls would stop him at the boulders.
        for settings in (None, {"Kokiri Forest": "Open"}):
            _, plan = self.generate("12", settings)
            self.assertEqual(plan["presences"][8:15], CHILD_RIVER_WALLS, settings)

    def test_an_adult_pulls_the_water_temples_lock_before_sheiks_lesson(self):
        # A seed can put what the lesson needs behind the Water Temple, and the wall would then shut the temple for
        # good.
        for settings in (None, {"Door of Time": "Open"}):
            _, plan = self.generate("12", settings)
            self.assertIn(WATER_TEMPLE_LOCK_WALL, plan["presences"], settings)

    def test_an_adult_longshots_onto_lake_hylias_tree_before_the_longshot_chest(self):
        # A seed can put what the Water Temple Longshot Chest needs at the tree, and the wall would then keep the tree's
        # Gold Skulltula out of reach for good.
        for settings in (None, SKULLTULAS_SHUFFLED):
            _, plan = self.generate("12", settings)
            self.assertIn(HYLIA_TREE_WALL, plan["presences"], settings)

    def test_scrub_seeds_and_the_large_magic_jar_are_placed(self):
        # SoH has neither item. Each shuffled chest that holds one gives it to the pool, named as the game names it.
        spoiler, _ = self.generate("7", CHESTS_ALONE)
        placed = collections.Counter(spoiler["locations"][location]
                                     for location in {row["location"] for row in SHUFFLED})
        for remake, soh in (("Item_ScrubBusinessSeed", "Business Scrub Seed"),
                            ("Tbox_MagicJar_Large", "Large Magic Jar")):
            self.assertGreater(POOL[remake], 0, remake)
            self.assertEqual(placed[soh], POOL[remake], soh)

    def test_a_chest_kept_twice_holds_one_item(self):
        _, plan = self.generate("8")
        names = {entry["hash"]: entry["drop_actor"] for entry in plan["chests"]}
        for location in KEPT_TWICE:
            first, second = (row["hash"] for row in SHUFFLED if row["location"] == location)
            self.assertEqual(names[first], names[second], location)

    def test_loose_items_the_remake_keeps_in_chests_are_shuffled(self):
        chests = {"GV Crate Freestanding PoH": "15856256242099990922",
                  "Gerudo Training Ground Freestanding Key": "1883068192328530224",
                  "Graveyard Dampe Race Freestanding PoH": "5534919361313859554"}
        held = collections.defaultdict(set)
        for seed in range(220, 230):
            spoiler, plan = self.generate(str(seed))
            self.assertLessEqual(set(chests.values()), {entry["hash"] for entry in plan["chests"]})
            for location in chests:
                held[location].add(spoiler["locations"][location])
        for location in chests:
            self.assertGreater(len(held[location]), 1, location)

    def test_dampes_first_chest_holds_what_the_seed_places_there(self):
        # Every race ends at the first chest until it is opened, whatever Link owns, so the chest is shuffled, and
        # Dampé names what it holds as he gives it.
        held = set()
        for seed in range(220, 230):
            spoiler, plan = self.generate(str(seed))
            self.assertIn("16041366920820397198", {entry["hash"] for entry in plan["chests"]})
            item = placed_remake_items(spoiler, plan)["Graveyard Hookshot Chest"]
            (line,) = [entry["text"] for entry in plan["message_texts"]
                       if (entry["file"], entry["label"]) == ("EventFlowMsg/Npc_Hylia_Dampe_002.msbt", "Talk_03")]
            self.assertIn(f"I call it... {ITEM_NAMES[item]}!", plain(line), seed)
            held.add(item)
        self.assertGreater(len(held), 1)

    def test_dins_fire_comes_from_the_summit_great_fairy(self):
        # She gives Din's Fire with the magic meter. The castle's Great Fairy gives nothing until Link holds it.
        steps = playthrough_steps(self.generate("9", CHESTS_ALONE)[0])
        self.assertEqual(steps.get("DMT Great Fairy Din's Fire"), "Din's Fire")

    def test_same_seed_same_files(self):
        self.assertEqual(self.run_seedgen("5"), self.run_seedgen("5"))

    def test_twenty_seeds_generate(self):
        for seed in range(100, 120):
            self.generate(str(seed))

    def test_spirit_dungeon_items_stay_out_of_the_colossus(self):
        # SoH counts these two chests as Spirit Temple locations, but they stand in the Desert Colossus, and the game
        # credits a key, map or compass to the scene Link stands in.
        colossus = ["Spirit Temple Silver Gauntlets Chest", "Spirit Temple Mirror Shield Chest"]
        spirit = {"Spirit Temple Small Key", "Spirit Temple Boss Key", "Spirit Temple Map", "Spirit Temple Compass"}
        placed = collections.Counter()
        for seed in range(200, 220):
            spoiler, _ = self.generate(str(seed))
            placed.update(spoiler["locations"][name] for name in colossus)
        self.assertFalse(spirit & placed.keys())
        # Other items still land there.
        self.assertGreater(len(placed), len(colossus))

    def test_spoiler_log_records_the_settings(self):
        settings = {"Shuffled dungeons": ["Fire Temple", "Great Deku Tree"], **KEYS_IN_THEIR_OWN_CHESTS,
                    "Ganon's boss key": "Not needed", "Maps and compasses": "Vanilla",
                    "Kokiri Sword": "Shuffled", "Lens of Truth": "Never needed", **ALL_CHECKS_REACHABLE, **NO_HINTS}
        spoiler, _ = self.generate("9", settings)
        self.assertEqual(spoiler["settings"],
                         DEFAULT_SETTINGS | settings | {"Shuffled dungeons": ["Great Deku Tree", "Fire Temple"]})
        self.assertEqual(list(spoiler), ["kaepora", "seed", "settings", "locations", "playthrough", "hints",
                                         "hints from characters"])

    def test_a_dungeon_s_released_name_loads_as_the_game_s_name(self):
        released = self.run_seedgen("23", {"Shuffled dungeons": list(RELEASED_DUNGEON_NAMES)})
        self.assertEqual(released,
                         self.run_seedgen("23", {"Shuffled dungeons": list(RELEASED_DUNGEON_NAMES.values())}))
        self.assertEqual(json.loads(released[0])["settings"]["Shuffled dungeons"],
                         list(RELEASED_DUNGEON_NAMES.values()))

    def test_the_released_new_area_scenes_skip_is_read_and_dropped(self):
        released = self.run_seedgen("24", {"Skip": ["Opening movie", "New area scenes", "Tutorial messages"]})
        self.assertEqual(released, self.run_seedgen("24", {"Skip": ["Opening movie", "Tutorial messages"]}))
        self.assertEqual(json.loads(released[0])["settings"]["Skip"], ["Opening movie", "Tutorial messages"])

    def test_default_settings_are_the_settings_left_out(self):
        self.assertEqual(self.run_seedgen("10", DEFAULT_SETTINGS), self.run_seedgen("10"))
        self.assertEqual(self.run_seedgen("10", {}), self.run_seedgen("10"))

    def test_the_words_of_released_seeds_for_keys_maps_and_compasses_load_as_their_new_words(self):
        # Every release up to 0.8.0 wrote Vanilla and Own dungeon of these rows in other words, and one row for both
        # kinds of key.
        for old, new in (("In their own chests", "Vanilla"), ("Anywhere in their dungeon", "Own dungeon"),
                         ("Not needed", "Not needed")):
            self.assertEqual(self.run_seedgen("12", {"Small and boss keys": old}),
                             self.run_seedgen("12", {"Small keys": new, "Boss keys": new}))
        for old, new in (("In their own chests", "Vanilla"), ("Anywhere in their dungeon", "Own dungeon")):
            self.assertEqual(self.run_seedgen("12", {"Maps and compasses": old}),
                             self.run_seedgen("12", {"Maps and compasses": new}))

    def test_a_released_seeds_closed_door_of_time_loads_as_vanilla(self):
        settings = json.loads((FIXTURES / "spoiler-6719819605.json").read_text())["settings"]
        self.assertEqual(settings["Door of Time"], "Closed")
        spoiler, plan = self.run_seedgen("6719819605", settings)
        self.assertEqual((spoiler, plan), self.run_seedgen("6719819605", settings | {"Door of Time": "Vanilla"}))
        self.assertEqual(json.loads(spoiler)["settings"]["Door of Time"], "Vanilla")

    def test_an_unknown_setting_is_refused(self):
        out = pathlib.Path(self.tmp.name)
        for settings, message in (({"Lens of Truth": "Sometimes"}, "Sometimes"),
                                  ({"Shuffled dungeons": ["Great Deku Tree", "Hyrule Castle"]}, "Hyrule Castle"),
                                  ({"Forest": "Open"}, "Forest"),
                                  ({"Start with": ["Kokiri Sword", "Master Sword"]}, "Master Sword"),
                                  ({"Start with": ["Hookshot", "Longshot"]}, "Hookshot and Longshot"),
                                  ({"Gifts": ["Minigames", "Fishing"]}, "Fishing"),
                                  ({"Skip": ["Opening movie", "Credits"]}, "Credits"),
                                  ({"Skip": [], "Opening": "Played"}, "Opening: applies only")):
            result = subprocess.run([SEEDGEN, "11", out / "spoiler.json", out / "plan.json", json.dumps(settings)],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 1)
            self.assertIn(message, result.stderr)
            self.assertFalse((out / "spoiler.json").exists())

    def test_a_price_a_box_cannot_hold_or_a_range_upside_down_is_refused(self):
        out = pathlib.Path(self.tmp.name)
        one = SHOPS_SHUFFLED | {"Shop prices": "One price"}
        between = SHOPS_SHUFFLED | {"Shop prices": "Between two prices"}
        for settings, message in ((one | {"Shop price": 101}, "Shop price: 101"),
                                  (one | {"Shop price": 1000}, "Shop price: 1000"),
                                  (one | {"Shop price": "100"}, 'Shop price: "100"'),
                                  (between | {"Shop price range": [20]}, "Shop price range: [20]"),
                                  (between | {"Shop price range": [200, 20]}, "first number is above its second")):
            result = subprocess.run([SEEDGEN, "11", out / "spoiler.json", out / "plan.json", json.dumps(settings)],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 1, settings)
            self.assertIn(message, result.stderr)
            self.assertFalse((out / "spoiler.json").exists())

    def test_hearts_or_tokens_out_of_their_range_are_refused(self):
        out = pathlib.Path(self.tmp.name)
        for settings, message in (({"Hearts": 0}, "Hearts: 0"), ({"Hearts": 21}, "Hearts: 21"),
                                  ({"Hearts": "5"}, 'Hearts: "5"'), ({"Tokens": -1}, "Tokens: -1"),
                                  ({"Tokens": 101}, "Tokens: 101")):
            result = subprocess.run([SEEDGEN, "11", out / "spoiler.json", out / "plan.json", json.dumps(settings)],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 1, settings)
            self.assertIn(message, result.stderr)
            self.assertFalse((out / "spoiler.json").exists())

    def test_a_price_setting_nothing_applies_is_refused(self):
        out = pathlib.Path(self.tmp.name)
        for settings, key in (({"Shop prices": "One price"}, "Shop prices"),
                              ({"Shop goods": "Vanilla", "Shop price": 100}, "Shop price"),
                              ({"Shop goods": "Vanilla", "Shop price range": [20, 200]}, "Shop price range"),
                              (SHOPS_SHUFFLED | {"Shop price": 135}, "Shop price"),
                              (SHOPS_SHUFFLED | {"Shop prices": "One price", "Shop price range": [20, 40]},
                               "Shop price range"),
                              (SHOPS_SHUFFLED | {"Shop prices": "Between two prices", "Shop price": 100}, "Shop price"),
                              ({"Shop goods": "Goods shuffled among the shops", "Shop prices": "Cheap"},
                               "Shop prices")):
            result = subprocess.run([SEEDGEN, "11", out / "spoiler.json", out / "plan.json", json.dumps(settings)],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 1, settings)
            self.assertIn(key + ":", result.stderr, settings)
            self.assertFalse((out / "spoiler.json").exists())

    def test_the_spoiler_log_holds_only_the_prices_in_effect(self):
        for settings, prices in ((SHOPS_SHUFFLED, {"Shop prices": "Cheap"}),
                                 (SHOPS_SHUFFLED | {"Shop prices": "One price"},
                                  {"Shop prices": "One price", "Shop price": 100}),
                                 (SHOPS_SHUFFLED | {"Shop prices": "Between two prices"},
                                  {"Shop prices": "Between two prices", "Shop price range": [20, 200]}),
                                 ({"Shop goods": "Goods shuffled among the shops"}, {})):
            spoiler, _ = self.generate("12", settings)
            self.assertEqual({key: value for key, value in spoiler["settings"].items() if key.startswith("Shop pric")},
                             prices)

    def test_a_dungeon_left_out_keeps_its_chests(self):
        left_out = {"Forest Temple": "ForestTemple", "Great Deku Tree": "InsideTheDekuTree"}
        kept = [row for row in SHUFFLED if folder(row["files"]) in left_out.values()]
        self.assertTrue(kept)
        settings = {"Shuffled dungeons": [name for name in DUNGEONS if name not in left_out]}
        self.assert_kept_in_place(kept, CHESTS_ALONE | settings, [str(seed) for seed in range(300, 310)],
                                  on_route=True)

    def test_keys_stay_in_their_own_chests(self):
        # Ganon's boss key follows a setting of its own, here "Anywhere in the castle".
        kept = [row for row in SHUFFLED
                if row["item"] in KEYS and row["location"] != "Ganon's Castle Tower Boss Key Chest"]
        self.assertTrue(kept)
        self.assert_kept_in_place(kept, CHESTS_ALONE | KEYS_IN_THEIR_OWN_CHESTS,
                                  [str(seed) for seed in range(310, 320)], on_route=True)
        # Seed 310 puts it in a chest of the Light trial.
        spoiler, _ = self.generate("310", CHESTS_ALONE | KEYS_IN_THEIR_OWN_CHESTS)
        self.assertEqual(spoiler["locations"]["Ganon's Castle Light Trial Second Right Chest"],
                         "Ganon's Castle Boss Key")

    def test_the_kokiri_sword_stays_in_its_chest_at_vanilla(self):
        # As SoH's "Shuffle Kokiri Sword" off keeps it. A Closed forest asks for the sword, so routes take it there.
        kept = [row for row in SHUFFLED if row["location"] == "KF Kokiri Sword Chest"]
        self.assert_kept_in_place(kept, CHESTS_ALONE | {"Kokiri Sword": "Vanilla"},
                                  [str(seed) for seed in range(330, 340)], on_route=True)
        spoiler, plan = self.generate("330", CHESTS_ALONE | {"Kokiri Sword": "Vanilla", "Start with": ["Kokiri Sword"]})
        rows = {row["hash"]: row for row in SHUFFLED}
        planned = {rows[entry["hash"]]["location"]: entry["drop_actor"] for entry in plan["chests"]}
        self.assertEqual(collections.Counter(planned.values()), POOL - collections.Counter({"Item_Sword_Kokiri": 1}))
        self.assertNotIn("KF Kokiri Sword Chest", playthrough_steps(spoiler))
        self.assertEqual(self.route_out_of_reach(spoiler), [])

    def test_ganons_boss_key_stays_in_its_own_chest(self):
        # As SoH's "Ganon's Boss Key" at Vanilla keeps it, whatever the other keys do. Ganon's door asks for it.
        kept = [row for row in SHUFFLED if row["location"] == "Ganon's Castle Tower Boss Key Chest"]
        self.assert_kept_in_place(kept, CHESTS_ALONE | {"Ganon's boss key": "Vanilla"},
                                  [str(seed) for seed in range(340, 350)], on_route=True)

    def test_maps_and_compasses_stay_in_their_own_chests(self):
        kept = [row for row in SHUFFLED if row["item"] in MAPS_AND_COMPASSES]
        self.assertTrue(kept)
        self.assert_kept_in_place(kept, CHESTS_ALONE | {"Maps and compasses": "Vanilla"},
                                  [str(seed) for seed in range(320, 330)], on_route=False)

    def test_forest_open(self):
        spoiler, plan = self.generate("16", CHESTS_ALONE | {"Kokiri Forest": "Open"})
        self.assertEqual(spoiler["settings"]["Kokiri Forest"], "Open")
        self.assertEqual(plan["start_values"],
                         DEFAULT_START_VALUES | {"KokiriForest_Npc_Kokiri_Mido_Child_Blocker": False,
                                                 "KokiriForest_Npc_Kokiri_007_Child_Blocker_00": False})

    def test_forest_closed_deku(self):
        spoiler, plan = self.generate("19", CHESTS_ALONE | {"Kokiri Forest": "Closed Deku"})
        self.assertEqual(spoiler["settings"]["Kokiri Forest"], "Closed Deku")
        self.assertEqual(plan["start_values"],
                         DEFAULT_START_VALUES | {"KokiriForest_Npc_Kokiri_007_Child_Blocker_00": False})

    def test_an_open_door_of_time_opens_the_door_and_the_first_pull_and_keeps_the_quest(self):
        # The door opens once AllSage is at Ready, true in every new game, and the child's first pull waits for AllSage
        # at Ready exactly, true until that pull's last scene. Rauru's write of the Door of Time's quest names the
        # Light sage's quest, which the next scene completes, so the child's story keeps its step.
        spoiler, plan = self.generate("21", {"Door of Time": "Open"})
        self.assertEqual(spoiler["settings"]["Door of Time"], "Open")
        self.assertEqual(plan["module_texts"], DOOR_OPEN + ZELDAS_MODULE_TEXTS)
        self.assertIn(RAURU_NAMES_THE_LIGHT_SAGE, plan["event_texts"])
        spoiler, plan = self.generate("21")
        self.assertEqual(spoiler["settings"]["Door of Time"], "Vanilla")
        self.assertEqual(plan["module_texts"], ZELDAS_MODULE_TEXTS)
        self.assertNotIn(RAURU_NAMES_THE_LIGHT_SAGE, plan["event_texts"])

    def test_with_song_only_the_song_opens_the_door_and_keeps_the_quest(self):
        spoiler, plan = self.generate("21", SONG_ONLY)
        self.assertEqual(spoiler["settings"]["Door of Time"], "Song only")
        edits = [("expressions", ALTAR_IGNORES_THE_SONG), *(("event_nexts", step) for step in SCENE_KEEPS_THE_QUEST),
                 *(("presences", door) for door in DOORS_UNTIL_OPENED)]
        for kind, edit in edits:
            self.assertIn(edit, plan[kind])
        self.assertEqual(plan["module_texts"], FIRST_PULL_AT_READY + ZELDAS_MODULE_TEXTS)
        self.assertIn(RAURU_NAMES_THE_LIGHT_SAGE, plan["event_texts"])
        for door in ("Vanilla", "Stones", "Open"):
            _, other = self.generate("21", {"Door of Time": door})
            for kind, edit in edits:
                self.assertNotIn(edit, other[kind], door)

    def test_an_adult_start_needs_the_door_open_and_the_forest_not_closed(self):
        # SoH starts a child unless the door is open and the forest not closed.
        out = pathlib.Path(self.tmp.name)
        refused = [ADULT_START | {"Age": age} | blocking
                   for age in ("Adult", "Random")
                   for blocking in ({"Door of Time": "Vanilla"}, {"Kokiri Forest": "Closed"})]
        for settings in refused:
            result = subprocess.run([SEEDGEN, "22", out / "spoiler.json", out / "plan.json", json.dumps(settings)],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 1, settings)
            self.assertIn("Age:", result.stderr, settings)
            self.assertFalse((out / "spoiler.json").exists())
        for age in ("Adult", "Random"):
            for forest in ("Closed Deku", "Open"):
                for rewards in ("Vanilla", "Shuffled among themselves", "Shuffled"):
                    settings = ADULT_START | {"Age": age, "Kokiri Forest": forest, "Dungeon rewards": rewards}
                    spoiler, _ = self.generate("22", settings)
                    self.assertEqual(spoiler["settings"]["Age"], age)

    def test_an_adult_start_has_no_opening(self):
        out = pathlib.Path(self.tmp.name)
        settings = ADULT_START | OPENING_PLAYED
        result = subprocess.run([SEEDGEN, "23", out / "spoiler.json", out / "plan.json", json.dumps(settings)],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 1)
        self.assertIn("Skip:", result.stderr)
        spoiler, _ = self.generate("23", settings | {"Age": "Random"})
        self.assertEqual(spoiler["settings"]["Skip"], OPENING_PLAYED["Skip"])

    def test_an_adult_start_begins_by_the_pedestal_with_the_sword_and_raurus_gift(self):
        for rewards in ("Vanilla", "Shuffled among themselves", "Shuffled"):
            spoiler, plan = self.generate("24", ADULT_START | {"Dungeon rewards": rewards})
            self.assertEqual(spoiler["settings"]["Age"], "Adult")
            self.assertNotIn("age", spoiler)
            self.assertEqual(plan["module_texts"], DOOR_OPEN + ZELDAS_MODULE_TEXTS + ADULT_FIRST_SCENE)
            self.assertIn(PAST_RAURUS_FILMS, plan["event_nexts"])
            self.assertIn(PAST_SHEIKS_FILMS, plan["event_entries"])
            self.assertLessEqual(ADULT_VALUES.items(), plan["start_values"].items())
            self.assertIs(plan["opening_skipped"], True)
            sword, gift = plan["start_items"]
            self.assertEqual(sword, "Weapon_Sword_Master")
            # Rauru's place, left out of a shuffle, gives the Light Medallion.
            self.assertIn((gift, spoiler["locations"].get("Gift from Rauru", "Light Medallion")), ITEM_PAIRS, rewards)
        spoiler, plan = self.generate("24", ADULT_START | {"Age": "Child"})
        self.assertEqual(plan["module_texts"], DOOR_OPEN + ZELDAS_MODULE_TEXTS)
        self.assertNotIn(PAST_RAURUS_FILMS, plan["event_nexts"])
        self.assertNotIn(PAST_SHEIKS_FILMS, plan["event_entries"])
        self.assertFalse(ADULT_VALUES.keys() & plan["start_values"].keys())
        self.assertEqual(plan["start_items"], [])

    def test_an_adult_starts_route_is_in_reach_in_its_sphere(self):
        log, _ = self.generate("25", ADULT_START)
        self.assertEqual(list(log["playthrough"].values())[-1], {"Ganon": "Triforce"})
        self.assertEqual(self.route_out_of_reach(log), [])

    def test_a_route_hookshots_onto_pierre_before_it_holds_an_ocarina(self):
        # Pierre stands on the fishing island's tip from the start, and an adult hookshots onto him from the drained
        # lake's floor. With the ocarinas shuffled, seed 8's adult start fishes before the route finds an ocarina.
        log, _ = self.generate("8", ADULT_START | {"Gifts": DEFAULT_SETTINGS["Gifts"] + ["Ocarinas"]})
        sphere = {step: number for number, steps in enumerate(log["playthrough"].values()) for step in steps}
        self.assertIn("LH Adult Fishing", sphere)
        ocarina = min(sphere[step] for step, item in playthrough_steps(log).items()
                      if spoiler_item(item) == "Progressive Ocarina")
        self.assertLess(sphere["LH Adult Fishing"], ocarina)

    def test_in_an_adult_start_no_stone_names_raurus_place(self):
        # The start hands over what his place holds.
        for seed in range(1, 21):
            spoiler, plan = self.generate(str(seed), ADULT_START | {"Dungeon rewards": "Shuffled"})
            self.assertFalse(self.stones_naming(spoiler, plan, {"Gift from Rauru"}), seed)

    def test_an_adult_start_has_no_greeting(self):
        out = pathlib.Path(self.tmp.name)
        settings = ADULT_START | GREETING_PLAYED
        result = subprocess.run([SEEDGEN, "26", out / "spoiler.json", out / "plan.json", json.dumps(settings)],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 1)
        self.assertIn('Skip: an adult start has no greeting from Saria, so it skips "Saria\'s greeting"', result.stderr)
        spoiler, _ = self.generate("26", settings | {"Age": "Random"})
        self.assertEqual(spoiler["settings"]["Skip"], GREETING_PLAYED["Skip"])

    def test_an_adult_start_starts_sarias_greeting_played(self):
        # With "Random", the box counts for a child draw alone.
        drawn = set()
        for seed in range(1, 13):
            spoiler, plan = self.generate(str(seed), ADULT_START | {"Age": "Random"} | GREETING_PLAYED)
            drawn.add(spoiler["age"])
            if spoiler["age"] == "Adult":
                self.assertLessEqual(SARIAS_GREETING.items(), plan["start_values"].items(), seed)
            else:
                self.assertFalse(SARIAS_GREETING.keys() & plan["start_values"].keys(), seed)
        self.assertEqual(drawn, {"Child", "Adult"})

    def test_a_random_age_starts_the_seed_at_the_age_it_draws(self):
        drawn = set()
        for seed in range(1, 13):
            spoiler, plan = self.generate(str(seed), ADULT_START | {"Age": "Random"} | OPENING_PLAYED)
            self.assertEqual(list(spoiler)[:4], ["kaepora", "seed", "age", "settings"])
            drawn.add(spoiler["age"])
            adult = spoiler["age"] == "Adult"
            self.assertEqual(PAST_RAURUS_FILMS in plan["event_nexts"], adult, seed)
            self.assertEqual(PAST_SHEIKS_FILMS in plan["event_entries"], adult, seed)
            self.assertEqual(ADULT_VALUES.items() <= plan["start_values"].items(), adult, seed)
            # The opening applies to a child start alone.
            self.assertIs(plan["opening_skipped"], adult, seed)
        self.assertEqual(drawn, {"Child", "Adult"})

    def test_each_kokiri_who_blocks_loses_his_castle_entry(self):
        mido = "Component/AIScheduleParam/Npc_Kokiri_Mido_Child.game__component__AIScheduleParam.bgyml"
        exit_kokiri = "Component/AIScheduleParam/Npc_Kokiri_007_Child.game__component__AIScheduleParam.bgyml"
        for choice, files in (("Closed", [mido, exit_kokiri]), ("Closed Deku", [mido]), ("Open", [])):
            _, plan = self.generate("19", {"Kokiri Forest": choice})
            self.assertEqual(plan["castle_entries_removed"], [{"file": file} for file in files], choice)

    def assert_skip_adds_only_its_parts(self, skip, with_parts, told=()):
        """The plan of a seed with the skip adds only its parts, but for the hints the seed's log tells of (told)."""
        others = [name for name in SKIPS if name != skip]
        spoiler, plan = self.generate("20")
        played, plan_played = self.generate("20", {"Skip": others})
        self.assertEqual((spoiler["settings"]["Skip"], played["settings"]["Skip"]), (SKIPS, others))
        hints = ("hints", "hints from characters", "message_texts", "stone_texts") if told else ()
        without = lambda parts: {key: value for key, value in parts.items() if key not in hints}
        self.assertEqual(without(without_skip(spoiler)), without(without_skip(played)))
        self.assertNotEqual(plan, plan_played)
        unordered = lambda plan: {key: sorted(value, key=json.dumps) if isinstance(value, list) else value
                                  for key, value in without(plan).items()}
        self.assertEqual(unordered(plan), unordered(with_parts(plan_played)))
        self.assertEqual(set(played["hints from characters"]) - set(spoiler["hints from characters"]), set(told))

    def test_the_opening_movie_is_skipped_while_listed(self):
        self.assert_skip_adds_only_its_parts("Opening movie", lambda plan: plan | {"opening_skipped": True})

    def test_player_skippable_scenes_are_skipped_while_listed(self):
        # With his scene played, Ganondorf tells where the Light Arrows are, which moves the stones' hints too.
        self.assert_skip_adds_only_its_parts("Player skippable scenes", lambda plan: plan | {"cutscenes_skipped": True},
                                             told=[GANONDORF_HINT])

    def test_tutorial_messages_are_skipped_while_listed(self):
        self.assert_skip_adds_only_its_parts("Tutorial messages", lambda plan: plan | {
            "start_values": plan["start_values"] | TUTORIALS, "event_nexts": plan["event_nexts"] + TUTORIAL_NEXTS})

    def test_sarias_greeting_is_skipped_while_listed(self):
        self.assert_skip_adds_only_its_parts(
            "Saria's greeting", lambda plan: plan | {"start_values": plan["start_values"] | SARIAS_GREETING})

    def test_bridge_always_open(self):
        spoiler, plan = self.generate("17", CHESTS_ALONE | {"Rainbow Bridge": "Always open"})
        self.assertEqual(spoiler["settings"]["Rainbow Bridge"], "Always open")
        self.assertEqual(plan["start_values"], EVERY_SEED | TUTORIALS | SARIAS_GREETING
                         | {"HavePlayedEvent.GanonCastle_Adult_Field_Rainbow": True})

    def test_no_trials(self):
        spoiler, plan = self.generate("18", CHESTS_ALONE | {"Ganon's trials": "None"})
        self.assertEqual(spoiler["settings"]["Ganon's trials"], "None")
        trials = ("Forest", "Water", "Shadow", "Fire", "Light", "Spirit")
        done = {"InsideGanonCastle_Dungeon_Barrier_Count": 0, "InsideGanonCastle_IsAllBarrierClear": True,
                "HavePlayedEvent.Dm_InsideGanonCastle_0090": True, "InsideGanonCastle_Dungeon_SeeBarrierGuide": True}
        for trial in trials:
            done[f"InsideGanonCastle_Dungeon_BarrierRemove_{trial}"] = True
            done[f"HavePlayedEvent.InsideGanonCastle_Dungeon_BarrierRemove_{trial}"] = True
        self.assertEqual(plan["start_values"], DEFAULT_START_VALUES | done)

    def test_keys_not_needed(self):
        spoiler, plan = self.generate("15", CHESTS_ALONE | KEYS_NOT_NEEDED)
        self.assertEqual([spoiler["settings"][row] for row in ("Small keys", "Boss keys")], ["Not needed"] * 2)
        doors = {f"IsChainLockDoorOpen.{door}": True for door in SMALL_KEY_DOORS}
        boss_keys = {f"DungeonInfo.{dungeon}.IsGetBossKey": True for dungeon in BOSS_KEY_DUNGEONS}
        self.assertEqual(len(doors), 37)
        self.assertEqual(plan["start_values"], DEFAULT_START_VALUES | doors | boss_keys)
        self.assertEqual({entry["hash"] for entry in plan["chests"]}, {row["hash"] for row in SHUFFLED})

    def test_ganons_boss_key_is_needed_unless_its_own_setting_says_not(self):
        ganon = {"DungeonInfo.InsideGanonCastle.IsGetBossKey": True}
        spoiler, plan = self.generate("15", CHESTS_ALONE | {"Small keys": "Not needed", "Boss keys": "Not needed"})
        self.assertFalse(ganon.items() & plan["start_values"].items())
        self.assertIn("Ganon's Castle Boss Key", playthrough_steps(spoiler).values())
        spoiler, plan = self.generate("15", CHESTS_ALONE | {"Ganon's boss key": "Not needed"})
        self.assertEqual(plan["start_values"], DEFAULT_START_VALUES | ganon)
        rows = {row["hash"]: row for row in SHUFFLED}
        chests = {rows[entry["hash"]]["location"]: entry["drop_actor"] for entry in plan["chests"]}
        self.assertEqual(collections.Counter(chests.values()),
                         POOL - collections.Counter({"Item_Dungeon_BossKey": 1})
                         + collections.Counter({"TBox_Rupee_Red": 1}))
        self.assertNotIn("Ganon's Castle Boss Key", map(spoiler_item, spoiler["locations"].values()))
        self.assertEqual(list(spoiler["playthrough"].values())[-1], {"Ganon": "Triforce"})

    def test_maps_and_compasses_given_at_the_start(self):
        spoiler, plan = self.generate("14", CHESTS_ALONE | {"Maps and compasses": "Given at the start"})
        self.assertEqual(spoiler["settings"]["Maps and compasses"], "Given at the start")
        given = {f"DungeonInfo.{dungeon}.{value}": True for dungeon in MAP_DUNGEONS
                 for value in ("IsGetMap", "IsGetCompass")}
        self.assertEqual(plan["start_values"], DEFAULT_START_VALUES | given)
        self.assertEqual({entry["hash"] for entry in plan["chests"]}, {row["hash"] for row in SHUFFLED})

    def assert_maps_and_compasses(self, seed, settings, where):
        """The seed's maps and compasses, by the place that holds each, all twenty placed, each where the choice puts
        it; for each its own dungeon's area."""
        spoiler, _ = self.generate(seed, settings)
        held = {location: item for location, placed in spoiler["locations"].items()
                if (item := spoiler_item(placed)) in MAP_AND_COMPASS_HOMES}
        self.assertEqual(sorted(held.values()), sorted(MAP_AND_COMPASS_HOMES), seed)
        self.assertEqual([location for location in held if not where(location)], [], seed)
        return {location: MAP_AND_COMPASS_HOMES[item] for location, item in held.items()}

    def test_any_dungeon_puts_maps_and_compasses_in_dungeons_not_always_their_own(self):
        homes = self.assert_maps_and_compasses(ANY_DUNGEON_SEED, MAPS_IN_ANY_DUNGEON, in_a_dungeon)
        self.assertTrue([location for location, home in homes.items() if soh_area(location) != home])

    def test_overworld_puts_no_map_or_compass_in_a_dungeon(self):
        self.assert_maps_and_compasses(OVERWORLD_SEED, MAPS_IN_THE_OVERWORLD,
                                       lambda location: not in_a_dungeon(location))

    def test_maps_and_compasses_anywhere_end_at_ganon(self):
        homes = self.assert_maps_and_compasses(ANYWHERE_SEED, MAPS_ANYWHERE, lambda location: True)
        self.assertEqual({in_a_dungeon(location) for location in homes}, {True, False})
        spoiler, _ = self.assert_hints_are_true(ANYWHERE_SEED, MAPS_ANYWHERE)
        self.assertEqual(list(spoiler["playthrough"].values())[-1], {"Ganon": "Triforce"})
        self.assertEqual(self.route_out_of_reach(spoiler), [])

    def assert_boss_keys(self, seed, settings, where):
        """The seed's six boss keys by the place that holds each, each where its row puts it; for each its own
        dungeon's area."""
        spoiler, _ = self.generate(seed, settings)
        held = {location: item for location, placed in spoiler["locations"].items()
                if (item := spoiler_item(placed)) in BOSS_KEY_HOMES}
        self.assertEqual(sorted(held.values()), sorted(BOSS_KEY_HOMES), seed)
        self.assertEqual([location for location, item in held.items() if not where(location, item)], [], seed)
        return {location: BOSS_KEY_HOMES[item] for location, item in held.items()}

    def assert_ends_at_ganon_with_true_hints(self, seed, settings):
        spoiler, _ = self.assert_hints_are_true(seed, settings)
        self.assertEqual(list(spoiler["playthrough"].values())[-1], {"Ganon": "Triforce"})
        self.assertEqual(self.route_out_of_reach(spoiler), [])

    def test_boss_keys_in_any_dungeon_and_ganons_in_the_overworld(self):
        settings = {"Boss keys": "Any dungeon", "Ganon's boss key": "Overworld"}
        homes = self.assert_boss_keys(BOSS_KEYS_IN_ANY_DUNGEON_SEED, settings, lambda location, item: in_a_dungeon(
            location) == (item != "Ganon's Castle Boss Key"))
        self.assertTrue([location for location, home in homes.items() if in_a_dungeon(location) and
                         soh_area(location) != home])
        self.assert_ends_at_ganon_with_true_hints(BOSS_KEYS_IN_ANY_DUNGEON_SEED, settings)

    def test_boss_keys_in_the_overworld_and_ganons_in_any_dungeon(self):
        settings = {"Boss keys": "Overworld", "Ganon's boss key": "Any dungeon"}
        homes = self.assert_boss_keys(BOSS_KEYS_IN_THE_OVERWORLD_SEED, settings, lambda location, item: in_a_dungeon(
            location) == (item == "Ganon's Castle Boss Key"))
        self.assertNotEqual([soh_area(location) for location, home in homes.items() if home == "Ganon's Castle"],
                            ["Ganon's Castle"])
        self.assert_ends_at_ganon_with_true_hints(BOSS_KEYS_IN_THE_OVERWORLD_SEED, settings)

    def test_ganons_boss_key_away_from_the_castle_is_a_major_item(self):
        # A stone's hint that names an item draws only major items, and Ganon's boss key is one once its own row lets
        # it leave the castle. These seeds each draw such a hint for it with "Boss keys" at its default.
        for seed in GANONS_KEY_HINTED_SEEDS:
            spoiler, _ = self.generate(seed, {"Ganon's boss key": "Anywhere"})
            self.assertTrue([hint for hint in spoiler["hints"].values()
                             if ITEM_NAMES["BossKey_InsideGanonCastle"] in hint], seed)

    def test_boss_keys_anywhere_end_at_ganon(self):
        homes = self.assert_boss_keys(BOSS_KEYS_ANYWHERE_SEED, BOSS_KEYS_ANYWHERE, lambda location, item: True)
        self.assertEqual({in_a_dungeon(location) for location in homes}, {True, False})
        self.assert_ends_at_ganon_with_true_hints(BOSS_KEYS_ANYWHERE_SEED, BOSS_KEYS_ANYWHERE)

    def assert_small_keys(self, seed, settings, where):
        """The seed's small keys by the place that holds each, every key of the pool placed, each where its row puts it;
        for each its own dungeon's area."""
        spoiler, _ = self.generate(seed, settings)
        held = {location: item for location, placed in spoiler["locations"].items()
                if (item := spoiler_item(placed)) in SMALL_KEY_HOMES}
        self.assertEqual(collections.Counter(SMALL_KEY_HOMES[item] for item in held.values()), SMALL_KEYS, seed)
        self.assertEqual([location for location in held if not where(location)], [], seed)
        return {location: SMALL_KEY_HOMES[item] for location, item in held.items()}

    def test_small_keys_in_any_dungeon_not_always_their_own(self):
        homes = self.assert_small_keys(SMALL_KEYS_IN_ANY_DUNGEON_SEED, SMALL_KEYS_IN_ANY_DUNGEON, in_a_dungeon)
        self.assertTrue([location for location, home in homes.items() if soh_area(location) != home])
        self.assert_ends_at_ganon_with_true_hints(SMALL_KEYS_IN_ANY_DUNGEON_SEED, SMALL_KEYS_IN_ANY_DUNGEON)

    def test_small_keys_in_the_overworld(self):
        self.assert_small_keys(SMALL_KEYS_IN_THE_OVERWORLD_SEED, SMALL_KEYS_IN_THE_OVERWORLD,
                               lambda location: not in_a_dungeon(location))
        self.assert_ends_at_ganon_with_true_hints(SMALL_KEYS_IN_THE_OVERWORLD_SEED, SMALL_KEYS_IN_THE_OVERWORLD)

    def test_small_keys_anywhere_end_at_ganon(self):
        homes = self.assert_small_keys(SMALL_KEYS_ANYWHERE_SEED, SMALL_KEYS_ANYWHERE, lambda location: True)
        self.assertEqual({in_a_dungeon(location) for location in homes}, {True, False})
        self.assert_ends_at_ganon_with_true_hints(SMALL_KEYS_ANYWHERE_SEED, SMALL_KEYS_ANYWHERE)

    def test_a_small_key_that_may_leave_is_named_for_its_dungeon_wherever_it_lands(self):
        # A chest, a gift or a loose spot gives each by its copy's name, the two keys of the loose spots too, so that
        # the program patch counts it for its own dungeon.
        spoiler, plan = self.generate(SMALL_KEYS_ANYWHERE_SEED, SMALL_KEYS_ANYWHERE)
        homes = self.assert_small_keys(SMALL_KEYS_ANYWHERE_SEED, SMALL_KEYS_ANYWHERE, lambda location: True)
        given = placed_remake_items(spoiler, plan)
        self.assertEqual({location: given[location] for location, home in homes.items()
                          if given[location] != f"SmallKey_{DUNGEON_FOLDERS[home]}"}, {})
        self.assertEqual(sorted(name for name in plan["dungeon_item_copies"] if name.startswith("SmallKey_")),
                         sorted(f"SmallKey_{folder}" for folder in SMALL_KEY_DUNGEONS))

    def test_any_key_fits_any_lock_draws_as_anywhere_and_names_no_dungeon(self):
        # One kind of small key changes only the game: the fill and the logic are Anywhere's, whose draw of this seed
        # ends at Ganon with every route step in reach and only true hints (test_small_keys_anywhere_end_at_ganon). The
        # log names every small key, a thief's in the Gerudo Fortress too, as the game's own Small Key, a hint names it
        # as the game does, and the plan gives the game's own key wherever one lies.
        anywhere, _ = self.generate(SMALL_KEYS_ANYWHERE_SEED, SMALL_KEYS_ANYWHERE)
        spoiler, plan = self.generate(SMALL_KEYS_ANYWHERE_SEED, ANY_KEY_FITS_ANY_LOCK)

        def one_kind(placed):
            if isinstance(placed, dict):
                return {key: one_kind(value) for key, value in placed.items()}
            return "Small Key" if placed in SMALL_KEY_HOMES or placed == "Gerudo Fortress Small Key" else placed

        for part in ("locations", "playthrough"):
            self.assertEqual(spoiler[part], one_kind(anywhere[part]), part)
        phrases = {phrase: ITEM_NAMES[SMALL_KEY] for copy, phrase in ITEM_NAMES.items() if copy.startswith("SmallKey_")}

        def as_one_kind(hint):
            return re.sub("|".join(map(re.escape, phrases)), lambda found: phrases[found[0]], hint)

        self.assertEqual(spoiler["hints from characters"], {name: list(map(as_one_kind, lines))
                                                            for name, lines in anywhere["hints from characters"].items()})
        self.assertEqual(spoiler["hints"], {stone: as_one_kind(hint) for stone, hint in anywhere["hints"].items()})
        self.assertTrue([hint for hint in spoiler["hints"].values() if ITEM_NAMES[SMALL_KEY] in hint])
        keys = [location for location, placed in spoiler["locations"].items() if spoiler_item(placed) == "Small Key"]
        given = placed_remake_items(spoiler, plan)
        self.assertEqual(collections.Counter(given[location] for location in keys), {SMALL_KEY: SMALL_KEYS.total()})
        self.assertNotIn("dungeon_item_copies", plan)
        steps = playthrough_steps(spoiler)
        self.assertEqual([steps[location] for location in THIEVES_KEYS], ["Small Key"] * len(THIEVES_KEYS))

    def test_no_dungeon_item_on_a_holder_not_seen_to_count_it(self):
        # A Gold Skulltula's token, a song place, a reward's scene and a gift that names its item by a parameter no copy
        # was seen given by do not take a map, a compass or a key, while each holds other items. Three started songs
        # leave their places to the pool.
        unseen_gifts = {row["location"] for row in GIFT_SITES if row["param"] not in SEEN_GIFT_PARAMS}
        unseen = ({row["location"] for row in SKULLTULAS} | {row["location"] for row in SONG_PLACES} |
                  {row["location"] for row in REWARD_SITES} | unseen_gifts)
        held = collections.Counter()
        free_song_places = 0
        anywhere = MAPS_ANYWHERE | BOSS_KEYS_ANYWHERE | SMALL_KEYS_ANYWHERE | EVERY_HOLDER
        for settings in (anywhere, anywhere | SONGS_STARTED):
            for seed in map(str, range(1, 11)):
                homes = self.assert_maps_and_compasses(seed, settings, lambda location: True)
                homes |= self.assert_boss_keys(seed, settings, lambda location, item: True)
                homes |= self.assert_small_keys(seed, settings, lambda location: True)
                self.assertFalse(homes.keys() & unseen, (seed, settings))
                spoiler, _ = self.generate(seed, settings)
                held.update(spoiler_item(spoiler["locations"][location]) for location in unseen)
                free_song_places += sum(spoiler_item(spoiler["locations"][row["location"]]) not in START_SONGS
                                        for row in SONG_PLACES)
        self.assertGreater(len(held), 20)
        self.assertGreater(free_song_places, 0)

    def test_no_place_holds_a_key_map_or_compass_the_start_makes_useless(self):
        # SoH's pool leaves out the keys of "Not needed" and the maps and compasses given at the start. No shuffled
        # place holds one, by the spoiler log or by what the plan has it give, loose spots among them.
        for settings, items, names in ((MAPS_GIVEN, MAPS_AND_COMPASSES, (" Map", " Compass")),
                                       (KEYS_NOT_NEEDED, KEYS, (" Small Key", " Boss Key"))):
            for seed in map(str, range(1, 21)):
                spoiler, plan = self.generate(seed, settings)
                named = [item for item in map(spoiler_item, spoiler["locations"].values()) if item.endswith(names)]
                given = [item for item in placed_remake_items(spoiler, plan).values() if item in items]
                self.assertEqual((named, given), ([], []), (settings, seed))

    def test_the_places_of_what_the_start_makes_useless_hold_the_pool(self):
        # A Red Rupee joins the pool for each item left out, as SoH's pool puts junk in its place, and the seed still
        # ends at Ganon with its route in reach and its hints true.
        rows = {row["hash"]: row for row in SHUFFLED}
        for settings, items in ((MAPS_GIVEN, MAPS_AND_COMPASSES), (KEYS_NOT_NEEDED, KEYS),
                                (MAPS_GIVEN | KEYS_NOT_NEEDED, MAPS_AND_COMPASSES | KEYS)):
            spoiler, plan = self.assert_hints_are_true("1", CHESTS_ALONE | settings)
            chests = {rows[entry["hash"]]["location"]: entry["drop_actor"] for entry in plan["chests"]}
            left_out = collections.Counter({item: POOL[item] for item in items})
            self.assertEqual(collections.Counter(chests.values()),
                             POOL - left_out + collections.Counter({"TBox_Rupee_Red": left_out.total()}), settings)
            self.assertEqual(list(spoiler["playthrough"].values())[-1], {"Ganon": "Triforce"}, settings)
            self.assertEqual(self.route_out_of_reach(spoiler), [], settings)

    def test_lens_never_needed_leaves_the_lens_off_the_route(self):
        for seed in range(330, 345):
            needed, _ = self.generate(str(seed), CHESTS_ALONE)
            never, _ = self.generate(str(seed), CHESTS_ALONE | {"Lens of Truth": "Never needed"})
            self.assertIn("Lens of Truth", playthrough_steps(needed).values())
            self.assertNotIn("Lens of Truth", playthrough_steps(never).values())
            self.assertIn("Bongo Bongo", playthrough_steps(never))

    def assert_every_setting_changed_at_once(self, seeds):
        # A scene's place is a step whatever it holds (fill.cpp, scenePlaces), and the Lens is never needed, so only
        # there may it stand on the route.
        scene_places = REWARD_AREAS.keys() - {"Gift from Rauru"} | {
            "GF Freed All Carpenters", "Market ToT Light Arrow Cutscene", "HC Malon Egg", "Kak Anju as Adult",
            "HC Zeldas Letter"}
        for seed in seeds:
            spoiler, _ = self.generate(str(seed), EVERY_SETTING_CHANGED | NO_HINTS)
            lens = {place for place, item in playthrough_steps(spoiler).items() if item == "Lens of Truth"}
            self.assertLessEqual(lens, scene_places, seed)
            # No shuffled place, the nine reward places among them, holds an item the seed starts with.
            placed = {spoiler_item(item) for item in spoiler["locations"].values()}
            self.assertFalse(placed & set(EVERY_SETTING_CHANGED["Start with"]), seed)
            self.assertEqual(list(spoiler["playthrough"].values())[-1], {"Ganon": "Triforce"}, seed)

    def test_every_setting_changed_at_once_400_to_419(self):
        self.assert_every_setting_changed_at_once(range(400, 420))

    def test_every_setting_changed_at_once_420_to_439(self):
        self.assert_every_setting_changed_at_once(range(420, 440))

    def test_every_setting_changed_at_once_440_to_459(self):
        self.assert_every_setting_changed_at_once(range(440, 460))

    def test_every_setting_changed_at_once_460_to_479(self):
        self.assert_every_setting_changed_at_once(range(460, 480))

    def test_every_setting_changed_at_once_480_to_499(self):
        self.assert_every_setting_changed_at_once(range(480, 500))

    def assert_shop_slots_sell_the_pool(self, spoiler, plan, slots):
        """The plan's shop slots that sell an item are the given rows, in table order, each with the spoiler log's item
        and a cheap price, and the shuffled chests and slots hold the pool and a Red Rupee for each slot. Every other
        slot sells one of SoH's goods at the game's price, the first of SoH's list."""
        self.assertEqual(shop_rows(sales(plan)), slots)
        for row, entry in zip(slots, sales(plan)):
            placed = spoiler["locations"][row["location"]]
            self.assertEqual(list(placed), ["item", "price"], row["location"])
            self.assertIn((entry["item"], placed["item"]), ITEM_PAIRS, row["location"])
            # SoH's cheap balanced prices.
            self.assertEqual(entry["price"], placed["price"])
            self.assertIn(entry["price"], range(0, 100, 5))
        kept = [row for row in SHOP_SLOTS if row not in slots]
        self.assertEqual(shop_rows(kept_goods(plan)), kept)
        held = [spoiler["locations"][row["location"]] for row in kept]
        self.assertEqual(collections.Counter(placed["item"] for placed in held),
                         collections.Counter(map(goods_name, SOH_KEPT_GOODS[:len(kept)])))
        for row, entry, placed in zip(kept, kept_goods(plan), held):
            goods = KEPT_GOODS[placed["item"]]
            self.assertEqual((entry["goods"], placed["price"]), (goods["goods"], int(goods["price"])), row["location"])
        rows = {row["hash"]: row for row in SHUFFLED}
        chests = {rows[entry["hash"]]["location"]: entry["drop_actor"] for entry in plan["chests"]}
        self.assertEqual(collections.Counter(chests.values()) + collections.Counter(e["item"] for e in sales(plan)),
                         POOL + collections.Counter({"TBox_Rupee_Red": len(slots)}))

    def test_each_count_shuffles_the_first_goods_of_every_shop_in_its_order(self):
        for words, count in SHOP_COUNTS.items():
            with self.subTest(words):
                spoiler, plan = self.generate("19", CHESTS_ALONE | {"Shop goods": words})
                self.assertEqual(spoiler["settings"]["Shop goods"], words)
                self.assert_shop_slots_sell_the_pool(spoiler, plan, shuffled_shop_slots(count))

    def test_a_random_number_per_shop_shuffles_one_to_seven_of_its_first_goods(self):
        counts = collections.Counter()
        for seed in range(520, 530):
            spoiler, plan = self.generate(str(seed), CHESTS_ALONE | SHOPS_AT_RANDOM)
            self.assertEqual(spoiler["settings"]["Shop goods"], "A random number per shop")
            rows = shop_rows(sales(plan))
            numbers = collections.defaultdict(set)
            for row in rows:
                numbers[shop_of(row)].add(int(row["number"]))
            self.assertEqual(set(numbers), {shop_of(row) for row in SHOP_SLOTS}, seed)
            for shop, taken in numbers.items():
                self.assertIn(len(taken), range(1, 8), (seed, shop))
                self.assertEqual(taken, set(SHOPSANITY_ORDER[:len(taken)]), (seed, shop))
                counts[len(taken)] += 1
            self.assertEqual(rows, [row for row in SHOP_SLOTS if row in rows], seed)
            self.assert_shop_slots_sell_the_pool(spoiler, plan, rows)
        self.assertEqual(set(counts), set(range(1, 8)))

    def test_seven_per_shop_sells_a_deku_shield_a_child_in_a_closed_forest_reaches(self):
        # The way out of a closed forest waits for Queen Gohma, whose door asks for a nut sent back with a Deku Shield,
        # and the logic counts only a shield Link buys. The one shelf each shop keeps at seven sells it somewhere.
        for seed in map(str, range(19, 24)):
            spoiler, _ = self.generate(seed, SEVEN_PER_SHOP)
            self.assertEqual(spoiler["settings"]["Kokiri Forest"], "Closed")
            self.assertEqual([spoiler_item(placed) for placed in spoiler["locations"].values()].count(
                "Buy Deku Shield"), 1, seed)
            self.assertTrue(reach.reachable("Queen Gohma", *spoiler["locations"].items(),
                                            settings=spoiler["settings"]), seed)

    def test_a_started_fairy_ocarina_with_shop_goods_shuffled_makes_a_seed(self):
        # A child in a closed forest learns no song before he leaves it, so the ocarina he starts with takes him
        # nowhere until then. Seed 3's route buys the Deku Shield from a kept shelf before its first song.
        log, _ = self.generate("3", SHOPS_SHUFFLED | {"Gifts": [], "Start with": ["Fairy Ocarina"]})
        given = {spoiler_item(item): number for number, steps in enumerate(log["playthrough"].values())
                 for item in steps.values()}
        self.assertLess(given["Buy Deku Shield"], min(given[song] for song in SONGS if song in given))
        self.assertEqual(list(log["playthrough"].values())[-1], {"Ganon": "Triforce"})
        self.assertEqual(self.route_out_of_reach(log), [])

    def shop_prices(self, seed, settings):
        spoiler, plan = self.generate(seed, SHOPS_SHUFFLED | settings)
        self.assertEqual({key: spoiler["settings"][key] for key in settings}, settings)
        prices = {row["location"]: entry["price"] for row, entry in zip(shop_rows(sales(plan)), sales(plan))}
        self.assertEqual(prices, {location: spoiler["locations"][location]["price"] for location in prices})
        return prices

    def test_vanilla_prices_are_each_slots_own(self):
        prices = self.shop_prices("19", {"Shop prices": "Vanilla"})
        # A poe costs 200 and a fish 50 at the Market Potion Shop. 20, 15 and 30 bombchus cost 240, 210 and 300.
        self.assertEqual({location: prices[location] for location in (
            "Market Potion Shop Item 7", "Market Potion Shop Item 8", "Market Bombchu Shop Item 5",
            "Market Bombchu Shop Item 7", "Market Bombchu Shop Item 8")}, {
            "Market Potion Shop Item 7": 200, "Market Potion Shop Item 8": 50, "Market Bombchu Shop Item 5": 240,
            "Market Bombchu Shop Item 7": 210, "Market Bombchu Shop Item 8": 300})
        self.assertEqual(self.shop_prices("20", {"Shop prices": "Vanilla"}), prices)

    def test_balanced_prices_go_past_cheap_ones(self):
        prices = [price for seed in ("19", "20")
                  for price in self.shop_prices(seed, {"Shop prices": "Balanced"}).values()]
        self.assertLessEqual(set(prices), set(range(0, 300, 5)))
        self.assertGreater(max(prices), 95)

    def test_one_price_for_every_slot(self):
        prices = self.shop_prices("19", {"Shop prices": "One price", "Shop price": 135})
        self.assertEqual(set(prices.values()), {135})

    def test_prices_between_two_prices(self):
        prices = self.shop_prices("19", {"Shop prices": "Between two prices", "Shop price range": [40, 60]})
        self.assertLessEqual(set(prices.values()), set(range(40, 61)))
        self.assertGreater(len(set(prices.values())), 1)

    def test_shops_sell_no_dungeon_item_and_nothing_a_shop_may_refuse(self):
        sold = collections.Counter()
        for seed in range(500, 520):
            spoiler, plan = self.generate(str(seed), SHOPS_SHUFFLED)
            self.assertEqual(list(spoiler["playthrough"].values())[-1], {"Ganon": "Triforce"}, seed)
            sold.update(entry["item"] for entry in sales(plan))
        self.assertFalse(sold.keys() & (KEPT_FROM_SHOPS | KEYS | MAPS_AND_COMPASSES), sold)

    def test_gifts_shuffled(self):
        spoiler, plan = self.generate("21", CHESTS_ALONE | GIFTS_SHUFFLED)
        self.assertEqual(spoiler["settings"]["Gifts"], GIFT_GROUPS)
        sites = gift_sites(plan)
        self.assertIn(AGONY_GUIDE_SHUT, plan["event_texts"])
        self.assertEqual([location for location, _ in sites], list(GIFT_LOCATIONS.values()))
        for location, item in sites:
            self.assertIn((item, spoiler["locations"][location]), ITEM_PAIRS, location)
        rows = {row["hash"]: row for row in SHUFFLED}
        chests = {rows[entry["hash"]]["location"]: entry["drop_actor"] for entry in plan["chests"]}
        self.assertEqual(collections.Counter(chests.values()) + collections.Counter(dict(sites).values()),
                         POOL + GIFT_POOL)

    def test_shuffled_is_every_gift_group_of_its_release_and_vanilla_is_none(self):
        # No release shuffled an egg, a Deku Scrub or a Great Fairy.
        for seed in ("21", "22"):
            self.assertEqual(self.run_seedgen(seed, {"Gifts": RELEASED_GIFT_GROUPS}),
                             self.run_seedgen(seed, {"Gifts": "Shuffled"}))
            self.assertEqual(self.run_seedgen(seed, {"Gifts": []}), self.run_seedgen(seed, {"Gifts": "Vanilla"}))

    def test_a_gift_group_named_twice_is_named_once(self):
        self.assertEqual(self.run_seedgen("21", {"Gifts": ["Minigames", "Minigames"]}),
                         self.run_seedgen("21", {"Gifts": ["Minigames"]}))

    def test_with_characters_alone_no_place_gives_a_bigger_stick_or_nut_bag(self):
        # The Deku theater and the bag scrubs give a bag by what Link holds: the bigger to a Link without it, the
        # biggest to a Link with it. With the theater's prizes shuffled and the scrubs kept, a Link who bought from a
        # scrub first would get the bigger bag there and again from the theater's placed prize, and never the biggest.
        # So the theater and the scrubs share a group, and Characters keeps the theater as the game has it.
        bags = {"Item_StickBag_Medium", "Item_StickBag_Large", "Item_NutBag_Medium", "Item_NutBag_Large"}
        for seed in map(str, range(1, 11)):
            spoiler, plan = self.generate(seed, {"Gifts": ["Characters"]})
            self.assertFalse(bags & set(placed_remake_items(spoiler, plan).values()), seed)

    def test_a_shuffled_scrub_offers_what_it_sells(self):
        # The crater's scrub and the field's show one offer, so the crater's sale shows a copy of it under a label of
        # its own, at the event the table names.
        lines = [row for row in PRIZE_LINES if row["label"].startswith("Enemy_Scrub_Business")]
        self.assertEqual({row["places"] for row in lines}, {"LW Deku Scrub Near Bridge", "LW Deku Scrub Grotto Front",
                                                            "HF Deku Scrub Grotto", "DMC Deku Scrub"})
        copies = [row for row in lines if row["copy_of"]]
        self.assertEqual([row["places"] for row in copies], ["DMC Deku Scrub"])
        for seed in ("33", "34"):
            spoiler, plan = self.generate(seed, DEKU_SCRUBS_SHUFFLED)
            held = held_names(spoiler, plan)
            written = {(entry["file"], entry["label"]): entry for entry in plan["message_texts"]}
            for row in lines:
                entry = written[(row["file"], row["label"])]
                self.assertEqual(entry.get("copy_of", ""), row["copy_of"], row["label"])
                self.assertEqual(plain(entry["text"]),
                                 plain(filled(row["sentence"], [held[place] for place in places_of(row)])), seed)
            for row in copies:
                flow, event, param = row["shown_at"].split(":")
                self.assertIn({"flow": flow, "event": event, "param": param,
                               "text": row["file"].removesuffix(".msbt") + ":" + row["label"]}, plan["event_texts"])
            # With the scrubs as the game has them, their offers are the game's.
            _, kept = self.generate(seed, {"Gifts": RELEASED_GIFT_GROUPS})
            self.assertFalse({(row["file"], row["label"]) for row in lines}
                             & {(entry["file"], entry["label"]) for entry in kept["message_texts"]})
            self.assertFalse([entry for entry in kept["event_texts"] if entry["flow"] == SCRUB_FLOW])

    def test_one_gift_group_shuffles_its_places_alone(self):
        kept_on_route = 0
        for group in GIFT_GROUPS:
            spoiler, plan = self.generate("21", CHESTS_ALONE | {"Gifts": [group]})
            self.assertEqual(spoiler["settings"]["Gifts"], [group])
            places = [location for location in dict.fromkeys(GIFT_LOCATIONS.values()) if GIFT_GROUP[location] == group]
            sites = gift_sites(plan)
            self.assertEqual(list(dict.fromkeys(location for location, _ in sites)), places, group)
            self.assertEqual(AGONY_GUIDE_SHUT in plan["event_texts"], group == "House of Skulltula")
            kept = GIFT_GROUP.keys() - set(places)
            self.assertFalse(kept & spoiler["locations"].keys(), group)
            vanilla = {row["location"]: row["item"] for row in GIFT_SITES}
            for location, item in playthrough_steps(spoiler).items():
                if location in kept:
                    kept_on_route += 1
                    self.assertIn((vanilla[location], item), ITEM_PAIRS, location)
            rows = {row["hash"]: row for row in SHUFFLED}
            chests = {rows[entry["hash"]]["location"]: entry["drop_actor"] for entry in plan["chests"]}
            self.assertEqual(collections.Counter(chests.values()) + collections.Counter(dict(sites).values()),
                             POOL + collections.Counter(POOLED_AS_SOH.get(location, vanilla[location])
                                                        for location in places), group)
        self.assertTrue(kept_on_route)

    def test_the_gift_places_of_an_item_that_comes_in_steps_share_a_group(self):
        # A kept place gives the next step by what Link holds, and a shuffled one gives one step, so an item whose steps
        # sat in two groups could leave its last step out of a player's reach.
        for item, steps in START_STEPS.items():
            groups = {row["group"] for row in GIFT_SITES if {row["gives"], row["item"]} & set(steps)}
            self.assertLessEqual(len(groups), 1, (item, groups))

    def test_a_gift_given_at_two_sites_gives_one_item(self):
        given = collections.defaultdict(set)
        for seed in map(str, range(22, 27)):
            _, plan = self.generate(seed, GIFTS_SHUFFLED)
            items = collections.defaultdict(set)
            for location, item in gift_sites(plan):
                items[location].add(item)
            for location, item in items.items():
                self.assertEqual(len(item), 1, (seed, location))
                given[location] |= item
        twice = {location for location, sites in collections.Counter(GIFT_LOCATIONS.values()).items() if sites > 1}
        self.assertTrue(twice)
        self.assertTrue(any(len(given[location]) > 1 for location in twice))

    def test_what_a_shop_may_refuse_goes_to_any_other_shuffled_place(self):
        # Gifts bring the bottles and 20 Bombchus into the pool. They stay out of shops, as the Bomb Bag and 5 Bombchus
        # do, and each may sit at a gift.
        sold, given = collections.Counter(), collections.Counter()
        for seed in range(520, 540):
            _, plan = self.generate(str(seed), SHOPS_SHUFFLED | GIFTS_SHUFFLED)
            sold.update(entry["item"] for entry in sales(plan))
            given.update(item for _, item in gift_sites(plan))
        self.assertFalse(sold.keys() & KEPT_FROM_SHOPS, sold)
        self.assertTrue(given.keys() & KEPT_FROM_SHOPS, given)

    def test_a_gift_can_hold_the_bow_and_the_slingshot(self):
        given = collections.Counter()
        for settings in (GIFTS_SHUFFLED, GIFTS_SHUFFLED | SHOPS_SHUFFLED):
            for seed in range(540, 560):
                _, plan = self.generate(str(seed), settings)
                given.update(item for _, item in gift_sites(plan))
        self.assertLessEqual(WEAPONS_WITH_CONTAINERS, given.keys(), given)

    def test_gifts_give_no_dungeon_item(self):
        given = collections.Counter()
        for seed in range(700, 720):
            _, plan = self.generate(str(seed), GIFTS_SHUFFLED)
            given.update(item for _, item in gift_sites(plan))
        self.assertFalse(given.keys() & (KEYS | MAPS_AND_COMPASSES | {"Obj_MiniGame_SmallKey"}), given)
        self.assertGreater(len(given), len(GIFT_POOL))

    def test_a_route_that_takes_gifts_is_in_reach_in_its_sphere(self):
        # Seed 10's route takes the Iron Boots from the crater's scrub, a Hookshot from the frogs in the rain and the
        # Goron Tunic from Talon's chickens, among other gifts.
        log, plan = self.generate("10", GIFTS_SHUFFLED)
        vanilla = {row["location"]: row["item"] for row in GIFT_SITES}
        self.assertTrue(any(location in playthrough_steps(log) and item != vanilla[location]
                            for location, item in gift_sites(plan)))
        self.assertEqual(list(log["playthrough"].values())[-1], {"Ganon": "Triforce"})
        self.assertEqual(self.route_out_of_reach(log), [])

    def test_hints_name_gifts_truly(self):
        # Seed 26 hints at three gifts by their sentences: the Colossus's Great Fairy, the Deku Theater's Skull Mask
        # prize and Zelda's scene in the Temple of Time.
        spoiler, plan = self.assert_hints_are_true("26", CHESTS_ALONE | GIFTS_SHUFFLED)
        sentences = {plain(filled(CHEST_SENTENCES[location], [ITEM_NAMES[item]]))
                     for location, item in gift_sites(plan)}
        self.assertTrue(sentences & set(spoiler["hints"].values()))

    def test_each_bag_prize_gives_its_placed_item_at_every_site(self):
        spoiler, plan = self.generate("31", GIFTS_SHUFFLED)
        sites = collections.defaultdict(list)
        for location, item in gift_sites(plan):
            sites[location].append(item)
        for location in BAG_PRIZES:
            self.assertEqual(len(sites[location]), list(GIFT_LOCATIONS.values()).count(location), location)
            self.assertGreater(len(sites[location]), 1, location)
            self.assertEqual(len(set(sites[location])), 1, location)
            self.assertIn((sites[location][0], spoiler["locations"][location]), ITEM_PAIRS, location)

    def test_a_bigger_bag_has_one_name_wherever_it_lands(self):
        landed = collections.Counter()
        for seed in map(str, range(1400, 1410)):
            spoiler, plan = self.generate(seed, GIFTS_SHUFFLED | LOOSE_SHUFFLED | SKULLTULAS_SHUFFLED)
            for location, item in placed_remake_items(spoiler, plan).items():
                if (bag := spoiler_item(spoiler["locations"][location])) in BIGGER_BAGS:
                    self.assertEqual(item, BIGGER_BAGS[bag], (seed, location))
                    landed[bag] += 1
        self.assertEqual(landed, collections.Counter({bag: 10 for bag in BIGGER_BAGS}))

    def test_bigger_bags_stay_out_of_shops(self):
        # As the Bomb Bag: no shelf has been seen to sell a bag.
        sold, landed = collections.Counter(), 0
        for seed in map(str, range(1410, 1420)):
            spoiler, plan = self.generate(seed, SHOPS_SHUFFLED | GIFTS_SHUFFLED)
            sold.update(entry["item"] for entry in sales(plan))
            landed += sum(spoiler_item(placed) in BIGGER_BAGS for placed in spoiler["locations"].values())
        self.assertFalse(sold.keys() & set(BIGGER_BAGS.values()), sold)
        self.assertEqual(landed, 10 * len(BIGGER_BAGS))

    def assert_bags_count_for_nothing(self, item, bags, target, others=()):
        """Some seed puts one of the bags in reach before any copy of the item. With every copy held back, and every
        copy of the others that also reach the target, the target stays out of reach, and the item where that bag lies
        would reach it."""
        for seed in map(str, range(1420, 1560)):
            spoiler, _ = self.generate(seed, GIFTS_SHUFFLED)
            settings = spoiler["settings"]
            held = [(location, "Green Rupee" if placed in {item, *others} else placed)
                    for location, placed in spoiler["locations"].items()]
            early = [location for location, placed in spoiler["locations"].items()
                     if placed in bags and location != target and reach.reachable(location, *held, settings=settings)]
            if early:
                self.assertFalse(reach.reachable(target, *held, settings=settings), seed)
                self.assertTrue(reach.reachable(target, *held, (early[0], item), settings=settings), seed)
                return
        self.fail(f"no seed puts {bags} in reach before {item}")

    def test_a_bigger_quiver_or_bullet_bag_is_no_weapon(self):
        self.assert_bags_count_for_nothing("Progressive Bow", {"Big Quiver", "Biggest Quiver"},
                                           "Kak Shooting Gallery Reward")
        self.assert_bags_count_for_nothing("Progressive Slingshot",
                                           {"Big Deku Seed Bullet Bag", "Biggest Deku Seed Bullet Bag"},
                                           "LW Target in Woods", others=("Boomerang",))

    def test_a_start_with_the_bows_40_arrows_shuffles_no_bigger_quiver(self):
        # The start holds the bigger quiver, so the Kakariko gallery adds no copy of it to the pool.
        spoiler, plan = self.generate("1480", GIFTS_SHUFFLED | {"Start with": ["Fairy Bow (40 arrows)"]})
        self.assertNotIn("Item_Quiver_Medium", placed_remake_items(spoiler, plan).values())
        self.assertIn("Item_Quiver_Medium", placed_remake_items(*self.generate("1480", GIFTS_SHUFFLED)).values())

    def test_the_eggs_the_letter_the_receipt_and_the_sword_go_only_to_places_that_give_them(self):
        # With its group ticked each is an item of the pool. No copy of one on the ground or on a shelf has been seen to
        # give one, nor on a Gold Skulltula but the sword, so each goes to a chest, a gift or a reward's place, as the
        # Gerudo Pass does, and the sword also to a skulltula.
        settings = ({"Gifts": sorted({group for group, _ in KEPT_IN_CHESTS_AND_CALLS.values()})} | REWARDS_SHUFFLED
                    | SHOPS_SHUFFLED | SKULLTULAS_SHUFFLED | LOOSE_SHUFFLED)
        chests = {row["location"] for row in SHUFFLED}
        skulltulas = {row["location"] for row in SKULLTULAS}
        kinds, moved = collections.defaultdict(set), set()
        for seed in map(str, range(660, 680)):
            spoiler, plan = self.generate(seed, settings)
            sites = dict(gift_sites(plan))
            placed = placed_remake_items(spoiler, plan)
            for item, (_, place) in KEPT_IN_CHESTS_AND_CALLS.items():
                self.assertIn((sites[place], spoiler["locations"][place]), ITEM_PAIRS, (seed, place))
                at = [location for location, held in placed.items() if held == item]
                self.assertEqual(len(at), 1, (seed, item))
                kinds[item].add("chest" if at[0] in chests else "gift" if at[0] in GIFT_LOCATIONS.values()
                                else "reward place" if at[0] in REWARD_AREAS
                                else "skulltula" if at[0] in skulltulas else at[0])
                if at[0] != place:
                    moved.add(item)
        self.assertEqual(moved, KEPT_IN_CHESTS_AND_CALLS.keys())
        for item, found in kinds.items():
            given = {"chest", "gift", "reward place"} | ({"skulltula"} if item == "Item_Sword_Biggoron" else set())
            self.assertLessEqual(found, given, item)

    def test_biggoron_quest_shuffles_its_places_as_soh_does_with_adult_trade_off(self):
        # SoH's pool with adult trade off holds the Claim Check and Biggoron's sword and no Pocket Egg, and Biggoron's
        # place asks for the receipt, so no route takes a step of the chain. With his place shuffled, the plan has him
        # give once without completing the trade quest and starts the record his wait counts from.
        # Mido's hint sends an event of his own flow on, so these seeds leave his hint out. Seed 2014's route takes the
        # Claim Check's place.
        on_route = []
        for seed in map(str, range(2000, 2020)):
            spoiler, plan = self.generate(seed, {"Gifts": ["Biggoron Quest"], **NO_CHARACTER_HINTS})
            placed = list(placed_remake_items(spoiler, plan).values())
            self.assertEqual([placed.count(item) for item in ("Item_ClaimCheck", "Item_Sword_Biggoron")], [1, 1])
            self.assertNotIn("Item_PocketEgg", placed)
            steps = playthrough_steps(spoiler)
            self.assertFalse([step for step in steps if "Trade" in step and step != "DMT Trade Claim Check"], seed)
            if "DMT Trade Claim Check" in steps:
                on_route.append(seed)
            # His own expression reads his claim.
            own = [entry for entry in plan["expressions"] if entry["all_of"][0] in plan["claims"]]
            self.assertTrue([entry for entry in plan["event_nexts"] if entry not in DAMPES_RACE_NEXTS] and own, seed)
            self.assertEqual(plan["start_values"]["GetSwordBigGoron_ElapsedTime"], 1)
            self.assertEqual(self.route_out_of_reach(spoiler), [])
        self.assertIn("2014", on_route)
        _, plan = self.generate("2000", {"Gifts": [group for group in GIFT_GROUPS if group != "Biggoron Quest"],
                                         **NO_CHARACTER_HINTS})
        _, story = self.generate("2000", {"Gifts": ["Story gifts", "Gerudo Pass"], **NO_CHARACTER_HINTS})
        # The Lost Woods target's row comes with "Minigames", which the first plan ticks.
        target = {"flow": "Event/EventFlow/Dm_LostWood_0040.bfevfl.zs", "event": "Event38", "next": "Event35"}
        self.assertEqual(([entry for entry in plan["event_nexts"] if entry != target], plan["expressions"]),
                         (story["event_nexts"], [DANCE_EXPRESSION, STONE_CHECK, *SON_EXPRESSIONS, EIGHT_BOSSES,
                                                 GATEKEEPER_EXPRESSION, *GERUDO_EXPRESSIONS]))
        self.assertNotIn("GetSwordBigGoron_ElapsedTime", plan["start_values"])

    def test_with_malons_place_shuffled_the_vine_hatch_asks_for_the_weird_egg(self):
        # The area at the top of the vine climb hatches the Chicken for any Link while the castle quest is at Step03,
        # the step Malon's talk writes. With her place shuffled, it stands only for a Link whose save says he got the
        # egg.
        for gifts in (["Malon's Egg"], [group for group in GIFT_GROUPS if group != "Malon's Egg"]):
            _, plan = self.generate("21", {"Gifts": gifts})
            self.assertEqual(VINE_HATCH in plan["presences"], "Malon's Egg" in gifts, gifts)

    def test_a_route_with_the_weird_egg_elsewhere_still_meets_zelda(self):
        # Talon at the castle wakes for the Chicken, and the way to Zelda's courtyard climbs past him. The moat's two
        # places wait for Zelda met, so every route takes the Weird Egg's place and Malon's in a sphere before them.
        for seed in map(str, range(40, 50)):
            log, _ = self.generate(seed, CHESTS_ALONE | {"Gifts": ["Malon's Egg"]})
            sphere = {step: number for number, steps in enumerate(log["playthrough"].values()) for step in steps}
            egg = next(place for place, item in playthrough_steps(log).items() if item == "Weird Egg")
            for earlier in (egg, "HC Malon Egg"):
                for moat in ("HF Ocarina of Time Item", "Song from Ocarina of Time"):
                    self.assertLess(sphere[earlier], sphere[moat], (seed, earlier, moat))
            self.assertEqual(self.route_out_of_reach(log), [])

    def test_a_route_with_zeldas_letter_elsewhere_still_meets_zelda(self):
        # Impa's and Saria's lessons, the moat and Kakariko's gate wait for Zelda met, whatever her place gives. With
        # her place shuffled, every route takes it in a sphere before both of the moat's places, and some seeds put her
        # letter elsewhere.
        elsewhere = 0
        for seed in map(str, range(50, 60)):
            log, _ = self.generate(seed, CHESTS_ALONE | {"Gifts": ["Zelda's Letter"]})
            sphere = {step: number for number, steps in enumerate(log["playthrough"].values()) for step in steps}
            for moat in ("HF Ocarina of Time Item", "Song from Ocarina of Time"):
                self.assertLess(sphere["HC Zeldas Letter"], sphere[moat], (seed, moat))
            elsewhere += log["locations"]["HC Zeldas Letter"] != "Zelda's Letter"
            self.assertEqual(self.route_out_of_reach(log), [])
        self.assertTrue(elsewhere)

    def test_a_child_meets_zelda_with_what_the_lost_dog_holds(self):
        # A child brings the lost dog home at night from the start. Seed 11 puts the Weird Egg there, and its route
        # takes the egg to wake Talon on the way to Zelda.
        log, _ = self.generate("11", GIFTS_SHUFFLED)
        self.assertIn("Market Lost Dog", playthrough_steps(log))
        without_the_dog = {**log["locations"], "Market Lost Dog": "Green Rupee"}
        self.assertFalse(reach.reachable("Song from Impa", *without_the_dog.items(), settings=log["settings"]))
        self.assertEqual(self.route_out_of_reach(log), [])

    def assert_gifts_give_what_is_placed(self, gifts, seeds):
        """Each place of gifts writes the item placed there at its one event, and each item, wherever it lands, goes by
        its one name. Returns the kinds of place each item landed at, every item having left its own place in at least one
        seed."""
        settings = GIFTS_SHUFFLED | REWARDS_SHUFFLED | SHOPS_SHUFFLED | SKULLTULAS_SHUFFLED | LOOSE_SHUFFLED
        chests = {row["location"] for row in SHUFFLED}
        shops = {row["location"] for row in SHOP_SLOTS}
        skulltulas = {row["location"] for row in SKULLTULAS}
        kinds, moved = collections.defaultdict(set), set()
        for seed in seeds:
            spoiler, plan = self.generate(seed, settings)
            sites = gift_sites(plan)
            for location in gifts:
                given = [item for at, item in sites if at == location]
                self.assertEqual(len(given), 1, (seed, location))
                self.assertIn((given[0], spoiler["locations"][location]), ITEM_PAIRS, (seed, location))
            placed = placed_remake_items(spoiler, plan)
            for location, item in gifts.items():
                at = [place for place, held in placed.items() if held == item]
                self.assertEqual(len(at), 1, (seed, item))
                kinds[item].add("chest" if at[0] in chests else "gift" if at[0] in GIFT_LOCATIONS.values()
                                else "reward place" if at[0] in REWARD_AREAS else "shop" if at[0] in shops
                                else "skulltula" if at[0] in skulltulas else "loose")
                if at[0] != location:
                    moved.add(item)
        self.assertEqual(moved, set(gifts.values()))
        return kinds

    def test_the_gerudo_pass_the_zora_tunic_and_the_light_arrows_are_gifts(self):
        # The pass goes only to a chest, a gift or a reward's place, as a stone does. Every shop sells a tunic to a
        # child too, so a shop may sell the Zora Tunic.
        kinds = self.assert_gifts_give_what_is_placed(STORY_GIFTS, map(str, range(660, 680)))
        self.assertLessEqual(kinds["Item_Token_Gerudo"], {"chest", "gift", "reward place"}, kinds)
        self.assertIn("shop", kinds["Obj_Armor_Zora"], kinds)

    def test_the_gerudo_pass_stays_at_the_rescue_unless_its_group_is_ticked(self):
        # As SoH's "Shuffle Gerudo Membership Card" off keeps it, and the gatekeeper asks what the game's asks.
        spoiler, plan = self.generate("23")
        self.assertNotIn("GF Freed All Carpenters", spoiler["locations"])
        self.assertNotIn("Item_Token_Gerudo", placed_remake_items(spoiler, plan).values())
        self.assertNotIn(GATEKEEPER_EXPRESSION, plan["expressions"])
        spoiler, plan = self.generate("23", {"Gifts": DEFAULT_SETTINGS["Gifts"] + ["Gerudo Pass"]})
        self.assertIn("GF Freed All Carpenters", spoiler["locations"])
        self.assertIn("Item_Token_Gerudo", placed_remake_items(spoiler, plan).values())
        self.assertIn(GATEKEEPER_EXPRESSION, plan["expressions"])

    def test_free_fortress_starts_after_the_rescue(self):
        _, free = self.generate("1", FORTRESS_FREE)
        self.assertEqual({name: free["start_values"].get(name) for name in FREE_FORTRESS_START}, FREE_FORTRESS_START)
        _, vanilla = self.generate("1")
        self.assertFalse(FREE_FORTRESS_START.keys() & vanilla["start_values"].keys())

    def test_free_fortress_starts_with_the_pass(self):
        # As SoH's free carpenters with the card left unshuffled.
        for settings in (FORTRESS_FREE, FORTRESS_FREE | {"Start with": ["Gerudo Pass"]}):
            spoiler, plan = self.generate("1", settings)
            self.assertEqual(plan["start_items"].count("Item_Token_Gerudo"), 1, settings)
            self.assertNotIn("GF Freed All Carpenters", spoiler["locations"] | playthrough_steps(spoiler))

    def test_free_fortress_shuffles_the_pass_without_its_place(self):
        # As SoH's free carpenters with the card shuffled. A seed that starts with the pass leaves it out of the pool, as
        # it leaves out any started item.
        settings = FORTRESS_FREE | PASS_SHUFFLED
        spoiler, plan = self.assert_hints_are_true("1", settings)
        self.assertEqual(list(spoiler["playthrough"].values())[-1], {"Ganon": "Triforce"})
        self.assertIn("Item_Token_Gerudo", placed_remake_items(spoiler, plan).values())
        self.assertNotIn("Item_Token_Gerudo", plan["start_items"])
        self.assertNotIn("GF Freed All Carpenters", spoiler["locations"] | playthrough_steps(spoiler))
        self.assertIn(GATEKEEPER_EXPRESSION, plan["expressions"])
        spoiler, plan = self.generate("1", settings | {"Start with": ["Gerudo Pass"]})
        self.assertNotIn("Item_Token_Gerudo", placed_remake_items(spoiler, plan).values())
        self.assertEqual(plan["start_items"].count("Item_Token_Gerudo"), 1)

    def test_the_gerudo_follow_the_pass_when_it_is_shuffled(self):
        # As SoH's guards follow the card. Rauru's write after the first pull with the door open names the Light sage's
        # quest at Ready, so it leaves the quest where the pass puts it.
        for settings in (PASS_SHUFFLED, FORTRESS_FREE | PASS_SHUFFLED, PASS_SHUFFLED | {"Door of Time": "Open"}):
            _, plan = self.generate("1", settings)
            self.assertEqual(pass_edits(plan), GERUDO_FOLLOW_THE_PASS, settings)
        self.assertIn(RAURU_NAMES_THE_LIGHT_SAGE, plan["event_texts"])
        self.assertIn(RAURU_NAMES_THE_LIGHT_SAGE | {"param": "StepName", "text": "Ready"}, plan["event_texts"])

    def test_the_gerudo_follow_the_rescue_when_the_pass_comes_with_it(self):
        # The rescue hands over the pass, or a free fortress starts both, so the pass and the rescue come together.
        for settings in ({}, FORTRESS_FAST, FORTRESS_FREE, {"Door of Time": "Open"}):
            _, plan = self.generate("1", settings)
            self.assertEqual(pass_edits(plan), GERUDO_FOLLOW_THE_RESCUE, settings)
        self.assertNotIn(RAURU_NAMES_THE_LIGHT_SAGE | {"param": "StepName", "text": "Ready"}, plan["event_texts"])

    def test_the_gerudo_follow_a_started_pass(self):
        # A seed that starts with the pass lets Link through before the rescue, so the gatekeeper's talk keeps the step
        # and the Spirit Temple's door at the Colossus waits for the rescue, with the songs where the game has them.
        _, plan = self.generate("1", CHESTS_ALONE | {"Start with": ["Gerudo Pass"]})
        self.assertEqual(pass_edits(plan), GERUDO_FOLLOW_THE_PASS)
        self.assertEqual([entry for entry in plan["event_nexts"] if entry in SPIRIT_STEPS_KEPT], SPIRIT_STEPS_KEPT)
        self.assertEqual(plan["presences"], EVERY_PLANS_PRESENCES + COLOSSUS_GATES + [ZELDAS_AREA])

    def test_the_temple_waits_for_the_rescue_when_the_pass_is_shuffled(self):
        # The pass opens the gate to the desert before the rescue, with the songs where the game has them too.
        _, plan = self.generate("1", CHESTS_ALONE | {"Gifts": ["Gerudo Pass"]})
        self.assertEqual(plan["presences"], EVERY_PLANS_PRESENCES + COLOSSUS_GATES + [ZELDAS_AREA])
        _, plan = self.generate("1", CHESTS_ALONE)
        self.assertEqual(plan["presences"], EVERY_PLANS_PRESENCES + [ZELDAS_AREA])

    def test_fast_fortress_frees_three_carpenters(self):
        # The quest's step, the rescue's place and its pass stay as Vanilla has them.
        spoiler, plan = self.assert_hints_are_true("1", FORTRESS_FAST | PASS_SHUFFLED)
        freed = start_values_freeing(CARPENTERS[:3])
        self.assertEqual({name: plan["start_values"].get(name) for name in freed}, freed)
        self.assertFalse((FREE_FORTRESS_START.keys() - freed.keys()) & plan["start_values"].keys())
        self.assertIn("GF Freed All Carpenters", spoiler["locations"])
        self.assertNotIn("Item_Token_Gerudo", plan["start_items"])
        self.assertIn("GF 1 Torch Carpenter", playthrough_steps(spoiler))
        self.assertFalse(set(THIEVES_KEYS[1:]) & playthrough_steps(spoiler).keys())

    def test_a_carpenter_free_from_the_start_counts_in_the_shared_key_total(self):
        # With one kind of small key the tracker counts the shared total to 45: the dungeons' 39 keys, the fortress's 4
        # and the 2 spare keys a new game holds. A carpenter free from the start counts as his thief's key taken.
        for choice, total in (("Fast", 5), ("Free", 6)):
            _, plan = self.generate("1", ANY_KEY_FITS_ANY_LOCK | {"Gerudo Fortress": choice})
            self.assertEqual({name: plan["start_values"][f"DungeonInfo.FinalBattleField.{name}"]
                              for name in ("SmallKeyTotalNum", "SmallKeyNum")},
                             {"SmallKeyTotalNum": total, "SmallKeyNum": 2}, choice)

    def test_the_goron_gifts_give_what_is_placed(self):
        # The bracelet goes wherever the gauntlets go, a shop shelf included, and so does the Goron Tunic, as every shop
        # sells a tunic to a child too.
        kinds = self.assert_gifts_give_what_is_placed(GORON_GIFTS, map(str, range(690, 710)))
        self.assertIn("shop", kinds["Item_Gauntlet_Goron"], kinds)
        self.assertIn("shop", kinds["Obj_Armor_Goron"], kinds)

    def test_the_100_token_reward_gives_the_seeds_item(self):
        # SoH gives its own place to the 100-token reward only while the reward is shuffled. With its group ticked, the
        # cursed man's last reward gives what the seed puts there, and the Gold Rupee goes elsewhere.
        self.assert_gifts_give_what_is_placed({"Kak 100 Gold Skulltula Reward": "TBox_Rupee_Gold"},
                                              map(str, range(700, 720)))

    def test_the_100_token_reward_is_in_reach_in_every_seed(self):
        # With its group ticked the fill keeps the cursed man's last reward in reach, as it keeps Ganon in reach,
        # wherever the seed puts the tokens and whatever the reward holds.
        gifts = [group for group in GIFT_GROUPS if group not in ("Malon's Egg", "Zelda's Letter")]
        for skulltulas in ("In the overworld", "All"):
            for seed in map(str, range(155, 179)):
                log, _ = self.generate(seed, {"Gifts": gifts, "Gold Skulltulas": skulltulas})
                self.assertTrue(reach.reachable("Kak 100 Gold Skulltula Reward", *log["locations"].items(),
                                                settings=log["settings"]), (skulltulas, seed))

    def test_the_route_names_the_pass_the_rescue_and_zeldas_scene_before_what_waits_for_them(self):
        # The Gerudo let Link pass once he holds the Gerudo Pass, the Spirit Temple's door at the Colossus follows the
        # last carpenter's scene, and the bridge follows Zelda's scene, whatever their places give. So the route names
        # each before any step that waits for it, and a route can take a Training Ground, archery or Wasteland step
        # before the rescue.
        other, early = set(), set()
        for seed in map(str, range(660, 680)):
            log, _ = self.generate(seed, GIFTS_SHUFFLED)
            sphere = {step: number for number, steps in enumerate(log["playthrough"].values()) for step in steps}
            held = {item: number for number, steps in reversed(list(enumerate(log["playthrough"].values())))
                    for item in steps.values()}
            for step, number in sphere.items():
                if step.startswith(("Gerudo Training Ground", "Wasteland", "GF HBA")):
                    self.assertLess(held.get("Gerudo Membership Card", number), number, (seed, step))
                    if number < sphere.get("GF Freed All Carpenters", number + 1):
                        early.add(seed)
                if step.startswith("Spirit Temple"):
                    self.assertLess(sphere.get("GF Freed All Carpenters", number), number, (seed, step))
                if step.startswith("Ganon's Castle") or step == "Ganon":
                    self.assertLess(sphere.get("Market ToT Light Arrow Cutscene", number), number, (seed, step))
            other |= {location for location in ("GF Freed All Carpenters", "Market ToT Light Arrow Cutscene")
                      if location in sphere and (STORY_GIFTS[location], log["locations"][location]) not in ITEM_PAIRS}
        self.assertEqual(other, {"GF Freed All Carpenters", "Market ToT Light Arrow Cutscene"})
        self.assertTrue(early)

    def test_a_seed_with_the_pass_the_tunic_and_the_arrows_elsewhere_reaches_ganon(self):
        # Seed 2 puts the Gerudo Pass in the heart piece's chest of Dampé's race, the Zora Tunic at Kakariko's
        # 50-token reward and the Light Arrows in the Bottom of the Well's map chest, and its route takes the
        # carpenters' rescue and Zelda's scene for what they open.
        log, _ = self.generate("2", CHESTS_ALONE | GIFTS_SHUFFLED)
        for location, item in STORY_GIFTS.items():
            self.assertNotIn((item, log["locations"][location]), ITEM_PAIRS, location)
        self.assertLessEqual({"GF Freed All Carpenters", "Market ToT Light Arrow Cutscene"},
                             playthrough_steps(log).keys())
        self.assertEqual(list(log["playthrough"].values())[-1], {"Ganon": "Triforce"})
        self.assertEqual(self.route_out_of_reach(log), [])

    def test_each_great_fairy_gives_her_placed_item_and_asks_her_own_bool_on_a_return(self):
        # Her paid path writes a saved Bool of the mod's own and her return question asks it, so she gives her placed
        # item once. With her group left out the plan names neither, and adds no Bool.
        spoiler, plan = self.generate("31", {"Gifts": ["Great Fairies"]})
        texts = {(entry["flow"], entry["event"], entry["param"]): entry["text"] for entry in plan["event_texts"]}
        given = dict(gift_sites(plan))
        self.assertEqual(plan["claims"], [row["claim"] for row in FOUNTAIN_CLAIMS])
        for row in FOUNTAIN_CLAIMS:
            self.assertIn((given[row["location"]], spoiler["locations"][row["location"]]), ITEM_PAIRS, row["location"])
            for event in (row["paid"], row["question"]):
                self.assertEqual(texts[row["flow"], event, "GameDataName"], row["claim"], (row["location"], event))
        _, plan = self.generate("31", {"Gifts": [group for group in GIFT_GROUPS if group != "Great Fairies"]})
        self.assertFalse({row["claim"] for row in FOUNTAIN_CLAIMS} & set(plan["claims"]))
        self.assertFalse({row["flow"] for row in FOUNTAIN_CLAIMS} & {entry["flow"] for entry in plan["event_texts"]})

    def test_a_great_fairy_may_hold_an_item_another_place_gives(self):
        # She asks her own Bool, not the item's record, so what she holds may come from another place as well.
        for seed in map(str, range(1460, 1480)):
            spoiler, plan = self.generate(seed, GIFTS_SHUFFLED)
            placed = placed_remake_items(spoiler, plan)
            names = collections.Counter(placed.values())
            texts = {(entry["flow"], entry["event"], entry["param"]): entry["text"] for entry in plan["event_texts"]}
            for row in FOUNTAIN_CLAIMS:
                if names[placed[row["location"]]] > 1:
                    self.assertEqual(texts[row["flow"], row["question"], "GameDataName"], row["claim"], seed)
                    return
        self.fail("no fountain holds an item another place gives")

    def test_hints_name_the_fairy_outside_ganons_castle_at_ganondorfs_castle(self):
        # Her mark stands in the scene the game names Ganondorf's Castle, where the stones place that scene's skulltula,
        # and not in the child's Hyrule Castle, which has a fairy of its own.
        for seed, item in (("326", "Lens of Truth"), ("90", "Mirror Shield")):
            spoiler, _ = self.assert_hints_are_true(seed, {"Gifts": ["Great Fairies"]})
            self.assertEqual(playthrough_steps(spoiler).get("OGC Great Fairy Reward"), item, seed)
            self.assertIn("They say that Ganondorf's Castle is on the way of the hero.", spoiler["hints"].values())

    def test_a_great_fairy_with_a_hand_over_of_her_own_hands_another_item_over_as_the_castles_does(self):
        get_flow = "Event/EventFlow/Dm_SY_GetInEvent.bfevfl.zs"
        own = ["GetInEvent_GreatFairyDin", "GetInEvent_GreatFairyWisdom", "GetInEvent_GreatFairyCourge"]
        castles_first = "Event118"
        for gifts, entries in ((["Great Fairies"], [(entry, castles_first) for entry in own]), ([], [])):
            _, plan = self.generate("2", CHESTS_ALONE | {"Gifts": gifts})
            self.assertCountEqual([(e["entry"], e["event"]) for e in plan["event_entries"] if e["flow"] == get_flow],
                                  entries, gifts)

    def test_dungeon_rewards_shuffled(self):
        # With the gifts at Vanilla the nine places join the chests' shuffle. Link's Pocket, where the patcher writes
        # nothing, holds no reward: the Light Medallion is one of the nine.
        spoiler, plan = self.generate("31", CHESTS_ALONE | REWARDS_SHUFFLED)
        self.assertEqual(spoiler["settings"]["Dungeon rewards"], "Shuffled")
        sites = reward_sites(plan)
        self.assertEqual([location for location, _ in sites], list(REWARD_LOCATIONS.values()))
        for location, item in sites:
            self.assertIn((item, spoiler["locations"][location]), ITEM_PAIRS, location)
        rows = {row["hash"]: row for row in SHUFFLED}
        chests = {rows[entry["hash"]]["location"]: entry["drop_actor"] for entry in plan["chests"]}
        self.assertEqual(collections.Counter(chests.values()) + collections.Counter(item for _, item in sites),
                         POOL + collections.Counter(REWARDS))
        self.assertTrue(REWARDS & set(chests.values()))
        self.assertTrue({item for _, item in sites} - REWARDS)

    def test_stones_and_medallions_go_to_chests_gifts_and_the_nine_places(self):
        # A chest gave a stone and a medallion with their models and Link's hold-up pose, and a gift raises an item the
        # same way. No shop slot, Gold Skulltula or loose spot has been seen to give one.
        settings = REWARDS_SHUFFLED | GIFTS_SHUFFLED | SHOPS_SHUFFLED | SKULLTULAS_SHUFFLED | LOOSE_SHUFFLED
        chests = {row["location"] for row in SHUFFLED}
        held = collections.Counter()
        for seed in range(600, 620):
            spoiler, plan = self.generate(str(seed), settings)
            placed = placed_remake_items(spoiler, plan)
            self.assertEqual(sorted(item for item in placed.values() if item in REWARDS), sorted(REWARDS), seed)
            for location, item in placed.items():
                if item in REWARDS:
                    kind = ("chest" if location in chests else "gift" if location in GIFT_LOCATIONS.values()
                            else "reward place" if location in REWARD_AREAS else location)
                    held[item.startswith("Item_Medal_"), kind] += 1
        self.assertEqual({kind for _, kind in held}, {"chest", "gift", "reward place"}, held)
        self.assertTrue(held[True, "chest"] and held[False, "chest"], held)

    def test_dungeon_rewards_shuffled_among_themselves(self):
        # As SoH's "End of Dungeons": the nine rewards go to the nine places that hand one over, and nowhere else.
        moved = 0
        for seed in map(str, range(860, 870)):
            spoiler, plan = self.generate(seed, REWARDS_AMONG_THEMSELVES)
            self.assertEqual(spoiler["settings"]["Dungeon rewards"], "Shuffled among themselves")
            sites = dict(reward_sites(plan))
            self.assertEqual(sorted(sites), sorted(REWARD_LOCATIONS.values()), seed)
            self.assertEqual(sorted(sites.values()), sorted(REWARDS), seed)
            self.assertEqual({location for location, item in placed_remake_items(spoiler, plan).items()
                              if item in REWARDS}, set(sites), seed)
            moved += sum(sites[row["location"]] != row["item"] for row in REWARD_SITES)
        self.assertTrue(moved)

    def test_a_dungeon_left_out_keeps_its_boss_reward(self):
        for rewards in (REWARDS_SHUFFLED, REWARDS_AMONG_THEMSELVES):
            settings = rewards | GIFTS_SHUFFLED | {"Shuffled dungeons": [name for name in DUNGEONS
                                                                         if name != "Water Temple"]}
            spoiler, plan = self.generate("1", settings)
            self.assertNotIn("Morpha", spoiler["locations"])
            self.assertNotIn("Morpha", dict(reward_sites(plan)))
            self.assertNotIn("Item_Medal_Water", placed_remake_items(spoiler, plan).values())
            self.assertIn("Twinrova", spoiler["locations"])

    def test_hints_name_no_stone_or_medallion_as_an_item_to_find(self):
        # With no setting that has Zelda wait for them they open nothing in the remake. A hint about a place may still
        # say what it holds.
        names = {ITEM_NAMES[item] for item in REWARDS}
        for seed, settings in [*((seed, REWARDS_SHUFFLED | GIFTS_SHUFFLED) for seed in range(620, 640)),
                               *((seed, GANON_IN_REACH_AT_THE_START) for seed in range(1, 6))]:
            spoiler, _ = self.generate(str(seed), settings)
            for hint in spoiler["hints"].values():
                found = (re.fullmatch(r"They say that (.+) can be found at .+\.", hint)
                         or re.fullmatch(r"They say that .+ hoards (.+)\.", hint))
                self.assertFalse(found and found[1] in names, hint)

    def test_hints_name_dungeon_rewards_truly(self):
        self.assert_hints_are_true("32", REWARDS_SHUFFLED | GIFTS_SHUFFLED)

    def test_gold_skulltulas_shuffled(self):
        dungeon = [row for row in SKULLTULAS if in_a_dungeon(row["location"])]
        overworld = [row for row in SKULLTULAS if not in_a_dungeon(row["location"])]
        self.assertEqual((len(SKULLTULAS), len(dungeon)), (100, 44))
        rows = {row["hash"]: row for row in SHUFFLED}
        for choice, shuffled in (("All", SKULLTULAS), ("In dungeons", dungeon),
                                 ("In the overworld", overworld)):
            spoiler, plan = self.generate("21", CHESTS_ALONE | {"Gold Skulltulas": choice})
            self.assertEqual(spoiler["settings"]["Gold Skulltulas"], choice)
            self.assertEqual([{"hash": entry["hash"], "files": entry["files"]} for entry in plan["skulltulas"]],
                             [{"hash": row["hash"], "files": row["files"].split(",")} for row in shuffled])
            for row, entry in zip(shuffled, plan["skulltulas"]):
                self.assertIn((entry["item"], spoiler["locations"][row["location"]]), ITEM_PAIRS, row["location"])
            kept = {row["location"] for row in SKULLTULAS} - {row["location"] for row in shuffled}
            self.assertFalse(kept & spoiler["locations"].keys())
            given = collections.Counter(entry["item"] for entry in plan["skulltulas"])
            self.assertFalse(given.keys() & (KEYS | MAPS_AND_COMPASSES | {"Obj_MiniGame_SmallKey"}), choice)
            chests = {rows[entry["hash"]]["location"]: entry["drop_actor"] for entry in plan["chests"]}
            self.assertEqual(collections.Counter(chests.values()) + given,
                             POOL + collections.Counter({TOKEN: len(shuffled)}), choice)

    def test_skulltulas_hold_the_bomb_bag_the_bow_and_the_slingshot(self):
        given = collections.Counter()
        for seed in range(700, 730):
            _, plan = self.generate(str(seed), SKULLTULAS_SHUFFLED)
            given.update(entry["item"] for entry in plan["skulltulas"])
        self.assertLessEqual(WEAPONS_WITH_CONTAINERS | {"Item_BombBag_Small"}, given.keys(), given)

    def test_skulltulas_hold_the_spells_and_biggorons_sword(self):
        # A Gold Skulltula was seen to give Din's Fire, Nayru's Love and Biggoron's sword as a chest gives them, and
        # Farore's Wind is Din's Fire's model in another color and gives as it does. Seed 76 puts all four on
        # skulltulas.
        spoiler, plan = self.generate("76", SKULLTULAS_SHUFFLED)
        four = {"Item_DinFire", "Item_FaroreWind", "Item_NayruLove", "Item_Sword_Biggoron"}
        self.assertEqual({location: item for location, item in placed_remake_items(spoiler, plan).items()
                          if item in four},
                         {"Kak GS Tree": "Item_DinFire", "ZR GS Ladder": "Item_FaroreWind",
                          "ZF GS Above The Log": "Item_NayruLove", "DMC GS Bean Patch": "Item_Sword_Biggoron"})

    def test_a_dungeon_left_out_keeps_its_skulltulas(self):
        left_out = {"Dodongo Cavern": "DodongoCavern", "Shadow Temple": "ShadowTemple"}
        settings = {"Shuffled dungeons": [name for name in DUNGEONS if name not in left_out], **SKULLTULAS_SHUFFLED}
        spoiler, plan = self.generate("1053", settings)
        kept = {row["location"] for row in SKULLTULAS if folder(row["files"]) in left_out.values()}
        self.assertTrue(kept)
        self.assertFalse(kept & spoiler["locations"].keys())
        self.assertEqual({SKULLTULA_AT[entry["hash"]] for entry in plan["skulltulas"]},
                         {row["location"] for row in SKULLTULAS} - kept)

    def test_a_route_with_gold_skulltulas_shuffled_is_in_reach_in_its_sphere(self):
        log, _ = self.generate("6", CHESTS_ALONE | SKULLTULAS_SHUFFLED)
        skulltulas = {row["location"] for row in SKULLTULAS}
        self.assertEqual(len(skulltulas & playthrough_steps(log).keys()), 6)
        self.assertEqual(self.route_out_of_reach(log), [])

    def test_songs_shuffled_among_themselves(self):
        spoiler, plan = self.generate("21", CHESTS_ALONE | SONGS_SHUFFLED)
        self.assertEqual(spoiler["settings"]["Songs"], "Shuffled among themselves")
        places = {row["location"] for row in SONG_PLACES}
        taught = {location: spoiler["locations"][location] for location in places}
        self.assertEqual(sorted(taught.values()), sorted(SONGS))
        self.assertTrue(any(SOH_NAMES[row["song"]] != taught[row["location"]] for row in SONG_PLACES))
        elsewhere = {spoiler_item(item) for location, item in spoiler["locations"].items() if location not in places}
        self.assertFalse(elsewhere & SONGS.keys())
        self.assertFalse({item for location, item in playthrough_steps(spoiler).items()
                          if location not in places} & SONGS.keys())
        self.assertEqual(len(places), 12)
        texts, numbers = song_lessons(spoiler)
        self.assertEqual(plan["event_texts"], QUEST_TEXTS + SONG_FIXES + texts + HINT_TEXTS)
        self.assertEqual(plan["event_numbers"], numbers)
        self.assertEqual(len(numbers), 26)
        self.assertEqual(plan["presences"], EVERY_PLANS_PRESENCES + COLOSSUS_GATES + [ZELDAS_AREA])
        self.assertEqual([entry for entry in plan["event_nexts"] if entry in SPIRIT_STEPS_KEPT], SPIRIT_STEPS_KEPT)

    def assert_song_places_hand_over_with_no_lesson(self, spoiler, plan):
        """Every song place hands over what it holds with its lesson cut out, and teaches nothing."""
        placed = placed_remake_items(spoiler, plan)
        places = [row["location"] for row in SONG_PLACES]
        for location in places + SONG_REWARD_PLACES:
            self.assertIn((placed[location], spoiler_item(spoiler["locations"][location])), ITEM_PAIRS, location)
        lessons = {row["lesson"] for row in SONG_PLACES} | {row["gift"].split(":")[0] for row in SONG_PLACES}
        sites = [tuple(row["gift"].split(":")) for row in SONG_PLACES]
        self.assertEqual([text for text in plan["event_texts"] if (text["flow"], text["event"]) in sites],
                         [{"flow": flow, "event": event, "param": "ActorName", "text": placed[row["location"]]}
                          for (flow, event), row in zip(sites, SONG_PLACES)])
        self.assertFalse([text for text in plan["event_texts"] if text["flow"] in lessons
                          and text["param"] == "MessageId"])
        self.assertEqual(plan["event_numbers"], [])
        entries, nexts = lesson_cuts(places)
        self.assertEqual([entry for entry in plan["event_entries"] if entry["flow"] in lessons], entries)
        self.assertEqual([entry for entry in plan["event_nexts"] if entry["flow"] in lessons], nexts)
        return placed

    def test_with_songs_on_dungeon_rewards_the_songs_are_where_dungeons_end_and_no_lesson_plays(self):
        # As SoH's "Dungeon Rewards": the twelve songs go to the bosses' heart spots, the Lens of Truth's chest, the
        # maze's last chest, the Ice Cavern's Sheik and Impa, and so no key, map or compass does. Every place that
        # teaches a song in the game hands over what it holds with no lesson, a song too.
        spoiler, plan = self.assert_hints_are_true("21", SONGS_ON_REWARDS)
        self.assertEqual(spoiler["settings"]["Songs"], "Dungeon rewards")
        self.assertEqual(sorted(spoiler["locations"][location] for location in SONG_REWARD_PLACES), sorted(SONGS))
        placed = self.assert_song_places_hand_over_with_no_lesson(spoiler, plan)
        for location in ("Song from Impa", "Sheik in Ice Cavern"):
            self.assertEqual(placed[location], SONGS[spoiler["locations"][location]]["song"], location)
        others = {location for location in spoiler["locations"] if location not in SONG_REWARD_PLACES}
        self.assertFalse({spoiler_item(spoiler["locations"][location]) for location in others} & SONGS.keys())
        self.assertEqual(plan["presences"], EVERY_PLANS_PRESENCES + COLOSSUS_GATES + [ZELDAS_AREA])
        self.assertEqual(self.route_out_of_reach(spoiler), [])

    def test_with_songs_on_dungeon_rewards_a_started_songs_place_holds_an_item_of_the_pool(self):
        # As in SoH, a started song leaves the pool for a Red Rupee, and one of the twelve places holds another item:
        # the Ice Cavern Sheik's in seed 288, whose route takes it.
        spoiler, plan = self.assert_hints_are_true("288", SONGS_ON_REWARDS | {"Start with": ["Sun's Song"]})
        held = {location: spoiler["locations"][location] for location in SONG_REWARD_PLACES}
        self.assertEqual(sorted(item for item in held.values() if item in SONGS),
                         sorted(song for song in SONGS if SONGS[song]["song"] != "Item_Melody_SunSong"))
        self.assertEqual([location for location, item in held.items() if item not in SONGS], ["Sheik in Ice Cavern"])
        self.assertIn("Sheik in Ice Cavern", playthrough_steps(spoiler))
        self.assert_song_places_hand_over_with_no_lesson(spoiler, plan)

    def test_songs_on_dungeon_rewards_need_the_forest_open_loose_items_and_the_dungeons_of_their_places(self):
        # A warp song where Queen Gohma leaves her Heart Container could carry young Link out of a "Closed" forest
        # before the Great Deku Tree lets him walk back in, and a place the choice fills must be in the shuffle.
        out = pathlib.Path(self.tmp.name)
        refused = [({"Songs": "Dungeon rewards"},
                    'Songs: Dungeon rewards can put a warp song where Queen Gohma leaves her Heart Container, so it '
                    'needs "Kokiri Forest" at "Open" or "Closed Deku"'),
                   (SONGS_ON_REWARDS | {"Loose items": "Vanilla"},
                    'Songs: Dungeon rewards puts songs where the bosses leave their Heart Containers, so it needs '
                    '"Loose items" at "Shuffled"')]
        refused += [(SONGS_ON_REWARDS | {"Shuffled dungeons": [name for name in DUNGEONS if name != dungeon]},
                     f'Songs: Dungeon rewards needs "{dungeon}" among the "Shuffled dungeons": one of its songs is '
                     'found there') for dungeon in SONG_REWARD_DUNGEONS]
        for settings, message in refused:
            result = subprocess.run([SEEDGEN, "11", out / "spoiler.json", out / "plan.json", json.dumps(settings)],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 1, settings)
            self.assertIn(message, result.stderr)
            self.assertFalse((out / "spoiler.json").exists())
        kept = [name for name in DUNGEONS if name not in ("Ice Cavern", "Inside Ganondorf's Castle")]
        spoiler, _ = self.generate("11", SONGS_ON_REWARDS | CLOSED_DEKU | {"Shuffled dungeons": kept})
        self.assertEqual(sorted(spoiler["locations"][location] for location in SONG_REWARD_PLACES), sorted(SONGS))

    def test_with_the_songs_anywhere_a_song_is_found_wherever_a_seed_puts_an_item(self):
        # As SoH's "Anywhere", the songs are items of the general fill, so a song may be what a Gold Skulltula leaves,
        # what anyone or a cow hands over, or what is handed over where the game gives a stone or a medallion: seed 5
        # puts one at each. Every place that teaches a song hands over what it holds with its lesson cut out.
        settings = SONGS_ANYWHERE | SHOPS_SHUFFLED | SKULLTULAS_SHUFFLED | REWARDS_SHUFFLED | {
            "Gifts": [*GIFT_GROUPS, "Cows"]}
        spoiler, plan = self.assert_hints_are_true("5", settings)
        self.assertEqual(spoiler["settings"]["Songs"], "Anywhere")
        holders = {HOLDERS[location] for location, item in spoiler["locations"].items() if spoiler_item(item) in SONGS}
        missing = {"Gold Skulltula", "gift", "cow", "stone or medallion"} - holders
        self.assertFalse(missing, f"seed 5 puts no song at {sorted(missing)}: pin a seed that puts one at each")
        self.assert_song_places_hand_over_with_no_lesson(spoiler, plan)
        self.assertEqual(self.route_out_of_reach(spoiler), [])

    def test_songs_anywhere_need_a_forest_that_lets_young_link_back_in(self):
        # A warp song found in a "Closed" forest could carry young Link out before the Great Deku Tree lets him walk back
        # in.
        out = pathlib.Path(self.tmp.name)
        result = subprocess.run([SEEDGEN, "11", out / "spoiler.json", out / "plan.json",
                                 json.dumps({"Songs": "Anywhere"})], capture_output=True, text=True)
        self.assertEqual(result.returncode, 1)
        self.assertIn('Songs: Anywhere can put a warp song inside the forest, so it needs "Kokiri Forest" at "Open" '
                      'or "Closed Deku"', result.stderr)
        self.assertFalse((out / "spoiler.json").exists())
        spoiler, _ = self.generate("11", SONGS_ANYWHERE | CLOSED_DEKU)
        self.assertEqual(spoiler["settings"]["Songs"], "Anywhere")

    def test_a_route_that_learns_songs_at_other_places_is_in_reach_in_its_sphere(self):
        # Seed 22's route learns songs at places that teach others in the game.
        log, _ = self.generate("22", SONGS_SHUFFLED)
        places = {row["location"] for row in SONG_PLACES}
        self.assertTrue(any(location in places and SONGS[item]["location"] != location
                            for location, item in playthrough_steps(log).items()))
        self.assertEqual(self.route_out_of_reach(log), [])

    def test_the_moat_waits_for_zelda_and_the_stone_bosses_do_not(self):
        # With the bracelet, a scale and the Bomb Bag in Mido's chests and no Weird Egg, a child opens both stone
        # dungeons and never reaches the castle's courtyard.
        early = [("KF Mido Top Left Chest", "Strength Upgrade"), ("KF Mido Top Right Chest", "Progressive Scale"),
                 ("KF Mido Bottom Left Chest", "Progressive Bomb Bag"), ("HC Malon Egg", "Green Rupee")]
        for boss in ("King Dodongo", "Barinade"):
            self.assertTrue(reach.reachable(boss, *early), boss)
        for place in ("HF Ocarina of Time Item", "Song from Ocarina of Time"):
            self.assertFalse(reach.reachable(place, *early), place)

    def test_a_started_requiem_keeps_the_colossus_shut_until_its_ways_open(self):
        # With the Requiem from the start, Link can warp to the Colossus before the fortress, as with the songs
        # shuffled, so the plan carries the Colossus's gates and keeps the Spirit quest from going back. Both land outside
        # the forest, so its way out stands open.
        _, requiem = self.generate("21", CHESTS_ALONE | CLOSED_DEKU | {"Start with": ["Requiem of Spirit"]})
        _, bolero = self.generate("21", CHESTS_ALONE | CLOSED_DEKU | {"Start with": ["Bolero of Fire"]})
        self.assertEqual(requiem["presences"], EVERY_PLANS_PRESENCES + COLOSSUS_GATES + [ZELDAS_AREA])
        self.assertEqual([entry for entry in requiem["event_nexts"] if entry in SPIRIT_STEPS_KEPT], SPIRIT_STEPS_KEPT)
        self.assertEqual(bolero["presences"], EVERY_PLANS_PRESENCES + [ZELDAS_AREA])
        self.assertFalse([entry for entry in bolero["event_nexts"] if entry in SPIRIT_STEPS_KEPT])

    def test_loose_items_shuffled(self):
        spoiler, plan = self.generate("21", CHESTS_ALONE | LOOSE_SHUFFLED)
        self.assertEqual(spoiler["settings"]["Loose items"], "Shuffled")
        planned = {entry["hash"]: entry for entry in plan["loose_items"]}
        for row in LOOSE_ITEMS:
            placed = spoiler["locations"][row["location"]]
            entry = planned.pop(row["hash"], None)
            self.assertIn((row["item"] if entry is None else entry["item"], placed), ITEM_PAIRS, row["location"])
            if entry is not None:
                self.assertEqual(entry["files"], row["files"].split(","), row["location"])
                self.assertNotEqual(entry["item"], row["item"], row["location"])
        self.assertEqual(planned, {})
        self.assertTrue(plan["loose_items"])
        held = placed_remake_items(spoiler, plan)
        self.assertEqual(collections.Counter(held.values()),
                         POOL + collections.Counter(row["item"] for row in LOOSE_ITEMS))

    def test_loose_keys_follow_the_keys_setting(self):
        keys = {row["location"]: folder(row["files"]) for row in LOOSE_ITEMS if row["item"] == "Item_Dungeon_SmallKey"}
        names = {"BottomOfTheWell": "Bottom of the Well", "ShadowTemple": "Shadow Temple"}
        dungeon_item = re.compile(r".* (Small Key|Boss Key|Map|Compass)$")
        spoiler, _ = self.generate("22", LOOSE_SHUFFLED | {"Small keys": "Vanilla"})
        self.assertFalse(keys.keys() & spoiler["locations"].keys())
        for choice in ("Own dungeon", "Not needed"):
            moved = set()
            for seed in map(str, range(700, 710)):
                spoiler, _ = self.generate(seed, LOOSE_SHUFFLED | {"Small keys": choice})
                for location, dungeon in keys.items():
                    item = spoiler["locations"][location]
                    if dungeon_item.fullmatch(item):
                        self.assertTrue(item.startswith(names[dungeon]), (seed, location, item))
                    else:
                        moved.add(location)
            self.assertEqual(moved, keys.keys(), choice)

    def test_loose_items_hold_the_bomb_bag_the_bow_and_the_slingshot(self):
        given = collections.Counter()
        for seed in range(299, 332):
            _, plan = self.generate(str(seed), LOOSE_SHUFFLED)
            given.update(entry["item"] for entry in plan["loose_items"])
        self.assertLessEqual(WEAPONS_WITH_CONTAINERS | {"Item_BombBag_Small"}, given.keys(), given)

    def test_a_dungeon_left_out_keeps_its_loose_items(self):
        settings = LOOSE_SHUFFLED | {"Shuffled dungeons": [name for name in DUNGEONS if name != "Shadow Temple"]}
        spoiler, _ = self.generate("23", settings)
        shadow = {row["location"] for row in LOOSE_ITEMS if folder(row["files"]) == "ShadowTemple"}
        self.assertTrue(shadow)
        self.assertFalse(shadow & spoiler["locations"].keys())
        self.assertIn("Bottom of the Well Freestanding Key", spoiler["locations"])

    def test_a_route_with_loose_items_shuffled_is_in_reach_in_its_sphere(self):
        log, _ = self.generate("24", LOOSE_SHUFFLED)
        self.assertTrue({row["location"] for row in LOOSE_ITEMS} & playthrough_steps(log).keys())
        self.assertEqual(self.route_out_of_reach(log), [])

    def test_hints_name_loose_items_truly(self):
        spoiler, plan = self.assert_hints_are_true("3", CHESTS_ALONE | LOOSE_SHUFFLED)
        loose = {row["location"] for row in LOOSE_ITEMS}
        said = {plain(filled(CHEST_SENTENCES[location], [ITEM_NAMES[item]]))
                for location, item in placed_remake_items(spoiler, plan).items() if location in loose}
        self.assertTrue(said & set(spoiler["hints"].values()))

    def test_the_letter_and_the_fairies_gifts_lie_only_in_chests_or_a_spell_on_a_skulltula(self):
        # King Zora was seen to take the letter a chest gave, and chests were seen to give Farore's Wind and the three
        # blessings. A Gold Skulltula was seen to give Din's Fire and Nayru's Love, and Farore's Wind is their model in
        # another color and gives as they do. Whether a gift, a shop or a loose spot gives any of them is unseen, as is
        # whether a skulltula gives the letter or a blessing.
        settings = LOOSE_SHUFFLED | GIFTS_SHUFFLED | SHOPS_SHUFFLED | SKULLTULAS_SHUFFLED | REWARDS_SHUFFLED
        chests = {row["location"] for row in SHUFFLED}
        skulltulas = {row["location"] for row in SKULLTULAS}
        spells = {"Item_DinFire", "Item_FaroreWind", "Item_NayruLove"}
        kept = FAIRY_ITEMS | {"Item_Bottle_Letter"}
        for seed in range(830, 840):
            spoiler, plan = self.generate(str(seed), settings)
            held = sorted((item, location in chests or item in spells and location in skulltulas)
                          for location, item in placed_remake_items(spoiler, plan).items() if item in kept)
            self.assertEqual(held, [(item, True) for item in sorted(kept)], seed)

    def test_a_route_reaches_the_colossus_only_with_a_way_out(self):
        # The Desert Colossus's way into the Wasteland stands only once an adult has walked into the Wasteland from the
        # fortress, a walk no route names, so Link leaves the Colossus by another warp song or comes on foot through the
        # gate the Gerudo Pass opens. Before the carpenters' rescue, seed 1's route warps there and seed 2's, with gifts
        # shuffled, walks in.
        for seed, settings, walks in (("1", SONGS_SHUFFLED, False), ("2", GIFTS_SHUFFLED | SONGS_SHUFFLED, True)):
            log, _ = self.generate(seed, settings)
            spheres = list(log["playthrough"].values())
            there = next(number for number, steps in enumerate(spheres)
                         if any(step.startswith(("Colossus", "Spirit Temple")) or step == "Sheik at Colossus"
                                for step in steps))
            rescue = next(number for number, steps in enumerate(spheres) if "GF Freed All Carpenters" in steps)
            self.assertLess(there, rescue, seed)
            held = collections.Counter(item for steps in spheres[:there] for item in steps.values())
            # Both ages walk on from where the Minuet, the Serenade, the Nocturne and the Prelude land them. An adult
            # gets across the crater from the Bolero's landing with the Hookshot or the Hover Boots.
            warps_out = held.keys() & {"Minuet of Forest", "Serenade of Water", "Nocturne of Shadow",
                                       "Prelude of Light"} or held["Bolero of Fire"] and (
                held["Progressive Hookshot"] or held["Hover Boots"])
            walks_in = held["Gerudo Membership Card"] and held["Lens of Truth"] and (
                held["Hover Boots"] or held["Progressive Hookshot"] >= 2)
            self.assertTrue(warps_out or walks_in, (seed, spheres[there]))
            self.assertEqual(bool(walks_in), walks, seed)

    def test_seed_text_ignores_case(self):
        upper = self.run_seedgen("OWL")
        self.assertEqual(self.run_seedgen("owl"), upper)
        self.assertEqual(self.run_seedgen("oWl"), upper)
        spoiler, plan = map(json.loads, upper)
        self.assertEqual((spoiler["seed"], plan["seed"]), ("OWL", "OWL"))

    def test_every_hint_is_true(self):
        for seed in (FIXED_SEED, *map(str, range(600, 620))):
            self.assert_hints_are_true(seed)
        for seed in map(str, range(620, 625)):
            self.assert_hints_are_true(seed, EVERY_SETTING_CHANGED)

    def test_a_place_called_foolish_holds_nothing_the_seed_needs(self):
        # With the Kokiri Sword shuffled, seed 230's route takes nothing in Kokiri Forest but the Deku Shield on the
        # Kokiri Shop's kept shelf, and no place of the forest holds a major item, so SoH's rule alone would call the
        # forest foolish. The seed draws foolish hints, which the hint check finds true.
        spoiler, _ = self.assert_hints_are_true("230", GIFTS_SHUFFLED | SKULLTULAS_SHUFFLED | SONGS_SHUFFLED
                                                | LOOSE_SHUFFLED | REWARDS_SHUFFLED | SWORD_SHUFFLED)
        steps = playthrough_steps(spoiler)
        self.assertEqual({step: item for step, item in steps.items() if step.startswith("KF ")},
                         {"KF Shop Item 1": "Buy Deku Shield"})
        forest = {spoiler_item(item) for location, item in spoiler["locations"].items() if place_of(location) == "KF"}
        self.assertFalse(SOH_MAJOR_ITEMS & forest)
        self.assertTrue([hint for hint in spoiler["hints"].values() if hint.endswith("is a foolish choice.")])

    def assert_hints_are_true(self, seed, settings=None):
        spoiler, plan = self.generate(seed, settings)
        hints = spoiler["hints"]
        self.assertEqual(list(hints), list(STONES.values()))
        self.assertEqual({entry["label"]: plain(entry["text"]) for entry in plan["stone_texts"]},
                         {label: hints[location] for label, location in STONES.items()})
        held = held_names(spoiler, plan)
        chest_hints = {plain(filled(CHEST_SENTENCES[location], [item])) for location, item in held.items()}
        junk = {plain(line) for line in JUNK}
        places = {phrase: area for area, phrase in PLACE_BY_AREA_PREFIX.items()}
        placed = list(spoiler["locations"].items())
        self.assertTrue(reach.reachable("Ganon", *placed, settings=spoiler["settings"]))
        steps = playthrough_steps(spoiler)

        def items_at(area, dungeon):
            """Items that a hint names at the place, with "hoards" for a dungeon location and "can be found at" for
            any other, as SoH words it."""
            return [item for location, item in held.items()
                    if place_of(location) == area and in_a_dungeon(location) == dungeon]

        self.assert_character_lines_are_true(spoiler, plan)
        for stone, hint in hints.items():
            with self.subTest(seed=seed, stone=stone, hint=hint):
                if hint in chest_hints or hint in junk:
                    continue
                if found := re.fullmatch(r"They say that (.+) is on the way of the hero\.", hint):
                    area = places[found[1]]
                    needed = [location for location in steps if location in spoiler["locations"]
                              and place_of(location) == area]
                    self.assertTrue(any(not reach.reachable("Ganon", *placed, (location, "Green Rupee"),
                                                            settings=spoiler["settings"])
                                        for location in needed))
                elif found := re.fullmatch(r"They say that plundering (.+) is a foolish choice\.", hint):
                    # No shuffled place of the area holds a major item, as SoH asks, and the seed can be finished
                    # with every place of the area emptied at once, the places the seed keeps as the game has them
                    # included: a dungeon's small keys, a kept shop shelf, or tokens a reward counts only together.
                    area = places[found[1]]
                    chests = [location for location in spoiler["locations"] if place_of(location) == area]
                    self.assertTrue(chests)
                    self.assertFalse(SOH_MAJOR_ITEMS
                                     & {spoiler_item(spoiler["locations"][location]) for location in chests})
                    emptied = dict(spoiler["locations"]) | {location: "Green Rupee" for location in
                                                            EVERY_PLACE | spoiler["locations"].keys()
                                                            if place_of(location) == area}
                    self.assertTrue(reach.reachable("Ganon", *emptied.items(), settings=spoiler["settings"]))
                elif found := re.fullmatch(r"They say that (.+) can be found at (.+)\.", hint):
                    area = places[found[2]]
                    self.assertIn(found[1], items_at(area, False))
                elif found := re.fullmatch(r"They say that (.+) hoards (.+)\.", hint):
                    area = places[found[1]]
                    self.assertIn(found[2], items_at(area, True))
                else:
                    self.fail("not a hint")
        return spoiler, plan

    def assert_character_lines_are_true(self, spoiler, plan):
        """Each prize line one of whose places the seed shuffles names what its places give, whatever the setting. Each
        character's hint names the places of the seed that hold its items, or what its places give where the seed
        shuffles one of them, in each of its messages, and the spoiler log has what each message says. A place the seed
        keeps names its own item. A seed that starts with an item a hint names writes it nowhere, Sheik speaks only where
        the Door of Time opens before the moat's scene, and no hint names a House of Skulltula reward whose tokens the
        seed starts with."""
        texts = {(entry["file"], entry["label"], entry.get("after", False)): plain(entry["text"])
                 for entry in plan["message_texts"]}
        held = held_names(spoiler, plan)

        def gives(place):
            return held[place] if place in held else OWN_NAMES[place]

        for row in PRIZE_LINES:
            places = places_of(row)
            if set(places) & held.keys():
                self.assertEqual(texts[(row["file"], row["label"], False)],
                                 plain(filled(row["sentence"], [gives(place) for place in places])), spoiler["seed"])
            else:
                self.assertNotIn((row["file"], row["label"], False), texts, spoiler["seed"])
        said = collections.defaultdict(list)
        given = spoiler["settings"]["Hints from characters"] == "Give hints"
        for row in CHARACTER_HINTS:
            places, key = places_of(row), (row["file"], row["label"], row["after"] == "yes")
            if row["items"]:
                lines = item_lines(row, spoiler)
                heard = not set(row["items"].split(",")) & set(spoiler["settings"]["Start with"]) and lines and (
                    row["hint"] != GANONDORF_HINT or "Player skippable scenes" not in spoiler["settings"]["Skip"])
            else:
                heard = bool(set(places) & held.keys()) and (
                    spoiler["settings"]["Door of Time"] in ("Song only", "Open") if row["hint"] == SHEIK_HINT
                    else all(spoiler["settings"]["Tokens"] < TOKENS_ASKED.get(place, 101) for place in places))
                lines = {plain(filled(row["sentence"], [gives(place) for place in places]))} if heard else set()
            if not (given and heard):
                self.assertNotIn(key, texts, spoiler["seed"])
                continue
            self.assertIn(texts[key], lines, spoiler["seed"])
            self.assert_written_as_the_row_asks(plan, row)
            said[row["hint"]].append(texts[key])
        self.assertEqual(spoiler["hints from characters"], said)

    def assert_written_as_the_row_asks(self, plan, row):
        """The row's message is in the plan after the game's own, or as a copy that its event shows, where the row asks
        for either."""
        [entry] = [entry for entry in plan["message_texts"]
                   if (entry["file"], entry["label"], entry.get("after", False))
                   == (row["file"], row["label"], row["after"] == "yes")]
        self.assertEqual(entry.get("copy_of", ""), row["copy_of"])
        if row["shown_at"]:
            flow, event, param = row["shown_at"].split(":")
            self.assertIn({"flow": flow, "event": event, "param": param,
                           "text": row["file"].removesuffix(".msbt") + ":" + row["label"]}, plan["event_texts"])

    def stones_naming(self, spoiler, plan, places):
        """The stones' hints that name a place of places: its own sentence, or its item at its area where no other place
        there holds that item, as SoH words them."""
        held = held_names(spoiler, plan)
        named = set()
        for location in places & held.keys():
            area = place_of(location)
            named.add(plain(filled(CHEST_SENTENCES[location], [held[location]])))
            if [place_of(other) for other, item in held.items() if item == held[location]].count(area) == 1:
                named |= {f"They say that {held[location]} can be found at {PLACE_BY_AREA_PREFIX[area]}.",
                          f"They say that {PLACE_BY_AREA_PREFIX[area]} hoards {held[location]}."}
        return named & set(spoiler["hints"].values())

    def test_characters_name_what_their_places_give(self):
        # At "Vanilla" a stone of seed CHARACTER_PLACES_SEED names a place that a character's hint names, the 40-token
        # reward's: "They say that slaying 40 Gold Skulltulas reveals a Piece of Heart". Sheik's hint has a test of its
        # own.
        hinted = {place for row in CHARACTER_HINTS if row["hint"] != SHEIK_HINT for place in places_of(row)}
        quiet, quiet_plan = self.generate(CHARACTER_PLACES_SEED, EVERY_HINTED_PLACE | NO_CHARACTER_HINTS)
        self.assertTrue(self.stones_naming(quiet, quiet_plan, hinted))
        spoiler, plan = self.generate(CHARACTER_PLACES_SEED, EVERY_HINTED_PLACE)
        held = placed_remake_items(spoiler, plan)
        self.assertLessEqual(hinted, held.keys())
        rows = [row for row in PRIZE_LINES + CHARACTER_HINTS
                if row["places"] and set(places_of(row)) <= held.keys() and row.get("hint") != SHEIK_HINT]
        written = {(entry["file"], entry["label"]) for entry in plan["message_texts"]}
        self.assertLessEqual({(row["file"], row["label"]) for row in rows}, written)
        self.assert_character_lines_are_true(spoiler, plan)
        self.assertFalse(self.stones_naming(spoiler, plan, hinted))
        # At "Vanilla" the prize lines are written all the same, and the hints are not.
        self.assert_character_lines_are_true(quiet, quiet_plan)
        quiet_written = {(entry["file"], entry["label"], entry.get("after", False))
                         for entry in quiet_plan["message_texts"]}
        self.assertLessEqual({(row["file"], row["label"], False) for row in rows if row in PRIZE_LINES}, quiet_written)
        self.assertFalse({(row["file"], row["label"], row["after"] == "yes") for row in CHARACTER_HINTS}
                         & quiet_written)

    def test_sheik_names_what_the_moat_gives_where_the_door_opens_before_it(self):
        # At the defaults the moat's item place is kept and its song place shuffled among the songs.
        rows = [row for row in CHARACTER_HINTS if row["hint"] == SHEIK_HINT]
        spoiler, plan = self.generate(SHEIK_SEED, {"Door of Time": "Song only"})
        self.assert_character_lines_are_true(spoiler, plan)
        held = held_names(spoiler, plan)
        self.assertNotIn("HF Ocarina of Time Item", held)
        said = f"the Ocarina of Time and {held['Song from Ocarina of Time']}."
        self.assertEqual(len(spoiler["hints from characters"][SHEIK_HINT]), len(rows))
        self.assertTrue(all(line.endswith(said) for line in spoiler["hints from characters"][SHEIK_HINT]), said)
        # With the door at Vanilla it opens only after the moat's scene, and he says nothing of it.
        spoiler, plan = self.generate(SHEIK_SEED)
        self.assert_character_lines_are_true(spoiler, plan)
        self.assertNotIn(SHEIK_HINT, spoiler["hints from characters"])
        # He leaves once the Prelude of Light's lesson plays, which can come before a player reaches him, so a stone may
        # still name his places.
        spoiler, plan = self.generate(SHEIK_STONE_SEED, {"Door of Time": "Song only"})
        self.assert_character_lines_are_true(spoiler, plan)
        self.assertIn(SHEIK_HINT, spoiler["hints from characters"])
        self.assertTrue(self.stones_naming(spoiler, plan, {"HF Ocarina of Time Item", "Song from Ocarina of Time"}))

    def test_saria_names_every_place_that_holds_an_ocarina(self):
        rows = [row for row in CHARACTER_HINTS if row["hint"] == SARIA_HINT]
        spoiler, plan = self.generate(SARIA_SEED, OCARINAS)
        self.assert_character_lines_are_true(spoiler, plan)
        ocarinas = places_holding(spoiler, "Progressive Ocarina")
        self.assertEqual(len(ocarinas), 2)
        said = spoiler["hints from characters"][SARIA_HINT]
        self.assertEqual(len(said), len(rows))
        for place in ocarinas:
            self.assertTrue(all(PLACE_BY_AREA_PREFIX[place_of(place)] in line for line in said), place)
        # Without "Ocarinas" her gift is the Fairy Ocarina in its place, and with one at the start no Link lacks one.
        for settings in ({}, OCARINAS | {"Start with": ["Fairy Ocarina"]}):
            spoiler, plan = self.generate(SARIA_SEED, settings)
            self.assert_character_lines_are_true(spoiler, plan)
            self.assertNotIn(SARIA_HINT, spoiler["hints from characters"])

    def test_dampes_diary_names_what_his_grave_holds_and_where_both_hookshots_are(self):
        for settings in (None, NO_CHARACTER_HINTS):
            spoiler, plan = self.generate(DIARY_SEED, settings)
            self.assert_character_lines_are_true(spoiler, plan)
            self.assertNotEqual(spoiler_item(spoiler["locations"]["Graveyard Hookshot Chest"]), "Progressive Hookshot")
            item = held_names(spoiler, plan)["Graveyard Hookshot Chest"]
            pages = [plain(entry["text"]) for entry in plan["message_texts"]
                     if entry["file"] == DIARY and not entry.get("after")]
            self.assertEqual(len(pages), 2, settings)
            self.assertTrue(all(item in page for page in pages), item)
            said = spoiler["hints from characters"].get(DIARY_HINT, [])
            if settings == NO_CHARACTER_HINTS:
                self.assertFalse(said)
                continue
            hookshots = places_holding(spoiler, "Progressive Hookshot")
            self.assertEqual(len(hookshots), 2)
            self.assertEqual(len(said), 1)
            for place in hookshots:
                self.assertIn(PLACE_BY_AREA_PREFIX[place_of(place)], said[0])

    def assert_gatekeeper_names(self, hint, item, seed, settings):
        """Every line of the gatekeeper's hint names the area of the one place that holds the item. Returns the seed's
        spoiler log, plan and place."""
        spoiler, plan = self.generate(seed, settings)
        self.assert_character_lines_are_true(spoiler, plan)
        [place] = places_holding(spoiler, item)
        said = spoiler["hints from characters"][hint]
        self.assertEqual(len(said), len([row for row in CHARACTER_HINTS if row["hint"] == hint]))
        self.assertTrue(all(where(spoiler, place, item) in line for line in said), said)
        return spoiler, plan, place

    def assert_gatekeeper_silent(self, hint, seed, settings):
        spoiler, plan = self.generate(seed, settings)
        self.assert_character_lines_are_true(spoiler, plan)
        self.assertNotIn(hint, spoiler["hints from characters"], settings)

    def test_kakariko_s_gate_guard_names_where_zelda_s_letter_lies(self):
        quiet, quiet_plan = self.generate(GATE_GUARD_SEED, LETTER_SHUFFLED | NO_CHARACTER_HINTS)
        [place] = places_holding(quiet, "Zelda's Letter")
        self.assertEqual(place_of(place), "Gerudo Training Ground")
        self.assertTrue(self.stones_naming(quiet, quiet_plan, {place}))
        spoiler, plan, hinted = self.assert_gatekeeper_names(GATE_GUARD_HINT, "Zelda's Letter", GATE_GUARD_SEED,
                                                             LETTER_SHUFFLED)
        self.assertEqual(hinted, place)
        self.assertFalse(self.stones_naming(spoiler, plan, {place}))
        # With her place kept, Zelda hands it over herself, and with the letter at the start the gate stands open.
        for settings in (None, LETTER_SHUFFLED | {"Start with": ["Zelda's Letter"]}):
            self.assert_gatekeeper_silent(GATE_GUARD_HINT, GATE_GUARD_SEED, settings)

    def test_king_zora_names_where_ruto_s_letter_lies(self):
        quiet, quiet_plan = self.generate(KING_ZORA_SEED, NO_CHARACTER_HINTS)
        [place] = places_holding(quiet, "Bottle with Ruto's Letter")
        self.assertEqual(place_of(place), "Dodongos Cavern")
        self.assertTrue(self.stones_naming(quiet, quiet_plan, {place}))
        spoiler, plan, hinted = self.assert_gatekeeper_names(KING_ZORA_HINT, "Bottle with Ruto's Letter",
                                                             KING_ZORA_SEED, None)
        self.assertEqual(hinted, place)
        self.assertFalse(self.stones_naming(spoiler, plan, {place}))
        # With "Loose items" at "Vanilla" the letter lies at the bottom of the lake, as in the game.
        for settings in ({"Loose items": "Vanilla"}, {"Start with": ["Ruto's Letter"]}):
            self.assert_gatekeeper_silent(KING_ZORA_HINT, KING_ZORA_SEED, settings)

    def test_the_gerudo_name_where_the_gerudo_pass_lies(self):
        quiet, quiet_plan = self.generate(GERUDO_SEED, PASS_SHUFFLED | NO_CHARACTER_HINTS)
        [place] = places_holding(quiet, "Gerudo Membership Card")
        self.assertEqual(place, "Spirit Temple Child Early Torches Chest")
        self.assertTrue(self.stones_naming(quiet, quiet_plan, {place}))
        spoiler, plan, hinted = self.assert_gatekeeper_names(GERUDO_HINT, "Gerudo Membership Card", GERUDO_SEED,
                                                             PASS_SHUFFLED)
        self.assertEqual(hinted, place)
        self.assertFalse(self.stones_naming(spoiler, plan, {place}))
        # A "Free" fortress starts after the rescue and without the pass, so the Gerudo still catch Link.
        self.assert_gatekeeper_names(GERUDO_HINT, "Gerudo Membership Card", GERUDO_SEED, PASS_SHUFFLED | FORTRESS_FREE)
        # With the group left out the rescue hands over the pass, as in the game, and a "Free" fortress starts with it.
        for settings in (None, FORTRESS_FREE, PASS_SHUFFLED | {"Start with": ["Gerudo Pass"]}):
            self.assert_gatekeeper_silent(GERUDO_HINT, GERUDO_SEED, settings)

    def test_more_characters_name_the_prize_the_seed_put_at_their_place(self):
        rows = [row for row in PRIZE_LINES if row["file"] in RETOLD]
        self.assertEqual({row["file"] for row in rows}, RETOLD)
        for settings in (GIFTS_SHUFFLED | SWORD_SHUFFLED, GIFTS_SHUFFLED | SWORD_SHUFFLED | NO_CHARACTER_HINTS):
            spoiler, plan = self.generate("1", settings)
            self.assert_character_lines_are_true(spoiler, plan)
            written = {(entry["file"], entry["label"]) for entry in plan["message_texts"] if not entry.get("after")}
            self.assertLessEqual({(row["file"], row["label"]) for row in rows}, written, settings)

    def test_ganondorf_names_where_the_light_arrows_are_in_his_scene(self):
        spoiler, plan = self.generate("1", SCENES_PLAYED)
        self.assert_character_lines_are_true(spoiler, plan)
        [place] = places_holding(spoiler, "Light Arrows")
        [said] = spoiler["hints from characters"][GANONDORF_HINT]
        self.assertTrue(said.endswith(f"the Light Arrows from {where(spoiler, place, 'Light Arrows')}!"), said)
        # A subtitle shows one box.
        [text] = [entry["text"] for entry in plan["message_texts"] if entry["file"].endswith("BossIn.msbt")]
        self.assertNotIn("{page}", text)
        # With the player's skippable scenes skipped, his scene never plays.
        spoiler, plan = self.generate("1")
        self.assert_character_lines_are_true(spoiler, plan)
        self.assertNotIn(GANONDORF_HINT, spoiler["hints from characters"])

    def test_the_altar_names_where_the_stones_and_the_medallions_are_and_the_rules(self):
        # At the defaults a reward lies at Rauru's place; with ALTAR_SETTINGS at a place that is no boss's.
        for settings, place in ((None, "the Chamber of Sages"), (ALTAR_SETTINGS, None), (ADULT_START, "already yours")):
            spoiler, plan = self.generate(ALTAR_SEED, settings)
            self.assert_character_lines_are_true(spoiler, plan)
            said = {hint: lines for hint, lines in spoiler["hints from characters"].items()
                    if hint in (CHILD_ALTAR, ADULT_ALTAR)}
            self.assertEqual(sorted(map(len, said.values())), [1, 1], settings)
            for hint, rules in ((CHILD_ALTAR, ["Door of Time"]), (ADULT_ALTAR, ["Rainbow Bridge", "Ganon's boss key"])):
                for rule in rules:
                    self.assertIn(plain(RULE_LINES[rule][spoiler["settings"][rule]]), said[hint][0], settings)
            rewards = [location for location, placed in spoiler["locations"].items()
                       if spoiler_item(placed) in {SOH_NAMES[reward] for reward in REWARDS}]
            if place:
                self.assertTrue(any(place in lines[0] for lines in said.values()), settings)
            else:
                self.assertTrue(set(rewards) - {row["location"] for row in REWARD_SITES}, settings)

    def test_the_altar_says_ganon_s_boss_key_lies_in_its_tower_where_the_castle_is_not_shuffled(self):
        spoiler, plan = self.generate(ALTAR_SEED, {"Shuffled dungeons": DUNGEONS[:-1], "Ganon's boss key": "Overworld"})
        self.assert_character_lines_are_true(spoiler, plan)
        self.assertNotIn("Ganon's Castle Tower Boss Key Chest", spoiler["locations"])
        self.assertIn(plain(RULE_LINES["Ganon's boss key"]["Vanilla"]), spoiler["hints from characters"][ADULT_ALTAR][0])

    def test_malon_names_her_cow_s_item_only_with_the_cows_shuffled(self):
        [row] = [row for row in CHARACTER_HINTS if row["places"] == "KF Links House Cow"]
        for seed in ("1", "2"):
            spoiler, plan = self.generate(seed, {"Gifts": DEFAULT_SETTINGS["Gifts"] + ["Cows"]})
            texts = {(entry["file"], entry["label"]): plain(entry["text"]) for entry in plan["message_texts"]}
            item = held_names(spoiler, plan)["KF Links House Cow"]
            self.assertEqual(texts[(row["file"], row["label"])], plain(filled(row["sentence"], [item])), seed)
            self.assertIn(texts[(row["file"], row["label"])], spoiler["hints from characters"][row["hint"]])
            _, kept = self.generate(seed)
            self.assertNotIn((row["file"], row["label"]),
                             [(entry["file"], entry["label"]) for entry in kept["message_texts"]], seed)

    def test_a_house_of_skulltula_reward_whose_tokens_link_starts_with_is_not_named(self):
        # With 30 tokens at the start, the cursed children for 10, 20 and 30 never hang in the house.
        spoiler, plan = self.generate("3", EVERY_HINTED_PLACE | {"Tokens": 30})
        self.assert_character_lines_are_true(spoiler, plan)
        named = {row["places"] for row in CHARACTER_HINTS if row["hint"] in spoiler["hints from characters"]}
        self.assertEqual({place for place in TOKENS_ASKED if place in named},
                         {f"Kak {tokens} Gold Skulltula Reward" for tokens in (40, 50, 100)})

    def stones_naming_the_sword(self, spoiler, plan):
        return self.stones_naming(spoiler, plan, {location for location, placed in spoiler["locations"].items()
                                                  if spoiler_item(placed) == "Kokiri Sword"})

    def test_a_hint_about_items_is_written_where_one_lies_at_a_reward_whose_tokens_link_starts_with(self):
        spoiler, plan = self.generate(SWORD_AT_A_TOKEN_REWARD_SEED, SWORD_SHUFFLED | {"Tokens": 100})
        [place] = places_holding(spoiler, "Kokiri Sword")
        self.assertIn(place, TOKENS_ASKED)
        self.assertIn("KF Mido Hint", spoiler["hints from characters"])
        self.assert_character_lines_are_true(spoiler, plan)

    def test_mido_names_where_the_kokiri_sword_lies_and_a_deku_shield_is_sold(self):
        for seed in range(800, 820):
            spoiler, plan = self.generate(str(seed), CHESTS_ALONE)
            self.assert_character_lines_are_true(spoiler, plan)
            self.assertEqual(len(spoiler["hints from characters"]["KF Mido Hint"]),
                             len([row for row in CHARACTER_HINTS if row["hint"] == "KF Mido Hint"]))
        # Seed 811 puts the sword in a chest of Mido's House, and the Kokiri Shop sells the game's Deku Shield.
        spoiler, _ = self.generate("811", CHESTS_ALONE)
        for line in spoiler["hints from characters"]["KF Mido Hint"]:
            self.assertRegex(line, "Kokiri Sword (I hid )?in Kokiri Forest.* Deku Shield in Kokiri Forest")
        # At Vanilla he names the forest, where its own chest holds it, as SoH's hint names wherever the sword is.
        spoiler, plan = self.generate("800")
        self.assert_character_lines_are_true(spoiler, plan)
        self.assertIn("the Kokiri Sword I hid in Kokiri Forest", spoiler["hints from characters"]["KF Mido Hint"][0])
        # With the goods shuffled among the shops, seed 1 sells its one Deku Shield in the Zora Shop.
        spoiler, plan = self.generate("1", CHESTS_ALONE | {"Shop goods": "Goods shuffled among the shops"})
        self.assert_character_lines_are_true(spoiler, plan)
        self.assertEqual(places_holding(spoiler, "Buy Deku Shield"), ["ZD Shop Item 1"])
        for line in spoiler["hints from characters"]["KF Mido Hint"]:
            self.assertIn("Deku Shield in Zora Domain", line)

    def test_a_place_a_character_names_is_not_named_again_by_a_stone(self):
        for seed in range(800, 860):
            spoiler, plan = self.generate(str(seed), SWORD_SHUFFLED)
            self.assertFalse(self.stones_naming_the_sword(spoiler, plan), seed)

    def test_a_stone_may_name_where_biggorons_sword_lies_in_a_chest_or_on_a_skulltula(self):
        for seed, settings, place in (("8", None, "DMT Chest"),
                                      ("11", {"Gold Skulltulas": "All"}, "Fire Temple GS Song of Time Room")):
            spoiler, plan = self.generate(seed, settings)
            self.assertEqual(places_holding(spoiler, "Biggoron's Sword"), [place])
            self.assertTrue(self.stones_naming(spoiler, plan, {place}), seed)

    def test_a_seed_starts_with_what_is_chosen(self):
        chosen = list(START_ITEMS)
        spoiler, plan = self.generate("31", CHESTS_ALONE | {"Start with": chosen[::-1]})
        self.assertEqual(spoiler["settings"]["Start with"], chosen)
        self.assertEqual(plan["start_items"], [START_ITEMS[name] for name in chosen])
        # A Red Rupee takes the place of each started item's shuffled copy, as SoH's pool puts junk in its place.
        rows = {row["hash"]: row for row in SHUFFLED}
        chests = {rows[entry["hash"]]["location"]: entry["drop_actor"] for entry in plan["chests"]}
        self.assertEqual(collections.Counter(chests.values()),
                         POOL - collections.Counter(START_COPIES.values())
                         + collections.Counter({"TBox_Rupee_Red": len(START_COPIES)}))
        # The logic holds each from the start, so the route takes none from a shuffled place, and Mido has no sword to
        # tell of. As SoH's logic does, it counts a Deku or Hylian Shield only once bought, so a route may buy one.
        self.assertFalse(set(START_ITEMS) & set(playthrough_steps(spoiler).values()))
        self.assertEqual(list(spoiler["playthrough"].values())[-1], {"Ganon": "Triforce"})
        self.assert_character_lines_are_true(spoiler, plan)
        self.assertNotIn("KF Mido Hint", spoiler["hints from characters"])
        self.assertEqual(self.route_out_of_reach(spoiler), [])

    def test_a_started_item_of_one_step_leaves_the_place_that_gives_it(self):
        # With the Gerudo Pass, Malon's Egg and Zelda's Letter beside the default groups, each item's usual place is
        # shuffled: chests, gifts and two loose spots.
        chosen = list(START_ITEMS_FROM_PLACES)
        copies = [copy for _, copy, _ in START_ITEMS_FROM_PLACES.values()]
        groups = {"Gifts": [*DEFAULT_SETTINGS["Gifts"], "Gerudo Pass", "Malon's Egg", "Zelda's Letter"]}
        for seed in ("1", "2", "3"):
            spoiler, plan = self.assert_hints_are_true(seed, groups | {"Start with": chosen[::-1]})
            self.assertEqual(spoiler["settings"]["Start with"], chosen, seed)
            self.assertEqual(plan["start_items"], [actor for actor, _, _ in START_ITEMS_FROM_PLACES.values()], seed)
            self.assertIs(plan["start_values"]["Npc_Hylia_Soldier_003_GateOpen"], True, seed)
            placed = placed_remake_items(spoiler, plan)
            unstarted = placed_remake_items(*self.generate(seed, groups))
            self.assertTrue(set(copies) <= set(unstarted.values()), seed)
            self.assertFalse(set(copies) & set(placed.values()), seed)
            for _, copy, place in START_ITEMS_FROM_PLACES.values():
                self.assertNotEqual(placed[place], copy, (seed, place))
            self.assertEqual(list(placed.values()).count("TBox_Rupee_Red"),
                             list(unstarted.values()).count("TBox_Rupee_Red") + len(copies), seed)
            self.assertEqual(list(spoiler["playthrough"].values())[-1], {"Ganon": "Triforce"}, seed)
            self.assertEqual(self.route_out_of_reach(spoiler), [], seed)

    def test_a_seed_starts_with_the_hearts_and_tokens_chosen(self):
        # SoH's balanced pool holds 6 Heart Containers and 28 Pieces of Heart for a start of seven hearts, two and eight
        # fewer than for three, and none for twenty. It holds a shuffled token fewer for each started token.
        left_out = collections.Counter({"Obj_Heart_Container": 2, "Obj_Heart_Piece": 8, "Item_Token_Gold": 30})
        for seed in ("1", "2"):
            spoiler, plan = self.assert_hints_are_true(seed, SKULLTULAS_SHUFFLED | {"Hearts": 7, "Tokens": 30})
            self.assertEqual([spoiler["settings"][name] for name in ("Hearts", "Tokens")], [7, 30], seed)
            self.assertEqual([plan["start_hearts"], plan["start_items"].count("Item_Token_Gold")], [7, 30], seed)
            unstarted = self.generate(seed, SKULLTULAS_SHUFFLED)
            self.assertEqual([unstarted[1]["start_hearts"], unstarted[1]["start_items"]], [3, []], seed)
            self.assertEqual(collections.Counter(placed_remake_items(spoiler, plan).values()),
                             collections.Counter(placed_remake_items(*unstarted).values()) - left_out
                             + collections.Counter({"TBox_Rupee_Red": left_out.total()}), seed)
            self.assertEqual(self.route_out_of_reach(spoiler), [], seed)
            spoiler, plan = self.assert_hints_are_true(seed, {"Hearts": 20})
            placed = set(placed_remake_items(spoiler, plan).values())
            self.assertFalse({"Obj_Heart_Container", "Obj_Heart_Piece"} & placed, seed)
            self.assertEqual(self.route_out_of_reach(spoiler), [], seed)

    def test_a_started_item_no_place_gives_stays_out_of_the_pool(self):
        # The pool holds no bean, as SoH's does with its merchants kept.
        spoiler, plan = self.assert_hints_are_true("4", {"Start with": ["Magic Beans"]})
        self.assertEqual(spoiler["settings"]["Start with"], ["Magic Beans"])
        self.assertEqual(plan["start_items"], ["Item_MagicBean"] * 10)
        self.assertEqual(plan["start_values"]["Get_MagicBeans"], 10)
        self.assertEqual(collections.Counter(placed_remake_items(spoiler, plan).values()),
                         collections.Counter(placed_remake_items(*self.generate("4")).values()))
        self.assertEqual(self.route_out_of_reach(spoiler), [])

    def test_a_started_item_whose_place_is_kept_is_refused(self):
        out = pathlib.Path(self.tmp.name)
        for item, group in GROUPS_STARTED_ITEMS_NEED.items():
            settings = {"Gifts": [name for name in GIFT_GROUPS if name != group], "Start with": [item]}
            result = subprocess.run([SEEDGEN, "11", out / "spoiler.json", out / "plan.json", json.dumps(settings)],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 1, item)
            self.assertIn(f'Start with: {item} needs "{group}" among the "Gifts"', result.stderr)
            self.assertFalse((out / "spoiler.json").exists())

    def test_a_seed_that_starts_with_the_kokiri_sword_starts_sarias_run_up_played(self):
        run_up = "HavePlayedEvent.Dm_Kokiri_0050"
        greeting_played = {"Skip": [name for name in SKIPS if name != "Saria's greeting"]}
        _, sword = self.generate("38", {"Start with": ["Kokiri Sword"]} | greeting_played)
        _, shield = self.generate("38", {"Start with": ["Deku Shield"]} | greeting_played)
        self.assertIs(sword["start_values"].get(run_up), True)
        self.assertNotIn(run_up, shield["start_values"])

    def test_a_seed_starts_with_each_item_that_comes_in_steps_at_its_highest_step(self):
        chosen = list(START_STEPS)
        spoiler, plan = self.generate("32", {"Start with": chosen[::-1]} | GIFTS_SHUFFLED)
        self.assertEqual(spoiler["settings"]["Start with"], chosen)
        self.assertEqual(plan["start_items"], [actor for name in chosen for actor in START_STEPS[name]])
        placed = placed_remake_items(spoiler, plan)
        self.assertFalse(set(STEP_COPIES) & set(placed.values()))
        unstarted = placed_remake_items(*self.generate("32", GIFTS_SHUFFLED))
        self.assertEqual(list(placed.values()).count("TBox_Rupee_Red"),
                         list(unstarted.values()).count("TBox_Rupee_Red") + len(STEP_COPIES))
        self.assertEqual(list(spoiler["playthrough"].values())[-1], {"Ganon": "Triforce"})
        self.assertEqual(self.route_out_of_reach(spoiler), [])

    def test_a_seed_starts_with_magic_and_bottles_at_their_highest_step(self):
        # At the defaults the Great Fairies' magic gifts are shuffled, and so are the bottles of Anju's cuccos, the
        # Big Poe buyer and Talon's cuccos, which gives a bottle of milk. Each started step and the started Big Poe
        # leave one of them out of the pool with a Red Rupee in its stead, while any is left.
        chosen = ["Big Poe", "Gift of Doubled Magic", "Empty Bottles (3)"]
        copies = ["Item_FairyBless_MP", "Item_FairyBless_MPDouble", "Item_Bottle", "Item_Bottle", "Item_Bottle_Milk"]
        for seed in ("1", "2"):
            spoiler, plan = self.assert_hints_are_true(seed, {"Start with": chosen[::-1]})
            self.assertEqual(spoiler["settings"]["Start with"], chosen, seed)
            self.assertEqual(plan["start_items"], ["Item_Bottle_BigPoe", "Item_FairyBless_MP",
                                                   "Item_FairyBless_MPDouble", "Item_Bottle", "Item_Bottle",
                                                   "Item_Bottle"], seed)
            placed = collections.Counter(placed_remake_items(spoiler, plan).values())
            unstarted = collections.Counter(placed_remake_items(*self.generate(seed)).values())
            self.assertEqual(placed, unstarted - collections.Counter(copies)
                             + collections.Counter({"TBox_Rupee_Red": len(copies)}), seed)
            self.assertEqual(self.route_out_of_reach(spoiler), [], seed)

    def test_a_started_strength_step_leaves_as_many_strength_upgrades_out(self):
        # The pool holds three Strength Upgrades, Darunia's and the two gauntlet chests'. Each step of strength includes
        # the ones before it.
        unstarted = placed_remake_items(*self.generate("1", {"Gifts": ["Story gifts"]}))
        for step, held in {None: 0, **STARTED_STRENGTH}.items():
            spoiler, plan = self.generate("1", {"Gifts": ["Story gifts"], "Start with": [step] if step else []})
            placed = placed_remake_items(spoiler, plan)
            pooled = [location for location, item in spoiler["locations"].items()
                      if spoiler_item(item) == "Strength Upgrade"]
            self.assertEqual(sorted(STRENGTH_STEPS[placed[location]] for location in pooled),
                             list(range(held + 1, len(STRENGTH_STEPS) + 1)), step)
            self.assertEqual(list(placed.values()).count("TBox_Rupee_Red"),
                             list(unstarted.values()).count("TBox_Rupee_Red") + held, step)

    def test_the_best_strength_held_is_never_below_the_steps_the_logic_counts(self):
        # The logic counts each Strength Upgrade found as one step of strength past the started one. The game gives the
        # item the plan names at each place, and with the program patch it keeps the best held (seen in the game). A
        # place the seed keeps gives its own item, and one that gives a started step again counts for nothing.
        cases = itertools.product(range(len(STRENGTH_STEPS) + 1),
                                  itertools.product((False, True), repeat=len(KEPT_STRENGTH)))
        for seed, (started, kept) in enumerate(cases, 1):
            settings = {"Gifts": DEFAULT_SETTINGS["Gifts"], "Shuffled dungeons": DUNGEONS,
                        "Start with": [step for step, held in STARTED_STRENGTH.items() if held == started]}
            for (_, setting, choice), keep in zip(KEPT_STRENGTH.values(), kept):
                settings[setting] = [name for name in settings[setting] if not keep or name != choice]
            spoiler, plan = self.generate(str(seed), settings)
            placed = placed_remake_items(spoiler, plan)
            found = [STRENGTH_STEPS[placed[location]] for location, item in spoiler["locations"].items()
                     if spoiler_item(item) == "Strength Upgrade"]
            found += [STRENGTH_STEPS[item] for (item, _, _), keep in zip(KEPT_STRENGTH.values(), kept)
                      if keep and STRENGTH_STEPS[item] > started]
            self.assertEqual(started + len(found), len(STRENGTH_STEPS), (seed, settings))
            for order in itertools.permutations(found):
                for count in range(1, len(order) + 1):
                    self.assertGreaterEqual(max(started, *order[:count]), started + count, (seed, settings, order))

    def test_a_started_tunic_leaves_the_gifts(self):
        # With the gifts shuffled, King Zora's place adds a Zora Tunic to the pool and Darunia's son's a Goron Tunic. A
        # seed that starts with one leaves it out, with a Red Rupee in its stead.
        for tunic, copy in (("Zora Tunic", "Obj_Armor_Zora"), ("Goron Tunic", "Obj_Armor_Goron")):
            for seed in ("1", "2", "3"):
                placed = placed_remake_items(*self.generate(seed, GIFTS_SHUFFLED | {"Start with": [tunic]}))
                unstarted = placed_remake_items(*self.generate(seed, GIFTS_SHUFFLED))
                self.assertIn(copy, unstarted.values(), (tunic, seed))
                self.assertNotIn(copy, placed.values(), (tunic, seed))
                self.assertEqual(list(placed.values()).count("TBox_Rupee_Red"),
                                 list(unstarted.values()).count("TBox_Rupee_Red") + 1, (tunic, seed))

    def test_each_cow_gives_the_seeds_item_by_a_claim_of_its_own(self):
        # With "Cows" ticked, each cow of remake/cows.tsv is a place of the shuffle, and SoH's pool takes junk for
        # each, here the filler. The plan gates each cow's milk on a claim of its own with the item the fill put there.
        # Every route stays in reach and every hint is true, and some routes take a cow's item.
        on_route = 0
        for seed in map(str, range(1, 21)):
            spoiler, plan = self.assert_hints_are_true(seed, {"Gifts": ["Cows"]})
            unticked = placed_remake_items(*self.generate(seed, {"Gifts": []}))
            placed = placed_remake_items(spoiler, plan)
            self.assertEqual(set(cow_gifts(plan)), {row["location"] for row in COWS}, seed)
            self.assertEqual(list(placed.values()).count("TBox_Rupee_Red"),
                             list(unticked.values()).count("TBox_Rupee_Red") + len(COWS), seed)
            for location, item in cow_gifts(plan).items():
                self.assertIn((item, spoiler_item(spoiler["locations"][location])), ITEM_PAIRS, (seed, location))
            self.assertEqual(self.route_out_of_reach(spoiler), [], seed)
            on_route += bool(set(cow_gifts(plan)) & set(playthrough_steps(spoiler)))
        self.assertTrue(on_route)

    def test_a_route_takes_the_fortress_cows_item_once_the_gerudo_let_link_be(self):
        # Seed 16 with "Cows" ticked puts an item the route needs in the Gerudo Fortress cow, which only an adult
        # meets. The Gerudo beside it lets Link be once the carpenters' rescue has moved the Spirit quest on, and the
        # route takes the cow's item in a later sphere than the rescue.
        spoiler, plan = self.assert_hints_are_true("16", {"Gifts": ["Cows"]})
        route = list(playthrough_steps(spoiler))
        self.assertIn((cow_gifts(plan)["GF Cow"], spoiler["locations"]["GF Cow"]), ITEM_PAIRS)
        self.assertLess(route.index("GF Freed All Carpenters"), route.index("GF Cow"))
        self.assertEqual(self.route_out_of_reach(spoiler), [])

    def test_sarias_place_gives_its_item_with_her_greeting_skipped_or_played(self):
        # Her farewell on the bridge plays once Link walks onto it, until Dm_Kokiri_0150 has played, and her gift's
        # scene follows it. The greeting's skip starts only her talk outside Link's house played, so either way the
        # bridge scene comes and both of its events give the placed item.
        sites = [("Event/EventFlow/Dm_Kokiri_0155.bfevfl.zs", event, param)
                 for event, param in (("Event68", "Actor"), ("Event77", "ActorName"))]
        for skip in (SKIPS, [name for name in SKIPS if name != "Saria's greeting"]):
            spoiler, plan = self.generate("2", {"Gifts": ["Ocarinas"], "Skip": skip})
            texts = {(entry["flow"], entry["event"], entry["param"]): entry["text"] for entry in plan["event_texts"]}
            held = placed_remake_items(spoiler, plan)["LW Gift From Saria"]
            self.assertNotIn(held, ("Item_Ocarina_Fairy", "TBox_Rupee_Red"), skip)
            self.assertEqual([texts.get(site) for site in sites], [held, held], skip)
            self.assertFalse({"HavePlayedEvent.Dm_Kokiri_0150", "HavePlayedEvent.Dm_Kokiri_0155"}
                             & plan["start_values"].keys(), skip)
            self.assertEqual(self.route_out_of_reach(spoiler), [], skip)

    def test_a_route_takes_the_moat_for_its_scene_whatever_the_moat_holds(self):
        # The Door of Time opens after Zelda's scene at the moat, whatever her place gives, and Ganon waits beyond it
        # for adult Link. So every route takes the moat's place, though in some seeds it holds no ocarina.
        other = 0
        for seed in map(str, range(1, 21)):
            log, _ = self.generate(seed, {"Gifts": ["Ocarinas"]})
            self.assertIn("HF Ocarina of Time Item", playthrough_steps(log), seed)
            other += log["locations"]["HF Ocarina of Time Item"] != "Progressive Ocarina"
            self.assertEqual(self.route_out_of_reach(log), [], seed)
        self.assertTrue(other)

    def test_a_started_fairy_ocarina_leaves_one_ocarina_out_and_sarias_place_in(self):
        # With its ocarinas shuffled, SoH's pool holds one ocarina fewer for a started one, and Saria's place stays in
        # the shuffle. So a seed that starts with the Fairy Ocarina leaves hers out of the pool, with a Red Rupee in its
        # stead, keeps the Ocarina of Time, and her place holds what the seed puts there, a step of the route in some
        # seeds.
        on_route = 0
        for seed in map(str, range(1, 21)):
            spoiler, plan = self.generate(seed, {"Gifts": ["Ocarinas"], "Start with": ["Fairy Ocarina"]})
            placed = placed_remake_items(spoiler, plan)
            unstarted = placed_remake_items(*self.generate(seed, {"Gifts": ["Ocarinas"]}))
            self.assertIn("Item_Ocarina_Fairy", unstarted.values(), seed)
            self.assertNotIn("Item_Ocarina_Fairy", placed.values(), seed)
            self.assertIn("Item_Ocarina_Time", placed.values(), seed)
            self.assertEqual(list(placed.values()).count("TBox_Rupee_Red"),
                             list(unstarted.values()).count("TBox_Rupee_Red") + 1, seed)
            on_route += "LW Gift From Saria" in playthrough_steps(spoiler)
            self.assertEqual(self.route_out_of_reach(spoiler), [], seed)
        self.assertTrue(on_route)

    def test_a_place_that_gives_a_started_step_again_counts_for_nothing(self):
        # Saria, the diving game, the two wallet rewards and the Bomb Bag's chest of a dungeon left out each give one
        # named step, which a seed that starts with it already holds. The logic would count the next step there.
        again = {"LW Gift From Saria", "ZD Diving Minigame", "Kak 10 Gold Skulltula Reward",
                 "Kak 30 Gold Skulltula Reward"}
        started = ["Hookshot", "Silver Scale", "Giant's Wallet", "Fairy Ocarina"]
        # With the Giant's Wallet started, both rewards would make four wallets, more than the logic's count holds.
        cases = [(seed, {"Start with": started}, again) for seed in ("9", "33", "34", "35", "36")]
        cases.append(("37", {"Start with": [*started, "Bomb Bag (20 bombs)"],
                             "Shuffled dungeons": [name for name in DUNGEONS if name != "Dodongo Cavern"]},
                      again | {"Dodongos Cavern Bomb Bag Chest"}))
        for seed, settings, given_again in cases:
            spoiler, _ = self.generate(seed, CHESTS_ALONE | settings)
            self.assertFalse(given_again & set(playthrough_steps(spoiler)), seed)
            self.assertEqual(list(spoiler["playthrough"].values())[-1], {"Ganon": "Triforce"}, seed)
            self.assertEqual(self.route_out_of_reach(spoiler), [], seed)

    def test_a_seed_starts_with_the_songs_chosen(self):
        # The songs follow the items in the list, each in the game's order, and the logic holds each from the start,
        # so no route learns one.
        items, songs = ["Fairy Ocarina", "Kokiri Sword"], ["Song of Time", "Zelda's Lullaby", "Sun's Song"]
        for seed, settings in (("39", CHESTS_ALONE), ("40", SONGS_SHUFFLED)):
            spoiler, plan = self.assert_hints_are_true(seed, settings | {"Start with": [*songs, *items]})
            self.assertEqual(spoiler["settings"]["Start with"],
                             ["Kokiri Sword", "Fairy Ocarina", "Zelda's Lullaby", "Sun's Song", "Song of Time"])
            self.assertEqual(plan["start_items"], ["Weapon_Sword_Kokiri", "Item_Ocarina_Fairy",
                                                   "Item_Melody_ZeldaLullaby", "Item_Melody_SunSong",
                                                   "Item_Melody_TimeSong"])
            learned = {SONGS[item]["song"] for item in playthrough_steps(spoiler).values() if item in SONGS}
            self.assertFalse(learned & {START_SONGS[song] for song in songs}, seed)
            self.assertEqual(list(spoiler["playthrough"].values())[-1], {"Ganon": "Triforce"}, seed)
            self.assertEqual(self.route_out_of_reach(spoiler), [], seed)

    def test_a_warp_song_that_lands_outside_the_forest_starts_only_with_its_way_back_open(self):
        # A "Closed" forest's Kokiri at the bridge stops young Link walking back in until the Deku Tree is done (seen).
        # The Minuet lands in the meadow, from which he walks home through the Lost Woods.
        out = pathlib.Path(self.tmp.name)
        for song in ("Bolero of Fire", "Serenade of Water", "Requiem of Spirit", "Nocturne of Shadow",
                     "Prelude of Light"):
            settings = {"Kokiri Forest": "Closed", "Start with": [song]}
            result = subprocess.run([SEEDGEN, "27", out / "spoiler.json", out / "plan.json", json.dumps(settings)],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 1, song)
            self.assertIn(f'Start with: {song} lands outside Kokiri Forest, so it needs "Kokiri Forest" at "Open" or '
                          '"Closed Deku"', result.stderr)
            self.assertFalse((out / "spoiler.json").exists())
            for forest in ("Closed Deku", "Open"):
                spoiler, _ = self.generate("27", {"Kokiri Forest": forest, "Start with": [song]})
                self.assertEqual(spoiler["settings"]["Start with"], [song])
        spoiler, _ = self.generate("27", {"Kokiri Forest": "Closed", "Start with": ["Minuet of the Forest"]})
        self.assertEqual(spoiler["settings"]["Start with"], ["Minuet of the Forest"])

    def test_with_the_songs_shuffled_a_started_songs_place_holds_an_item_of_the_pool(self):
        # As in SoH, a started song leaves the pool, and a Red Rupee joins it in its stead. The songs take eleven of the
        # twelve places, or fewer, and a place left over holds any item a gift may hold, never a song. Each seed's route
        # takes a place left over: the royal tomb's in seed 10, the Ice Cavern Sheik's in seed 4 and Impa's in seed 17,
        # whose started songs need the forest's way out open.
        for seed, started, forest, taken in (
                ("10", ["Sun's Song"], {}, "Song from Royal Family's Tomb"),
                ("4", ["Song of Storms", "Epona's Song"], {}, "Sheik in Ice Cavern"),
                ("17", list(START_SONGS), CLOSED_DEKU, "Song from Impa")):
            settings = SONGS_SHUFFLED | forest | {"Start with": started}
            spoiler, plan = self.assert_hints_are_true(seed, settings)
            placed = placed_remake_items(spoiler, plan)
            unstarted = placed_remake_items(*self.generate(seed, SONGS_SHUFFLED | forest))
            self.assertEqual(collections.Counter(placed.values()),
                             collections.Counter(unstarted.values())
                             - collections.Counter(START_SONGS[song] for song in started)
                             + collections.Counter({"TBox_Rupee_Red": len(started)}), seed)
            taught = {row["location"]: spoiler["locations"][row["location"]] for row in SONG_PLACES}
            left = [location for location, item in taught.items() if item not in SONGS]
            self.assertEqual(len(left), len(started), seed)
            self.assertEqual(sorted(SONGS[item]["song"] for item in taught.values() if item in SONGS),
                             sorted(set(START_SONGS.values()) - {START_SONGS[song] for song in started}), seed)
            for location in left:
                self.assertIn((placed[location], spoiler_item(taught[location])), ITEM_PAIRS, (seed, location))
            texts, numbers = song_lessons(spoiler, placed)
            lessons = {row["lesson"] for row in SONG_PLACES} | {row["gift"].split(":")[0] for row in SONG_PLACES}
            self.assertEqual([text for text in plan["event_texts"] if text["flow"] in lessons
                              and text["param"] in ("MessageId", "ActorName")], texts, seed)
            self.assertEqual(plan["event_numbers"], numbers, seed)
            entries, nexts = lesson_cuts(left)
            self.assertEqual([entry for entry in plan["event_entries"] if entry["flow"] in lessons], entries, seed)
            self.assertEqual([entry for entry in plan["event_nexts"] if entry["flow"] in lessons], nexts, seed)
            self.assertEqual(sorted(set(left) & playthrough_steps(spoiler).keys()), [taken], seed)
            self.assertEqual(list(spoiler["playthrough"].values())[-1], {"Ganon": "Triforce"}, seed)
            self.assertEqual(self.route_out_of_reach(spoiler), [], seed)

    def test_characters_give_no_hints_at_vanilla(self):
        # Seed 2 puts the Kokiri Sword in Kokiri Forest, and with Mido silent a stone names it there.
        spoiler, plan = self.generate("2", CHESTS_ALONE | NO_CHARACTER_HINTS)
        given, given_plan = self.generate("2", CHESTS_ALONE)
        prize_lines = [(row["file"], row["label"]) for row in PRIZE_LINES
                       if set(places_of(row)) <= spoiler["locations"].keys()]
        self.assertTrue(prize_lines)
        self.assertEqual(spoiler["settings"]["Hints from characters"], "Vanilla")
        self.assertEqual(spoiler["hints from characters"], {})
        self.assertEqual([(entry["file"], entry["label"]) for entry in plan["message_texts"]], prize_lines)
        self.assertEqual(plan["message_texts"], given_plan["message_texts"][:len(prize_lines)])
        self.assertEqual(given_plan["event_texts"], plan["event_texts"] + HINT_TEXTS)
        self.assertEqual([entry for entry in given_plan["event_nexts"] if entry not in HINT_NEXTS], plan["event_nexts"])
        self.assertEqual([entry for entry in given_plan["event_nexts"] if entry in HINT_NEXTS], HINT_NEXTS)
        told = ("stone_texts", "message_texts", "event_texts", "event_nexts")
        self.assertEqual({key: value for key, value in plan.items() if key not in told},
                         {key: value for key, value in given_plan.items() if key not in told})
        self.assertEqual((spoiler["locations"], spoiler["playthrough"]), (given["locations"], given["playthrough"]))
        self.assertIn("They say that the Kokiri Sword can be found at Kokiri Forest.", spoiler["hints"].values())
        self.assertNotIn("They say that the Kokiri Sword can be found at Kokiri Forest.", given["hints"].values())

    def test_a_place_whose_kept_shelf_the_route_needs_is_not_foolish(self):
        # With the Kokiri Sword shuffled, seed 59's route buys the Deku Shield on the Kokiri Shop's kept shelf in its
        # first sphere, and takes nothing else in Kokiri Forest.
        spoiler, _ = self.assert_hints_are_true("59", SEVEN_PER_SHOP | SWORD_SHUFFLED
                                                | {"Kokiri Forest": "Closed Deku"})
        self.assertEqual(list(spoiler["playthrough"].values())[0].get("KF Shop Item 2"), "Buy Deku Shield")
        self.assertEqual([step for step in playthrough_steps(spoiler) if step.startswith("KF ")], ["KF Shop Item 2"])

    def test_hints_name_shop_goods_truly(self):
        # Seed 4 hints at a shuffled shop slot by its sentence.
        self.assert_hints_are_true("4", SHOPS_SHUFFLED)

    def test_hints_are_true_with_ganon_in_reach_and_the_goods_among_the_shops(self):
        spoiler, _ = self.assert_hints_are_true("1", GANON_IN_REACH_AT_THE_START
                                                | {"Shop goods": "Goods shuffled among the shops"})
        self.assertEqual(self.route_out_of_reach(spoiler), [])

    def test_hints_name_the_goods_only_five_per_shop_shuffle(self):
        # Seed HINT_SEED_AT_FIVE hints at an item 3 by its slot's sentence.
        seed, settings = HINT_SEED_AT_FIVE, CHESTS_ALONE | {"Shop goods": "Five per shop shuffled"}
        self.assert_hints_are_true(seed, settings)
        spoiler, plan = self.generate(seed, settings)
        held = placed_remake_items(spoiler, plan)
        sentences = {plain(filled(CHEST_SENTENCES[row["location"]], [ITEM_NAMES[held[row["location"]]]]))
                     for row in SHOP_SLOTS if row["number"] == "3"}
        self.assertTrue(sentences & set(spoiler["hints"].values()))

    def test_hints_name_the_goods_only_six_and_seven_per_shop_shuffle(self):
        # A stone of seed HINT_SEED_AT_SEVEN names an item on a shelf that only six or seven per shop shuffle.
        self.assert_hints_are_true(HINT_SEED_AT_SEVEN, CHESTS_ALONE | SEVEN_PER_SHOP)
        spoiler, plan = self.generate(HINT_SEED_AT_SEVEN, CHESTS_ALONE | SEVEN_PER_SHOP)
        held = placed_remake_items(spoiler, plan)
        new = {row["location"] for row in shuffled_shop_slots(7)} - {row["location"] for row in shuffled_shop_slots(5)}
        sentences = {plain(filled(CHEST_SENTENCES[location], [ITEM_NAMES[held[location]]])) for location in new}
        self.assertTrue(sentences & set(spoiler["hints"].values()))
        self.assert_stone_texts_fit_their_boxes(plan)

    def test_the_chest_game_owner_names_the_prize(self):
        row = next(row for row in PRIZE_LINES if row["places"] == CHEST_GAME_PRIZE)
        named = set()
        for seed in map(str, range(700, 710)):
            spoiler, plan = self.generate(seed)
            item = placed_remake_items(spoiler, plan)[CHEST_GAME_PRIZE]
            [entry] = [entry for entry in plan["message_texts"] if (entry["file"], entry["label"])
                       == (row["file"], row["label"])]
            self.assertEqual(plain(entry["text"]), plain(filled(row["sentence"], [ITEM_NAMES[item]])), seed)
            named.add(item)
        self.assertGreater(len(named), 2, named)
        # Without the Lens the prize stays the game's own, a Piece of Heart, which the game's own line names.
        spoiler, plan = self.generate("710", LENS_NEVER_NEEDED)
        self.assertNotIn(CHEST_GAME_PRIZE, placed_remake_items(spoiler, plan))
        self.assertNotIn((row["file"], row["label"]),
                         [(entry["file"], entry["label"]) for entry in plan["message_texts"]])

    def test_every_message_fits_its_box(self):
        sites = {(row["file"], row["label"]): row for row in PRIZE_LINES + CHARACTER_HINTS}
        seen = set()
        for seed, settings in ([(str(seed), None) for seed in range(720, 730)]
                               + [("730", SHOPS_SHUFFLED), ("731", GIFTS_SHUFFLED | SWORD_SHUFFLED)]
                               + [(str(seed), EVERY_HINTED_PLACE) for seed in range(732, 752)]
                               + [(str(seed), EVERY_HINT) for seed in range(752, 762)] + [("762", ADULT_START)]
                               + [("763", EVERY_HINT | SCENES_PLAYED)]):
            _, plan = self.generate(seed, settings)
            self.assertTrue(plan["message_texts"])
            for entry in plan["message_texts"]:
                # The generator's own lines for a setting, such as Zelda's with the Door of Time at "Song only".
                if (entry["file"], entry["label"]) not in sites:
                    continue
                site = sites[(entry["file"], entry["label"])]
                seen.add((entry["file"], entry["label"]))
                for box in entry["text"].split("{page}"):
                    lines = box.split("\n")
                    self.assertLessEqual(len(lines), int(site["box_lines"]), entry)
                    for line in lines:
                        self.assertTrue(line.strip(), entry)
                        self.assertLessEqual(len(re.sub(r"\{[^}]*\}", "", line).encode()), int(site["line_length"]),
                                             entry)
        self.assertEqual(seen, sites.keys())

    def test_hints_name_the_place_a_skulltula_stands_in(self):
        # The Hyrule Field tree skulltula is the one SoH calls LLR GS Back Wall, and HC OGC GS stands in the scene the
        # game calls Ganondorf's Castle.
        settings = {"Gold Skulltulas": "In the overworld"}
        spoiler, _ = self.assert_hints_are_true("22", settings)
        self.assertEqual(playthrough_steps(spoiler).get("LLR GS Back Wall"), "Boomerang")
        self.assertIn("They say that Hyrule Field is on the way of the hero.", spoiler["hints"].values())
        spoiler, _ = self.assert_hints_are_true("23", settings)
        self.assertEqual(spoiler_item(spoiler["locations"]["HC OGC GS"]), "Blue Rupee")
        self.assertIn("They say that a Blue Rupee can be found at Ganondorf's Castle.", spoiler["hints"].values())

    def test_hints_name_gold_skulltulas_truly(self):
        self.assert_hints_are_true("23", CHESTS_ALONE | SKULLTULAS_SHUFFLED)
        spoiler, plan = self.generate("23", CHESTS_ALONE | SKULLTULAS_SHUFFLED)
        skulltulas = {row["location"] for row in SKULLTULAS}
        said = {plain(filled(CHEST_SENTENCES[location], [ITEM_NAMES[item]]))
                for location, item in placed_remake_items(spoiler, plan).items() if location in skulltulas}
        self.assertTrue(said & set(spoiler["hints"].values()))

    def test_hints_name_song_places_truly(self):
        # Seed 24 hints at three song places by their sentences.
        spoiler, plan = self.generate("24", SONGS_SHUFFLED)
        held = placed_remake_items(spoiler, plan)
        sentences = {plain(filled(CHEST_SENTENCES[row["location"]], [ITEM_NAMES[held[row["location"]]]]))
                     for row in SONG_PLACES}
        self.assertTrue(sentences & set(spoiler["hints"].values()))
        self.assert_hints_are_true("24", SONGS_SHUFFLED)

    def test_every_stone_has_a_hint_that_fits_its_boxes(self):
        for seed in (FIXED_SEED, *map(str, range(620, 640))):
            _, plan = self.generate(seed)
            self.assert_stone_texts_fit_their_boxes(plan)

    def assert_stone_texts_fit_their_boxes(self, plan):
        self.assertEqual([entry["label"] for entry in plan["stone_texts"]], list(STONES))
        for entry in plan["stone_texts"]:
            for box in entry["text"].split("{page}"):
                lines = box.split("\n")
                self.assertLessEqual(len(lines), BOX_LINES, entry)
                for line in lines:
                    self.assertTrue(line.strip(), entry)
                    self.assertLessEqual(len(re.sub(r"\{[^}]*\}", "", line)), LINE_LENGTH, entry)

    def test_hints_never_move_an_item(self):
        for seed in map(str, range(640, 650)):
            spoiler, plan = self.generate(seed)
            without_hints, plan_without_hints = self.generate(seed, NO_HINTS)
            self.assertEqual((spoiler["locations"], spoiler["playthrough"], plan["chests"]),
                             (without_hints["locations"], without_hints["playthrough"], plan_without_hints["chests"]))
            self.assertTrue(spoiler["hints"])
            self.assertEqual((without_hints["hints"], plan_without_hints["stone_texts"]), ({}, []))

    def test_a_seeds_checks_name_each_place_it_shuffles_once_under_its_area(self):
        areas = {row["name"] for row in read_tsv("places.tsv")}
        for seed, settings in (("1", {}), ("2", EVERY_PLACE_SHUFFLED)):
            out = pathlib.Path(self.tmp.name) / seed
            out.mkdir()
            result = subprocess.run([SEEDGEN, seed, out / "spoiler.json", out / "plan.json", json.dumps(settings),
                                     out / "checks.json"], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            spoiler, checks = (json.loads((out / name).read_text()) for name in ("spoiler.json", "checks.json"))
            # A slot a shop count leaves sells the game's goods again and again.
            shuffled = [name for name, placed in spoiler["locations"].items()
                        if not spoiler_item(placed).startswith("Buy ")]
            listed = [(area["name"], place["name"], place["taken"]) for area in checks["areas"]
                      for place in area["places"]]
            self.assertEqual(sorted(name for _, name, _ in listed), sorted(shuffled))
            self.assertLessEqual({area for area, _, _ in listed}, areas)
            self.assertTrue(all(taken for _, _, taken in listed))
        # Saria stands on the bridge in Kokiri Forest, and the hints name her place there.
        self.assertIn(("Kokiri Forest", "LW Gift From Saria"), [(area, name) for area, name, _ in listed])

    def test_fixed_seed_matches_fixture(self):
        spoiler, plan = self.run_seedgen(FIXED_SEED, CHESTS_ALONE)
        self.assertEqual(without_version(spoiler),
                         without_version((FIXTURES / f"spoiler-{FIXED_SEED}.json").read_bytes()))
        self.assertEqual(plan, (FIXTURES / f"plan-{FIXED_SEED}.json").read_bytes())


if __name__ == "__main__":
    SEEDGEN, reach.PROGRAM, VERSION = sys.argv[1:4]
    unittest.main(argv=[sys.argv[0], *sys.argv[4:]])
