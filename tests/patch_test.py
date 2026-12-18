"""End-to-end tests of kaepora-patch on the game's own placement files, event flows, actor packs and game data list.

Usage: python3 -I tests/patch_test.py tested-mod <kaepora-patch> <game.nup> <tested mod's placement file>
       python3 -I tests/patch_test.py tested-start-mod <kaepora-patch> <game.nup> <tested mod's game data list>
       python3 -I tests/patch_test.py tested-hammer-room-mod <kaepora-patch> <game.nup> <tested mod's placement file>
       python3 -I tests/patch_test.py tested-substitute-mod|tested-added-item-mod|tested-gift-mod \
           |tested-first-gifts-mod|tested-stone-text-mod|tested-message-text-mod <kaepora-patch> <game.nup> \
           <tested mod's romfs folder>
       python3 -I tests/patch_test.py tested-event-text-mods <kaepora-patch> <game.nup> <a plan kaepora-seedgen wrote> \
           <tested mod's romfs folder>...
       python3 -I tests/patch_test.py tested-program-mod|tested-bomb-mod|tested-cutscenes-mod <kaepora-patch> \
           <game.nup> <tested mod's folder>
       python3 -I tests/patch_test.py tested-new-actor-mod|tested-skulltula-mod|tested-pickup-mod| \
           tested-song-mod|tested-colossus-mod <kaepora-patch> <game.nup> <tested mod's romfs folder>
       python3 -I tests/patch_test.py tested-shop-goods-mod <kaepora-patch> <game.nup> <tested mod's folder>
       python3 -I tests/patch_test.py tested-kept-goods-mods <kaepora-patch> <game.nup> <tested mod's folder>...
       python3 -I tests/patch_test.py dive-depth|gift-table <kaepora-patch> <game.nup>
       python3 -I tests/patch_test.py tested-pedestal-mod|tested-sheik-mod <kaepora-patch> <game.nup> \
           <a plan kaepora-seedgen wrote> <tested mod's folder>
       python3 -I tests/patch_test.py seed-plan <kaepora-patch> <game.nup> <a plan kaepora-seedgen wrote>
       python3 -I tests/patch_test.py vine-hatch <kaepora-patch> <game.nup> <kaepora-seedgen>
       python3 -I tests/patch_test.py fountain-claims|fountain-hand-overs|biggoron-place|talon-goes-home-with-epona| \
           maps-and-compasses-anywhere| \
           boss-keys-anywhere|small-keys-anywhere|any-key-fits-any-lock| \
           mido-hint-every-talk|gatekeepers-hint-on-every-refusal|saria-hint-every-talk| \
           diary-hint-after-its-last-page|skulltula-father-hint-every-talk|malon-hint-every-talk|darunias-dance| \
           size-table-growth|darunias-son|dampes-race|time-runs-from-the-start|the-quest-log-is-open-from-the-start| \
           ocarinas-held-up| \
           started-songs|lost-dog-from-the-start \
           <kaepora-patch> <game.nup> <kaepora-seedgen>
       python3 -I tests/patch_test.py larger-plan|bad-input|size-table|size-table-unchanged|together|gift| \
           other-version|start-values|shop|shop-table|new-actors|skulltulas|skulltula-table|loose-items| \
           loose-item-table|copies-play-every-get|loose-item-heights|loose-spot-keys|claims|redefined-expressions| \
           goods-and-copies| \
           weapons-bring-containers|bombs-bring-no-bag|weapon-copies|event-numbers|song-table|song-notes|song-copies| \
           gift-songs|presence|lichii-built-ins|small-keys-fit-any-lock| \
           opening-skipped|cutscenes-skipped|sword-scene-left-out|sword-scene-kept|both-stones-before-zelda| \
           river-arrival-writes-no-step|market-arrival-writes-no-step|fairies-and-summit-owl-without-dins-fire| \
           a-child-comes-back-with-the-sword-he-left-with|a-child-buys-a-tunic|kakariko-arrival-movie-plays| \
           a-potion-shop-sells-a-first-blue-fire|a-shuffled-slot-sells-once|the-kokiri-shop-gives-no-shield| \
           a-scrub-never-hides-seeds-or-arrows|kakariko-gate|a-child-sees-his-own-trade-item|schedule-entry| \
           module-texts|module-copies|event-expressions <kaepora-patch> <game.nup>
       python3 -I tests/patch_test.py gift-size-table|stone-texts|message-texts <kaepora-patch> <game.nup>

The game's data is read from the container at test time. These readers are written apart from the patcher's, so a
reader bug in either shows as a difference. Expected message texts are built from the control codes' bytes, apart
from the patcher's tags.
"""

import csv
import functools
import itertools
import json
import math
import pathlib
import re
import struct
import subprocess
import sys
import tempfile
import zlib
from compression import zstd

DEKU_STATIC = "Banc/InsideTheDekuTree/InsideTheDekuTree_Static.bcett.byml.zs"
DODONGO_DYNAMIC = "Banc/DodongoCavern/DodongoCavern_Dynamic.bcett.byml.zs"
FOREST_DYNAMIC = "Banc/ForestTemple/ForestTemple_Dynamic.bcett.byml.zs"
TRAINING_GROUND_DYNAMIC = "Banc/GerudoTrainingGround/GerudoTrainingGround_Dynamic.bcett.byml.zs"
TRAINING_GROUND_STATIC = "Banc/GerudoTrainingGround/GerudoTrainingGround_Static.bcett.byml.zs"
WATER_STATIC = "Banc/WaterTemple/WaterTemple_Static.bcett.byml.zs"
SIZE_TABLE = "System/Resource/ResourceSizeTable.Product.111.Nin_Ounce_NVN2.rsizetable.zs"
MIDO_SCHEDULE = "Component/AIScheduleParam/Npc_Kokiri_Mido_Child.game__component__AIScheduleParam.bgyml"
EXIT_KOKIRI_SCHEDULE = "Component/AIScheduleParam/Npc_Kokiri_007_Child.game__component__AIScheduleParam.bgyml"
BOMB_LIFT_PACKS = [f"Pack/Actor/{actor}.pack.zs" for actor in (
    "Item_Bomb", "Npc_Hylia_ImperialSoldier_Bomb", "Obj_BombFlower_A_01", "Obj_BombFlower_A_04",
    "Obj_BombFlower_Fruit_For_Break_Obj_DeathMtTrail_BrokenRock_A_01")]
PEDESTAL_MODULE = "Logic/Market_Adult_Prefab_89da.logic.module.ainb"
# The Door of Time, in both ages' Temple of Time. Its node 8 opens it once the Door of Time's quest is at Step06.
DOOR_MODULE = "Logic/Market_Common_f252.logic.module.ainb"
DOOR_OF_TIME_QUEST = "Work/Challenge/DoorOfTime.game__challenge__Challenge.gyml"
ALL_SAGE_QUEST = "Work/Challenge/AllSage.game__challenge__Challenge.gyml"
TEMPLE_STATIC = "Banc/Market/Market_Adult_Static.bcett.byml.zs"
GAME_DATA_LIST = "GameData/GameDataList.Product.110.byml.zs"
SLINGSHOT_CHEST = 821372075822700622
KOKIRI_SWORD_CHEST = 16757992849254467386
LONGSHOT_CHEST = 18059711820131847165
# Dodongo's Cavern chests that give their Drop__DropActor_Substitute to a Link who owns their Drop__CheckActor.
BRIDGE_CHEST = 7524527082521156886
PLATFORM_CHEST = 11582649900854566065
# Chests whose actor has no Dynamic.Drop__DropActor, in the Forest Temple and the Training Ground lobby.
FOREST_CHEST_WITHOUT_DROP = 15117164073907033527
LOBBY_CHEST_WITHOUT_DROP = 11182647876438515984
# The Training Ground hammer room chest names no Drop__DropActor, only a Drop__DropActor_Substitute for a Link who
# owns its Drop__CheckActor.
HAMMER_ROOM_CHEST = 4961588221597286817
# Gifts as the flow, the event whose call gives the item, and the call's parameter that names it. The Market potion
# shop child's bottle fits the Boomerang's name in its flow's size table entry. The Great Fairy's Din's Fire flow is a
# multiple of 32 bytes, so a longer name outgrows its entry.
SHOP_CHILD_FLOW = "Event/EventFlow/Npc_Hylia_020_Shop_Child.bfevfl.zs"
BOTTLE_GIFT = (SHOP_CHILD_FLOW, "Event171", "ActorName")
DINS_FIRE_GIFT = ("Event/EventFlow/Dm_FairyFountain_Din.bfevfl.zs", "Event212", "ActorName")
# Its item's name, Item_NayruLove, ends on an 8-byte boundary with its length and zero byte.
NAYRUS_LOVE_GIFT = ("Event/EventFlow/Dm_FairyFountain_Nayru.bfevfl.zs", "Event163", "ActorName")
# Two gifts in one flow.
ANJU_FLOW = "Event/EventFlow/Npc_Hylia_049_Adult.bfevfl.zs"
COJIRO_GIFT = (ANJU_FLOW, "Event234", "ReveiveItem")
POCKET_EGG_GIFT = (ANJU_FLOW, "Event264", "ReveiveItem")
# Impa's lesson: its example tune, the notes Link plays, the line before the example, and the song she gives.
IMPA_LESSON_FLOW = "Event/EventFlow/Dm_MelodyGet_Zelda.bfevfl.zs"
IMPA_EXAMPLE = (IMPA_LESSON_FLOW, "Event27", "MelodyType")
IMPA_FOLLOW = (IMPA_LESSON_FLOW, "Event49", "MelodyType")
IMPA_LINE = (IMPA_LESSON_FLOW, "Event27", "MessageId")
IMPA_GIFT = (IMPA_LESSON_FLOW, "Event111", "ActorName")
# The melody types of Zelda's Lullaby, Epona's Song, the Song of Storms and the Minuet of Forest.
LULLABY, EPONAS_SONG, SONG_OF_STORMS, MINUET = 0, 1, 5, 6
# The windmill's lesson, and the windmill man's two questions whether it may start.
WINDMILL_LESSON_FLOW = "Event/EventFlow/Dm_MelodyGet_Storm.bfevfl.zs"
WINDMILL_MAN_FLOW = "Event/EventFlow/Npc_Hylia_009_Adult.bfevfl.zs"
FIELD_ADULT_DYNAMIC = "Banc/HyruleField/HyruleField_Adult_Dynamic.bcett.byml.zs"
# Hyrule Field's southwest Poe chest.
FIELD_POE_CHEST = 17023457248274633121
# The Colossus's way into the Wasteland and the Spirit Temple's front entrance, in the adult and the child files, and the
# saved expression that holds them back until the Spirit quest is past Step02.
COLOSSUS_ADULT_STATIC = "Banc/DesertColossus/DesertColossus_Adult_Static.bcett.byml.zs"
COLOSSUS_CHILD_STATIC = "Banc/DesertColossus/DesertColossus_Child_Static.bcett.byml.zs"
COLOSSUS_GATES = [(COLOSSUS_ADULT_STATIC, 12141577802165947392), (COLOSSUS_ADULT_STATIC, 13187812046230253833),
                  (COLOSSUS_CHILD_STATIC, 18409754566529742762), (COLOSSUS_CHILD_STATIC, 15448624735210695325)]
PAST_SPIRIT_STEP02 = "SageOfSpirit_IsAfter_Step02_Exp"
# Darunia's question whether his dance has played asks an expression, and the dance's own played flag is a Bool.
FIRE_QUEST_FLOW = "Event/EventFlow/Get_StoneOfFire.bfevfl.zs"
DANCE_QUESTION = (FIRE_QUEST_FLOW, "Event39", "GameDataName")
DARUNIA_DANCE = "HavePlayedEvent.Dm_Goron_0030"
# The Colossus's gossip stone area, which the game shows only while the stone stands.
COLOSSUS_STONE_AREA = 12757003145401657983
# King Zora's ice in the domain an adult sees once the Water quest is complete. Its presence there, on the quest
# complete and negated, never lets it stand; on his thaw's played flag it stands until he is thawed.
KING_ZORA_ICE = {"file": "Banc/ZoraDomain/ZoraDomain_Adult_Alternative_Static.bcett.byml.zs",
                 "hash": "3341274640047764997", "flag": "HavePlayedEvent.SageOfWater_KingZora_IsMelted_Ice",
                 "replaces": "SageOfWater_IsCompleted_Exp"}
# Darunia's son's own schedule, its entry for a son no bomb has hit, and his gift talk of the Fire quest.
DARUNIA_JR_SCHEDULE = "Component/AIScheduleParam/Npc_Goron_DaruniaJr_Adult.game__component__AIScheduleParam.bgyml"
DARUNIA_JR_GIFT = {"file": DARUNIA_JR_SCHEDULE, "replaces": "SageOfFire_Step01_DaruniaJr_BombHit",
                   "flag": "SageOfFire_Step02_DoorOpen", "talk": "1396283892_1460050088_2425371882_C1_T"}
PARTICIPANT_SCHEDULES = "Pack/AIScheduleParam.pack.zs"
# The same entry as a copy of his schedule at the Fire quest's StopDaruniaJr, which rolls him around the city until a
# bomb stops him, with that schedule's own talk.
DARUNIA_JR_ROLLING = DARUNIA_JR_GIFT | {
    "copy_of": "Component/AIScheduleParam/SageOfFire_StopDaruniaJr_Npc_Goron_DaruniaJr_Adult"
               ".game__component__AIScheduleParam.bgyml",
    "talk": "1396283892_2764576692_2425371882_D_T"}
# His entries for the Fire quest complete, each by the flag it holds on in the game, with the operation of a saved
# expression that reads that flag: 10 reads an expression and 0 a Bool.
DARUNIA_JR_AFTER_TEMPLE = {"SageOfFire_IsCompleted_Exp": 10, "SageOfFire_FromCrater": 0,
                           "SageOfFire_FromCrater_FarJr": 0, "SageOfFire_FromDeathMt": 0, "SageOfFire_FromDeathMt2": 0}
BASE_PACKAGE = 0
UPDATE_PACKAGE = 1
NSO_HEADER_SIZE = 0x100
# Lichii applies a mod's program patch first, then leaves out a built-in patch whose bytes the mod changed. These
# built-ins write a branch and a routine, as program address and length (src/core/file_sys/patch_manager.cpp,
# zortos293/Lichii nx2): the text speed patches at TEXT_SPEED_SITE and TEXT_SPEED_CAVE (at 02efb7493a), and "Epona jump
# (FPS Unlock)" at EPONA_JUMP_HOOK_OFFSET and EPONA_JUMP_CAVE_OFFSET (at 95f5519ea8).
LICHII_BUILT_INS = [(0xAFE1B4, 4), (0x3C46F00, 20), (0x2C3AE20, 4), (0x3C46FB4, 72)]
OTHER_VERSION = ("This game file is another version of the game. Kaepora works only with version 1.1.1, which Lichii "
                 "shows as 1.1.1 or 2.0.0.")
STONE_MESSAGES = "EventFlowMsg/GossipStone.msbt"
ENGLISH_PACKS = ["Mals/EUen.Product.110.sarc.zs", "Mals/USen.Product.110.sarc.zs"]
KOKIRI_STONE = "GOSSIP_KOKIRI_FOREST_01"
# The stone whose English rumor is the shortest, so a long text grows the English pack past its size table entry.
SHORT_RUMOR_STONE = "GOSSIP_SACRED_FOREST_MEADOW_03"
# A label no stone of the game has.
NO_STONE = "GOSSIP_NOWHERE"
STONE_FLOW = "Event/EventFlow/GossipStone.bfevfl.zs"
OPENING_FLOW = "Event/EventFlow/OpeningEvent.bfevfl.zs"
NAVI_WOKE_LINK = "HavePlayedEvent.Dm_Kokiri_0030"
SWORD_CHEST_FILES = ["Banc/KokiriForest/KokiriForest_Adult_Dynamic.bcett.byml.zs",
                     "Banc/KokiriForest/KokiriForest_Child_Dynamic.bcett.byml.zs"]
SWORD_FLOW = "Event/EventFlow/Get_StoneOfForest.bfevfl.zs"
DOOR_OF_TIME_FLOW = "Event/EventFlow/DoorOfTime.bfevfl.zs"
# Mido's talk opens with his face and his voice, and a wooden sign's text with no code at all.
MIDO_MESSAGES = "EventFlowMsg/Npc_Kokiri_Mido_Child.msbt"
MIDO_TALK = "Talk_03"
SIGN_MESSAGES = "EventFlowMsg/SignboardWood.msbt"
MASK_SHOP_SIGN = "HrlCity_001"
TEXT_PACK_OVERHEAD = 312
BOOL = 0xD0
INT = 0xD1
FLOAT = 0xD2
UINT = 0xD3
INT64 = 0xD4
UINT64 = 0xD5

# Names of saved values in the game data list.
FIRE_LOCK = "IsChainLockDoorOpen.4189300454150217955"
WATER_LOCK = "IsChainLockDoorOpen.2202807660383340401"
MIDO_CHEST = "IsTreasureBoxOpen.12786193094758345086"
WATER_KEYS = "DungeonInfo.WaterTemple.SmallKeyTotalNum"
IS_CHILD = "Sequence_IsChildhood"
FOREST_EXIT_SHUT = "KokiriForest_Npc_Kokiri_007_Child_Blocker_00"
TRIALS_LEFT = "InsideGanonCastle_Dungeon_Barrier_Count"
# The Spirit quest's step, an Enum of its step names, from NotReady to Step10 and Complete.
SPIRIT_STEP = "Step_SageOfSpirit"
# Biggoron's wait counts from this unsigned whole number, the game minute of the eye-drops scene.
SWORD_ORDERED_AT = "GetSwordBigGoron_ElapsedTime"

START_ITEMS = ["Weapon_Sword_Kokiri", "Weapon_Shield_Deku", "Weapon_Shield_Hylian", "Weapon_Shield_Mirror",
               "Armor_Adult_HeavyBoot", "Armor_Adult_HoverBoot", "Armor_Adult_Goron", "Armor_Adult_Zora", "Item_Hammer",
               "Item_Boomerang"]
START_STEPS = ["Weapon_Range_SlingShot", "Item_BulletBag_Medium", "Item_BulletBag_Large", "Weapon_Range_Bow",
               "Item_Quiver_Medium", "Item_Quiver_Large", "Item_BombBag_Small", "Item_BombBag_Medium",
               "Item_BombBag_Large", "Item_Hookshot", "Item_Longshot", "Armor_Child_Gauntlet_Goron",
               "Armor_Adult_Gauntlet_Silver", "Armor_Adult_Gauntlet_Gold", "Item_Scale_Silver", "Item_Scale_Gold",
               "Item_Wallet_Medium", "Item_Wallet_Large", "Item_DekuStick", "Item_StickBag_Medium",
               "Item_StickBag_Large", "Item_DekuNut", "Item_NutBag_Medium", "Item_NutBag_Large", "Item_Ocarina_Fairy"]
START_SONGS = ["Item_Melody_ZeldaLullaby", "Item_Melody_EponaSong", "Item_Melody_SariaSong", "Item_Melody_SunSong",
               "Item_Melody_TimeSong", "Item_Melody_StormSong", "Item_Melody_ForestMinuet", "Item_Melody_FireBolero",
               "Item_Melody_WaterSerenade", "Item_Melody_SpiritRequiem", "Item_Melody_ShadowNocturne",
               "Item_Melody_LightPrelude"]

GORON_SHOPKEEPERS = [("Npc_Goron_011_Shop_Child", "Npc_Goron_011_Shop_Child"),
                     ("Npc_Goron_011_Shop_Adult", "Npc_Goron_011_Shop_Child")]
KOKIRI_SHOPKEEPERS = [("Npc_Kokiri_001_Shop_Child_ShortStock", "Npc_Kokiri_001_Shop_Child_ShortStock"),
                      ("Npc_Kokiri_001_Shop_Child", "Npc_Kokiri_001_Shop_Child"),
                      ("Npc_Kokiri_001_Shop_Adult", "Npc_Kokiri_001_Shop_Child")]
GORON_ADULT_STATIC = "Banc/GoronCity/GoronCity_Adult_Static.bcett.byml.zs"
GORON_CHILD_STATIC = "Banc/GoronCity/GoronCity_Child_Static.bcett.byml.zs"
KOKIRI_ADULT_STATIC = "Banc/KokiriForest/KokiriForest_Adult_Static.bcett.byml.zs"
KOKIRI_CHILD_STATIC = "Banc/KokiriForest/KokiriForest_Child_Static.bcett.byml.zs"
GORON_TUNIC_SLOT = (GORON_SHOPKEEPERS, 3, [(GORON_ADULT_STATIC, 15075156905719609791),
                                           (GORON_CHILD_STATIC, 9081723785715040392)])
GORON_HEART_SLOT = (GORON_SHOPKEEPERS, 0, [(GORON_ADULT_STATIC, 17336515988275376869),
                                           (GORON_CHILD_STATIC, 3512162152062029293)])
STORMS_GROTTO_CHEST = 14818888396401495482
# All three Kokiri shopkeepers gate this slot on meeting the Deku Tree.
KOKIRI_STICKS_SLOT = (KOKIRI_SHOPKEEPERS, 5, [(KOKIRI_ADULT_STATIC, 4359156404841200094),
                                              (KOKIRI_CHILD_STATIC, 15329846556357339265),
                                              (KOKIRI_CHILD_STATIC, 1748192465494650957)])
# The game's size table entry for an actor pack, over its decompressed size rounded up to 32 bytes.
PACK_OVERHEAD = 312
ACTOR_INFO = "RSDB/ActorInfo.Product.111.rstbl.byml.zs"
GAME_ACTOR_INFO = "RSDB/GameActorInfo.Product.111.rstbl.byml.zs"
POUCH_ACTOR_INFO = "RSDB/PouchActorInfo.Product.111.rstbl.byml.zs"
# The pouch rows of the Fairy Bow and the Fairy Slingshot, under the item's name and under the actor name the game
# counts each by, and the small container a chest hands over with each.
WEAPON_CONTAINERS = {"Item_Range_Bow": "Item_Quiver_Small", "Weapon_Range_Bow": "Item_Quiver_Small",
                     "Item_Range_SlingShot": "Item_BulletBag_Small", "Weapon_Range_SlingShot": "Item_BulletBag_Small"}
# The pouch rows of the bigger quivers, bullet bags, bomb bags, stick bags and nut bags, and the small container of
# each kind.
BIGGER_CONTAINERS = {f"Item_{kind}_{size}": f"Item_{kind}_Small"
                     for kind in ("Quiver", "BulletBag", "BombBag", "StickBag", "NutBag") for size in ("Medium", "Large")}
POUCH_SYSTEM = "Pack/Actor/PouchSystemActor.pack.zs"
FIRST_FIND_BAG = "AI/OneShotSettingBagOnFirstGet.module.ainb"
# The game's ActorInfo entry leaves this much over the file's size rounded up to 32 bytes.
ACTOR_INFO_OVERHEAD = 3064
TOKEN = "Obj_Token_Gold"
DODONGO_STATIC = "Banc/DodongoCavern/DodongoCavern_Static.bcett.byml.zs"
# Dodongo's Cavern's two Lizalfos rooms: the saved value on which each room's module creates its pair, and the pair.
CAVERN_LIZALFOS = {"DodongoCavern_AppearLizalfos_1F": (11294355317777031047, 142426840690835842),
                   "DodongoCavern_AppearLizalfos_2F": (1539353330400110799, 2541558834648863509)}
GRAVEYARD_ADULT_STATIC = "Banc/Graveyard/Graveyard_Adult_Static.bcett.byml.zs"
GRAVEYARD_CHILD_STATIC = "Banc/Graveyard/Graveyard_Child_Static.bcett.byml.zs"
KAKARIKO_CHILD_STATIC = "Banc/KakarikoVillage/KakarikoVillage_Child_Static.bcett.byml.zs"
# The Dodongo's Cavern side room skulltula has no Dynamic values.
SIDE_ROOM_SKULLTULA = (1171854281537584829, [DODONGO_STATIC])
GRAVEYARD_SKULLTULA = (229475726653285413, [GRAVEYARD_ADULT_STATIC, GRAVEYARD_CHILD_STATIC])
TREE_SKULLTULA = (7677963516305772491, [KAKARIKO_CHILD_STATIC])
WATCHTOWER_SKULLTULA = (15118290503807073158, [KAKARIKO_CHILD_STATIC])
HYRULE_FIELD_ADULT_STATIC = "Banc/HyruleField/HyruleField_Adult_Static.bcett.byml.zs"
HYRULE_FIELD_CHILD_STATIC = "Banc/HyruleField/HyruleField_Child_Static.bcett.byml.zs"
KAKARIKO_STATICS = [f"Banc/KakarikoVillage/KakarikoVillage_{part}_Static.bcett.byml.zs"
                    for part in ("Adult_Alternative", "Adult", "Child")]
LON_LON_HEART_PIECE = (9814903750835309225, [HYRULE_FIELD_CHILD_STATIC])
LAKE_HEART_PIECE = (13469300937852836203, [HYRULE_FIELD_ADULT_STATIC])
IMPAS_HOUSE_HEART_PIECE = (17926402522258180222, KAKARIKO_STATICS)
# Ruto's Letter's spot at the bottom of Lake Hylia, which the game data list has no key for.
LETTER_SPOT = (474136620438465634, [HYRULE_FIELD_CHILD_STATIC])
GOHMA_HEART_CONTAINER = (17948245526767051747, [DEKU_STATIC])
RIVER_HEART_PIECE = (4189391771527808272, [f"Banc/ZoraRiver/ZoraRiver_{age}_Static.bcett.byml.zs"
                                           for age in ("Adult", "Child")])
FIRE_ARROWS_PICKUP = "Obj_Arrow_Fire"
# The scenes of two reward places: the Great Deku Tree's farewell after Queen Gohma, and Rauru's in the Chamber of
# Sages.
DEKU_FAREWELL = "Event/EventFlow/Dm_Kokiri_0130.bfevfl.zs"
RAURU_SCENE = "Event/EventFlow/Dm_SageRoom_0005.bfevfl.zs"
# Zelda's scene in the Temple of Time, which binds the Light Arrows to a locator and turns them in their hold-up pose.
ZELDAS_ARROWS = ("Event/EventFlow/Dm_TimeTemple_0130.bfevfl.zs", "Event15")
# The Lost Woods target's scene, whose two bags are cast under the sub-name LostWood.
LOST_WOODS_TARGET = "Event/EventFlow/Dm_LostWood_0040.bfevfl.zs"
# The flow of the get calls that hold an item up, shared by most gifts.
GET_IN_EVENT = "Event/EventFlow/Dm_SY_GetInEvent.bfevfl.zs"
PICKUP_TEMPLATE = "Obj_Shield_Hylian"
RUPEE_MODEL = "Model/Obj_Rupee.Obj_Rupee.bfres.zs"
RUPEE_COLOR = ("Mt_Body", 0x68E131E72BCD91AD)
# The most a half float moves a position of a model a fifth of a meter wide, in meters.
HALF_FLOAT = 1e-4



class Game:
    """The update package's RomFS, which holds every placement file, the game data list, the dictionary pack and the
    size table."""

    def __init__(self, nup):
        self.nup = nup
        with open(nup, "rb") as f:
            toc_offset, toc_size = struct.unpack_from("<QQ", f.read(0x18), 8)
            f.seek(toc_offset)
            toc = f.read(toc_size)
        self.toc_end = toc_offset + toc_size
        _, package_count, dir_count, file_count, pool = struct.unpack_from("<IIQQQ", toc)
        dirs = 0x30 + 0x40 * package_count
        files = dirs + 0x18 * dir_count
        children = files + 0x50 * file_count

        def name(record):
            offset, length = struct.unpack_from("<II", toc, record)
            return toc[pool + offset:pool + offset + length].decode()

        def walk(d, prefix, into):
            first, count = struct.unpack_from("<II", toc, dirs + 0x18 * d + 8)
            for child in struct.unpack_from(f"<{count}I", toc, children + 4 * first):
                if child < dir_count:
                    walk(child, prefix + name(dirs + 0x18 * child) + "/", into)
                else:
                    record = files + 0x50 * (child - dir_count)
                    into[prefix + name(record)] = struct.unpack_from("<QQ", toc, record + 8)

        packages = [0x30 + 0x40 * i for i in range(package_count)]
        self.files = {}
        update = next(p for p in packages if toc[p + 0x18] == UPDATE_PACKAGE)
        walk(struct.unpack_from("<I", toc, update + 0x10)[0], "", self.files)
        self.program_offsets = {}
        for package in packages:
            exefs = {}
            walk(struct.unpack_from("<I", toc, package + 0xC)[0], "", exefs)
            self.program_offsets[toc[package + 0x18]] = exefs["main"][1]
        dictionaries = sarc(zstd.decompress(self.read("Pack/ZsDic.pack.zs")))
        self.dictionary = zstd.ZstdDict(dictionaries["bcett.byml.zsdic"])
        self.zs_dictionary = zstd.ZstdDict(dictionaries["zs.zsdic"])
        self.pack_dictionary = zstd.ZstdDict(dictionaries["pack.zsdic"])

    def read(self, path):
        size, offset = self.files[path]
        with open(self.nup, "rb") as f:
            f.seek(offset)
            return f.read(size)

    def placement(self, data):
        return byml(zstd.decompress(data, zstd_dict=self.dictionary))

    def game_data_list(self, data):
        return byml(zstd.decompress(data, zstd_dict=self.zs_dictionary))

    def event_flow(self, data):
        return event_flow(zstd.decompress(data, zstd_dict=self.zs_dictionary))

    def text_pack(self, data):
        return sarc(zstd.decompress(data, zstd_dict=self.zs_dictionary))

    def pack(self, data):
        return sarc(zstd.decompress(data, zstd_dict=self.pack_dictionary))


def sarc(data):
    """The files of a SARC archive by name."""
    header_size = struct.unpack_from("<H", data, 4)[0]
    data_offset = struct.unpack_from("<I", data, 0xC)[0]
    count = struct.unpack_from("<H", data, header_size + 6)[0]
    nodes = header_size + 12
    names = nodes + 16 * count + 8
    files = {}
    for i in range(count):
        _, attributes, start, end = struct.unpack_from("<IIII", data, nodes + 16 * i)
        name = data[names + 4 * (attributes & 0xFFFFFF):].split(b"\0", 1)[0].decode()
        files[name] = data[data_offset + start:data_offset + end]
    return files


def msbt(data):
    """An MSBT message file's label section as stored, and each message's text by its label, in message order."""
    assert data[:8] == b"MsgStdBn" and len(data) == struct.unpack_from("<I", data, 0x12)[0], data[:8]
    sections, at = {}, 0x20
    while at < len(data):
        magic, size = struct.unpack_from("<4sI", data, at)
        sections[magic] = data[at + 16:at + 16 + size]
        at += 16 + (size + 15) // 16 * 16
    labels, texts = sections[b"LBL1"], sections[b"TXT2"]
    count = struct.unpack_from("<I", texts)[0]
    starts = list(struct.unpack_from(f"<{count}I", texts, 4)) + [len(texts)]
    names = {}
    for slot in range(struct.unpack_from("<I", labels)[0]):
        label_count, at = struct.unpack_from("<II", labels, 4 + 8 * slot)
        for _ in range(label_count):
            size = labels[at]
            names[struct.unpack_from("<I", labels, at + 1 + size)[0]] = labels[at + 1:at + 1 + size].decode()
            at += 5 + size
    assert all(texts[end - 1] == 0 for end in starts[1:])
    return labels, {names[i]: texts[starts[i]:starts[i + 1] - 1] for i in range(count)}


def control_code(group, kind, params=b""):
    return b"\x0e" + struct.pack("<HHH", group, kind, len(params)) + params


def color(index):
    return control_code(0, 3, struct.pack("<H", index))


SIZE_80 = control_code(0, 2, struct.pack("<H", 80))
PAGE = control_code(0, 4)
RUMOR_OPENING = color(1) + SIZE_80 + control_code(3, 0, bytes.fromhex("0f0000"))
RUMOR_PAGE = PAGE + SIZE_80 + color(1)
TESTED_STONE_TEXT = ("They say this rumor was written by {color:0}Kaepora{color:65535}.\n"
                     "If you can read this, the mod loaded.")
TESTED_STONE_MESSAGE = (RUMOR_OPENING + b"They say this rumor was written by " + color(0) + b"Kaepora" + color(65535)
                        + b".\nIf you can read this, the mod loaded.")
# The game's own rumors use it, and the game draws it.
LONG_DASH = "\u2014"
LONG_STONE_TEXT = ("They say that {color:0}Saria's Song{color:65535} is a friend's tune,\n"
                   "heard best in the Sacred Forest Meadow.{page}"
                   "They also say a stone speaks to anyone\nwho talks to it" + LONG_DASH + "with or without a mask.")
LONG_STONE_MESSAGE = (RUMOR_OPENING + b"They say that " + color(0) + b"Saria's Song" + color(65535)
                      + b" is a friend's tune,\nheard best in the Sacred Forest Meadow." + RUMOR_PAGE
                      + b"They also say a stone speaks to anyone\nwho talks to it" + LONG_DASH.encode()
                      + b"with or without a mask.")


def byml(data):
    """Parses BYML v7 in either byte order. Strings, arrays and dicts become Python values, a dict whose keys are hashes
    with the hashes as its keys; other values become (type, value)."""
    order = {b"YB": "little", b"BY": "big"}[data[:2]]
    assert int.from_bytes(data[2:4], order) == 7, data[:4]

    def u24(offset):
        return int.from_bytes(data[offset:offset + 3], order)

    def u32(offset):
        return int.from_bytes(data[offset:offset + 4], order)

    def table(offset):
        starts = [offset + u32(offset + 4 + 4 * i) for i in range(u24(offset + 1))]
        return [data[start:data.index(b"\0", start)].decode() for start in starts]

    keys, strings = table(u32(4)), table(u32(8))

    def value(kind, raw):
        if kind == 0xA0:
            return strings[raw]
        if kind in (BOOL, 0xD1, 0xD2, 0xD3):
            return (kind, raw)
        if kind in (INT64, UINT64):
            return (kind, int.from_bytes(data[raw:raw + 8], order))
        count = u24(raw + 1)
        if kind == 0xC0:
            values = raw + 4 + (count + 3) // 4 * 4
            return [value(data[raw + 4 + i], u32(values + 4 * i)) for i in range(count)]
        if kind == 0xC1:
            entries = [(u24(raw + 4 + 8 * i), data[raw + 7 + 8 * i], u32(raw + 8 + 8 * i)) for i in range(count)]
            return {keys[key]: value(entry_kind, v) for key, entry_kind, v in entries}
        if kind == 0x20:  # each key's 32-bit hash and value, then each value's type
            kinds = raw + 4 + 8 * count
            return {u32(raw + 4 + 8 * i): value(data[kinds + i], u32(raw + 8 + 8 * i)) for i in range(count)}
        raise ValueError(f"node type {kind:#x}")

    return value(data[u32(12)], u32(12))


def event_flow(data):
    """Parses a BFEVFL version 4 flowchart: the file's name, the flowchart's actors, events and entry points, and the
    string pool, with each pointer followed and each DIC with its tree. Asserts that the relocation table lists every
    pointer field that holds an offset and no field that was not read, that the header's offsets and sizes agree with
    the file, and that every byte not read is zero."""
    seen = bytearray(len(data))
    fields = set()

    def take(offset, size):
        assert offset + size <= len(data), offset
        seen[offset:offset + size] = b"\1" * size
        return data[offset:offset + size]

    def u16(offset):
        return int.from_bytes(take(offset, 2), "little")

    def u32(offset):
        return int.from_bytes(take(offset, 4), "little")

    def pointer(offset):
        fields.add(offset)
        return int.from_bytes(take(offset, 8), "little")

    def text(offset):
        size = u16(offset)
        assert take(offset + 2 + size, 1) == b"\0", offset
        return take(offset + 2, size).decode()

    def name(offset):
        return text(pointer(offset))

    def dic(offset):
        """The root and each name, with its bit and branches."""
        assert take(offset, 4) == b"DIC ", offset
        return [[take(node, 8), name(node + 8)] for node in range(offset + 8, offset + 24 + 16 * u32(offset + 4), 16)]

    def value(offset):
        kind, count, at = take(offset, 1)[0], u16(offset + 2), offset + 16
        assert pointer(offset + 8) == 0, offset
        if kind in (0, 5):  # an argument or a string, its text right after the pointer to it
            assert pointer(at) == at + 8, offset
            return [kind, text(at + 8)]
        if kind in (2, 3, 4, 9):  # int, bool, float, float array
            return [kind, take(at, 4 * count)]
        if kind == 12:  # an actor's name and sub-name
            return [kind, text(pointer(at)), text(pointer(at + 8))]
        raise ValueError(f"value type {kind} at {offset:#x}")

    def container(offset):
        if offset == 0:
            return None
        assert take(offset, 1) == b"\1", offset
        return [dic(pointer(offset + 8)), [value(pointer(offset + 16 + 8 * i)) for i in range(u16(offset + 2))]]

    def actor(offset):
        actions, queries = pointer(offset + 0x18), pointer(offset + 0x20)
        return [name(offset), name(offset + 8), name(offset + 16), container(pointer(offset + 0x28)),
                take(offset + 0x30, 8), [name(actions + 8 * i) for i in range(u16(offset + 0x30))],
                [name(queries + 8 * i) for i in range(u16(offset + 0x32))]]

    def event(offset):
        """The name, the type and its 16-bit fields, then what each type points to."""
        kind = take(offset + 8, 1)[0]
        out = [name(offset), take(offset + 8, 8)]
        if kind in (0, 1, 4, 5):  # action, switch, sub-flow, sub-flow switch: parameters
            out.append(container(pointer(offset + 0x10)))
        if kind in (1, 5):  # switch, sub-flow switch: each case's value and event
            cases = pointer(offset + 0x18)
            out.append(take(cases, 8 * u16(offset + 0xA)) if cases else None)
        if kind == 2:  # fork: the forked events
            out.append(take(pointer(offset + 0x10), 2 * u16(offset + 0xA)))
        if kind in (4, 5):  # sub-flow, sub-flow switch: the flowchart and entry point called
            at = offset + (0x18 if kind == 4 else 0x20)
            out += [name(at), name(at + 8)]
        return out

    def entry_point(offset):
        subflows, names, variables = pointer(offset), pointer(offset + 8), pointer(offset + 0x10)
        variable_count = u16(offset + 0x1A)
        return [take(offset + 0x18, 6), take(subflows, 2 * u16(offset + 0x18)),
                dic(names) if variable_count else None, take(variables, 16 * variable_count)]

    assert take(0, 0x10) == b"BFEVFL\0\0\x00\x04\0\0\xff\xfe\x03\0", data[:0x10]
    assert u16(0x20) == 1 and u16(0x22) == 0, "a flowchart and no timeline"
    chart = pointer(pointer(0x28))
    assert u16(0x16) == chart and take(chart, 4) == b"EVFL", chart
    actors, events, entry_points = pointer(chart + 0x28), pointer(chart + 0x30), pointer(chart + 0x40)
    flow = {
        "name": text(u32(0x10) - 2),
        "flowcharts": dic(pointer(0x30)),
        "timelines": [pointer(0x38), dic(pointer(0x40))],
        "flowchart": name(chart + 0x20),
        "counts": take(chart + 0x10, 10),  # actors, actions, queries, events, entry points
        "actors": [actor(actors + 0x38 * i) for i in range(u16(chart + 0x10))],
        "events": [event(events + 0x30 * i) for i in range(u16(chart + 0x16))],
        "entry points": [dic(pointer(chart + 0x38)), [entry_point(entry_points + 0x20 * i)
                                                      for i in range(u16(chart + 0x18))]],
        "strings": [],
    }
    pool = chart + u32(chart + 4)
    assert take(pool, 4) == b"STR ", pool
    end = pool + 0x14
    for _ in range(u32(pool + 0x10) + 1):
        size = u16(end)
        flow["strings"].append(text(end))
        end += (size + 4) & ~1

    relocation = u32(0x18)
    assert u32(0x1C) == len(data) and take(relocation, 4) == b"RELT" and u32(relocation + 4) == relocation
    assert u32(relocation + 8) == 1 and u32(relocation + 0x1C) == end, "one section, up to the string pool's end"
    assert relocation + 0x28 + 8 * u32(relocation + 0x24) == len(data)
    listed = set()
    for entry in range(relocation + 0x28, len(data), 8):
        base, mask = u32(entry), u32(entry + 4)
        listed |= {base + 8 * k for k in range(32) if mask >> k & 1}
    holding = {field for field in fields if int.from_bytes(data[field:field + 8], "little")}
    assert holding <= listed <= fields, sorted(listed ^ fields)[:5]
    assert not any(byte for byte, read in zip(data, seen) if not read), "a byte not read is not zero"
    return flow


def parameter(flow, event, param, kind):
    """The named event's parameter in a parsed flow, as [type, value], to read or to change."""
    _, _, (names, values), *_ = next(e for e in flow["events"] if e[0] == event)
    found = values[[name for _, name in names[1:]].index(param)]
    assert found[0] == kind, found
    return found


def string_parameter(flow, event, param):
    return parameter(flow, event, param, 5)


def set_number(flow, site, old, new):
    """Changes an integer parameter of a parsed flow from old to new."""
    number = parameter(flow, *site[1:], 2)
    assert number[1] == old.to_bytes(4, "little", signed=True), number
    number[1] = new.to_bytes(4, "little", signed=True)


def give(flow, gift, old, new):
    """Changes the item that the gift's call names in a parsed flow from old to new."""
    _, event, param = gift
    parameter = string_parameter(flow, event, param)
    assert parameter[1] == old, parameter
    parameter[1] = new


def murmur3(name):
    """MurmurHash3 x86_32 of the name, which keys a saved value in the game data list."""
    data = name.encode()
    mask = 0xFFFFFFFF

    def rotl(x, r):
        return (x << r | x >> (32 - r)) & mask

    def mix(k):
        return rotl(k * 0xCC9E2D51 & mask, 15) * 0x1B873593 & mask

    h = 0
    blocks = len(data) // 4 * 4
    for (k,) in struct.iter_unpack("<I", data[:blocks]):
        h = (rotl(h ^ mix(k), 13) * 5 + 0xE6546B64) & mask
    if blocks < len(data):
        h ^= mix(int.from_bytes(data[blocks:], "little"))
    h ^= len(data)
    h = (h ^ h >> 16) * 0x85EBCA6B & mask
    h = (h ^ h >> 13) * 0xC2B2AE35 & mask
    return h ^ h >> 16


def actor(placement, hash):
    return next(a for a in placement["Actors"] if a["Hash"] == (UINT64, hash))


def plan(chests, start_values=None, event_texts=(), stone_texts=(), message_texts=(), shops=(),
         castle_entries_removed=(), opening_skipped=False, cutscenes_skipped=False, skulltulas=(),
         loose_items=(), event_numbers=(), presences=(), start_items=(), claims=(), expressions=(), event_nexts=(),
         kept_goods=(), schedule_entries=(), module_texts=(), event_entries=(), cow_copies=(), gates=(),
         cast_names=(), start_hearts=3):
    return {"seed": "1", "chests": [{"hash": str(h), "files": files, "drop_actor": d} for h, files, d in chests],
            "presences": [{"file": path, "hash": str(h), "flag": flag} for path, h, flag in presences],
            "event_texts": [{"flow": flow, "event": event, "param": param, "text": text}
                            for flow, event, param, text in event_texts],
            "event_numbers": [{"flow": flow, "event": event, "param": param, "value": value}
                              for flow, event, param, value in event_numbers],
            "event_nexts": [{"flow": flow, "event": event, "next": next_event}
                            for flow, event, next_event in event_nexts],
            "module_texts": [{"file": file, "from": old, "to": new} for file, old, new in module_texts],
            "event_entries": [{"flow": flow, "entry": entry, "event": event} for flow, entry, event in event_entries],
            "cast_names": [{"flow": flow, "actor": actor, "name": name} for flow, actor, name in cast_names],
            "start_values": start_values or {},
            "stone_texts": [{"label": label, "text": text} for label, text in stone_texts],
            "message_texts": [{"file": file, "label": label, "text": text} for file, label, text in message_texts],
            "shops": [shop_slot(slot, item, price) for slot, item, price in shops] +
                     [kept_slot(slot, goods) for slot, goods in kept_goods],
            "castle_entries_removed": [{"file": file} for file in castle_entries_removed],
            "schedule_entries": list(schedule_entries),
            "opening_skipped": opening_skipped,
            "cutscenes_skipped": cutscenes_skipped,
            "skulltulas": [{"hash": str(h), "files": files, "item": item} for h, files, item in skulltulas],
            "loose_items": [{"hash": str(h), "files": files, "item": item} for h, files, item in loose_items],
            "start_items": list(start_items),
            "start_hearts": start_hearts,
            "claims": list(claims),
            "expressions": [{"name": name, "all_of": list(names)} for name, names in expressions],
            "cow_copies": [{"name": name, "placements": [{"file": path, "hash": str(h)} for path, h in placed]}
                           for name, placed in cow_copies],
            "gates": [{"flow": flow, "entry": entry, "claim": claim, "item": item, "age": age}
                      for flow, entry, claim, item, age in gates]}


def shop_slot(slot, item, price):
    shopkeepers, index, shelves = slot
    return {"shopkeepers": [{"actor": actor, "goods_list": goods_list} for actor, goods_list in shopkeepers],
            "slot": index, "shelves": [{"file": path, "hash": str(h)} for path, h in shelves], "item": item,
            "price": price}


def kept_slot(slot, goods):
    shopkeepers, index, shelves = slot
    return {"shopkeepers": [{"actor": actor, "goods_list": goods_list} for actor, goods_list in shopkeepers],
            "slot": index, "shelves": [{"file": path, "hash": str(h)} for path, h in shelves], "goods": goods}


def run(patch, game, plan, tmp):
    plan_path = tmp / "plan.json"
    plan_path.write_text(json.dumps(plan))
    return subprocess.run([patch, game.nup, plan_path, tmp / "mod"], capture_output=True, text=True)


def files(folder):
    return {p.relative_to(folder).as_posix(): p.read_bytes() for p in folder.rglob("*") if p.is_file()}


def mod_files(patch, game, plan, part="romfs"):
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        result = run(patch, game, plan, tmp)
        assert result.returncode == 0, result.stderr
        return files(tmp / "mod" / part)


@functools.cache
def every_mod(patch, game):
    """What every mod carries in its RomFS: the files of the empty plan's mod."""
    return mod_files(patch, game, plan([]))


def carried(patch, game, path):
    """A placement as every mod carries it, which a plan's own edits change further."""
    return game.placement(every_mod(patch, game).get(path) or game.read(path))


def patched(patch, game, plan, part="romfs"):
    """The files of the plan's mod in the part, but in the RomFS for those every mod carries as they are."""
    written = mod_files(patch, game, plan, part)
    if part != "romfs":
        return written
    return {path: data for path, data in written.items() if every_mod(patch, game).get(path) != data}


def assert_same_frame_header(ours, theirs):
    """The frame header descriptor and dictionary ID match: single segment, content size in the header, no
    checksum."""
    assert ours[4] == theirs[4], (ours[4], theirs[4])
    assert zstd.get_frame_info(ours).dictionary_id == zstd.get_frame_info(theirs).dictionary_id


def assert_same_file(game, path, ours, theirs):
    """Two zstd files give the game the same: the same frame header and the same content. Their bytes also depend on
    the level each was compressed at."""
    assert_same_frame_header(ours, theirs)
    assert decompressed(game, ours) == decompressed(game, theirs), path


def tested_mod(patch, game, mod_file):
    """The one-chest change the game accepted: the Deku Tree Slingshot chest gives the Hookshot."""
    tested = pathlib.Path(mod_file).read_bytes()
    mod = patched(patch, game, plan([(SLINGSHOT_CHEST, [DEKU_STATIC], "Item_Hookshot")]))
    assert sorted(mod) == [DEKU_STATIC], sorted(mod)
    assert_same_frame_header(mod[DEKU_STATIC], tested)
    # The tested mod wrote Item_Hookshot over Item_Range_SlingShot in the string table and padded it with zero bytes.
    # The game's own files never pad a string, so the bytes differ and the parsed content must match.
    assert game.placement(mod[DEKU_STATIC]) == game.placement(tested)


def tested_start_mod(patch, game, mod_file):
    """The start state the game accepted: two lock records and one Mido's House chest record start set."""
    tested = pathlib.Path(mod_file).read_bytes()
    mod = patched(patch, game, plan([], {FIRE_LOCK: True, WATER_LOCK: True, MIDO_CHEST: True}))
    assert sorted(mod) == [GAME_DATA_LIST], sorted(mod)
    ours, game_frame = mod[GAME_DATA_LIST], game.read(GAME_DATA_LIST)
    assert_same_frame_header(ours, game_frame)
    assert zstd.get_frame_info(ours).decompressed_size == zstd.get_frame_info(game_frame).decompressed_size
    assert zstd.decompress(ours, zstd_dict=game.zs_dictionary) == zstd.decompress(
        tested, zstd_dict=game.zs_dictionary)


def ordered(node):
    """A parsed BYML value with each dict as the list of its entries in file order, so the key order counts."""
    if isinstance(node, dict):
        return [(key, ordered(value)) for key, value in node.items()]
    if isinstance(node, list):
        return [ordered(item) for item in node]
    return node


def tested_substitute_mod(patch, game, romfs):
    """The chest that checks what Link owns, as the game accepted it: with the Boomerang in both its item and its
    substitute values, the Dodongo's Cavern bridge chest gave the Boomerang to Link with and without the Deku Shield."""
    tested = game.placement((pathlib.Path(romfs) / DODONGO_DYNAMIC).read_bytes())
    # The tested file also changed the platform chest in a way the patcher does not, so that actor is the game's.
    game_platform = actor(game.placement(game.read(DODONGO_DYNAMIC)), PLATFORM_CHEST)
    tested["Actors"] = [game_platform if a["Hash"] == (UINT64, PLATFORM_CHEST) else a for a in tested["Actors"]]
    mod = patched(patch, game, plan([(BRIDGE_CHEST, [DODONGO_DYNAMIC], "Item_Boomerang")]))
    assert DODONGO_DYNAMIC in mod, sorted(mod)
    assert ordered(game.placement(mod[DODONGO_DYNAMIC])) == ordered(tested)


def tested_gift_mod(patch, game, romfs):
    """The gift the game accepted: with the Boomerang in the call that gives the Market potion shop child's bottle, she
    gave the Boomerang."""
    tested = (pathlib.Path(romfs) / SHOP_CHILD_FLOW).read_bytes()
    mod = patched(patch, game, plan([], event_texts=[(*BOTTLE_GIFT, "Item_Boomerang")]))
    assert sorted(mod) == [SHOP_CHILD_FLOW], sorted(mod)
    assert_same_file(game, SHOP_CHILD_FLOW, mod[SHOP_CHILD_FLOW], tested)


def tested_song_mod(patch, game, romfs):
    """The songs the game taught. Impa's lesson asked for the Minuet of Forest's notes, Link learned the Minuet and
    not Zelda's Lullaby, and her send-off followed, also for a Link with no ocarina. The windmill taught Epona's Song
    to a Link who knew the Song of Storms, and a second ocarina there gave no second lesson. Whether the chest gives
    the Sun's Song is unseen."""
    romfs = pathlib.Path(romfs)
    texts = [(*IMPA_LINE, "EventFlowMsg/Dm_MelodyGet_Forest:Dm_MelodyGet_Forest_0009"),
             (*IMPA_GIFT, "Item_Melody_ForestMinuet"),
             (WINDMILL_LESSON_FLOW, "Event29", "ActorName", "Item_Melody_EponaSong"),
             (WINDMILL_MAN_FLOW, "Event17", "GameDataName", "HavePlayedEvent.Dm_MelodyGet_Storm"),
             (WINDMILL_MAN_FLOW, "Event69", "GameDataName", "HavePlayedEvent.Dm_MelodyGet_Storm")]
    numbers = [(*IMPA_EXAMPLE, MINUET), (*IMPA_FOLLOW, MINUET),
               (WINDMILL_LESSON_FLOW, "Event6", "MelodyType", EPONAS_SONG),
               (WINDMILL_LESSON_FLOW, "Event9", "MelodyType", EPONAS_SONG)]
    ours = patched(patch, game, plan([(FIELD_POE_CHEST, [FIELD_ADULT_DYNAMIC], "Item_Melody_SunSong")],
                                     event_texts=texts, event_numbers=numbers))
    # The tested mod shows no song as a note, so ours is compared without the Sun's Song's.
    noted = [note_path("Item_Melody_SunSong"), "Pack/Actor/Item_Melody_SunSong.pack.zs", ACTOR_INFO]
    for path in noted:
        ours.pop(path)
    tested = files(romfs)
    assert sorted(ours) == sorted(tested), (sorted(ours), sorted(tested))
    for path, theirs in tested.items():
        assert_same_frame_header(ours[path], theirs)
    _, entries, names = read_size_table(zstd.decompress(ours.pop(SIZE_TABLE)))
    _, expected, expected_names = raised_pouch_entry(patch, game, zstd.decompress(tested.pop(SIZE_TABLE)))
    keys = {size_key(path) for path in noted}
    assert ([entry for entry in entries if entry[0] not in keys], names) == \
        ([entry for entry in expected if entry[0] not in keys], expected_names)
    for path, theirs in tested.items():
        dictionary = game.dictionary if path.startswith("Banc/") else game.zs_dictionary
        assert zstd.decompress(ours[path], zstd_dict=dictionary) == zstd.decompress(theirs, zstd_dict=dictionary), path


# The castle grounds' placement, and the area at the top of the vine climb that hatches the Weird Egg's Chicken.
HYRULE_CASTLE_STATIC = "Banc/HyruleCastle/HyruleCastle_Static.bcett.byml.zs"
VINE_HATCH = {"file": HYRULE_CASTLE_STATIC, "hash": "4190489777303842820", "flag": "IsGet.Item_WeirdEgg"}


def colossus_gates(flag=PAST_SPIRIT_STEP02):
    return [(path, h, flag) for path, h in COLOSSUS_GATES]


def with_presence(placement, planned):
    """The placement with the planned presence on its actor. An added presence takes its place in the actor's key
    order, as the game's dicts do."""
    entry = actor(placement, int(planned["hash"]))
    if "replaces" in planned:
        assert entry["Presence"]["FlagName"] == planned["replaces"], planned
        entry["Presence"]["FlagName"] = planned["flag"]
        return
    assert "Presence" not in entry, planned
    entry["Presence"] = {"FlagName": planned["flag"], "IsCheckLazy": (BOOL, 0),
                         "IsNegation": (BOOL, int(planned.get("negated", False)))}
    entries = sorted(entry.items())
    entry.clear()
    entry.update(entries)


def vine_hatch(patch, game, seedgen):
    """With Malon's place shuffled, the area at the top of the vine climb, which hatches the Chicken while the castle
    quest is at Step03, stands only for a Link whose save says he got the Weird Egg: read apart from the patcher, the
    castle grounds' placement is the game's with that presence on the area. With every other group shuffled the mod
    leaves the file as the game has it."""
    others = ["Minigames", "Characters", "House of Skulltula", "Story gifts", "Biggoron Quest"]
    for gifts in (["Malon's Egg"], others):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = pathlib.Path(tmp)
            result = subprocess.run([seedgen, "9", tmp / "spoiler.json", tmp / "plan.json",
                                     json.dumps({"Gifts": gifts})], capture_output=True, text=True)
            assert result.returncode == 0, result.stderr
            seed = json.loads((tmp / "plan.json").read_text())
        mod = mod_files(patch, game, seed)
        expected = game.placement(game.read(HYRULE_CASTLE_STATIC))
        if gifts == ["Malon's Egg"]:
            with_presence(expected, VINE_HATCH)
        assert ordered(game.placement(mod.get(HYRULE_CASTLE_STATIC, game.read(HYRULE_CASTLE_STATIC)))) == ordered(
            expected), gifts


def presence(patch, game):
    """The Colossus's ways into the Wasteland and the Spirit Temple stand only past Step02, King Zora's ice after the
    Water Temple until his thaw, and Zelda's area in the Temple of Time until AllSage is complete: read apart from the
    patcher, each of the four files is as every mod carries it with a presence added on those gates, the ice's presence
    on the thaw's flag, and a negated presence on Zelda's area, and fits its size table entry."""
    planned = plan([], presences=colossus_gates())
    planned["presences"] += [KING_ZORA_ICE, ZELDAS_AREA]
    mod = patched(patch, game, planned)
    paths = [COLOSSUS_ADULT_STATIC, COLOSSUS_CHILD_STATIC, KING_ZORA_ICE["file"], ZELDAS_AREA["file"]]
    assert sorted(mod) == sorted(paths + [SIZE_TABLE]), sorted(mod)
    sizes = dict(read_size_table(zstd.decompress(mod[SIZE_TABLE]))[1])
    for path in paths:
        expected = carried(patch, game, path)
        for entry in planned["presences"]:
            if entry["file"] == path:
                with_presence(expected, entry)
        assert ordered(game.placement(mod[path])) == ordered(expected), path
        assert load_size(len(zstd.decompress(mod[path], zstd_dict=game.dictionary))) <= sizes[size_key(path)], path


def tested_colossus_mod(patch, game, romfs):
    """The Colossus's ways in, as the game ran them with a presence past Step02. An adult who had met the carpenters'
    boss and warped there with the Requiem could enter neither the Spirit Temple nor the Wasteland, the Spirit quest
    stayed at Step01, and the fortress then sent the first carpenter's thief. Arriving from the Wasteland at Step03, the
    arrival, Sheik's lesson and the temple played as in the unmodified game."""
    tested = files(pathlib.Path(romfs))
    ours = patched(patch, game, plan([], presences=colossus_gates()))
    assert sorted(ours) == sorted(tested), (sorted(ours), sorted(tested))
    for path in (COLOSSUS_ADULT_STATIC, COLOSSUS_CHILD_STATIC):
        assert_same_file(game, path, ours[path], tested[path])
    assert read_size_table(zstd.decompress(ours[SIZE_TABLE])) == \
        raised_pouch_entry(patch, game, zstd.decompress(tested[SIZE_TABLE]))


# The texts every plan carries that no played mod this test reads has.
UNPLAYED_TEXTS = {("Event/EventFlow/Get_StoneOfWater.bfevfl.zs", "Event293"),
                  ("Event/EventFlow/Npc_Hylia_Zelda_Child.bfevfl.zs", "Event42"),
                  ("Event/EventFlow/Dm_SY_Ocarina_SariaSong.bfevfl.zs", "Event172"),
                  ("Event/EventFlow/Dm_SY_BancChange_EscapeDungeon.bfevfl.zs", "Event208"),
                  (FIRE_QUEST_FLOW, "Event39"), (DOOR_OF_TIME_FLOW, "Event38"), (DOOR_OF_TIME_FLOW, "Event148"),
                  ("Event/EventFlow/MiniGame_DampeRace.bfevfl.zs", "Event295"),
                  ("Event/EventFlow/Npc_Hylia_Malon_Child.bfevfl.zs", "Event79"),
                  ("Event/EventFlow/SubEvent_GetEponaSong.bfevfl.zs", "Event37"),
                  ("Event/EventFlow/Npc_Kokiri_Mido_Child.bfevfl.zs", "Event37"),
                  ("Event/EventFlow/Npc_Kokiri_Mido_Child.bfevfl.zs", "Event119"),
                  (DOOR_OF_TIME_FLOW, "Event41"), (DOOR_OF_TIME_FLOW, "Event35")}


def tested_event_text_mods(patch, game, plan_file, *romfs):
    """Every event flow a plan edits, as the patcher writes it, is the flow of a mod the game accepted: after Gohma
    the warp left the castle quest at Step04 and Zelda's scene played; after Ruto's letter Kaepora Gaebora left the
    Water quest at Step07 and King Zora stood aside; after a lost bet race adult Malon left Epona's quest at
    ReadyForGetEponaSong and child Malon then taught her song. A flow with a text no played mod has is compared, read
    apart from the patcher, with the played mod's flow, or the flow every mod carries where no played mod has it, with
    the text set."""
    planned = json.loads(pathlib.Path(plan_file).read_text())
    texts = planned["event_texts"]
    unplayed = [t for t in texts if (t["flow"], t["event"]) in UNPLAYED_TEXTS]
    assert {(t["flow"], t["event"]) for t in unplayed} == UNPLAYED_TEXTS, unplayed
    tested = {path.relative_to(folder).as_posix(): path.read_bytes()
              for folder in map(pathlib.Path, romfs) for path in folder.rglob("*.bfevfl.zs")}
    mod = patched(patch, game, plan([], event_texts=[(t["flow"], t["event"], t["param"], t["text"]) for t in texts],
                                    expressions=[(e["name"], e["all_of"]) for e in planned["expressions"]]))
    # Zelda's flow grows past its size table entry, which gift-size-table covers. expressions covers the game data list
    # that holds the plan's expressions.
    mod.pop(SIZE_TABLE)
    mod.pop(GAME_DATA_LIST)
    # The list may name played mods for texts this plan does not carry.
    assert set(mod) - {t["flow"] for t in unplayed} <= set(tested), sorted(set(mod) - set(tested))
    every = every_mod(patch, game)
    for path, ours in mod.items():
        own = [t for t in unplayed if t["flow"] == path]
        if own:
            expected = game.event_flow(tested.get(path) or every.get(path) or game.read(path))
            for t in own:
                string_parameter(expected, t["event"], t["param"])[1] = t["text"]
            assert game.event_flow(ours) == expected, path
        else:
            assert_same_file(game, path, ours, tested[path])


def tested_first_gifts_mod(patch, game, romfs):
    """Gifts and gift items as the game showed them: one talk in the House of Skulltula handed over a Purple Rupee, 10
    arrows, a Hylian Shield, the Fairy Slingshot and a Large Magic Jar, and the Stone of Agony's guide did not open; the
    man on the roof gave the Kokiri Sword, the lab's dive the Megaton Hammer, and the Skull Kid three Deku Nuts; four
    Hyrule Field chests gave Lon Lon Milk to a Link with no bottle, the Echo Gem, the Giant's Wallet and the Silver
    Scale. The patcher writes every file of that mod, each the same to the game."""
    field = "Banc/HyruleField/HyruleField_{}_Dynamic.bcett.byml.zs"
    chests = [(17023457248274633121, [field.format("Adult")], "Item_Bottle_Milk"),
              (1163740567397714729, [field.format("Adult")], "Item_AgonyStone"),
              (9891111455604007674, [field.format("Adult")], "Item_Wallet_Large"),
              (17445672702269453589, [field.format("Adult"), field.format("Child")], "Item_Scale_Silver")]
    house = "Event/EventFlow/GatheringTokenGold.bfevfl.zs"
    texts = [(house, "Event398", "TakenRewardActor", "TBox_Rupee_Purple"),
             (house, "Event75", "TakenRewardActor", "TBox_ArrowBundle_Large"),
             (house, "Event371", "GameDataName", "KakarikoVillage_GatheringTokenGold_ActionGuide_AgonyStone_True"),
             (house, "Event194", "TakenRewardActor", "TBox_Shield_Hylian"),
             (house, "Event200", "TakenRewardActor", "Item_Range_SlingShot"),
             (house, "Event219", "TakenRewardActor", "Tbox_MagicJar_Large"),
             ("Event/EventFlow/Npc_Hylia_001_Adult.bfevfl.zs", "Event4", "ActorName", "Item_Sword_Kokiri"),
             ("Event/EventFlow/Npc_SkullKid_Child.bfevfl.zs", "Event71", "ActorName", "TBox_DekuNutBundle"),
             ("Event/EventFlow/Npc_Hylia_045_Child.bfevfl.zs", "Event113", "ReveiveItem", "Item_Hammer")]
    mod = patched(patch, game, plan(chests, event_texts=texts))
    tested = files(pathlib.Path(romfs))
    assert read_size_table(zstd.decompress(mod.pop(SIZE_TABLE))) == \
        raised_pouch_entry(patch, game, zstd.decompress(tested.pop(SIZE_TABLE)))
    assert sorted(mod) == sorted(tested), sorted(mod)
    for path, data in tested.items():
        assert_same_file(game, path, mod[path], data)


def tested_stone_text_mod(patch, game, romfs):
    """The stone text the game showed: with it in the English pack, the Kokiri Forest stone said "They say this rumor
    was written by Kaepora." with the name in color and the rest of the text white, then the second line."""
    path = "Mals/USen.Product.110.sarc.zs"
    tested = (pathlib.Path(romfs) / path).read_bytes()
    mod = patched(patch, game, plan([], stone_texts=[(KOKIRI_STONE, TESTED_STONE_TEXT)]))
    assert path in mod, sorted(mod)
    assert_same_file(game, path, mod[path], tested)


# The texts of the mod seen in the game: seed 811's lines of the Treasure Chest Game's owner and of Mido, a line for
# each cursed child of the House of Skulltula, and the Happy Mask Shop's sign.
CHEST_GAME_MESSAGES = "EventFlowMsg/Npc_Hylia_022_Shop_Child.msbt"
SKULL_CHILD_MESSAGES = "EventFlowMsg/Npc_SkullChild_00{}.msbt"
SEEN_TEXTS = [
    (CHEST_GAME_MESSAGES, "Talk_04",
     "Win {color:0}five times in a row{color:65535}, and I'll give you a\none-time prize: {color:0}a Red Rupee"
     "{color:65535}!{page}Guess wrong, though, and you're done. It's all down\nto your luck!"),
    (MIDO_MESSAGES, "Talk_03",
     "Hrmph! You'll never find the {color:0}Kokiri Sword{color:65535} I hid in {color:0}Kokiri\nForest{color:65535}! "
     "And without a {color:0}sword{color:65535} and a {color:0}shield{color:65535}, I won't let you\nthrough!"),
    (MIDO_MESSAGES, "Talk_20",
     "You'll never find the {color:0}Kokiri Sword{color:65535} I hid in {color:0}Kokiri Forest{color:65535}!\nHrmph!"
     "{page}Bring both a {color:0}sword{color:65535} and a {color:0}shield{color:65535}, and then I'll let you pass!"),
    (MIDO_MESSAGES, "Talk_26",
     "But that's not enough! You still need a {color:0}sword{color:65535}, and you'll\nnever find the {color:0}Kokiri "
     "Sword{color:65535} I hid in {color:0}Kokiri Forest{color:65535}!"),
    *((SKULL_CHILD_MESSAGES.format(child), "Talk_00",
       f"Yeaaarrgh! I'm cursed!{{page}}Please save me by destroying {{color:0}}{count} Gold Skulltulas"
       f"{{color:65535}},\nand I will give you {reward}!")
      for child, count, reward in [(5, 10, "the {color:0}Adult's Wallet{color:65535}"),
                                   (4, 20, "the {color:0}Echo Gem{color:65535}"),
                                   (3, 30, "the {color:0}Giant's Wallet{color:65535}"),
                                   (2, 40, "{color:0}20 Bombchus{color:65535}"),
                                   (1, 50, "a {color:0}Piece of Heart{color:65535}")]),
    (SIGN_MESSAGES, MASK_SHOP_SIGN,
     "                   Happy Mask Shop Tips\nSome young {color:0}Deku Scrubs{color:65535} in the {color:0}Lost Woods"
     "{color:65535} love seeing\nmasks!{page}Show them the {color:0}Skull Mask{color:65535}, and they'll give you\na "
     "{color:0}Bigger Deku-Stick Bag{color:65535}.{page}Show them the {color:0}Mask of Truth{color:65535}, and they'll "
     "give\nyou a {color:0}Bigger Deku-Nut Bag{color:65535}.{page}Kaepora wrote this sign, not the shop's owner."),
]


def tested_message_text_mod(patch, game, romfs):
    """The texts the game showed: Mido's three lines whole inside his box at normal size, the longest one line of 60
    characters; the owner's line at night; the sign's pages; and at 25 tokens the three cursed children for 30, 40 and
    50. Both English text packs and the size table are the mod's, read apart from the patcher."""
    mod = patched(patch, game, plan([], message_texts=SEEN_TEXTS))
    tested = {path: (pathlib.Path(romfs) / path).read_bytes() for path in ENGLISH_PACKS + [SIZE_TABLE]}
    assert sorted(mod) == sorted(tested), sorted(mod)
    for path in ENGLISH_PACKS:
        assert_same_file(game, path, mod[path], tested[path])
    assert read_size_table(zstd.decompress(mod[SIZE_TABLE])) == \
        raised_pouch_entry(patch, game, zstd.decompress(tested[SIZE_TABLE]))


def tested_added_item_mod(patch, game, romfs):
    """The chests that name no item, as the game accepted them: with a Drop__DropActor added, the Forest Temple falling
    ceiling chest and the Training Ground lobby left chest each gave the Boomerang. Both files outgrew their size table
    entries."""
    romfs = pathlib.Path(romfs)
    chests = [(FOREST_CHEST_WITHOUT_DROP, FOREST_DYNAMIC), (LOBBY_CHEST_WITHOUT_DROP, TRAINING_GROUND_DYNAMIC)]
    ours = patched(patch, game, plan([(h, [path], "Item_Boomerang") for h, path in chests]))
    assert sorted(ours) == sorted([FOREST_DYNAMIC, TRAINING_GROUND_DYNAMIC, SIZE_TABLE]), sorted(ours)
    # The tested files were written with the patcher's BYML writer, so the decompressed files match byte for byte.
    for _, path in chests:
        assert zstd.decompress(ours[path], zstd_dict=game.dictionary) == zstd.decompress(
            (romfs / path).read_bytes(), zstd_dict=game.dictionary), path
    ours_sizes = dict(read_size_table(zstd.decompress(ours[SIZE_TABLE]))[1])
    tested_sizes = dict(read_size_table(zstd.decompress((romfs / SIZE_TABLE).read_bytes()))[1])
    for _, path in chests:
        assert ours_sizes[size_key(path)] == tested_sizes[size_key(path)], path


def tested_hammer_room_mod(patch, game, mod_file):
    """The chest with a substitute and no item of its own, as the game accepted it: with the red rupee added as its item
    and written over its substitute, the Training Ground hammer room chest gave a red rupee with and without the bow."""
    tested = pathlib.Path(mod_file).read_bytes()
    mod = patched(patch, game, plan([(HAMMER_ROOM_CHEST, [TRAINING_GROUND_STATIC], "TBox_Rupee_Red")]))
    assert sorted(mod) == [TRAINING_GROUND_STATIC], sorted(mod)
    assert_same_file(game, TRAINING_GROUND_STATIC, mod[TRAINING_GROUND_STATIC], tested)


# The function that adds an item to Link's pouch writes the dive depth with a call to the game's set-float function.
DIVE_DEPTH_WRITE, SET_FLOAT, GET_FLOAT = 0x1110480, 0x44C5D0, 0x607F70
# Zero space after the program's code that no built-in patch of Lichii writes, from its FPS Unlock movie routine to the
# code tomvita's cheats write after the game loads (src/core/file_sys/patch_manager.cpp and
# docs/nx2/ocarina-dynamic-fps.md, zortos293/Lichii nx2 at 8e7348b260).
FREE_SPACE = range(0x3C46BFC, 0x3C46CC0)


def ips_records(ips):
    """The program addresses an IPS32 patch writes, with the bytes it writes there."""
    assert ips[:5] == b"IPS32" and ips[-4:] == b"EEOF"
    records, at = {}, 5
    while at < len(ips) - 4:
        offset, size = struct.unpack_from(">IH", ips, at)
        records[offset - NSO_HEADER_SIZE] = ips[at + 6:at + 6 + size]
        at += 6 + size
    return records


def branch_target(at, word):
    """Where the b or bl instruction at the address goes."""
    offset = word & 0x3FFFFFF
    return at + 4 * (offset - (1 << 26) if offset >> 25 else offset)


def is_branch(word):
    return word >> 26 in (0b000101, 0b100101)


def tested_program_mod(patch, game, mod):
    """The patch to the game's program that the game ran: with it, a weaker strength item left Link's lift level where
    it was, a boss key or map from a small chest counted for its dungeon, and a Silver Scale after the Golden left the
    dive depth at 9."""
    tested = files(pathlib.Path(mod) / "exefs")
    ours = patched(patch, game, plan([]), part="exefs")
    assert ours == tested, (sorted(ours), sorted(tested))


def dive_depth(patch, game):
    """The program patch sends the dive depth's write to a routine in zero space that no built-in patch of Lichii
    writes. The routine reads the depth with the game's get-float function and ends in the game's set-float function,
    the call it replaces."""
    (ips,) = patched(patch, game, plan([]), part="exefs").values()
    records = ips_records(ips)
    assert DIVE_DEPTH_WRITE in records, sorted(hex(address) for address in records)
    (call,) = struct.unpack("<I", records[DIVE_DEPTH_WRITE])
    routine = branch_target(DIVE_DEPTH_WRITE, call)
    assert call >> 26 == 0b100101 and routine in FREE_SPACE and routine + len(records[routine]) - 1 in FREE_SPACE, \
        hex(routine)
    words = [word for (word,) in struct.iter_unpack("<I", records[routine])]
    targets = [branch_target(routine + 4 * i, word) for i, word in enumerate(words) if is_branch(word)]
    assert [target for target in targets if target not in range(routine, routine + 4 * len(words))] == \
        [GET_FLOAT, SET_FLOAT], [hex(target) for target in targets]


def lichii_built_ins(patch, game):
    """The program patch leaves the bytes of Lichii's text speed and Epona jump patches as the game has them, so Lichii
    applies the speed a player turns on in Add-Ons and the jump's fix with FPS Unlock."""
    for planned in (plan([]), plan([], cutscenes_skipped=True)):
        (ips,) = patched(patch, game, planned, part="exefs").values()
        overlaps = [(hex(start), len(data)) for start, data in ips_records(ips).items()
                    for place, length in LICHII_BUILT_INS if start < place + length and place < start + len(data)]
        assert not overlaps, overlaps


# The skip controller's update, in its state for a scene that allows Skip now, tests a flag here to choose the prompt of
# a flowchart's skip window or that of a timeline or movie. The Plus button's confirm starts at CONFIRMED_SKIP.
SKIP_PROMPT_CHOICE, CONFIRMED_SKIP = 0x572944, 0x5729FC


def cutscenes_skipped(patch, game):
    (played,) = patched(patch, game, plan([]), part="exefs").values()
    (skipped,) = patched(patch, game, plan([], cutscenes_skipped=True), part="exefs").values()
    played, skipped = ips_records(played), ips_records(skipped)
    touching = [hex(start) for start, data in played.items() if start <= SKIP_PROMPT_CHOICE < start + len(data)]
    assert not touching, touching
    assert SKIP_PROMPT_CHOICE in skipped, sorted(map(hex, skipped))
    (word,) = struct.unpack("<I", skipped.pop(SKIP_PROMPT_CHOICE))
    assert word == 0x1400002E and branch_target(SKIP_PROMPT_CHOICE, word) == CONFIRMED_SKIP, hex(word)
    assert skipped == played


COMPONENT_LISTS = "Event/EventSetting/EventSettingComponentList/"
KAKARIKO_ARRIVAL_MOVIE = COMPONENT_LISTS + "Dm_Kakariko_0025.engine__event__EventSettingComponentList.bgyml"
OPENING_MOVIE = COMPONENT_LISTS + "Dm_Kokiri_0000.engine__event__EventSettingComponentList.bgyml"


def kakariko_arrival_movie_plays(patch, game):
    """With cutscenes skipped, the mod changes only the Kakariko arrival movie's component list and its size table
    entry: the list takes the skip setting of the game's opening movie, and the entry becomes the game's own entry for
    component lists of the same rounded size and number of components. With cutscenes played, the mod leaves both as
    the game has them."""
    played = every_mod(patch, game)
    header, entries, names = read_size_table(zstd.decompress(played[SIZE_TABLE]))
    rows = dict(read_size_table(zstd.decompress(game.read(SIZE_TABLE)))[1])
    key = size_key(KAKARIKO_ARRIVAL_MOVIE)
    assert KAKARIKO_ARRIVAL_MOVIE not in played
    assert dict(entries)[key] == rows[key]
    mod = patched(patch, game, plan([], cutscenes_skipped=True))
    assert sorted(mod) == sorted([KAKARIKO_ARRIVAL_MOVIE, SIZE_TABLE]), sorted(mod)
    expected = byml(game.read(KAKARIKO_ARRIVAL_MOVIE))
    expected["Components"]["SkipSetting"] = byml(game.read(OPENING_MOVIE))["Components"]["SkipSetting"]
    assert byml(mod[KAKARIKO_ARRIVAL_MOVIE]) == expected

    def shape(data):
        return load_size(len(data), 0), len(byml(data)["Components"])

    [row] = {rows[size_key(path)] for path in game.files
             if path.startswith(COMPONENT_LISTS) and shape(game.read(path)) == shape(mod[KAKARIKO_ARRIVAL_MOVIE])}
    raised = [(entry, row if entry == key else size) for entry, size in entries]
    assert read_size_table(zstd.decompress(mod[SIZE_TABLE])) == (header, raised, names)


def tested_cutscenes_mod(patch, game, mod):
    """The skip word as the game ran it as the only mod: Navi waking Link, Saria at the ladder and Gohma's intro each
    went by itself, the game went on after each, and Navi's scene counted as played."""
    tested = files(pathlib.Path(mod) / "exefs")
    ours = patched(patch, game, plan([], cutscenes_skipped=True), part="exefs")
    assert sorted(ours) == sorted(tested), (sorted(ours), sorted(tested))
    (path,) = tested
    (record,) = ips_records(tested[path]).items()
    assert record in ips_records(ours[path]).items(), record


def tested_bomb_mod(patch, game, mod):
    """The bomb's lift grade at None that the game ran, in each actor pack that holds a copy of its lift file: with it,
    a child at lift level None took a bomb out of the bag and broke a wall with it, and bomb flowers still stayed in
    the ground for him."""
    tested = files(pathlib.Path(mod) / "romfs" / "Pack" / "Actor")
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        result = run(patch, game, plan([]), tmp)
        assert result.returncode == 0, result.stderr
        ours = files(tmp / "mod" / "romfs" / "Pack" / "Actor")
    assert sorted(tested) == sorted(path.removeprefix("Pack/Actor/") for path in BOMB_LIFT_PACKS), sorted(tested)
    for name, data in tested.items():
        assert_same_file(game, name, ours[name], data)


def tested_mido_mod(patch, game, mod):
    """Mido's schedule without his castle entry, as the game ran it: with it, a Link who had met Zelda found Mido at his
    post, and Mido let him through with the sword and the shield."""
    tested = files(pathlib.Path(mod) / "romfs")
    assert sorted(tested) == [MIDO_SCHEDULE], sorted(tested)
    assert patched(patch, game, plan([], castle_entries_removed=[MIDO_SCHEDULE])).get(MIDO_SCHEDULE) == tested[MIDO_SCHEDULE]
    assert MIDO_SCHEDULE not in patched(patch, game, plan([]))


def castle_entries_removed(patch, game):
    """Each listed schedule loses its entry on the castle quest complete, and nothing else: read apart from the
    patcher, the exit Kokiri's schedule and Mido's are the game's without that entry. The files shrink, so the size
    table keeps the game's entries."""
    mod = patched(patch, game, plan([], castle_entries_removed=[EXIT_KOKIRI_SCHEDULE, MIDO_SCHEDULE]))
    assert sorted(mod) == sorted([EXIT_KOKIRI_SCHEDULE, MIDO_SCHEDULE]), sorted(mod)
    for path in (EXIT_KOKIRI_SCHEDULE, MIDO_SCHEDULE):
        expected = byml(game.read(path))
        entries = expected["ConditionalSchedule"]
        expected["ConditionalSchedule"] = [entry for entry in entries
                                           if entry["ConditionFlag"] != "Goto_HyruleCastle_IsCompleted_Exp"]
        assert len(expected["ConditionalSchedule"]) == len(entries) - 1, path
        assert byml(mod[path]) == expected, path


def copied_schedule(game, member):
    """The default entry of a schedule of the game's schedule pack."""
    return byml(game.pack(game.read(PARTICIPANT_SCHEDULES))[member])["DefaultSchedule"]


def with_schedule_entry(game, schedule, planned):
    """The schedule with the planned entry on its new flag and its new talk, and with the actions and events of the
    schedule it copies."""
    entry = next(e for e in schedule["ConditionalSchedule"] if e["ConditionFlag"] == planned["replaces"])
    entry["ConditionFlag"] = planned["flag"]
    if "copy_of" in planned:
        copied = copied_schedule(game, planned["copy_of"])
        entry["ActionSchedule"], entry["EventEntry"] = copied["ActionSchedule"], copied["EventEntry"]
    talk = next(e for e in entry["EventEntry"] if e["$type"] == "game__aischedule__OnPlayerTalk")
    talk["EventName"] = f"Work/Event/EventSetting/{planned['talk']}.engine__event__EventSettingParam.gyml"


def schedule_entry(patch, game):
    """Darunia's son's entry for a son no bomb has hit holds instead until his gift has opened the door, and starts
    another talk, alone or as a copy of his rolling schedule with his gift talk in place of the copy's own: read apart
    from the patcher, his schedule is the game's with that entry's flag changed, the copy's actions and events, and
    then its talk changed. Its size table entry is the game's raised by what its size rounded up to 32 bytes grew."""
    for planned in (DARUNIA_JR_GIFT, DARUNIA_JR_ROLLING | {"talk": DARUNIA_JR_GIFT["talk"]}):
        mod = patched(patch, game, plan([], schedule_entries=[planned]))
        assert sorted(mod) == sorted([DARUNIA_JR_SCHEDULE, SIZE_TABLE]), sorted(mod)
        expected = byml(game.read(DARUNIA_JR_SCHEDULE))
        with_schedule_entry(game, expected, planned)
        assert byml(mod[DARUNIA_JR_SCHEDULE]) == expected, planned
        grown = load_size(len(mod[DARUNIA_JR_SCHEDULE]), 0) - load_size(len(game.read(DARUNIA_JR_SCHEDULE)), 0)
        header, entries, names = read_size_table(zstd.decompress(every_mod(patch, game)[SIZE_TABLE]))
        raised = [(key, size + grown if key == size_key(DARUNIA_JR_SCHEDULE) else size) for key, size in entries]
        assert grown > 0 and read_size_table(zstd.decompress(mod[SIZE_TABLE])) == (header, raised, names), planned


def tested_pedestal_mod(patch, game, plan_file, mod):
    """The Master Sword pedestal's logic module that the game ran, with the condition every adult meets in place of
    the Forest Temple's quest complete, in the mod of any plan: an empty one and a seed's."""
    tested = (pathlib.Path(mod) / "romfs" / PEDESTAL_MODULE).read_bytes()
    for planned in (plan([]), json.loads(pathlib.Path(plan_file).read_text())):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = pathlib.Path(tmp)
            result = run(patch, game, planned, tmp)
            assert result.returncode == 0, result.stderr
            assert (tmp / "mod" / "romfs" / PEDESTAL_MODULE).read_bytes() == tested


def tested_sheik_mod(patch, game, plan_file, mod):
    """The Temple of Time's placement that the game ran, with Sheik's wait before the Forest Temple behind the
    Master Sword in place of in front of it, in the mod of any plan: an empty one and a seed's, which also carries the
    seed's own presences there. With none, it keeps the size table's entry the game has for it."""
    tested = (pathlib.Path(mod) / "romfs" / TEMPLE_STATIC).read_bytes()
    expected = zstd.decompress(tested, zstd_dict=game.dictionary)
    assert len(expected) == len(zstd.decompress(game.read(TEMPLE_STATIC), zstd_dict=game.dictionary))
    _, entries, _ = read_size_table(zstd.decompress(game.read(SIZE_TABLE)))
    entry = dict(entries)[size_key(TEMPLE_STATIC)]
    for planned in (plan([]), json.loads(pathlib.Path(plan_file).read_text())):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = pathlib.Path(tmp)
            result = run(patch, game, planned, tmp)
            assert result.returncode == 0, result.stderr
            ours = (tmp / "mod" / "romfs" / TEMPLE_STATIC).read_bytes()
            presences = [entry for entry in planned["presences"] if entry["file"] == TEMPLE_STATIC]
            if presences:
                placement = game.placement(tested)
                for entry in presences:
                    with_presence(placement, entry)
                assert ordered(game.placement(ours)) == ordered(placement)
                continue
            assert_same_frame_header(ours, tested)
            assert zstd.decompress(ours, zstd_dict=game.dictionary) == expected
            table = (tmp / "mod" / "romfs" / SIZE_TABLE).read_bytes()
            assert dict(read_size_table(zstd.decompress(table))[1])[size_key(TEMPLE_STATIC)] == entry


# Chests whose items rotate: each takes the next one's item. The Kokiri Sword chest sits in the child and adult files.
ROTATED = [
    (KOKIRI_SWORD_CHEST, SWORD_CHEST_FILES),
    (SLINGSHOT_CHEST, [DEKU_STATIC]),
    (8579518566955184384, [DEKU_STATIC]),
    (12161709650443144121, ["Banc/DodongoCavern/DodongoCavern_Static.bcett.byml.zs"]),
    (11718708984125260282, ["Banc/BottomOfTheWell/BottomOfTheWell_Dynamic.bcett.byml.zs"]),
]
# A chest planned to keep its item. Its file has no other planned chest, so it must not be written.
KEPT = (9038700938965170329, [FOREST_DYNAMIC])


def rotated(game):
    items = [actor(game.placement(game.read(files[0])), h)["Dynamic"]["Drop__DropActor"] for h, files in ROTATED]
    assert len(set(items)) == len(items), items
    return [(h, files, items[(i + 1) % len(items)]) for i, (h, files) in enumerate(ROTATED)]


def larger_plan(patch, game):
    originals = {path: carried(patch, game, path) for _, files in ROTATED + [KEPT] for path in files}
    chests = rotated(game)
    kept_hash, kept_files = KEPT
    chests.append((kept_hash, kept_files, actor(originals[kept_files[0]], kept_hash)["Dynamic"]["Drop__DropActor"]))

    mod = patched(patch, game, plan(chests))
    changed = sorted({path for _, files in ROTATED for path in files})
    assert sorted(mod) == sorted(changed + [SWORD_FLOW]), sorted(mod)
    for path in changed:
        expected = originals[path]
        for h, files, drop_actor in chests:
            if path in files:
                actor(expected, h)["Dynamic"]["Drop__DropActor"] = drop_actor
        assert game.placement(mod[path]) == expected, path


class Choice(str):
    """An Enum's value, by its name."""


def value_hash(name):
    """The hash a saved value is listed by: its name's, or the hash itself for a value the save names only by it."""
    return int(name, 16) if name.startswith("0x") else murmur3(name)


def with_defaults(game, values):
    data = game.game_data_list(game.read(GAME_DATA_LIST))
    for name, value in values.items():
        if isinstance(value, Choice):
            kind, default = "Enum", (UINT, murmur3(value))
        elif isinstance(value, str):
            kind, default = "String64", value
        elif isinstance(value, float):
            kind, default = "Float", (FLOAT, struct.unpack("<I", struct.pack("<f", value))[0])
        elif isinstance(value, bool):
            kind, default = "Bool", (BOOL, int(value))
        elif any(e["Hash"][1] == value_hash(name) for e in data["Data"]["Int"]):
            kind, default = "Int", (INT, value)
        else:
            kind, default = "UInt", (UINT, value)
        entry = next(e for e in data["Data"][kind] if e["Hash"][1] == value_hash(name))
        assert type(entry["DefaultValue"]) is type(default) and entry["DefaultValue"] != default, (name, entry)
        assert isinstance(default, str) or entry["DefaultValue"][0] == default[0], (name, entry)
        entry["DefaultValue"] = default
    return data


def found(*actors):
    return ({f"{record}.{actor}": True for actor in actors for record in ("IsGet", "HavePlayedGetEvent")}
            | {f"PouchData.{actor}.StockNum": 1 for actor in actors})


def brought(container):
    return {f"IsGet.{container}": True, f"PouchData.{container}.StockNum": 1}


def filled(ammunition, kind, limit):
    return {f"PouchContentMaxNum.{kind}": limit, f"IsGet.{ammunition}": True,
            f"PouchData.{ammunition}.StockNum": limit}


def together(patch, game):
    """Chests, gifts, start values and stone texts in one plan give the files each gives alone. The chests, the gifts
    and the stone texts each raise size table entries, and the one table holds them all."""
    values = {FIRE_LOCK: True, WATER_LOCK: True}
    parts = [plan(rotated(game) + [(LONGSHOT_CHEST, [WATER_STATIC], "Item_DekuStickBundle_Small")]),
             plan([], event_texts=[(*BOTTLE_GIFT, "Item_Boomerang"), (*DINS_FIRE_GIFT, "Item_HeavyBoot")]),
             plan([], values),
             plan([], stone_texts=[(SHORT_RUMOR_STONE, LONG_STONE_TEXT)])]
    whole = {key: [entry for part in parts for entry in part[key]]
             for key in ("chests", "presences", "event_texts", "event_numbers", "event_nexts", "event_entries", "module_texts",
                         "stone_texts",
                         "message_texts",
                         "shops", "skulltulas", "loose_items", "start_items", "claims", "expressions",
                         "castle_entries_removed", "schedule_entries", "cow_copies", "gates", "cast_names")}
    whole |= {"seed": "1", "start_values": values, "opening_skipped": False,
              "cutscenes_skipped": False, "start_hearts": 3}
    *alone, combined = (patched(patch, game, part) for part in parts + [whole])
    tables = [read_size_table(zstd.decompress(part.pop(SIZE_TABLE))) for part in alone if SIZE_TABLE in part]
    assert len(tables) == 3, len(tables)
    header, entries, names = read_size_table(zstd.decompress(combined.pop(SIZE_TABLE)))
    assert all((header, names) == (table[0], table[2]) for table in tables)
    assert entries == [(key, max(table[1][i][1] for table in tables)) for i, (key, _) in enumerate(entries)]
    assert combined == {path: data for part in alone for path, data in part.items()}, sorted(combined)

    assert game.game_data_list(combined[GAME_DATA_LIST]) == with_defaults(game, values)


def start_values(patch, game):
    """A value set, a value cleared and a whole number changed, signed and unsigned. The list keeps its size, so it
    still fits its size table entry."""
    values = {FIRE_LOCK: True, FOREST_EXIT_SHUT: False, TRIALS_LEFT: 0, SWORD_ORDERED_AT: 1}
    mod = patched(patch, game, plan([], values))
    assert sorted(mod) == [GAME_DATA_LIST], sorted(mod)
    ours = zstd.decompress(mod[GAME_DATA_LIST], zstd_dict=game.zs_dictionary)
    assert len(ours) == len(zstd.decompress(game.read(GAME_DATA_LIST), zstd_dict=game.zs_dictionary))
    assert game.game_data_list(mod[GAME_DATA_LIST]) == with_defaults(game, values)


def start_value_names_a_quest_step(patch, game):
    """A quest's step starts at the step the plan names, and a step the quest lacks is refused."""
    mod = patched(patch, game, plan([], {SPIRIT_STEP: {"choice": "Step02"}}))
    assert game.game_data_list(mod[GAME_DATA_LIST]) == with_defaults(game, {SPIRIT_STEP: Choice("Step02")})
    with tempfile.TemporaryDirectory() as tmp:
        result = run(patch, game, plan([], {SPIRIT_STEP: {"choice": "Step11"}}), pathlib.Path(tmp))
        assert result.returncode != 0, result.stderr
        assert all(text in result.stderr for text in (SPIRIT_STEP, "no choice Step11")), result.stderr


def start_items(patch, game):
    """A new game holds each item a seed can start with, counts its get scene played and has one in the pouch, as after
    a find. The list keeps its size."""
    values = {f"{record}.{item}": True for item in START_ITEMS for record in ("IsGet", "HavePlayedGetEvent")}
    values |= {f"PouchData.{item}.StockNum": 1 for item in START_ITEMS}
    mod = patched(patch, game, plan([], start_items=START_ITEMS))
    assert sorted(mod) == [GAME_DATA_LIST], sorted(mod)
    ours = zstd.decompress(mod[GAME_DATA_LIST], zstd_dict=game.zs_dictionary)
    assert len(ours) == len(zstd.decompress(game.read(GAME_DATA_LIST), zstd_dict=game.zs_dictionary))
    assert game.game_data_list(mod[GAME_DATA_LIST]) == with_defaults(game, values)


def start_steps(patch, game):
    """A new game holds each item that comes in steps at its highest step, as after a find of each of its steps in
    turn: every container at its largest and full, the small containers that come with the Bow, the Slingshot and the
    first stick and nut with no get scene of their own, the dive depth and the lift grade, and the ocarina and the
    gauntlets in hand. Their names grow the list, which raises its size table entry."""
    expected = (found("Weapon_Range_SlingShot", "Item_BulletBag_Medium", "Item_BulletBag_Large")
                | brought("Item_BulletBag_Small") | filled("Item_DekuSeed", "DekuSeed", 50)
                | found("Weapon_Range_Bow", "Item_Quiver_Medium", "Item_Quiver_Large") | brought("Item_Quiver_Small")
                | filled("Item_Arrow_Normal", "Arrow", 50)
                | found("Item_BombBag_Small", "Item_BombBag_Medium", "Item_BombBag_Large")
                | filled("Item_Bomb", "Bomb", 40)
                | found("Item_Hookshot", "Item_Longshot")
                | found("Armor_Child_Gauntlet_Goron", "Armor_Adult_Gauntlet_Silver", "Armor_Adult_Gauntlet_Gold")
                | {"PlayerStatus.LiftGrade": Choice("High"), "PlayerStatus.EquipHandArmor": "Armor_Adult_Gauntlet_Gold"}
                | found("Item_Scale_Silver", "Item_Scale_Gold") | {"PlayerStatus.DiveDepth": 9.0}
                | found("Item_Wallet_Medium", "Item_Wallet_Large") | {"PouchContentMaxNum.Rupee": 1000}
                | found("Item_DekuStick", "Item_StickBag_Medium", "Item_StickBag_Large") | brought("Item_StickBag_Small")
                | filled("Item_DekuStick", "DekuStick", 30)
                | found("Item_DekuNut", "Item_NutBag_Medium", "Item_NutBag_Large") | brought("Item_NutBag_Small")
                | filled("Item_DekuNut", "DekuNut", 40)
                | found("Item_Ocarina_Fairy") | {"PlayerStatus.EquipOcarina": "Item_Ocarina_Fairy"})
    mod = patched(patch, game, plan([], start_items=START_STEPS))
    assert sorted(mod) == [GAME_DATA_LIST, SIZE_TABLE], sorted(mod)
    assert game.game_data_list(mod[GAME_DATA_LIST]) == with_defaults(game, expected)
    header, entries, names = raised_pouch_entry(patch, game, zstd.decompress(game.read(SIZE_TABLE)))
    size = load_size(len(zstd.decompress(mod[GAME_DATA_LIST], zstd_dict=game.zs_dictionary)))
    entries = [(key, size if key == size_key(GAME_DATA_LIST) else entry) for key, entry in entries]
    assert read_size_table(zstd.decompress(mod[SIZE_TABLE])) == (header, entries, names)


def start_songs(patch, game):
    """A new game knows each song a seed can start with, as after its lesson: the two records each lesson wrote in
    saves the game wrote, and nothing else of the song's. The list holds no pouch count for a song, so it keeps its
    size."""
    values = {f"{record}.{song}": True for song in START_SONGS for record in ("IsGet", "HavePlayedGetEvent")}
    mod = patched(patch, game, plan([], start_items=START_SONGS))
    assert sorted(mod) == [GAME_DATA_LIST], sorted(mod)
    ours = zstd.decompress(mod[GAME_DATA_LIST], zstd_dict=game.zs_dictionary)
    assert len(ours) == len(zstd.decompress(game.read(GAME_DATA_LIST), zstd_dict=game.zs_dictionary))
    assert game.game_data_list(mod[GAME_DATA_LIST]) == with_defaults(game, values)


BOTTLE = "PlayerStatus.AssignableItem.BottleInfo.Bottle{}.{}"


def start_items_of_every_kind(patch, game):
    """A new game holds what a find of one item of each kind leaves, as saves the game wrote after real finds hold it.
    A chest's sword and tunic keep their records under the actors they name. A rupee counts its own find and adds its
    worth, and the start holds the child's wallet, which the start sequence gives anyway. A bundle counts its own find
    and its ammunition's, and adds its ammunition up to what the bag holds: three sticks, which bring their small bag,
    and no arrows or Bombchus, with no quiver or bomb bag. Each bottle takes the next free slot and counts one in it,
    and the milk fills its own. A Piece of Heart counts one toward a heart and adds one to a count the save names only
    by its hash. A Large Magic Jar refills magic, which a new game starts with full, so it leaves only its played flag.
    The list keeps its size."""
    items = ["Item_Sword_Kokiri", "Obj_Armor_Zora", "TBox_Rupee_Purple", "TBox_ArrowBundle_Large",
             "Item_DekuStickBundle_Small", "Item_BombchuBundle_Small", "Item_AgonyStone", "Item_Token_Gold",
             "Item_Bottle", "Item_Bottle_Milk", "Obj_Heart_Piece", "Tbox_MagicJar_Large"]
    expected = (found("Weapon_Sword_Kokiri", "Armor_Adult_Zora", "Item_AgonyStone", "Item_Token_Gold",
                      "Obj_Heart_Piece")
                | {"IsGet.Obj_Rupee_Purple": True, "HavePlayedGetEvent.Obj_Rupee_Purple": True,
                   "PlayerStatus.CurrentRupee": 50, "PouchContentMaxNum.Rupee": 200}
                | {"IsGet.Obj_ArrowBundle_Large": True, "IsGet.Item_Arrow_Normal": True,
                   "HavePlayedGetEvent.Item_Arrow_Normal": True}
                | {"IsGet.Item_DekuStickBundle_Small": True} | brought("Item_StickBag_Small")
                | {"PouchContentMaxNum.DekuStick": 10, "IsGet.Item_DekuStick": True,
                   "HavePlayedGetEvent.Item_DekuStick": True, "PouchData.Item_DekuStick.StockNum": 3}
                | {"IsGet.Item_BombchuBundle_Small": True, "IsGet.Item_Bombchu": True,
                   "HavePlayedGetEvent.Item_Bombchu": True}
                | {"IsGet.Item_Bottle": True, "HavePlayedGetEvent.Item_Bottle": True,
                   BOTTLE.format("A", "IsValid"): True, "PouchData.BottleA.StockNum": 1}
                | {"IsGet.Item_Bottle_Milk": True, "HavePlayedGetEvent.Item_Bottle_Milk": True,
                   BOTTLE.format("B", "IsValid"): True, BOTTLE.format("B", "BottleItem"): Choice("MaxMilk"),
                   "PouchData.BottleB.StockNum": 1}
                | {"0x0e34c167": 1, "HavePlayedGetEvent.Obj_MagicJar_Large": True})
    mod = patched(patch, game, plan([], start_items=items))
    assert sorted(mod) == [GAME_DATA_LIST], sorted(mod)
    ours = zstd.decompress(mod[GAME_DATA_LIST], zstd_dict=game.zs_dictionary)
    assert len(ours) == len(zstd.decompress(game.read(GAME_DATA_LIST), zstd_dict=game.zs_dictionary))
    assert game.game_data_list(mod[GAME_DATA_LIST]) == with_defaults(game, expected)


START_SEQUENCE = "Sequence/SetPouchAndStatusForGameStart.module.ainb"


def start_life_and_magic(patch, game):
    """The start sequence sets life and magic after the list's defaults, so a start raises the sequence's own numbers.
    A Heart Container adds a heart, 4 points, to life and its limit, and the first magic item brings a meter of 240,
    full, as finds do. The module keeps its size and nothing else of it changes. The Lens keeps its records under the
    actor it names."""
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    from quests import Ainb  # quests.py reads the game through this file, so it is imported here
    mod = patched(patch, game, plan([], start_items=["Obj_Heart_Container", "Item_GlassTruth"]))
    assert sorted(mod) == [GAME_DATA_LIST, START_SEQUENCE], sorted(mod)
    container = {"IsGet.Obj_Heart_Container": True, "HavePlayedGetEvent.Obj_Heart_Container": True}
    assert game.game_data_list(mod[GAME_DATA_LIST]) == with_defaults(game, container | found("Armor_GlassTruth"))
    ours, theirs = mod[START_SEQUENCE], game.read(START_SEQUENCE)
    assert len(ours) == len(theirs)
    expected = Ainb(theirs).nodes
    started = {"Life": (12, 16), "MaxLife": (12, 16), "MP": (0, 240), "MPMax": (0, 240)}
    for node in expected:
        if node["name"] == "SeqOneShotSetGameDataInt" and node["strings"]["GameDataName"] in started:
            shipped, value = started.pop(node["strings"]["GameDataName"])
            assert node["numbers"]["Value"] == shipped, node
            node["numbers"]["Value"] = value
    assert not started, started
    assert Ainb(ours).nodes == expected


def started_life(module):
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    from quests import Ainb  # quests.py reads the game through this file, so it is imported here
    return {node["strings"]["GameDataName"]: node["numbers"]["Value"] for node in Ainb(module).nodes
            if node["name"] == "SeqOneShotSetGameDataInt"}


def start_magic_and_bottles(patch, game):
    """The Great Fairies' two gifts of magic write their records and the meter, 480 with both, as a save the game wrote
    after both from chests holds. Each bottle takes the next slot."""
    started = ["Item_FairyBless_MP", "Item_FairyBless_MPDouble", "Item_Bottle", "Item_Bottle", "Item_Bottle"]
    mod = patched(patch, game, plan([], start_items=started))
    assert sorted(mod) == [GAME_DATA_LIST, START_SEQUENCE], sorted(mod)
    values = (found("Item_FairyBless_MP", "Item_FairyBless_MPDouble")
              | {"IsGet.Item_Bottle": True, "HavePlayedGetEvent.Item_Bottle": True}
              | {BOTTLE.format(slot, "IsValid"): True for slot in "ABC"}
              | {f"PouchData.Bottle{slot}.StockNum": 1 for slot in "ABC"})
    assert game.game_data_list(mod[GAME_DATA_LIST]) == with_defaults(game, values)
    life = started_life(mod[START_SEQUENCE])
    assert [life[name] for name in ("Life", "MaxLife", "MP", "MPMax")] == [12, 12, 480, 480], life
    assert len(mod[START_SEQUENCE]) == len(game.read(START_SEQUENCE))


def start_counts(patch, game):
    """A start item listed again is another find: each token or bean adds one to its count, up to what its row holds, as
    the game's pouch add does (read)."""
    mod = patched(patch, game, plan([], start_items=[*["Item_Token_Gold"] * 31, *["Item_MagicBean"] * 12]))
    assert sorted(mod) == [GAME_DATA_LIST], sorted(mod)
    values = found("Item_Token_Gold", "Item_MagicBean") | {"PouchData.Item_Token_Gold.StockNum": 31,
                                                           "PouchData.Item_MagicBean.StockNum": 10}
    assert game.game_data_list(mod[GAME_DATA_LIST]) == with_defaults(game, values)


def start_hearts(patch, game):
    """A new game's hearts set the start sequence's life and its limit, and a started Heart Container adds one."""
    mod = patched(patch, game, plan([], start_items=["Obj_Heart_Container"], start_hearts=7))
    assert sorted(mod) == [GAME_DATA_LIST, START_SEQUENCE], sorted(mod)
    life = started_life(mod[START_SEQUENCE])
    assert [life[name] for name in ("Life", "MaxLife", "MP", "MPMax")] == [32, 32, 0, 0], life
    assert len(mod[START_SEQUENCE]) == len(game.read(START_SEQUENCE))
    one = started_life(patched(patch, game, plan([], start_hearts=1))[START_SEQUENCE])
    assert [one["Life"], one["MaxLife"]] == [4, 4], one


def skipped_opening(flow):
    """A parsed OpeningEvent flow whose loading entry point starts at the check that the forest has loaded, past the
    narrated movie, and whose wait before Navi's scene goes on to the fade out after it."""
    events = flow["events"]
    index = {event[0]: i for i, event in enumerate(events)}
    names = [name for _, name in flow["entry points"][0][1:]]
    loading = flow["entry points"][1][names.index("Opening_LoadingKokiriForest")]
    assert struct.unpack_from("<H", loading[0], 4)[0] == index["Event3"], loading[0]
    loading[0] = loading[0][:4] + struct.pack("<H", index["Event18"])
    wait = events[index["Event27"]]
    assert struct.unpack_from("<H", wait[1], 2)[0] == index["Event5"], wait[1]
    wait[1] = wait[1][:2] + struct.pack("<H", index["Event25"]) + wait[1][4:]
    return flow


def opening_skipped(patch, game):
    mod = patched(patch, game, plan([], opening_skipped=True))
    assert sorted(mod) == sorted([OPENING_FLOW, GAME_DATA_LIST]), sorted(mod)
    assert game.event_flow(mod[OPENING_FLOW]) == skipped_opening(game.event_flow(game.read(OPENING_FLOW)))
    ours = zstd.decompress(mod[OPENING_FLOW], zstd_dict=game.zs_dictionary)
    theirs = zstd.decompress(game.read(OPENING_FLOW), zstd_dict=game.zs_dictionary)
    changed = [at for at, (a, b) in enumerate(zip(ours, theirs)) if a != b]
    assert len(ours) == len(theirs) and len(changed) == 2, changed
    assert game.game_data_list(mod[GAME_DATA_LIST]) == with_defaults(game, {NAVI_WOKE_LINK: True})

    assert OPENING_FLOW not in every_mod(patch, game)


def tested_opening_mod(patch, game, mod):
    """The opening flow with the opening skipped, as the game ran it in a mod whose game data list starts Navi's scene
    played: with it, a new game showed the loading screen and then Link and Navi in his lit house 15 s after it began,
    with no movie and no scene of Navi waking him. Link could move, and Saria greeted him when he walked out."""
    romfs = pathlib.Path(mod) / "romfs"
    tested = (romfs / OPENING_FLOW).read_bytes()
    assert_same_file(game, OPENING_FLOW, patched(patch, game, plan([], opening_skipped=True))[OPENING_FLOW], tested)
    data = game.game_data_list((romfs / GAME_DATA_LIST).read_bytes())
    entry = next(e for e in data["Data"]["Bool"] if e["Hash"][1] == murmur3(NAVI_WOKE_LINK))
    assert entry["DefaultValue"] == (BOOL, 1), entry


def reached(flow, entry):
    """The indices of the events reached from the entry point of a parsed flow, following every next event, every case
    of a switch and every branch and join of a fork."""
    events = flow["events"]
    names = [name for _, name in flow["entry points"][0][1:]]
    todo = [struct.unpack_from("<H", flow["entry points"][1][names.index(entry)][0], 4)[0]]
    reached = set()
    while todo:
        index = todo.pop()
        if index == 0xFFFF or index in reached:
            continue
        reached.add(index)
        _, header, *rest = events[index]
        kind, next_event, join = header[0], *struct.unpack_from("<HH", header, 2)
        if kind in (0, 3, 4):  # action, join, sub-flow
            todo.append(next_event)
        elif kind in (1, 5):  # switch, sub-flow switch
            todo += [event for _, event, _ in struct.iter_unpack("<IHH", rest[1] or b"")]
        elif kind == 2:  # fork
            todo += [event for (event,) in struct.iter_unpack("<H", rest[0])] + [join]
    return reached


def transitions(flow, entry):
    """The events that the EventTransitions reached from the entry point of a parsed flow play, in the order of the
    flow's events."""
    events = flow["events"]
    played = []
    for index in sorted(reached(flow, entry)):
        _, header, *rest = events[index]
        actor, action = struct.unpack_from("<HH", header, 4)
        if header[0] == 0 and flow["actors"][actor][5][action] == "EventTransition":
            params, values = rest[0]
            played.append(values[[name for _, name in params[1:]].index("EventName")][1])
    return played


def without_sword_scene(flow):
    """A parsed Get_StoneOfForest flow whose Kokiri Sword chest event goes on from the chest's give to Navi's lines
    after the sword's scene."""
    events = flow["events"]
    index = {event[0]: i for i, event in enumerate(events)}
    give = events[index["Event16"]]
    assert struct.unpack_from("<H", give[1], 2)[0] == index["Event372"], give[1]
    give[1] = give[1][:2] + struct.pack("<H", index["Event152"]) + give[1][4:]
    return flow


def sword_scene_left_out(patch, game):
    """With another item in the Kokiri Sword chest, the chest's event gives that item and leaves out Dm_Kokiri_0063,
    the scene of Link raising the sword."""
    theirs = game.event_flow(game.read(SWORD_FLOW))
    assert transitions(theirs, "GetSword") == ["Dm_SY_Treasurebox", "Dm_Kokiri_0063"]
    mod = patched(patch, game, plan([(KOKIRI_SWORD_CHEST, SWORD_CHEST_FILES, "Item_Token_Gold")]))
    assert SWORD_FLOW in mod, sorted(mod)
    ours = game.event_flow(mod[SWORD_FLOW])
    assert transitions(ours, "GetSword") == ["Dm_SY_Treasurebox"]
    assert ours == without_sword_scene(theirs)


def sword_scene_kept(patch, game):
    """With the Kokiri Sword in its own chest, the chest's event is the game's, and Link raises the sword he found."""
    mod = mod_files(patch, game, plan([(KOKIRI_SWORD_CHEST, SWORD_CHEST_FILES, "Item_Sword_Kokiri")]))
    assert SWORD_FLOW not in mod, sorted(mod)


def both_stones_before_zelda(patch, game):
    """In every mod the Door of Time's flow is the game's but for two next events, so a child who ends both stone
    dungeons before he meets Zelda still reaches her and her escape. Impa's send-off, entry point DoorOfTime_SendOff,
    goes on from its last event to the first of DoorOfTime_CheckStoneNum, which moves the quest on by the stones whose
    quests are complete. With both, the check goes from its Step03 write straight on to the stone count, past the event
    that raises the drawbridge to the Market."""
    mod = every_mod(patch, game)
    assert DOOR_OF_TIME_FLOW in mod, sorted(mod)
    expected = game.event_flow(game.read(DOOR_OF_TIME_FLOW))
    events = expected["events"]
    index = {event[0]: i for i, event in enumerate(events)}
    names = [name for _, name in expected["entry points"][0][1:]]
    check = expected["entry points"][1][names.index("DoorOfTime_CheckStoneNum")]
    assert struct.unpack_from("<H", check[0], 4)[0] == index["Event38"], check[0]
    nexts = {"Event62": (0xFFFF, index["Event38"]), "Event37": (index["Event77"], index["Event4"])}
    for event, (now, then) in nexts.items():
        record = events[index[event]]
        assert struct.unpack_from("<H", record[1], 2)[0] == now, record[1]
        record[1] = record[1][:2] + struct.pack("<H", then) + record[1][4:]
    flow = game.event_flow(mod[DOOR_OF_TIME_FLOW])
    assert flow == expected, [ours[0] for ours, theirs in zip(flow["events"], events) if ours != theirs]
    ours = zstd.decompress(mod[DOOR_OF_TIME_FLOW], zstd_dict=game.zs_dictionary)
    theirs = zstd.decompress(game.read(DOOR_OF_TIME_FLOW), zstd_dict=game.zs_dictionary)
    changed = [at for at, (a, b) in enumerate(zip(ours, theirs)) if a != b]
    in_nexts = [a != b for now, then in nexts.values() for a, b in zip(struct.pack("<H", now), struct.pack("<H", then))]
    assert len(ours) == len(theirs) and len(changed) == sum(in_nexts), changed


def goods(actor):
    return f"Work/Actor/{actor}.engine__actor__ActorParam.gyml"


def shop(patch, game):
    def gate(keeper, index):
        return {"IsCheckReleaseGameData": (BOOL, 1),
                "ReleaseGameData": f"Kaepora_UnsoldByOtherShopkeepers.{keeper}.{index}_Exp"}

    def each(slot, entry):
        shopkeepers, index, _ = slot
        # A BYML dict holds its keys sorted.
        return {keeper: dict(sorted((entry | {"Release": gate(keeper, index)}).items()))
                for keeper, _ in shopkeepers}

    # The goods' base prices in PouchActorInfo: the Hylian Shield 80 rupees, 5 bombs 35 and 10 arrows 20. The
    # short-stock Kokiri shopkeeper's copy has every key of a slot, and the other two leave out the defaults.
    sales = [
        (GORON_TUNIC_SLOT, "TBox_Shield_Hylian", 35, "Shop_Weapon_Shield_Hylian", each(GORON_TUNIC_SLOT, {
            "Actor": goods("Shop_Weapon_Shield_Hylian"), "PriceOffset": (INT, 2**32 - 45), "StockNum": (INT, 1)})),
        (GORON_HEART_SLOT, "Item_BombBundle_Small", 0, "Shop_BombBundle_01", each(GORON_HEART_SLOT, {
            "Actor": goods("Shop_BombBundle_01"), "PriceOffset": (INT, 2**32 - 35), "StockNum": (INT, 1)})),
        (KOKIRI_STICKS_SLOT, "TBox_ArrowBundle_Large", 95, "Shop_ArrowBundle_01", each(KOKIRI_STICKS_SLOT, {
            "Actor": goods("Shop_ArrowBundle_01"), "PriceOffset": (INT, 75), "StockNum": (INT, 1)}) | {
                "Npc_Kokiri_001_Shop_Child_ShortStock": {
                    "Actor": goods("Shop_ArrowBundle_01"), "ConditionalPriceOffsetList": [],
                    "IsDefaultFocus": (BOOL, 0), "PriceOffset": (INT, 75),
                    "Release": gate("Npc_Kokiri_001_Shop_Child_ShortStock", 5), "StockNum": (INT, 1)}}),
    ]
    chest = (STORMS_GROTTO_CHEST, [KOKIRI_ADULT_STATIC, KOKIRI_CHILD_STATIC], "Item_Hookshot")
    mod = patched(patch, game, plan([chest], {FIRE_LOCK: True}, shops=[sale[:3] for sale in sales]))

    packs, goods_lists, placements = {}, {}, {}
    data = with_defaults(game, {FIRE_LOCK: True})
    for (shopkeepers, index, shelves), _, _, goods_actor, entries in sales:
        for keeper, goods_list in shopkeepers:
            path = f"Pack/Actor/{keeper}.pack.zs"
            member = f"Component/ShopParam/{goods_list}.game__component__ShopParam.bgyml"
            pack = packs.setdefault(path, game.pack(game.read(path)))
            goods_lists.setdefault((path, member), byml(pack[member]))["GoodsList"][index] = entries[keeper]
            sold = next(e for e in data["Data"]["Int"] if e["Hash"][1] == murmur3(f"Shop_SoldNum.{keeper}.{index}"))
            assert sold["ResetTypeValue"] == (INT, 2), sold
            sold["ResetTypeValue"] = (INT, 0)
        for path, h in shelves:
            actor(placements.setdefault(path, game.placement(game.read(path))), h)["Gyaml"] = goods_actor
    # 10 arrows where 5 Deku Sticks were: the slot's quantity signs read 10.
    for path, h in KOKIRI_STICKS_SLOT[2]:
        for link in actor(placements[path], h).get("Links", []):
            actor(placements[path], link["Dst"][1])["Gyaml"] = "Shop_Board_Bundle_10"
    for path in chest[1]:
        actor(placements[path], STORMS_GROTTO_CHEST)["Dynamic"]["Drop__DropActor"] = chest[2]

    _, entries, _ = raised_pouch_entry(patch, game, zstd.decompress(game.read(SIZE_TABLE)))
    def needs(path, dictionary, overhead=264):
        return size_key(path), load_size(len(zstd.decompress(mod[path], zstd_dict=dictionary)), overhead)

    needed = dict([needs(p, game.dictionary) for p in placements] + [needs(GAME_DATA_LIST, game.zs_dictionary)] +
                  [needs(p, game.pack_dictionary, PACK_OVERHEAD) for p in packs])
    # A goods list's entry keeps the game's overhead over the list's size rounded up to 32 bytes.
    for path, name in goods_lists:
        overhead = dict(entries)[size_key(name)] - load_size(len(packs[path][name]), 0)
        size = load_size(len(game.pack(mod[path])[name]), overhead)
        needed[size_key(name)] = max(needed.get(size_key(name), 0), size)
    expected_entries = [(key, max(size, needed.get(key, 0))) for key, size in entries]
    raised = expected_entries != entries
    assert sorted(mod) == sorted([*packs, *placements, GAME_DATA_LIST] + [SIZE_TABLE] * raised), sorted(mod)
    if raised:
        assert read_size_table(zstd.decompress(mod[SIZE_TABLE]))[1] == expected_entries
    for path, files in packs.items():
        ours = game.pack(mod[path])
        assert ours.keys() == files.keys(), path
        for name, member in files.items():
            if (path, name) in goods_lists:
                assert ordered(byml(ours[name])) == ordered(goods_lists[path, name]), (path, name)
            else:
                assert ours[name] == member, (path, name)
        assert_same_frame_header(mod[path], game.read(path))
    for path, placement in placements.items():
        assert ordered(game.placement(mod[path])) == ordered(placement), path
    ours = game.game_data_list(mod[GAME_DATA_LIST])
    gates = ours["Data"]["BoolExp"][len(data["Data"]["BoolExp"]):]
    del ours["Data"]["BoolExp"][len(data["Data"]["BoolExp"]):]
    assert ours == data and len(gates) == 2 + 2 + 3, len(gates)


def remake_table(name):
    with open(pathlib.Path(__file__).resolve().parent.parent / "remake" / name, newline="") as f:
        return list(csv.DictReader(f, delimiter="\t"))


def table_slot(row):
    shopkeepers = [tuple(cell.split(":")) for cell in row["shopkeepers"].split(",")]
    shelves = [(path, int(h)) for path, h in (cell.rsplit(":", 1) for cell in row["shelves"].split(","))]
    return shopkeepers, int(row["slot"]), shelves


def table_slots():
    return {row["location"]: table_slot(row) for row in remake_table("shops.tsv")}


def as_float(node):
    return struct.unpack("<f", struct.pack("<I", node[1]))[0]


def float_node(value):
    """The value as the reader gives a float, rounded to 32 bits."""
    return (0xD2, struct.unpack("<I", struct.pack("<f", value))[0])



def shelf_placement(patch, game):
    """An item sold from goods of its own stands on its shelf as the game's goods stand theirs: the shelf rises by what
    hangs under the item's origin in its pose, at the size the item takes. The Longshot hangs 250 mm under its origin
    and stands 642 mm tall, so it shrinks to the tallest goods' 561 mm, 0.874, and rises 0.874 * 250 mm. The Lens of
    Truth hangs 109 mm under and is 218 mm wide at most, so it grows by 1.4 toward the heart's 318 mm and rises 1.4 *
    109 mm. The Golden Gauntlets keep their size and rise 213 mm. Nothing else in the scenes changes."""
    slots = table_slots()
    rises = {("Kak Bazaar Item 6", "Item_Longshot"): (0.2185, 0.874), ("GC Shop Item 6", "Item_GlassTruth"): (0.1526, 1.4),
             ("Kak Potion Shop Item 5", "Item_Gauntlet_Gold"): (0.213, None)}
    mod = patched(patch, game, plan([], shops=[(slots[location], item, 10) for location, item in rises]))
    shelves = {}
    for (location, item), rise in rises.items():
        for path, h in slots[location][2]:
            shelves.setdefault(path, {})[h] = (item, rise)
    for path, planned in shelves.items():
        ours, theirs = game.placement(mod[path]), game.placement(game.read(path))
        assert ordered({**ours, "Actors": None}) == ordered({**theirs, "Actors": None}), path
        assert [a for a in ours["Actors"] if a["Hash"][1] not in planned] == \
            [a for a in theirs["Actors"] if a["Hash"][1] not in planned], path
        for h, (item, (rise, scale)) in planned.items():
            shelf, game_shelf = actor(ours, h), actor(theirs, h)
            assert shelf.pop("Gyaml") == f"Shop_{item}", (path, h)
            sizes = [as_float(v) for v in shelf.pop("Scale", [])]
            assert sizes == [] if scale is None else len(sizes) == 3 and all(abs(v - scale) < 0.0005 for v in sizes), \
                (path, h, sizes)
            moved = as_float(shelf["Translate"][1]) - as_float(game_shelf["Translate"][1])
            assert abs(moved - rise) < 0.0005, (path, h, moved)
            shelf["Translate"][1] = game_shelf["Translate"][1]
            assert shelf == {key: value for key, value in game_shelf.items() if key != "Gyaml"}, (path, h)


def quantity_signs(placement, shelf):
    """The quantity signs a shelf links to."""
    return [link["Dst"][1] for link in actor(placement, shelf).get("Links", [])
            if actor(placement, link["Dst"][1])["Gyaml"].startswith("Shop_Board_Bundle_")]


def single_goods_sign(patch, game):
    """A slot that sells one item loses the quantity sign the game shows there, as the game's single goods have none:
    the Hover Boots where 10 arrows were, a Red Rupee where 30 Deku Seeds were. A rupee is one item."""
    slots = table_slots()
    sales = [(slots["Kak Bazaar Item 5"], "Item_HoverBoot", 10), (slots["KF Shop Item 5"], "TBox_Rupee_Red", 5)]
    mod = patched(patch, game, plan([], shops=sales))
    removed = 0
    for (_, _, shelves), _, _ in sales:
        for path, h in shelves:
            ours, theirs = game.placement(mod[path]), game.placement(game.read(path))
            signs = quantity_signs(theirs, h)
            assert not set(signs) & {a["Hash"][1] for a in ours["Actors"]}, (path, h)
            assert "Links" not in actor(ours, h) or not signs, (path, h)
            removed += len(signs)
    assert removed == 4, removed


def bundle_goods_sign(patch, game):
    """A slot that sells a bundle keeps the quantity sign the game shows there, and it shows the bundle's count: 3
    where 10 Deku Seeds were for 3 Deku Nuts, 5 where 30 Deku Seeds were for 5 bombs."""
    slots = table_slots()
    sales = {("Kak Bazaar Item 8", "TBox_DekuNutBundle"): "Shop_Board_Bundle_03",
             ("KF Shop Item 5", "Item_BombBundle_Small"): "Shop_Board_Bundle_05"}
    mod = patched(patch, game, plan([], shops=[(slots[location], item, 5) for location, item in sales]))
    shown = 0
    for (location, _), sign in sales.items():
        for path, h in slots[location][2]:
            ours, theirs = game.placement(mod[path]), game.placement(game.read(path))
            assert quantity_signs(ours, h) == quantity_signs(theirs, h), (path, h)
            for linked in quantity_signs(ours, h):
                assert actor(ours, linked)["Gyaml"] == sign, (path, h)
                shown += 1
    assert shown == 4, shown


def shop_scenes_whole(patch, game):
    """With a single item in every shop slot, so that every quantity sign under a shuffled shelf leaves its scene,
    nothing in a written scene names an actor of the scene that is not there: no link, group or list of the file."""
    slots = [table_slot(row) for row in remake_table("shops.tsv")]
    mod = patched(patch, game, plan([], shops=[(slot, "TBox_Shield_Hylian", 5) for slot in slots]))
    removed = 0
    for path in {path for _, _, shelves in slots for path, _ in shelves}:
        ours, theirs = game.placement(mod[path]), game.placement(game.read(path))
        present = {a["Hash"][1] for a in ours["Actors"]}
        gone = {a["Hash"][1] for a in theirs["Actors"]} - present
        removed += len(gone)

        def names(node):
            if isinstance(node, dict):
                return [n for value in node.values() for n in names(value)]
            if isinstance(node, list):
                return [n for value in node for n in names(value)]
            return [node[1]] if isinstance(node, tuple) and node[0] == UINT64 else []

        assert not gone & set(names(ours)), (path, sorted(gone & set(names(ours))))
    assert removed > 0, removed


# The shop look's sales by SoH location: every item a seed can put on a shelf, one to a slot, each for 5 rupees.
LOOK_SALES = {
    "Kak Bazaar Item 6": "Item_Longshot", "Kak Bazaar Item 5": "Item_HoverBoot",
    "Kak Potion Shop Item 5": "Item_Gauntlet_Gold", "ZD Shop Item 5": "Item_Boomerang",
    "ZD Shop Item 6": "Item_GlassTruth", "ZD Shop Item 7": "Item_HeavyBoot",
    "Market Potion Shop Item 5": "Item_Shield_Mirror", "Market Bombchu Shop Item 5": "TBox_DekuNutBundle",
    "KF Shop Item 5": "TBox_Rupee_Red", "KF Shop Item 6": "Item_DekuStickBundle_Small",
    "KF Shop Item 7": "TBox_ArrowBundle_Medium", "KF Shop Item 8": "Item_Sword_Kokiri",
    "Market Bazaar Item 5": "Item_BombBundle_Small", "Market Bazaar Item 6": "Item_Hammer",
    "Market Bazaar Item 7": "TBox_Shield_Deku", "Market Bazaar Item 8": "TBox_Rupee_Purple",
    "Market Potion Shop Item 6": "Obj_Heart_Piece", "Market Potion Shop Item 7": "Tbox_MagicJar_Large",
    "Market Potion Shop Item 8": "Item_Gauntlet_Silver", "Market Bombchu Shop Item 6": "TBox_ArrowBundle_Large",
    "Market Bombchu Shop Item 7": "Item_Arrow_Ice", "Market Bombchu Shop Item 8": "TBox_Rupee_Blue",
    "GC Shop Item 5": "TBox_Shield_Hylian", "GC Shop Item 6": "Item_ScrubBusinessSeed",
    "GC Shop Item 7": "TBox_Rupee_Green",
}


def tested_shop_goods_mod(patch, game, mod):
    """The shelves as the game showed them: each item standing on its board at its size, under the quantity sign of
    its count or none, in all eight shops. For the look's plan the patcher writes each scene file the played mod
    holds, each the same to the game."""
    slots = table_slots()
    tested = {path: data for path, data in files(pathlib.Path(mod) / "romfs").items() if path.startswith("Banc/")}
    ours = patched(patch, game, plan([], shops=[(slots[location], item, 5) for location, item in LOOK_SALES.items()]))
    assert sorted(path for path in ours if path.startswith("Banc/")) == sorted(tested), sorted(ours)
    for path, data in tested.items():
        assert_same_file(game, path, ours[path], data)


# The game's goods that the looks put on other shops' shelves, by SoH location, in each played mod.
KEPT_GOODS_LOOKS = {
    "Kaepora Spike - Zora Shop sells a stick, a shield, bombs and bombchus": {
        "ZD Shop Item 3": "Shop_DekuStick", "ZD Shop Item 5": "Shop_Weapon_Shield_Deku",
        "ZD Shop Item 2": "Shop_BombBundle_03", "ZD Shop Item 4": "Shop_BombchuBundle_01"},
    "Kaepora Spike - Kokiri Shop sells the Goron Tunic": {"KF Shop Item 2": "Shop_Armor_Goron"},
}


def tested_kept_goods_mods(patch, game, *mods):
    """The game's goods sold from other shops' shelves as the game showed them: a Deku Stick from the Zora Shop's
    shelf, twice, and the Goron Tunic from the Kokiri Shop's, to a child and to an adult. For each look's plan the
    patcher writes each pack and scene file the played mod holds, each the same to the game, and no game data list,
    so each slot's daily sold count stays as the game has it."""
    slots = table_slots()
    for mod in map(pathlib.Path, mods):
        tested = {path: data for path, data in files(mod / "romfs").items() if path.startswith(("Pack/", "Banc/"))}
        ours = patched(patch, game, plan([], kept_goods=[(slots[location], goods)
                                                         for location, goods in KEPT_GOODS_LOOKS[mod.name].items()]))
        assert sorted(path for path in ours if path.startswith(("Pack/", "Banc/"))) == sorted(tested), sorted(ours)
        assert GAME_DATA_LIST not in ours
        for path, data in tested.items():
            assert_same_file(game, path, ours[path], data)


def shop_table(patch, game):
    rows = remake_table("shops.tsv")
    slots = [table_slot(row) for row in rows]
    mod = patched(patch, game, plan([], shops=[(slot, "TBox_Shield_Hylian", 5) for slot in slots]))
    sold = {}
    for row, (shopkeepers, index, shelves) in zip(rows, slots):
        for keeper, goods_list in shopkeepers:
            path = f"Pack/Actor/{keeper}.pack.zs"
            member = f"Component/ShopParam/{goods_list}.game__component__ShopParam.bgyml"
            assert byml(game.pack(game.read(path))[member])["GoodsList"][index]["Actor"] == goods(row["goods"]), row
            assert byml(game.pack(mod[path])[member])["GoodsList"][index]["Actor"] == goods("Shop_Weapon_Shield_Hylian")
            sold[keeper, index] = row["location"]
        for path, h in shelves:
            assert actor(game.placement(game.read(path)), h)["Gyaml"] == row["goods"], (row["location"], h)
            assert actor(game.placement(mod[path]), h)["Gyaml"] == "Shop_Weapon_Shield_Hylian", (row["location"], h)
    assert len(rows) == 64 and len(sold) == 12 * 8, (len(rows), len(sold))


def a_shuffled_slot_sells_once(patch, game):
    """A shuffled slot sells its item once, whichever shopkeeper stands. Each shopkeeper's copy of a slot that others
    sell too is released only while none of their counts of it is above 0. A kept slot, and a shuffled slot one
    shopkeeper sells, check no gate, and the saves keep the game's layout."""
    kept = "KF Shop Item 2"
    rows = remake_table("shops.tsv")
    mod = patched(patch, game, plan([], shops=[(table_slot(row), "Obj_Heart_Piece", 10)
                                               for row in rows if row["location"] != kept],
                                    kept_goods=[(table_slot(row), row["goods"])
                                                for row in rows if row["location"] == kept]))
    released = {"IsCheckReleaseGameData": (BOOL, 0), "ReleaseGameData": ""}
    gates = {}
    for row in rows:
        shopkeepers, index, _ = table_slot(row)
        for keeper, goods_list in shopkeepers:
            member = f"Component/ShopParam/{goods_list}.game__component__ShopParam.bgyml"
            entry = byml(game.pack(mod[f"Pack/Actor/{keeper}.pack.zs"])[member])["GoodsList"][index]
            release = entry.get("Release", released)
            others = [f"Shop_SoldNum.{other}.{index}" for other, _ in shopkeepers if other != keeper]
            if row["location"] == kept or not others:
                assert release == released, (row["location"], keeper, release)
                continue
            assert release["IsCheckReleaseGameData"] == (BOOL, 1), (row["location"], keeper, release)
            gate = murmur3(release["ReleaseGameData"])
            above_0 = [read for count in others
                       for read in ([(UINT64, 19), (UINT64, murmur3(count))], [(UINT64, 16), (UINT64, 0)])]
            gates[gate] = {"Hash": (UINT, gate), "ResetTypeValue": (INT, 0), "SaveFileIndex": (INT, 0xFFFFFFFF),
                           "Values": above_0 + [[(UINT64, 4)]] * (len(others) - 1) + [[(UINT64, 5)]]}
    # Three Kokiri shopkeepers sell seven shuffled slots, and two Goron and two Zora shopkeepers eight each.
    assert len(gates) == 3 * 7 + 2 * 8 + 2 * 8, len(gates)
    theirs = game.game_data_list(game.read(GAME_DATA_LIST))
    ours = game.game_data_list(mod[GAME_DATA_LIST])
    assert not gates.keys() & {entry["Hash"][1] for table in theirs["Data"].values() for entry in table}
    games = theirs["Data"]["BoolExp"]
    added = ours["Data"]["BoolExp"][len(games):]
    assert ours["Data"]["BoolExp"][:len(games)] == games
    assert len(added) == len(gates) and {entry["Hash"][1]: entry for entry in added} == gates
    assert save_layout(ours) == save_layout(theirs)


def give_table(patch, game, table):
    """Every site of a table of gives, remake/gifts.tsv or remake/rewards.tsv, names the item its row says it gives in
    the game's flow, under an event name no other event of the flow has, and the patcher writes the plan's item there."""
    with open(pathlib.Path(__file__).resolve().parent.parent / "remake" / table, newline="") as f:
        rows = list(csv.DictReader(f, delimiter="\t"))
    mod = patched(patch, game, plan([], event_texts=[(row["flow"], row["event"], row["param"], "Item_Hammer")
                                                     for row in rows]))
    flows = {path: (game.event_flow(game.read(path)), game.event_flow(mod[path])) for path in {r["flow"] for r in rows}}
    for row in rows:
        theirs, ours = flows[row["flow"]]
        assert [event[0] for event in theirs["events"]].count(row["event"]) == 1, row
        assert string_parameter(theirs, row["event"], row["param"])[1] == row["gives"], row
        assert string_parameter(ours, row["event"], row["param"])[1] == "Item_Hammer", row


def scene_casts(game, planned, mod, table):
    """The places of a table of gives, remake/rewards.tsv or remake/gifts.tsv, whose scene casts an item as the actor
    its cast cell names: one that gives an item other than its own and its cast's renames that actor to the item, in
    its plan and in its mod's flow, under the same sub-name, and every other keeps its scene's cast as the game has
    it. Answers what each such place gives, by location."""
    rows = [row for row in remake_table(table) if row["cast"]]
    texts = {(text["flow"], text["event"], text["param"]): text["text"] for text in planned["event_texts"]}
    gives = {row["location"]: texts.get((row["flow"], row["event"], row["param"]), row["item"]) for row in rows}
    scenes = {row["location"]: (row["flow"], row["cast"], row["item"]) for row in rows}
    renamed = {location for location, (_, cast, item) in scenes.items() if gives[location] not in (cast, item)}
    expected = [{"flow": scenes[location][0], "actor": scenes[location][1], "name": gives[location]}
                for location in renamed]
    flows = {flow for flow, _, _ in scenes.values()}
    assert sorted((row for row in planned["cast_names"] if row["flow"] in flows), key=str) == sorted(
        expected, key=str), planned["cast_names"]
    for location, (flow, cast, _) in scenes.items():
        actors = [actor[:2] for actor in game.event_flow(game.read(flow))["actors"]]
        ours = [actor[:2] for actor in game.event_flow(mod[flow] if flow in mod else game.read(flow))["actors"]]
        if location in renamed:
            index = [name for name, _ in actors].index(cast)
            shown = ours[index][0]
            # An item whose own actor has a body is shown by a copy the mod adds (prop-copies).
            if has_body(game.pack(game.read(f"Pack/Actor/{gives[location]}.pack.zs"))):
                assert shown != gives[location] and f"Pack/Actor/{shown}.pack.zs" in mod, (location, shown)
            else:
                assert shown == gives[location], (location, shown)
            actors[index][0] = shown
        assert ours == actors, location
    return gives


def reward_casts(patch, game, seedgen):
    """A reward's scene shows the item its place gives: in a seed's mod, the scene's cast actor that remake/rewards.tsv
    names takes the name of the item placed there, and the Great Deku Tree's farewell ends before the Key Items
    screen, which names the Kokiri Emerald, when it gives anything else. A place that gives its own reward leaves its
    scene as the game has it. Seen in the game by an agent: the Boomerang came down out of the Great Deku Tree's light
    in the Emerald's place."""
    planned = generated_plan(seedgen, "1", {})
    mod = patched(patch, game, planned)
    gives = scene_casts(game, planned, mod, "rewards.tsv")
    # Seed 1 at the defaults: a stone's scene and a sage's give another reward, and Morpha's its own.
    own = {row["location"]: row["item"] for row in remake_table("rewards.tsv")}
    others = {location for location, item in gives.items() if item != own[location]}
    assert {"Queen Gohma", "King Dodongo", "Phantom Ganon"} <= others and "Morpha" not in others, gives
    assert {"flow": DEKU_FAREWELL, "event": "Event156", "next": None} in planned["event_nexts"]
    screen = next(event for event in game.event_flow(mod[DEKU_FAREWELL])["events"] if event[0] == "Event156")
    assert struct.unpack_from("<H", screen[1], 2)[0] == 0xFFFF


def reward_cast_poses(patch, game):
    """A scene that binds its cast to a locator and plays nothing on it holds a renamed cast up as the game holds up an
    item it hands over: after each bind, the item plays its own Rotate_GetDemo, with the parameters of Zelda's scene
    in the Temple of Time, which binds the Light Arrows and plays theirs (read). The pose brings an item drawn far above
    its origin, as the Golden Gauntlets and the Lens of Truth are, to the place (seen by an agent: the Lens in Phantom
    Ganon's scene, the Silver Gauntlets in Rauru's). A stone, a medallion, a song and an ocarina have no such pose, as
    their ActorInfo rows list no animation, so they stay as the bind shows them. So does a cast that its scene
    animates: Ruto's scene binds the Zora Sapphire and plays its own animation on it."""
    rows = {row["location"]: row for row in remake_table("rewards.tsv")}
    casts = [("Phantom Ganon", "Item_Gauntlet_Gold", True), ("Gift from Rauru", "Item_GlassTruth", True),
             ("Volvagia", "Item_Medal_Light", False), ("Morpha", "Item_Ocarina_Time", False),
             ("Twinrova", "Item_Melody_SunSong", False), ("Barinade", "Item_Boomerang", False)]
    mod = patched(patch, game, plan([], cast_names=[(rows[place]["flow"], rows[place]["cast"], item)
                                                    for place, item, _ in casts]))
    rotate = next(event for event in game.event_flow(game.read(ZELDAS_ARROWS[0]))["events"]
                  if event[0] == ZELDAS_ARROWS[1])
    for place, item, posed in casts:
        row = rows[place]
        theirs, ours = game.event_flow(game.read(row["flow"])), game.event_flow(mod[row["flow"]])
        cast = [actor[0] for actor in theirs["actors"]].index(row["cast"])
        actions = theirs["actors"][cast][5]
        assert [actor[0] for actor in ours["actors"]] == [item if i == cast else actor[0]
                                                          for i, actor in enumerate(theirs["actors"])], place
        assert ours["actors"][cast][5] == actions + (["EventPlayAS"] if posed else []), place
        if not posed:
            assert ours["events"] == theirs["events"], place
            continue
        binds = [i for i, event in enumerate(theirs["events"])
                 if event[1][0] == 0 and struct.unpack_from("<HH", event[1], 4) == (cast, actions.index(
                     "EventTriggerModelBind"))]
        count = len(theirs["events"])
        assert len(binds) == 1 and len(ours["events"]) == count + 1, place
        bind, played = binds[0], ours["events"][count]
        assert ours["events"][bind][1] == theirs["events"][bind][1][:2] + struct.pack("<H", count) + \
            theirs["events"][bind][1][4:], place
        ended = struct.unpack_from("<H", theirs["events"][bind][1], 2)[0]
        assert played[1] == rotate[1][:2] + struct.pack("<HHH", ended, cast, len(actions)), place
        assert played[2] == rotate[2], place
        assert [event for i, event in enumerate(ours["events"][:count]) if i != bind] == \
            [event for i, event in enumerate(theirs["events"]) if i != bind], place


def gift_casts(patch, game, seedgen):
    """A gift's scene shows the item its place gives, as a reward's does: in a seed's mod, the scene's cast actor that
    remake/gifts.tsv names takes the name of the item placed there, and a place that gives its own gift leaves its
    scene's cast as the game has it."""
    planned = generated_plan(seedgen, "1", {})
    mod = patched(patch, game, planned)
    gives = scene_casts(game, planned, mod, "gifts.tsv")
    # Seed 1 at the defaults: the Lost Woods target, Zelda's scene in the Temple of Time, Darunia's dance and Biggoron
    # give other items, and Saria and Zelda in the courtyard, whose groups are not ticked, their own.
    assert gives == {"LW Target in Woods": "Obj_Heart_Piece", "LW Gift From Saria": "Item_Ocarina_Fairy",
                     "Market ToT Light Arrow Cutscene": "TBox_Rupee_Red", "HC Zeldas Letter": "Item_ZeldaLetter",
                     "DMT Trade Claim Check": "TBox_Rupee_Blue", "GC Darunias Joy": "Obj_Heart_Piece"}, gives
    # The target shows its renamed medium bag to every Link: both cases of its bag's query go to that bag's branch.
    assert {"flow": LOST_WOODS_TARGET, "event": "Event38", "next": "Event35"} in planned["event_nexts"]

    def target_cases(mod):
        flow = game.event_flow(mod[LOST_WOODS_TARGET])
        names = [event[0] for event in flow["events"]]
        query = flow["events"][names.index("Event38")]
        return [names[struct.unpack_from("<IH", query[3], 8 * case)[1]] for case in range(2)]

    assert target_cases(mod) == ["Event35"] * 2
    # Default seed 21 puts the target's own large bag there, which it gives to every Link, so both cases go to the
    # large bag's branch.
    planned = generated_plan(seedgen, "21", {})
    mod = patched(patch, game, planned)
    gives = scene_casts(game, planned, mod, "gifts.tsv")
    assert gives["LW Target in Woods"] == "Item_BulletBag_Large", gives
    assert {"flow": LOST_WOODS_TARGET, "event": "Event38", "next": "Event18"} in planned["event_nexts"]
    assert target_cases(mod) == ["Event18"] * 2
    # A started gift's place gives the junk that stands for it in the pool, and its scene still casts the gift: with the
    # Fairy Ocarina started, seed 7 puts a Red Rupee at Saria's place, which her window shows.
    planned = generated_plan(seedgen, "7", {"Gifts": ["Ocarinas"], "Start with": ["Fairy Ocarina"]})
    gives = scene_casts(game, planned, patched(patch, game, planned), "gifts.tsv")
    assert gives["LW Gift From Saria"] == "TBox_Rupee_Red", gives
    # Zelda's courtyard scene gives through the get flow's entry for her letter, which takes the letter offstage as
    # Link's own is shown by finding the actor of its name. With "Zelda's Letter" ticked, seed 4 puts a Purple Rupee
    # there, and that actor is renamed with her cast, so it finds her renamed cast.
    planned = generated_plan(seedgen, "4", {"Gifts": ["Zelda's Letter"]})
    courtyard = next(row for row in remake_table("gifts.tsv") if row["location"] == "HC Zeldas Letter")
    assert {"flow": courtyard["flow"], "event": courtyard["event"], "param": courtyard["param"],
            "text": "TBox_Rupee_Purple"} in planned["event_texts"]
    assert {"flow": GET_IN_EVENT, "actor": "Item_ZeldaLetter", "name": "TBox_Rupee_Purple"} in planned["cast_names"]
    mod = patched(patch, game, planned)
    flow = game.event_flow(mod[GET_IN_EVENT])
    names = [event[0] for event in flow["events"]]
    letter = flow["events"][names.index("Event335")]
    assert flow["actors"][struct.unpack_from("<H", letter[1], 4)[0]][:2] == ["TBox_Rupee_Purple", ""]
    # With maps and compasses anywhere, such a gift may give a map or a compass named for its dungeon, an actor only the
    # mod has: seed 7 with every gift group and the rewards shuffled puts the Water Temple's compass at Darunia's dance.
    # His scene casts that copy.
    darunia = next(row for row in remake_table("gifts.tsv") if row["location"] == "GC Darunias Joy")
    compass = "Compass_WaterTemple"
    planned = plan([], cast_names=[(darunia["flow"], darunia["cast"], compass)])
    planned["dungeon_item_copies"] = [compass]
    mod = patched(patch, game, planned)
    assert compass in [actor[0] for actor in game.event_flow(mod[darunia["flow"]])["actors"]]


def has_body(pack):
    """Whether an actor's pack holds a rigid body, which Link or the world can meet."""
    return any(member.startswith("Phive/RigidBodyEntityParam/") for member in pack)


def prop_copies(patch, game):
    """A scene's cast renamed for an item whose own actor has a body becomes a copy that only shows the item: its name,
    model, animations and hold-up pose, and no body. Seen with the Piece of Heart's own actor in Zelda's courtyard
    scene: Link stuck on something he could not see. One copy serves every scene that shows the item, a gift's and a
    reward's. Every item a seed can place whose pack holds a body gets one, and an item with no body keeps its own
    actor and adds none."""
    heart = "Obj_Heart_Piece"
    darunia = "Event/EventFlow/Dm_Goron_0030.bfevfl.zs"
    casts = {row["flow"]: row["cast"] for table in ("rewards.tsv", "gifts.tsv") for row in remake_table(table)
             if row["cast"]}
    bodied = sorted(item for item in {row["remake_item"] for row in remake_table("items.tsv")}
                    if has_body(game.pack(game.read(f"Pack/Actor/{item}.pack.zs"))))
    others = [item for item in bodied if item != heart]
    # A place never shows its own item under another name, so no scene that casts one of them takes one.
    free = sorted(flow for flow, cast in casts.items() if flow not in (darunia, DEKU_FAREWELL) and cast not in bodied)
    shown = {darunia: heart, DEKU_FAREWELL: heart} | dict(zip(free, others))
    assert heart in bodied and len(shown) == len(bodied) + 1, (bodied, shown)

    def renamed(mod, flow):
        index = [actor[0] for actor in game.event_flow(game.read(flow))["actors"]].index(casts[flow])
        return game.event_flow(mod[flow])["actors"][index][0]

    mod = patched(patch, game, plan([], cast_names=[(flow, casts[flow], item) for flow, item in shown.items()]))
    copies = {flow: renamed(mod, flow) for flow in shown}
    assert all(copy != shown[flow] and len(copy) <= 31 for flow, copy in copies.items()), copies
    assert copies[darunia] == copies[DEKU_FAREWELL]
    rows = {row["__RowId"]: row for row in byml(zstd.decompress(mod[ACTOR_INFO]))}
    posed = set()
    for flow, item in shown.items():
        copy = copies[flow]
        # A cast its scene binds and plays nothing on takes the hold-up pose, and the copy is the actor that plays it.
        theirs = next(actor for actor in game.event_flow(game.read(flow))["actors"] if actor[0] == casts[flow])
        ours = next(actor for actor in game.event_flow(mod[flow])["actors"] if actor[0] == copy)
        actions = theirs[5]
        if "EventTriggerModelBind" in actions and "EventPlayAS" not in actions and "AnimationResources" in rows[item]:
            posed.add(flow)
        assert ours[5] == actions + (["EventPlayAS"] if flow in posed else []), (flow, item)
        pack = game.pack(mod[f"Pack/Actor/{copy}.pack.zs"])
        assert not has_body(pack), copy
        components = byml(pack[f"Actor/{copy}.engine__actor__ActorParam.bgyml"])["Components"]
        own = game.pack(game.read(f"Pack/Actor/{item}.pack.zs"))
        own_components = byml(own[f"Actor/{item}.engine__actor__ActorParam.bgyml"]).get("Components", {})
        for key in ("ActorNameRef", "ModelInfoRef", "AnimationRef", "ASRef", "ASInfoRef"):
            if key in own_components:
                assert components[key] == own_components[key], (item, key)
        for key in ("FmdbName", "ModelProjectName", "AnimationResources"):
            assert rows[copy].get(key) == rows[item].get(key), (item, key)
    assert posed, shown

    plain = patched(patch, game, plan([], cast_names=[(darunia, casts[darunia], "Item_Boomerang")]))
    assert not has_body(game.pack(game.read("Pack/Actor/Item_Boomerang.pack.zs")))
    assert renamed(plain, darunia) == "Item_Boomerang"
    assert sorted(plain) == [darunia], sorted(plain)


def clipped_scenes(game):
    """The places of remake/rewards.tsv and remake/gifts.tsv whose scene plays clips of its own on its cast, by
    location: their row. Such a cast's UseEventAS names a file of the scene's animation set under Work/, and every other
    cast's names none (read from the game's flows)."""
    def plays_clips(row):
        actor = next(a for a in game.event_flow(game.read(row["flow"]))["actors"] if a[0] == row["cast"])
        (names, values) = actor[3]
        params = dict(zip((name for _, name in names[1:]), values))
        return params.get("UseEventAS", [5, ""])[1].startswith("Work/")

    return {row["location"]: row for table in ("rewards.tsv", "gifts.tsv") for row in remake_table(table)
            if row["cast"] and plays_clips(row)}


def bones_of(model):
    skeleton = model.u64(model.u64(0x28) + 0x18)
    bones = []
    for i in range(model.u16(skeleton + 0x38)):
        at = model.u64(skeleton + 0x10) + 0x58 * i
        bones.append({"values": range(at + 0x2C, at + 0x58), "name": model.string(model.u64(at)),
                      "parent": struct.unpack_from("<h", model.data, at + 0x22)[0], "flags": model.u32(at + 0x2C),
                      "S": model.floats(at + 0x30, 3), "R": model.floats(at + 0x3C, 4), "T": model.floats(at + 0x4C, 3)})
    return bones


def middle(points):
    return [(min(p[k] for p in points) + max(p[k] for p in points)) / 2 for k in range(3)]


def hold_up_pose(game, row):
    """The item's hold-up pose, as Rotate_GetDemo plays it: Pose_GetDemo of its animations, or else Pose_Common (read
    from the items' animation set, which names both; which one it takes first is inferred)."""
    from shop_goods import Bfres
    poses = {}
    for resource in row.get("AnimationResources", []):
        path = f"Model/{resource['ModelProjectName']}.anim.bfres.zs"
        if path in game.files:
            poses = Bfres(zstd.decompress(game.read(path), zstd_dict=game.zs_dictionary)).poses() | poses
    return poses.get("Pose_GetDemo", poses.get("Pose_Common"))


def model_path(row):
    return f"Model/{row['ModelProjectName']}.{row['FmdbName']}.bfres.zs"


def held_copies(patch, game):
    """A Spiritual Stone's scene plays its own clips on its cast, which move only the model's Root and Skl_Root bones
    (read), so a cast shows there as its model rests. The five items that rest far from Skl_Root (measured) were out of
    the close-up at the hold-up in Ruto's scene (seen by an agent). There the scene casts a copy that only shows the
    item and whose model rests in its hold-up pose: the item's model with only its bones' rest values changed, which
    drawn with Root and Skl_Root at rest is the item as its hold-up pose draws it about its origin. A song's actor names
    no animation, and its note stayed where King Dodongo's scene made it (seen by an agent); there the scene casts a
    copy animated as the rupee the note is drawn on. A gift's scene that plays its own clips does the same (Darunia's
    bracelet). Each new file is within the game's size table rule for its folder. An item that rests at its root keeps
    its own actor, and so does any item in a scene that plays the item's own hold-up pose; the mod then holds only the
    scenes' flows."""
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    from shop_goods import Bfres, posed_points
    scenes = clipped_scenes(game)
    ruto, dodongo = scenes["Barinade"], scenes["King Dodongo"]
    game_rows = {row["__RowId"]: row for row in byml(zstd.decompress(game.read(ACTOR_INFO)))}
    game_sizes = dict(read_size_table(zstd.decompress(game.read(SIZE_TABLE)))[1])

    def gives(*shown):
        return plan([], event_texts=[(row["flow"], row["event"], row["param"], item) for row, item in shown],
                    cast_names=[(row["flow"], row["cast"], item) for row, item in shown])

    def cast_of(mod, row):
        index = [actor[0] for actor in game.event_flow(game.read(row["flow"]))["actors"]].index(row["cast"])
        return game.event_flow(mod[row["flow"]])["actors"][index][0]

    def copy_of(mod, row, item):
        """The copy the scene casts for the item: a new actor with no body that names the item, its pack on the
        size table's rule. Answers its name, its pack and the mod's ActorInfo rows."""
        copy = cast_of(mod, row)
        assert copy not in (item, row["cast"]) and len(copy) <= 31, copy
        path = f"Pack/Actor/{copy}.pack.zs"
        pack = game.pack(mod[path])
        sizes = dict(read_size_table(zstd.decompress(mod[SIZE_TABLE]))[1])
        size = len(zstd.decompress(mod[path], zstd_dict=game.pack_dictionary))
        assert sizes[size_key(path)] == load_size(size, PACK_OVERHEAD), copy
        assert not has_body(pack), copy
        components = resolved(pack, f"Actor/{copy}.engine__actor__ActorParam.bgyml")["Components"]
        own = game.pack(game.read(f"Pack/Actor/{item}.pack.zs"))
        own_components = resolved(own, f"Actor/{item}.engine__actor__ActorParam.bgyml")["Components"]
        assert components["ActorNameRef"] == own_components["ActorNameRef"], copy
        return copy, components, pack, {row["__RowId"]: row for row in byml(zstd.decompress(mod[ACTOR_INFO]))}

    at_rest = {"S": [1, 1, 1], "R": [0, 0, 0, 1], "T": [0, 0, 0]}
    for item in HELD_ITEMS:
        mod = patched(patch, game, gives((ruto, item)))
        held, components, pack, rows = copy_of(mod, ruto, item)
        # The copy names a model of its own, made from the item's.
        own_row = game_rows[item]
        info = resolved(pack, components["ModelInfoRef"].lstrip("?"))
        named = {"FmdbName": own_row["FmdbName"], "ModelProjectName": held}
        assert {key: info[key] for key in named} == {key: rows[held][key] for key in named} == named, item
        assert rows[held]["AnimationResources"] == own_row["AnimationResources"], item
        path, own_path = model_path(rows[held]), model_path(own_row)
        sizes = dict(read_size_table(zstd.decompress(mod[SIZE_TABLE]))[1])
        assert sizes[size_key(path)] == game_sizes[size_key(own_path)], item
        ours = zstd.decompress(mod[path], zstd_dict=game.zs_dictionary)
        theirs = zstd.decompress(game.read(own_path), zstd_dict=game.zs_dictionary)
        assert len(ours) == len(theirs), item
        model, bones = Bfres(theirs), bones_of(Bfres(theirs))
        changed = [i for i in range(len(ours)) if ours[i] != theirs[i]]
        assert changed and all(any(i in b["values"] for b in bones) for i in changed), item
        # posed_points skins with the bind of the model it is given, so the item's own model, drawn by the copy's rest
        # values, skins as the game skins the copy, which keeps the item's inverse bind matrices.
        rest = {b["name"]: {key: b[key] for key in ("S", "R", "T", "flags")} for b in bones_of(Bfres(ours))}
        rest |= {"Root": at_rest, "Skl_Root": at_rest}
        drawn, posed = posed_points(model, rest, {}), posed_points(model, hold_up_pose(game, own_row), {})
        assert max(abs(a - b) for p, q in zip(drawn, posed, strict=True) for a, b in zip(p, q)) < 1e-3, item
        assert math.dist(middle(posed), [0, 0, 0]) < 0.1, (item, middle(posed))

    song, rupee = "Item_Melody_SunSong", "TBox_Rupee_Green"
    mod = patched(patch, game, gives((dodongo, song)))
    noted, components, _, rows = copy_of(mod, dodongo, song)
    rupee_components = resolved(game.pack(game.read(f"Pack/Actor/{rupee}.pack.zs")),
                                f"Actor/{rupee}.engine__actor__ActorParam.bgyml")["Components"]
    assert components["AnimationRef"] == rupee_components["AnimationRef"]
    assert rows[noted]["AnimationResources"] == rows[rupee]["AnimationResources"]

    boots = "Item_HeavyBoot"
    copy_of(patched(patch, game, gives((scenes["GC Darunias Joy"], boots))), scenes["GC Darunias Joy"], boots)

    temple = next(row for row in remake_table("gifts.tsv") if row["location"] == "Market ToT Light Arrow Cutscene")
    shown = ((ruto, "Item_Boomerang"), (temple, "Item_GlassTruth"))
    plain = patched(patch, game, gives(*shown))
    assert [cast_of(plain, row) for row, _ in shown] == [item for _, item in shown]
    assert sorted(plain) == sorted(row["flow"] for row, _ in shown), sorted(plain)


HELD_ITEMS = ["Item_Gauntlet_Gold", "Item_Gauntlet_Silver", "Item_GlassTruth", "Item_HeavyBoot", "Item_HoverBoot"]


def held_copy_items(patch, game):
    """Which items a scene that plays its own clips on its cast shows by a copy, for every item a seed can place: a held copy for an item whose model, drawn at rest, has its middle more than 0.28 m from its Skl_Root bone,
    half the height a stone's close-up shows (measured; read apart from the patcher, from every vertex); a copy that
    only shows for a song and for an item whose actor has a body; and the item's own actor for every other. The first
    are the five pinned here."""
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    from shop_goods import Bfres, posed_points, world_matrices
    scenes = list(clipped_scenes(game).values())
    assert sorted(row["location"] for row in scenes) == ["Barinade", "GC Darunias Joy", "HC Zeldas Letter", "King Dodongo",
                                                         "LW Target in Woods", "Queen Gohma"], scenes
    rows = {row["__RowId"]: row for row in byml(zstd.decompress(game.read(ACTOR_INFO)))}
    items = sorted({row["remake_item"] for row in remake_table("items.tsv")})

    def rest_offset(item):
        model = Bfres(zstd.decompress(game.read(model_path(rows[item])), zstd_dict=game.zs_dictionary))
        bones = bones_of(model)
        root = world_matrices(bones, {}, True)[[b["name"] for b in bones].index("Skl_Root")]
        return math.dist(middle(posed_points(model, {}, {})), [root[k][3] for k in range(3)])

    offsets = {item: rest_offset(item) for item in items}
    expected = {item: "held" if offsets[item] > 0.28 else "copy" if item.startswith("Item_Melody_") or has_body(
        game.pack(game.read(f"Pack/Actor/{item}.pack.zs"))) else "own" for item in items}
    assert sorted(item for item, kind in expected.items() if kind == "held") == HELD_ITEMS, offsets
    # The patcher reads each model's bounds and this test every vertex; no item lies within 0.05 m of the line, so both
    # readings put each item on the same side of it.
    assert all(abs(offset - 0.28) > 0.05 for offset in offsets.values()), offsets

    shown = {}
    left = list(items)
    while left:
        batch = []
        for row in scenes:
            names = [actor[0] for actor in game.event_flow(game.read(row["flow"]))["actors"]]
            item = next((item for item in left if item not in names), None)
            if item is not None:
                left.remove(item)
                batch.append((row, item))
        assert batch, left
        mod = patched(patch, game, plan([], event_texts=[(r["flow"], r["event"], r["param"], i) for r, i in batch],
                                        cast_names=[(r["flow"], r["cast"], i) for r, i in batch]))
        mod_rows = {row["__RowId"]: row for row in byml(zstd.decompress(mod[ACTOR_INFO]))} if ACTOR_INFO in mod else {}
        for row, item in batch:
            index = [actor[0] for actor in game.event_flow(game.read(row["flow"]))["actors"]].index(row["cast"])
            cast = game.event_flow(mod[row["flow"]])["actors"][index][0]
            shown[item] = "own" if cast == item else "held" if mod_rows[cast]["ModelProjectName"] == cast else "copy"
    assert shown == expected, {item: (shown[item], expected[item]) for item in items if shown[item] != expected[item]}


def skulltula_table(patch, game):
    with open(pathlib.Path(__file__).resolve().parent.parent / "remake" / "skulltulas.tsv", newline="") as f:
        rows = list(csv.DictReader(f, delimiter="\t"))
    planned = [(int(row["hash"]), row["files"].split(","), "Item_Boomerang") for row in rows]
    mod = patched(patch, game, plan([], skulltulas=planned))
    for h, paths, _ in planned:
        for path in paths:
            ours, theirs = actor(game.placement(mod[path]), h), actor(game.placement(game.read(path)), h)
            assert theirs["Gyaml"] == "Enemy_Skulltula_Gold", (path, h)
            assert ours["Dynamic"]["Drop__DropActor"] == "Obj_Token_Gold_Item_Boomerang", (path, h)
    assert len(rows) == 100 and len({h for h, _, _ in planned}) == 100, len(rows)


def song_table(patch, game):
    """Every place of remake/songs.tsv teaching the next row's song, as a plan of the generator's asks: read apart from
    the patcher, each lesson's flow is the game's with the melody types, the line and the gift of that song, and the
    gift of the Sun's Song, which has a flow of its own, names it too. A melody type is an integer, the rest are
    strings."""
    with open(pathlib.Path(__file__).resolve().parent.parent / "remake" / "songs.tsv", newline="") as f:
        rows = list(csv.DictReader(f, delimiter="\t"))
    texts, numbers, expected = [], [], {}

    def flow(path):
        if path not in expected:
            expected[path] = game.event_flow(game.read(path))
        return expected[path]

    for place, song in zip(rows, rows[1:] + rows[:1]):
        for event in place["examples"].split(","):
            texts.append((place["lesson"], event, "MessageId", song["line"]))
            assert string_parameter(flow(place["lesson"]), event, "MessageId")[1] == place["line"], place["location"]
            string_parameter(flow(place["lesson"]), event, "MessageId")[1] = song["line"]
        for event in place["examples"].split(",") + place["follows"].split(","):
            numbers.append((place["lesson"], event, "MelodyType", int(song["melody"])))
            set_number(flow(place["lesson"]), (place["lesson"], event, "MelodyType"), int(place["melody"]),
                       int(song["melody"]))
        path, event = place["gift"].split(":")
        texts.append((path, event, "ActorName", song["song"]))
        give(flow(path), (path, event, "ActorName"), place["song"], song["song"])
    mod = patched(patch, game, plan([], event_texts=texts, event_numbers=numbers))
    assert sorted(set(mod) - {SIZE_TABLE}) == sorted(expected), sorted(mod)
    for path, parsed in expected.items():
        assert game.event_flow(mod[path]) == parsed, path
    assert len(rows) == 12 and len(numbers) == 26, (len(rows), len(numbers))


def tested_new_actor_mod(patch, game, romfs):
    """A slot that sells the Megaton Hammer adds the goods actor the game showed and sold: its pack, its rows in the
    three actor tables and their size table entries are the tested mod's."""
    romfs = pathlib.Path(romfs)
    mod = patched(patch, game, plan([], shops=[(GORON_TUNIC_SLOT, "Item_Hammer", 9)]))
    pack = "Pack/Actor/Shop_Item_Hammer.pack.zs"
    assert zstd.decompress(mod[pack], zstd_dict=game.pack_dictionary) == \
        zstd.decompress((romfs / pack).read_bytes(), zstd_dict=game.pack_dictionary)
    assert_same_frame_header(mod[pack], game.read("Pack/Actor/Shop_Armor_Zora.pack.zs"))
    for path in (ACTOR_INFO, GAME_ACTOR_INFO):
        assert zstd.decompress(mod[path]) == zstd.decompress((romfs / path).read_bytes()), path
    pouch = zstd.decompress(mod[POUCH_ACTOR_INFO])
    assert byml(pouch) == with_containers(byml(zstd.decompress((romfs / POUCH_ACTOR_INFO).read_bytes())))
    ours = dict(read_size_table(zstd.decompress(mod[SIZE_TABLE]))[1])
    theirs = dict(read_size_table(zstd.decompress((romfs / SIZE_TABLE).read_bytes()))[1])
    for path in (pack, ACTOR_INFO, GAME_ACTOR_INFO):
        assert ours[size_key(path)] == theirs[size_key(path)], path
    assert ours[size_key(POUCH_ACTOR_INFO)] == max(theirs[size_key(POUCH_ACTOR_INFO)], load_size(len(pouch)))


def decompressed(game, data):
    dictionary_id = zstd.get_frame_info(data).dictionary_id
    if not dictionary_id:
        return zstd.decompress(data)
    dictionary = next(d for d in (game.dictionary, game.zs_dictionary, game.pack_dictionary)
                      if d.dict_id == dictionary_id)
    return zstd.decompress(data, zstd_dict=dictionary)


def tested_skulltula_mod(patch, game, romfs):
    """The Dodongo's Cavern side room skulltula, planned to give the Boomerang, gives the files of the mod the game
    showed: the skulltula dropped a token that gave the Boomerang, and stayed away after a reload. The cavern's
    placement is that mod's with the Lizalfos every mod places there. The copy's pack and its ActorInfo row show the
    Boomerang's model where that mod's showed the token's, which skulltulas checks."""
    tested = files(pathlib.Path(romfs))
    mod = patched(patch, game, plan([], skulltulas=[(*SIDE_ROOM_SKULLTULA, "Item_Boomerang")]))
    copy = f"Pack/Actor/{TOKEN}_Item_Boomerang.pack.zs"
    assert_as_the_game_ran(game, mod, tested, rebuilt=[DODONGO_STATIC, copy, ACTOR_INFO])
    expected = with_lizalfos_standing(game.placement(tested[DODONGO_STATIC]))
    assert game.placement(mod[DODONGO_STATIC]) == expected


def assert_as_the_game_ran(game, mod, tested, rebuilt=()):
    """The mod's files are those of a mod the game ran with the game's own rows for the weapons: the same files and
    frames, the pouch table with the weapons' rows changed, and its size table entry raised to fit. A rebuilt file is
    the caller's to check, and its size table entry is the game's raised to fit it, as for every file the patcher
    writes."""
    assert sorted(mod) == sorted(tested), (sorted(mod), sorted(tested))
    for path, data in tested.items():
        assert_same_frame_header(mod[path], data)
    mod, tested = dict(mod), dict(tested)
    pouch = zstd.decompress(mod.pop(POUCH_ACTOR_INFO))
    assert byml(pouch) == with_containers(byml(zstd.decompress(tested.pop(POUCH_ACTOR_INFO))))
    header, entries, names = read_size_table(zstd.decompress(tested.pop(SIZE_TABLE)))
    entries = dict(entries)
    pouch_key = size_key(POUCH_ACTOR_INFO)
    entries[pouch_key] = max(entries[pouch_key], load_size(len(pouch)))
    game_entries = dict(read_size_table(zstd.decompress(game.read(SIZE_TABLE)))[1])
    for path in rebuilt:
        tested.pop(path)
        overhead = ACTOR_INFO_OVERHEAD if path == ACTOR_INFO else PACK_OVERHEAD if path.startswith("Pack/") else 264
        size = load_size(len(decompressed(game, mod.pop(path))), overhead)
        entries[size_key(path)] = max(game_entries.get(size_key(path), 0), size)
    assert read_size_table(zstd.decompress(mod.pop(SIZE_TABLE))) == (header, list(entries.items()), names)
    for path, data in tested.items():
        assert decompressed(game, mod[path]) == decompressed(game, data), path


def in_key_order(node):
    """A parsed BYML value with each dict in key order, as the game's dicts are, so an added value takes its place."""
    if isinstance(node, dict):
        return {key: in_key_order(node[key]) for key in sorted(node)}
    return [in_key_order(item) for item in node] if isinstance(node, list) else node


def parent_chain(files, member):
    chain = []
    while member in files:
        chain.append(member)
        member = work_member(byml(files[member]).get("$parent", ""))
    return chain


def assert_token_copy(game, mod, item, copy):
    """The copy is the token's drop showing the item alone: the item's model, posed by the item's animations, without
    the token's effect link, which draws its golden ring and glow, and the token's pack in all else, with the token's
    pick-up in a pouch content that gives the item."""
    token = game.pack(game.read(f"Pack/Actor/{TOKEN}.pack.zs"))
    ours = game.pack(mod[f"Pack/Actor/{copy}.pack.zs"])
    theirs = game.pack(game.read(f"Pack/Actor/{item}.pack.zs"))
    token_param = f"Actor/{TOKEN}.engine__actor__ActorParam.bgyml"
    token_pouch = f"Component/PouchContentParam/{TOKEN}.game__component__PouchContentParam.bgyml"
    param = f"Actor/{copy}.engine__actor__ActorParam.bgyml"
    pouch = f"Component/PouchContentParam/{copy}.game__component__PouchContentParam.bgyml"
    own = resolved(theirs, f"Actor/{item}.engine__actor__ActorParam.bgyml")["Components"]
    shown_by = ("ModelInfoRef", "AnimationRef")
    token_own = {byml(token[token_param])["Components"][ref].lstrip("?") for ref in (*shown_by, "ELinkRef")}
    chain = [member for ref in ("PouchContentRef", *shown_by) for member in parent_chain(theirs, own[ref].lstrip("?"))]
    kept = token.keys() - {token_param, token_pouch, *token_own}
    assert ours.keys() == kept | {param, pouch, *chain}, (item, sorted(ours.keys() ^ token.keys()))
    assert all(ours[name] == token[name] for name in kept) and all(ours[name] == theirs[name] for name in chain), item

    expected = byml(token[token_param])
    expected["Components"] |= {ref: own[ref] for ref in ("ActorNameRef", *shown_by)} | {"PouchContentRef": f"?{pouch}"}
    del expected["Components"]["ELinkRef"]
    assert byml(ours[param]) == expected, item
    picked_up = ("DefaultAutoGet", "GetDemoOffsetPos", "IsPickedUpEmitXlinkKey", "PickedUpEmitXlinkKey",
                 "PlayGetEventManyTimes")
    gives = ("PouchActor", "BundleActor", "BundleActorNum", "IsBundle")
    item_pouch = resolved(theirs, own["PouchContentRef"].lstrip("?"))
    copy_pouch = resolved(ours, pouch)
    assert {key: copy_pouch[key] for key in picked_up} == {key: byml(token[token_pouch])[key] for key in picked_up}
    gives_itself = "PouchActor" not in item_pouch and "BundleActor" not in item_pouch
    assert {key: copy_pouch.get(key) for key in gives} == \
        {key: item_pouch.get(key) for key in gives} | ({"PouchActor": goods(item)} if gives_itself else {}), item


def tested_pickup_mod(patch, game, romfs):
    """The Lon Lon Ranch heart piece, planned to give the Mirror Shield, gives the files of the mod the game showed:
    the Mirror Shield lay at the spot, Link took it by touch and got it, and the spot stayed empty after a reload. That
    mod's copy has neither PlayGetEventManyTimes in its pouch content nor a body of its own with the spot moved to
    match, which copies-play-every-get and loose-item-heights check."""
    tested = files(pathlib.Path(romfs))
    mod = patched(patch, game, plan([], loose_items=[(*LON_LON_HEART_PIECE, "Item_Shield_Mirror")]))
    copy = "Obj_PickupShield_Item_Shield_Mirror"
    pack = f"Pack/Actor/{copy}.pack.zs"
    param = f"Actor/{copy}.engine__actor__ActorParam.bgyml"
    pouch = f"Component/PouchContentParam/{copy}.game__component__PouchContentParam.bgyml"
    ours, theirs = game.pack(mod[pack]), game.pack(tested[pack])
    for members in (ours, theirs):
        for member in body_members(members, copy):
            members.pop(member)
    ours_param, theirs_param = byml(ours.pop(param)), byml(theirs.pop(param))
    theirs_param["Components"]["PhysicsRef"] = ours_param["Components"]["PhysicsRef"]
    assert ours_param == theirs_param
    assert byml(ours.pop(pouch)) | {"PlayGetEventManyTimes": (BOOL, 1)} == \
        byml(theirs.pop(pouch)) | {"PlayGetEventManyTimes": (BOOL, 1)}
    assert ours == theirs
    h, (path,) = LON_LON_HEART_PIECE
    spot, tested_spot = game.placement(mod[path]), game.placement(tested[path])
    actor(tested_spot, h)["Translate"] = actor(spot, h)["Translate"]
    assert spot == tested_spot
    assert_as_the_game_ran(game, mod, tested, rebuilt=[pack, path])


def body_members(files, name):
    """The members that make an actor's body: its physics parameters, its controller set and its shapes."""
    physics = resolved(files, f"Actor/{name}.engine__actor__ActorParam.bgyml")["Components"]["PhysicsRef"].lstrip("?")
    controllers = work_member(byml(files[physics])["ControllerSetPath"])
    shapes = [work_member(shape["FilePath"]) for shape in byml(files[controllers])["ShapeNamePathAry"]]
    return [physics, controllers, *shapes]


def work_member(path):
    """The pack member a Work path names: Work/Phive/X.gyml is Phive/X.bgyml."""
    return path.removeprefix("Work/").removesuffix(".gyml") + ".bgyml"


def heights(shape):
    """Each height a shape gives over its body's origin, in meters: its spheres' and cylinders' lowest and highest
    points, and the center and bounds it lists."""
    def y(point):
        return as_float(point["Y"])
    spheres = [y(s["Center"]) + side * as_float(s["Radius"]) for s in shape.get("Sphere", []) for side in (-1, 1)]
    cylinders = [y(c[end]) for c in shape.get("Cylinder", []) for end in ("CenterA", "CenterB")]
    return spheres + cylinders + [y(shape["AutoCalc"][key]) for key in ("Center", "Min", "Max")]


def shapes(files, name):
    """The shapes of an actor's body, by their names in its controller set."""
    _, controllers, *_ = body_members(files, name)
    return {shape["Name"]: byml(files[work_member(shape["FilePath"])])
            for shape in byml(files[controllers])["ShapeNamePathAry"]}


def loose_item_heights(patch, game):
    """A copy's body lies under its model as the Hylian Shield pickup's lies under a model whose lowest point is its
    origin: each shape sinks into its body by how far the model reaches under its origin, and the spot rises by as much,
    so the body starts where the pickup's would. With the pickup's own body, two copies were seen sunk into the floor:
    the dungeon map, whose model reaches 213 mm under its origin, and the Gold Skulltula Token, 193 mm. Two were seen
    lying well: the small key, 3 mm, and the compass, 33 mm. Only that way are a model's bounds trusted. The Lens of
    Truth's start 919 mm above its origin, and its copy was seen out of sight when lowered by as much, so its copy and
    its spot stay as the pickup's. The body's files are the copy's own, since the pickup's keep the pickup's shapes."""
    depths = {"Item_Dungeon_Map": 0.2125, "Item_Token_Gold": 0.1929, "Item_Dungeon_SmallKey": 0.0032,
              "Item_Dungeon_Compass": 0.0325, "Item_GlassTruth": 0.0}
    spots = dict(zip(depths, (GOHMA_HEART_CONTAINER, LON_LON_HEART_PIECE, LAKE_HEART_PIECE, RIVER_HEART_PIECE,
                              IMPAS_HOUSE_HEART_PIECE)))
    mod = patched(patch, game, plan([], loose_items=[(*spots[item], item) for item in depths]))
    template = shapes(game.pack(game.read(f"Pack/Actor/{PICKUP_TEMPLATE}.pack.zs")), PICKUP_TEMPLATE)
    for item, depth in depths.items():
        copy = f"Obj_PickupShield_{item}"
        pack = game.pack(mod[f"Pack/Actor/{copy}.pack.zs"])
        ours = shapes(pack, copy)
        assert ours.keys() == template.keys(), item
        for name, shape in ours.items():
            moved = [a - b for a, b in zip(heights(shape), heights(template[name]))]
            assert all(abs(by + depth) < 0.0005 for by in moved), (item, name, moved)
        h, paths = spots[item]
        for path in paths:
            ours_spot, theirs = (actor(game.placement(data), h) for data in (mod[path], game.read(path)))
            moved = [as_float(a) - as_float(b) for a, b in zip(ours_spot["Translate"], theirs["Translate"])]
            assert moved[0] == moved[2] == 0 and abs(moved[1] - depth) < 0.0005, (item, path, moved)
        assert not any(PICKUP_TEMPLATE in member for member in body_members(pack, copy)), item


def copies_play_every_get(patch, game):
    """A copy plays its item's get each time it is taken, as the Hylian Shield pickup it copies does, so an item Link
    already holds still shows its get and its message. Seen without it: the Megaton Hammer's copy taken by a Link who
    held the Hammer, and a token's copy taken with 57 tokens, each gave the item with neither."""
    items = ("Item_Hammer", "Item_Token_Gold")
    mod = patched(patch, game, plan([], loose_items=[(*LON_LON_HEART_PIECE, items[0]), (*LAKE_HEART_PIECE, items[1])]))
    for item in items:
        copy = f"Obj_PickupShield_{item}"
        pack = game.pack(mod[f"Pack/Actor/{copy}.pack.zs"])
        pouch = resolved(pack, f"Actor/{copy}.engine__actor__ActorParam.bgyml")["Components"]["PouchContentRef"]
        assert resolved(pack, pouch.lstrip("?")).get("PlayGetEventManyTimes") == (BOOL, 1), item


def skulltulas(patch, game):
    """A skulltula that holds another item drops a copy of the token that shows the item alone and gives it, with the
    token's sound and pick-up and without its golden ring and glow. Seen in the game by an agent: Biggoron's Sword, a
    Red Rupee in its own red and a Piece of Heart at a web, and the sword on a floor, each taken and held up. One that
    holds a token drops the game's own, so its placement is the game's."""
    planned = [(*SIDE_ROOM_SKULLTULA, "Item_Gauntlet_Silver"), (*GRAVEYARD_SKULLTULA, "TBox_Rupee_Red"),
               (*TREE_SKULLTULA, "Item_Gauntlet_Silver"), (*WATCHTOWER_SKULLTULA, "Item_Token_Gold")]
    mod = patched(patch, game, plan([], skulltulas=planned))
    copies = {item: f"{TOKEN}_{item}" for item in ("Item_Gauntlet_Silver", "TBox_Rupee_Red")}

    placements = {}
    for h, paths, item in planned:
        for path in paths:
            skulltula = actor(placements.setdefault(path, carried(patch, game, path)), h)
            assert skulltula["Gyaml"] == "Enemy_Skulltula_Gold", (path, h)
            assert "Drop__DropActor" not in skulltula.get("Dynamic", {}), (path, h)
            if item in copies:
                skulltula["Dynamic"] = skulltula.get("Dynamic", {}) | {"Drop__DropActor": copies[item]}
    packs = [f"Pack/Actor/{copy}.pack.zs" for copy in copies.values()]
    tables = [ACTOR_INFO, GAME_ACTOR_INFO, POUCH_ACTOR_INFO]
    assert sorted(mod) == sorted([*placements, *packs, *tables, SIZE_TABLE]), sorted(mod)
    for path, placement in placements.items():
        assert ordered(game.placement(mod[path])) == ordered(in_key_order(placement)), path
    for item, copy in copies.items():
        assert_token_copy(game, mod, item, copy)

    rows = every_mod_rows(game, tables)
    for path in tables:
        ours = {row["__RowId"]: row for row in byml(zstd.decompress(mod[path]))}
        assert ours.keys() - rows[path].keys() == set(copies.values()), path
        assert all(ours[actor_name] == row for actor_name, row in rows[path].items()), path
        for item, copy in copies.items():
            if path == ACTOR_INFO:
                shown = ("ActorName", "AnimationResources", "FmdbName", "ModelProjectName", "ModelAabbMax",
                         "ModelAabbMin")
                for keys, of in ((shown, item), (("SLinkUserName",), TOKEN)):
                    assert {key: ours[copy][key] for key in keys} == {key: rows[path][of][key] for key in keys}, item
                assert "ELinkUserName" not in ours[copy], item
            else:
                expected = rows[path][TOKEN if path == GAME_ACTOR_INFO else item]
                assert ours[copy] == expected | {"__RowId": copy}, (path, item)
    entries = dict(read_size_table(zstd.decompress(mod[SIZE_TABLE]))[1])
    for path in packs:
        size = len(zstd.decompress(mod[path], zstd_dict=game.pack_dictionary))
        assert entries[size_key(path)] == load_size(size, PACK_OVERHEAD), path


def loose_item_table(patch, game):
    with open(pathlib.Path(__file__).resolve().parent.parent / "remake" / "loose_items.tsv", newline="") as f:
        rows = list(csv.DictReader(f, delimiter="\t"))
    pickups = {"Obj_Heart_Piece": {"Obj_Heart_Piece", "Obj_GerudoValley_Heart_Piece"},
               "Obj_Heart_Container": {"Obj_Heart_Container"}, "Item_Dungeon_SmallKey": {"Obj_Dungeon_SmallKey"},
               "Item_Arrow_Fire": {FIRE_ARROWS_PICKUP}, "Item_Bottle_Letter": {"Obj_Bottle_Letter"}}
    mod = patched(patch, game, plan([], loose_items=[(int(row["hash"]), row["files"].split(","), "Item_Boomerang")
                                                     for row in rows]))
    for row in rows:
        for path in row["files"].split(","):
            ours, theirs = (actor(game.placement(data), int(row["hash"])) for data in (mod[path], game.read(path)))
            assert theirs["Gyaml"] in pickups[row["item"]], (row["location"], path, theirs["Gyaml"])
            assert ours["Gyaml"] == "Obj_PickupShield_Item_Boomerang", (row["location"], path)


# What the game data list holds but its save files keep no record of. Besides its records, a save file's table holds a
# header for each of the 33 kinds of value and one record that points to the file's keys.
NOT_RECORDS = {"Bool64bitKey", "Struct", "BoolExp"}
SAVE_GROUPS = 34


def save_layout(data):
    """A parsed game data list's MetaData, with each save size less 8 bytes for each key the save holds, held against
    the rule the game's two lists follow: each save file's table ends at 0x20 plus 8 bytes for each record the file
    keeps and each of the 34 entries of SAVE_GROUPS, and every key adds 8 bytes past the table."""
    meta = dict(data["MetaData"])
    saves = range(len(meta["SaveDataSize"]))

    def count(kinds):
        return [sum(entry.get("SaveFileIndex") == (INT, save) for kind in kinds for entry in data["Data"][kind])
                for save in saves]

    records, keys = count(data["Data"].keys() - NOT_RECORDS), count(["Bool64bitKey"])
    tables = [end for _, end in meta["SaveDataOffsetPos"]]
    assert tables == [0x20 + 8 * (records[save] + SAVE_GROUPS) for save in saves], tables
    meta["SaveDataSize"] = [(INT, size - 8 * keys[save]) for save, (_, size) in enumerate(meta["SaveDataSize"])]
    meta["AllDataSaveSize"] = (INT, meta["AllDataSaveSize"][1] - 8 * sum(keys))
    return meta


def loose_spot_keys(patch, game):
    """A loose spot the game data list has no key for, Ruto's Letter's, gets one as the heart pieces have theirs, so
    an item taken there stays taken. Gohma's spot has its own and gains none. The list's save sizes grow by the key as
    the game's own lists lay theirs out, and the list's size table entry grows with the list."""
    mod = patched(patch, game, plan([], loose_items=[(*LETTER_SPOT, "Obj_Heart_Piece"),
                                                     (*GOHMA_HEART_CONTAINER, "Obj_Heart_Piece")]))
    theirs = game.game_data_list(game.read(GAME_DATA_LIST))
    ours = game.game_data_list(mod[GAME_DATA_LIST])
    keys = theirs["Data"]["Bool64bitKey"]
    gohma = next(key for key in keys if key["Hash"] == (UINT64, GOHMA_HEART_CONTAINER[0]))
    letter = gohma | {"Hash": (UINT64, LETTER_SPOT[0])}
    assert ours["Data"] == theirs["Data"] | {"Bool64bitKey": sorted([*keys, letter], key=lambda key: key["Hash"])}
    assert save_layout(ours) == save_layout(theirs)
    assert ours["MetaData"]["SaveDataSize"][0][1] == theirs["MetaData"]["SaveDataSize"][0][1] + 8
    entries = dict(read_size_table(zstd.decompress(mod[SIZE_TABLE]))[1])
    size = len(zstd.decompress(mod[GAME_DATA_LIST], zstd_dict=game.zs_dictionary))
    assert entries[size_key(GAME_DATA_LIST)] == load_size(size), (entries[size_key(GAME_DATA_LIST)], size)


def claims(patch, game):
    """Each claim of the plan is a Bool of the mod's own in the game data list, false in a new game, reset type 8 and
    kept in the progress save, as the game keeps its own once-only flags. A Bool is a record of its save's table: the
    list's save sizes hold to the rule the game's lists follow, and each claim moves the table's end, the save's size and
    the offset and size of all saves by 8 bytes."""
    names = ["Kaepora_Once_1", "Kaepora_Once_2"]
    mod = patched(patch, game, plan([], claims=names))
    theirs = game.game_data_list(game.read(GAME_DATA_LIST))
    ours = game.game_data_list(mod[GAME_DATA_LIST])
    added = [{"DefaultValue": (BOOL, 0), "Hash": (UINT, murmur3(name)), "ResetTypeValue": (INT, 8),
              "SaveFileIndex": (INT, 0)} for name in names]
    assert ours["Data"] == theirs["Data"] | {"Bool": theirs["Data"]["Bool"] + added}
    grown = save_layout(theirs)
    for key in ("SaveDataOffsetPos", "SaveDataSize"):
        grown[key] = [(INT, grown[key][0][1] + 16), *grown[key][1:]]
    for key in ("AllDataSaveOffset", "AllDataSaveSize"):
        grown[key] = (INT, grown[key][1] + 16)
    assert save_layout(ours) == grown


def expressions(patch, game):
    """Each expression of the plan is one of the mod's own in the game data list, true while every saved Bool and
    expression it names is, and written as the game writes its own expression of the same names. It may name a claim
    of the plan as well as a Bool of the game. An expression query may name it, and the saves keep the game's layout
    but for the claim."""
    claim = "Kaepora_Once_1"
    # Each expression with the names it joins and the game's own expression of the same names.
    named = {
        "Kaepora_Test_Keaton_Exp": (["Npc_Hylia_Soldier_003_GateOpen"], "HappyMaskShop_AppearMask_Keaton"),
        "Kaepora_Test_Prison_Exp": (["GerudoFortress_NPCGerudo018_LookPrison", "SageOfSpirit_IsAfter_Step01_Exp"],
                                    "GerudoFortress_Npc_Gerudo_018_LookPrison_After_Step01"),
        "Kaepora_Test_Burning_Exp": (
            ["SageOfForest_IsCompleted_Exp", "SageOfFire_IsCompleted_Exp", "SageOfWater_IsCompleted_Exp"],
            "SageOfShadow_Kakariko_Burning"),
    }
    joined = [("Kaepora_Test_Claim_Exp", [claim])] + [(name, names) for name, (names, _) in named.items()]
    mod = patched(patch, game, plan([], claims=[claim], expressions=joined,
                                    event_texts=[(*DANCE_QUESTION, "Kaepora_Test_Burning_Exp")]))
    theirs = game.game_data_list(game.read(GAME_DATA_LIST))
    ours = game.game_data_list(mod[GAME_DATA_LIST])
    games = {entry["Hash"][1]: entry for entry in theirs["Data"]["BoolExp"]}
    # A save index of -1, no save, as the reader gives the raw 32 bits.
    reads_claim = {"Hash": (UINT, murmur3("Kaepora_Test_Claim_Exp")), "ResetTypeValue": (INT, 0),
                   "SaveFileIndex": (INT, 0xFFFFFFFF), "Values": [[(UINT64, 0), (UINT64, murmur3(claim))]]}
    added = [games[murmur3(twin)] | {"Hash": (UINT, murmur3(name))} for name, (_, twin) in named.items()]
    assert ours["Data"]["BoolExp"] == theirs["Data"]["BoolExp"] + [reads_claim] + added
    assert {table: values for table, values in ours["Data"].items() if table not in ("Bool", "BoolExp")} == {
        table: values for table, values in theirs["Data"].items() if table not in ("Bool", "BoolExp")}
    grown = save_layout(theirs)
    for key in ("SaveDataOffsetPos", "SaveDataSize"):
        grown[key] = [(INT, grown[key][0][1] + 8), *grown[key][1:]]
    for key in ("AllDataSaveOffset", "AllDataSaveSize"):
        grown[key] = (INT, grown[key][1] + 8)
    assert save_layout(ours) == grown
    flow = game.event_flow(mod[FIRE_QUEST_FLOW])
    assert string_parameter(flow, DANCE_QUESTION[1], DANCE_QUESTION[2])[1] == "Kaepora_Test_Burning_Exp"


def redefined_expressions(patch, game):
    """An expression of the plan that redefines one of the game's replaces what that entry reads, under the game's hash.
    Every other entry of the game data list, and the saves' layout, stay the game's."""
    reacts, opened = "Market_Child_TimeTempleDoor_OcarinaReacts", "Market_Child_TimeTempleDoor_Opened"
    mod = patched(patch, game, plan([]) | {"expressions": [{"name": reacts, "all_of": [opened], "redefines": True}]})
    theirs = game.game_data_list(game.read(GAME_DATA_LIST))
    ours = game.game_data_list(mod[GAME_DATA_LIST])
    reads_opened = [[(UINT64, 0), (UINT64, murmur3(opened))]]
    assert ours["Data"]["BoolExp"] == [entry | {"Values": reads_opened} if entry["Hash"] == (UINT, murmur3(reacts))
                                       else entry for entry in theirs["Data"]["BoolExp"]]
    assert ours["Data"]["BoolExp"] != theirs["Data"]["BoolExp"]
    assert {table: values for table, values in ours["Data"].items() if table != "BoolExp"} == {
        table: values for table, values in theirs["Data"].items() if table != "BoolExp"}
    assert save_layout(ours) == save_layout(theirs)


def none_of_expressions(patch, game):
    """An expression of the plan may also name what must be false, and its NOT is written as the game writes its own:
    here the prison guards' expression, redefined to read the Gerudo Pass where the game's reads the rescue."""
    prison, taken = "GerudoFortress_GoToPrison_AND_Step01_Exp", "GerudoFortress_GoToPrison"
    mod = patched(patch, game, plan([]) | {"expressions": [
        {"name": prison, "all_of": [taken], "none_of": [PASS_HELD], "redefines": True}]})
    theirs = game.game_data_list(game.read(GAME_DATA_LIST))
    ours = game.game_data_list(mod[GAME_DATA_LIST])
    games = next(entry for entry in theirs["Data"]["BoolExp"] if entry["Hash"] == (UINT, murmur3(prison)))
    assert games["Values"] == [[(UINT64, 0), (UINT64, murmur3(taken))],
                               [(UINT64, 10), (UINT64, murmur3("SageOfSpirit_IsAfter_Step01_Exp"))],
                               [(UINT64, 5)], [(UINT64, 3)]], games
    games["Values"][1] = [(UINT64, 0), (UINT64, murmur3(PASS_HELD))]
    assert ours["Data"]["BoolExp"] == theirs["Data"]["BoolExp"]


def flow_reach(flow, blocked=(), roots=None):
    """The events of a parsed flow that the entry points named in roots reach without passing an event of blocked,
    following each call into another entry of the same flow. With none named, its entry points. A scene's cuts,
    entries named "C" and a number, are not entry points: their scene starts them."""
    names, entries = flow["entry points"]
    by_name = {name: entry for (_, name), entry in zip(names[1:], entries)}
    if roots is None:
        roots = [name for name in by_name if not re.fullmatch(r"C\d.*", name)]
    todo, seen = [struct.unpack_from("<H", by_name[name][0], 4)[0] for name in roots], set()
    while todo:
        index = todo.pop()
        if index == 0xFFFF or index in seen or index in blocked:
            continue
        seen.add(index)
        event = flow["events"][index]
        kind, first, second = event[1][0], *struct.unpack_from("<HH", event[1], 2)
        if kind in (0, 3, 4):  # action, join, sub-flow: the next event
            todo.append(first)
        if kind in (1, 5):  # switch, sub-flow switch: each case's event
            todo += [struct.unpack_from("<H", event[3], 8 * case + 4)[0] for case in range(first)]
        if kind == 2:  # fork: the forked events and the join
            todo += [*struct.unpack_from(f"<{first}H", event[2]), second]
        if kind in (4, 5) and event[-2] in ("", flow["flowchart"]) and event[-1] in by_name:
            todo.append(struct.unpack_from("<H", by_name[event[-1]][0], 4)[0])
    return seen


ACTION, SWITCH, FORK, JOIN, SUB_FLOW, SUB_FLOW_SWITCH = range(6)


def calls_reached(flow, main):
    """The sub-flow calls and sub-flow switches of a parsed flow that the main event reaches, in the order the game's
    files list an entry point's calls: along each next, through a switch's cases and a fork's branches in turn, each to
    its end, and then on from the fork's join. It does not go into the entry a call calls."""
    todo, seen, calls = [main], set(), []
    while todo:
        index = todo.pop()
        if index == 0xFFFF or index in seen:
            continue
        seen.add(index)
        event = flow["events"][index]
        kind, first, second = event[1][0], *struct.unpack_from("<HH", event[1], 2)
        if kind in (SUB_FLOW, SUB_FLOW_SWITCH):
            calls.append(index)
        if kind in (ACTION, JOIN, SUB_FLOW):
            todo.append(first)
        if kind in (SWITCH, SUB_FLOW_SWITCH):
            todo += reversed([struct.unpack_from("<H", event[3], 8 * case + 4)[0] for case in range(first)])
        if kind == FORK:
            todo += [second, *reversed(struct.unpack_from(f"<{first}H", event[2]))]
    return calls


def with_listed_calls(flow):
    for entry in flow["entry points"][1]:
        calls = calls_reached(flow, struct.unpack_from("<H", entry[0], 4)[0])
        entry[0] = struct.pack("<H", len(calls)) + entry[0][2:]
        entry[1] = struct.pack(f"<{len(calls)}H", *calls)
    return flow


def fountain_claims(patch, game, seedgen):
    """In the mod of a seed with the Great Fairies' gifts shuffled, each Great Fairy's paid path writes her claim and
    her return question asks it. remake/fountain_claims.tsv names, for each, the write of GreatFairy_AlreadyAppeared
    that no path of her flow reaches without her Pay call, and the question that asks IsGet of her own item. The mod's
    game data list holds every claim."""
    remake = pathlib.Path(__file__).resolve().parent.parent / "remake"
    tables = {}
    for table in ("fountain_claims.tsv", "gifts.tsv", "item_names.tsv"):
        with open(remake / table, newline="") as f:
            tables[table] = list(csv.DictReader(f, delimiter="\t"))
    items = {row["location"]: row["item"] for row in tables["gifts.tsv"]}
    saved = {row["remake_item"]: row["label"].removesuffix("_Name") for row in tables["item_names.tsv"]}
    rows = tables["fountain_claims.tsv"]
    with tempfile.TemporaryDirectory() as tmp:
        spoiler, plan = pathlib.Path(tmp) / "spoiler.json", pathlib.Path(tmp) / "plan.json"
        result = subprocess.run([seedgen, "1", spoiler, plan, json.dumps({"Gifts": ["Great Fairies"]})],
                                capture_output=True, text=True)
        assert result.returncode == 0, result.stderr
        mod = patched(patch, game, json.loads(plan.read_text()))
    flows = {path: (game.event_flow(game.read(path)), path in mod and game.event_flow(mod[path]))
             for path in {r["flow"] for r in rows}}
    for row in rows:
        theirs, ours = flows[row["flow"]]
        assert ours, f"{row['location']}: the mod leaves her flow as the game's"
        index = {named[0]: i for i, named in enumerate(theirs["events"])}
        pay = {i for i, event in enumerate(theirs["events"]) if event[1][0] in (4, 5) and event[-1] == "Pay"}
        assert string_parameter(theirs, row["paid"], "GameDataName")[1] == "GreatFairy_AlreadyAppeared", row
        assert index[row["paid"]] in flow_reach(theirs) - flow_reach(theirs, pay), (row["location"], row["paid"])
        asks = "IsGet." + saved[items[row["location"]]]
        assert string_parameter(theirs, row["question"], "GameDataName")[1] == asks, row
        for event in (row["paid"], row["question"]):
            assert string_parameter(ours, event, "GameDataName")[1] == row["claim"], (row["location"], event)
    held = {entry["Hash"] for entry in game.game_data_list(mod[GAME_DATA_LIST])["Data"]["Bool"]}
    assert {(UINT, murmur3(row["claim"])) for row in rows} <= held


def fountain_hand_overs(patch, game, seedgen):
    """In the mod of a seed with the Great Fairies' gifts shuffled, each Great Fairy whose gift calls an entry of the
    get flow of her own starts that entry where the castle's Great Fairy's starts, and the rest of the get flow is the
    game's."""
    fountains = [row for row in remake_table("gifts.tsv") if row["group"] == "Great Fairies"]
    called = {}
    for row in fountains:
        flow = game.event_flow(game.read(row["flow"]))
        called[row["location"]] = next(event for event in flow["events"] if event[0] == row["event"])[-1]
    theirs = game.event_flow(game.read(GET_IN_EVENT))
    names = [name for _, name in theirs["entry points"][0][1:]]
    castle = theirs["entry points"][1][names.index(called["HC Great Fairy Reward"])]
    first = theirs["events"][struct.unpack_from("<H", castle[0], 4)[0]][0]
    expected = game.event_flow(game.read(GET_IN_EVENT))
    for entry in set(called.values()) - {called["HC Great Fairy Reward"]}:
        entered_at(expected, entry, first)
    mod = patched(patch, game, generated_plan(seedgen, "1", {"Gifts": ["Great Fairies"]}))
    assert game.event_flow(mod[GET_IN_EVENT]) == expected


def generated_plan(seedgen, seed, settings):
    with tempfile.TemporaryDirectory() as tmp:
        spoiler, planned = pathlib.Path(tmp) / "spoiler.json", pathlib.Path(tmp) / "plan.json"
        result = subprocess.run([seedgen, seed, spoiler, planned, json.dumps(settings)], capture_output=True, text=True)
        assert result.returncode == 0, result.stderr
        return json.loads(planned.read_text())


def talks(actor, action, given):
    return given["MessageId"] if action == "EventTalk" else None


def ways_through(flow, entry, state, noted=talks):
    """Each way through an entry point of a parsed flow, as what noted gives for its actions in order (by default the
    messages its talks show) with the state it ends in, for a Link whose equipped slots and saved values state holds:
    ("slot", n) for slot n, and a Bool, an enum or an expression by its name. A switch named in state takes the case
    state gives it. A yes-or-no question takes case 0 for yes, and a slot, a Bool or an expression that state leaves
    open takes each answer, which holds for the rest of the way. A random choice and any other question take each case.
    A switch with no case for its answer ends the way, so one the state does not answer also ends it at each answer it
    has no case for: those a talk choice or a random pick of n answers lacks, and the other answer of a question with
    one case. A write of a Bool or an enum holds for the rest of the way. A call into an entry point of the same flow
    walks it, but a call whose answer picks the next event is passed over, as a call into another flow is, and takes
    each case. A way that comes back to an event of its entry it already passed is cut there, so a line inside a loop
    is not counted twice."""
    events, (names, entries) = flow["events"], flow["entry points"]
    starts = {name: struct.unpack_from("<H", point[0], 4)[0] for (_, name), point in zip(names[1:], entries)}

    def parameters(event):
        keys, values = event[2] or ([None], [])
        return {key: value[1] for (_, key), value in zip(keys[1:], values)}

    def walk(index, said, state, passed=frozenset()):
        """Yields what each way from the event says, and the state it ends in. passed holds the events this way has
        passed in the entry it walks: a way that comes back to one is the same way again, and yields nothing."""
        while index != 0xFFFF:
            if index in passed:
                return
            passed |= {index}
            event = events[index]
            kind, first, second = event[1][0], *struct.unpack_from("<HH", event[1], 2)
            actor, call = struct.unpack_from("<HH", event[1], 4)
            if kind == 6:  # return
                break
            if kind == 3:  # join
                index = first
            elif kind == 2:  # fork: each forked way in turn, then the join
                ways = [(said, state)]
                for forked in struct.unpack_from(f"<{first}H", event[2]):
                    ways = [way for way_said, way_state in ways for way in walk(forked, way_said, way_state, passed)]
                for way_said, way_state in ways:
                    yield from walk(second, way_said, way_state, passed)
                return
            elif kind == 5:  # sub-flow switch: each case, past the call
                for case in range(first):
                    yield from walk(struct.unpack_from("<IH", event[3], 8 * case)[1], said, state, passed)
                return
            elif kind == 4:  # sub-flow call
                if event[-2] in ("", flow["flowchart"]):
                    for way_said, way_state in walk(starts[event[-1]], said, state):
                        yield from walk(first, way_said, way_state, passed)
                    return
                index = first
            elif kind == 0:
                named, given = flow["actors"][actor], parameters(event)
                action = named[5][call]
                if (note := noted(named[0], action, given)) is not None:
                    said = (*said, note)
                if action == "EventTriggerSetGameDataBool":
                    state = {**state, given["GameDataName"]: given["Value"] != bytes(4)}
                elif action == "EventTriggerSetGameDataEnum":
                    state = {**state, given["GameDataName"]: given["Value"]}
                index = first
            else:
                assert kind == 1, f"{event[0]}: a sub-flow switch"
                query, given = flow["actors"][actor][6][call], parameters(event)
                asked = None
                if query in ("EventQueryIsGameDataBool", "EventQueryIsGameDataBoolExp"):
                    asked = given["GameDataName"]
                elif query == "EventQueryCheckIsEquippedDynamicEquipment":
                    asked = ("slot", int.from_bytes(given["DynamicEquipmentSlot"], "little"))
                if event[0] not in state and asked is not None and asked not in state:
                    for held in (True, False):
                        yield from walk(index, said, state | {asked: held}, passed - {index})
                    return
                answer = None
                if event[0] in state:
                    answer = state[event[0]]
                elif asked is not None:
                    answer = 0 if state[asked] else 1
                elif query == "EventQueryIsGameDataEnum":
                    answer = 0 if state[given["GameDataName"]] == given["Value"] else 1
                elif query == "EventQueryIsGameDataInt":
                    held, asked_for = state[given["GameDataName"]], int.from_bytes(given["Value"], "little", signed=True)
                    answer = (held > asked_for) - (held < asked_for) + 1
                cases = [struct.unpack_from("<IH", event[3], 8 * case) for case in range(first)]
                targets = [target for value, target in cases if answer in (None, value)]
                if not targets:
                    break
                for target in targets:
                    yield from walk(target, said, state, passed)
                # An answer the state leaves open and the switch has no case for ends the way.
                listed, choice = {value for value, _ in cases}, re.search(r"Choice(\d)$", query)
                if answer is None and (len(listed) == 1 or choice and len(listed) < int(choice[1])):
                    yield said, state
                return
        yield said, state

    return walk(starts[entry], (), state)


MIDO_FLOW = "Event/EventFlow/Npc_Kokiri_Mido_Child.bfevfl.zs"
# The talks of Mido's schedule: at his post, after he lets Link by or the Deku Tree, after his scene once Gohma is
# beaten, and after Zelda.
MIDO_TALKS = ("Talk", "Meet_DekuTree_IsAfter_Step02_Exp_Talk", "Get_StoneOfForest_Complete_Mido_TalkEnd",
              "DoorOfTime_IsAfter_Step01_Exp_Talk")


def event_parameters(event):
    """A parsed flow event's parameters by name, each as [type, value]."""
    keys, values = event[2] or ([None], [])
    return {key: value for (_, key), value in zip(keys[1:], values)}


def mido_hint_every_talk(patch, game, seedgen):
    """With hints from characters given, whatever "Kokiri Forest" says, every way through every talk of Mido's says the
    hint once, naming the Kokiri Sword and a Deku Shield, whatever Link wears and whatever Mido has seen or said
    before."""
    for forest in ("Closed", "Closed Deku", "Open"):
        planned = generated_plan(seedgen, "1", {"Kokiri Forest": forest, "Hints from characters": "Give hints"})
        hinted = hint_lines(planned, "KF Mido Hint")
        written = [text["text"] for text in planned["message_texts"]
                   if f"{text['file'].removesuffix('.msbt')}:{text['label']}" in hinted]
        assert all("Kokiri Sword" in text and "Deku Shield" in text for text in written), (forest, written)
        flow = game.event_flow(mod_files(patch, game, planned)[MIDO_FLOW])
        for entry in MIDO_TALKS:
            for said, state in ways_through(flow, entry, {}):
                assert sum(note in hinted for note in said) == 1, (forest, entry, state, said)


GUARD_FLOW = "Event/EventFlow/Npc_Hylia_Soldier_003.bfevfl.zs"
WATER_QUEST_FLOW = "Event/EventFlow/Get_StoneOfWater.bfevfl.zs"
SPIRIT_QUEST_FLOW = "Event/EventFlow/SageOfSpirit.bfevfl.zs"
# The entries the fortress's guards start a catch at, read from their placements' PlayerDiscoveredEventName and the
# event settings it names.
CATCHES = tuple(f"GerudoFortress_GotoPrison{suffix}" for suffix in (
    "", "_Pair_014", "_Pair_015", "_Pair_017", "_Pair_018", "_Pair_0", "_Pair_", "_sub", "_004"))


def hint_lines(planned, name):
    """The messages a character's hint rides on, by remake/character_hints.tsv, as a flow's talks name them, each one
    the plan writes."""
    lines = {f"{row['file'].removesuffix('.msbt')}:{row['label']}" for row in remake_table("character_hints.tsv")
             if row["hint"] == name}
    written = {f"{text['file'].removesuffix('.msbt')}:{text['label']}" for text in planned["message_texts"]}
    assert lines and lines <= written, (name, lines - written)
    return lines


def gatekeepers_hint_on_every_refusal(patch, game, seedgen):
    """With hints from characters given and the places of Zelda's Letter, Ruto's Letter and the Gerudo Pass shuffled,
    every way through Kakariko's gate guard's talk that leaves the gate shut says his hint once, and so does every way
    through King Zora's while he blocks the way to Zora's Fountain, at the Water quest's Step06 or before: from below
    his dais and from his side. Every catch of an adult Link without the pass in Gerudo Fortress, at each of the nine
    entries a guard starts one at, says the Gerudo's hint once. A way that opens the way, or comes after it is open,
    says none."""
    planned = generated_plan(seedgen, "1", {"Gifts": ["Zelda's Letter", "Gerudo Pass"]})
    mod = mod_files(patch, game, planned)

    def flow(path):
        return game.event_flow(mod.get(path) or game.read(path))

    guard, said_by_guard = flow(GUARD_FLOW), hint_lines(planned, "Kak Gate Guard Hint")
    for entry in ("Talk", "ShowItem_ZeldaLetter"):
        for said, state in ways_through(guard, entry, {}):
            shut = not state["Npc_Hylia_Soldier_003_GateOpen"]
            assert sum(note in said_by_guard for note in said) == shut, (entry, state, said)
    king_zora = flow(WATER_QUEST_FLOW)
    said_by_king_zora = hint_lines(planned, "ZD King Zora Hint")
    # His schedules start Step01's talk from Ready to Step06, Step07's from Step07 on, and the talk from his side,
    # IrregularTalk, at every step.
    for entry, steps in (("Step01_Npc_Zora_KingZora_child_Talk", (False,)), ("IrregularTalk", (False, True)),
                         ("Step07_Npc_Zora_KingZora_child_Talk", (True,))):
        for past_step06 in steps:
            for said, _ in ways_through(king_zora, entry, {"Get_StoneOfWater_IsAfter_Step06_Exp": past_step06}):
                assert sum(note in said_by_king_zora for note in said) == (not past_step06), (entry, said)
    # Every catch starts at one of these entries, and passes its catcher's lines by name to the catch's body from one
    # of two calls. Only an adult is caught, and he wears no child's mask.
    catch = flow(SPIRIT_QUEST_FLOW)
    said_by_gerudo = hint_lines(planned, "GF Gerudo Hint")
    unmasked = {event[0]: 1 for event in catch["events"]
                if event[1][0] == 1 and event_parameters(event).get("ArmorName", [5, ""])[1].startswith("Armor_Child_")}
    assert unmasked
    index = {event[0]: number for number, event in enumerate(catch["events"])}
    for entry in CATCHES:
        [call] = [call for call in ("Event393", "Event391") if index[call] in flow_reach(catch, roots=[entry])]
        lines = {name: value[1] for name, value in event_parameters(catch["events"][index[call]]).items()
                 if value[0] == 5}
        for said, state in ways_through(catch, entry, unmasked):
            heard = sum(lines.get(note, note) in said_by_gerudo for note in said)
            assert heard == (not state["Kaepora_GerudoPass_Exp"]), (entry, state, said)


SARIA_FLOW = "Event/EventFlow/Npc_Kokiri_Saria_Child.bfevfl.zs"
MEADOW_FLOW = "Event/EventFlow/Npc_Kokiri_Saria_Child_SacredForestMeadow.bfevfl.zs"
# The talks of her schedules: in Kokiri Forest standing after her greeting, seated, and after her farewell, and in the
# Sacred Grove after her lesson.
SARIA_TALKS = ((SARIA_FLOW, "Meet_DekuTree_IsAfter_Step01_Exp_Talk"),
               (SARIA_FLOW, "Npc_Kokiri_Saria_Child_WarpDone_Talk"),
               (SARIA_FLOW, "HavePlayedEvent.Dm_Kokiri_0150_Talk"), (MEADOW_FLOW, "Talk"))


def saria_hint_every_talk(patch, game, seedgen):
    """With hints from characters given and the ocarinas' places shuffled, every way through every talk of Saria's says
    her hint once: in Kokiri Forest standing or seated, playing or not, after her farewell, and in the Sacred Grove,
    whatever she has said before and whether a talk came just before it. Left out, as no talk: her answer to Saria's
    Song played beside her in the Sacred Grove (the meadow's PlayOcarina_InFront and PlayOcarina_InBack) and anywhere
    (Dm_SY_Ocarina_SariaSong), which a Link plays on the ocarina her hint is about."""
    planned = generated_plan(seedgen, "1", {"Gifts": ["Ocarinas"], "Hints from characters": "Give hints"})
    mod = mod_files(patch, game, planned)
    said_by_saria = hint_lines(planned, "KF Saria Ocarina Hint")
    for path, entry in SARIA_TALKS:
        flow = game.event_flow(mod.get(path) or game.read(path))
        for said, state in ways_through(flow, entry, {}):
            assert sum(note in said_by_saria for note in said) == 1, (entry, state, said)


DIARY_FLOW = "Event/EventFlow/Diary_Hylia_Dampe_Adult.bfevfl.zs"


def diary_hint_after_its_last_page(patch, game, seedgen):
    """With hints from characters given, every way through Dampé's diary that reads its last page says the box after it
    once. Its questions list only the answer that reads on, so "Don't read." at the cover and "Stop reading." after the
    first or the second page end the talk there, with no box."""
    planned = generated_plan(seedgen, "1", {"Hints from characters": "Give hints"})
    flow = game.event_flow(mod_files(patch, game, planned).get(DIARY_FLOW) or game.read(DIARY_FLOW))
    said_by_diary = hint_lines(planned, "Graveyard Diary Hint")
    last = set()
    for said, state in ways_through(flow, "Talk", {}):
        assert sum(note in said_by_diary for note in said) == (said[-1] in said_by_diary), (state, said)
        last.add(said[-1].split(":")[1])
    # The cover's three lines, the first page in its two versions, the second page and the last.
    assert last == {"Talk_00", "Talk_06", "Talk_08", "Talk_01", "Talk_04", "Talk_02", "Talk_03"}, last


SKULL_QUEST_FLOW = "Event/EventFlow/GatheringTokenGold.bfevfl.zs"
TOKENS = "PouchData.Item_Token_Gold.StockNum"
TOKEN_GOALS = (10, 20, 30, 40, 50)


def skulltula_father_hint_every_talk(patch, game, seedgen):
    """With "100 Gold Skulltulas" ticked and hints from characters given, every way through the House of Skulltula's
    father's talk says his hint once while it is due, once the five rewards are taken and Link holds fewer than 100
    tokens, the talk that pays the last of them among them, and no way says it before or once Link holds 100. His
    schedule's talk calls ReadyTalk_SkullDad alone. The token counts lie on each side of the goals his talk compares,
    with the rewards they allow taken or the last of them owed."""
    planned = generated_plan(seedgen, "1", {"Gifts": ["House of Skulltula", "100 Gold Skulltulas"],
                                            "Hints from characters": "Give hints"})
    lines = hint_lines(planned, "Kak 100 Skulls Hint")
    flow = game.event_flow(mod_files(patch, game, planned).get(SKULL_QUEST_FLOW) or game.read(SKULL_QUEST_FLOW))
    for tokens, taken in ((5, 0), (10, 0), (45, 4), (55, 4), (75, 5), (99, 5), (100, 5)):
        state = {TOKENS: tokens} | {f"KakarikoVillage_GatheringTokenGold_GetReward{goal}": index < taken
                                    for index, goal in enumerate(TOKEN_GOALS)}
        due = 50 <= tokens < 100
        for said, end in ways_through(flow, "ReadyTalk_SkullDad", state):
            assert sum(note in lines for note in said) == due, (tokens, taken, end, said)


MALON_FLOW = "Event/EventFlow/Npc_Hylia_Malon_Adult.bfevfl.zs"
EPONA_FLOW = "Event/EventFlow/Get_Epona.bfevfl.zs"
# The copy of her course's flow the game reads.
HORSE_RACE_FLOW = "Event/EventFlow/MiniGame_HorseRace.110.bfevfl.zs"
FIRST_TALK_END = "EventFlowMsg/MiniGame_HorseRace:Talk_21"
TALON_BACK = "KakarikoVillage_LeaveKakariko_Npc_Hylia_Talon_Adult"
# Adult Malon's talks while Mr. Ingo runs the ranch, from the event settings her schedules name: her own talk, her talk
# after Link loses a race on another horse than Epona, and her talk once he has won Epona in Ingo's race.
MALON_TALKS_BEFORE_EPONA = ((MALON_FLOW, "Talk"), (MALON_FLOW, "Action5_Talk"),
                            (EPONA_FLOW, "AfterWonGambleRace_Npc_Hylia_Malon_Adult_Talk"))


def malon_hint_every_talk(patch, game, seedgen):
    """With "Cows" ticked and hints from characters given, adult Malon tells what her cow gives once in every way
    through each of her talks while Mr. Ingo runs the ranch, and once Epona is free through her talk at the obstacle
    course, before the first record and after it. Left out: her one-time first talk there with Talon not back, which
    ends with Talk_21, a line that with Talon back goes on to lines every later talk ends with; her talk while a race
    runs (Playing_Npc_Hylia_Malon_Adult_Talk), whose clock is running and whose start has just said the hint; and the
    Pocket Cucco shown to her (ShowPocketCocco_Malon_Adult), an item shown and no talk."""
    planned = generated_plan(seedgen, "1", {"Gifts": ["Cows"], "Hints from characters": "Give hints"})
    lines = hint_lines(planned, "Malon Hint")
    mod = mod_files(patch, game, planned)

    def flow(path):
        return game.event_flow(mod.get(path) or game.read(path))

    for path, entry in MALON_TALKS_BEFORE_EPONA:
        for said, state in ways_through(flow(path), entry, {}):
            assert sum(note in lines for note in said) == 1, (entry, state, said)
    course, left_out = flow(HORSE_RACE_FLOW), 0
    for record in (False, True):
        for said, state in ways_through(course, "Ready_Npc_Hylia_Malon_Adult_Talk",
                                        {"MiniGame_HorseRace_IsNewRecord": record}):
            first_without_talon = said[-1] == FIRST_TALK_END and not state[TALON_BACK]
            left_out += first_without_talon
            assert sum(note in lines for note in said) == (not first_without_talon), (record, state, said)
    assert left_out


ALTAR_FLOW = "Event/EventFlow/DoorOfTime.bfevfl.zs"
ALTAR_SIGN = "EventFlowMsg/SignboardWood"


def the_altar_tells_each_age_its_own(patch, game, seedgen):
    """With hints from characters given, the Temple of Time's altar shows a child its sign's text and an adult the copy
    of it, once each, and nothing after."""
    planned = generated_plan(seedgen, "1", {"Hints from characters": "Give hints"})
    flow = game.event_flow(mod_files(patch, game, planned)[ALTAR_FLOW])
    for child, label in ((True, "TempleOfTime_000"), (False, "TempleOfTime_000_Adult")):
        ways = {said for said, _ in ways_through(flow, "Check_SpiritStoneBase", {"Sequence_IsChildhood": child})}
        assert ways == {(f"{ALTAR_SIGN}:{label}",)}, (child, ways)


SKIPS = ["Opening movie", "Player skippable scenes", "Tutorial messages", "Saria's greeting"]


def skip_mods(patch, game, seedgen, skip):
    return (patched(patch, game, generated_plan(seedgen, "1", {"Skip": skips}))
            for skips in (SKIPS, [name for name in SKIPS if name != skip]))


def skip_starts(patch, game, seedgen, skip, started):
    skipped, played = (game.game_data_list(mod[GAME_DATA_LIST]) for mod in skip_mods(patch, game, seedgen, skip))
    values = {murmur3(name): value for name, value in started.items()}
    for entry in played["Data"]["Bool"]:
        if entry["Hash"][1] in values:
            value = values.pop(entry["Hash"][1])
            assert entry["DefaultValue"] == (BOOL, int(not value)), entry
            entry["DefaultValue"] = (BOOL, int(value))
    assert not values and skipped == played


def scene_cuts(flow, rows):
    for row in rows:
        if row["kind"] == "entry":
            entered_at(flow, row["from"], row["to"])
        else:
            sent_on(flow, row["from"], row["to"] or None)
    return flow


def sarias_greeting(patch, game, seedgen):
    skip_starts(patch, game, seedgen, "Saria's greeting",
                {name: True for name in ("HavePlayedEvent.Dm_Kokiri_0045", "HavePlayedEvent.Dm_Kokiri_0050",
                                         "HavePlayedEvent.Dm_Kokiri_0060")})


def tutorial_messages(patch, game, seedgen):
    values = {row["value"]: row["start"] == "true" for row in remake_table("tutorials.tsv")}
    skip_starts(patch, game, seedgen, "Tutorial messages", values)
    skipped, played = skip_mods(patch, game, seedgen, "Tutorial messages")
    every = every_mod(patch, game)
    flow = "Event/EventFlow/Dm_FairyFountain_Power.bfevfl.zs"
    expected = sent_on(game.event_flow(played.get(flow) or every.get(flow) or game.read(flow)), "Event141", None)
    assert game.event_flow(skipped[flow]) == expected


def biggoron_place(patch, game, seedgen):
    """With Biggoron's place shuffled, he gives the seed's item once and never completes the trade quest, so adult
    Anju's offer stays open whichever of the two comes first. In the mod's flow his hand-over goes on from its last
    line to the write that his talk after the quest makes, which now records his claim, and no path reaches the
    quest's Complete. His question at the hand-over whether the quest is complete asks an expression of the mod's own
    that reads the claim; the same question in his plain talk comes only past Step10 and keeps the game's name. His
    plain talk says the lines he says before the trade until he has given, and after that asks how Link likes what he
    made. He takes no knife with the receipt, the get flow's entry for his sword waits for no sword to be equipped, and
    the record the wait counts from starts at 1. With the group left out, the mod leaves his flow and the get flow as
    the game has them."""
    planned = generated_plan(seedgen, "1", {"Gifts": ["Biggoron Quest"]})
    mod = patched(patch, game, planned)
    (expression,) = [e for e in planned["expressions"] if set(e["all_of"]) & set(planned["claims"])]
    (claim,) = expression["all_of"]
    placed = next(text["text"] for text in planned["event_texts"]
                  if (text["flow"], text["event"], text["param"]) == (BIGGORON_FLOW, "Event123", "ActorName"))
    theirs, ours = game.event_flow(game.read(BIGGORON_FLOW)), game.event_flow(mod[BIGGORON_FLOW])
    index = {named[0]: i for i, named in enumerate(theirs["events"])}
    assert string_parameter(theirs, "Event89", "ChallengeName")[1] == "SubEvent_GetSwordBigGoron"
    assert string_parameter(theirs, "Event89", "StepName")[1] == "Complete"
    assert string_parameter(theirs, "Event21", "GameDataName")[1] == "Npc_Goron_Biggoron_Adult_Talk"
    reached = flow_reach(ours)
    assert index["Event89"] in flow_reach(theirs) and index["Event89"] not in reached
    assert index["Event21"] in reached
    assert string_parameter(ours, "Event21", "GameDataName")[1] == claim
    for question in ("Event49", "Event238"):
        assert string_parameter(theirs, question, "GameDataName")[1] == "SubEvent_GetSwordBigGoron_IsCompleted_Exp"
    assert string_parameter(ours, "Event49", "GameDataName")[1] == expression["name"]
    assert string_parameter(ours, "Event238", "GameDataName")[1] == "SubEvent_GetSwordBigGoron_IsCompleted_Exp"
    # His plain talk in a seed that never starts the trade, wherever Link stands and however often he asked.
    asked = ("GetSwordBigGoron_Hurried_Npc_BigGoron", "Npc_Goron_Biggoron_Adult_DoArea_Right",
             "Npc_Goron_Biggoron_Adult_DoArea_Near")
    unstarted = {question: False for question in (
        "GetSwordBigGoron_IsAfterFirstShowBrokenSword_Npc_BigGoron", "SubEvent_GetSwordBigGoron_IsAfter_Step09_01_Exp",
        "SubEvent_GetSwordBigGoron_IsAfter_Step10_Exp", "GetSwordBigGoron_IsAfterShowPrescription_Biggoron_Adult",
        "SubEvent_GetSwordBigGoron_IsCompleted_Exp")}
    for given, *answers in itertools.product((False, True), repeat=1 + len(asked)):
        state = unstarted | dict(zip(asked, answers)) | {expression["name"]: given}
        endings = {said[-2:] if given else said[-1:] for said, _ in ways_through(ours, "Talk", state)}
        expected = ({(f"{BIGGORON_MESSAGES}:{asks}", f"{BIGGORON_MESSAGES}:{likes}")
                     for asks in ("Talk_04", "Talk_10") for likes in ("Talk_09", "Talk_11")} if given
                    else {(f"{BIGGORON_MESSAGES}:{label}",) for label in ("Talk_12", "Talk_16", "Talk_17")})
        assert endings and endings <= expected, (state, endings)
    assert string_parameter(ours, "Event123", "ActorName")[1] == placed
    for take in ("Event96", "Event106"):
        assert string_parameter(theirs, take, "Actor")[1] in ("Weapon_Sword_Giant", "Weapon_Sword_BrokenGiant")
        assert index[take] in flow_reach(theirs) and index[take] not in reached, take
    get_in = game.event_flow(mod[GET_IN_FLOW])
    wait = {named[0]: i for i, named in enumerate(get_in["events"])}["Event636"]
    assert get_in["events"][wait][-1] == "BigGoronSword_GetAndEquipCheck"
    assert wait in flow_reach(game.event_flow(game.read(GET_IN_FLOW))) and wait not in flow_reach(get_in)
    data = game.game_data_list(mod[GAME_DATA_LIST])["Data"]
    assert any(entry["Hash"] == (UINT, murmur3(claim)) for entry in data["Bool"])
    assert {"Hash": (UINT, murmur3(expression["name"])), "ResetTypeValue": (INT, 0), "SaveFileIndex": (INT, 0xFFFFFFFF),
            "Values": [[(UINT64, 0), (UINT64, murmur3(claim))]]} in data["BoolExp"]
    ordered = next(entry for entry in data["UInt"] if entry["Hash"] == (UINT, murmur3(SWORD_ORDERED_AT)))
    assert ordered["DefaultValue"] == (UINT, 1), ordered
    left = patched(patch, game, generated_plan(seedgen, "1", {"Gifts": ["Malon's Egg"]}))
    assert not {BIGGORON_FLOW, GET_IN_FLOW} & left.keys(), sorted(left)


EPONA_ESCAPES = [f"Sub_Get_Epona_EscapeRanch_EscapeFrom{way}" for way in ("A", "B", "C", "MainGate")]


def steps_and_bools(actor, action, given):
    if action == "EventExecuteProgressChallengeStep":
        return given["ChallengeName"], given["StepName"]
    if action == "EventTriggerSetGameDataBool":
        return given["GameDataName"], given["Value"] != bytes(4)
    return None


def talon_goes_home_with_epona(patch, game, seedgen):
    """A seed with Biggoron Quest among the Gifts holds no Pocket Egg, so the Pocket Cucco never wakes Talon. In its
    mod every way out of the ranch on Epona writes her quest Complete and then sets Talon back at the ranch. Without
    the group each way writes what the game's does, and Talon waits for the cucco."""
    theirs = game.event_flow(game.read(EPONA_FLOW))
    for gifts, after in ((["Cows", "Biggoron Quest"], ((TALON_BACK, True),)), (["Cows"], ())):
        mod = patched(patch, game, generated_plan(seedgen, "1", {"Gifts": gifts}))
        ours = game.event_flow(mod.get(EPONA_FLOW) or game.read(EPONA_FLOW))
        for escape in EPONA_ESCAPES:
            (written,) = {said for said, _ in ways_through(theirs, escape, {}, steps_and_bools)}
            assert written[-1] == ("Get_Epona", "Complete"), (escape, written)
            ways = {said for said, _ in ways_through(ours, escape, {}, steps_and_bools)}
            assert ways == {written + after}, (gifts, escape, ways)


EPONA_SONG_FLOW = "Event/EventFlow/SubEvent_GetEponaSong.bfevfl.zs"
STEP_CHECK = "GetEponaSong_StepCheck"
TALON_AWAKE = "Goto_HyruleCastle_IsAfter_Step03_02_Exp"
STEP_CHECK_ASKS = ("Get_StoneOfFire_IsCompleted_Exp", "Get_StoneOfWater_IsCompleted_Exp",
                   "IsArrived_LonLonRanch_AfterMalonAppear", TALON_AWAKE)


def malon_visits_wait_for_talon(patch, game, seedgen):
    """Malon's visits wait for Talon, so the castle's own Malon keeps her egg talk while he sleeps."""
    theirs = game.event_flow(game.read(EPONA_SONG_FLOW))
    planned = generated_plan(seedgen, "1", {})
    ours = game.event_flow(patched(patch, game, planned)[EPONA_SONG_FLOW])
    asked = string_parameter(ours, "Event37", "GameDataName")[1]
    (all_of,) = [expression["all_of"] for expression in planned["expressions"] if expression["name"] == asked]
    for answers in itertools.product((True, False), repeat=len(STEP_CHECK_ASKS)):
        state = dict(zip(STEP_CHECK_ASKS, answers, strict=True))
        answered = state | {asked: all(state[name] for name in all_of)}
        written = {said for said, _ in ways_through(ours, STEP_CHECK, answered, steps_and_bools)}
        expected = {said for said, _ in ways_through(theirs, STEP_CHECK, state, steps_and_bools)}
        assert written == (expected if state[TALON_AWAKE] else {()}), (state, written)


def darunias_dance(patch, game, seedgen):
    """In every seed Darunia's switch after his dance, which in the game asks whether the Fire quest is past
    SariaMelodyPlay, asks an expression of the mod's own that reads the played flag of his gift's scene. So he gives at
    the first Saria's Song whatever the quest's step, and never again. The flow is the game's but for that name."""
    for seed, settings in (("1", {}), ("2", {"Gifts": "Shuffled"})):
        mod = patched(patch, game, generated_plan(seedgen, seed, settings))
        expected = game.event_flow(game.read(FIRE_QUEST_FLOW))
        asked = string_parameter(expected, *DANCE_QUESTION[1:])
        assert asked[1] == "Get_StoneOfFire_IsAfter_SariaMelodyPlay_Exp", asked
        ours = game.event_flow(mod[FIRE_QUEST_FLOW])
        asked[1] = string_parameter(ours, *DANCE_QUESTION[1:])[1]
        assert ours == expected, settings
        data = game.game_data_list(mod[GAME_DATA_LIST])["Data"]
        assert {"Hash": (UINT, murmur3(asked[1])), "ResetTypeValue": (INT, 0), "SaveFileIndex": (INT, 0xFFFFFFFF),
                "Values": [[(UINT64, 0), (UINT64, murmur3(DARUNIA_DANCE))]]} in data["BoolExp"], settings


def darunias_son(patch, game, seedgen):
    """In every seed Darunia's son rolls until he is stopped, whatever the Fire quest's step. His entry for a son no
    bomb has hit holds instead while his gift has not opened the door, still reversed, with the actions and events of
    his schedule at the quest's StopDaruniaJr: the roll, its near event and the talk that opens once he is stopped. His
    entries for the Fire quest complete hold only once his gift has opened the door. Each asks an expression of the
    mod's own that joins the entry's own flag and the door's flag, so while the door's flag is unset the rolling entry
    is the only one that holds, with the Fire Temple finished or not. His schedule is the game's but for those, and its
    size table entry is the game's raised by what its size rounded up to 32 bytes grew. Seed 1 at the defaults shuffles
    his place, and seed 2 leaves every gift group out."""
    door = DARUNIA_JR_GIFT["flag"]
    stop = copied_schedule(game, DARUNIA_JR_ROLLING["copy_of"])
    game_entries = dict(read_size_table(zstd.decompress(game.read(SIZE_TABLE)))[1])
    for seed, settings in (("1", {}), ("2", {"Gifts": []})):
        mod = patched(patch, game, generated_plan(seedgen, seed, settings))
        expected = byml(game.read(DARUNIA_JR_SCHEDULE))
        rolling = next(e for e in expected["ConditionalSchedule"] if e["ConditionFlag"] == DARUNIA_JR_GIFT["replaces"])
        rolling |= {"ConditionFlag": door, "ActionSchedule": stop["ActionSchedule"], "EventEntry": stop["EventEntry"]}
        ours = byml(mod[DARUNIA_JR_SCHEDULE])
        grown = load_size(len(mod[DARUNIA_JR_SCHEDULE]), 0) - load_size(len(game.read(DARUNIA_JR_SCHEDULE)), 0)
        entries = dict(read_size_table(zstd.decompress(mod[SIZE_TABLE]))[1])
        key = size_key(DARUNIA_JR_SCHEDULE)
        assert grown > 0 and entries[key] == game_entries[key] + grown, (settings, entries[key], game_entries[key])
        data = game.game_data_list(mod[GAME_DATA_LIST])["Data"]
        for theirs, entry in zip(expected["ConditionalSchedule"][1:], ours["ConditionalSchedule"][1:], strict=True):
            own = theirs["ConditionFlag"]
            joined = {"Hash": (UINT, murmur3(entry["ConditionFlag"])), "ResetTypeValue": (INT, 0),
                      "SaveFileIndex": (INT, 0xFFFFFFFF),
                      "Values": [[(UINT64, DARUNIA_JR_AFTER_TEMPLE[own]), (UINT64, murmur3(own))],
                                 [(UINT64, 0), (UINT64, murmur3(door))], [(UINT64, 3)]]}
            assert joined in data["BoolExp"], (settings, own, entry["ConditionFlag"])
            theirs["ConditionFlag"] = entry["ConditionFlag"]
        assert ours == expected, settings


DAMPES_RACE_FLOW = "Event/EventFlow/MiniGame_DampeRace.bfevfl.zs"
GRAVEYARD_ADULT_STATIC = "Banc/Graveyard/Graveyard_Adult_Static.bcett.byml.zs"
DAMPE_RACING = 14077875928505556003
# Every mod's next events in Dampé's race: the event that each sends on and the event it goes on to.
DAMPES_RACE_NEXTS = [
    # The race's result picks its chest by the count of the races won, and a finish counts only for a Link with the
    # Hookshot in his pouch. Opening the first chest or the heart piece's counts instead, and the count goes on to the
    # step RetryCheck, as every other chest's opening does.
    ("Event442", "Event33"),
    ("Event201", "Event35"),
    ("Event200", "Event35"),
    ("Event112", "Event20"),
    # Navi says nothing of the Hookshot after the first chest.
    ("Event121", "Event198"),
    # The first chest is told of and appears at every finish until it is opened, with no word of the Hookshot, and
    # Dampé's talk before a race tells nothing of his treasure.
    ("Event277", "Event276"),
    ("Event276", "Event353"),
    ("Event86", "Event56"),
    # Every race is the timed one, and the timer leaves the screen for every Link at the goal and at a lost race's end.
    ("Event129", "Event131"),
    ("Event98", "Event99"),
    ("Event226", "Event158"),
    # His first talk at the step FinishAfterTalk with the first chest open, and his talk when Link will not race again,
    # show the way out and lift Link.
    ("Event415", "Event221"),
    ("Event207", "Event221"),
]


def dampes_race(patch, game, seedgen):
    """In every seed Dampé's race ends at its first chest until that chest is opened, whatever Link owns, and a "no" to
    racing again after any chest lifts Link to the ledge by the exit, which takes the Hookshot in the game. The race's
    flow is the game's but for the DAMPES_RACE_NEXTS and his exit talk's warp, which names an anchor of his on the
    ledge in place of one in front of him. Seed 2 shuffles every gift group."""
    placement = game.placement(game.read(GRAVEYARD_ADULT_STATIC))
    names = {a["Hash"]: a.get("Name") for a in placement["Actors"]}
    linked = {names.get(link["Dst"]) for link in actor(placement, DAMPE_RACING)["Links"]}
    assert {"PlayerPos1", "ExitLookPos"} <= linked, linked
    for seed, settings in (("1", {}), ("2", {"Gifts": "Shuffled"})):
        mod = patched(patch, game, generated_plan(seedgen, seed, settings))
        expected = game.event_flow(game.read(DAMPES_RACE_FLOW))
        warp = string_parameter(expected, "Event295", "InstanceName")
        assert warp[1] == "PlayerPos1", warp
        warp[1] = "ExitLookPos"
        events = {named[0]: named for named in expected["events"]}
        for event, next_event in DAMPES_RACE_NEXTS:
            before = list(events[event])
            sent_on(expected, event, next_event)
            # A switch keeps the cases it has, so a row that names where an event already goes changes nothing.
            assert list(events[event]) != before, event
        assert game.event_flow(mod[DAMPES_RACE_FLOW]) == expected, settings


DAMPES_RACE_CHESTS = ("AppearHookShot", "AppearHeartPiece", "AppearRupee", "AppearRupeeLow")


def dampes_race_again(patch, game, seedgen):
    """Every way through opening the chest at the goal of Dampé's race writes the race's step RetryCheck last, at which
    his talk asks whether Link will race again, whichever chest the race's result put there and whether or not a race
    was won before."""
    flow = game.event_flow(patched(patch, game, generated_plan(seedgen, "1", {}))[DAMPES_RACE_FLOW])
    for chest, won in itertools.product(DAMPES_RACE_CHESTS, (False, True)):
        state = {"Minigame_DampeRace_TreasureBoxState": chest, "MiniGame_DampeRace_IsClearLeastOnce": won}
        ways = list(ways_through(flow, "MiniGame_DampeRace_OpenGoalTBox", state, talks_and_steps))
        assert ways and all(said[-1:] == ("RetryCheck",) for said, _ in ways), (chest, won, ways)


GATEKEEPER_FLOW = "Event/EventFlow/Npc_Gerudo_006.bfevfl.zs"
# The saved values her talk asks: the pass, her talked flag, and whether the Spirit quest is past the walk into the
# desert. Her first talk sets the gate's flag.
PASS_HELD = "IsGet.Item_Token_Gerudo"
GATEKEEPER_TALKED = "HaveTalked_Special.Npc_Gerudo_006_Talk_Event8"
PAST_THE_DESERT = "SageOfSpirit_IsAfter_Step03_Exp"
GATE_OPEN = "Gerudo_phantomdesert_gate"
# "You've mastered the desert, you say?", in her talk after the desert.
MASTERED = "EventFlowMsg/Npc_Gerudo_006:Talk_09"


def talks_and_steps(actor, action, given):
    if action == "EventExecuteProgressChallengeStep":
        return given["StepName"]
    return talks(actor, action, given)


def gatekeeper(patch, game, seedgen):
    """Where Link can hold the Gerudo Pass apart from the rescue, with "Gerudo Pass" ticked or the pass started, the
    gatekeeper talks only to a Link who holds it. In the mod, for a Link with it whom she has not talked to, every way
    through her talk opens the gate and marks her talked, and after that no way writes anything or says that he has
    mastered the desert. No way writes the Spirit quest's step, with the songs shuffled or at Vanilla, with the
    carpenters free from the start too. With the place left out and no pass started, every way through her talk says
    what the game's does and sets the same flags."""
    states = [{PASS_HELD: held, GATEKEEPER_TALKED: talked, GATE_OPEN: talked, PAST_THE_DESERT: crossed}
              for held, talked, crossed in itertools.product((False, True), repeat=3)]
    for settings in ({"Songs": "Shuffled among themselves", "Gifts": ["Gerudo Pass"]},
                     {"Songs": "Vanilla", "Gifts": ["Gerudo Pass"]},
                     {"Songs": "Shuffled among themselves", "Gerudo Fortress": "Free", "Gifts": ["Gerudo Pass"]},
                     {"Songs": "Vanilla", "Gifts": [], "Start with": ["Gerudo Pass"]}):
        mod = patched(patch, game, generated_plan(seedgen, "1", settings))
        assert GATEKEEPER_FLOW in mod, "the mod leaves her flow as the game's"
        ours = game.event_flow(mod[GATEKEEPER_FLOW])
        asked = string_parameter(ours, "Event106", "GameDataName")[1]
        data = game.game_data_list(mod[GAME_DATA_LIST])["Data"]
        assert {"Hash": (UINT, murmur3(asked)), "ResetTypeValue": (INT, 0), "SaveFileIndex": (INT, 0xFFFFFFFF),
                "Values": [[(UINT64, 0), (UINT64, murmur3(GATEKEEPER_TALKED))]]} in data["BoolExp"], (settings, asked)
        for state in (state for state in states if state[PASS_HELD]):
            ways = list(ways_through(ours, "Talk", state | {asked: state[GATEKEEPER_TALKED]}, talks_and_steps))
            assert ways, (settings, state)
            for said, end in ways:
                assert all(note.startswith("EventFlowMsg/") for note in said), (settings, state, said)
                if not state[GATEKEEPER_TALKED]:
                    assert end == state | {asked: False, GATE_OPEN: True, GATEKEEPER_TALKED: True}, (settings, said)
                else:
                    assert MASTERED not in said, (settings, state, said)
                    assert end == state | {asked: True}, (settings, state, said)
    left_out = patched(patch, game, generated_plan(seedgen, "1", {"Gifts": []}))
    theirs = game.event_flow(game.read(GATEKEEPER_FLOW))
    ours = game.event_flow(left_out[GATEKEEPER_FLOW])
    for state in states:
        assert list(ways_through(ours, "Talk", state)) == list(ways_through(theirs, "Talk", state)), state


def time_runs_from_the_start(patch, game, seedgen):
    """In every seed a new game starts with the world's time running and free to pass 15:00 into the night. The game
    holds the time until the owl's scene on the child's first walk into Hyrule Field sets the first value, and stops the
    afternoon at 15:00 until Impa's send-off film has played, which the second value records. Seed 2 plays the opening,
    so its plan starts no scene of the opening played."""
    for seed, settings in (("1", {}), ("2", {"Opening": "Played", "Cutscenes": "Played"})):
        mod = patched(patch, game, generated_plan(seedgen, seed, settings))
        data = game.game_data_list(mod[GAME_DATA_LIST])["Data"]
        for name in ("HyruleField_ArriveEntrance", "HavePlayedEvent.Dm_HrlField_0020"):
            started = next(entry for entry in data["Bool"] if entry["Hash"] == (UINT, murmur3(name)))
            assert started["DefaultValue"] == (BOOL, 1), (seed, name, started)


def with_lizalfos_standing(placement):
    """Dodongo's Cavern's parsed placement with each of its Lizalfos placed with no wait for a scene."""
    for hashes in CAVERN_LIZALFOS.values():
        for lizalfos in hashes:
            dynamic = actor(placement, lizalfos)["Dynamic"]
            assert dynamic["IsIntendedForEventAppear"] == (BOOL, 1), (lizalfos, dynamic)
            dynamic["IsIntendedForEventAppear"] = (BOOL, 0)
    return placement


def lizalfos_stand(patch, game, seedgen):
    """In every seed Dodongo's Cavern's Lizalfos stand in their rooms from the start, whichever door Link comes in by.
    The game places each room's pair waiting for its front door's scene, and creates the pair on that scene or on the
    room's saved value. Every mod places the four with no wait and changes nothing else in the file, and a new game
    starts both values true. Seed 1 shuffles the cavern's chests, which its mod writes into the same file."""
    expected = with_lizalfos_standing(game.placement(game.read(DODONGO_STATIC)))
    assert game.placement(every_mod(patch, game)[DODONGO_STATIC]) == expected
    planned = generated_plan(seedgen, "1", {})
    assert any(DODONGO_STATIC in chest["files"] for chest in planned["chests"])
    mod = mod_files(patch, game, planned)
    placement = game.placement(mod[DODONGO_STATIC])
    data = game.game_data_list(mod[GAME_DATA_LIST])["Data"]
    for name, hashes in CAVERN_LIZALFOS.items():
        for lizalfos in hashes:
            assert actor(placement, lizalfos)["Dynamic"]["IsIntendedForEventAppear"] == (BOOL, 0), lizalfos
        started = next(entry for entry in data["Bool"] if entry["Hash"] == (UINT, murmur3(name)))
        assert started["DefaultValue"] == (BOOL, 1), (name, started)


def pierre_stands_from_the_start(patch, game, seedgen):
    """In every seed a new game starts with Pierre standing at each of his 16 places. His figure at a place is present
    while its value holds, and the place's call area and sparkle while it does not."""
    plan = generated_plan(seedgen, "1", {})
    spots = [name for name in plan["start_values"] if name.startswith("Appear_SCARECROW_")]
    assert len(spots) == 16, spots
    data = game.game_data_list(patched(patch, game, plan)[GAME_DATA_LIST])["Data"]
    for name in spots:
        started = next(entry for entry in data["Bool"] if entry["Hash"] == (UINT, murmur3(name)))
        assert started["DefaultValue"] == (BOOL, 1), (name, started)


FIRE_TEMPLE_MODULE = re.compile(r"Logic/FireTemple_\w+\.logic\.module\.ainb")


def fire_temple_cell_chests_never_lock(patch, game, seedgen):
    """In the game each chest in a Goron's cell in the Fire Temple stays locked until the saved value its Goron's talk
    writes holds, and the Goron is gone once the Fire quest is complete. In every seed each saved value the lock of a
    Fire Temple chest reads starts true."""
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    from quests import Ainb
    locks = set()
    for path in filter(FIRE_TEMPLE_MODULE.fullmatch, game.files):
        module = Ainb(game.read(path))
        for node in module.nodes:
            if node["name"] != "ActorLogicTreasureBox":
                continue
            unlock = {"inputs": [wire for wire in node["inputs"] if wire[:2] == ("bool", "Unlock")]}
            for source, _ in module.sources(unlock):
                locks |= {module.nodes[i]["strings"]["GameDataNameBool"] for i in {source, *module.upstream(source)}
                          if module.nodes[i]["name"] == "HoldGameDataGetBoolSimple"}
    assert len(locks) == 9, sorted(locks)
    data = game.game_data_list(mod_files(patch, game, generated_plan(seedgen, "1", {}))[GAME_DATA_LIST])["Data"]
    started = {entry["Hash"][1]: entry["DefaultValue"] for entry in data["Bool"]}
    locked = sorted(name for name in locks if started[murmur3(name)] != (BOOL, 1))
    assert not locked, locked


ADULT_START = {"Age": "Adult", "Door of Time": "Open", "Kokiri Forest": "Open"}


def the_quest_log_is_open_from_the_start(patch, game, seedgen):
    """The owl's talk on the child's first walk out of Kokiri Forest is the scene that opens the quest log, and every
    seed starts that talk played. So every new game has the log open."""
    for settings in ({}, ADULT_START):
        mod = patched(patch, game, generated_plan(seedgen, "1", settings))
        data = game.game_data_list(mod[GAME_DATA_LIST])["Data"]
        name = "UI_IsFinishChallengeMenuOpenEvent"
        started = next(entry for entry in data["Bool"] if entry["Hash"] == (UINT, murmur3(name)))
        assert started["DefaultValue"] == (BOOL, 1), (settings, started)


LOCATIONS = "RSDB/Location.Product.111.rstbl.byml.zs"
JABU_FLOW = "Event/EventFlow/Get_StoneOfWater.bfevfl.zs"
DODONGO_SCENE_FLOW = "Event/EventFlow/Dm_DodongoCave_0000.bfevfl.zs"


def every_area_is_visited_from_the_start(patch, game, seedgen):
    """The Map tab, the world map and a neighbor's exits show an area only once it is visited, and the scene the game
    plays on a first arrival is what marks most areas visited. In a child's and an adult's new game every area of the
    game's own list is visited."""
    rows = byml(zstd.decompress(game.read(LOCATIONS), zstd_dict=game.zs_dictionary))
    areas = [re.fullmatch(r"Work/Location/(\w+)\.game__location__Location\.gyml", row["__RowId"])[1] for row in rows]
    for settings in ({}, ADULT_START):
        data = game.game_data_list(patched(patch, game, generated_plan(seedgen, "1", settings))[GAME_DATA_LIST])
        started = {entry["Hash"][1]: entry["DefaultValue"] for entry in data["Data"]["Bool"]}
        unvisited = [area for area in areas if started[murmur3(f"IsVisitLocation.{area}")] != (BOOL, 1)]
        assert not unvisited, (settings, unvisited)


def the_field_owls_amiibo_is_held_from_the_start(patch, game, seedgen):
    """The owl's talk on the child's first walk into Hyrule Field gives the amiibo item, Pouch_Amiibo, which the Items
    tab shows only while it is held and a shop asks for before it offers Zelda Notes. Every seed starts that talk
    played, so a child's and an adult's new game hold the item as after the talk."""
    for settings in ({}, ADULT_START):
        data = game.game_data_list(patched(patch, game, generated_plan(seedgen, "1", settings))[GAME_DATA_LIST])
        started = {entry["Hash"][1]: entry["DefaultValue"] for kind in ("Bool", "Int") for entry in data["Data"][kind]}
        held = {name: started[murmur3(name)] for name in ("IsGet.Pouch_Amiibo", "PouchData.Pouch_Amiibo.StockNum")}
        assert held == {"IsGet.Pouch_Amiibo": (BOOL, 1), "PouchData.Pouch_Amiibo.StockNum": (INT, 1)}, (settings, held)


CASTLE_QUEST_FLOW = "Event/EventFlow/Goto_HyruleCastle.bfevfl.zs"
FIELDS_FIRST_LIGHT = "HyruleField_ChangeENV"
FIELD_FROM_THE_BRIDGE = "Event42"


def written_values(flow, entry):
    written = []
    for index in sorted(reached(flow, entry)):
        _, header, *rest = flow["events"][index]
        if header[0] == 0 and rest[0]:
            names, values = rest[0]
            given = {name: value[1] for (_, name), value in zip(names[1:], values)}
            written += [given["GameDataName"]] if "GameDataName" in given else []
    return written


def sarias_farewell_leaves_the_fields_light(patch, game, seedgen):
    """Saria's farewell on the forest's bridge sets HyruleField_ChangeENV, which gives Hyrule Field the palette
    MainField_Bluesky_First, and only the field owl's talk clears it. Every seed starts that talk played, so in every
    seed the farewell leaves the value alone, and plays its scenes and sends Link to the field as in the game."""
    farewell = "KokiriForest_ArriveLostWood"
    theirs = game.event_flow(game.read(CASTLE_QUEST_FLOW))
    assert FIELDS_FIRST_LIGHT in written_values(theirs, farewell)
    for settings in ({}, {"Skip": []}):
        mod = patched(patch, game, generated_plan(seedgen, "1", settings))
        ours = game.event_flow(mod.get(CASTLE_QUEST_FLOW) or game.read(CASTLE_QUEST_FLOW))
        assert FIELDS_FIRST_LIGHT not in written_values(ours, farewell), settings
        assert transitions(ours, farewell) == transitions(theirs, farewell), settings
        assert FIELD_FROM_THE_BRIDGE in {ours["events"][i][0] for i in reached(ours, farewell)}, settings


def first_visit_scenes(patch, game, seedgen):
    """Jabu-Jabu's swallow plays the belly's first scene with no test of a flag, and in every seed it goes on past the
    scene. Dodongo's Cavern's played flag also keeps its first cracked wall gone, so it starts unplayed, and in every
    seed its first scene plays its banner alone."""
    swallow = "StoneOfWater_ArriveJabuJabuBelly"
    assert "Dm_InsideJabu_Jabu_0000" in transitions(game.event_flow(game.read(JABU_FLOW)), swallow)
    for settings in ({}, {"Skip": []}):
        mod = patched(patch, game, generated_plan(seedgen, "1", settings))
        assert "Dm_InsideJabu_Jabu_0000" not in transitions(game.event_flow(mod[JABU_FLOW]), swallow), settings
        scene = game.event_flow(mod[DODONGO_SCENE_FLOW])
        assert [scene["events"][i][0] for i in reached(scene, "C01")] == ["Event11"], settings


DROP_RULES = "GameParameter/DropGlobalParam/Default.game__drop__DropGlobalParam.bgyml"
DEKU_NUT = "Work/Actor/Obj_DekuNut.engine__actor__ActorParam.gyml"


def deku_nuts_drop_from_the_start(patch, game, seedgen):
    """A pot, grass or a crate that draws a Deku Nut gives a Green Rupee in its place while the nut's row of the drop
    rules' DropUnlockCondition names a value that is false, and a pot before a boss passes the nut over. The game's row
    waits for the first walk into the Deku Tree. In a child's and an adult's new game the row names a value that starts
    true, the rest of the rules are the game's, and the file keeps its size."""
    theirs = byml(game.read(DROP_RULES))
    row = next(row for row in theirs["DropLotteryMasterData"]["DropUnlockCondition"] if row["Actor"] == DEKU_NUT)
    assert row["GameDataName"] == "Get_StoneOfForest_IsAfter_GoInside_Exp", row
    for settings in ({}, ADULT_START):
        mod = mod_files(patch, game, generated_plan(seedgen, "1", settings))
        assert len(mod[DROP_RULES]) == len(game.read(DROP_RULES)), settings
        ours = byml(mod[DROP_RULES])
        row["GameDataName"] = next(row for row in ours["DropLotteryMasterData"]["DropUnlockCondition"]
                                   if row["Actor"] == DEKU_NUT)["GameDataName"]
        assert ours == theirs, settings
        data = game.game_data_list(mod[GAME_DATA_LIST])["Data"]["Bool"]
        started = next(entry for entry in data if entry["Hash"] == (UINT, murmur3(row["GameDataName"])))
        assert started["DefaultValue"] == (BOOL, 1), (settings, row)


QUEST_TABLE = "RSDB/Challenge.Product.111.rstbl.byml.zs"
LOST_DOG_QUEST = "Work/Challenge/SubEvent_FindRichard.game__challenge__Challenge.gyml"
LETTER_SHOWN_AT_THE_GATE = "Npc_Hylia_Soldier_003_GateOpen"
LOST_DOG_MODULES = ["Logic/HrlMarket_Child_Dog_Prefab_7574.logic.module.ainb",
                    "Logic/Market_Child_Prefab_f3a2.logic.module.ainb"]
# The Happy Mask Shop's keeper, its door, and the child outside it.
MASK_SHOP_MODULES = ["Logic/Market_Child_Prefab_0a39.logic.module.ainb",
                     "Logic/Market_Child_Prefab_7c39.logic.module.ainb",
                     "Logic/Market_Child_Prefab_7dcb.logic.module.ainb"]


def lost_dog_from_the_start(patch, game, seedgen):
    """The game keeps the lost dog in the house until Kakariko's gate guard takes Zelda's Letter: his quest waits for
    the guard's flag, and his two modules make the lost Richards and take away the one beside his owner only while it
    holds. In a child's and an adult's new game the quest waits on nothing, each of the modules' readers of the flag
    reads a value that starts true, the rest of each file is the game's, and the Happy Mask Shop's modules still follow
    the letter."""
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    from quests import Ainb  # quests.py reads the game through this file, so it is imported here
    table = byml(zstd.decompress(game.read(QUEST_TABLE)))
    row, = (row for row in table if row["__RowId"] == LOST_DOG_QUEST)
    assert row.pop("DependFlagName") == LETTER_SHOWN_AT_THE_GATE, row
    for settings in ({}, ADULT_START):
        mod = mod_files(patch, game, generated_plan(seedgen, "1", settings))
        assert byml(zstd.decompress(mod[QUEST_TABLE])) == table, settings
        data = game.game_data_list(mod[GAME_DATA_LIST])["Data"]["Bool"]
        for path in LOST_DOG_MODULES:
            expected, ours = Ainb(game.read(path)).nodes, Ainb(mod[path]).nodes
            readers = [i for i, node in enumerate(expected)
                       if node["strings"].get("GameDataNameBool") == LETTER_SHOWN_AT_THE_GATE]
            assert readers, path
            name = ours[readers[0]]["strings"]["GameDataNameBool"]
            for i in readers:
                expected[i]["strings"]["GameDataNameBool"] = name
            assert ours == expected, (settings, path)
            assert len(mod[path]) == len(game.read(path)), (settings, path)
            started = next(entry for entry in data if entry["Hash"] == (UINT, murmur3(name)))
            assert started["DefaultValue"] == (BOOL, 1), (settings, path, name)
        for path in MASK_SHOP_MODULES:
            assert mod.get(path, game.read(path)) == game.read(path), (settings, path)


LIGHT_QUEST = "Work/Challenge/SageOfLight.game__challenge__Challenge.gyml"


def forced_steps(patch, game):
    """A step the plan forces names the plan's flag in the quest table, as the Forest quest's Step03 names the
    Hookshot's record, so the game moves the quest on from that step once the flag holds. The rest of the table is every
    mod's. The flag's name grows the table, and its size table entry grows by as much, as the game loads a table in a
    heap its entry sizes."""
    theirs = byml(zstd.decompress(every_mod(patch, game)[QUEST_TABLE]))
    mod = mod_files(patch, game, plan([]) | {
        "forced_steps": [{"quest": "SageOfLight", "step": "Ready", "flag": PASS_HELD}]})
    light = next(row for row in theirs if row["__RowId"] == LIGHT_QUEST)
    ready, = (step for step in light["Steps"] if step["Name"] == "Ready")
    assert ready["ForceProgressGameData"] == "", ready
    ready["ForceProgressGameData"] = PASS_HELD
    assert byml(zstd.decompress(mod[QUEST_TABLE])) == theirs
    sizes = [len(zstd.decompress(data)) for data in (game.read(QUEST_TABLE), mod[QUEST_TABLE])]
    assert load_size(sizes[1], 0) > load_size(sizes[0], 0), sizes
    game_entry = dict(read_size_table(zstd.decompress(game.read(SIZE_TABLE)))[1])[size_key(QUEST_TABLE)]
    entry = dict(read_size_table(zstd.decompress(mod[SIZE_TABLE]))[1])[size_key(QUEST_TABLE)]
    assert entry == game_entry + load_size(sizes[1], 0) - load_size(sizes[0], 0), (entry, game_entry, sizes)


def started_songs(patch, game, seedgen):
    """A seed that starts with songs knows them from a new game on, with the songs shuffled or not, and as an adult:
    its mod's list starts both records of each started song set, and of no other song."""
    started = {"Sun's Song": "Item_Melody_SunSong", "Minuet of the Forest": "Item_Melody_ForestMinuet"}
    for settings in ({"Songs": "Vanilla"}, {"Songs": "Shuffled among themselves"}, ADULT_START):
        mod = patched(patch, game, generated_plan(seedgen, "1", settings | {"Start with": list(started)}))
        data = game.game_data_list(mod[GAME_DATA_LIST])["Data"]

        def started_as(name):
            return next(entry for entry in data["Bool"] if entry["Hash"] == (UINT, murmur3(name)))["DefaultValue"]
        for song in START_SONGS:
            for record in ("IsGet", "HavePlayedGetEvent"):
                name = f"{record}.{song}"
                assert started_as(name) == (BOOL, int(song in started.values())), (settings, name)
        if settings == ADULT_START:
            assert started_as("Sequence_IsChildhood") == (BOOL, 0)


def assert_pickup_copy(game, mod, item, copy):
    ours = game.pack(mod[f"Pack/Actor/{copy}.pack.zs"])
    theirs = game.pack(game.read(f"Pack/Actor/{item}.pack.zs"))
    pickup = game.pack(game.read(f"Pack/Actor/{PICKUP_TEMPLATE}.pack.zs"))
    components = resolved(ours, f"Actor/{copy}.engine__actor__ActorParam.bgyml")["Components"]
    own = resolved(theirs, f"Actor/{item}.engine__actor__ActorParam.bgyml")["Components"]
    template = resolved(pickup, f"Actor/{PICKUP_TEMPLATE}.engine__actor__ActorParam.bgyml")["Components"]
    for ref in ("ActorNameRef", "ModelInfoRef", "AnimationRef"):
        assert components[ref] == own[ref], (item, ref)
    for ref in ("AttentionSenderRef", "ELinkRef", "SLinkRef"):
        assert components[ref] == template[ref], (item, ref)
    gives = ("PouchActor", "BundleActor", "BundleActorNum")
    pouch = resolved(ours, components["PouchContentRef"].lstrip("?"))
    item_pouch = resolved(theirs, own["PouchContentRef"].lstrip("?"))
    assert {key: pouch.get(key) for key in gives if key in item_pouch} == \
        {key: item_pouch[key] for key in gives if key in item_pouch}, (item, pouch)


def loose_items(patch, game):
    planned = [(*IMPAS_HOUSE_HEART_PIECE, "Item_Arrow_Fire"), (*GOHMA_HEART_CONTAINER, "Obj_Heart_Piece"),
               (*LON_LON_HEART_PIECE, "Obj_Heart_Container"), (*LAKE_HEART_PIECE, "TBox_Rupee_Red")]
    mod = patched(patch, game, plan([], loose_items=planned))
    copies = {item: f"Obj_PickupShield_{item}" for item in ("Item_Arrow_Fire", "TBox_Rupee_Red")}
    actor_info = {row["__RowId"]: row for row in byml(zstd.decompress(game.read(ACTOR_INFO)))}
    placements = {}
    for h, paths, item in planned:
        for path in paths:
            spot = actor(placements.setdefault(path, game.placement(game.read(path))), h)
            spot["Gyaml"] = copies.get(item, item)
            if item in copies:
                depth = max(0.0, -as_float(actor_info[item]["ModelAabbMin"]["Y"]))
                spot["Translate"][1] = float_node(as_float(spot["Translate"][1]) + depth)
    packs = [f"Pack/Actor/{copy}.pack.zs" for copy in copies.values()]
    tables = [ACTOR_INFO, GAME_ACTOR_INFO, POUCH_ACTOR_INFO]
    assert sorted(mod) == sorted([*placements, *packs, *tables, SIZE_TABLE]), sorted(mod)
    for path, placement in placements.items():
        assert game.placement(mod[path]) == placement, path
    for item, copy in copies.items():
        assert_pickup_copy(game, mod, item, copy)

    rows = every_mod_rows(game, tables)
    for path in tables:
        ours = {row["__RowId"]: row for row in byml(zstd.decompress(mod[path]))}
        assert ours.keys() - rows[path].keys() == set(copies.values()), path
        assert all(ours[name] == row for name, row in rows[path].items()), path
        for item, copy in copies.items():
            if path == ACTOR_INFO:
                for key in ("ActorName", "FmdbName", "ModelProjectName", "AnimationResources"):
                    assert ours[copy][key] == rows[path][item][key], (item, key)
            else:
                expected = rows[path][PICKUP_TEMPLATE if path == GAME_ACTOR_INFO else item]
                assert ours[copy] == expected | {"__RowId": copy}, (path, item)
    entries = dict(read_size_table(zstd.decompress(mod[SIZE_TABLE]))[1])
    for path in packs:
        size = len(zstd.decompress(mod[path], zstd_dict=game.pack_dictionary))
        assert entries[size_key(path)] == load_size(size, PACK_OVERHEAD), path


# AwardDungeonItem's branch for an item that is none of the game's map, compass and boss key, and the end of the
# routine, where the branch goes in a mod with no copy of a dungeon item.
NONE_OF_THE_THREE, AWARD_DONE = 0x3C46E14, 0x3C46E6C
MMH3, SET_BOOL_BY_HASH = 0x1739E0, 0x682B20
# Zero space after the program's code that no built-in patch of Lichii writes, from its second solver steps routine to
# its sound gate (src/core/file_sys/patch_manager.cpp, Kaepora-HQ/Lichii nx2 at b1510716d3).
COPIES_ROOM = range(0x3C464FC, 0x3C46800)


# The game's small key gives itself through the pouch add's case that counts it for the dungeon Link stands in, and its
# pouch content names the game's key. A copy of it gives itself through NotPushToPouch, as the map, the compass and the
# boss key do, by a pouch content of its own, which holds the case by the hash of its name.
SMALL_KEY = "Item_Dungeon_SmallKey"
NOT_PUSH_TO_POUCH = murmur3("NotPushToPouch")


def assert_dungeon_item_copies(game, mod, copies, other_actors):
    """Each copy of a dungeon item named for its dungeon is an item of its own: its item's pack under its name, which
    it gives itself by, its item's rows, and its item's two icons, each file with its row in the size table. A small
    key's copy gives itself through NotPushToPouch and, as a map is, is not stockable. The mod's rows add the copies
    and the other actors alone, and are returned by table."""
    tables = [ACTOR_INFO, GAME_ACTOR_INFO, POUCH_ACTOR_INFO]
    rows = every_mod_rows(game, tables)
    ours = {path: {row["__RowId"]: row for row in byml(zstd.decompress(mod[path]))} for path in tables}
    for path in tables:
        assert ours[path].keys() - rows[path].keys() == {*copies, *other_actors}, path
    entries = dict(read_size_table(zstd.decompress(mod[SIZE_TABLE]))[1])
    game_entries = dict(read_size_table(zstd.decompress(game.read(SIZE_TABLE)))[1])
    for copy, item in copies.items():
        files_of = game.pack(mod[f"Pack/Actor/{copy}.pack.zs"])
        theirs = game.pack(game.read(f"Pack/Actor/{item}.pack.zs"))
        components = resolved(files_of, f"Actor/{copy}.engine__actor__ActorParam.bgyml")["Components"]
        own = resolved(theirs, f"Actor/{item}.engine__actor__ActorParam.bgyml")["Components"]
        changed = {"ActorNameRef": f"?ActorSystem/ActorName/{copy}.engine__actor__ActorName.bgyml"}
        deal = {}
        if item == SMALL_KEY:
            pouch = f"Component/PouchContentParam/{copy}.game__component__PouchContentParam.bgyml"
            changed["PouchContentRef"] = f"?{pouch}"
            assert byml(files_of.pop(pouch)) == {
                "$parent": "Work/" + own["PouchContentRef"].removeprefix("?").removesuffix(".bgyml") + ".gyml",
                "PouchActor": f"Work/Actor/{copy}.engine__actor__ActorParam.gyml",
                "SpecialDeal": (UINT, NOT_PUSH_TO_POUCH), "EnableStock": (BOOL, 0)}, copy
            deal = {"PouchSpecialDeal": "NotPushToPouch", "PouchStockable": (BOOL, 0)}
        assert components == own | changed, copy
        files_of.pop(f"Actor/{copy}.engine__actor__ActorParam.bgyml")
        theirs.pop(f"Actor/{item}.engine__actor__ActorParam.bgyml")
        assert files_of == theirs, copy
        assert ours[ACTOR_INFO][copy] == rows[ACTOR_INFO][item] | {"__RowId": copy, "ActorName": copy}, copy
        assert ours[GAME_ACTOR_INFO][copy] == rows[GAME_ACTOR_INFO][item] | {"__RowId": copy}, copy
        assert ours[POUCH_ACTOR_INFO][copy] == rows[POUCH_ACTOR_INFO][item] | {"__RowId": copy} | deal, copy
        for folder, end in (("Icon", ""), ("IconSh", "_Sh")):
            icon = f"UI/Tex/{folder}/{copy}{end}.bntx.zs"
            assert zstd.decompress(mod[icon]) == zstd.decompress(game.read(f"UI/Tex/{folder}/{item}{end}.bntx.zs")), icon
        # Each file of a copy has the row the game's rule for its kind of file gives it: its size rounded up to 32, plus
        # what the game's own row for the item's file of that kind adds to that file's size.
        for kind, dictionary in (("Pack/Actor/{}.pack.zs", game.pack_dictionary), ("UI/Tex/Icon/{}.bntx.zs", None),
                                 ("UI/Tex/IconSh/{}_Sh.bntx.zs", None)):
            def size(data):
                return len(zstd.decompress(data, zstd_dict=dictionary) if dictionary else zstd.decompress(data))
            mine, its = kind.format(copy), kind.format(item)
            overhead = game_entries[size_key(its)] - load_size(size(game.read(its)), 0)
            assert entries[size_key(mine)] == load_size(size(mod[mine]), overhead), (mine, overhead)
    return ours


def dungeon_item_copies(patch, game):
    """A copy of a map or a compass named for its dungeon is an item of its own: its pack under its name, which it
    gives itself by, its rows, and its two icons with their rows in the size table. A loose spot's pickup gives the
    copy under the copy's names. The program patch then sends AwardDungeonItem's last branch to a routine in free space,
    which hashes the saved value's name and sets it, and a plan with no copy carries no routine."""
    in_chest, at_spot, from_gift = "Map_ForestTemple", "Compass_WaterTemple", "Map_FireTemple"
    copies = {in_chest: "Item_Dungeon_Map", at_spot: "Item_Dungeon_Compass", from_gift: "Item_Dungeon_Map"}
    planned = plan([(SLINGSHOT_CHEST, [DEKU_STATIC], in_chest)], loose_items=[(*IMPAS_HOUSE_HEART_PIECE, at_spot)],
                   event_texts=[(*BOTTLE_GIFT, from_gift)])
    planned["dungeon_item_copies"] = list(copies)
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        result = run(patch, game, planned, tmp)
        assert result.returncode == 0, result.stderr
        mod, exefs = files(tmp / "mod" / "romfs"), files(tmp / "mod" / "exefs")
    pickup = f"Obj_PickupShield_{at_spot}"
    ours = assert_dungeon_item_copies(game, mod, copies, {pickup})
    components = resolved(game.pack(mod[f"Pack/Actor/{pickup}.pack.zs"]),
                          f"Actor/{pickup}.engine__actor__ActorParam.bgyml")["Components"]
    assert components["ActorNameRef"] == f"?ActorSystem/ActorName/{at_spot}.engine__actor__ActorName.bgyml"
    assert ours[ACTOR_INFO][pickup]["ActorName"] == at_spot
    assert ours[POUCH_ACTOR_INFO][pickup] == ours[POUCH_ACTOR_INFO][at_spot] | {"__RowId": pickup}

    (ips,) = exefs.values()
    records = ips_records(ips)
    (word,) = struct.unpack("<I", records.pop(NONE_OF_THE_THREE))
    routine = NONE_OF_THE_THREE + 4 * (((word >> 5) & 0x7FFFF) - (1 << 19 if word >> 23 & 1 else 0))
    assert word >> 24 == 0x34 and routine in COPIES_ROOM, hex(word)
    code = records.pop(routine)
    strings = records.pop(routine + len(code))
    assert routine + len(code) + len(strings) - 1 in COPIES_ROOM, (len(code), len(strings))
    words = [word for (word,) in struct.iter_unpack("<I", code)]
    targets = {branch_target(routine + 4 * i, word) for i, word in enumerate(words) if is_branch(word)}
    assert {t for t in targets if t not in range(routine, routine + len(code))} == {MMH3, SET_BOOL_BY_HASH, AWARD_DONE}
    assert {b"Map_", b"Compass_", b"DungeonInfo.", b"IsGetMap", b"IsGetCompass"} <= set(strings.split(b"\0")), strings
    (plain,) = patched(patch, game, plan([]), part="exefs").values()
    assert records == ips_records(plain)


# The routine's cbz for a name that is neither a map nor a compass, which goes to its end in a mod with no boss key
# named for its dungeon.
COMPASS_MISS = 0x3C46530


def boss_key_copies(patch, game):
    """A boss key named for its dungeon is a copy of the game's boss key as a map's copy is, given by a chest or a
    gift. A plan with one carries the routine's part for boss keys: the routine's branch for a name that is neither a
    map nor a compass goes to it, and it sets the place's IsGetBossKey and then the unsaved Bool the game's boss key
    node sets, through the routine's own name search and hash."""
    in_chest, from_gift = "BossKey_ForestTemple", "BossKey_InsideGanonCastle"
    planned = plan([(SLINGSHOT_CHEST, [DEKU_STATIC], in_chest)], event_texts=[(*BOTTLE_GIFT, from_gift)])
    planned["dungeon_item_copies"] = [in_chest, from_gift]
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        result = run(patch, game, planned, tmp)
        assert result.returncode == 0, result.stderr
        mod, exefs = files(tmp / "mod" / "romfs"), files(tmp / "mod" / "exefs")
    assert_dungeon_item_copies(game, mod, {in_chest: "Item_Dungeon_BossKey", from_gift: "Item_Dungeon_BossKey"}, set())

    (ips,) = exefs.values()
    records = ips_records(ips)
    (word,) = struct.unpack("<I", records.pop(NONE_OF_THE_THREE))
    routine = NONE_OF_THE_THREE + 4 * (((word >> 5) & 0x7FFFF) - (1 << 19 if word >> 23 & 1 else 0))
    code = records.pop(routine)
    records.pop(routine + len(code))
    (miss,) = struct.unpack("<I", records.pop(COMPASS_MISS))
    assert miss >> 24 == 0xB4 and COMPASS_MISS in range(routine, routine + len(code)), hex(miss)
    part = COMPASS_MISS + 4 * (((miss >> 5) & 0x7FFFF) - (1 << 19 if miss >> 23 & 1 else 0))
    part_code = records.pop(part)
    strings = records.pop(part + len(part_code))
    assert part in COPIES_ROOM and part + len(part_code) + len(strings) - 1 in COPIES_ROOM, hex(part)
    words = [word for (word,) in struct.iter_unpack("<I", part_code)]
    targets = {branch_target(part + 4 * i, word) for i, word in enumerate(words) if is_branch(word)}
    outside = {t for t in targets if t not in range(part, part + len(part_code))}
    assert SET_BOOL_BY_HASH in outside and outside - {SET_BOOL_BY_HASH} <= set(range(routine, routine + len(code)))
    # mov w2, #0xA9B8 and movk w2, #0xFA99, lsl #16: the boss key node's unsaved Bool.
    assert {0x52953702, 0x72BF5322} <= set(words)
    assert {b"BossKey_", b"IsGetBossKey"} <= set(strings.split(b"\0")), strings
    (plain,) = patched(patch, game, plan([]), part="exefs").values()
    assert records == ips_records(plain)


# The boss key part's cbz for a name that is no boss key, which goes to the routine's end in a mod with no small key
# named for its dungeon.
BOSS_KEY_MISS = 0x3C4660C
ADD_INT_BY_HASH = 0xFC42D0


def cbz_target(at, word):
    """Where the cbz instruction at the address goes."""
    assert word >> 24 & 0x7F == 0x34, hex(word)
    offset = word >> 5 & 0x7FFFF
    return at + 4 * (offset - (1 << 19) if offset >> 18 else offset)


def small_key_copies(patch, game):
    """A small key named for its dungeon is a copy of the game's small key, given by a chest, a loose spot or a gift,
    which gives itself through NotPushToPouch, a loose spot's pickup of it too. A plan with one carries the routine's
    part for small keys: the branch of the part before it for a name that part does not take goes to it, and it adds 1
    to the place's SmallKeyNum and SmallKeyTotalNum by their hashes, as the game's key counter does, and sets the
    place's IsGetSmallKeyOnce. It sets no request to show the key panel, which shows the count of the place Link stands
    in. With a boss key named too, the boss key part's branch goes to it."""
    in_chest, at_spot, from_gift = "SmallKey_ForestTemple", "SmallKey_ShadowTemple", "SmallKey_GerudoTrainingGround"
    copies = {in_chest: SMALL_KEY, at_spot: SMALL_KEY, from_gift: SMALL_KEY}
    planned = plan([(SLINGSHOT_CHEST, [DEKU_STATIC], in_chest)], loose_items=[(*IMPAS_HOUSE_HEART_PIECE, at_spot)],
                   event_texts=[(*BOTTLE_GIFT, from_gift)])
    planned["dungeon_item_copies"] = list(copies)
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        result = run(patch, game, planned, tmp)
        assert result.returncode == 0, result.stderr
        mod, exefs = files(tmp / "mod" / "romfs"), files(tmp / "mod" / "exefs")
    pickup = f"Obj_PickupShield_{at_spot}"
    assert_dungeon_item_copies(game, mod, copies, {pickup})
    pickup_pack = game.pack(mod[f"Pack/Actor/{pickup}.pack.zs"])
    components = resolved(pickup_pack, f"Actor/{pickup}.engine__actor__ActorParam.bgyml")["Components"]
    gives = resolved(pickup_pack, components["PouchContentRef"].removeprefix("?"))
    assert (gives["PouchActor"], gives["SpecialDeal"]) == (f"Work/Actor/{at_spot}.engine__actor__ActorParam.gyml",
                                                           (UINT, NOT_PUSH_TO_POUCH)), gives

    (ips,) = exefs.values()
    records = ips_records(ips)
    (word,) = struct.unpack("<I", records.pop(NONE_OF_THE_THREE))
    routine = cbz_target(NONE_OF_THE_THREE, word)
    code = records.pop(routine)
    records.pop(routine + len(code))
    (miss,) = struct.unpack("<I", records.pop(COMPASS_MISS))
    part = cbz_target(COMPASS_MISS, miss)
    part_code = records.pop(part)
    strings = records.pop(part + len(part_code))
    assert part in COPIES_ROOM and part + len(part_code) + len(strings) - 1 in COPIES_ROOM, hex(part)
    words = [word for (word,) in struct.iter_unpack("<I", part_code)]
    targets = {branch_target(part + 4 * i, word) for i, word in enumerate(words) if is_branch(word)}
    outside = {t for t in targets if t not in range(part, part + len(part_code))}
    assert {ADD_INT_BY_HASH, SET_BOOL_BY_HASH} <= outside, outside
    assert outside - {ADD_INT_BY_HASH, SET_BOOL_BY_HASH} <= set(range(routine, routine + len(code))), outside
    # Neither half of UI_RequestSmallKeyCountUpDemo's hash, 0xC8718647, which the game's key credit sets, is built.
    assert not [word for word in words if word & 0xFF800000 in (0x52800000, 0x72800000) and
                (word >> 5 & 0xFFFF) in (0x8647, 0xC871)], words
    assert {b"SmallKey_", b"SmallKeyNum", b"SmallKeyTotalNum", b"IsGetSmallKeyOnce"} <= set(strings.split(b"\0"))
    (plain,) = patched(patch, game, plan([]), part="exefs").values()
    assert records == ips_records(plain)

    planned["event_texts"][0]["text"] = "BossKey_FireTemple"
    planned["dungeon_item_copies"] = [in_chest, at_spot, "BossKey_FireTemple"]
    (ips,) = patched(patch, game, planned, part="exefs").values()
    records = ips_records(ips)
    boss_key = cbz_target(COMPASS_MISS, struct.unpack("<I", records[COMPASS_MISS])[0])
    (boss_key_miss,) = struct.unpack("<I", records[BOSS_KEY_MISS])
    assert BOSS_KEY_MISS in range(boss_key, boss_key + len(records[boss_key])), hex(boss_key)
    assert cbz_target(BOSS_KEY_MISS, boss_key_miss) == part and records[part] == part_code, hex(boss_key_miss)


# The places a seed with one kind of small key sends to its shared count: the pouch add's credit of a small key to the
# dungeon Link stands in, the large chest's key node's search for that dungeon and the branch after it, the key
# counter, and the getters of a dungeon's key count and total.
POUCH_ADD_KEY_CREDIT, KEY_CREDIT = 0x1110758, 0x33AC500
LARGE_CHEST_KEY_SEARCH, LARGE_CHEST_KEY_END = 0x28CB3B0, 0x28CB3C8
KEY_COUNTER, KEY_COUNT, KEY_TOTAL = 0x3283160, 0xB2B260, 0x3282D00
GET_INT_BY_HASH = 0x837070
# The places with locks, whose first-key mark the map page asks before it shows their keys.
PLACES_WITH_LOCKS = ["ForestTemple", "FireTemple", "WaterTemple", "ShadowTemple", "SpiritTemple", "BottomOfTheWell",
                     "GerudoTrainingGround", "InsideGanonCastle", "GerudoFortress"]


def small_keys_fit_any_lock(patch, game):
    """A plan whose small keys fit any lock carries a routine that keeps one shared count, DungeonInfo.FinalBattleField's
    SmallKeyNum and SmallKeyTotalNum. The pouch add's key credit and the large chest's key node call it in place of the
    credit to the dungeon Link stands in, and the key counter and the two getters go to it, so a key counts and a lock
    reads and spends the same count wherever Link stands. A key found marks every place with locks as having had one.
    The routine takes the room the small key part of the routine for named copies would, every other record is the
    plain plan's, and beside the map routine and the boss key part each part keeps its own records."""
    planned = plan([])
    planned["small_keys_fit_any_lock"] = True
    (ips,) = patched(patch, game, planned, part="exefs").values()
    records = ips_records(ips)
    (credit,) = struct.unpack("<I", records.pop(POUCH_ADD_KEY_CREDIT))
    routine = branch_target(POUCH_ADD_KEY_CREDIT, credit)
    assert credit >> 26 == 0b100101 and routine in COPIES_ROOM, hex(credit)
    search, after = struct.unpack("<II", records.pop(LARGE_CHEST_KEY_SEARCH))
    assert search >> 26 == 0b100101 and branch_target(LARGE_CHEST_KEY_SEARCH, search) == routine, hex(search)
    assert after >> 26 == 0b000101 and branch_target(LARGE_CHEST_KEY_SEARCH + 4, after) == LARGE_CHEST_KEY_END
    code = records.pop(routine)
    assert routine + len(code) - 1 in COPIES_ROOM, len(code)
    entries = {}
    for at in (KEY_COUNTER, KEY_COUNT, KEY_TOTAL):
        (word,) = struct.unpack("<I", records.pop(at))
        entries[at] = branch_target(at, word)
        assert word >> 26 == 0b000101 and entries[at] in range(routine, routine + len(code)), (hex(at), hex(word))
    assert len(set(entries.values())) == 3, entries
    words = [word for (word,) in struct.iter_unpack("<I", code)]
    targets = {branch_target(routine + 4 * i, word) for i, word in enumerate(words) if is_branch(word)}
    assert {t for t in targets if t not in range(routine, routine + len(code))} == {
        ADD_INT_BY_HASH, SET_BOOL_BY_HASH, GET_INT_BY_HASH}, sorted(map(hex, targets))
    hashes = {murmur3(f"DungeonInfo.FinalBattleField.{member}") for member in ("SmallKeyNum", "SmallKeyTotalNum")}
    hashes |= {murmur3(f"DungeonInfo.{place}.IsGetSmallKeyOnce") for place in PLACES_WITH_LOCKS}
    assert hashes <= set(words), sorted(map(hex, hashes - set(words)))
    assert KEY_CREDIT not in targets
    (plain,) = patched(patch, game, plan([]), part="exefs").values()
    assert records == ips_records(plain)

    copies = plan([(SLINGSHOT_CHEST, [DEKU_STATIC], "Map_ForestTemple")], event_texts=[(*BOTTLE_GIFT, "BossKey_FireTemple")])
    copies["dungeon_item_copies"] = ["Map_ForestTemple", "BossKey_FireTemple"]
    (alone,) = patched(patch, game, copies, part="exefs").values()
    (both,) = patched(patch, game, copies | {"small_keys_fit_any_lock": True}, part="exefs").values()
    shared = {at: data for at, data in ips_records(ips).items() if at not in ips_records(plain)}
    assert ips_records(both) == ips_records(alone) | shared


# A seed whose maps and compasses lie anywhere, with a map in a chest, a compass at a loose spot and one at a gift.
MAPS_ANYWHERE_SEED = "2"


def maps_and_compasses_anywhere(patch, game, seedgen):
    """A seed whose maps and compasses lie anywhere names each for its dungeon, wherever it lands: its pack, its name,
    get line and caption in each English text pack with the dungeon named as the game's own lines name a map or a
    compass, and the game's own message whole in every other language. A seed at the defaults names none."""
    planned = generated_plan(seedgen, MAPS_ANYWHERE_SEED, {"Maps and compasses": "Anywhere"})
    copies = planned["dungeon_item_copies"]
    # A gift or a cow holds up its item by at most 31 characters of the item's name, the generator's HeldUpNameLength,
    # and a name cut short names no actor.
    assert max(map(len, copies)) <= 31, copies
    assert len(copies) == 20 and all(copy.startswith(("Map_", "Compass_")) for copy in copies)
    assert any(chest["drop_actor"].startswith("Map_") for chest in planned["chests"])
    assert any(spot["item"].startswith("Compass_") for spot in planned["loose_items"])
    assert any(text["text"] in copies for text in planned["event_texts"])
    mod = patched(patch, game, planned)
    assert all(f"Pack/Actor/{copy}.pack.zs" in mod for copy in copies), sorted(mod)
    words = {"Map_ForestTemple": (
                 "Item_Dungeon_Map", "Forest Temple Map", "You found the dungeon map for the Forest Temple!",
                 "Now you have a detailed map of the Forest Temple.\nYour location is marked with an arrow."),
             "Compass_DodongoCavern": (
                 "Item_Dungeon_Compass", "Dodongo Cavern Compass", "You found the compass for Dodongo Cavern!",
                 "You can use this to find the treasure chests\nand hidden secrets in Dodongo Cavern!")}
    languages = sorted(path for path in game.files if re.fullmatch(r"Mals/\w+\.Product\.110\.sarc\.zs", path))
    for path in languages:
        texts = msbt(game.text_pack(mod[path])["ActorMsg/PouchContent.msbt"])[1]
        game_texts = msbt(game.text_pack(game.read(path))["ActorMsg/PouchContent.msbt"])[1]
        assert all(f"{copy}_{end}" in texts for copy in copies for end in ("Name", "GetMessage", "GetCaption")), path
        for copy, (item, *lines) in words.items():
            for end, line in zip(("Name", "GetMessage", "GetCaption"), lines):
                copied = game_texts[f"{item}_{end}"]
                expected = opening(copied) + line.encode() if path in ENGLISH_PACKS else copied
                assert texts[f"{copy}_{end}"] == expected, (path, copy, end)
    assert "dungeon_item_copies" not in generated_plan(seedgen, MAPS_ANYWHERE_SEED, {})


# A seed whose boss keys lie anywhere, Ganon's among them.
BOSS_KEYS_ANYWHERE_SEED = "1"


def boss_keys_anywhere(patch, game, seedgen):
    """A seed whose boss keys lie anywhere names each for its dungeon, wherever it lands: its pack, and its name, get
    line and caption in each English text pack with the dungeon named as the game's sentences name it, and the game's
    own message whole in every other language. The mod carries the routine's part for boss keys."""
    planned = generated_plan(seedgen, BOSS_KEYS_ANYWHERE_SEED,
                             {"Boss keys": "Anywhere", "Ganon's boss key": "Anywhere"})
    copies = planned["dungeon_item_copies"]
    # A gift or a cow raises its item by at most 31 characters of the item's name (the game's main at 0x26AA854), and
    # a name cut short names no actor.
    assert max(map(len, copies)) <= 31, copies
    folders = ["ForestTemple", "FireTemple", "WaterTemple", "ShadowTemple", "SpiritTemple", "InsideGanonCastle"]
    assert sorted(copies) == sorted(f"BossKey_{folder}" for folder in folders), copies
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        result = run(patch, game, planned, tmp)
        assert result.returncode == 0, result.stderr
        mod, exefs = files(tmp / "mod" / "romfs"), files(tmp / "mod" / "exefs")
    assert all(f"Pack/Actor/{copy}.pack.zs" in mod for copy in copies), sorted(mod)
    words = {"BossKey_ForestTemple": ("Forest Temple Boss Key", "You found the boss key for the Forest Temple!",
                                      "With this, you'll be able to enter the chamber\n"
                                      "where the boss of the Forest Temple lurks!"),
             "BossKey_InsideGanonCastle": ("Ganondorf's Castle Boss Key",
                                           "You found the boss key for Ganondorf's Castle!",
                                           "With this, you'll be able to enter the chamber\n"
                                           "where the boss of Ganondorf's Castle lurks!")}
    languages = sorted(path for path in game.files if re.fullmatch(r"Mals/\w+\.Product\.110\.sarc\.zs", path))
    for path in languages:
        texts = msbt(game.text_pack(mod[path])["ActorMsg/PouchContent.msbt"])[1]
        game_texts = msbt(game.text_pack(game.read(path))["ActorMsg/PouchContent.msbt"])[1]
        assert all(f"{copy}_{end}" in texts for copy in copies for end in ("Name", "GetMessage", "GetCaption")), path
        for copy, lines in words.items():
            for end, line in zip(("Name", "GetMessage", "GetCaption"), lines):
                copied = game_texts[f"Item_Dungeon_BossKey_{end}"]
                expected = opening(copied) + line.encode() if path in ENGLISH_PACKS else copied
                assert texts[f"{copy}_{end}"] == expected, (path, copy, end)
    (ips,) = exefs.values()
    assert COMPASS_MISS in ips_records(ips)


# A seed whose small keys lie anywhere.
SMALL_KEYS_ANYWHERE_SEED = "1"


def small_keys_anywhere(patch, game, seedgen):
    """A seed whose small keys lie anywhere names each for its dungeon, wherever it lands: its pack, and its name, get
    line and caption in each English text pack with the dungeon named as the game's sentences name it, and the game's
    own message whole in every other language. The mod carries the routine's part for small keys."""
    planned = generated_plan(seedgen, SMALL_KEYS_ANYWHERE_SEED, {"Small keys": "Anywhere"})
    copies = planned["dungeon_item_copies"]
    # A gift or a cow raises its item by at most 31 characters of the item's name (the game's main at 0x26AA854), and
    # a name cut short names no actor.
    assert max(map(len, copies)) <= 31, copies
    folders = ["ForestTemple", "FireTemple", "WaterTemple", "ShadowTemple", "SpiritTemple", "BottomOfTheWell",
               "GerudoTrainingGround", "InsideGanonCastle"]
    assert sorted(copies) == sorted(f"SmallKey_{folder}" for folder in folders), copies
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        result = run(patch, game, planned, tmp)
        assert result.returncode == 0, result.stderr
        mod, exefs = files(tmp / "mod" / "romfs"), files(tmp / "mod" / "exefs")
    assert all(f"Pack/Actor/{copy}.pack.zs" in mod for copy in copies), sorted(mod)
    words = {"SmallKey_ForestTemple": ("Forest Temple Small Key", "You found a small key for the Forest Temple!",
                                       "You can use it to unlock doors in the Forest Temple,\n"
                                       "but it won't fit locks you find elsewhere."),
             "SmallKey_GerudoTrainingGround": ("Gerudo Proving Grounds Small Key",
                                               "You found a small key for the Gerudo Proving Grounds!",
                                               "You can use it to unlock doors in the Gerudo Proving Grounds,\n"
                                               "but it won't fit locks you find elsewhere."),
             "SmallKey_InsideGanonCastle": ("Ganondorf's Castle Small Key",
                                            "You found a small key for Ganondorf's Castle!",
                                            "You can use it to unlock doors in Ganondorf's Castle,\n"
                                            "but it won't fit locks you find elsewhere.")}
    languages = sorted(path for path in game.files if re.fullmatch(r"Mals/\w+\.Product\.110\.sarc\.zs", path))
    for path in languages:
        texts = msbt(game.text_pack(mod[path])["ActorMsg/PouchContent.msbt"])[1]
        game_texts = msbt(game.text_pack(game.read(path))["ActorMsg/PouchContent.msbt"])[1]
        assert all(f"{copy}_{end}" in texts for copy in copies for end in ("Name", "GetMessage", "GetCaption")), path
        for copy, lines in words.items():
            for end, line in zip(("Name", "GetMessage", "GetCaption"), lines):
                copied = game_texts[f"{SMALL_KEY}_{end}"]
                expected = opening(copied) + line.encode() if path in ENGLISH_PACKS else copied
                assert texts[f"{copy}_{end}"] == expected, (path, copy, end)
    (ips,) = exefs.values()
    assert COMPASS_MISS in ips_records(ips)


# A seed whose small keys fit any lock.
ANY_KEY_FITS_ANY_LOCK_SEED = "1"


def any_key_fits_any_lock(patch, game, seedgen):
    """A seed whose small keys fit any lock gives the game's own small key wherever one lies, so its mod holds no copy
    of one. It carries the routine of the shared count, and a new game starts with two keys in that count and every
    place with locks marked as having had one, so each map page shows the count. The key's own words in each English
    text pack say it fits a lock anywhere, each pack within its size table entry, and every other language keeps the
    game's words."""
    planned = generated_plan(seedgen, ANY_KEY_FITS_ANY_LOCK_SEED, {"Small keys": "Any key fits any lock (experimental)"})
    assert "dungeon_item_copies" not in planned
    assert any(chest["drop_actor"] == SMALL_KEY for chest in planned["chests"])
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        result = run(patch, game, planned, tmp)
        assert result.returncode == 0, result.stderr
        mod, exefs = files(tmp / "mod" / "romfs"), files(tmp / "mod" / "exefs")
    assert not [path for path in mod if "SmallKey_" in path], sorted(mod)
    (ips,) = exefs.values()
    records = ips_records(ips)
    assert POUCH_ADD_KEY_CREDIT in records and NONE_OF_THE_THREE not in records, sorted(map(hex, records))
    data = game.game_data_list(mod[GAME_DATA_LIST])["Data"]
    defaults = {entry["Hash"][1]: entry["DefaultValue"] for kind in ("Int", "Bool") for entry in data[kind]}
    started = {f"DungeonInfo.FinalBattleField.{member}": (INT, 2) for member in ("SmallKeyNum", "SmallKeyTotalNum")}
    started |= {f"DungeonInfo.{place}.IsGetSmallKeyOnce": (BOOL, 1) for place in PLACES_WITH_LOCKS}
    assert {name: defaults[murmur3(name)] for name in started} == started
    caption = f"{SMALL_KEY}_GetCaption"
    entries = dict(read_size_table(zstd.decompress(mod[SIZE_TABLE]))[1])
    for path in sorted(path for path in game.files if re.fullmatch(r"Mals/\w+\.Product\.110\.sarc\.zs", path)):
        game_text = msbt(game.text_pack(game.read(path))["ActorMsg/PouchContent.msbt"])[1][caption]
        text = msbt(game.text_pack(mod.get(path, game.read(path)))["ActorMsg/PouchContent.msbt"])[1][caption]
        if path not in ENGLISH_PACKS:
            assert text == game_text, path
            continue
        assert text == opening(game_text) + b"You can use it to unlock a door in any dungeon\nor a cell in Gerudo Fortress."
        size = len(zstd.decompress(mod[path], zstd_dict=game.zs_dictionary))
        assert entries[size_key(path)] >= load_size(size, TEXT_PACK_OVERHEAD), path


def goods_and_copies(patch, game):
    mod = patched(patch, game, plan([], shops=[(GORON_TUNIC_SLOT, "Item_Boomerang", 10)],
                                    skulltulas=[(*SIDE_ROOM_SKULLTULA, "Item_Boomerang")],
                                    loose_items=[(*LON_LON_HEART_PIECE, "Item_Hammer")]))
    new = ["Obj_PickupShield_Item_Hammer", "Obj_Token_Gold_Item_Boomerang", "Shop_Item_Boomerang"]
    assert all(f"Pack/Actor/{name}.pack.zs" in mod for name in new), sorted(mod)
    for path in (ACTOR_INFO, GAME_ACTOR_INFO, POUCH_ACTOR_INFO):
        game_rows = [row["__RowId"] for row in byml(zstd.decompress(game.read(path)))]
        assert [row["__RowId"] for row in byml(zstd.decompress(mod[path]))] == sorted(game_rows + new), path


def note_path(song):
    return f"Model/{song}.Obj_Rupee.bfres.zs"


def linear(channel):
    """An 8-bit sRGB channel in linear light, as a material holds its color."""
    value = channel / 255
    return value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4


def material_parameter(model, material, parameter):
    """The four floats of a material's parameter, by the hash of its name. A material reaches its shading model's table
    of parameters through its shader info, and each value lies in the material's own buffer."""
    fmdl = model.u64(0x28)
    for i in range(model.u16(fmdl + 0x6C)):
        fmat = model.u64(fmdl + 0x38) + 0xB0 * i
        if model.string(model.u64(fmat + 0x08)) == material:
            shading = model.u64(model.u64(fmat + 0x10))
            for j in range(model.u16(shading + 0x4A)):
                entry = model.u64(shading + 0x20) + 0x18 * j
                if model.u64(entry + 0x08) == parameter:
                    return model.floats(model.u64(fmat + 0x58) + model.u16(entry + 0x10), 4)
    raise AssertionError(f"{material} has no parameter {parameter:016x}")


def one_shape(model, attributes_of):
    """A model of one shape: its positions, its texture places and its indices, which start its memory pool; its vertex
    stride, the sizes of its vertex and index buffers, and its sub-mesh's count; its two boxes, the shape's and its
    sub-mesh's, each a center and a half extent; and its sphere, a center and a radius."""
    fmdl = model.u64(0x28)
    vertices, shape = model.u64(fmdl + 0x20), model.u64(fmdl + 0x28)
    mesh = model.u64(shape + 0x18)
    memory = model.u64(model.u64(0xB0) + 8)
    boxes = model.floats(model.u64(shape + 0x38), 12)
    # The texture places, two half floats each, in the model's one vertex buffer.
    stride, start = model.u32(model.u64(vertices + 0x38)), memory + model.u32(vertices + 0x48)
    attributes = [model.u64(vertices + 0x08) + 0x10 * i for i in range(model.u8(vertices + 0x4C))]
    place = next(model.u16(a + 12) for a in attributes if model.string(model.u64(a)) == "_u0")
    return {"positions": attributes_of(model, memory, vertices)["_p0"],
            "places": [struct.unpack_from("<2e", model.data, start + stride * n + place)
                       for n in range(model.u32(vertices + 0x50))],
            "indices": struct.unpack_from(f"<{model.u32(mesh + 0x2C)}H", model.data, memory),
            "stride": model.u32(model.u64(vertices + 0x38)), "vertex bytes": model.u32(model.u64(vertices + 0x30)),
            "index bytes": model.u32(model.u64(mesh + 0x18)), "sub-mesh count": model.u32(model.u64(mesh) + 4),
            "boxes": [boxes[:6], boxes[6:]], "sphere": model.floats(model.u64(shape + 0x40), 4)}


def song_notes(patch, game):
    """A song raised from a chest shows its note: the song's actor names a model of its own, the rupee's model with a
    note in place of the rupee, of the same size and in SoH's color for the song. The rupee keeps the game's model."""
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    # shop_goods.py reads the game through this file, so it is imported here.
    from shop_goods import Bfres, attributes_of
    song = "Item_Melody_SunSong"
    mod = mod_files(patch, game, plan([(KOKIRI_SWORD_CHEST, SWORD_CHEST_FILES, song)]))
    assert RUPEE_MODEL not in mod
    files = game.pack(mod[f"Pack/Actor/{song}.pack.zs"])
    components = resolved(files, f"Actor/{song}.engine__actor__ActorParam.bgyml")["Components"]
    model = resolved(files, components["ModelInfoRef"].lstrip("?"))
    row = next(row for row in byml(zstd.decompress(mod[ACTOR_INFO])) if row["__RowId"] == song)
    named = {"FmdbName": "Obj_Rupee", "ModelProjectName": song}
    assert {key: model[key] for key in named} == {key: row[key] for key in named} == named

    rupee = zstd.decompress(game.read(RUPEE_MODEL), zstd_dict=game.zs_dictionary)
    note = decompressed(game, mod[note_path(song)])
    assert len(note) == len(rupee)
    ours, theirs = (dict(read_size_table(zstd.decompress(table))[1])
                    for table in (mod[SIZE_TABLE], game.read(SIZE_TABLE)))
    assert ours[size_key(note_path(song))] == theirs[size_key(RUPEE_MODEL)]
    # SoH's color for the Sun's Song: soh/soh/Enhancements/cosmetics/FileSelectMoreInfo.cpp, line 204, at 051e497.
    color = [linear(channel) for channel in (255, 255, 60)] + [1.0]
    assert all(abs(ours - theirs) < 1e-6
               for ours, theirs in zip(material_parameter(Bfres(note), *RUPEE_COLOR), color, strict=True))
    shape = one_shape(Bfres(note), attributes_of)
    positions, indices = shape["positions"], shape["indices"]
    assert positions != one_shape(Bfres(rupee), attributes_of)["positions"]
    assert len(indices) % 3 == 0 and set(indices) == set(range(len(positions)))
    # The rupee's textures hold a patch for each of its facets, and a face stretched over them shows the patches' rims,
    # so every vertex takes one place of them, a plain one.
    assert len(set(shape["places"])) == 1, set(shape["places"])
    assert (shape["vertex bytes"], shape["index bytes"], shape["sub-mesh count"]) == \
        (shape["stride"] * len(positions), 2 * len(indices), len(indices))
    # Each box and the sphere hold the vertices as their half floats keep them, within 0.06 mm.
    for box in shape["boxes"]:
        for axis, values in enumerate(zip(*positions)):
            low, high = box[axis] - box[3 + axis], box[axis] + box[3 + axis]
            assert abs(min(values) - low) < HALF_FLOAT and abs(max(values) - high) < HALF_FLOAT, (box, axis)
    *center, radius = shape["sphere"]
    assert all(math.dist(position, center) <= radius + HALF_FLOAT for position in positions)


def song_copies(patch, game):
    """A song lies at a loose spot and stands on a shelf as its note. Its copies are animated as the rupee its note is
    built on, and carry the song's model as the song's own pack does. The song's own actor names no animation, as in
    the game: with one, a chest that holds the song shows no "Open" prompt."""
    song = "Item_Melody_WaterSerenade"
    mod = mod_files(patch, game, plan([], shops=[(GORON_TUNIC_SLOT, song, 10)],
                                      loose_items=[(*GOHMA_HEART_CONTAINER, song)]))
    rows = {row["__RowId"]: row for row in byml(zstd.decompress(mod[ACTOR_INFO]))}
    rupee = game.pack(game.read("Pack/Actor/TBox_Rupee_Green.pack.zs"))
    animation = resolved(rupee, "Actor/TBox_Rupee_Green.engine__actor__ActorParam.bgyml")["Components"]["AnimationRef"]
    own = game.pack(mod[f"Pack/Actor/{song}.pack.zs"])
    components = resolved(own, f"Actor/{song}.engine__actor__ActorParam.bgyml")["Components"]
    assert "AnimationRef" not in components and "AnimationResources" not in rows[song]
    model = components["ModelInfoRef"].lstrip("?")
    for copy in (f"Obj_PickupShield_{song}", f"Shop_{song}"):
        files = game.pack(mod[f"Pack/Actor/{copy}.pack.zs"])
        ours = resolved(files, f"Actor/{copy}.engine__actor__ActorParam.bgyml")["Components"]
        assert ours["AnimationRef"] == animation and files[animation.lstrip("?")] == rupee[animation.lstrip("?")], copy
        assert ours["ModelInfoRef"].lstrip("?") == model and files[model] == own[model], copy
        assert rows[copy]["AnimationResources"] == rows["TBox_Rupee_Green"]["AnimationResources"], copy
        assert rows[copy]["ModelProjectName"] == song, copy


def gift_songs(patch, game):
    """A gift and a cow hold up what they give from its own actor's files, as a chest raises it, so a song one of them
    gives shows its note. A place that teaches a song hands it over by its lesson's gift, with the song's window and
    nothing held up, so a lesson's gift that names a song, as every place does with the songs shuffled among
    themselves, writes no note, and the mod holds no note."""
    gift, cow = "Item_Melody_LightPrelude", "Item_Melody_ForestMinuet"
    house = ("Event/EventFlow/GatheringTokenGold.bfevfl.zs", "Event398", "TakenRewardActor")
    mod = mod_files(patch, game, plan([], event_texts=[(*house, gift)], claims=["Kaepora_Once_1"],
                                      gates=[(COW_FLOW, HOUSE_COW_MILK, "Kaepora_Once_1", cow, "any")]))
    for song in (gift, cow):
        assert note_path(song) in mod and f"Pack/Actor/{song}.pack.zs" in mod, song
    taught = patched(patch, game, plan([], event_texts=[(*IMPA_GIFT, "Item_Melody_ForestMinuet")]))
    assert sorted(taught) == [IMPA_LESSON_FLOW], sorted(taught)


OCARINAS = ("Item_Ocarina_Fairy", "Item_Ocarina_Time")


def pack_tree(files, member, named):
    """Each member of a pack that the member names, at every level, with its $parent chain: a ?Path or a Work path. A
    document whose root holds nothing names none."""
    if member in named or member not in files:
        return named
    named.add(member)
    root = int.from_bytes(files[member][12:16], "little")
    if member.endswith(".bgyml") and int.from_bytes(files[member][root + 1:root + 4], "little"):
        def walk(node):
            if isinstance(node, dict):
                for value in node.values():
                    walk(value)
            elif isinstance(node, list):
                for value in node:
                    walk(value)
            elif isinstance(node, str) and node.startswith("?"):
                pack_tree(files, node[1:], named)
            elif isinstance(node, str) and node.startswith("Work/") and node.endswith(".gyml"):
                pack_tree(files, work_member(node), named)
        walk(byml(files[member]))
    return named


def ocarinas_held_up(patch, game, seedgen):
    """An ocarina a seed hands over at a place other than the game's own shows over Link's raised hands. The game builds
    the ocarinas, the pieces Link plays, on no item base, and a raise of one shows empty hands. The plan names each
    ocarina the seed places anywhere but at its own gift in remake/gifts.tsv, and no started one. The mod builds each
    named one on the base the game builds the Goron's Bracelet on, an item Link also wears: its pack holds the
    ocarina's own name, model, pouch content, parameters, links, accessory and capture parts and what they name, and
    the bracelet's base, and nothing else; its row takes the base's calc order and the copies' heaps. An ocarina the
    plan does not name keeps the game's pack and row."""
    base = "Actor/Item_EventObject_Base.engine__actor__ActorParam.bgyml"
    kept = ("AccessoryRef", "ActorNameRef", "CaptureRef", "ELinkRef", "GameParameterTableRef", "ModelInfoRef",
            "PouchContentRef", "SLinkRef", "XLinkRef")
    homes = {(row["flow"], row["event"], row["param"]): row["gives"]
             for row in remake_table("gifts.tsv") if row["gives"] in OCARINAS}
    bracelet = game.pack(game.read("Pack/Actor/Item_Gauntlet_Goron.pack.zs"))
    game_rows = {row["__RowId"]: row for row in byml(zstd.decompress(game.read(ACTOR_INFO)))}

    def placed(planned):
        """Each ocarina the plan gives anywhere but at its own gift, and not as a start."""
        found = set()

        def walk(node):
            if isinstance(node, dict):
                site = node.get("flow"), node.get("event"), node.get("param")
                if node.get("text") in OCARINAS and homes.get(site) == node["text"]:
                    return
                for value in node.values():
                    walk(value)
            elif isinstance(node, list):
                for value in node:
                    walk(value)
            elif node in OCARINAS:
                found.add(node)
        walk({key: value for key, value in planned.items() if key not in ("start_items", "moved_ocarinas")})
        return found

    ocarinas_only = {"Gifts": ["Ocarinas"]}
    seeds = {("283", "both at their own gifts"): (ocarinas_only, set()),
             ("51", "the Fairy Ocarina in a chest"): (ocarinas_only, {"Item_Ocarina_Fairy"}),
             ("49", "both moved, the Ocarina of Time to Saria's gift"): (ocarinas_only, set(OCARINAS)),
             ("1", "a started Fairy Ocarina"): ({"Start with": ["Fairy Ocarina"]}, set())}
    for (seed, case), (settings, moved) in seeds.items():
        planned = generated_plan(seedgen, seed, settings)
        assert placed(planned) == moved, (case, placed(planned))
        assert set(planned.get("moved_ocarinas", [])) == moved, (case, planned.get("moved_ocarinas"))
        mod = patched(patch, game, planned)
        rows = {row["__RowId"]: row for row in byml(zstd.decompress(mod.get(ACTOR_INFO, game.read(ACTOR_INFO))))}
        for ocarina in OCARINAS:
            path, member = f"Pack/Actor/{ocarina}.pack.zs", f"Actor/{ocarina}.engine__actor__ActorParam.bgyml"
            if ocarina not in moved:
                assert path not in mod and rows[ocarina] == game_rows[ocarina], (case, ocarina)
                continue
            assert path in mod, (case, ocarina, "no pack of its own in the mod")
            theirs, ours = game.pack(game.read(path)), game.pack(mod[path])
            own = byml(theirs[member])["Components"]
            assert byml(ours[member]) == {"$parent": "Work/" + base.removesuffix(".bgyml") + ".gyml",
                                          "Components": {key: own[key] for key in kept}}, (case, ocarina)
            assert sorted(ours) == sorted(pack_tree(ours, member, set())), (case, ocarina)
            assert all(ours[name] == theirs.get(name, bracelet.get(name)) for name in ours if name != member), case
            assert ours[base] == bracelet[base], (case, ocarina)
            # The copies' heaps: the frame's, or the item's sizes plus half again where larger, rounded up to 8. The
            # reader gives a number as its type and value.
            heaps = {key: (kind, max(game_rows["Item_Gauntlet_Goron"][key][1], size * 3 // 2) + 7 & ~7)
                     for key in ("InstanceHeapSize", "PreActorRenderInfoHeapSize")
                     for kind, size in [game_rows[ocarina][key]]}
            expected = {key: value for key, value in game_rows[ocarina].items() if key != "CalcPriority"} | heaps
            assert rows[ocarina] == expected, (case, ocarina)
            entries = dict(read_size_table(zstd.decompress(mod[SIZE_TABLE]))[1])
            size = len(zstd.decompress(mod[path], zstd_dict=game.pack_dictionary))
            assert entries[size_key(path)] >= load_size(size, PACK_OVERHEAD), (case, ocarina)


def resolved(files, member):
    """A pack member's values with its $parent chain merged in, as far as the pack holds the chain."""
    data = byml(files[member])
    parent = data.pop("$parent", None)
    path = parent and work_member(parent)
    if path not in files:
        return data

    def merge(base, over):
        if isinstance(base, dict) and isinstance(over, dict):
            return base | {key: merge(base[key], value) if key in base else value for key, value in over.items()}
        return over

    return merge(resolved(files, path), data)


def new_actors(patch, game):
    """Items with no goods actor in the game each get one, which every slot that sells the item names, at the slot's
    price over a base of 0. Each shows and names the item as the item's own actor does, and gives what that actor
    gives. The three actor tables take each new row in name order, and the size table takes each new pack."""
    sales = [(GORON_TUNIC_SLOT, "TBox_Rupee_Blue", 10), (GORON_HEART_SLOT, "Item_Shield_Mirror", 20),
             (KOKIRI_STICKS_SLOT, "TBox_Rupee_Blue", 30)]
    mod = patched(patch, game, plan([], shops=sales))
    new = {"TBox_Rupee_Blue": "Shop_TBox_Rupee_Blue", "Item_Shield_Mirror": "Shop_Item_Shield_Mirror"}
    assert sorted(p for p in mod if p.startswith("Pack/Actor/Shop_")) == \
        sorted(f"Pack/Actor/{actor}.pack.zs" for actor in new.values()), sorted(mod)

    for (shopkeepers, index, _), item, price in sales:
        for keeper, goods_list in shopkeepers:
            member = f"Component/ShopParam/{goods_list}.game__component__ShopParam.bgyml"
            entry = byml(game.pack(mod[f"Pack/Actor/{keeper}.pack.zs"])[member])["GoodsList"][index]
            assert (entry["Actor"], entry["PriceOffset"]) == (goods(new[item]), (INT, price)), (keeper, entry)

    zero_price = game.pack(game.read("Pack/Actor/Shop_Mask_Gerudo.pack.zs"))[
        "GameParameter/PriceParam/Item_Mask_Gerudo.game__pouchcontent__PriceParam.bgyml"]
    for item, actor in new.items():
        ours = game.pack(mod[f"Pack/Actor/{actor}.pack.zs"])
        theirs = game.pack(game.read(f"Pack/Actor/{item}.pack.zs"))
        components = resolved(ours, f"Actor/{actor}.engine__actor__ActorParam.bgyml")["Components"]
        own = resolved(theirs, f"Actor/{item}.engine__actor__ActorParam.bgyml")["Components"]
        for ref in ("ActorNameRef", "ModelInfoRef", "AnimationRef"):
            assert components[ref] == own[ref], (item, ref)
        for ref in ("ModelInfoRef", "AnimationRef"):
            member = own[ref].lstrip("?")
            assert ours[member] == theirs[member], (item, member)
        pouch = resolved(ours, components["PouchContentRef"].lstrip("?"))
        item_pouch = resolved(theirs, own["PouchContentRef"].lstrip("?"))
        gives = ("PouchActor", "BundleActor", "BundleActorNum")
        assert {k: pouch.get(k) for k in gives} == ({k: item_pouch.get(k) for k in gives} if any(
            k in item_pouch for k in gives) else {"PouchActor": goods(item), "BundleActor": None,
                                                    "BundleActorNum": None}), (item, pouch)
        table = resolved(ours, components["GameParameterTableRef"].lstrip("?"))
        assert ours[table["Components"]["PriceParam"].lstrip("?")] == zero_price, item

    rows = {path: byml(zstd.decompress(game.read(path))) for path in (ACTOR_INFO, GAME_ACTOR_INFO, POUCH_ACTOR_INFO)}
    by_id = {path: {row["__RowId"]: row for row in table} for path, table in rows.items()}
    for path, table in rows.items():
        ours = byml(zstd.decompress(mod[path]))
        assert [row["__RowId"] for row in ours] == sorted([row["__RowId"] for row in table] + list(new.values()))
        game_rows = with_containers(table) if path == POUCH_ACTOR_INFO else table
        assert [row for row in ours if row["__RowId"] not in new.values()] == game_rows, path
        for item, actor in new.items():
            row = next(row for row in ours if row["__RowId"] == actor)
            if path == ACTOR_INFO:
                for key in ("ActorName", "FmdbName", "ModelProjectName", "AnimationResources"):
                    assert row[key] == by_id[path][item][key], (item, key)
            elif path == GAME_ACTOR_INFO:
                assert row == by_id[path]["Shop_Armor_Zora"] | {"__RowId": actor}, (item, row)
            else:
                expected = {key: value for key, value in by_id[path][item].items() if key != "BuyingPrice"}
                assert row == expected | {"__RowId": actor}, (item, row)

    header, entries, names = read_size_table(zstd.decompress(game.read(SIZE_TABLE)))
    ours_header, ours_entries, ours_names = read_size_table(zstd.decompress(mod[SIZE_TABLE]))
    keys = [key for key, _ in ours_entries]
    assert keys == sorted(keys) and names == ours_names and ours_header[6:] != header[6:]
    ours_entries = dict(ours_entries)
    for actor in new.values():
        path = f"Pack/Actor/{actor}.pack.zs"
        size = len(zstd.decompress(mod[path], zstd_dict=game.pack_dictionary))
        assert ours_entries[size_key(path)] == load_size(size, PACK_OVERHEAD), path
    for path, overhead in ((ACTOR_INFO, ACTOR_INFO_OVERHEAD), (GAME_ACTOR_INFO, 264), (POUCH_ACTOR_INFO, 264)):
        assert ours_entries[size_key(path)] >= load_size(len(zstd.decompress(mod[path])), overhead), path
    assert len(ours_entries) == len(entries) + len(new)


def with_containers(table):
    """The game's pouch table with each weapon's row raising its kind's limit and filling it as its container's row
    does, and adding the container too, and with each bigger container adding its small one."""
    by_id = {row["__RowId"]: row for row in table}
    rows = []
    for row in table:
        if row["__RowId"] in WEAPON_CONTAINERS:
            container = by_id[WEAPON_CONTAINERS[row["__RowId"]]]
            raises = ("MaxNumGameData", "AfterExpansionMaxNum", "IsItemStockMaxIfGet")
            row = row | {key: container[key] for key in raises}
            row["ExpansionMaxNumActor"] = f"{container['ExpansionMaxNumActor']},{goods(container['__RowId'])}"
        elif row["__RowId"] in BIGGER_CONTAINERS:
            small = goods(BIGGER_CONTAINERS[row["__RowId"]])
            row = row | {"ExpansionMaxNumActor": f"{row['ExpansionMaxNumActor']},{small}"}
        rows.append(row)
    return rows


def every_mod_rows(game, paths):
    """Each actor table's rows by __RowId as every mod has them: the game's, with the weapons' pouch rows changed."""
    rows = {}
    for path in paths:
        table = byml(zstd.decompress(game.read(path)))
        rows[path] = {row["__RowId"]: row for row in (with_containers(table) if path == POUCH_ACTOR_INFO else table)}
    return rows


def weapon_copies(patch, game):
    """A weapon planned at a Gold Skulltula or a loose spot is given by a copy whose pouch row is the weapon's as every
    mod changes it, so the copy brings the container, its limit and its ammunition too."""
    mod = patched(patch, game, plan([], skulltulas=[(*SIDE_ROOM_SKULLTULA, "Item_Range_Bow")],
                                    loose_items=[(*LAKE_HEART_PIECE, "Item_Range_SlingShot")]))
    rows = every_mod_rows(game, [POUCH_ACTOR_INFO])[POUCH_ACTOR_INFO]
    ours = {row["__RowId"]: row for row in byml(zstd.decompress(mod[POUCH_ACTOR_INFO]))}
    for item, copy in (("Item_Range_Bow", f"{TOKEN}_Item_Range_Bow"),
                       ("Item_Range_SlingShot", "Obj_PickupShield_Item_Range_SlingShot")):
        assert ours[copy] == rows[item] | {"__RowId": copy}, copy


def weapons_bring_containers(patch, game):
    """In every mod, getting the Bow or the Slingshot gives what its small container gives: the limit of its arrows or
    seeds, filled, and the container itself, which a shop asks for before it sells arrows or seeds. Every other row is
    the game's, and the size table takes the larger table."""
    mod = every_mod(patch, game)
    table = byml(zstd.decompress(game.read(POUCH_ACTOR_INFO)))
    assert byml(zstd.decompress(mod[POUCH_ACTOR_INFO])) == with_containers(table)
    header, entries, names = read_size_table(zstd.decompress(game.read(SIZE_TABLE)))
    size = load_size(len(zstd.decompress(mod[POUCH_ACTOR_INFO])))
    expected = [(key, max(entry, size) if key == size_key(POUCH_ACTOR_INFO) else entry) for key, entry in entries]
    assert read_size_table(zstd.decompress(mod[SIZE_TABLE])) == (header, expected, names)


def bigger_containers_bring_the_small_one(patch, game):
    """In every mod, a bigger quiver, bullet bag, bomb bag, stick bag or nut bag gives the small one of its kind too,
    which a shop asks for before it sells arrows or seeds and the rolling Goron asks for before he gives his prize. Its
    limit, its fill and every other value are the game's."""
    theirs = {row["__RowId"]: row for row in byml(zstd.decompress(game.read(POUCH_ACTOR_INFO)))}
    ours = {row["__RowId"]: row for row in byml(zstd.decompress(every_mod(patch, game)[POUCH_ACTOR_INFO]))}
    for bigger, small in BIGGER_CONTAINERS.items():
        listed = theirs[bigger]["ExpansionMaxNumActor"]
        assert ours[bigger] == theirs[bigger] | {"ExpansionMaxNumActor": f"{listed},{goods(small)}"}, bigger


def bombs_bring_no_bag(patch, game):
    """In every mod a find of bombs brings no bomb bag, as in SoH, where bombs found with no bag are lost. The pouch
    system's module sends bombs to its default case, which adds nothing, and a first find of sticks, nuts or seeds
    still brings the small bag of its kind."""
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    from quests import AINB_STRING_SELECTOR, Ainb

    def cases(pack):
        module = Ainb(game.pack(pack)[FIRST_FIND_BAG])
        selector, = (index for index, node in enumerate(module.nodes) if node["kind"] == AINB_STRING_SELECTOR)
        return module, module.cases(selector)

    module, theirs = cases(game.read(POUCH_SYSTEM))
    assert module.nodes[theirs["その他"]]["name"] == "OneshotDoNothing", theirs
    _, ours = cases(every_mod(patch, game).get(POUCH_SYSTEM) or game.read(POUCH_SYSTEM))
    assert ours == theirs | {"Item_Bomb": theirs["その他"]}, ours


GORON_CITY_ADULT = "Logic/GoronCity_Adult_Prefab_118a.logic.module.ainb"
GORON_SHOP_SHUTTER = "Obj_Goron_SwitchShutter_A_02_6d61"
DARUNIA_SHUTTER = "Obj_Goron_SwitchShutter_A_01_065a"
# An input of a logic module that reads no node holds its own value under these flags, as each such true-or-false input
# of the module does.
AINB_OWN_VALUE = 0x01800000


def goron_shop_waits_for_the_gift(patch, game):
    """In every mod the adult Goron Shop's shutter stands until Darunia's son has given, whatever the Fire quest's step.
    In the game the module removes both shutters, the shop's and Darunia's, once the quest is past TalkDaruniaJr. Every
    mod's shop shutter is removed by no node, and Darunia's still goes past that step. The module keeps its size, and no
    byte of it differs from the game's outside that one input."""
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    from quests import Ainb
    theirs = game.read(GORON_CITY_ADULT)
    ours = every_mod(patch, game).get(GORON_CITY_ADULT) or theirs
    assert len(ours) == len(theirs)
    expected = Ainb(theirs).nodes
    shutters = {node["strings"]["InstanceName"]: node for node in expected
                if node["name"] == "ActorLogicOnOffActorGetState"}
    assert sorted(shutters) == [DARUNIA_SHUTTER, GORON_SHOP_SHUTTER], sorted(shutters)
    for shutter in shutters.values():
        talked, = (source for kind, name, source, output, _ in shutter["inputs"]
                   if (kind, name, output) == ("bool", "Logic_Delete", 0))
        quest = expected[talked]
        assert quest["name"] == "HoldChallengeCurrentStepCheckOrder" and quest["strings"] == {
            "ChallengeName": "Work/Challenge/SageOfFire.game__challenge__Challenge.gyml",
            "ChallengeStepName": "TalkDaruniaJr"} and quest["outputs"][0] == ("bool", "IsAfter"), quest
    shop = shutters[GORON_SHOP_SHUTTER]
    shop["inputs"] = [("bool", "Logic_Delete", -1, 0, AINB_OWN_VALUE) if input[:2] == ("bool", "Logic_Delete")
                      else input for input in shop["inputs"]]
    shop["bools"]["Logic_Delete"] = False
    assert Ainb(ours).nodes == expected
    changed = [at for at, (our, their) in enumerate(zip(ours, theirs)) if our != their]
    assert changed[-1] - changed[0] < 16, changed


def raised_pouch_entry(patch, game, table):
    """A decompressed size table, read, with the pouch table's entry as every mod raises it."""
    header, entries, names = read_size_table(table)
    pouch = size_key(POUCH_ACTOR_INFO)
    raised = dict(read_size_table(zstd.decompress(every_mod(patch, game)[SIZE_TABLE]))[1])[pouch]
    return header, [(key, max(size, raised) if key == pouch else size) for key, size in entries], names


def read_size_table(data):
    """A decompressed RESTBL size table: its header, its (CRC-32, size) entries in order, and the name entries."""
    assert data[:6] == b"RESTBL" and struct.unpack_from("<I", data, 6)[0] == 1, data[:10]
    end = 22 + 8 * struct.unpack_from("<I", data, 14)[0]
    return data[:22], list(struct.iter_unpack("<II", data[22:end])), data[end:]


def size_key(path):
    """The size table keys a file by the CRC-32 of its path without the .zs."""
    return zlib.crc32(path.removesuffix(".zs").encode())


def load_size(size, overhead=264):
    """The size table entry the game gives one of its files, from the file's decompressed size. The overhead is 264
    for a placement file and EVENT_FLOW_OVERHEAD for an event flow."""
    return (size + 31) // 32 * 32 + overhead


EVENT_FLOW_OVERHEAD = 272


def placement_sizes(game, mod, paths):
    """The decompressed size of each placement file in the mod, by its size table key."""
    return {size_key(p): len(zstd.decompress(mod[p], zstd_dict=game.dictionary)) for p in paths}


def size_table_entries(patch, game):
    # The rotated chests keep their files' sizes rounded up to 32 bytes. The new item grows the Water Temple file past
    # what its entry lets the game load.
    chests = rotated(game) + [(LONGSHOT_CHEST, [WATER_STATIC], "Item_DekuStickBundle_Small")]
    game_frame = game.read(SIZE_TABLE)
    header, entries, names = raised_pouch_entry(patch, game, zstd.decompress(game_frame))
    mod = patched(patch, game, plan(chests))
    changed = sorted({path for _, files, _ in chests for path in files})
    assert sorted(mod) == sorted(changed + [SIZE_TABLE, SWORD_FLOW]), sorted(mod)
    sizes = placement_sizes(game, mod, changed)
    game_sizes = dict(entries)
    assert [p for p in changed if load_size(sizes[size_key(p)]) > game_sizes[size_key(p)]] == [WATER_STATIC]
    # Each written file's entry is large enough for its size, and every other byte of the table is every mod's.
    expected = [(key, max(size, load_size(sizes[key])) if key in sizes else size) for key, size in entries]
    assert read_size_table(zstd.decompress(mod[SIZE_TABLE])) == (header, expected, names)
    assert_same_frame_header(mod[SIZE_TABLE], game_frame)


def size_table_unchanged(patch, game):
    _, entries, _ = read_size_table(zstd.decompress(game.read(SIZE_TABLE)))
    game_sizes = dict(entries)
    mod = patched(patch, game, plan(rotated(game)))
    changed = sorted({path for _, files in ROTATED for path in files})
    sizes = placement_sizes(game, mod, changed)
    # Every written file still fits its entry, so the table is left out.
    assert all(load_size(size) <= game_sizes[key] for key, size in sizes.items()), sizes
    assert sorted(mod) == sorted(changed + [SWORD_FLOW]), sorted(mod)


# Every shuffle at its widest. Songs anywhere need an open forest.
EVERY_SHUFFLE = {"Kokiri Forest": "Open", "Shop goods": "Seven per shop shuffled",
                 "Gifts": ["Minigames", "Characters", "House of Skulltula", "100 Gold Skulltulas", "Great Fairies",
                           "Story gifts", "Gerudo Pass", "Malon's Egg", "Zelda's Letter", "Ocarinas", "Cows",
                           "Biggoron Quest", "Deku Scrubs (One Time Rewards)"],
                 "Dungeon rewards": "Shuffled", "Gold Skulltulas": "All", "Songs": "Anywhere",
                 "Loose items": "Shuffled", "Kokiri Sword": "Shuffled", "Small keys": "Anywhere",
                 "Boss keys": "Anywhere", "Ganon's boss key": "Anywhere", "Maps and compasses": "Anywhere"}


def game_member_sizes(game):
    """The size of each member of the game's actor packs, by its name, which has one size in every pack."""
    return {name: len(data) for path in game.files if path.startswith("Pack/Actor/") and path.endswith(".pack.zs")
            for name, data in game.pack(game.read(path)).items()}


def size_table_growth(patch, game, seedgen):
    """The game loads a file, and an actor's pack member, in a heap sized by its own size table entry. In a seed's mod
    each file the game also has, and each pack member with an entry of its own, has the game's entry raised by what its
    size rounded up to 32 bytes grew. The seed shuffles everything, so its mod grows Darunia's son's schedule and the
    songs' model info past their rounded sizes."""
    mod = mod_files(patch, game, generated_plan(seedgen, "1", EVERY_SHUFFLE))
    game_entries = dict(read_size_table(zstd.decompress(game.read(SIZE_TABLE)))[1])
    entries = dict(read_size_table(zstd.decompress(mod[SIZE_TABLE]))[1])
    members = game_member_sizes(game)
    sizes = {}  # each file's and member's size in the game and in the mod
    for path, data in mod.items():
        if path in game.files and path != SIZE_TABLE:
            sizes[path] = [len(decompressed(game, d) if path.endswith(".zs") else d) for d in (game.read(path), data)]
        if path.startswith("Pack/Actor/"):
            for name, member in game.pack(data).items():
                if name in members:
                    # A member several packs hold has one entry, which the largest copy needs.
                    sizes[name] = [members[name], max(len(member), sizes.get(name, [0, 0])[1])]
    grown = {name for name, (theirs, ours) in sizes.items() if load_size(ours, 0) > load_size(theirs, 0)}
    assert DARUNIA_JR_SCHEDULE in grown and any(name.startswith("Component/ModelInfo/Item_Melody_") for name in grown)
    short = {}
    for name, (theirs, ours) in sizes.items():
        if size_key(name) in game_entries:
            needed = game_entries[size_key(name)] + max(0, load_size(ours, 0) - load_size(theirs, 0))
            if entries[size_key(name)] < needed:
                short[name] = f"{theirs} -> {ours} bytes, entry {entries[size_key(name)]}, needs {needed}"
    assert not short, "\n".join(f"{name}: {why}" for name, why in sorted(short.items()))


def gift(patch, game):
    """A gift written into its flow: read apart from the patcher, the flow is the game's with the one parameter
    changed. The Boomerang's name keeps the flow inside its size table entry, so the table is left out."""
    _, entries, _ = read_size_table(zstd.decompress(game.read(SIZE_TABLE)))
    mod = patched(patch, game, plan([], event_texts=[(*BOTTLE_GIFT, "Item_Boomerang")]))
    assert sorted(mod) == [SHOP_CHILD_FLOW], sorted(mod)
    data = zstd.decompress(mod[SHOP_CHILD_FLOW], zstd_dict=game.zs_dictionary)
    assert load_size(len(data), EVENT_FLOW_OVERHEAD) <= dict(entries)[size_key(SHOP_CHILD_FLOW)]
    expected = game.event_flow(game.read(SHOP_CHILD_FLOW))
    give(expected, BOTTLE_GIFT, "Item_Bottle", "Item_Boomerang")
    assert event_flow(data) == expected

    # The item the flow already gives changes nothing, so nothing is written.
    mod = patched(patch, game, plan([], event_texts=[(*BOTTLE_GIFT, "Item_Bottle")]))
    assert sorted(mod) == [], sorted(mod)

    # A shorter name leaves the flow no larger, so the size table is left out, and the flow reads as the game's with
    # that name. The same holds for a name whose text ends on an 8-byte boundary.
    for site, old, new in ((DINS_FIRE_GIFT, "Item_DinFire", "Item_Hammer"),
                           (NAYRUS_LOVE_GIFT, "Item_NayruLove", "Item_Hammer")):
        mod = patched(patch, game, plan([], event_texts=[(*site, new)]))
        assert sorted(mod) == [site[0]], sorted(mod)
        expected = game.event_flow(game.read(site[0]))
        give(expected, site, old, new)
        assert game.event_flow(mod[site[0]]) == expected

    # Two gifts in one flow, in either order of the plan: both are written.
    gifts = [(*COJIRO_GIFT, "Item_Boomerang"), (*POCKET_EGG_GIFT, "Item_Gauntlet_Silver")]
    expected = game.event_flow(game.read(ANJU_FLOW))
    give(expected, COJIRO_GIFT, "Item_CojiroCucco", "Item_Boomerang")
    give(expected, POCKET_EGG_GIFT, "Item_PocketEgg", "Item_Gauntlet_Silver")
    for order in (gifts, gifts[::-1]):
        mod = patched(patch, game, plan([], event_texts=order))
        assert ANJU_FLOW in mod, sorted(mod)
        assert game.event_flow(mod[ANJU_FLOW]) == expected


def gift_size_table(patch, game):
    """A gift that grows its flow past its size table entry: the entry is raised to what the flow needs, every other
    byte of the table is every mod's, and the flow, read apart from the patcher, is the game's with the one parameter
    changed."""
    path = DINS_FIRE_GIFT[0]
    header, entries, names = raised_pouch_entry(patch, game, zstd.decompress(game.read(SIZE_TABLE)))
    mod = patched(patch, game, plan([], event_texts=[(*DINS_FIRE_GIFT, "Item_HeavyBoot")]))
    assert sorted(mod) == sorted([path, SIZE_TABLE]), sorted(mod)
    data = zstd.decompress(mod[path], zstd_dict=game.zs_dictionary)
    table = zstd.decompress(mod[SIZE_TABLE])
    needed = load_size(len(data), EVENT_FLOW_OVERHEAD)
    assert needed > dict(entries)[size_key(path)], needed
    assert read_size_table(table) == (header, [(k, needed if k == size_key(path) else v) for k, v in entries], names)
    expected = game.event_flow(game.read(path))
    give(expected, DINS_FIRE_GIFT, "Item_DinFire", "Item_HeavyBoot")
    assert event_flow(data) == expected


def event_numbers(patch, game):
    """Melody types written into Impa's lesson: read apart from the patcher, the flow is the game's with the two
    parameters changed, and keeps its size, so the size table is left out. With the line and the gift in the same
    plan, all four are written."""
    numbers = [(*IMPA_EXAMPLE, MINUET), (*IMPA_FOLLOW, MINUET)]
    mod = patched(patch, game, plan([], event_numbers=numbers))
    assert sorted(mod) == [IMPA_LESSON_FLOW], sorted(mod)
    data = zstd.decompress(mod[IMPA_LESSON_FLOW], zstd_dict=game.zs_dictionary)
    assert len(data) == len(zstd.decompress(game.read(IMPA_LESSON_FLOW), zstd_dict=game.zs_dictionary))
    expected = game.event_flow(game.read(IMPA_LESSON_FLOW))
    set_number(expected, IMPA_EXAMPLE, LULLABY, MINUET)
    set_number(expected, IMPA_FOLLOW, LULLABY, MINUET)
    assert event_flow(data) == expected

    # The melody the lesson already teaches changes nothing, so nothing is written.
    mod = patched(patch, game, plan([], event_numbers=[(*IMPA_EXAMPLE, LULLABY), (*IMPA_FOLLOW, LULLABY)]))
    assert sorted(mod) == [], sorted(mod)

    line = "EventFlowMsg/Dm_MelodyGet_Forest:Dm_MelodyGet_Forest_0009"
    mod = patched(patch, game, plan([], event_texts=[(*IMPA_LINE, line), (*IMPA_GIFT, "Item_Melody_ForestMinuet")],
                                    event_numbers=numbers))
    expected = game.event_flow(game.read(IMPA_LESSON_FLOW))
    set_number(expected, IMPA_EXAMPLE, LULLABY, MINUET)
    set_number(expected, IMPA_FOLLOW, LULLABY, MINUET)
    string_parameter(expected, *IMPA_LINE[1:])[1] = line
    give(expected, IMPA_GIFT, "Item_Melody_ZeldaLullaby", "Item_Melody_ForestMinuet")
    assert game.event_flow(mod[IMPA_LESSON_FLOW]) == expected


BIGGORON_FLOW = "Event/EventFlow/Npc_Goron_Biggoron_Adult.bfevfl.zs"
BIGGORON_MESSAGES = "EventFlowMsg/Npc_Goron_Biggoron_Adult"
GET_IN_FLOW = "Event/EventFlow/Dm_SY_GetInEvent.bfevfl.zs"


def sent_on(flow, event, next_event):
    """The parsed flow with the event going on to next_event, or ending its branch where that is None: an action, a join
    or a sub-flow call by its next event, a switch by each of its cases. Its entry points list the calls they then
    reach."""
    events = flow["events"]
    index = {named[0]: i for i, named in enumerate(events)}
    sent, target = events[index[event]], struct.pack("<H", 0xFFFF if next_event is None else index[next_event])
    if sent[1][0] in (1, 5):
        cases = bytearray(sent[3])
        for case in range(struct.unpack_from("<H", sent[1], 2)[0]):
            cases[8 * case + 4:8 * case + 6] = target
        sent[3] = bytes(cases)
    else:
        sent[1] = sent[1][:2] + target + sent[1][4:]
    return with_listed_calls(flow)


def event_nexts(patch, game):
    """Each event the plan sends on goes on to the event it names, and its flow is the game's otherwise: an action or a
    sub-flow call by its next event, a switch by each of its cases. Here the three that Biggoron's place needs: his
    hand-over's last line goes on to the write of his talk flag, his question whether Link holds the Giant's Knife to
    the wait's question, and the get flow's entry for his sword past its wait."""
    nexts = [(BIGGORON_FLOW, "Event112", "Event21"), (BIGGORON_FLOW, "Event53", "Event71"),
             (GET_IN_FLOW, "Event334", "Event392")]
    mod = patched(patch, game, plan([], event_nexts=nexts))
    assert sorted(mod) == sorted([BIGGORON_FLOW, GET_IN_FLOW]), sorted(mod)
    expected = {}
    for flow, event, next_event in nexts:
        expected[flow] = sent_on(expected.get(flow) or game.event_flow(game.read(flow)), event, next_event)
    for flow, flowchart in expected.items():
        assert game.event_flow(mod[flow]) == flowchart, flow


FIELD_PAN_FLOW = "Event/EventFlow/Dm_HrlField_0000.bfevfl.zs"


def event_ends(patch, game):
    mod = patched(patch, game, plan([], event_nexts=[(FIELD_PAN_FLOW, "Event37", None)]))
    assert sorted(mod) == [FIELD_PAN_FLOW], sorted(mod)
    flow = game.event_flow(game.read(FIELD_PAN_FLOW))
    assert struct.unpack_from("<H", flow["events"][[e[0] for e in flow["events"]].index("Event37")][1], 2)[0] != 0xFFFF
    assert game.event_flow(mod[FIELD_PAN_FLOW]) == sent_on(flow, "Event37", None)


def entered_at(flow, entry, event):
    index = [named[0] for named in flow["events"]].index(event)
    names = [name for _, name in flow["entry points"][0][1:]]
    started = flow["entry points"][1][names.index(entry)]
    started[0] = started[0][:4] + struct.pack("<H", index)
    return with_listed_calls(flow)


def event_entries(patch, game):
    mod = patched(patch, game, plan([], event_entries=[(FIELD_PAN_FLOW, "EntryPoint0", "Event52")]))
    assert sorted(mod) == [FIELD_PAN_FLOW], sorted(mod)
    theirs = game.event_flow(game.read(FIELD_PAN_FLOW))
    assert game.event_flow(mod[FIELD_PAN_FLOW]) != theirs
    assert game.event_flow(mod[FIELD_PAN_FLOW]) == entered_at(theirs, "EntryPoint0", "Event52")


COW_FLOW = "Event/EventFlow/Animal_Cow.bfevfl.zs"
# The entry the house cow's song moves to, and the one the valley cow's song and the fortress cow's call.
HOUSE_COW_MILK = "PushToBottleMilk_LinkHouse"
GERUDO_COW_MILK = "PushToBottleMilk_LinkHouse0"
HAND_OVER = ["Dm_SY_GetInEvent", "GetInEvent_NotLookatObjectTurnOff"]


def flow_values(container):
    """A parsed container's values by key: an integer, a Boolean, a string, an argument's name or an actor's names."""
    if container is None:
        return {}
    dic, held = container
    decoded = {2: lambda v: struct.unpack("<i", v[0])[0], 3: lambda v: {0: False, 0x80000001: True}[
        struct.unpack("<I", v[0])[0]], 0: lambda v: v[0], 5: lambda v: v[0], 12: tuple}
    return {key: decoded.get(kind, lambda v: v)(value) for (_, key), (kind, *value) in zip(dic[1:], held)}


def entry_point(flow, name):
    """The parsed flow's entry point of the name: its first event and the calls it lists."""
    names = [named for _, named in flow["entry points"][0][1:]]
    head, calls = flow["entry points"][1][names.index(name)][:2]
    return struct.unpack_from("<H", head, 4)[0], list(struct.unpack(f"<{len(calls) // 2}H", calls))


def readable(flow, index):
    """An event of a parsed flow: its type, actor and verb, next event, values, cases and what a call calls."""
    _, head, *rest = flow["events"][index]
    kind, field = head[0], struct.unpack_from("<H", head, 2)[0]
    event = {"type": ["action", "switch", "fork", "join", "call"][kind] if kind < 5 else kind}
    if kind in (0, 1):
        actor, verb = flow["actors"][struct.unpack_from("<H", head, 4)[0]], struct.unpack_from("<H", head, 6)[0]
        event |= {"actor": actor[0], "verb": (actor[5] if kind == 0 else actor[6])[verb]}
    if kind in (0, 3, 4):
        event["next"] = field
    if kind in (0, 1, 4):
        event["values"] = flow_values(rest[0])
    if kind == 1:
        event["cases"] = dict(struct.iter_unpack("<IHxx", rest[1]))
    if kind == 4:
        event["calls"] = rest[1:3]
    return event


def asked(flag, yes, no):
    return {"type": "switch", "actor": "GameDataActor", "verb": "EventQueryIsGameDataBool",
            "values": {"Index": -1, "GameDataName": flag}, "cases": {0: yes, 1: no}}


def gates(patch, game):
    """A gate at the head of an entry point gives its item once: a question on the plan's claim whose true case goes on
    to the entry's own first event, and otherwise the claim's write and the item's hand-over, a call listed among the
    entry's calls that ends its branch. The entry two cows run, one only a child meets and one only an adult, takes a
    child's gate and an adult's behind one question on Link's age. Every other event, actor and entry point is the
    game's, and the game data list holds the claims. Two gates of one entry point for the same age, or one for any age
    beside another, are refused, as is a gate whose hand-over reaches a flow that an event reaching its entry may not
    call."""
    house = (COW_FLOW, HOUSE_COW_MILK, "Kaepora_Once_1", "Item_Bottle", "any")
    valley = (COW_FLOW, GERUDO_COW_MILK, "Kaepora_Once_2", "Obj_Heart_Piece", "child")
    fortress = (COW_FLOW, GERUDO_COW_MILK, "Kaepora_Once_3", "TBox_Rupee_Blue", "adult")
    claims = [house[2], valley[2], fortress[2]]
    mod = patched(patch, game, plan([], claims=claims, gates=[house, valley, fortress]))
    theirs, ours = game.event_flow(game.read(COW_FLOW)), game.event_flow(mod[COW_FLOW])
    n = len(theirs["events"])
    assert ours["events"][:n] == theirs["events"] and ours["actors"] == theirs["actors"]
    assert ours["entry points"][0] == theirs["entry points"][0]
    added = set()

    def gate(head, first, claim, item):
        question = readable(ours, head)
        assert question == asked(claim, first, question["cases"][1]), (claim, question)
        write = readable(ours, question["cases"][1])
        assert write == {"type": "action", "actor": "GameDataActor", "verb": "EventTriggerSetGameDataBool",
                         "next": write["next"], "values": {"Value": True, "Index": -1, "GameDataName": claim}}, write
        give = readable(ours, write["next"])
        assert give == {"type": "call", "next": 0xFFFF, "values": {"ActorName": item}, "calls": HAND_OVER}, give
        added.update({head, question["cases"][1], write["next"]})
        return write["next"]

    (first, calls), (head, listed) = entry_point(theirs, HOUSE_COW_MILK), entry_point(ours, HOUSE_COW_MILK)
    assert listed == calls + [gate(head, first, house[2], house[3])], listed
    (first, calls), (head, listed) = entry_point(theirs, GERUDO_COW_MILK), entry_point(ours, GERUDO_COW_MILK)
    age = readable(ours, head)
    child, adult = age["cases"][0], age["cases"][1]
    assert age == asked("Sequence_IsChildhood", child, adult), age
    added.add(head)
    assert listed == calls + [gate(child, first, valley[2], valley[3]), gate(adult, first, fortress[2], fortress[3])]
    assert added == set(range(n, len(ours["events"]))), sorted(added)
    others = [(e, d) for e, d in zip(theirs["entry points"][0][1:], theirs["entry points"][1])
              if e[1] not in (HOUSE_COW_MILK, GERUDO_COW_MILK)]
    assert all(d in ours["entry points"][1] for _, d in others)
    held = {entry["Hash"] for entry in game.game_data_list(mod[GAME_DATA_LIST])["Data"]["Bool"]}
    assert {(UINT, murmur3(claim)) for claim in claims} <= held
    refused = [([valley, (*fortress[:4], "child")], (GERUDO_COW_MILK,)),
               ([(*valley[:4], "any"), fortress], (GERUDO_COW_MILK,)),
               ([(COW_FLOW, "CowTalk", house[2], house[3], "any")], ("Animal_Cow_D_T", "CowTalk", "Dm_SY_GetInEvent"))]
    for gates_, words in refused:
        with tempfile.TemporaryDirectory() as tmp:
            result = run(patch, game, plan([], claims=claims, gates=gates_), pathlib.Path(tmp))
        assert result.returncode != 0 and all(word in result.stderr for word in words), result.stderr


EVENT_SETTING = "RSDB/EventSetting.Product.111.rstbl.byml.zs"
ANALYZED_EVENTS = "RSDB/GameAnalyzedEventInfo.Product.111.rstbl.byml.zs"
HYRULE_FIELD_CHILD_STATIC = "Banc/HyruleField/HyruleField_Child_Static.bcett.byml.zs"
HYRULE_FIELD_ADULT_DYNAMIC = "Banc/HyruleField/HyruleField_Adult_Dynamic.bcett.byml.zs"
# The Lon Lon stable's northern cow, as a child and as an adult meet it.
NORTHERN_STABLE_COW = [(HYRULE_FIELD_CHILD_STATIC, 5665703420335364217),
                       (HYRULE_FIELD_ADULT_DYNAMIC, 6142142215325798939)]


def cow_copies(patch, game):
    """A copy of the plain cow is the plain cow's pack with three members of its own, laid out in the plain cow's byte
    order: its actor, a child of the plain one's that takes the Gerudo Valley cow's schedule and its own table, the
    table, which names its own song parameter, and the song parameter, which names its song event. Its rows in the
    actor tables are the house cow's. Its song and milk events have the plain cow's two rows, with entry points of its
    own in the cow flow: its song a copy of the plain one's call that names the copy as the cow, the actor and the event
    its song moves to, and its milk a copy of the plain milk's events, headed here by a gate, with the plain cow's lines
    spoken by the copy. Its placed cows name it, and nothing else of their files changes. The game data list keeps a
    played record of each new event, and the size table takes the new pack and every grown file."""
    name, song_event, milk_event = "Animal_Cow_Test", "Animal_Cow_Test_GiveMilk", "Animal_Cow_PushToBottleMilk_Test"
    gate = (COW_FLOW, "PushToBottleMilk_Test", "Kaepora_Once_1", "Item_Bottle", "any")
    mod = patched(patch, game, plan([], claims=[gate[2]], cow_copies=[(name, NORTHERN_STABLE_COW)], gates=[gate]))

    plain = game.pack(game.read("Pack/Actor/Animal_Cow.pack.zs"))
    ours = game.pack(mod[f"Pack/Actor/{name}.pack.zs"])
    table = f"GameParameter/GameParameterTable/{name}.engine__actor__GameParameterTable.bgyml"
    song = f"GameParameter/ReplaceEventParam/{name}.game__ocarina__ReplaceEventParam.bgyml"
    own = {member: data for member, data in ours.items() if member not in plain}
    assert {member: data for member, data in ours.items() if member in plain} == plain
    assert {member: byml(data) for member, data in own.items()} == {
        f"Actor/{name}.engine__actor__ActorParam.bgyml": {
            "$parent": "Work/Actor/Animal_Cow.engine__actor__ActorParam.gyml",
            "Components": {"AIScheduleRef": "?Component/AIScheduleParam/Animal_Cow_GerudoValley.game__component__"
                                            "AIScheduleParam.bgyml", "GameParameterTableRef": "?" + table}},
        table: {"$parent": "Work/GameParameter/GameParameterTable/Animal_Cow.engine__actor__GameParameterTable.gyml",
                "Category": "GameParameterTableDefault", "Components": {"ReplaceEventParam": "?" + song}},
        song: {"EventName": f"Work/Event/EventSetting/{song_event}.engine__event__EventSettingParam.gyml"}}
    order = plain["GameParameter/ReplaceEventParam/Animal_Cow.game__ocarina__ReplaceEventParam.bgyml"][:2]
    assert all(data[:2] == order for data in own.values())

    for path, copied in ((ACTOR_INFO, {name: ("Animal_Cow_LinkHouse", {})}),
                         (GAME_ACTOR_INFO, {name: ("Animal_Cow_LinkHouse", {})}),
                         (EVENT_SETTING, {song_event: ("Animal_Cow_GiveMilk", {"EntryPointName": "GiveMilk_Test"}),
                                          milk_event: ("Animal_Cow_PushToBottleMilk",
                                                       {"EntryPointName": "PushToBottleMilk_Test"})}),
                         (ANALYZED_EVENTS, {song_event: ("Animal_Cow_GiveMilk", {}),
                                            milk_event: ("Animal_Cow_PushToBottleMilk", {})})):
        theirs = {row["__RowId"]: row for row in byml(zstd.decompress(game.read(path)))}
        rows = byml(zstd.decompress(mod[path]))
        assert [row["__RowId"] for row in rows] == sorted([*theirs, *copied]), path
        by_id = {row["__RowId"]: row for row in rows}
        assert {key: row for key, row in by_id.items() if key not in copied} == theirs, path
        for key, (source, fields) in copied.items():
            expected = theirs[source] | fields | {"__RowId": key}
            if path == ANALYZED_EVENTS and key == song_event:
                expected["ChildEventList"] = sorted(milk_event if child == "Animal_Cow_PushToBottleMilk" else child
                                                    for child in theirs[source]["ChildEventList"])
            assert by_id[key] == expected, (path, key)

    for path, cow in NORTHERN_STABLE_COW:
        theirs, placed = game.placement(game.read(path)), game.placement(mod[path])
        assert actor(theirs, cow)["Gyaml"] == "Animal_Cow"
        actor(theirs, cow)["Gyaml"] = name
        assert placed == theirs, path

    theirs, flow = game.event_flow(game.read(COW_FLOW)), game.event_flow(mod[COW_FLOW])
    plain_actor = next(a for a in theirs["actors"] if a[:2] == ["Animal_Cow", ""])
    assert flow["actors"] == theirs["actors"] + [[name, *plain_actor[1:]]]
    call, calls = entry_point(flow, "GiveMilk_Test")
    expected = readable(theirs, entry_point(theirs, "GiveMilk")[0])
    expected["values"] |= {"Cow": name, "EventName": milk_event, "Actor": (name, "")}
    assert readable(flow, call) == expected and calls == [call]

    def walk(f, start):
        order, todo = [], [start]
        while todo:
            at = todo.pop(0)
            if at != 0xFFFF and at not in order:
                order.append(at)
                event = readable(f, at)
                todo += [event["next"]] if "next" in event else []
                todo += list(event.get("cases", {}).values())
        return order

    head, listed = entry_point(flow, "PushToBottleMilk_Test")
    question = readable(flow, head)
    give = readable(flow, question["cases"][1])["next"]
    plain_milk = entry_point(theirs, "PushToBottleMilk")
    moved = dict(zip(walk(theirs, plain_milk[0]), walk(flow, question["cases"][0]), strict=True)) | {0xFFFF: 0xFFFF}
    for old, new in moved.items():
        if old == 0xFFFF:
            continue
        event = readable(theirs, old)
        if event.get("actor") == "Animal_Cow":
            event["actor"] = name
        if "next" in event:
            event["next"] = moved[event["next"]]
        if "cases" in event:
            event["cases"] = {value: moved[at] for value, at in event["cases"].items()}
        assert readable(flow, new) == event, (old, new)
    assert listed == [moved[at] for at in plain_milk[1]] + [give], listed
    held = {entry["Hash"] for entry in game.game_data_list(mod[GAME_DATA_LIST])["Data"]["Bool"]}
    assert {(UINT, murmur3(f"HavePlayedEvent.{event}")) for event in (song_event, milk_event)} <= held
    sizes = dict(read_size_table(zstd.decompress(mod[SIZE_TABLE]))[1])
    pack = f"Pack/Actor/{name}.pack.zs"
    assert sizes[size_key(pack)] == load_size(len(zstd.decompress(mod[pack], zstd_dict=game.pack_dictionary)),
                                              PACK_OVERHEAD)
    for path in (EVENT_SETTING, ANALYZED_EVENTS, GAME_ACTOR_INFO, COW_FLOW, *dict(NORTHERN_STABLE_COW)):
        data = zstd.decompress(mod[path], zstd_dict=None if path.startswith("RSDB/") else game.dictionary
                               if path.startswith("Banc/") else game.zs_dictionary)
        assert sizes[size_key(path)] >= load_size(len(data), EVENT_FLOW_OVERHEAD if path == COW_FLOW else 264), path


def cows(patch, game, seedgen):
    """In the mod of a seed with "Cows" ticked, each cow of remake/cows.tsv gives the plan's item once: its milk entry
    in the cow flow starts at a question on its claim, Kaepora_Once_ and the lowest hash of its placed cows. The entry
    the Gerudo Valley and the Gerudo Fortress cows share asks Link's age first, and a child goes on to the valley cow's
    claim and an adult to the fortress cow's. Each cow the plain cow's actor places has a copy of its own, which its
    placed cows name, with its own pack and song and milk events. The game data list holds every claim."""
    planned = generated_plan(seedgen, "1", {"Gifts": ["Cows"]})
    mod = patched(patch, game, planned)
    with open(pathlib.Path(__file__).resolve().parent.parent / "remake" / "cows.tsv", newline="") as f:
        rows = list(csv.DictReader(f, delimiter="\t"))
    flow = game.event_flow(mod[COW_FLOW])
    gates = {gate["claim"]: gate for gate in planned["gates"]}
    settings = {row["__RowId"]: row for row in byml(zstd.decompress(mod[EVENT_SETTING]))}
    held = {entry["Hash"] for entry in game.game_data_list(mod[GAME_DATA_LIST])["Data"]["Bool"]}
    assert len(gates) == len(rows) == 8 and len(planned["cow_copies"]) == sum(bool(row["copy"]) for row in rows)
    for row in rows:
        placed = [(path, int(h)) for path, h in (cow.split("#") for cow in row["placements"].split(","))]
        lowest = min(h for _, h in placed)
        copy = row["copy"]
        gate = gates[f"Kaepora_Once_{lowest}"]
        assert (gate["entry"], gate["age"]) == (row["entry"], row["age"]), row
        head = entry_point(flow, gate["entry"])[0]
        if gate["age"] != "any":
            age = readable(flow, head)
            assert age["values"]["GameDataName"] == "Sequence_IsChildhood", row
            head = age["cases"][0 if gate["age"] == "child" else 1]
        question = readable(flow, head)
        assert question["values"]["GameDataName"] == gate["claim"], row
        give = readable(flow, readable(flow, question["cases"][1])["next"])
        assert give["values"] == {"ActorName": gate["item"]} and give["calls"] == HAND_OVER, row
        assert (UINT, murmur3(gate["claim"])) in held, row
        for path, h in placed:
            assert actor(game.placement(mod.get(path, game.read(path))), h)["Gyaml"] == (copy or row["actor"]), row
        if copy:
            assert f"Pack/Actor/{copy}.pack.zs" in mod, row
            assert settings[f"{copy}_GiveMilk"]["EntryPointName"] == f"GiveMilk_{lowest}", row


def module_texts(patch, game):
    """A plan swaps a string of a logic module, which the game reads uncompressed, for one no longer. The new string
    takes the old one's place and NUL bytes the rest, so the module keeps its size, and nothing else of it changes. Here
    the Door of Time opens once AllSage is at Ready, in place of once the Door of Time's quest is at Step06."""
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    from quests import Ainb  # quests.py reads the game through this file, so it is imported here
    swaps = [(DOOR_MODULE, DOOR_OF_TIME_QUEST, ALL_SAGE_QUEST), (DOOR_MODULE, "Step06", "Ready")]
    mod = patched(patch, game, plan([], module_texts=swaps))
    assert sorted(mod) == [DOOR_MODULE], sorted(mod)
    ours, theirs = mod[DOOR_MODULE], game.read(DOOR_MODULE)
    assert len(ours) == len(theirs)
    expected = Ainb(theirs).nodes
    door_quest = expected[8]["strings"]
    assert door_quest == {"ChallengeName": DOOR_OF_TIME_QUEST, "ChallengeStepName": "Step06"}, door_quest
    door_quest.update(ChallengeName=ALL_SAGE_QUEST, ChallengeStepName="Ready")
    assert Ainb(ours).nodes == expected


ARCHERY_READY = ("Component/AIScheduleParam/Minigame_HorsebackArchery_Ready_Npc_Gerudo_008"
                 ".game__component__AIScheduleParam.bgyml")


def pack_texts(patch, game):
    """A plan swaps a string of a member of a pack for one no longer, as it swaps one of a logic module: the new string
    takes the old one's place and NUL bytes the rest, so the member keeps its size, and every other member of the pack
    is the game's. Here the archery attendant's schedule at the archery's Ready step has no talk while Link holds no
    Gerudo Pass, in place of while the Spirit quest is not past Step01."""
    old, new = "SageOfSpirit_IsAfter_Step01_Exp", PASS_HELD
    mod = patched(patch, game, plan([]) | {"pack_texts": [
        {"pack": PARTICIPANT_SCHEDULES, "member": ARCHERY_READY, "from": old, "to": new}]})
    assert sorted(mod) == [PARTICIPANT_SCHEDULES], sorted(mod)
    theirs, ours = game.pack(game.read(PARTICIPANT_SCHEDULES)), game.pack(mod[PARTICIPANT_SCHEDULES])
    entry = byml(theirs[ARCHERY_READY])["ConditionalSchedule"][1]
    assert entry["ConditionFlag"] == old and entry["EventEntry"] == [], entry
    assert ours == theirs | {ARCHERY_READY: swapped_string(theirs[ARCHERY_READY], old, new)}


ZELDAS_MODULE = "Logic/Market_Adult_Prefab_c668.logic.module.ainb"
PRELUDE_MODULE = "Logic/Market_Adult_Prefab_edc2.logic.module.ainb"
# Zelda's area in the Temple of Time, which stands until AllSage is complete.
ZELDAS_AREA = {"file": "Banc/Market/Market_Adult_Static.bcett.byml.zs", "hash": "11085071794120779663",
               "flag": "AllSage_IsCompleted_Exp", "negated": True}


def module_copies(patch, game):
    """A plan's module copy takes the bytes of another of the game's logic modules, and the plan then swaps strings in
    the copy as in any module. Here Zelda's module in the Temple of Time becomes the Prelude lesson's, with her own area
    and request, reading another expression: read apart from the patcher, its nodes are the Prelude's with those
    strings, and it is the Prelude's size. The copy takes the game's bytes, so the plan's swap in the Prelude's own
    module reaches that module alone."""
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    from quests import Ainb  # quests.py reads the game through this file, so it is imported here
    swaps = [(ZELDAS_MODULE, "Market_Adult_Prefab_edc2.logic.module", "Market_Adult_Prefab_c668.logic.module"),
             (ZELDAS_MODULE, "Area_4729", "Area_a3ca"),
             (ZELDAS_MODULE, "EventRequestActor_8fbc", "EventRequestActor_1b60"),
             (ZELDAS_MODULE, "SageOfForest_IsCompleted_Exp", "SageOfFire_IsCompleted_Exp"),
             (PRELUDE_MODULE, "SageOfForest_IsCompleted_Exp", "SageOfWater_IsCompleted_Exp")]
    planned = plan([], module_texts=swaps) | {"module_copies": [{"file": ZELDAS_MODULE, "copy_of": PRELUDE_MODULE}]}
    mod = patched(patch, game, planned)
    assert sorted(mod) == [ZELDAS_MODULE, PRELUDE_MODULE], sorted(mod)
    theirs = game.read(PRELUDE_MODULE)
    assert len(mod[ZELDAS_MODULE]) == len(mod[PRELUDE_MODULE]) == len(theirs)
    expected = Ainb(theirs).nodes
    expected[3]["strings"]["GameDataNameBoolExp"] = "SageOfWater_IsCompleted_Exp"
    assert Ainb(mod[PRELUDE_MODULE]).nodes == expected
    expected = Ainb(theirs).nodes
    expected[0]["strings"]["InstanceName"] = "Area_a3ca"
    expected[1]["strings"]["InstanceName"] = "EventRequestActor_1b60"
    expected[3]["strings"]["GameDataNameBoolExp"] = "SageOfFire_IsCompleted_Exp"
    assert Ainb(mod[ZELDAS_MODULE]).nodes == expected
    names = mod[ZELDAS_MODULE].split(b"\0")
    assert b"Market_Adult_Prefab_c668.logic.module" in names and b"Market_Adult_Prefab_edc2.logic.module" not in names


OCARINA_FLOW = "Event/EventFlow/Dm_SY_Ocarina.bfevfl.zs"
# The Prelude's arrival in the Temple of Time asks whether Rauru's scene has played, with the game data actor's
# question on a true-or-false value.
PRELUDE_ARRIVAL = {"flow": OCARINA_FLOW, "event": "Event290", "expression": "SageOfShadow_IsCompleted_Exp"}


def asks_expression(theirs, ours, asked):
    """Whether the parsed flow ours is theirs with the asked event's question on a true-or-false value asking the
    expression with the game data actor's expression question, which the actor learns where it asks none, naming only
    the expression and keeping its cases."""
    names = [event[0] for event in theirs["events"]]
    at = names.index(asked["event"])
    actor = struct.unpack_from("<H", theirs["events"][at][1], 4)[0]
    queries = theirs["actors"][actor][6]
    assert theirs["actors"][actor][0] == "GameDataActor" and "EventQueryIsGameDataBoolExp" not in queries, queries
    assert ours["actors"][actor][6] == queries + ["EventQueryIsGameDataBoolExp"]
    assert [a for i, a in enumerate(ours["actors"]) if i != actor] == [a for i, a in enumerate(theirs["actors"])
                                                                         if i != actor]
    name, kind, (keys, values), cases = ours["events"][at]
    assert struct.unpack_from("<HH", kind, 4) == (actor, len(queries))
    assert [key for _, key in keys[1:]] == ["GameDataName"] and values == [[5, asked["expression"]]]
    assert (name, kind[:4], cases) == (theirs["events"][at][0], theirs["events"][at][1][:4], theirs["events"][at][3])
    others = [event for event in ours["events"] if event[0] != name]
    assert others == [event for event in theirs["events"] if event[0] != name]
    assert ours["entry points"] == theirs["entry points"]
    return True


def event_expressions(patch, game):
    """A question on a true-or-false value that the plan makes ask an expression asks it with the game data actor's
    expression question, which the actor learns where its flow has none, names only the expression, and keeps its
    cases. Here the Prelude's arrival in the Temple of Time asks an expression of the game's. Its flow is the game's
    otherwise, read apart from the patcher."""
    mod = patched(patch, game, plan([]) | {"event_expressions": [PRELUDE_ARRIVAL]})
    assert sorted(set(mod) - {SIZE_TABLE}) == [OCARINA_FLOW], sorted(mod)
    assert asks_expression(game.event_flow(game.read(OCARINA_FLOW)), game.event_flow(mod[OCARINA_FLOW]),
                           PRELUDE_ARRIVAL)


ERA_CHANGE_FLOW = "Event/EventFlow/ReplaceEquipmentForEraChange.bfevfl.zs"


def a_child_comes_back_with_the_sword_he_left_with(patch, game):
    """Going back to childhood, the child takes into his hand the weapon stored when he last grew up. When nothing is
    stored, the game's Event11 stores a Kokiri Sword first, which his pouch does not hold. In every mod Event11 stores
    nothing, so a child who pulled the Master Sword with no sword in hand comes back with none."""
    mod = every_mod(patch, game)
    assert ERA_CHANGE_FLOW in mod, sorted(mod)
    expected = game.event_flow(game.read(ERA_CHANGE_FLOW))
    stored = string_parameter(expected, "Event11", "Value")
    assert stored[1] == "Weapon_Sword_Kokiri", stored
    stored[1] = ""
    flow = game.event_flow(mod[ERA_CHANGE_FLOW])
    assert flow == expected, [ours[0] for ours, theirs in zip(flow["events"], expected["events"]) if ours != theirs]


SHOP_FLOW = "Event/EventFlow/DisplayShop.bfevfl.zs"
SHOP_FLOW_NEXTS = [("Event169", "Event491"), ("Event108", "Event497")]
POTION_SHOPKEEPERS = ["Npc_Hylia_020_Shop_Child", "Npc_Hylia_020_Shop_Adult"]
POTION_GOODS = "Component/ShopParam/Npc_Hylia_020_Shop.game__component__ShopParam.bgyml"


def shop_flow(patch, game):
    mod = every_mod(patch, game)
    assert SHOP_FLOW in mod, sorted(mod)
    expected = game.event_flow(game.read(SHOP_FLOW))
    for event, next_event in SHOP_FLOW_NEXTS:
        sent_on(expected, event, next_event)
    flow = game.event_flow(mod[SHOP_FLOW])
    assert flow == expected, [ours[0] for ours, theirs in zip(flow["events"], expected["events"]) if ours != theirs]
    return flow


def a_child_buys_a_tunic(patch, game):
    """In every mod the Goron and Zora shopkeepers sell a child either tunic. Once the shops' flow finds by name that the
    goods are a tunic, in Event25 or Event23, it asks in Event169 whether Link is a child, and on a child's answer those
    two shopkeepers refuse him. Every mod sends that question on to the flow's next check, Event491, on both answers, as
    the game does for an adult."""
    flow = shop_flow(patch, game)
    checked = [flow["events"][i][0] for i in sorted(reached(flow, "Outofstock_SelectCloth"))]
    assert checked == ["Event23", "Event25", "Event169", "Event491"], checked


def a_potion_shop_sells_a_first_blue_fire(patch, game):
    """In every mod both potion shops sell Blue Fire to a Link who has never had it. The game refuses him twice. Once
    Blue Fire is chosen, the shops' flow asks in Event108 whether Link has ever had it, and on a no the potion
    shopkeepers say it is sold out: every mod sends that question on to its yes, Event497. And each potion shopkeeper's
    goods list shows its Blue Fire, slot 4, sold out until he has had it: every mod writes that slot with the game's
    goods at their own price and no gate."""
    flow = shop_flow(patch, game)
    checked = [flow["events"][i][0] for i in sorted(reached(flow, "Outofstock_SelectBottle_BlueFire"))]
    assert checked == ["Event490", "Event497", "Event498", "Event108"], checked
    mod = every_mod(patch, game)
    for keeper in POTION_SHOPKEEPERS:
        path = f"Pack/Actor/{keeper}.pack.zs"
        theirs, ours = game.pack(game.read(path)), game.pack(mod[path])
        assert ours.keys() == theirs.keys(), path
        assert [name for name in theirs if ours[name] != theirs[name]] == [POTION_GOODS], path
        expected = byml(theirs[POTION_GOODS])
        blue_fire = expected["GoodsList"][4]
        assert blue_fire["Release"]["SoldOutGameData"] == "IsGet.Item_Bottle_BlueFire", blue_fire
        blue_fire.update(PriceOffset=(INT, 0), Release={"IsCheckReleaseGameData": (BOOL, 0), "ReleaseGameData": ""})
        expected["GoodsList"][4] = dict(sorted(blue_fire.items()))  # a BYML dict holds its keys sorted
        assert ordered(byml(ours[POTION_GOODS])) == ordered(expected), path


KOKIRI_SHOPKEEPER_FLOW = "Event/EventFlow/Npc_Kokiri_001_Shop_Child.bfevfl.zs"


def the_kokiri_shop_gives_no_shield(patch, game):
    """In every mod the Kokiri shopkeeper's talk gives no Deku Shield. Once the Deku Tree's quest is past Step02, until
    Gohma's warp or until Link meets Zelda, the game's talk calls present_DekuSheld, which hands a Link with no Deku
    Shield on his arm a Deku Shield and ends the talk without the shop. Every mod starts that entry at its return for a
    held shield, Event82, so the talk goes on to the shop, and the flow is the game's otherwise."""
    flow = game.event_flow(every_mod(patch, game).get(KOKIRI_SHOPKEEPER_FLOW) or game.read(KOKIRI_SHOPKEEPER_FLOW))
    gifts = [flow["events"][i][0] for i in sorted(reached(flow, "present_DekuSheld"))
             if flow["events"][i][1][0] in (4, 5) and [5, "Obj_Shield_Deku"] in flow["events"][i][2][1]]
    assert gifts == [], gifts
    expected = game.event_flow(game.read(KOKIRI_SHOPKEEPER_FLOW))
    names = [name for _, name in expected["entry points"][0][1:]]
    entry = expected["entry points"][1][names.index("present_DekuSheld")]
    entry[0] = entry[0][:4] + struct.pack("<H", [event[0] for event in expected["events"]].index("Event82"))
    assert flow == with_listed_calls(expected)


SCRUB_FLOW = "Event/EventFlow/Enemy_Scrub_Business_Common.bfevfl.zs"
KEPT_GOODS = ("Shop_DekuSeedBundle_01", "Shop_DekuSeedBundle_02", "Item_ScrubBusinessSeed", "Shop_ArrowBundle_01",
              "Shop_ArrowBundle_02")
ROW_HIDDEN = {"Index": -1, "GameDataName": "GameDate_Unopend", "Value": True}


def a_scrub_never_hides_seeds_or_arrows(patch, game):
    """In every mod a Business Scrub never hides a row of Deku Seeds, of the Business Scrub Seed or of arrows. A scrub's
    talk runs Unopened_Check for each row of its menu, and the menu leaves out a row whose Unopened flag is set. The
    check finds the row's goods by name, and for a Deku Seed bundle asks in Event180 whether Link has ever had the Fairy
    Slingshot; for the Business Scrub Seed it asks in Event193 whether he has ever had one, and on a no whether he has
    ever had bombs. A no to the last question sets the flag. For arrows with no Fairy Bow, Event597 and Event600 make
    the row a heart or a heart bundle and end the check without writing the flag, so the row keeps the one an earlier
    talk left. Every mod sends Event180 on to its yes, Event185, Event193 on to its yes, Event247, and both heart rows
    on to Event213, which clears the flag. So every way through the check writes the row's flag, none writes it true for
    those goods, and the flow is the game's otherwise."""
    flow = game.event_flow(every_mod(patch, game).get(SCRUB_FLOW) or game.read(SCRUB_FLOW))
    names = [event[0] for event in flow["events"]]
    asked = {i: readable(flow, i) for i in flow_reach(flow, roots=["Unopened_Check"])}
    unwritten = [names[i] for i, event in sorted(asked.items()) if event.get("next") == 0xFFFF
                 and event.get("values", {}).get("GameDataName") != "GameDate_Unopend"]
    assert unwritten == [], unwritten
    other_goods = {event["cases"][0] for event in asked.values() if event.get("verb") == "EventQueryIsGameDataString64"
                   and event["values"]["Value"] not in KEPT_GOODS}
    hidden = [names[i] for i in sorted(flow_reach(flow, other_goods, ["Unopened_Check"]))
              if readable(flow, i).get("values") == ROW_HIDDEN]
    assert hidden == [], hidden
    expected = game.event_flow(game.read(SCRUB_FLOW))
    for event, next_event in [("Event180", "Event185"), ("Event193", "Event247"), ("Event597", "Event213"),
                              ("Event600", "Event213")]:
        sent_on(expected, event, next_event)
    assert flow == expected, [ours[0] for ours, theirs in zip(flow["events"], expected["events"]) if ours != theirs]


TRIFORCE_MARK_FLOW = "Event/EventFlow/TriForcePoint.bfevfl.zs"
SUMMIT_OWL_FLOW = "Event/EventFlow/Npc_Kaepora_DeathMountainTrail.bfevfl.zs"


def fairies_and_summit_owl_without_dins_fire(patch, game):
    """In every mod a Link who holds no Din's Fire goes on where the game sends one who holds it: from the question of
    each Triforce mark but the summit's to its fairy's appearance, and from the summit owl's to his offer to fly a child
    down to Kakariko."""
    mod = every_mod(patch, game)
    for path, question, holder in ((TRIFORCE_MARK_FLOW, "Event8", "Event26"), (SUMMIT_OWL_FLOW, "Event4", "Event18")):
        expected = game.event_flow(game.read(path))
        assert string_parameter(expected, question, "GameDataName")[1] == "IsGet.Item_DinFire", question
        index = {event[0]: i for i, event in enumerate(expected["events"])}
        # A yes-or-no switch stores true as case 0.
        cases = {value: event for value, event, _ in struct.iter_unpack("<IHH", expected["events"][index[question]][3])}
        assert cases[0] == index[holder], cases
        assert path in mod, sorted(mod)
        assert game.event_flow(mod[path]) == sent_on(expected, question, holder), path


FIRE_QUEST = "Work/Challenge/Get_StoneOfFire.game__challenge__Challenge.gyml"
# Each module of Kakariko's gate, its step comparison's node, the strings the game gives it and those every mod gives.
KAKARIKO_GATE = [
    ("Logic/KakarikoVillage_Child_OpenGate_Prefab_1fcc.logic.module.ainb", 2,
     {"ChallengeName": FIRE_QUEST, "ChallengeStepName": "DeathMtTrailIn"},
     {"ChallengeName": "Work/Challenge/Defeat_Ganon.game__challenge__Challenge.gyml", "ChallengeStepName": "Complete"}),
    ("Logic/KakarikoVillage_Child_GateClose_Prefab_6b8b.logic.module.ainb", 2,
     {"ChallengeName": FIRE_QUEST, "ChallengeStepName": "KakarikoVillageLetter"},
     {"ChallengeName": FIRE_QUEST, "ChallengeStepName": "Complete"}),
]


def kakariko_gate(patch, game):
    """In every mod Kakariko's gate up Death Mountain opens only on the guard's flag, which he sets when he takes Zelda's
    Letter. The game makes the shutter that slides open on that flag while the Fire stone's quest is before
    DeathMtTrailIn, and one that stands open after KakarikoVillageLetter, a step a child passes without the letter. Every
    mod makes the first while Ganon's quest is before Complete, and the second after the Fire quest's Complete, which no
    step follows."""
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    from quests import Ainb  # quests.py reads the game through this file, so it is imported here
    mod = every_mod(patch, game)
    for path, node, theirs, ours in KAKARIKO_GATE:
        expected = Ainb(game.read(path)).nodes
        assert expected[node]["strings"] == theirs, (path, expected[node]["strings"])
        expected[node]["strings"].update(ours)
        assert path in mod, sorted(mod)
        assert Ainb(mod[path]).nodes == expected, path


POUCH_TABLE = "UI/Pouch/PouchTable/PouchTable.game__ui__PouchTable.bgyml"
TRADE_ITEM_SPOT = "Pa_ItemIcon_23"
FIRST_TRADE_ITEMS = ["Item_OddMushroom", "Item_EyeballFrog", "Item_EyeDrop", "Item_AlarmCucco", "Item_ZeldaLetter",
                     "Item_WeirdEgg"]


def a_child_sees_his_own_trade_item(patch, game):
    """In every mod a child who holds an adult's trade item still reaches his own in the Items tab's trade item spot,
    and a spoil still takes the timed delivery: the spot lists the Odd Mushroom, the Frog and the Eye Drops, then the
    Chicken, Zelda's Letter and the Weird Egg, then the other adult items in the game's order."""
    mod = every_mod(patch, game)
    assert POUCH_TABLE in mod, sorted(mod)
    expected = byml(game.read(POUCH_TABLE))
    spot, = (spot for spot in expected["ItemArray"] if spot["BtnName"] == TRADE_ITEM_SPOT)
    items = {item["ActorShort"]: item for item in spot["Actor"]}
    rest = [item for item in spot["Actor"] if item["ActorShort"] not in FIRST_TRADE_ITEMS]
    spot["Actor"] = [items[name] for name in FIRST_TRADE_ITEMS] + rest
    assert ordered(byml(mod[POUCH_TABLE])) == ordered(expected)


def without_mask(flow):
    """A parsed GossipStone flow in which the mask question goes on to the stone's talk on both answers, and the talk
    straight on to the stone's message. Its entry points list the calls they then reach."""
    events = flow["events"]
    index = {event[0]: i for i, event in enumerate(events)}
    mask_held, mask_worn, navi = index["Event112"], index["Event25"], index["Event39"]
    talk, mask_lines, message = index["Event6"], index["Event90"], index["Event18"]
    query, opening = events[mask_held], events[talk]
    assert query[3] == struct.pack("<IHxxIHxx", 0, mask_worn, 1, navi), query[3]
    query[3] = struct.pack("<IHxxIHxx", 0, talk, 1, talk)
    assert struct.unpack_from("<H", opening[1], 2)[0] == mask_lines, opening[1]
    opening[1] = opening[1][:2] + struct.pack("<H", message) + opening[1][4:]
    return with_listed_calls(flow)


def stone_texts(patch, game):
    """Stone texts written into the two English text packs and no other: read apart from the patcher, each is the
    game's pack with the two messages changed. Both grow past their size table entries, and the entries are raised.
    The stones' flow, read apart from the patcher, sends the mask question on to the stone's message, and keeps its
    size."""
    header, entries, names = raised_pouch_entry(patch, game, zstd.decompress(game.read(SIZE_TABLE)))
    packs = ENGLISH_PACKS
    planned = [(KOKIRI_STONE, TESTED_STONE_TEXT), (SHORT_RUMOR_STONE, LONG_STONE_TEXT)]
    mod = patched(patch, game, plan([], stone_texts=planned))
    assert sorted(mod) == sorted(packs + [STONE_FLOW, SIZE_TABLE]), sorted(mod)
    expected_flow = without_mask(game.event_flow(game.read(STONE_FLOW)))
    assert event_flow(zstd.decompress(mod[STONE_FLOW], zstd_dict=game.zs_dictionary)) == expected_flow
    sizes = {}
    for path in packs:
        assert_same_frame_header(mod[path], game.read(path))
        ours, theirs = game.text_pack(mod[path]), game.text_pack(game.read(path))
        assert list(ours) == list(theirs), path
        assert {name for name in ours if ours[name] != theirs[name]} == {STONE_MESSAGES}, path
        labels, texts = msbt(ours[STONE_MESSAGES])
        game_labels, expected = msbt(theirs[STONE_MESSAGES])
        expected |= {KOKIRI_STONE: TESTED_STONE_MESSAGE, SHORT_RUMOR_STONE: LONG_STONE_MESSAGE}
        assert (labels, list(texts.items())) == (game_labels, list(expected.items())), path
        sizes[size_key(path)] = len(zstd.decompress(mod[path], zstd_dict=game.zs_dictionary))
    assert all(load_size(size, TEXT_PACK_OVERHEAD) > dict(entries)[key] for key, size in sizes.items()), sizes
    expected = [(key, max(size, load_size(sizes[key], TEXT_PACK_OVERHEAD)) if key in sizes else size)
                for key, size in entries]
    assert read_size_table(zstd.decompress(mod[SIZE_TABLE])) == (header, expected, names)


def opening(text):
    """The control codes a message opens with, before its first character."""
    at = 0
    while text[at:at + 1] == b"\x0e":
        at += 7 + struct.unpack_from("<H", text, at + 5)[0]
    return text[:at]


# Longer than the sign's own text, so with Mido's it grows each English pack past its size table entry.
MIDO_TEXT = ("Hrmph! You'll never find the {color:0}Kokiri Sword{color:65535} I hid\n"
             "in {color:0}the Lost Woods{color:65535}!")
SIGN_TEXT = "{page}".join(f"Tip {n}: some young {{color:0}}Deku Scrubs{{color:65535}} love to see a mask,\n"
                          "and show their thanks with a prize." for n in range(1, 13))


def message_texts(patch, game):
    """Messages of any file written into the two English text packs and no other. Read apart from the patcher, each
    pack is the game's with the planned messages changed, each after the control codes the game's message opens
    with: Mido's face and voice, and none for a sign. A stone's text goes into the same packs in the same write. Both
    packs grow past their size table entries, and the entries are raised."""
    header, entries, names = raised_pouch_entry(patch, game, zstd.decompress(game.read(SIZE_TABLE)))
    planned = [(MIDO_MESSAGES, MIDO_TALK, MIDO_TEXT), (SIGN_MESSAGES, MASK_SHOP_SIGN, SIGN_TEXT)]
    mod = patched(patch, game, plan([], stone_texts=[(KOKIRI_STONE, TESTED_STONE_TEXT)], message_texts=planned))
    assert sorted(mod) == sorted(ENGLISH_PACKS + [STONE_FLOW, SIZE_TABLE]), sorted(mod)
    sizes = {}
    for path in ENGLISH_PACKS:
        assert_same_frame_header(mod[path], game.read(path))
        ours, theirs = game.text_pack(mod[path]), game.text_pack(game.read(path))
        assert list(ours) == list(theirs), path
        assert opening(msbt(theirs[MIDO_MESSAGES])[1][MIDO_TALK]).count(b"\x0e") == 2, path
        assert opening(msbt(theirs[SIGN_MESSAGES])[1][MASK_SHOP_SIGN]) == b"", path
        expected = {STONE_MESSAGES: {KOKIRI_STONE: TESTED_STONE_MESSAGE}}
        for file, label, text in planned:
            expected.setdefault(file, {})[label] = opening(msbt(theirs[file])[1][label]) + message_bytes(text, PAGE)
        assert {name for name in ours if ours[name] != theirs[name]} == set(expected), path
        for file, changed in expected.items():
            labels, texts = msbt(ours[file])
            game_labels, game_texts = msbt(theirs[file])
            assert (labels, list(texts.items())) == (game_labels, list((game_texts | changed).items())), (path, file)
        sizes[size_key(path)] = len(zstd.decompress(mod[path], zstd_dict=game.zs_dictionary))
    assert all(load_size(size, TEXT_PACK_OVERHEAD) > dict(entries)[key] for key, size in sizes.items()), sizes
    expected = [(key, max(size, load_size(sizes[key], TEXT_PACK_OVERHEAD)) if key in sizes else size)
                for key, size in entries]
    assert read_size_table(zstd.decompress(mod[SIZE_TABLE])) == (header, expected, names)


SCRUB_MESSAGES = "EventFlowMsg/Enemy_Event.msbt"
FIELD_SCRUB_OFFER = "Enemy_Scrub_Business_Heart_01"
COPIED_OFFER = "Enemy_Scrub_Business_Heart_01_Copy"
COPIED_TEXT = "Ohhh, the {color:0}Hookshot{color:65535}. Shimmery glimmery!"


def label_slots(labels):
    """Each label of an MSBT label section, and the slot of the hash table it is stored in."""
    slots = {}
    for slot in range(struct.unpack_from("<I", labels)[0]):
        count, at = struct.unpack_from("<II", labels, 4 + 8 * slot)
        for _ in range(count):
            size = labels[at]
            slots[labels[at + 1:at + 1 + size].decode()] = slot
            at += 5 + size
    return slots


def label_hash_slot(label, slots):
    """The slot the game looks a label up in."""
    value = 0
    for byte in label.encode():
        value = (value * 0x492 + byte) & 0xFFFFFFFF
    return value % slots


def message_copies(patch, game):
    """A message added under a new label as a copy of another, in every language's text pack, as the flow that shows it
    is one file for every language. Read apart from the patcher, each pack's file holds the game's messages as they
    were, then the copy. In the two English packs the copy is the control codes the copied message opens with, the
    scrub's voice and face, and the planned text; in every other language it is that pack's own copied message whole.
    Each label sits in the slot the game looks it up in, and each pack fits its size table entry."""
    copying = plan([])
    copying["message_texts"] = [
        {"file": SCRUB_MESSAGES, "label": COPIED_OFFER, "copy_of": FIELD_SCRUB_OFFER, "text": COPIED_TEXT}]
    mod = patched(patch, game, copying)
    languages = sorted(path for path in game.files if re.fullmatch(r"Mals/\w+\.Product\.110\.sarc\.zs", path))
    assert len(languages) == 16 and set(ENGLISH_PACKS) <= set(languages), languages
    assert sorted(mod) == sorted(languages + [SIZE_TABLE]), sorted(mod)
    sizes = dict(read_size_table(zstd.decompress(mod[SIZE_TABLE]))[1])
    for path in languages:
        ours, theirs = game.text_pack(mod[path]), game.text_pack(game.read(path))
        assert {name for name in ours if ours[name] != theirs[name]} == {SCRUB_MESSAGES}, path
        labels, texts = msbt(ours[SCRUB_MESSAGES])
        game_texts = msbt(theirs[SCRUB_MESSAGES])[1]
        copied = game_texts[FIELD_SCRUB_OFFER]
        if path in ENGLISH_PACKS:
            assert opening(copied).count(b"\x0e") == 1, path
            copied = opening(copied) + message_bytes(COPIED_TEXT)
        assert list(texts.items()) == list(game_texts.items()) + [(COPIED_OFFER, copied)], path
        slots = struct.unpack_from("<I", labels)[0]
        assert all(slot == label_hash_slot(label, slots) for label, slot in label_slots(labels).items()), path
        size = len(zstd.decompress(mod[path], zstd_dict=game.zs_dictionary))
        assert sizes[size_key(path)] >= load_size(size, TEXT_PACK_OVERHEAD), path


COPIED_SIGN = "HrlCity_001_Copy"
AFTER_TEXT = "Just so you know, I hid the {color:0}Kokiri Sword{color:65535} in {color:0}the Lost Woods{color:65535}!"


def boxes_after_messages(patch, game):
    """A planned message with "after" keeps the game's message whole and says its text in a box of its own after it, in
    both English text packs, and after the plan's own text for the message where the plan rewrites it too, whichever
    the plan lists first. A copy with "after" copies the game's own message, though the plan rewrites the copied
    message too, and says its text after it; in every other language the copy is the copied message whole."""
    planned = plan([])
    planned["message_texts"] = [
        {"file": SIGN_MESSAGES, "label": MASK_SHOP_SIGN, "text": SIGN_TEXT},
        {"file": SIGN_MESSAGES, "label": COPIED_SIGN, "copy_of": MASK_SHOP_SIGN, "after": True, "text": AFTER_TEXT},
        {"file": MIDO_MESSAGES, "label": "Talk_09", "after": True, "text": AFTER_TEXT},
        {"file": MIDO_MESSAGES, "label": MIDO_TALK, "after": True, "text": AFTER_TEXT},
        {"file": MIDO_MESSAGES, "label": MIDO_TALK, "text": MIDO_TEXT}]
    mod = patched(patch, game, planned)
    after = PAGE + message_bytes(AFTER_TEXT)
    for path in sorted(path for path in game.files if re.fullmatch(r"Mals/\w+\.Product\.110\.sarc\.zs", path)):
        ours, theirs = game.text_pack(mod[path]), game.text_pack(game.read(path))
        sign = msbt(theirs[SIGN_MESSAGES])[1][MASK_SHOP_SIGN]
        expected = {SIGN_MESSAGES: {COPIED_SIGN: sign}}
        if path in ENGLISH_PACKS:
            expected = {SIGN_MESSAGES: {MASK_SHOP_SIGN: opening(sign) + message_bytes(SIGN_TEXT, PAGE),
                                        COPIED_SIGN: sign + after},
                        MIDO_MESSAGES: {"Talk_09": msbt(theirs[MIDO_MESSAGES])[1]["Talk_09"] + after,
                                        MIDO_TALK: opening(msbt(theirs[MIDO_MESSAGES])[1][MIDO_TALK])
                                        + message_bytes(MIDO_TEXT, PAGE) + after}}
        assert {name for name in ours if ours[name] != theirs[name]} == set(expected), path
        for file, changed in expected.items():
            assert msbt(ours[file])[1] == msbt(theirs[file])[1] | changed, (path, file)


DIARY_MESSAGES = "EventFlowMsg/Diary_Hylia_Dampe_Adult.msbt"
DIARY_TEXT = "{page}".join(f"Day {n}: I dug a hole and found {{color:0}}a Piece of Heart{{color:65535}}."
                           for n in range(1, 4))


def box_opening(text):
    openings = [opening(box) for box in text.split(PAGE)]
    shortest = min(openings, key=len)
    return shortest if len(openings) > 1 and all(each.startswith(shortest) for each in openings) else b""


def boxes_open_as_the_game_s_do(patch, game):
    """Where every box of the game's message opens with the same control codes, as each page of Dampé's diary opens
    each box with {1:2:}, every box of the planned text opens with them too, and so does a box added after it."""
    planned = plan([])
    planned["message_texts"] = [{"file": DIARY_MESSAGES, "label": "Talk_03", "text": DIARY_TEXT},
                                {"file": DIARY_MESSAGES, "label": "Talk_03", "after": True, "text": AFTER_TEXT}]
    mod = patched(patch, game, planned)
    for path in ENGLISH_PACKS:
        ours, theirs = game.text_pack(mod[path]), game.text_pack(game.read(path))
        page = msbt(theirs[DIARY_MESSAGES])[1]["Talk_03"]
        codes = box_opening(page)
        assert codes == opening(page) and page.count(PAGE) == page.count(PAGE + codes) == 4, path
        expected = codes + message_bytes(DIARY_TEXT, PAGE + codes) + PAGE + codes + message_bytes(AFTER_TEXT)
        assert msbt(ours[DIARY_MESSAGES])[1] == msbt(theirs[DIARY_MESSAGES])[1] | {"Talk_03": expected}, path


def message_bytes(text, page=RUMOR_PAGE):
    data = b""
    for part in re.split(r"(\{color:\d+\}|\{size:\d+\}|\{page\})", text):
        if part == "{page}":
            data += page
        elif part.startswith("{color:"):
            data += color(int(part.removeprefix("{color:").removesuffix("}")))
        elif part.startswith("{size:"):
            data += control_code(0, 2, struct.pack("<H", int(part.removeprefix("{size:").removesuffix("}"))))
        else:
            data += part.encode()
    return data


def seed_plan(patch, game, plan_file):
    """A seed's plan, applied: each written file is every mod's with every planned chest giving its item, also as its
    substitute where it has one, and as an added value where it names none, every planned stone and message saying
    its text in both English text packs, every planned event going on to its next and entry point starting at its
    event, each planned question asking its expression, the opening skipped where the plan skips it, the Kokiri Sword's
    scene left out where its chest holds another item, each planned schedule entry on its flag with its talk, each
    listed schedule without its castle entry, and each logic module the plan copies or swaps a string of with its
    copy's bytes and its strings swapped. Each fits the size table entry the game reads."""
    seed = json.loads(pathlib.Path(plan_file).read_text())
    expected, kinds = {}, set()
    for chest in seed["chests"]:
        for path in chest["files"]:
            if path not in expected:
                expected[path] = carried(patch, game, path)
            dynamic = actor(expected[path], int(chest["hash"]))["Dynamic"]
            kinds.add(("Drop__DropActor" in dynamic, "Drop__DropActor_Substitute" in dynamic))
            if "Drop__DropActor_Substitute" in dynamic:
                dynamic["Drop__DropActor_Substitute"] = chest["drop_actor"]
            dynamic["Drop__DropActor"] = chest["drop_actor"]
            # The game's dicts are in key order, and an added value takes its place in it.
            entries = sorted(dynamic.items())
            dynamic.clear()
            dynamic.update(entries)
    assert kinds == set(itertools.product((True, False), repeat=2)), kinds
    for planned in seed["presences"]:
        if planned["file"] not in expected:
            expected[planned["file"]] = carried(patch, game, planned["file"])
        with_presence(expected[planned["file"]], planned)
    changed = sorted(path for path, placement in expected.items()
                     if ordered(placement) != ordered(carried(patch, game, path)))
    schedules = {}
    for planned in seed["schedule_entries"]:
        with_schedule_entry(game, schedules.setdefault(planned["file"], byml(game.read(planned["file"]))), planned)
    for removed in seed["castle_entries_removed"]:
        schedules.setdefault(removed["file"], byml(game.read(removed["file"])))["ConditionalSchedule"].pop()
    edited = {edit["flow"] for key in ("event_texts", "event_numbers", "event_nexts", "event_entries",
                                       "event_expressions") for edit in seed.get(key, [])}
    asked = {entry["flow"]: entry for entry in seed.get("event_expressions", [])}
    every = every_mod(patch, game)
    flows = {path: game.event_flow(every.get(path) or game.read(path)) for path in edited}
    if seed["opening_skipped"]:
        flows[OPENING_FLOW] = skipped_opening(game.event_flow(game.read(OPENING_FLOW)))
    if any(int(chest["hash"]) == KOKIRI_SWORD_CHEST and chest["drop_actor"] != "Item_Sword_Kokiri"
           for chest in seed["chests"]):
        flows[SWORD_FLOW] = without_sword_scene(game.event_flow(game.read(SWORD_FLOW)))
    for text in seed["event_texts"]:
        string_parameter(flows[text["flow"]], text["event"], text["param"])[1] = text["text"]
    for number in seed["event_numbers"]:
        parameter(flows[number["flow"]], number["event"], number["param"], 2)[1] = number["value"].to_bytes(
            4, "little", signed=True)
    for sent in seed["event_nexts"]:
        sent_on(flows[sent["flow"]], sent["event"], sent["next"])
    for entry in seed["event_entries"]:
        entered_at(flows[entry["flow"]], entry["entry"], entry["event"])
    modules = {copy["file"]: game.read(copy["copy_of"]) for copy in seed.get("module_copies", [])}
    for swap in seed["module_texts"]:
        module = modules.get(swap["file"]) or every.get(swap["file"]) or game.read(swap["file"])
        modules[swap["file"]] = swapped_string(module, swap["from"], swap["to"])
    assert seed["stone_texts"]
    planned_files = {STONE_MESSAGES} | {entry["file"] for entry in seed["message_texts"]}
    mod = patched(patch, game, seed)
    # A copy goes into every language's pack.
    packs = (sorted(path for path in game.files if re.fullmatch(r"Mals/\w+\.Product\.110\.sarc\.zs", path))
             if any("copy_of" in entry for entry in seed["message_texts"]) else ENGLISH_PACKS)
    written = sorted(changed + list(flows) + packs + [STONE_FLOW] + list(schedules) + list(modules)
                     + [KAKARIKO_ARRIVAL_MOVIE] * seed["cutscenes_skipped"])
    assert sorted(set(mod) - {SIZE_TABLE, GAME_DATA_LIST}) == written, sorted(mod)
    for path in changed:
        assert ordered(game.placement(mod[path])) == ordered(expected[path]), path
    for path, schedule in schedules.items():
        assert byml(mod[path]) == schedule, path
    for path, flow in flows.items():
        ours = game.event_flow(mod[path])
        assert asks_expression(flow, ours, asked[path]) if path in asked else ours == flow, path
    for path, module in modules.items():
        assert mod[path] == module, path
    needed = {key: load_size(size) for key, size in placement_sizes(game, mod, changed).items()}
    needed |= {size_key(path): len(mod[path]) for path in schedules}
    stones = {entry["label"]: RUMOR_OPENING + message_bytes(entry["text"]) for entry in seed["stone_texts"]}
    for path in ENGLISH_PACKS:
        ours, theirs = game.text_pack(mod[path]), game.text_pack(game.read(path))
        assert {name for name in ours if ours[name] != theirs[name]} == planned_files, path
        assert msbt(ours[STONE_MESSAGES])[1] == msbt(theirs[STONE_MESSAGES])[1] | stones, path
        # Copies of the game's messages first, then the plan's own texts, then the boxes after them.
        said = {}
        for entry in sorted(seed["message_texts"], key=lambda entry: ("copy_of" not in entry, "after" in entry)):
            game_texts = msbt(theirs[entry["file"]])[1]
            own = game_texts[entry["copy_of"]] if "copy_of" in entry else said.get(
                (entry["file"], entry["label"]), game_texts.get(entry["label"]))
            codes = box_opening(own)
            said[(entry["file"], entry["label"])] = (own + PAGE + codes if entry.get("after") else opening(own)) \
                + message_bytes(entry["text"], PAGE + codes)
        for (file, label), text in said.items():
            assert msbt(ours[file])[1][label] == text, (path, file, label)
        size = len(zstd.decompress(mod[path], zstd_dict=game.zs_dictionary))
        needed[size_key(path)] = load_size(size, TEXT_PACK_OVERHEAD)
    entries = dict(read_size_table(zstd.decompress(mod[SIZE_TABLE]))[1])
    assert all(size <= entries[key] for key, size in needed.items()), needed


def entry_points_list_the_calls_they_reach(patch, game, plan_file):
    """In a seed's mod, each entry point of each flow the patcher wrote lists the calls its events reach, in the order
    the game's files list them."""
    mod = mod_files(patch, game, json.loads(pathlib.Path(plan_file).read_text()))
    wrong = []
    for path in sorted(path for path in mod if path.startswith("Event/EventFlow/")):
        flow = game.event_flow(mod[path])

        def named(calls):
            return [f"{flow['events'][i][0]} {flow['events'][i][-2]}:{flow['events'][i][-1]}" for i in calls]

        names, entries = flow["entry points"]
        for (_, name), entry in zip(names[1:], entries):
            listed = list(struct.unpack(f"<{len(entry[1]) // 2}H", entry[1]))
            reached = calls_reached(flow, struct.unpack_from("<H", entry[0], 4)[0])
            if listed != reached:
                wrong.append(f"{flow['flowchart']} {name} lists {named(listed)} and reaches {named(reached)}")
    assert not wrong, "\n".join(wrong)


def swapped_string(module, old, new):
    """A logic module with a string of its pool, named once, swapped for one no longer, and NUL bytes in the rest of
    its place."""
    whole = b"\0" + old.encode() + b"\0"
    assert module.count(whole) == 1, old
    return module.replace(whole, b"\0" + new.encode().ljust(len(old), b"\0") + b"\0")


def other_version(patch, game):
    """The game file with the base game's program where the update's is: a program of another build, as a game file of
    another version holds."""
    with open(game.nup, "rb") as f:
        head = f.read(game.toc_end)
        f.seek(game.program_offsets[BASE_PACKAGE])
        base_program = f.read(NSO_HEADER_SIZE)
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        other = tmp / "other.nup"
        with open(other, "wb") as f:
            f.write(head)
            f.seek(game.program_offsets[UPDATE_PACKAGE])
            f.write(base_program)
        plan_path = tmp / "plan.json"
        plan_path.write_text(json.dumps(plan([])))
        result = subprocess.run([patch, other, plan_path, tmp / "mod"], capture_output=True, text=True)
        assert result.returncode == 1, result.stderr
        assert result.stderr == OTHER_VERSION + "\n", result.stderr
        assert not (tmp / "mod").exists()


def bad_input(patch, game):
    # Each plan starts with a valid change, so a program that wrote as it went would leave a file behind.
    good = plan([(SLINGSHOT_CHEST, [DEKU_STATIC], "Item_Hookshot")])
    valid = good["chests"][0]
    missing = "Banc/Nowhere/Nowhere_Static.bcett.byml.zs"
    cases = {
        "not this shape": (
            {"hash": KOKIRI_SWORD_CHEST, "files": [FOREST_DYNAMIC], "drop_actor": "Item_Hookshot"},
            ["plan.json", "chests[1]"]),
        "no files": (
            {"hash": str(KOKIRI_SWORD_CHEST), "files": [], "drop_actor": "Item_Hookshot"},
            ["plan.json", "chests[1]"]),
        "no item": (
            {"hash": str(KOKIRI_SWORD_CHEST), "files": [FOREST_DYNAMIC], "drop_actor": ""},
            ["plan.json", "chests[1]"]),
        "file not in the game": (
            {"hash": str(KOKIRI_SWORD_CHEST), "files": [missing], "drop_actor": "Item_Hookshot"},
            [str(KOKIRI_SWORD_CHEST), missing]),
        "hash not in the file": (
            {"hash": str(KOKIRI_SWORD_CHEST), "files": [FOREST_DYNAMIC], "drop_actor": "Item_Hookshot"},
            [str(KOKIRI_SWORD_CHEST), FOREST_DYNAMIC]),
    }
    plans = {name: (good | {"chests": [valid, chest]}, named) for name, (chest, named) in cases.items()}
    plans["no event_texts"] = (
        {"seed": "1", "chests": [valid], "event_numbers": [], "start_values": {}, "stone_texts": []},
        ["plan.json", "event_texts"])
    plans["no event_numbers"] = (
        {"seed": "1", "chests": [valid], "event_texts": [], "start_values": {}, "stone_texts": []},
        ["plan.json", "event_numbers"])
    plans["no start_values"] = (
        {"seed": "1", "chests": [valid], "event_texts": [], "event_numbers": [], "stone_texts": []},
        ["plan.json", "start_values"])
    plans["no stone_texts"] = (
        {"seed": "1", "chests": [valid], "event_texts": [], "event_numbers": [], "start_values": {}},
        ["plan.json", "stone_texts"])
    plans["no castle_entries_removed"] = (
        {key: value for key, value in good.items() if key != "castle_entries_removed"},
        ["plan.json", "castle_entries_removed"])
    plans["castle entry not last"] = (
        good | {"castle_entries_removed": [{"file": DARUNIA_JR_SCHEDULE}]},
        [DARUNIA_JR_SCHEDULE, "Goto_HyruleCastle_IsCompleted_Exp"])
    plans["no presences"] = ({key: value for key, value in good.items() if key != "presences"}, ["plan.json", "presences"])
    plans["no schedule_entries"] = (
        {key: value for key, value in good.items() if key != "schedule_entries"}, ["plan.json", "schedule_entries"])
    no_flag = "SageOfFire_Step02_DoorShut"
    # Zelda's schedule as the escape from the crumbling castle resets, whose default entry has events and no actions.
    actionless = ("Component/AIScheduleParam/EscapeFromCrumblingGanonCastle_Reset_Npc_Hylia_Zelda_Adult"
                  ".game__component__AIScheduleParam.bgyml")
    no_talk = "Npc_Goron_DaruniaJr_Adult_Nowhere"
    schedule_entries = {
        "schedule entry on a flag no entry holds on": (
            dict(DARUNIA_JR_GIFT, replaces=DARUNIA_JR_GIFT["flag"]),
            [DARUNIA_JR_GIFT["flag"], DARUNIA_JR_SCHEDULE, "no such entry"]),
        "schedule entry on a flag not in the list": (dict(DARUNIA_JR_GIFT, flag=no_flag), [no_flag, "game data list"]),
        "schedule entry with a talk no row names": (
            dict(DARUNIA_JR_GIFT, talk=no_talk), [no_talk, "RSDB/EventSetting"]),
        "schedule entry copying a schedule the pack lacks": (
            dict(DARUNIA_JR_ROLLING, copy_of=MIDO_SCHEDULE), [MIDO_SCHEDULE, PARTICIPANT_SCHEDULES]),
        "schedule entry copying a default entry with no actions": (
            dict(DARUNIA_JR_ROLLING, copy_of=actionless), [actionless, "ActionSchedule"]),
    }
    for name, (entry, named) in schedule_entries.items():
        plans[name] = (good | {"schedule_entries": [entry]}, named)
    for copy, named in (("Map_KokiriForest", ["DungeonInfo.KokiriForest.IsGetMap", "game data list"]),
                        ("Item_Dungeon_SmallKey_ForestTemple", ["plan.json", "dungeon_item_copies[0]"])):
        plans[f"copy {copy}"] = (good | {"dungeon_item_copies": [copy]}, named)
    # The shared count takes the room a small key copy's part takes.
    plans["shared count beside a small key copy"] = (
        good | {"small_keys_fit_any_lock": True, "dungeon_item_copies": ["SmallKey_ForestTemple"]},
        ["plan.json", "small_keys_fit_any_lock", "SmallKey_ForestTemple"])
    valid_presence = plan([], presences=colossus_gates()[:1])["presences"][0]
    stone_area = {"file": COLOSSUS_ADULT_STATIC, "hash": str(COLOSSUS_STONE_AREA), "flag": PAST_SPIRIT_STEP02}
    unknown_flag = "SageOfSpirit_IsAfter_Step99_Exp"
    presences = {
        "presence not this shape": (
            {key: valid_presence[key] for key in ("file", "hash")}, ["plan.json", "presences[1]"]),
        "presence without a flag": (dict(valid_presence, flag=""), ["plan.json", "presences[1]", "flag"]),
        "presence listed twice": (
            dict(valid_presence), ["plan.json", "presences[1]", valid_presence["hash"], COLOSSUS_ADULT_STATIC, "twice"]),
        "presence on no actor": (
            dict(valid_presence, hash=str(KOKIRI_SWORD_CHEST)),
            [str(KOKIRI_SWORD_CHEST), COLOSSUS_ADULT_STATIC, "no actor"]),
        "presence on an actor that has one": (
            stone_area, [str(COLOSSUS_STONE_AREA), COLOSSUS_ADULT_STATIC, "already has a presence"]),
        "presence replacing a flag the actor's presence is not on": (
            dict(KING_ZORA_ICE, replaces=PAST_SPIRIT_STEP02),
            [KING_ZORA_ICE["hash"], KING_ZORA_ICE["file"], "no presence on", PAST_SPIRIT_STEP02]),
        "presence negated in place of another": (
            dict(KING_ZORA_ICE, negated=True), ["plan.json", "presences[1]", "keeps its negation"]),
        "presence on a flag not in the list": (
            dict(valid_presence, file=COLOSSUS_CHILD_STATIC, hash=str(COLOSSUS_GATES[2][1]), flag=unknown_flag),
            [unknown_flag, "game data list"]),
    }
    for name, (entry, named) in presences.items():
        plans[name] = (good | {"presences": [valid_presence, entry]}, named)
    valid_stone = {"label": KOKIRI_STONE, "text": "They say."}
    other = SHORT_RUMOR_STONE
    stones = {
        "stone text not this shape": ({"label": other}, ["plan.json", "stone_texts[1]"]),
        "stone text without a label": ({"label": "", "text": "They say."}, ["plan.json", "stone_texts[1]"]),
        "stone text without a text": ({"label": other, "text": ""}, ["plan.json", "stone_texts[1]"]),
        "stone text listed twice": (dict(valid_stone, text="Again."), ["stone_texts[1]", KOKIRI_STONE, "twice"]),
        "unknown tag": ({"label": other, "text": "{colour:0}Saria"}, ["stone_texts[1]", "{colour:0}"]),
        "tag not closed": ({"label": other, "text": "{color:0 Saria"}, ["stone_texts[1]", "{color:0 Saria"]),
        "color out of range": ({"label": other, "text": "{color:65536}"}, ["stone_texts[1]", "{color:65536}"]),
        "code byte outside a tag": ({"label": other, "text": "Sa\u000eria"}, ["stone_texts[1]", "code"]),
        "stone not in the table": (
            {"label": NO_STONE, "text": "They say."},
            ["plan.json", "stone_texts[1]", NO_STONE, "remake/stones.tsv"]),
    }
    for name, (entry, named) in stones.items():
        plans[name] = (good | {"stone_texts": [valid_stone, entry]}, named)
    plans["no message_texts"] = (
        {key: value for key, value in good.items() if key != "message_texts"}, ["plan.json", "message_texts"])
    valid_message = {"file": MIDO_MESSAGES, "label": MIDO_TALK, "text": "Hrmph!"}
    nowhere_messages = "EventFlowMsg/Nowhere.msbt"
    messages = {
        "message text not this shape": (
            {"file": SIGN_MESSAGES, "label": MASK_SHOP_SIGN}, ["plan.json", "message_texts[1]"]),
        "message text without a file": (
            {"file": "", "label": MASK_SHOP_SIGN, "text": "Masks."}, ["plan.json", "message_texts[1]"]),
        "message text without a label": (
            {"file": SIGN_MESSAGES, "label": "", "text": "Masks."}, ["plan.json", "message_texts[1]"]),
        "message text without a text": (
            {"file": SIGN_MESSAGES, "label": MASK_SHOP_SIGN, "text": ""}, ["plan.json", "message_texts[1]"]),
        "message text listed twice": (
            dict(valid_message, text="Again."), ["message_texts[1]", MIDO_MESSAGES, MIDO_TALK, "twice"]),
        "message text with an unknown tag": (
            {"file": SIGN_MESSAGES, "label": MASK_SHOP_SIGN, "text": "{colour:0}Masks"},
            ["message_texts[1]", "{colour:0}"]),
        "message file not in the pack": (
            {"file": nowhere_messages, "label": MASK_SHOP_SIGN, "text": "Masks."}, [nowhere_messages]),
        "label not in the message file": (
            {"file": SIGN_MESSAGES, "label": "Nowhere_001", "text": "Masks."}, [SIGN_MESSAGES, "Nowhere_001"]),
        "copy of a label not in the message file": (
            {"file": SIGN_MESSAGES, "label": "Kaepora_001", "copy_of": "Nowhere_001", "text": "Masks."},
            [SIGN_MESSAGES, "Nowhere_001"]),
        "copy under a label the message file has": (
            {"file": SIGN_MESSAGES, "label": MASK_SHOP_SIGN, "copy_of": MASK_SHOP_SIGN, "text": "Masks."},
            [SIGN_MESSAGES, MASK_SHOP_SIGN, "already"]),
        "copy of no label": (
            {"file": SIGN_MESSAGES, "label": "Kaepora_001", "copy_of": "", "text": "Masks."},
            ["plan.json", "message_texts[1]"]),
    }
    for name, (entry, named) in messages.items():
        plans[name] = (good | {"message_texts": [valid_message, entry]}, named)
    plans["no shops"] = (
        {"seed": "1", "chests": [valid], "event_texts": [], "event_numbers": [], "start_values": {}, "stone_texts": [],
         "message_texts": []},
        ["plan.json", "shops"])
    valid_shop = shop_slot(GORON_TUNIC_SLOT, "TBox_Shield_Hylian", 35)
    elsewhere = {"file": GORON_ADULT_STATIC, "hash": str(KOKIRI_STICKS_SLOT[2][0][1])}
    shops = {
        "shop slot not this shape": (dict(valid_shop, price=-1), ["plan.json", "shops[1]"]),
        "item with no row": (dict(valid_shop, item="Item_Nowhere"), ["Item_Nowhere", "remake/shop_goods.tsv"]),
        "shelf not in the file": (dict(valid_shop, shelves=[elsewhere]), [elsewhere["hash"], GORON_ADULT_STATIC]),
    }
    for name, (entry, named) in shops.items():
        plans[name] = (good | {"shops": [valid_shop, entry]}, named)
    plans["no start_items"] = (
        {key: value for key, value in good.items() if key != "start_items"}, ["plan.json", "start_items"])
    plans["no claims"] = ({key: value for key, value in good.items() if key != "claims"}, ["plan.json", "claims"])
    plans["claim listed twice"] = (good | {"claims": ["Kaepora_Once_1", "Kaepora_Once_1"]},
                                   ["plan.json", "claims", "Kaepora_Once_1", "twice"])
    plans["claim of a value the list has"] = (good | {"claims": ["IsGet.Item_Hammer"]},
                                              ["IsGet.Item_Hammer", "hash of a value in Bool"])
    # A find of each of these writes more than a start does: a map its dungeon's and the Great Fairy's halved damage its
    # own. No seed places them where a start gives them. A bombchu goes into a bomb bag, which the start does not hold.
    for item, reason in (("Item_Dungeon_Map", "NotPushToPouch"),
                         ("Item_FairyBless_DefenseDouble", "FairyBlessDefenseDouble"), ("Item_Bombchu", "bag")):
        plans[f"start item {item}"] = (good | {"start_items": ["Item_Hammer", item]}, ["start item", item, reason])
    plans["start item with no row"] = (good | {"start_items": ["Item_Nowhere"]}, ["start item", "Item_Nowhere"])
    plans["no start_hearts"] = ({key: value for key, value in good.items() if key != "start_hearts"},
                                ["plan.json", "start_hearts"])
    plans["start hearts past 20"] = (good | {"start_hearts": 21}, ["start_hearts", "21"])
    # A start value may be named by its hash, so a value named twice is refused whichever way each is named.
    plans["start value named by its hash and its name"] = (
        good | {"start_values": {"0xa77921d7": 5, "PlayerStatus.CurrentRupee": 7}},
        ["0xa77921d7", "PlayerStatus.CurrentRupee", "one saved value"])
    plans["start value a start item names by its hash"] = (
        good | {"start_items": ["Item_Token_Gold"], "start_values": {"0x04735978": 2}},
        ["start item", "0x04735978", "PouchData.Item_Token_Gold.StockNum"])
    plans["start value a start item names by an upper-case hash"] = (
        good | {"start_items": ["Obj_Heart_Piece"], "start_values": {"0x0E34C167": 3}},
        ["start item", "0x0E34C167", "0x0e34c167"])
    plans["start item a start value names"] = (
        good | {"start_items": ["Item_Hammer"], "start_values": {"IsGet.Item_Hammer": True}},
        ["start item", "Item_Hammer", "IsGet.Item_Hammer"])
    plans["no skulltulas"] = (
        {key: value for key, value in good.items() if key != "skulltulas"}, ["plan.json", "skulltulas"])
    valid_skulltula = {"hash": str(SIDE_ROOM_SKULLTULA[0]), "files": SIDE_ROOM_SKULLTULA[1], "item": "Item_Boomerang"}
    skulltula_cases = {
        "skulltula not this shape": (
            dict(valid_skulltula, hash=SIDE_ROOM_SKULLTULA[0]), ["plan.json", "skulltulas[1]"]),
        "skulltula with no files": (dict(valid_skulltula, files=[]), ["plan.json", "skulltulas[1]"]),
        "skulltula with no item": (dict(valid_skulltula, item=""), ["plan.json", "skulltulas[1]"]),
        "not a skulltula": (
            {"hash": str(SLINGSHOT_CHEST), "files": [DEKU_STATIC], "item": "Item_Boomerang"},
            [str(SLINGSHOT_CHEST), DEKU_STATIC, "not a Gold Skulltula"]),
        "item with no actor for a skulltula": (
            dict(valid_skulltula, item="Item_Nowhere"), ["Item_Nowhere", "no such file"]),
    }
    for name, (entry, named) in skulltula_cases.items():
        plans[name] = (good | {"skulltulas": [valid_skulltula, entry]}, named)
    valid_gift = {"flow": SHOP_CHILD_FLOW, "event": "Event171", "param": "ActorName", "text": "Item_Boomerang"}
    nowhere = "Event/EventFlow/Nowhere.bfevfl.zs"
    timeline = "Event/EventFlow/Dm_Awake_Fire.bfevfl.zs"
    # Dm_LonLon_0030's Event40 gives 20 rupees, a number.
    rupees = {"flow": "Event/EventFlow/Dm_LonLon_0030.bfevfl.zs", "event": "Event40", "param": "Value"}
    fire_quest = FIRE_QUEST_FLOW
    expression_query = dict(zip(("flow", "event", "param"), DANCE_QUESTION))
    value_query = {"flow": WINDMILL_MAN_FLOW, "event": "Event17", "param": "GameDataName"}
    darunia_dance = DARUNIA_DANCE
    texts = {
        "event text not this shape": (
            {key: valid_gift[key] for key in ("flow", "event", "param")}, ["plan.json", "event_texts[1]"]),
        "event text empty": (
            dict(zip(("flow", "event", "param"), DINS_FIRE_GIFT), text=""), ["plan.json", "event_texts[1]", "text"]),
        "event text listed twice": (
            dict(valid_gift, text="Item_Bottle"),
            ["plan.json", "event_texts[1]", "Event171 ActorName", SHOP_CHILD_FLOW, "twice"]),
        "flow not in the game": (dict(valid_gift, flow=nowhere), ["Event171 ActorName", nowhere, "no such file"]),
        "flow a timeline": (dict(valid_gift, flow=timeline), ["Event171 ActorName", timeline, "timeline"]),
        "event not in the flow": (
            dict(valid_gift, event="Event9999"), ["Event9999 ActorName", SHOP_CHILD_FLOW, "no event"]),
        "parameter not in the event": (
            dict(valid_gift, param="Actor"), ["Event171 Actor", SHOP_CHILD_FLOW, "no parameter"]),
        "parameter not a string": (
            dict(rupees, text="Item_Boomerang"), ["Event40 Value", rupees["flow"], "not a string"]),
        "expression query given a Bool": (
            dict(expression_query, text=darunia_dance),
            ["Event39 GameDataName", fire_quest, darunia_dance, "asks for a true-or-false expression"]),
        "value query given an expression": (
            dict(value_query, text=PAST_SPIRIT_STEP02),
            ["Event17 GameDataName", WINDMILL_MAN_FLOW, PAST_SPIRIT_STEP02, "asks for a true-or-false value"]),
    }
    for name, (entry, named) in texts.items():
        plans[name] = (good | {"event_texts": [valid_gift, entry]}, named)
    ours = "Kaepora_Test_Dance_Exp"
    reads_dance = {"name": ours, "all_of": [DARUNIA_DANCE]}
    plans["value query given an expression of the plan's own"] = (
        good | {"expressions": [reads_dance], "event_texts": [valid_gift, dict(value_query, text=ours)]},
        ["Event17 GameDataName", WINDMILL_MAN_FLOW, ours, "asks for a true-or-false value"])
    plans["expression names a number"] = (
        good | {"expressions": [dict(reads_dance, all_of=[DARUNIA_DANCE, PAST_SPIRIT_STEP02, TRIALS_LEFT])]},
        [ours, TRIALS_LEFT, "no true-or-false value or expression"])
    plans["expression names nothing"] = (
        good | {"expressions": [dict(reads_dance, all_of=[])]}, ["plan.json", "expressions[0]", ours, "nothing"])
    plans["expression named as a value of the list"] = (
        good | {"expressions": [dict(reads_dance, name=PAST_SPIRIT_STEP02)]},
        [PAST_SPIRIT_STEP02, "has the hash of a value in BoolExp"])
    plans["expression redefines none of the game's"] = (
        good | {"expressions": [dict(reads_dance, redefines=True)]}, [ours, "no expression of the game"])
    plans["expression listed twice"] = (
        good | {"expressions": [reads_dance, reads_dance]}, ["plan.json", "expressions", ours, "twice"])
    plans["no expressions"] = (
        {key: value for key, value in good.items() if key != "expressions"}, ["plan.json", "expressions"])
    forced = {"quest": "SageOfLight", "step": "Ready", "flag": PASS_HELD}
    for name, (entry, named) in {
        "forced step not this shape": ({"quest": "SageOfLight", "step": "Ready"}, ["plan.json", "forced_steps[0]"]),
        "forced step of a quest the table lacks": (
            dict(forced, quest="SageOfDarkness"), [QUEST_TABLE, "Ready of SageOfDarkness", "no such quest"]),
        "forced step the quest lacks": (
            dict(forced, step="Step01"), [QUEST_TABLE, "Step01 of SageOfLight", "no such step"]),
        "forced step that already follows a value": (
            dict(forced, quest="SageOfForest", step="Step03"),
            [QUEST_TABLE, "Step03 of SageOfForest", "IsGet.Item_Hookshot"]),
        "forced step on a flag not in the list": (
            dict(forced, flag="IsGet.Item_Nowhere"), [QUEST_TABLE, "IsGet.Item_Nowhere", "game data list"]),
    }.items():
        plans[name] = (good | {"forced_steps": [entry]}, named)
    valid_melody = dict(zip(("flow", "event", "param"), IMPA_EXAMPLE), value=MINUET)
    numbers = {
        "event number not this shape": (
            {key: valid_melody[key] for key in ("flow", "event", "param")}, ["plan.json", "event_numbers[1]"]),
        "event number not a whole number": (
            dict(zip(("flow", "event", "param"), IMPA_FOLLOW), value="6"),
            ["plan.json", "event_numbers[1]", "whole number"]),
        "event number too large": (
            dict(zip(("flow", "event", "param"), IMPA_FOLLOW), value=2**31),
            ["plan.json", "event_numbers[1]", "whole number"]),
        "event number listed twice": (
            dict(valid_melody, value=EPONAS_SONG), ["plan.json", "event_numbers[1]", "Event27 MelodyType", "twice"]),
        "event number also a text": (
            dict(zip(("flow", "event", "param"), BOTTLE_GIFT), value=1),
            ["plan.json", "event_numbers[0]", "Event171 ActorName", "twice"]),
        "parameter not an integer": (
            dict(zip(("flow", "event", "param"), IMPA_LINE), value=1),
            ["Event27 MessageId", IMPA_LESSON_FLOW, "not an integer"]),
        "event not in the lesson": (dict(valid_melody, event="Event9999"), ["Event9999 MelodyType", "no event"]),
    }
    valid_next = {"flow": BIGGORON_FLOW, "event": "Event53", "next": "Event71"}
    nexts = {
        "event next not this shape": ({"flow": BIGGORON_FLOW, "event": "Event53"}, ["plan.json", "event_nexts[1]"]),
        "event next to no event": (dict(valid_next, event="Event20", next="Event9999"), ["Event20", "Event9999"]),
        "event next of a fork": (
            {"flow": GET_IN_FLOW, "event": "Event392", "next": "Event334"}, ["Event392", GET_IN_FLOW, "fork"]),
        "end of a switch": (
            {"flow": BIGGORON_FLOW, "event": "Event71", "next": None}, ["Event71", BIGGORON_FLOW, "switch"]),
        "event next listed twice": (
            dict(valid_next, next="Event54"), ["plan.json", "event_nexts[1]", "Event53", "twice"]),
    }
    for name, (entry, named) in nexts.items():
        plans[name] = (good | {"event_nexts": [valid_next, entry]}, named)
    valid_swap = {"file": DOOR_MODULE, "from": "Step06", "to": "Ready"}
    swaps = {
        "module text not this shape": ({"file": DOOR_MODULE, "from": "Step06"}, ["plan.json", "module_texts[1]"]),
        "module text longer": (dict(valid_swap, **{"from": DOOR_OF_TIME_QUEST, "to": DOOR_OF_TIME_QUEST + "X"}),
                               ["plan.json", "module_texts[1]", "longer"]),
        "module text empty": (dict(valid_swap, **{"from": DOOR_OF_TIME_QUEST, "to": ""}),
                              ["plan.json", "module_texts[1]", "empty"]),
        "module text listed twice": (dict(valid_swap, to="Step05"),
                                     ["plan.json", "module_texts[1]", "Step06", DOOR_MODULE, "twice"]),
        "module text not in the module": (dict(valid_swap, **{"from": "Step99"}), [DOOR_MODULE, "Step99", "once"]),
        "module text part of a string": (dict(valid_swap, **{"from": "Step0", "to": "Step"}),
                                         [DOOR_MODULE, "Step0", "once"]),
        "module text of a flow": (dict(valid_swap, file=BIGGORON_FLOW), [BIGGORON_FLOW, "not a logic module"]),
    }
    for name, (entry, named) in swaps.items():
        plans[name] = (good | {"module_texts": [valid_swap, entry]}, named)
    pack_text = {"pack": PARTICIPANT_SCHEDULES, "member": ARCHERY_READY, "from": "SageOfSpirit_IsAfter_Step01_Exp",
                 "to": PASS_HELD}
    for name, (entry, named) in {
        "pack text not this shape": ({"pack": PARTICIPANT_SCHEDULES, "member": ARCHERY_READY, "from": "Step01"},
                                     ["plan.json", "pack_texts[0]"]),
        "pack text longer": (dict(pack_text, to=pack_text["from"] + "X"), ["plan.json", "pack_texts[0]", "longer"]),
        "pack text of a member the pack lacks": (
            dict(pack_text, member=MIDO_SCHEDULE), [PARTICIPANT_SCHEDULES, MIDO_SCHEDULE]),
        "pack text not in the member": (
            dict(pack_text, **{"from": "SageOfSpirit_IsAfter_Step99_Exp"}),
            [PARTICIPANT_SCHEDULES, ARCHERY_READY, "SageOfSpirit_IsAfter_Step99_Exp", "once"]),
    }.items():
        plans[name] = (good | {"pack_texts": [entry]}, named)
    plans["module copy larger than the module it replaces"] = (
        good | {"module_copies": [{"file": PRELUDE_MODULE, "copy_of": ZELDAS_MODULE}]},
        [PRELUDE_MODULE, ZELDAS_MODULE, "larger"])
    plans["module copy of a flow"] = (
        good | {"module_copies": [{"file": ZELDAS_MODULE, "copy_of": BIGGORON_FLOW}]},
        [ZELDAS_MODULE, BIGGORON_FLOW, "not a logic module"])
    plans["module copy listed twice"] = (
        good | {"module_copies": [{"file": ZELDAS_MODULE, "copy_of": PRELUDE_MODULE}] * 2},
        ["plan.json", "module_copies[1]", ZELDAS_MODULE, "twice"])
    asked = {
        "event expression not this shape": (
            {"flow": OCARINA_FLOW, "event": "Event290"}, ["plan.json", "event_expressions[0]"]),
        "event expression on an action": (
            dict(PRELUDE_ARRIVAL, event="Event296"), ["Event296", OCARINA_FLOW, "EventQueryIsGameDataBool"]),
        "event expression not in the list": (
            dict(PRELUDE_ARRIVAL, expression="Kaepora_Nowhere_Exp"),
            ["Event290", "Kaepora_Nowhere_Exp", "game data list"]),
        "event expression on a value": (
            dict(PRELUDE_ARRIVAL, expression="IsGet.Item_Hookshot"), ["Event290", "IsGet.Item_Hookshot", "expression"]),
    }
    for name, (entry, named) in asked.items():
        plans[name] = (good | {"event_expressions": [entry]}, named)
    plans["event expression on an event text's parameter"] = (
        good | {"event_expressions": [PRELUDE_ARRIVAL],
                "event_texts": [{"flow": OCARINA_FLOW, "event": "Event290", "param": "GameDataName",
                                 "text": "HavePlayedEvent.Dm_TimeTemple_0090"}]},
        ["plan.json", "event_expressions[0]", "Event290", "twice"])
    plans["no module_texts"] = (
        {key: value for key, value in good.items() if key != "module_texts"}, ["plan.json", "module_texts"])
    plans["no event_nexts"] = (
        {key: value for key, value in good.items() if key != "event_nexts"}, ["plan.json", "event_nexts"])
    valid_entry = {"flow": FIELD_PAN_FLOW, "entry": "EntryPoint0", "event": "Event52"}
    entries = {
        "event entry not this shape": (
            {"flow": FIELD_PAN_FLOW, "entry": "EntryPoint0"}, ["plan.json", "event_entries[1]"]),
        "entry point not in the flow": (dict(valid_entry, entry="EntryPoint9"), ["EntryPoint9", FIELD_PAN_FLOW]),
        "event entry listed twice": (
            dict(valid_entry, event="Event37"), ["plan.json", "event_entries[1]", "EntryPoint0", "twice"]),
    }
    for name, (entry, named) in entries.items():
        plans[name] = (good | {"event_entries": [valid_entry, entry]}, named)
    plans["no event_entries"] = (
        {key: value for key, value in good.items() if key != "event_entries"}, ["plan.json", "event_entries"])
    valid_cast = {"flow": DEKU_FAREWELL, "actor": "Item_Stone_Forest", "name": "Item_Boomerang"}
    casts = {
        "cast not this shape": ({"flow": DEKU_FAREWELL, "actor": "Item_Stone_Forest"}, ["plan.json", "cast_names[1]"]),
        "cast actor not in the flow": (
            {"flow": RAURU_SCENE, "actor": "Item_Stone_Fire", "name": "Item_Hammer"}, ["Item_Stone_Fire", RAURU_SCENE]),
        "cast name the flow has": (
            {"flow": RAURU_SCENE, "actor": "Item_Medal_Light", "name": "Weapon_Sword_Master"},
            ["Weapon_Sword_Master", RAURU_SCENE]),
        "cast name the flow has under its sub-name": (
            {"flow": LOST_WOODS_TARGET, "actor": "Item_BulletBag_Medium", "name": "Item_BulletBag_Large"},
            ["Item_BulletBag_Large", "LostWood", LOST_WOODS_TARGET]),
        "cast listed twice": (
            dict(valid_cast, name="Item_Hammer"), ["plan.json", "cast_names[1]", "Item_Stone_Forest", "twice"]),
    }
    for name, (entry, named) in casts.items():
        plans[name] = (good | {"cast_names": [valid_cast, entry]}, named)
    plans["no cast_names"] = (
        {key: value for key, value in good.items() if key != "cast_names"}, ["plan.json", "cast_names"])
    for name, (entry, named) in numbers.items():
        if name == "event number also a text":
            plans[name] = (good | {"event_texts": [valid_gift], "event_numbers": [entry]}, named)
        else:
            plans[name] = (good | {"event_numbers": [valid_melody, entry]}, named)
    values = game.game_data_list(game.read(GAME_DATA_LIST))["Data"]
    assert any(e["Hash"][1] == murmur3(WATER_KEYS) for e in values["Int"])
    assert next(e for e in values["Bool"] if e["Hash"][1] == murmur3(IS_CHILD))["DefaultValue"] == (BOOL, 1)
    values = {
        "value not in the list": ("IsChainLockDoorOpen.1", True, ["not a true-or-false value"]),
        "value not true-or-false in the list": (WATER_KEYS, True, ["not a true-or-false value"]),
        "value already true": (IS_CHILD, True, ["already true"]),
        "value already false": (FIRE_LOCK, False, ["already false"]),
        "number not in the list": (FIRE_LOCK, 1, ["not a whole number"]),
        "unsigned number below zero": (SWORD_ORDERED_AT, -1, ["a whole number of 0 or more"]),
        "number already the default": (TRIALS_LEFT, 6, ["already 6"]),
        "value neither": (FOREST_EXIT_SHUT, "open", ["plan.json", "start_values", "true, false, a whole number or"]),
        "number too large": (TRIALS_LEFT, 2**31, ["plan.json", "start_values", "true, false, a whole number or"]),
    }
    for name, (value_name, value, reasons) in values.items():
        plans[name] = (good | {"start_values": {WATER_LOCK: True, value_name: value}}, [value_name, *reasons])
    for name, (bad_plan, named) in plans.items():
        with tempfile.TemporaryDirectory() as tmp:
            tmp = pathlib.Path(tmp)
            result = run(patch, game, bad_plan, tmp)
            assert result.returncode != 0, name
            assert all(text in result.stderr for text in named), (name, result.stderr)
            assert not (tmp / "mod").exists(), name

    # A file left by another plan would stay in the mod, so a folder that exists is refused and left alone.
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        (tmp / "mod").mkdir()
        result = run(patch, game, good, tmp)
        assert result.returncode != 0, "mod folder exists"
        assert str(tmp / "mod") in result.stderr, result.stderr
        assert not any((tmp / "mod").iterdir())


def main():
    test, patch, nup, *rest = sys.argv[1:]
    game = Game(nup)
    tests = {
        "tested-mod": tested_mod,
        "tested-start-mod": tested_start_mod,
        "tested-substitute-mod": tested_substitute_mod,
        "tested-added-item-mod": tested_added_item_mod,
        "tested-hammer-room-mod": tested_hammer_room_mod,
        "tested-gift-mod": tested_gift_mod,
        "tested-event-text-mods": tested_event_text_mods,
        "tested-first-gifts-mod": tested_first_gifts_mod,
        "tested-program-mod": tested_program_mod,
        "lichii-built-ins": lichii_built_ins,
        "tested-bomb-mod": tested_bomb_mod,
        "tested-mido-mod": tested_mido_mod,
        "schedule-entry": schedule_entry,
        "castle-entries-removed": castle_entries_removed,
        "tested-pedestal-mod": tested_pedestal_mod,
        "tested-sheik-mod": tested_sheik_mod,
        "tested-stone-text-mod": tested_stone_text_mod,
        "tested-message-text-mod": tested_message_text_mod,
        "seed-plan": seed_plan,
        "larger-plan": larger_plan,
        "bad-input": bad_input,
        "other-version": other_version,
        "size-table": size_table_entries,
        "size-table-growth": size_table_growth,
        "size-table-unchanged": size_table_unchanged,
        "together": together,
        "start-values": start_values,
        "start-value-names-a-quest-step": start_value_names_a_quest_step,
        "start-items": start_items,
        "start-items-of-every-kind": start_items_of_every_kind,
        "start-counts": start_counts,
        "start-hearts": start_hearts,
        "start-magic-and-bottles": start_magic_and_bottles,
        "start-songs": start_songs,
        "start-life-and-magic": start_life_and_magic,
        "start-steps": start_steps,
        "opening-skipped": opening_skipped,
        "tested-opening-mod": tested_opening_mod,
        "cutscenes-skipped": cutscenes_skipped,
        "kakariko-arrival-movie-plays": kakariko_arrival_movie_plays,
        "tested-cutscenes-mod": tested_cutscenes_mod,
        "sword-scene-left-out": sword_scene_left_out,
        "sword-scene-kept": sword_scene_kept,
        "both-stones-before-zelda": both_stones_before_zelda,
        "gift": gift,
        "gift-size-table": gift_size_table,
        "stone-texts": stone_texts,
        "message-texts": message_texts,
        "message-copies": message_copies,
        "boxes-after-messages": boxes_after_messages,
        "boxes-open-as-the-game-s-do": boxes_open_as_the_game_s_do,
        "shop": shop,
        "shop-table": shop_table,
        "a-shuffled-slot-sells-once": a_shuffled_slot_sells_once,
        "shelf-placement": shelf_placement,
        "single-goods-sign": single_goods_sign,
        "bundle-goods-sign": bundle_goods_sign,
        "shop-scenes-whole": shop_scenes_whole,
        "gift-table": lambda patch, game: give_table(patch, game, "gifts.tsv"),
        "reward-table": lambda patch, game: give_table(patch, game, "rewards.tsv"),
        "new-actors": new_actors,
        "song-notes": song_notes,
        "song-copies": song_copies,
        "gift-songs": gift_songs,
        "ocarinas-held-up": ocarinas_held_up,
        "weapons-bring-containers": weapons_bring_containers,
        "bigger-containers-bring-the-small-one": bigger_containers_bring_the_small_one,
        "bombs-bring-no-bag": bombs_bring_no_bag,
        "goron-shop-waits-for-the-gift": goron_shop_waits_for_the_gift,
        "weapon-copies": weapon_copies,
        "tested-new-actor-mod": tested_new_actor_mod,
        "tested-shop-goods-mod": tested_shop_goods_mod,
        "tested-kept-goods-mods": tested_kept_goods_mods,
        "dive-depth": dive_depth,
        "skulltulas": skulltulas,
        "skulltula-table": skulltula_table,
        "goods-and-copies": goods_and_copies,
        "dungeon-item-copies": dungeon_item_copies,
        "boss-key-copies": boss_key_copies,
        "small-key-copies": small_key_copies,
        "small-keys-fit-any-lock": small_keys_fit_any_lock,
        "tested-pickup-mod": tested_pickup_mod,
        "loose-items": loose_items,
        "copies-play-every-get": copies_play_every_get,
        "loose-item-heights": loose_item_heights,
        "tested-skulltula-mod": tested_skulltula_mod,
        "loose-item-table": loose_item_table,
        "loose-spot-keys": loose_spot_keys,
        "claims": claims,
        "expressions": expressions,
        "redefined-expressions": redefined_expressions,
        "none-of-expressions": none_of_expressions,
        "event-nexts": event_nexts,
        "module-texts": module_texts,
        "module-copies": module_copies,
        "pack-texts": pack_texts,
        "event-expressions": event_expressions,
        "event-ends": event_ends,
        "event-entries": event_entries,
        "gates": gates,
        "cow-copies": cow_copies,
        "cows": cows,
        "maps-and-compasses-anywhere": maps_and_compasses_anywhere,
        "boss-keys-anywhere": boss_keys_anywhere,
        "reward-casts": reward_casts,
        "reward-cast-poses": reward_cast_poses,
        "gift-casts": gift_casts,
        "prop-copies": prop_copies,
        "small-keys-anywhere": small_keys_anywhere,
        "held-copies": held_copies,
        "held-copy-items": held_copy_items,
        "any-key-fits-any-lock": any_key_fits_any_lock,
        "biggoron-place": biggoron_place,
        "talon-goes-home-with-epona": talon_goes_home_with_epona,
        "malon-visits-wait-for-talon": malon_visits_wait_for_talon,
        "mido-hint-every-talk": mido_hint_every_talk,
        "gatekeepers-hint-on-every-refusal": gatekeepers_hint_on_every_refusal,
        "saria-hint-every-talk": saria_hint_every_talk,
        "diary-hint-after-its-last-page": diary_hint_after_its_last_page,
        "skulltula-father-hint-every-talk": skulltula_father_hint_every_talk,
        "malon-hint-every-talk": malon_hint_every_talk,
        "the-altar-tells-each-age-its-own": the_altar_tells_each_age_its_own,
        "darunias-dance": darunias_dance,
        "darunias-son": darunias_son,
        "dampes-race": dampes_race,
        "dampes-race-again": dampes_race_again,
        "gatekeeper": gatekeeper,
        "time-runs-from-the-start": time_runs_from_the_start,
        "lizalfos-stand": lizalfos_stand,
        "pierre-stands-from-the-start": pierre_stands_from_the_start,
        "fire-temple-cell-chests-never-lock": fire_temple_cell_chests_never_lock,
        "the-quest-log-is-open-from-the-start": the_quest_log_is_open_from_the_start,
        "every-area-is-visited-from-the-start": every_area_is_visited_from_the_start,
        "the-field-owls-amiibo-is-held-from-the-start": the_field_owls_amiibo_is_held_from_the_start,
        "sarias-farewell-leaves-the-fields-light": sarias_farewell_leaves_the_fields_light,
        "first-visit-scenes": first_visit_scenes,
        "deku-nuts-drop-from-the-start": deku_nuts_drop_from_the_start,
        "lost-dog-from-the-start": lost_dog_from_the_start,
        "forced-steps": forced_steps,
        "started-songs": started_songs,
        "sarias-greeting": sarias_greeting,
        "tutorial-messages": tutorial_messages,
        "fountain-claims": fountain_claims,
        "fountain-hand-overs": fountain_hand_overs,
        "tested-song-mod": tested_song_mod,
        "song-table": song_table,
        "presence": presence,
        "vine-hatch": vine_hatch,
        "tested-colossus-mod": tested_colossus_mod,
        "event-numbers": event_numbers,
        "fairies-and-summit-owl-without-dins-fire": fairies_and_summit_owl_without_dins_fire,
        "a-child-comes-back-with-the-sword-he-left-with": a_child_comes_back_with_the_sword_he_left_with,
        "a-child-buys-a-tunic": a_child_buys_a_tunic,
        "a-potion-shop-sells-a-first-blue-fire": a_potion_shop_sells_a_first_blue_fire,
        "the-kokiri-shop-gives-no-shield": the_kokiri_shop_gives_no_shield,
        "a-scrub-never-hides-seeds-or-arrows": a_scrub_never_hides_seeds_or_arrows,
        "kakariko-gate": kakariko_gate,
        "a-child-sees-his-own-trade-item": a_child_sees_his_own_trade_item,
        "entry-points-list-the-calls-they-reach": entry_points_list_the_calls_they_reach,
    }
    tests[test](patch, game, *rest)
    print(f"{test} passed")


if __name__ == "__main__":
    main()
