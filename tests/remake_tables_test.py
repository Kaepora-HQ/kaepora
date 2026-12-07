"""The tables in remake/ checked against the game's own files.

Usage: python3 -I -B tests/remake_tables_test.py <game.nup> <kaepora-patch> [test name ...]
"""

import csv
import functools
import pathlib
import re
import struct
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import effect_colors_test  # noqa: E402
import material_colors_test  # noqa: E402
import patch_test  # noqa: E402
import quests  # noqa: E402
import shop_goods  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parent.parent
GAME = None
PATCH = None
ARRIVE = "Event/EventFlow/Dm_SY_BancChangeArrive.bfevfl.zs"
HIT_TARGET = "Event/EventFlow/MiniGame_HitTarget.bfevfl.zs"
ZELDA_WRITE = "AI/Npc_Hylia_Zelda_Adult_Patrol_RailEndPointSpecialAction.actionseq.root.ainb"
DAMPE = "Pack/Actor/Npc_Hylia_Dampe_002.pack.zs:AI/Npc_Hylia_Dampe_002.utility.root.ainb"
# Rows read from the game's files with readers other than tests/quests.py.
WRITES_OF_THE_NEXT_STEP = [
    ["EscapeFromCrumblingGanonCastle", "", f"Pack/Actor/{pack}.pack.zs:{ZELDA_WRITE}", "12",
     "OneShotChallengeProgressNextStep (blackboard TargetChallengeName)", "", "", ""]
    for pack in ("Npc_Hylia_Zelda_Adult", "Npc_Hylia_Zelda_Adult_Scalable")
]
READS_OF_THE_SAVED_STEP = [
    ["SageOfSpirit", "Step07", "IsEqual", ARRIVE, "Event96", "Step_SageOfSpirit"],
    ["SageOfSpirit", "Step07_pre00", "IsEqual", ARRIVE, "Event462", "Step_SageOfSpirit"],
    ["SageOfSpirit", "Step02", "IsEqual", ARRIVE, "Event100", "Step_SageOfSpirit"],
    ["MiniGame_HitTarget", "Playing", "IsEqual", HIT_TARGET, "Event19", "Step_MiniGame_HitTarget"],
    *[["EscapeFromCrumblingGanonCastle", step, "IsEqual",
       f"Logic/CrumblingGanonCastle_Prefab_{prefab}.logic.module.ainb", node, "Step_EscapeFromCrumblingGanonCastle"]
      for prefab, node, step in (("1be4", "1", "Step12"), ("5144", "1", "Step10"), ("7126", "1", "Step08"),
                                 ("8326", "1", "Step07"), ("c184", "0", "Step03"), ("e30c", "1", "Step02"))],
    ["MiniGame_DampeRace", "Playing", "IsEqual", DAMPE, "13", "Step_MiniGame_DampeRace > QueryMathEqualU32"],
    ["MiniGame_DampeRace", "PlayingSecond", "IsEqual", DAMPE, "88", "Step_MiniGame_DampeRace > QueryMathEqualU32"],
]
TESTED_BY_THE_SAVED_STEP = {
    (ARRIVE, "Event97"): ("Event96:0,1 Event462:0", ""),
    (ARRIVE, "Event104"): ("Event100:0", ""),
    (HIT_TARGET, "Event80"): ("Event19:0,1 Event507:0", " ".join((
        "MiniGame_HitTarget_RetryTalk", "Finish_Npc_Hylia_019_Shop_Child_StepStart", "MiniGame_HitTarget_ResultTalk",
        "Retry_Npc_Hylia_019_Shop_Child_StepStart", "MiniGame_HitTarget_GiveupTalk", "RewardTalk",
        "MiniGame_HitTarget_End", "MiniGame_HitTarget_GiveupTalk_TryOpenDoor", "Child_Reward", "Adult_Reward",
        "MiniGame_HitTarget_ZeroRemainBullet", "NeverPlayed", "MiniGame_HitTarget_End_noReset",
        "MiniGame_HitTarget_End_NoTalk", "MiniGame_HitTarget_GameOver", "MiniGame_HitTarget_DeadEnd"))),
}


@functools.cache
def quest_tables(game):
    return quests.tables(game)


def read_tsv(name):
    with open(ROOT / "remake" / name, newline="") as f:
        return list(csv.DictReader(f, delimiter="\t"))


# Codes of group 201 come before some nouns in the game's names. Hints leave them out. That they show nothing in
# English is not confirmed.
GRAMMAR = 201


# The save file index the game data list gives a value no save keeps.
UNSAVED = 0xFFFFFFFF


def read_record(record):
    """A table's record of a place taken: the saved value it names, the value's type, and whether a value of it reads
    taken."""
    name, _, reading = record.partition(" ")
    if reading.startswith(">= "):
        return name, "Int", lambda value: value >= int(reading.removeprefix(">= "))
    if reading.startswith("not in "):
        choices = [patch_test.murmur3(choice) for choice in reading.removeprefix("not in ").split(",")]
        return name, "Enum", lambda value: value not in choices
    assert not reading, record
    return name, "Bool", bool


def without_grammar_codes(text):
    shown, at = bytearray(), 0
    while at < len(text):
        if text[at] == 0x0E:
            group, _, size = struct.unpack_from("<HHH", text, at + 1)
            assert group == GRAMMAR, text
            at += 7 + size
        else:
            shown.append(text[at])
            at += 1
    return shown.decode()


SAVE_WRITERS = {"GameDataActor", "ChallengeSystemActor"}


def sub_flow_calls(flow, reached):
    return {index for index in reached if flow["events"][index][1][0] in (4, 5)}


def lesson_calls_writes_and_calls(flow, reached):
    lessons, kept = set(), set()
    for index in reached:
        event = flow["events"][index]
        kind, actor = event[1][0], struct.unpack_from("<H", event[1], 4)[0]
        if kind in (4, 5) and event[-2] == "Dm_SY_Ocarina" and event[-1].startswith("Learning"):
            lessons.add(index)
        elif (kind in (4, 5) and event[-2] not in ("", flow["flowchart"])
              or kind == 0 and flow["actors"][actor][0] in SAVE_WRITERS):
            kept.add(index)
    return lessons, kept


def played_in(flow, entries):
    """The entry points of a parsed flow that play when these do: they and those their ways call, in turn."""
    played = set(entries)
    while True:
        calls = sub_flow_calls(flow, patch_test.flow_reach(flow, roots=played))
        more = {flow["events"][index][-1] for index in calls if flow["events"][index][-2] in ("", flow["flowchart"])}
        if more <= played:
            return played
        played |= more


def parameters(flow, index):
    """An action's or a call's parameters, by name; an empty one for the other events."""
    event = flow["events"][index]
    keys, values = (event[2] if event[1][0] in (0, 1, 4, 5) else None) or ([None], [])
    return {key: value[1] for (_, key), value in zip(keys[1:], values)}


def event_settings(game):
    """Each event setting's flow, as a RomFS path, and the entry point it starts, empty for the flow's first."""
    rows = patch_test.byml(zstd_decompressed(game, "RSDB/EventSetting.Product.111.rstbl.byml.zs", None))
    flow = "Event/EventFlow/{}.bfevfl.zs".format
    return {row["__RowId"]: (flow(row["FlowchartFileName"].rsplit("/", 1)[1].removesuffix(".evfc")),
                             row.get("EntryPointName", ""))
            for row in rows if "FlowchartFileName" in row}


def arrivals(game):
    """The event settings the game starts as Link arrives after a scene change: those an entrance names for a first
    arrival (InitEventName) or a later one (NextEventName) and one it adds (AddEventName), the boot events a scene
    change names (BootEventName), and the one a Wallmaster starts to carry Link back to the dungeon's entrance
    (Wallmaster_BootEventName)."""
    named = set()
    for path in game.files:
        if path.startswith("Banc/") and path.endswith(".bcett.byml.zs"):
            data = zstd_decompressed(game, path, game.dictionary)
            if b"EventName" in data:
                named |= {actor["Dynamic"][key] for actor in patch_test.byml(data).get("Actors", [])
                          for key in ("InitEventName", "NextEventName", "AddEventName", "Wallmaster_BootEventName")
                          if key in actor.get("Dynamic", {})}
        elif path.startswith("Event/EventFlow/"):
            data = zstd_decompressed(game, path, game.zs_dictionary)
            if b"BootEventName" in data:
                flow = patch_test.event_flow(data)
                named |= {given["BootEventName"] for index in range(len(flow["events"]))
                          if isinstance((given := parameters(flow, index)).get("BootEventName"), str)}
    return named


def zstd_decompressed(game, path, dictionary):
    data = game.read(path)
    return patch_test.zstd.decompress(data, zstd_dict=dictionary) if dictionary else patch_test.zstd.decompress(data)


def scene_change_starts(game):
    """By flow, the entry points the game plays as Link arrives after a scene change: those the arrival events start,
    and those that these start in turn through an EventTransition."""
    settings = event_settings(game)
    flows, starts, seen, todo = {}, {}, set(), sorted(arrivals(game))
    while todo:
        setting = todo.pop()
        if setting in seen or setting not in settings:
            continue
        seen.add(setting)
        path, entry = settings[setting]
        if path not in flows:
            flows[path] = game.event_flow(game.read(path))
        flow = flows[path]
        entry = entry or flow["entry points"][0][1][1]
        starts.setdefault(path, set()).add(entry)
        for index in patch_test.flow_reach(flow, roots=[entry]):
            actor, action = struct.unpack_from("<HH", flow["events"][index][1], 4)
            if flow["events"][index][1][0] == 0 and flow["actors"][actor][5][action] == "EventTransition":
                todo.append(parameters(flow, index)["EventName"])
    return starts


MOVIE = patch_test.murmur3("Movie")


def skippable_movies(game, mod):
    """The movies a skip ends: those whose component list and the lists it builds on name no skip setting. The game's
    only skip setting is DisableSkip."""

    def sets_skip(work):
        path = patch_test.work_member(work)
        listed = patch_test.byml(mod.get(path) or game.read(path))
        return "SkipSetting" in listed["Components"] or "$parent" in listed and sets_skip(listed["$parent"])

    rows = patch_test.byml(zstd_decompressed(game, patch_test.EVENT_SETTING, None))
    return {row["__RowId"] for row in rows
            if row.get("EventFileType") == (patch_test.UINT, MOVIE) and not sets_skip(row["EventSettingComponentList"])}


INSTANT_ACTIONS = {"EventExecuteProgressChallengeStep", "EventReserveBancChange"}
ACTION, SWITCH, FORK, JOIN, SUB_FLOW_CALL, SUB_FLOW_SWITCH, RETURN = range(7)


def takes_time(action, given, skippable):
    if action == "EventTransition":
        return given["EventName"] not in skippable
    if action == "EventWait":
        return given["Frames"] != bytes(4)
    return not action.startswith("EventTrigger") and action not in INSTANT_ACTIONS


def instant_starts(game, starts, skippable):
    @functools.cache
    def flow_at(path):
        return game.event_flow(game.read(path))

    def first_event(path, entry):
        names, entries = flow_at(path)["entry points"]
        return struct.unpack_from("<H", entries[[name for _, name in names[1:]].index(entry)][0], 4)[0]

    def passes(path, index, until, passed):
        flow = flow_at(path)
        while index not in (0xFFFF, until):
            if (path, index) in passed:
                return False
            passed = passed | {(path, index)}
            event = flow["events"][index]
            kind, first, second = event[1][0], *struct.unpack_from("<HH", event[1], 2)
            if kind == ACTION:
                actor, call = struct.unpack_from("<HH", event[1], 4)
                if takes_time(flow["actors"][actor][5][call], parameters(flow, index), skippable):
                    return False
                index = first
            elif kind == SWITCH:
                return any(passes(path, struct.unpack_from("<IH", event[3], 8 * case)[1], until, passed)
                           for case in range(first))
            elif kind == FORK:
                if not all(passes(path, fork, second, passed) for fork in struct.unpack_from(f"<{first}H", event[2])):
                    return False
                index = second
            elif kind == JOIN:
                index = first
            elif kind == SUB_FLOW_CALL:
                called = path if event[-2] in ("", flow["flowchart"]) else f"Event/EventFlow/{event[-2]}.bfevfl.zs"
                if not passes(called, first_event(called, event[-1]), 0xFFFF, passed):
                    return False
                index = first
            else:
                assert kind == RETURN, f"{event[0]}: a sub-flow switch"
                break
        return True

    return [(path, entry) for path, entries in sorted(starts.items()) for entry in sorted(entries)
            if passes(path, first_event(path, entry), 0xFFFF, frozenset())]


CHILD_AND_ADULT = ("Player", "Player_Adult")
# Each effect entry's calls: the spin's sparkles, the light on the blade, the glow on it and the
# sparkle at its tip while charged, the child's and the adult's, without and with magic; the sword's trail as each
# sword plays it.
EFFECT_ROWS = [
    *[("SpinAttack.Level1Secondary", user, effect_set) for user in CHILD_AND_ADULT
      for effect_set in ("Ply_Attack_Rotation_00", "Ply_Attack_Rotation_Light_00", "Ply_ChargeLv2_Loop_00",
                         "Ply_ChargeLv2_Loop_01", *["Ply_ChargeLv2_Loop_02"][:user == "Player_Adult"],
                         "Ply_ChargeLv2_Omen_00")],
    *[("SpinAttack.Level2Secondary", user, effect_set) for user in CHILD_AND_ADULT
      for effect_set in ("Ply_Attack_Rotation_01", "Ply_Attack_Rotation_Light_01", "Ply_ChargeLv2_Start_00",
                         *(["Ply_ChargeLv3_Loop_00", "Ply_ChargeLv3_Loop_01"] if user == "Player" else
                           ["Ply_ChargeLv3_Loop_01", "Ply_ChargeLv3_Loop_02", "Ply_ChargeLv3_Loop_03"]),
                         "Ply_ChargeLv3_Omen_00")],
    ("Trails.KokiriSword", "Weapon_Sword_Kokiri", "Wpn_Sword_Slash_00"),
    ("Trails.MasterSword", "Weapon_Sword_Master", "Wpn_Sword_Slash_00"),
    *[("Trails.BiggoronSword", f"Weapon_Sword_{sword}", "Wpn_Sword_Slash_00")
      for sword in ("Biggoron", "Giant", "BrokenGiant")],
    ("Navi.IdleSecondary", "Npc_Navi", "Npc_Navi_Wait_00"),
    ("Navi.IdleSecondary", "Dm_Npc_Navi", "Npc_Navi_Wait_01"),
    *[("Navi.NPCPrimary", user, f"Npc_Navi_{effect_set}_Gimmick_00") for user in ("Npc_Navi", "Dm_Npc_Navi")
      for effect_set in ("LockOn", "Attention")],
    *[("Navi.EnemyPrimary", user, f"Npc_Navi_{effect_set}") for user in ("Npc_Navi", "Dm_Npc_Navi")
      for effect_set in ("LockOn_Enemy_00", "LockOn_Enemy_01", "LockOn_St_Enemy_00", "Attention_Enemy_00",
                         "Attention_Enemy_01")],
]


HIGHLIGHTS = ("68e131e72bcd91ad", "e647277d46e8c1d8", "0187464ec6541f6e")
RED_ICE_FRONT = ("e647277d46e8c1d8", "68e131e72bcd91ad", "0187464ec6541f6e", "961383b79667f911")
RED_ICE = [("Obj_RedIce_A_02", "Mt_Obj_RedIce_A_02", "Mt_Obj_RedIce_BackSide_A_02", RED_ICE_FRONT[:3]),
           ("Obj_RedIce_A_01", "Mt_Obj_RedIce_A_01", "Mt_Obj_RedIce_BackSide_A_01", RED_ICE_FRONT[:3]),
           ("Obj_RedIce_A_04", "Mt_Obj_RedIce_A_04", "Mt_Obj_RedIce_A_04_Backside", RED_ICE_FRONT[:3]),
           ("Obj_RedIce_A_06", "Mt_Obj_RedIce_A_06", "Mt_Obj_RedIce_A_06_Backside", RED_ICE_FRONT[:2]),
           ("Obj_RedIce_A_07", "Mt_RedIce_A_07", "Mt_RedIce_A_07_backside", RED_ICE_FRONT[:3])]
MATERIAL_ROWS = [
    *[("Swords.MasterHilt", f"Weapon_Sword_Master.{model}", "Mt_Weapon_Sword_Master", parameter)
      for model in ("Weapon_Sword_Master", "Land_HrlCity_MasterSword") for parameter in HIGHLIGHTS],
    *[("Remake.BraceletGem", "Item_Gauntlet_Goron.Item_Gauntlet_Goron", "Mt_Item_Gauntlet_Goron_Glass", parameter)
      for parameter in HIGHLIGHTS],
    *[("Equipment.BoomerangGem", "Item_Boomerang.Item_Boomerang", "Mt_Item_Boomerang_Gem", parameter)
      for parameter in HIGHLIGHTS],
    *[("World.RedIce", f"Obj_RedIce_A.{model}", front, parameter) for model, front, _, _ in RED_ICE
      for parameter in RED_ICE_FRONT],
    *[("World.RedIce", f"Obj_RedIce_A.{model}", back, parameter) for model, _, back, parameters in RED_ICE
      for parameter in parameters],
    *[("Navi.IdlePrimary", "Npc_Navi.Npc_Navi", material, "e647277d46e8c1d8")
      for material in ("Mt_Body", "Mt_Body_AlphaMask")],
]
TEXTURE_ROWS_WITH_VALUES = [("Swords.MasterHilt", "Mt_Weapon_Sheath_Master_Alb", "200-260", "0.1-1", "0-0.6")]

class RemakeTablesTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.game = patch_test.Game(GAME)
        cls.packs = {path: cls.game.text_pack(cls.game.read(path)) for path in patch_test.ENGLISH_PACKS}
        cls.pouch = {row["__RowId"]: row for row in patch_test.byml(patch_test.zstd.decompress(
            cls.game.read(patch_test.POUCH_ACTOR_INFO)))}

    def messages(self, file):
        return {path: patch_test.msbt(pack[file])[1] for path, pack in self.packs.items()}

    def test_every_paired_stone_has_a_message_of_its_own(self):
        labels = [row["label"] for row in read_tsv("stones.tsv")]
        self.assertEqual(len(labels), len(set(labels)))
        for path, messages in self.messages(patch_test.STONE_MESSAGES).items():
            self.assertLessEqual(set(labels), messages.keys(), path)

    def assert_names(self, table, key, file):
        for path, messages in self.messages(file).items():
            for row in read_tsv(table):
                self.assertEqual(without_grammar_codes(messages[row["label"]]), row["name"], (path, row[key]))

    def test_every_place_has_the_game_s_name(self):
        self.assert_names("places.tsv", "area", "LocationMsg/Location.msbt")

    def test_a_hint_names_a_place_by_the_end_of_its_name_or_as_a_sentence_of_the_game_does(self):
        for path, pack in self.packs.items():
            texts = [text for file, data in pack.items() if file.endswith(".msbt")
                     for text in patch_test.msbt(data)[1].values()]
            for row in read_tsv("places.tsv"):
                says = row["says"].removeprefix("the ")
                self.assertTrue(row["name"] == says or row["name"].endswith(" " + says)
                                or any(row["says"].encode() in text for text in texts), (path, row["area"]))

    def test_every_item_has_the_game_s_name(self):
        self.assert_names("item_names.tsv", "remake_item", "ActorMsg/PouchContent.msbt")

    def test_every_scene_casts_its_item_once_and_no_other_item(self):
        """A reward's or a gift's scene shows the item it gives as the actor its cast cell names, renamed for the item.
        So its flow casts that actor once and makes it by its name (EventMemberCreateMethod 1), and no other actor of
        its flow bears the name of an item a seed can place but the place's own, which the plan never renames to."""
        placeable = {row["remake_item"] for row in read_tsv("items.tsv")}
        for row in read_tsv("rewards.tsv") + read_tsv("gifts.tsv"):
            if row["cast"]:
                actors = self.game.event_flow(self.game.read(row["flow"]))["actors"]
                cast = [actor for actor in actors if actor[0] == row["cast"]]
                self.assertEqual(len(cast), 1, row["location"])
                (names, values), = [actor[3] for actor in cast]
                method = values[[name for _, name in names[1:]].index("EventMemberCreateMethod")]
                self.assertEqual(method, [2, (1).to_bytes(4, "little")], row["location"])
                self.assertLessEqual({actor[0] for actor in actors} & placeable, {row["cast"], row["item"]},
                                     row["location"])

    def test_every_shop_goods_row_is_the_game_s_goods_or_its_model_on_the_shelf(self):
        infos = shop_goods.actor_infos(self.game)
        for row in read_tsv("shop_goods.tsv"):
            measured = [row[key] for key in ("pose", "bottom", "top", "width", "reach")]
            if row["goods"]:
                self.assertIn(f"Pack/Actor/{row['goods']}.pack.zs", self.game.files, row["item"])
                self.assertEqual(measured, [""] * 5, row["item"])
            else:
                self.assertEqual(measured, shop_goods.row(self.game, infos, row["item"]), row["item"])

    def test_every_kept_good_is_the_game_s_goods_at_its_base_price(self):
        for row in read_tsv("kept_goods.tsv"):
            self.assertIn(f"Pack/Actor/{row['goods']}.pack.zs", self.game.files, row["item"])
            self.assertEqual(self.pouch[row["goods"]]["BuyingPrice"], (patch_test.INT, int(row["price"])), row["item"])

    def test_every_name_with_an_amount_is_what_the_game_gives(self):
        # A bag gives the most Link can carry, and anything else the count it bundles.
        def gives(item):
            return self.pouch[item].get("AfterExpansionMaxNum", self.pouch[item]["BundleActorNum"])[1]

        named = [(row["remake_item"], row["spoiler_name"] or row["soh_item"]) for row in read_tsv("items.tsv")]
        named += [(row["goods"], row["item"]) for row in read_tsv("kept_goods.tsv")]
        self.assertEqual({(item, name): gives(item) for item, name in named
                          if (amount := re.search(r"\((\d+)\)", name)) and gives(item) != int(amount[1])}, {})

    def test_the_quest_tables_are_the_game_s(self):
        for name, rows in quest_tables(self.game).items():
            with open(ROOT / "remake" / name, newline="") as f:
                self.assertEqual(list(csv.reader(f, delimiter="\t")), rows,
                                 f"{name}: python3 -I -B tests/quests.py <game.nup> remake writes it again")

    def test_with_skippable_scenes_skipped_every_event_a_scene_change_starts_takes_time_on_every_way(self):
        mod = patch_test.mod_files(PATCH, self.game, patch_test.plan([], cutscenes_skipped=True))
        skippable = skippable_movies(self.game, mod)
        self.assertEqual(instant_starts(self.game, scene_change_starts(self.game), skippable), [])

    def test_every_lesson_cut_skips_its_lesson_and_keeps_the_scene_s_writes_and_calls(self):
        rows = read_tsv("lesson_cuts.tsv")
        settings = event_settings(self.game)
        for place in read_tsv("songs.tsv"):
            path = place["lesson"]
            cuts = [row for row in rows if row["location"] == place["location"]]
            self.assertEqual({row["flow"] for row in cuts}, {path}, place["location"])
            game = self.game.event_flow(self.game.read(path))
            cut = patch_test.scene_cuts(self.game.event_flow(self.game.read(path)), cuts)
            first = game["entry points"][0][1][1]
            starts = {entry or first for flow, entry in settings.values() if flow == path}
            was = patch_test.flow_reach(game, roots=played_in(game, starts))
            now = patch_test.flow_reach(cut, roots=played_in(cut, starts))
            events = [event[0] for event in game["events"]]
            for row in cuts:
                self.assertTrue(not row["to"] or events.index(row["to"]) in was, row)
            lessons, kept = lesson_calls_writes_and_calls(game, was)
            self.assertTrue(lessons, place["location"])
            self.assertEqual(lesson_calls_writes_and_calls(cut, now), (set(), kept), place["location"])

    def test_every_tutorial_value_is_a_bool_a_new_game_starts_the_other_way(self):
        data = self.game.game_data_list(self.game.read(patch_test.GAME_DATA_LIST))["Data"]["Bool"]
        defaults = {entry["Hash"][1]: entry["DefaultValue"] for entry in data}
        for row in read_tsv("tutorials.tsv"):
            self.assertEqual(defaults.get(patch_test.murmur3(row["value"])),
                             (patch_test.BOOL, int(row["start"] != "true")), row["value"])

    def test_the_quest_tables_hold_the_writes_and_reads_not_named_through_an_expression(self):
        tables = quest_tables(self.game)
        writes, reads = tables["quest_writes.tsv"], tables["quest_reads.tsv"]
        tested = {(file, at): (tests, untested) for _, _, file, at, _, _, tests, untested in writes}
        self.assertEqual({
            "writes missing": [row for row in WRITES_OF_THE_NEXT_STEP if row not in writes],
            "reads missing": [row for row in READS_OF_THE_SAVED_STEP if row not in reads],
            "tests that differ": {site: tested[site] for site, cells in TESTED_BY_THE_SAVED_STEP.items()
                                  if tested[site] != cells},
        }, {"writes missing": [], "reads missing": [], "tests that differ": {}})

    def test_every_value_the_tracker_reads_is_in_the_game_data_list_with_its_type(self):
        data = self.game.game_data_list(self.game.read(patch_test.GAME_DATA_LIST))["Data"]
        read = [("0x578d41e1", "Enum", "Title"), ("0x578d41e1", "Enum", "None"),
                ("Sequence_CurrentBanc", "String64", None)]
        for row in read_tsv("tracker.tsv"):
            read += [(row["value"], row["type"], row["when"]), (row["count"], row["count_type"], None)]
        missing = []
        for name, kind, choice in read:
            named = int(name, 16) if name.startswith("0x") else patch_test.murmur3(name)
            entry = next((e for e in data.get(kind, []) if e["Hash"][1] == named), None)
            if name and (entry is None or kind == "Enum" and choice not in entry["RawValues"]):
                missing.append((name, kind, choice))
        self.assertEqual(missing, [])

    def test_every_record_a_table_names_is_a_saved_value_of_its_type_that_a_new_game_starts_untaken(self):
        data = self.game.game_data_list(self.game.read(patch_test.GAME_DATA_LIST))["Data"]
        wrong = []
        for table in ("chests.tsv", "loose_items.tsv", "gifts.tsv"):
            for row in read_tsv(table):
                if not row["record"]:
                    continue
                name, kind, taken = read_record(row["record"])
                entry = next((e for e in data[kind] if e["Hash"][1] == patch_test.murmur3(name)), None)
                choices = row["record"].partition(" not in ")[2].split(",") if kind == "Enum" else []
                if (entry is None or entry["SaveFileIndex"][1] == UNSAVED or taken(entry["DefaultValue"][1])
                        or not set(choices) <= set(entry.get("RawValues", []))):
                    wrong.append((table, row["location"], row["record"]))
        self.assertEqual(wrong, [])

    def test_every_scene_an_area_names_is_a_scene_of_the_game(self):
        banc = zstd_decompressed(self.game, "RSDB/GameBancInfo.Product.111.rstbl.byml.zs", None)
        scenes = {row["__RowId"] for row in patch_test.byml(banc)}
        named = [scene for row in read_tsv("places.tsv") for scene in row["scenes"].split(",") if scene]
        self.assertTrue(named)
        self.assertLessEqual(set(named), scenes)

    def test_every_effect_color_row_is_a_call_its_user_plays(self):
        rows = [(row["entry"], row["user"], row["effect_set"]) for row in read_tsv("effect_colors.tsv")]
        self.assertEqual(rows, EFFECT_ROWS)
        link = effect_colors_test.EffectLink(effect_colors_test.game_link(self.game))
        missing = []
        for entry, user, effect_set in rows:
            hash_ = effect_colors_test.user_hash(user)
            played = {p.get("RuntimeAssetName") for _, p in link.calls(hash_) if p} if hash_ in link.users else set()
            if effect_set not in played:
                missing.append((entry, user, effect_set))
        self.assertEqual(missing, [])

    def test_every_material_color_row_is_a_value_of_its_model_as_the_game_holds_it(self):
        rows = read_tsv("material_colors.tsv")
        self.assertEqual([(row["entry"], row["model"], row["material"], row["parameter"]) for row in rows],
                         MATERIAL_ROWS)
        actors = {row["__RowId"]: row for row in patch_test.byml(patch_test.zstd.decompress(
            self.game.read(patch_test.ACTOR_INFO)))}
        wrong = []
        for row in rows:
            model = material_colors_test.model(self.game, self.game.read(material_colors_test.model_path(row["model"])))
            held = material_colors_test.four_float_values(model).get(row["material"], {}).get(int(row["parameter"], 16))
            table = [float(row[channel]) for channel in ("red", "green", "blue")]
            if not held or any(abs(ours - theirs) > 0.00005 for _, value in held
                               for ours, theirs in zip(table, value)):
                wrong.append((row["model"], row["material"], row["parameter"], held))
            for actor in filter(None, row["drawn_by"].split(" ")):
                if f"{actors[actor]['ModelProjectName']}.{actors[actor]['FmdbName']}" != row["model"]:
                    wrong.append((actor, row["model"]))
        self.assertEqual(wrong, [])

    def test_every_texture_of_an_entry_with_values_is_a_texture_of_the_game(self):
        valued = {row["entry"] for row in read_tsv("material_colors.tsv")}
        entry, rows = "", []
        for row in read_tsv("colors.tsv"):
            entry = row["entry"] or entry
            if entry in valued and row["texture"]:
                rows.append((entry, row["texture"], row["hue"], row["saturation"], row["value"]))
        self.assertEqual(rows, TEXTURE_ROWS_WITH_VALUES)
        for _, texture, *_ in rows:
            bntx = patch_test.zstd.decompress(self.game.read(f"Tex/{texture}.bntx.zs"))
            self.assertIn(texture.encode(), bntx)

if __name__ == "__main__":
    GAME, PATCH = sys.argv[1:3]
    unittest.main(argv=[sys.argv[0], *sys.argv[3:]])
