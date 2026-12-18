# Remake tables

The generator builds these into the program and checks them when it starts, all but the quest tables, which no program
reads, and `tracker.tsv`, `colors.tsv`, `effect_colors.tsv` and `material_colors.tsv`, which the window builds in. The
patcher builds in `stones.tsv` and `shop_goods.tsv` too. With the game file, `tests/remake_tables_test.py` checks the
tables against the game's own files.

`chests.tsv` has a row for every chest of the remake, 212 in all, and for every SoH chest location of the vanilla
dungeon layouts, so it is the list of which chests are shuffled and why the others are not. A SoH loose item that the
remake keeps in a chest has a row too. A location has a second row where the files keep its chest twice, under two
hashes: once in each of two versions of a scene, once in each of two scenes that show the same spot, or as the two
chests one puzzle shows one of. Each row names what its own chest holds. Both chests give the location's item, and the
first row's item is what the location adds to the pool.

- `location`: the SoH location, by SoH's English name for it. Empty for a remake chest that no location stands for,
  which is not shuffled.
- `hash` and `files`: the remake chest's actor hash, and the romfs scene files that place it, comma separated. Both
  are empty when the remake has no chest there.
- `item`: what the chest gives, by the remake's name, and so what it adds to the pool when shuffled. That is its
  `Drop__DropActor`. A plain chest with no `Drop__DropActor` gives a refill of whatever Link is lowest on, and stands
  here as a Large Magic Jar (`Tbox_MagicJar_Large`), the refill one of them gave in the game. The one chest that
  checks what Link owns and has no `Drop__DropActor` gave 5 bombs (`Item_BombBundle_Small`) to a Link without the
  checked item, which may be such a refill too, and stands here as that. Empty for a trap chest, which gives
  nothing.
- `shuffled`: `yes` or `no`. A `yes` chest takes part in the shuffle unless the seed's settings keep it in place;
  every other location keeps its item.
- `note`: for a row that is not shuffled, why, in one sentence. For a shuffled row, what else its chest does, if
  anything.
- `record`: the saved value that tells the location taken, where it is not its chests' own `IsTreasureBoxOpen.<hash>`,
  in the form "A seed's list of checks" gives, and empty otherwise. Every row of a location names the same record.

A shuffled chest or loose spot whose item the start makes useless adds a Red Rupee to the pool in its stead, as SoH's
pool leaves such items out: a key whose row, "Small keys" or "Boss keys", is at "Not needed", Ganon's boss key with
"Ganon's boss key" at "Not needed", and a map or a compass with "Maps and compasses" at "Given at the start".

A start of more hearts than the game's three leaves heart items out the same way, as SoH's balanced pool holds the
hearts a start lacks of 20: a heart of four pieces, then half the rest as Heart Containers and half as four pieces each
(read). Seven hearts leave two Heart Containers and eight Pieces of Heart out, and twenty leave every one. Each started
token leaves a shuffled Gold Skulltula's token out, as SoH's pool does (read).

Dampé's race has four chests at its goal, and its flow, `MiniGame_DampeRace`, picks one by a count of races won
(`Result`, `Event275`): none gives the first chest, one the heart piece's for a finish within a minute, and more a red
rupee for a new record or a blue one. In the game a finish counts only for a Link with the Hookshot in his pouch
(`Event442`), so the first chest is the goal only of a Link who never owned it. The goal room's one way out is a ledge
5.1 units above its floor, under the scene's only hookshot target (measured from the placements and the navmesh). A
Link with no hookshot and no warp who opened the first chest could not leave it (seen in the game). So every mod
changes the flow, with the plan's next events and one text:

- A finish no longer counts (`Event442`). Opening the first chest or the heart piece's counts in its place (`Event201`
  and `Event200` go on to the count, `Event35`). So the first chest is the goal until it is opened, whatever Link
  owns. The count goes on to the step RetryCheck (`Event20`), which every other chest's opening writes, so after any
  chest Dampé asks whether Link will race again. In the game the first chest left the step at FinishAfterTalk.
- The first chest is told of and appears at every finish until it is opened (`Event277`), as the other chests are. In
  the game a second finish would only say where it is. After it, Navi's line on what the Hookshot is for, which plays
  while the count is 0 (`Event121`), is left out.
- Every race is the one a Link with the Hookshot runs (`Event129`): the timer on the screen, the faster Dampé and the
  second course, which has no hookshot target (read). The timer leaves the screen for every Link at the goal (`Event98`)
  and at a lost race's end, where the game's question has only its true case (`Event157`), so the stop before it
  (`Event226`) goes on past it. So the heart piece asks for the time and no item, as SoH's rule does. The other race
  wrote the Forest quest's Step03 with no test (`Event132`), which set the quest back for a Link with the Longshot alone
  who had started the Forest Temple (read).
- Dampé's first talk at the step FinishAfterTalk with the first chest open shows the way out (`SuggestExit`) and
  then warps Link back in front of him (`Event295`, `PlayerPos1`). The warp names `ExitLookPos` instead, an anchor
  of his 1.7 units above the ledge (read). That talk (`Event415`), and his talk when Link will race no more
  (`Event207`), go on to it. In the game the first went on to nothing and the second faded him out.
- His lines that tell of the Hookshot are left out (`Event276`, `Event86`), and `prize_lines.tsv` rewrites those that
  name it or that the lift makes untrue.

Seen in the game, from saves at the race's start of a Link who owned the Hookshot and of one with no hookshot and no
warp: the race was timed for the Hookshot's owner. At the goal Dampé said "I call it... the Boomerang!" and the first
chest gave the Boomerang placed there. The chest's autosave held the count at 1 and the state `OpenedHookShot`, so the
game writes the autosave after the count rises. After a load of it with the step set by hand to `RetryCheck`, which the
chest's opening writes (read), Dampé asked whether Link would race again: a "no" lifted Link onto the ledge and a "yes"
started the next race (seen by an agent). With the step at `FinishAfterTalk`, a talk lifted Link onto the ledge ("he
moved me"; his next save stood 5.2 units above the chest's spot). The Link with no hookshot finished the timed race and
got the first chest, walked out by the ledge's door into the windmill, and came back by the graveyard with the race at
Ready and the count at 1. He then raced within a minute and got the heart piece's chest with a placed Megaton Hammer
(the count 2, `OpenedHeartPiece`, `RetryCheck`), and "the second lift worked after the last race". Not yet seen: the
first chest's opening writing `RetryCheck`, the timer at a lost race's end, the reworded lines before a race, and where
Dampé stands after a load in the goal room for a Link with no hookshot.

The windmill's door back into the grave, `10655111113814742873` in `Banc/KakarikoVillage/KakarikoVillage_Adult_Static`,
leads to the ledge. Walking out by the ledge's door sets the race back to Ready (seen), and at Ready the goal room's
shutter is held shut and Dampé talks only at the race's start (read). So a Link with no hookshot who walks back in by
that door and steps off the ledge has no way out but a warp (inferred from reading, not seen). SoH's graph has a way
from the grave out to the windmill and none back, so no route asks for that walk. Hiding the door with a presence on
`IsGet.Item_Hookshot` was tried, and a Link with no hookshot who went out by the ledge's door was left on a black screen
in Kakariko, twice (seen). The grave's exit sends Link to the start position `KakarikoWindmill_GraveYardSide`, the
door's own name, so the door is also where Link arrives (read).

The Deku Tree's scrubs guard the slingshot room's chests and Queen Gohma's door: one in the room between the lobby's
second floor and the slingshot room, three before the door. Both doors of the room between lock on its side while
`InsideTheDekuTree_RoomB_Cleared` is false, and the scrub's damage event sets it for good (read). Three of the same
kind guard the chest of the Kokiri Forest storms grotto: `Enemy_Scrub_Deku_Brothers` stands only in the Deku Tree's
and Kokiri Forest's placements, and its pack shares the single scrub's `InterruptSeqParam` and so its damage reaction
table, `ExternalDamageReactionTable_Enemy_Scrub_Deku` (read). Seen in the game, for a child with no shield at the
scrub by the slingshot room: the Boomerang, the Fairy Slingshot, Din's Fire and one bomb each beat it, and Deku
Sticks, Deku Nuts and the Kokiri Sword alone did not. The autosaves after Din's Fire and after the bomb held
`RoomB_Cleared` at 1. The three before Gohma's door and the three in the grotto fall to the same, and in a recording
of release 0.7.1 bombs took a child with no shield past both of the Deku Tree's places. The reaction table gives a
sword a hit reaction and the slingshot and the Boomerang none, so it is no guide by itself (read). So the logic lets
Link past all three places with any of the four, beside SoH's shield that sends a nut back and the Megaton Hammer.
Bombchus, the Fairy Bow and the Hookshot were not tried and do not count.

Six webs in the Deku Tree break. Two lie on floors (`Obj_InsideTheDekuTree_SpiderWeb_A_01`): the lobby's, over the drop
into the basement, and the basement's, over the drop to the water before Gohma's scrubs. Four hang on walls
(`Obj_InsideTheDekuTree_SpiderWeb_A_02`): one over the basement's door to the room of its one scrub and the eye switch,
one over the Basement Chest's hollow, and two in the larvae room, over the crawlspace up to the basement's upper ledge
and over the way to the cracked wall before the back room. Every web burns: its chemical material, `Obj_SpiderWeb`,
burns and asks for death when burnt. A wall web also takes a bomb's damage and no other (`Obj_SpiderWeb_DamageBomb`:
Bomb 100, every other damage type 0). A floor web has no damage table, and its AI breaks it under a fall from above. A
broken web stays broken after a load (`NoRespawn`), and no door behind one locks (read). Seen in the game by an agent,
for a child: a bomb set against the scrub room's web and each larvae room web broke it, a thrown bomb broke each, and
Din's Fire broke each; the Kokiri Sword broke none. Din's Fire broke both floor webs, and a fall from the lobby's third
floor broke the lobby's. A bomb burst on the lobby's web and the web stood, and the basement's stood after a bomb set on
it, a thrown bomb and the sword. The chest's web burned when Link stepped on the switch beside it, which lights the
candle there. Met from the crawlspace, the larvae room's web stops Link. Bombchus released facing the scrub room's web
and the crawlspace's web ran up them and burst above, and both webs stood. Seen in the game by a player: a bombchu broke
the scrub room's web and did not break the lobby's floor web. A recording of release 0.7.1 showed a bomb opening the
crawlspace's web from the crawlspace, and a lit Deku Stick burning the cracked wall's web and the basement's floor web.
So the three wall webs before a way on ask SoH's fire, with a torch for a stick, or the bow, or a bomb from the bag
(`CanBreakDekuTreeWallWeb`). A bombchu counts only with the bag in every seed, and one breaking each of the three was
not seen. The floor webs keep SoH's fire and the lobby's third-floor drop.

The basement's upper ledge keeps SoH's rule. A child who walks from the basement's switch toward the block stops against
the wall below the ledge, in the water (seen by an agent). The 0.7.1 recording shows a player getting up there with a
bomb's blast and a Deku Stick, swapping the two in the menu in the air, which SoH counts only as a trick. So the
crawlspace's way from the ledge also keeps SoH's crawling alone: the logic brings a child to the ledge only through the
larvae room, past that web.

The tree's wall web stands three times in the Hyrule Field cow grotto, before the cow, the gossip stone and the pots,
all three behind the grotto's one way in, and the child's and the adult's scenes each place their own three (read). Seen
in the game by an agent, for a child who bombed the grotto open and dropped in: a bomb set against each web broke it,
and a thrown bomb broke the one tried. Din's Fire broke the one tried, the Kokiri Sword broke neither of the two it was
tried at, and a released bombchu ran up its web and burst above, and the web stood. Seen in the game by a player,
2026-11-29: an adult's bombs broke each of the adult scene's three webs, one bomb each (his saves, read); whether each
was set or thrown is not recorded. A broken web stays broken, and the way out stands before the webs. So the way past
them asks SoH's Din's Fire or Fire Arrows, or a bomb from the bag. The Shadow Temple places one more of the tree's wall
webs, on the floor before the door from the boat room's landing into the maze (read). The logic asks nothing there
(`shadow_temple.cpp`, the maze's entrance), and a Link who reaches it holds Din's Fire, which the temple's way in asks.
What breaks that one is not seen.

The Bottom of the Well's crypt has a web over each coffin (`Obj_Well_CandleStick_A_03`). Seen in the game by an agent: a
bomb set at the one over the small key's coffin opened it, and a bombchu climbed it and burst above; that line takes a
bomb. A bomb set at the one over the front-left heart's coffin broke it, so the heart takes a bomb beside SoH's fire and
the bow. Ganon's Castle's Spirit trial has a web of its own, `Obj_InsideGanonCastle_SpiderWeb_A_01`, whose parent is the
tree's wall web and which takes its damage table, chemical and AI, high above the floor before the sun switches:
breaking it lets the light in (read). Seen by an agent, for an adult: a bomb set below it and a bomb thrown up at it
left it standing. SoH's way on, the Fairy Bow with the Mirror Shield, stays as it is.

`items.tsv` maps each remake item name to the SoH item it stands for, by SoH's English name. A remake key, map or
compass names no dungeon, so it has one row per dungeon, and a chest takes the one of its own dungeon. A map or a
compass that a seed lets leave its dungeon is named for it (below). `spoiler_name` is the spoiler log's name for an item
of which the remake gives another amount than SoH's name says, and is empty for every other item, which the log names by
SoH's name. Four have one (read from each item's `BundleActorNum` in `RSDB/PouchActorInfo` and in its pack's pouch
content, which agree): `TBox_ArrowBundle_Large` gives 10 arrows, not SoH's 30; `TBox_ArrowBundle_Medium` 5, not 10;
`TBox_DekuNutBundle` three nuts, not five; and `Item_DekuStickBundle_Small` three sticks, not one. Seen in the game by
an agent, at a chest each: "You got 10 arrows!" took a child's arrows from 1 to 11, "You got three Deku nuts!" his nuts
from 1 to 4, and "You got three Deku sticks!" his sticks from 1 to 4; a chest that held `TBox_ArrowBundle_Medium` said
"You got five arrows!". The logic and the fill keep SoH's items, so the names move no placement. With the game file, a
test checks that each name with an amount in parentheses, in this table and in `kept_goods.tsv`, is what the game gives:
the count of a bundle, or the most a bag lets Link carry.

`stones.tsv` has a row for each gossip stone with a location in the logic. Only these get a hint, and the patcher gives
a text only to these.

- `label`: the stone's actor `Name`, which is also the label of the message it says in `EventFlowMsg/GossipStone.msbt`.
- `location`: the SoH gossip stone it is, by SoH's English name, or for a stone that pairs with no SoH stone, the
  location added for it.

A hint names places and items as the game's English text does, so it matches the map and the item screen. With the
game file, a test checks each `name` against the game's message at `label`, in both English text packs, leaving out the
codes the game puts before a noun.

- `places.tsv` names each SoH area that holds a shuffled chest, shop slot, gift, Gold Skulltula or song place. `area`
  is the prefix SoH gives the names of the area's locations, and `label` is the place's label in
  `LocationMsg/Location.msbt`. `says` is what a hint says: the name, with `the` where the game's text writes one before
  it, the end of the name, as "Ganondorf's Castle" for "Inside Ganondorf's Castle", or the name as the game writes it
  inside a sentence, as "Lord Jabu-Jabu's belly". A test checks that it is. A dungeon's `label` is its folder in the
  game's files. Its `name`, which its banner shows, is what the window and a seed's settings call it. `scenes` are the
  game's scenes that make up the area, comma separated, as `RSDB/GameBancInfo` names them and `Sequence_CurrentBanc`
  holds them while Link stands there. A dungeon's is its `label`. Any other area's are the `label`, `_` and the age, as
  `KokiriForest_Child`, and Kakariko Village and Zora's Domain each have a third, `_Adult_Alternative`. Three rows list
  other scenes: the game holds Lake Hylia and Lon Lon Ranch inside Hyrule Field's scenes, so their rows list those, and
  Inside Ganondorf's Castle lists the castle grounds an adult walks, `GanonCastle`, where two of its places stand. A
  scene that several rows list is part of each of their areas.
- `item_names.tsv` names each remake item of `items.tsv`. `label` is in `ActorMsg/PouchContent.msbt`: the game names an
  item by its actor's `ActorNameRef`, which for some items is another actor. `article` is `a`, `an`, `the` or empty.

`chest_hints.tsv` has the sentence a hint about one chest says, for each shuffled chest, in SoH's markup: `#` around the
words in color, and `[[1]]` where the item goes. Where SoH has the chest and its sentence is true of the remake, it is
SoH's English sentence with the remake's place names. Every other sentence is written in the same style. Each shop slot
that "Shop goods" can shuffle has a row too, with SoH's one sentence for its shop: items 1 and 3 to 8. So does each
gift, with SoH's sentence for it where that is true of the remake, each Gold Skulltula, each item of
`loose_items.tsv`, and each song place, with SoH's sentence for it. No crate stands by the graveyard's heart piece in
the remake, so its sentence is our own. No hint names a slot that sells the game's goods, as in SoH. A stone calls no
place foolish whose kept slot sells goods the seed cannot be finished without.

`skulltulas.tsv` has a row for each of SoH's 100 Gold Skulltula locations of the vanilla dungeon layouts, each one
remake skulltula. Each scene of the remake holds as many skulltulas as SoH has in the places the scene shows. Each row
was matched by what only that skulltula of its scene has (soft soil, a box, a tree, a grotto, night, the age that sees
it, the only one in a room), then by named neighbors, then by rooms, and by position last.

- `location`: the SoH location, by SoH's English name for it.
- `hash` and `files`: the skulltula's actor hash, and the romfs scene files that place it, comma separated.
- `place`: where the skulltula stands, as an `area` of `places.tsv`, when that is not its location's SoH area, and
  empty otherwise. Hints name it there.
- `pairing`: `certain` or `likely`.
- `note`: what the match rests on. A `likely` row needs one.

With "Gold Skulltulas" at "In dungeons", "In the overworld" or "All", the skulltulas in the ten dungeons that have them,
outside them, or everywhere join the shuffle, as SoH splits them, but for those of a dungeon that "Shuffled dungeons"
leaves out. Each adds a token to the pool, and gives the item the seed places there through a copy of the token that
gives it. The copy shows the item's model, posed by the item's animations, with the token's sound and pick-up and
without the token's effect link (`ELinkRef`, and `ELinkUserName` in its `ActorInfo` row), which draws the token's golden
ring and glow around any model. Seen in the game by an agent with this copy, each taken, held up and given once with the
token count unchanged: at the Deku Tree compass room's web, the hilt of Biggoron's Sword, a Red Rupee in its own red, a
Piece of Heart and Nayru's Love in its own blue, each brought back by the Boomerang; in the Market guard house, once its
box broke, the sword lying flat on the floor, and a Piece of Heart, each taken by walking into it. Nayru's Love brought
the meter to a Link who had none, and on the item button it cast its barrier. Seen with a build of this copy that still
drew the ring and glow, and differed in nothing else: by a player, the Megaton Hammer on the ground by the Lon Lon Ranch
tree, Din's Fire above the Lost Woods soft soil by the bridge, Biggoron's Sword flat on the guard house's floor and
whole at the compass room's web; by an agent, the Golden Gauntlets at the web of Dodongo's Cavern's side room, brought
back by an adult's Hookshot. None lay in the ground or reached through a wall. A rupee's color is the frame its
`ModelInfo` member names, which the copy carries, and so is a spell's: Farore's Wind and Nayru's Love are Din's Fire's
model at frames 1 and 2 of its color animation, with Din's Fire's animations and the same kind of give (read). One that
holds a token drops the game's own.

No skulltula holds a dungeon item, a song or a reward placed among the rewards, which take their places first, or what
`KeptInChests` and `KeptInChestsAndCalls` keep, the ocarinas among them, which have no animation of their own. The three
spells and Biggoron's sword are the exception: with skulltulas shuffled the fill places them first, a spell in a chest
or on a skulltula, the sword in a chest, at a gift or on a skulltula. With "Songs" at "Anywhere" a skulltula may hold a
song too (below). With shop goods as in the game, a skulltula may hold the Bomb Bag, the Fairy Bow and the Fairy
Slingshot: a bag fills whenever it raises Link's limit, whoever gives it, and a skulltula's Bomb Bag gave 20 bombs to a
Link whose limit was 0. The Bow and the Slingshot fill the same way, from rows every mod changes (below). With shop
slots shuffled no skulltula holds anything `KeptFromShops` keeps, these three among them: the fill places those before
skulltulas join it.

`loose_items.tsv` has a row for each item that lies loose in the remake and can be shuffled: the 14 heart pieces, the
8 heart containers the bosses leave, the loose keys of the Bottom of the Well and the Shadow Temple, the Fire Arrows
the sun over Lake Hylia gives, and Ruto's Letter at the bottom of the lake. Each is one placed pickup. Five loose items
are left out: the heart piece in Goron City's spinning pot, which gave two rupees and no other item when its pot named
one (seen in the game), and the four Gerudo Fortress keys, which need a key that counts for the fortress wherever it
is found.

- `location`: the SoH location, by SoH's English name for it.
- `hash` and `files`: the pickup's actor hash, and every romfs scene file that places it, comma separated. Ten heart
  pieces stand in both a child's and an adult's file under one hash.
- `item`: what the pickup gives, by the remake's name, and so what it adds to the pool when shuffled.
- `record`: the saved value that tells the location taken, where it is not the pickup's key, and empty otherwise. The
  two keys' rows name their rooms' flags, which were seen to turn on as the key was taken; the key the patcher gives
  their spots was never seen on.

With "Loose items" at "Shuffled", each row joins the shuffle as a chest does, and its item joins the pool. The two keys
follow "Small keys" as their dungeon's chests do, and a dungeon left out of the shuffle keeps its loose items.
A boss's heart container is a place in its dungeon, as in SoH, so it may hold that dungeon's key, map or compass. A spot
that a seed gives its own item keeps the game's pickup. Any other spot holds the game's own pickup for a heart piece or
a heart container, and for any other item a copy of the game's Hylian Shield pickup that gives it, which Link takes by
touch.

A taken pickup stays taken by the key its spot has in the game data list. Ruto's Letter's spot has none: the lake's
logic module makes the letter until the letter's quest flag is set, and only the game's own letter sets it. The two
keys' spots have none either, and their rooms set a flag when the key is taken. So the patcher gives each planned
loose spot with no key one. Seen in the game: a copy at the letter's spot was taken once, with the spot's key set, and
the spot was empty afterwards; the game's own Piece of Heart and Heart Container there were each taken under water with
its own get, setting the spot's key. With the spot shuffled, Ruto's Letter lies in a chest (`KeptInChests`): King Zora
took a chest's letter and moved aside (seen), and whether he takes one that a gift, a shop, a Gold Skulltula or a copy
gave is unseen. The game names the letter a Bottle, so a hint does too.

`junk_hints.tsv` has the hints that say nothing about the seed, in SoH's markup, with `@` for the player's name: SoH's
jokes, but for three about SoH's own project, and six of ours.

`prize_lines.tsv` has the lines in which a character names what places give, and the lines that the changes a shuffled
place needs make untrue. A seed that shuffles a place a line names rewrites it in our words, in SoH's markup, with a
slot where the item of a place goes, `[[1]]` for the first place's and `[[2]]` for the second's: the item the seed
places there, or at a place the seed keeps, its own. A line that names no item has no slot. The game's own line names
the unmodified game's item, which is true only where the seed keeps it. Dampé's race has nine: his line at the finish
names the first chest's item; his answer when Link asks about the treasure before a race, and his call in the graveyard,
name nothing; four say that he lifts Link to the exit, where the game's tell Link to use the Hookshot or say that Dampé
leaves; and two of his talk before a race, which he picks by the Hookshot in the pouch, say that the first prize asks
only a finish and name what the heart piece's chest holds. His diary in his hut, which an adult reads, says on its
second and third pages that he hid in his grave a treasure that stretches out real long (`Diary_Hylia_Dampe_Adult`
`Talk_02`, `Talk_03`): both pages name the first chest's item, and the second leaves out its two boxes on how the
Hookshot works. Read from the diary's flow: after "Read it." comes its first page, `Talk_01` or `Talk_04` by whether the
digging tour was played, then at each "Go to the next page." `Talk_02` and `Talk_03`. The child's diary names no prize.
Six characters name the prize of a gift (read from the game's text and flows):

- child Anju her bottle, in her first talk's two lines that ask for help (`Talk_12`, `Talk_21`) and in her aside when
  Link will not help (`Talk_07`), which the game shows small and in a color of its own, so it takes no key-word color;
- the Poe Collector "something that's useful for catching poes" at 500 points, the bottle (`Talk_63`, after "Points?"
  or "I'll check my points."), while Link has fewer than 500;
- the frogs a Piece of Heart, in the rules of their bug game (`Talk_19`);
- the horseback archery attendant both prizes, at 750 and 1,400 points, and the second alone once the first is won
  (`Talk_16`, `Talk_17`, after "What are the rules?"), and the second again as she hands over the first (`Talk_07_3`);
- Biggoron his sword: while he makes it, to a receipt shown before his three days are over (`Talk_300`, `Talk_304`),
  and its size and its two hands as he hands it over (`Talk_312`);
- the Forest Stage's elder each bag, by what it holds (`SubEvent_ForestStage` `Talk_01` for the Skull Mask, `Talk_02`
  for the Mask of Truth).

Seen in the game by an agent: the Poe Collector's line, whole in its box and naming the seed's item, after "Points?",
and the attendant's `Talk_16` naming both prizes (run `20261207-212741-5s6o`). Not seen yet: Anju's, the frogs', the
attendant's other two, Biggoron's and the elder's.

More lines name the prize of a shuffled place, read from the game's text and flows, each in its flow:

- the Bombchu Bowling clerk the bag of his second win and the heart of his third, as he announces it (`Talk_06` or
  `Talk_22` by the bag Link holds, `Talk_05`), when Link comes back after turning it down (`Talk_31`, `Talk_30`) and
  after Link loses all his hearts in the alley (`Talk_74`, `Talk_72`); his first win's Bombchus and later rupees are
  no place. Seen in the game by an agent: his announcement naming the seed's item (run `20261207-212350-vuzn`);
- both shooting galleries' owner his first perfect score's prize, the child's seed bag and the adult's quiver
  (`Npc_Hylia_019_Shop_Child` `Talk_04`, `Talk_23`, `Npc_Hylia_019_Shop_Adult` `Talk_04`, `Talk_05`); `Talk_04`
  ends the sentence `Talk_19` "If you get a perfect score..." starts;
- the diving game's teacher the Silver Scale: what he promises to teach before the clear (`Talk_08`, `Talk_57`,
  `Talk_14`, `Talk_64`, `Talk_21`, `Talk_18`, `Talk_16`), and the scale after it (`Talk_67`, `Talk_69`, `Talk_49`,
  `Talk_39`);
- the fishing pond's owner both prizes at every paid start until each is won (`Talk_153`, `Talk_154`);
- the rolling Goron his bag, after he gives (`Npc_Goron_006_Child` `Talk_06`), and as an adult his tunic, just before
  he gives (`SageOfFire` `Talk_0028_2`) and in his own talk after (`Npc_Goron_DaruniaJr_Adult` `Talk_0027`,
  `Talk_0028`, `Talk_0032`), which now speak of a Goron Tunic as any Goron would. The market's Goron who sells bombs
  asks only which bag Link holds, so where he sends Link to Goron City for a bigger bag (`Npc_Goron_012_Child`
  `Talk_06`) he now names no item. Seen in the game by an agent with the rolling Goron's prize given and no bigger bag
  (run `20261207-231851-95d6`): "That bomb bag looks a little on the small side...", then "Someone in Goron City might
  have something for you... Go ask around.";
- the House of Skulltula's cured sons the reward their father gave for them, each paired by the reward flag his own
  flow reads (`Npc_Hylia_029` for 10 tokens, and for 30 once it is given, `_028` for 20, `_027` for 30, `_026` for
  40);
- adult Anju her egg, in her offer before the gift and her talk after it (`Npc_Hylia_049_Adult`);
- Talon his first win's milk and bottle (`Npc_Hylia_Talon_Child` `Talk_29`, `Talk_30`, `Talk_09_2`, `Talk_28`);
  `Talk_29` is also said after the first win, when his prize is milk outside the shuffle, so it names no prize;
- Dampé the digging tour's heart piece, as he digs it up (`Npc_Hylia_Dampe_001` `Talk_26`).

A search of every English message found more, by each place's usual item, in the game's own names and in the words
its text uses for them ("eyes of truth", "sword technique", "my song"), and read each line it found in its flow. Each
now names what the seed places there, or keeps only what stays true for any item:

- the Great Fairies, each in her own words on her gift, and the Gerudo in the adult fortress who tells six tales of the
  fountains (`Npc_Gerudo_012`). A fairy's farewell sends Link to a sister by the power she grants, picked by what Link
  holds and not by whether that sister has given, so it now names her place and no item;
- the givers of chests' prizes: Nabooru on the Silver Gauntlets (`SageOfSpirit`, `Dm_DesertColossus_0025`), the
  Gerudo on the training ground's Ice Arrows, a Goron on the Fire Temple's hammer, Kakariko's talk of the eyes of
  truth in the well, the board on the rupees in Mido's chests, Saria's answer from the graveyard on Dampé's race, and
  Navi's balloons that a chest's own get scene asks for, such as "That's a huge key!" on every boss key chest, which
  name no item now. The Goron keeps the cue that a hammer once beat the dragon. The Kokiri who sends Link to Mido's
  chests asks only for the shield he lacks, so that line names no item now, and Saria's answer asks nothing of the
  race, so it no longer has Link thank Dampé for a gift;
- the song places' lines beside the lesson's own line, which the plan moves with the song: Impa, Saria, Malon, Sheik,
  Sharp at the opened tomb and Zelda at the moat. They say "give", not "teach", since with "Songs" at "Anywhere" a song
  place may hold any item;
- the gifts: Zelda's letter, the moat's ocarina, the Light Arrows, the Goron Bracelet, King Zora's thanks, Malon's
  egg, the Gerudo Pass scene, and the Zora who say the fishing pond holds the Golden Scale. Zelda's word on the moat in
  the Temple of Time comes with the medallions, not the moat, so it names no item;
- Saria's gift: the farewell's last two subtitles, which teach her ocarina, her meadow talk, which asks the door's quest
  and not her farewell, so it names no item now, and her answers to Saria's Song. Seen in the game by an agent with the
  scenes played: both subtitles, whole (run `20261207-213114-14hv`).

Each line is read for what its flow asks before it. A line that tells what Link has, was given or should fetch names an
item only where the flow asks the place's own state: a flag, step or record that the place's give writes, or the give's
own scene. Elsewhere it names no item, or the game's line stays where it is true. A line that only describes a place,
as the well's rumors do, may stay after the place has given, as a stone's hint does. No test reads the game's flows,
so this rests on reading each row.

Left as the game has them: lines that stay true for any item (the villager's lore of "eyes of truth", the Zora shop's
golden scales, the tunnel's music, three of Sheik's lines that name a song by what it does), Sharp's and Flat's talks
at their graves, which ask only whether Link holds the Sun's Song (to a Link who holds it they ask after that song, and
to one who does not they say where their score lies), and a balloon no event shows.

- `places`: the SoH locations whose items the line names, comma separated, in the order of its slots, each a chest of
  `chests.tsv`, a gift of `gifts.tsv` or a song place of `songs.tsv`.
- `file` and `label`: the message, in the English text packs. The patcher keeps the control codes the game's message
  opens with, the speaker's voice and face. Where every box of the game's message opens with the same codes, as each
  page of Dampé's diary opens every box with `{1:2:}`, a code the game also opens shouted boxes with, every box the
  patcher writes there opens with them too.
- `copy_of` and `shown_at`: for a line under a label the file lacks, the message it is a copy of, and the
  `flow:event:parameter` that shows it. Every language's pack gets the copy: the English ones with our words after the
  copied message's control codes, the others with the copied message whole. The plan points the event at the copy. The
  crater's scrub and the field's show one offer, so the crater's offer is a copy.
- `line_length` and `box_lines`: how much the message's box holds, the widest line in characters and the lines in one
  box, read from the game's own messages at full size in the same file. A test checks that every rewritten line fits.

`character_hints.tsv` has the messages in which a character tells where an item lies, or what places of his own give, as
SoH's hints of those two kinds do. A seed writes a hint about an item wherever a place holds it, shuffled or kept, and
the hint names that place as the stones name it, and a hint about places only where the seed shuffles one of them,
naming the item it places at each, or at a place it keeps, its own. Each sentence is in SoH's markup, with a slot for
each name, and keeps the meaning of the line it replaces. A stone never names a place a character names, but for Sheik's
two (below).

- `hint`: the name the spoiler log lists the hint under: SoH's location for it where SoH has one, as for Mido, and
  SoH's name for it otherwise. SoH lists the House of Skulltula's hints under no name, so each takes the name of SoH's
  setting for it.
- `items` or `places`, never both: the SoH items, by SoH's English names, comma separated, whose places the hint names
  in its slots, in their order, each the first location in SoH's order that holds it, and for an item named again the
  next; or the SoH locations, comma separated, whose items it names in its slots, in their order.
- `shuffled`: `yes` where a hint about items is written only in a seed that shuffles one of the places that hold them,
  as Saria's: with "Ocarinas" left out, both ocarinas lie where the game has them. A hint about places is written only
  so anyway.
- `file`, `label`, `line_length` and `box_lines`: as in `prize_lines.tsv`, but Mido's 60 characters are not read from
  the game's own lines. His widest line at full size is 53 characters, and a 60-character line of ours was seen in the
  game, whole on one line at normal size inside his box.
- `copy_of` and `shown_at`: as in `prize_lines.tsv`.
- `after`: `yes` where the game's message stays whole and the sentence follows it in a box of its own. A new box starts
  at the normal size and in the box's color, so the patcher adds the box with a page break alone (read from the game's
  text: of 191 boxes that follow a box at size 125 and set no size of their own, 105 hold lines that fit only at the
  normal size).

Mido says where he hid the Kokiri Sword, and where a Deku Shield is sold, once in every way through every talk of his
schedule, at his post and after he moves, at every choice of "Kokiri Forest" (read from his flow,
`Npc_Kokiri_Mido_Child`, over every answer to its questions). He asks for both: his questions on the shield (`Event12`,
`Event36`, `EventQueryCheckIsEquippedDynamicEquipment` on slot 4) ask whether a shield is worn, not which (read), so a
child wearing the Hylian Shield passes too (not seen), and the hint names the Deku Shield, which a shop sells again
after one burns. It names the first shop shelf in SoH's order that sells SoH's "Buy Deku Shield", shuffled among the
shops or kept, where every seed sells one: with "Shop goods" at "Vanilla", the Kokiri Shop's. His three lines that stop
a Link without a sword carry it in our words: `Talk_03`, `Talk_20` and `Talk_26`. Every other way has a box after one of
the game's lines, in words that stay true for a Link who holds the sword: after `Talk_09` at the first meeting without a
sword or a shield, after `Talk_19` and `Talk_27` at his post, after `Talk_23` as he lets Link by and in later talks,
after `Talk_30` in later talks once the Deku Tree's quest is complete, after `Talk_100`, `Talk_102` and `Talk_105` after
Gohma, and after `Talk_205`, `Talk_206`, `Talk_211` and `Talk_213` after Zelda. `Talk_18` and `Talk_08` end some ways
and come after the hint in others, so the box follows a copy of each, shown only by the event that ends a way
(`Event37`, `Event119`). What he says in an open forest is seen two ways. Seen in the game with the five start settings:
"I can walk past Mido, and his talk is the one that happens if you have a sword and shield on first greet." Seen by an
agent in "Open" seeds, from a new game with nothing in hand: his first meeting without a sword or a shield, and with
this change its box after `Talk_09`. Both ways carry the hint. Seen in the game by an agent: once the Deku Tree had
spoken he stood aside from his post and said `Talk_21`, `Talk_25` and `Talk_23`, then the box whole on one line. With
the Deku Shield in his words, seen in the game by an agent (run `20261207-211410-88ui`): a child with nothing in hand
met his first meeting, then the box after `Talk_09` whole in three lines, and on his next talk `Talk_20`, both naming
the sword's place and the shield's.

Three characters who keep a way shut tell where the item they ask for lies, in a box after the last line of each talk
that leaves the way shut, and in no talk once it is open. None of them has a hint in SoH. Each is written only where the
seed shuffles the item's place (`shuffled`), and nowhere when Link starts with the item. As with every character but
Sheik, no stone names a place they name. With "Hints from characters" at "Vanilla" a stone may name where Zelda's Letter
or the Gerudo Pass lies, as SoH's stones may: the fill marks for hints each place it puts an item of
`KeptInChestsAndCalls` in, but for a reward no gate reads (`fill.cpp`). Reaching each of them never asks for his item
(read from the logic: Kakariko from Hyrule Field, Zora's Domain from Zora's River, the fortress from Gerudo Valley), so
no seed hides the item where only the item leads to the one who tells of it.

- Kakariko's gate guard, `Npc_Hylia_Soldier_003`, Zelda's Letter, with "Zelda's Letter" ticked among the gifts. His
  talk (`Talk`, and `GateClosed_Talk`, which the Fire quest's talk calls at KakarikoVillageLetter) asks his gate's flag,
  `Npc_Hylia_Soldier_003_GateOpen`. Shut, every way ends with one of three lines: `Talk_40` ("As though you can simply
  go GET royal authorization."), `Talk_41` ("If you happen to have something like that on hand, you're welcome to show
  me!") or `Talk_42` ("Not that the royal family is likely to be handing out royal authorization to random kids."),
  each shown by one event (`Event117`, `Event118`, `Event2`). The box follows each. Open, his talk speaks of shields
  and masks, and the letter's show (`ShowItem_ZeldaLetter`) opens the gate (read from his flow over every answer to
  its questions). A start with the letter opens the gate.
- King Zora, `Npc_Zora_KingZora_child`, Ruto's Letter, with "Loose items" at "Shuffled", which puts the letter in a
  chest (see "Loose items"). His schedules from the Water quest's Ready to Step06 start `Get_StoneOfWater`'s
  `Step01_Npc_Zora_KingZora_child_Talk` below his dais, and `IrregularTalk` from his side (on
  `Npc_Zora_KingZora_IrregularTalk`); from Step07, which the letter's show writes, `Step07_Npc_Zora_KingZora_child_Talk`
  (read from `RSDB/Challenge` and his schedules). Below his dais his first talk ends with `StoneOfWater_Talk_18` ("I'm
  sure she will be back before long. Please make yourself at home in the domain until then."), and every later one
  with `StoneOfWater_Talk_04`, which Navi's "Don't you want to show him what you found?" follows for a Link who took
  the game's own letter. From his side, before Step07, he ends with `Talk_100` or `Talk_103`, "If you want to exchange
  words, please address me from the dais below." The box follows those four. A letter shown from his side
  (`StoneOfWater_ShowRutoLetterBySide_00`, `_01`) is not a talk and keeps no box. An adult meets another King Zora,
  frozen and thawed, whose talks never speak of the way, and SoH's logic lets only a child deliver the letter.
- The Gerudo, the Gerudo Pass, with "Gerudo Pass" ticked among the gifts. In such a seed a Link without the pass can
  talk to no Gerudo of the fortress: every guard catches him on sight, the Wasteland's gatekeeper `Npc_Gerudo_006`
  among them, and her schedule gives no talk until the pass (see "Quests"). The catch is one talk in `SageOfSpirit`,
  which each guard's placement starts (`PlayerDiscoveredEventName`): `GerudoFortress_GotoPrison` (`Event393`) for every
  guard but the Proving Grounds' attendant `Npc_Gerudo_004`, whose catch calls `GerudoFortress_GotoPrison_sub`
  (`Event391`). Each call passes the catcher's lines from `Npc_Gerudo_001` by name. Without the pass (`Event99` case 1)
  the catcher says exactly one line in `MaskTalk_FirstTalk`: a worn mask's line, else "You there! What do you think
  you're doing?!" (`FirstAlert`) on the first catch of a save, else an `Alert` line at random. Only the first catch
  goes on to "You trespass upon the fortress of the Gerudo! Into a cell with you!" (`AlertTalkFirst`), since its saved
  flags stay set. Of the masks it asks, ten are a child's (`Armor_Child_*`), which the pouch table lets only a child
  wear (`RSDB/PouchActorInfo`), and only an adult is caught; the eleventh is the adult's goggles
  (`Armor_Adult_GlassTruth`). So the box follows the five plain lines and the goggles' line of each call, 12 lines,
  and every catch says it once, after the catcher's first line; the ten child's-mask lines keep none. A catch of a
  Link with the pass says other lines. Outside the
  fortress, the child's Gerudo at the valley's gate, `Npc_Gerudo_002`, turns a child away as an outsider and asks
  nothing of a pass. Read from the flows of a seed's mod with only "Gerudo Pass" ticked, over every answer to the
  catch's questions; a child is never caught, since no exit loads the fortress for a child.

Seen in the game by an agent, each box whole on two lines after the character's own line, and the way opening as
before: the guard's box after `Talk_42`, then the letter shown and his gate open (run `20261208-171828-frdo`); King
Zora's after `StoneOfWater_Talk_04` at Step04, then the letter shown from the dais, `Dm_Zora_0010` played and the quest
at Step07 (run `20261208-172009-m0cd`); the stairs guard's catch of an adult without the pass, "You there!", the box
in its present words, then "You trespass..." and Link put out by the carpenters' tent (run `20261208-183639-kbf1`); and
with the pass, the gatekeeper's talk with no box and her gate open (run `20261208-172438-vzyl`). Not seen: King Zora's
first talk and his talk from the side, the guard's other two endings, and a later catch.

Who tells what his own places give, and when (read from the flows, the logic modules and the placements):

- The House of Skulltula's cursed children, each in his one line `Talk_00`, which he says to either age. The children
  are numbered the other way round from SoH's actors: `Npc_SkullChild_005` hangs for 10 tokens and `_001` for 50, each
  only while Link holds fewer tokens than his reward asks for (the family's logic module,
  `KakarikoVillage_Common_Level_GatheringTokenGold_01_18ce`). Seen in the game: at 25 tokens three hang, and they name
  30, 40 and 50. A seed that starts with as many tokens as a reward asks for writes no hint about it. Their file holds
  only that line, so their box is read from their father's lines: 54 characters, 3 lines.
- Their father the 100-token reward, once in every way through his talk from the talk that pays the 50-token reward
  until Link holds 100 tokens (read from `GatheringTokenGold`, entry `ReadyTalk_SkullDad`, which his schedule's talk
  calls, over every answer to its questions). The talk that pays the last reward goes on to `Talk_201`, "Hm? What of
  me?", after `Talk_115`, "That was the last of my sons still cursed!", when it pays that reward alone, or after
  `Talk_112` when it pays several in a row, as a first visit with 55 tokens does; so does the first talk of a visit
  after it, past `Talk_200`; a talk right after another picks `Talk_108` and his next-goal line `Talk_27`, which names
  the item in our words, or `Talk_202`, "It would be splendid if you found the time to collect the 100 tokens...", at
  random. A box follows `Talk_201` and `Talk_202`, which he says only in those talks: "Should you ever gather all 100
  tokens, I would gladly give you [item]!" SoH's says it from the first talk. Written only with "100 Gold Skulltulas"
  ticked. Seen in the game by an agent with 60 tokens and the five rewards taken, the first talk of a visit:
  `Talk_200`, `Talk_201`, then the box whole on two lines, then his talk of where tokens are (run
  `20261209-025017-cbf8`).
- The horseback archery sign (`SignboardWood` `GerudoFortress_004`), read from its front, both prizes.
- The Happy Mask Shop's sign (`HrlCity_001`), inside the shop and read from either side, the Forest Stage's two
  prizes. It keeps its rules and adds them in a box before the owner's sign-off. The markup cannot center a line or
  set it right, so its title and "—The Owner" start at the left, and so do the archery sign's two lines.
- Biggoron his place's item, until he has given it. In a seed of "Biggoron Quest" the trade never starts, so his talk
  stays at its first step: `Talk_12` the first time, then `Talk_16` or `Talk_17` at random. Once he has given, his
  talk's first question (`Event30`) asks for his claim and goes on to his talk after the quest (`Event16`): "How ya
  like" and "How's ... treating you?" (`Talk_04`, `Talk_10`), then "Treat it wellll!" or "You can call it ..."
  (`Talk_09`, `Talk_11`), lines that `prize_lines.tsv` names his place's item in. His other lines that name the sword,
  of the trade's middle steps, are never said in such a seed.
- The blue frog the bug game's prize, in each talk before it is won: `Talk_11` before any song, `Talk_12` and `Talk_13`
  after one, `Talk_15` after every one.
- Malon her cow's item, once in every way through each of her adult talks while Mr. Ingo runs the ranch: her own talk
  (`Npc_Hylia_Malon_Adult`, entry `Talk`), her talk after a lost race on another horse (`Action5_Talk`) and her talk
  once Link has won Epona from him (`Get_Epona`, `AfterWonGambleRace_Npc_Hylia_Malon_Adult_Talk`), in a box after the
  line that ends each way, as SoH's says it while Ingo runs the ranch: "If I ran this ranch, I'd build an obstacle
  course, and the best time would win my favorite cow, Elsie, and her toy, [item]! ...But Mr. Ingo would never let
  me." `Talk_50` ends one of her ways there and one at the course, so the box follows a copy of it that only her own
  talk shows (`Event68`). Once Epona is free, her talk at the course (`MiniGame_HorseRace`, entry
  `Ready_Npc_Hylia_Malon_Adult_Talk`, in the `.110` copy the game reads) tells it once in every way, before the first
  record and after it: as the race starts before the record, in its first line `Talk_14`; elsewhere in a box after the
  line that ends each way, in words true on either side of the record, since the cow keeps her item in Link's house
  until he plays for it. A line said only once the course is open, `Talk_05` (the course shut at night) and `Talk_13`
  (the race's start after the record), takes "Whoever holds my course's best time gets my favorite cow, Elsie, and her
  toy, [item]!"; a line the talk also says while Talon is not back, or that asks nothing of the course, takes "Whoever
  wins my favorite cow, Elsie, gets her toy, [item], too!": `Talk_16`, `Talk_42` and `Talk_23`, a copy of `Talk_47`
  shown by `Event137`, which ends her first talk with Talon back, and her lines as she walks the ranch, `Talk_50`,
  `Talk_58`, `Talk_59`, `Talk_60`, `Talk_61` and a copy of her own `Talk_14` shown by `Event450`. Three of her talks
  say none (read from her flows over every answer to their questions): her one-time first talk there with Talon not
  back, which ends with `Talk_21`, a line that with Talon back goes on to lines every later talk ends with; her talk
  while a race runs (`Playing_Npc_Hylia_Malon_Adult_Talk`), whose clock is running and whose start has just said the
  hint; and the Pocket Cucco shown to her (`ShowPocketCocco_Malon_Adult`), an item shown and no talk. The record puts
  the cow in Link's house, which gives the item for Epona's Song. Written only with "Cows" ticked, as SoH's Malon hint
  asks for its cows shuffled. Seen in the game by an agent at the course by day, after the record, Talon back and no
  Epona under Link: `Talk_07`, `Talk_09` answered "Obstacle course!", `Talk_54`, `Talk_42`, then the box whole on two
  lines (run `20261209-032305-go4b`). Not seen: her boxes while Ingo runs the ranch and at the course before the first
  record; an early adult's time stands at 20:00 there, and neither it nor the complete game with the Epona quest put
  back found her by her placement at the ranch's gate (runs `20261209-025142-gnar`, `20261209-025333-rs5f`).

Seen in the game by an agent, each line whole in its boxes and naming the seed's items: the cursed child for 10 tokens;
the father's `Talk_27` with 50 tokens and the five rewards taken, on his second talk, after the first had thanked Link
for his children; the archery sign's two boxes; the mask shop sign's eight; the blue frog's `Talk_11`; and Biggoron's
first talk, `Talk_12` (run `20261207-212516-x8j7`). Not seen yet: Biggoron's talk once he has given, and Malon's
`Talk_14` as the race starts; what was seen of her boxes is under Malon above.

Saria names every place that holds an ocarina, with "Ocarinas" ticked, once in every way through every talk with her,
in a box after its last line or the line every way of its branch says (read from her flows, `Npc_Kokiri_Saria_Child`
and `Npc_Kokiri_Saria_Child_SacredForestMeadow`, over every answer to their questions):

- In Kokiri Forest, standing after her greeting and seated (`Meet_DekuTree_IsAfter_Step01_Exp_Talk` and
  `Npc_Kokiri_Saria_Child_WarpDone_Talk`, both at `Event145`): after `Talk_43` or `Talk_53` once the Deku Tree has
  spoken, `Talk_52` the first time; after `Talk_16`, `Talk_05`, `Talk_19` or `Talk_13`, which end her way to the Deku
  Tree; and while Mido stops Link, after `Talk_41`, which `Talk_34` follows once Mido has let him by, and after
  `Talk_39`, `Talk_25`, `Talk_65`, `Talk_55`, `Talk_49`, `Talk_10`, `Talk_28`, `Talk_32`, `Talk_50`, `Talk_57` or
  `Talk_58`, which end her talk of a sword and a shield. Each is shown by one event, or by two that each end a way
  (`Talk_65`). She opens a talk with `Talk_69`, "Oh! Hi, Link. I was caught up playing my ocarina.", only while she
  sits and plays (`InitTalk_Saria_OcarinaPlaying`), and her talk of a sword and a shield may go on to her way to the
  Deku Tree, which asks that again, so no opening line carries the box.
- After her farewell on the bridge, until Zelda: after `Talk_26` on the first talk of a visit, and after `Talk_61` or
  `Talk_62` on a talk right after another (`Event4`).
- In the Sacred Grove after her lesson: after `Talk_016`, `Talk_013` or `Talk_014`, which end every talk there.
  The box after `Talk_014`, "Maybe you'll think of me when you play your ocarina.", opens with "Speaking of
  ocarinas...".
- Her answer to Saria's Song, played beside her in the Sacred Grove (`PlayOcarina_InFront`, `PlayOcarina_InBack`) or
  anywhere (`Dm_SY_Ocarina_SariaSong`), is no talk and keeps no box: a Link plays it on the ocarina the hint is about.

Her talks ask whether the talk came right after another (`EventQueryIsOnRecentTalkFlag`), a flag the game keeps per
character and does not save. Every talk turns it on as it ends (`InitTalk`), the meadow's start of her lesson turns it
on (`SacredForestMeadow` `Event8`), and nothing clears it but her being made again (Link leaves the scene and comes
back, or the save loads), the Sun's Song or a bed (read in the game's program and flows). The meadow's `Talk_004`, "Hee
hee... I'm surprised to see you here.", opens only a talk with the flag off, so a box after it misses a talk right after
her lesson or after another talk: seen on a stream of 0.12.0, whose box followed it, her lesson played through, then a
talk that said `Talk_007` and no box. Likewise `Talk_69` and `Talk_26` miss a standing Saria, a seated one who is not
playing, and a talk right after another after her farewell.

The box says "an ocarina" and names both places, since the route takes either first (measured over seeds 1 to 200 with
"Ocarinas" ticked: the first ocarina the playthrough uses is the one named the Ocarina of Time in 97). Without
"Ocarinas" her gift is the Fairy Ocarina in its place, and with the Fairy Ocarina at the start no Link lacks one: only
one ocarina is shuffled then, and she says nothing of them. The box is said to a Link who holds one too, and points him
at the other. `Talk_26` names her gift, "that ocarina", which is a prize line with her place shuffled. The meadow's talk
waits for her lesson played through: a start that wrote only the lesson's played flag showed no talk, and once the
lesson was played through her talk opened. Seen in the game by an agent: that, and each box whole on two lines after her
own line and each talk ending as the game's: in the Sacred Grove, her lesson played through, then the talk right after
it, `Talk_007`, "What is this place?" and its answers to `Talk_016`, then the box, and three more talks at once, each
ending with `Talk_016` and the box (run `20261209-014159-d28w`); in Kokiri Forest in a new game, the standing Saria's
`Talk_09`, `Talk_04`, `Talk_06`, `Talk_08` and `Talk_16`, then the box (run `20261209-014628-pekn`); after her farewell,
in her house, `Talk_24` and `Talk_26`, then the box, and at once `Talk_62`, then the box (run `20261209-014847-6jo7`).
Also seen: the seated Saria's `Talk_69`, `Talk_04`, `Talk_06`, `Talk_15` and `Talk_16`, then the box (run
`20261209-025459-57i0`); in the Sacred Grove, the talk right after her lesson answered "See you later.", `Talk_014`,
then the box that opens "Speaking of ocarinas..." whole on three lines, and at once `Talk_025`, "See you later." and
`Talk_013`, then the box (run `20261209-030024-f9m6`). Not seen: the boxes after her other lines.

The Temple of Time's altar tells a child where the three Spiritual Stones lie and the Door of Time's rule, and an adult
where the six medallions lie and the rules of the Rainbow Bridge and Ganon's boss key, as SoH's altar does. Both ages'
altars show one sign, `SignboardWood` `TempleOfTime_000`, through `DoorOfTime` entry `Check_SpiritStoneBase`, and no
event asks the age (read). With hints given the plan sends the sign's camera (`Event172`) on to `Event41`, which asks
`Sequence_IsChildhood` instead of whether Navi has spoken of the altar: a child (case 0) reads the sign (`Event36`),
which says the stones, and an adult (case 1) a copy of it under `TempleOfTime_000_Adult` (`Event35`), which says the
medallions and then ends. Navi's one-time line on the altar, "Is this the altar that Princess Zelda talked about?", no
longer plays: the game reached it only past Step04 of the door's quest with the door not yet open, so the child between
the moat and the opened door loses it, at "Vanilla", "Stones" and "Song only", and it guarded nothing else (read).
Ganon's boss key's rule says where the key lies: with "Shuffled dungeons" leaving Ganon's Castle out, the castle keeps
its chests, so the altar says the key is in its tower whatever "Ganon's boss key" says, as the window's summary does. No
other setting overrides the choices of the other two rules (read). Seen in the game by an agent: both ages read their
text whole, in three and seven boxes. Each reward is named by "Name: place", its place as a hint names an area: a boss's
dungeon by its sentence name, Rauru's place by the game's name for his room, the Chamber of Sages, and in an adult
start, which hands over what that place holds, a reward there as "already yours". A hint about another item that lies
there names nothing, since Link starts with it.

A slot may name a setting instead of a number, as `[[Door of Time]]`: it takes the line of `rule_lines.tsv` for the
seed's choice. That table has one line for every choice of "Door of Time", "Rainbow Bridge" and "Ganon's boss key",
in SoH's markup: SoH's own line where Kaepora's choice keeps SoH's rule, and the game's facts where it does not
("Vanilla" of the door asks for King Dodongo and Barinade, "Vanilla" of the bridge for Bongo Bongo and Twinrova, and
"All dungeons" for all eight).

- `setting`, `choice`: the setting and its choice, by their names in the window.
- `line`: what the altar says of that rule.

Dampé's diary tells where both Progressive Hookshots lie, as SoH's diary names the first one's area, in a box after
its last page, `Talk_03`. Two are placed, and the route may take either first, so it names both, as Saria names both
ocarinas. A seed that starts with the Hookshot places one, and the diary then says nothing of them. The box opens with
`{1:2:}`, as every box of his pages does, and holds 54 characters on 3 lines, the widest of the diary's own lines at
full size. Seen in the game by an agent (run `20261207-211527-7i9l`): an adult read both pages, each naming the chest's
item, and the box after the last page naming both places, every box whole and in the diary's own look.

Ganondorf tells where the Light Arrows lie in his line before the fight, in fewer words than SoH's: "Ha ha ha...
You'll never beat me without the Light Arrows from [place]!" It is the subtitle
`Dm_InsideGanonCastle_BossIn_Text_018_b`, "You will return them at once!", of the timeline that plays when adult Link
opens his boss door. Its clip lasts 137 frames (read from the timeline), and a timeline's subtitle is one box, so the
line takes 49 characters on 3 lines, the widest of that timeline's own subtitles. With the longest place name it is 90
characters on two lines. The timeline is a scene the player may skip, so the hint is written only when "Skip" leaves
"Player skippable scenes" out. SoH's Ganondorf jokes to a Link who holds the arrows; a timeline asks nothing, so one
line serves both. Seen in the game by an agent with the line naming the Gerudo Proving Grounds (pictures every quarter
second, run `20261207-231959-sggo`): whole in one box on two lines, the item and the place in the key-word color, on
screen for 1.76 to 2.26 seconds. SoH's longer words, "...by reflecting my lightning bolts and unleashing the arrows
from...", took three lines and the same time in an earlier run (`20261207-200130-b0t9`, measured from its pictures),
so the clip sets how long the line shows, not its length: 137 frames are 2.28 seconds at 60 a second (inferred).

Sheik in the Temple of Time names what the moat gives, both its places, as SoH's Ocarina of Time hint does, in a box
after each of his eleven talks (`Talk_00` to `Talk_03`, `Talk_100` to `Talk_106`). Every way through his talk says
exactly one of them, and none ends in a choice (read from his flow, `Npc_Hylia_Sheik_Adult`). He stands there from
adult Link's first visit until the Prelude of Light's lesson (`Logic/Market_Adult_Prefab_7f43`, on
`Market_Adult_GetLightPrelude`). With "Door of Time" at "Vanilla" or "Stones" the door opens only once the moat's
scene has handed over both places, so the hint is written only at "Song only" or "Open". He says it on after the
moat is taken, in words that stay true. A place of the two that the seed keeps names its own item, so with
"Ocarinas" unticked he names the Ocarina of Time. The Prelude's lesson can play before a player reaches him (it starts
as a Link who holds the Forest Medallion walks to the pedestal), so his two places are not kept from the stones, and a
seed loses no hint when he is gone. Seen in the game by an agent with a prototype: `Talk_00` in its four boxes, then the
box whole in three lines, and the talk ended.

`shops.tsv` has a row for each of SoH's 64 shop locations, by shop and then by item number. Each row is one slot of a
remake shop. With "Shop goods" at "Four per shop shuffled", items 5 to 8 of each shop are shuffled, the four that SoH's
shopsanity takes at that count. Each shuffled slot adds a Red Rupee to the pool and takes one of SoH's cheap balanced
prices, 0 to 95 rupees. Every other slot sells goods from SoH's list in `kept_goods.tsv` (below), and at "Goods shuffled
among the shops" every slot does.

- `location`: the SoH location, by SoH's English name for it.
- `number`: the location's item number in its shop, 1 to 8, as SoH numbers them.
- `slot`: the slot's index, 0 to 7, in each shopkeeper's goods list.
- `shopkeepers`: each shopkeeper actor that sells the slot, with the goods list in its pack, as `actor:goods list`,
  comma separated. Each pack holds its own copy of the list, so the patcher edits each. Each shopkeeper counts its own
  sales, so each one's copy of a shuffled slot is released only while no other shopkeeper's count of the slot is above
  0: the slot sells its item once, whichever shopkeeper stands.
- `shelves`: the shelf actor that shows the slot in each scene, as `file:hash`, comma separated.
- `goods`: the goods actor that the game sells in the slot.

Seen in the game:

- A slot sells another goods actor at its own price, once, and stays sold out after a reload.
- A shuffled slot one shopkeeper sold is refused by the shop's others. In the Kokiri Shop the second shopkeeper
  refused the Piece of Heart after the first's sale and after the adult's, and the adult's after the second's: the
  shelf showed none, the slot read "Coming Soon", and each press of A got one of three lines, such as "That display's
  not quite ready yet." In the Goron Shop the adult's slot read "Coming Soon" after the child's sale. The shopkeeper
  who sold it reads "Sold out". The Zora Shop is not seen.
- The shops read a goods entry's release gate, `IsCheckReleaseGameData` and `ReleaseGameData`, and not a sold-out
  gate the patcher writes, `IsCheckSoldOutGameData` and `SoldOutGameData`: a slot gated sold out on a true flag still
  sold.
- A slot sells another shop's goods again and again: the Zora Shop sold a Deku Stick twice to a child who had never
  held one, raising his limit from 0 to 10.
- The Kokiri Shop sold the Goron Tunic at 600 rupees to a child and to an adult, once each.
- The Goron Shop's kept slot sold a child the Deku Shield at 40 rupees, and refused him a second one while he held
  it.
- A Kokiri Shop slot sells from the start once the patcher lifts its gate on meeting the Deku Tree, from the shopkeeper
  who stands until then too.
- A child can buy an adult's item: the Market Bazaar sold him the Silver Gauntlets.
- A slot's quantity sign shows the count of the bundle it sells, and a slot that sells one item or a rupee shows none:
  in the Bombchu Shop the 3 Deku Nuts read x3 and the Ice Arrows and the Blue Rupee had no sign. The shop sold the Ice
  Arrows from the slot whose sign was taken out.

Read from the game's data and not yet seen:

- A day passing leaves a sold slot sold out, since its count's reset type is 0 where the game's is 2.
- The Bombchu Shop's shopkeeper stands only once Link has the Goron Ruby.
- A quantity sign is an actor of its own that the shelf and the shopkeeper link to. The goods tell it to show while
  the slot is on sale and to hide once sold out. With no message it does nothing, so a sign nothing links to would
  show. So the patcher takes a sign out of the scene with every mention of it in the placement file: its links and its
  places in the file's groups. A saved value in the game data list and two records in the scene's baked collision
  still name it, and nothing reads them without the actor.

The Goron Shop and the Zora Shop refuse a child either tunic in the game (seen). Once goods are chosen, the shops'
flow `DisplayShop` compares them with the two tunics by name, and then asks in `Event169` whether Link is a child; on
a child's answer the two shopkeepers refuse him (read). In every mod that question goes on to the flow's next check,
`Event491`, on both answers, so every shop sells a child a tunic as it sells an adult one, as SoH's shops do. The flow
still refuses a tunic Link already holds, with the shopkeeper's line for it (read), as it refuses a shield he holds
(seen).

Both potion shops refuse Blue Fire to a Link who has never had it, twice over (read). Each potion shopkeeper's goods
list shows its slot 4, Blue Fire, sold out until `IsGet.Item_Bottle_BlueFire`. And once Blue Fire is chosen, the shops'
flow asks that record in `Event108`, and on a no the shopkeeper says Blue Fire is sold out (`Event492` to `Event496`).
In every mod that question goes on to its yes, `Event497`, and both shopkeepers' slot 4 is written as a kept slot
(below), which sells its goods with no gate. So a potion shop can be Link's first Blue Fire, as in SoH. The shop still
asks for an empty bottle before it sells any goods that fill one (`Event325`, read), so the logic asks for a bottle at
those purchases too.

The Kokiri Shop's full-stock shopkeeper hands a child a Deku Shield. Once the Deku Tree's quest, `Meet_DekuTree`, is
past Step02, and until Gohma's warp completes `Get_StoneOfForest` or Zelda completes `Goto_HyruleCastle`, his talk in
`Npc_Kokiri_001_Shop_Child` calls its entry `present_DekuSheld`. There `Event45` asks whether a Deku Shield is on Link's
arm. With one it returns at `Event82` to the shop; with none he gives Link a Deku Shield and the talk ends without the
shop (read). He gives one again each time Link comes back with none (seen). In the game Mido lets a child reach the
Great Deku Tree only with a sword and a shield on, so the gift replaces a lost shield in a forest the child cannot leave
before Gohma. In a seed with Kokiri Forest open, Mido stands aside (seen), and the tree's meeting asks only that it has
not played (read). So a child with no shield walks into the gift, and a seed may never send him to Gohma. The logic
counts only a bought Deku Shield, as SoH's does, and the gift would make the Deku Shields a seed places and sells
pointless. In every mod the entry starts at `Event82`, and the shopkeeper opens his shop to a child with or without a
shield and gives nothing. Seen in the game by an agent, at the state the tree's meeting leaves: a child with no shield
talked to him twice, and each time he greeted Link, offered "I'd like to browse.", and gave no shield. With the game's
goods on the shelves, a child with no shield bought the Deku Shield for 40 rupees, and it went on his arm.

A Business Scrub hides the rows Link cannot use yet. A scrub's talk in `Enemy_Scrub_Business_Common` runs
`Unopened_Check` for each row of its menu, and the menu leaves out a row whose flag, `Enemy_Scrub_Business_Unopened01`
to `03`, is set. Once the check finds the row's goods by name, it asks for a Deku Seed bundle (`Event175`, `Event176`)
whether Link has ever had the Fairy Slingshot (`Event180`), and for the Business Scrub Seed (`Event240`) whether he has
ever had one (`Event193`) or bombs (`Event188`); a no sets the flag. It sets the flag for a green potion or a small
magic jar for a Link with no magic, and for a red potion or a bug for one with no bottle. For arrows it asks for the
Fairy Bow. With no Bow, `Event597` and `Event600` make the row a heart or a heart bundle and end the check without
writing the flag, so the row keeps the one an earlier talk left. Any other goods it clears the flag for (`Event213`)
(read). The flags are not saved (read), and they last: seen in the game by agents, two flags a talk left true stayed
true over a warp, and two written true stayed true through both changes of age at the pedestal. A talk leaves the first
two true where it hides both rows: at the well's scrub (below) for a Link with no magic (seen), and at the Lost Woods
scrub that sells a red potion, a green potion and three hearts for a Link with no bottle and no magic (read). The Shadow
Temple's scrub would for a Link with no magic, but no Link gets past its gate without Din's Fire (below). Of the 21
Business Scrubs the game places outside the Dream World, five can show an empty menu (read): the two that sell seeds and
a magic jar, to a child only, the rear one in the Lost Woods grotto by the Sacred Forest Meadow and the center one in
the Lon Lon Ranch grotto; the two that sell a green potion, a magic jar and the Business Scrub Seed, in Bottom of the
Well and the Shadow Temple; and the adult's arrow seller in the Lost Woods grotto, for an adult with no Bow and no magic
after such a talk. The Dream World's scrubs talk through a flow of their own that never runs the check (read). In the
game a child has the slingshot before the bombs that open both seed sellers' grottos (inferred), and a seed can let him
in with bombs and with neither the slingshot nor magic. A child reaches the well's scrub, behind a fake wall off the
room that circles the well, with the Song of Storms and anything that passes the big Skulltula, such as the Kokiri Sword
or Deku Nuts, so a seed can bring him there with no magic, no bombs and no Business Scrub Seed (read). The Shadow
Temple's gate opens only once its torches burn, which takes Din's Fire, so its jar row always shows (read). A menu with
only "See you later." holds the game. Seen in the game by agents, at the Lost Woods scrub with a seed's mod and with
none, at the well's scrub with a mod that kept only the Deku Seed rows, and at the arrow seller for an adult with no Bow
and no magic and the two flags written true by hand: the first time Link leaves, the talk ends; the second time no
farewell comes, the rupee counter stays on screen, and Plus, A and B do nothing, so the player loses what he did since
his last save.

In every mod `Event180` goes on to `Event185`, and `Event193` to `Event247`, on both answers, and `Event597` and
`Event600` go on to `Event213`. So every way through the check writes the row's flag, and none writes it true for seeds
or arrows. Read from the files, no scrub's menu can then be empty. The seed sellers keep their seed rows, the well's and
the Shadow Temple's scrubs their Business Scrub Seed row, and the arrow seller its arrow or heart rows. The two Lost
Woods potion scrubs and the Lon Lon Ranch grotto's other two each sell hearts, nuts or bombs, which the check keeps. The
Dodongo's Cavern, Jabu-Jabu and Lost Woods bug scrubs pick their rows at the talk, and their second row, nuts, sticks or
a bug for a Link with a bottle, is kept. The other nine sell once, with no menu. The scrub `Enemy_Scrub_Business_Seed`
drops its first row on `Unopened01`, which it clears itself, so its menu is never empty; it drops its second row on
`Unopened02`, which it never writes, so that row shows as another talk left it. Seen in the game by agents, for a Link
with no slingshot, no magic and no Business Scrub Seed: at the Lost Woods scrub, a child with bombs got a menu of "10
Deku seeds?" and "30 Deku seeds?", each leave ended, and the pause menu opened after the second. He bought the 10 seeds
for 15 rupees after the scrub's warning that his pouch "can't hold it all", and was left with the small bullet bag and
30 seeds of 30, and no slingshot. At the well's scrub, a child with no bombs got "Business Scrub seed?", bought one for
30 rupees, and each leave ended. At the arrow seller, an adult with no Bow, the two flags written true before the talk,
got "Recovery heart?" and "Three recovery hearts?". The two flags read false at the menu, each leave ended, and the
pause menu opened after the second.

The adult's Zora Shop opens only once the Water Sage's quest is complete, and no edit changes that. Seen in the game: an
adult with Blue Fire found plain ice at the shop's door in the frozen domain, and Blue Fire used on it did nothing and
left the bottle empty. Read from the game's files: the frozen domain places a static ice actor there, `Obj_RedIce_A_03`,
whose pack has no AI, reaction or life, so nothing melts or breaks it (inferred). `Logic/ZoraDomain_Adult_Common_8ac9`
removes it once `SageOfWater_IsCompleted_Exp` holds, through the saved Bool `Npc_Zora_011_IsRedIce`. Nothing else writes
that Bool (measured): the game data list holds it only for its own record and an expression that reads it for the shop's
music, and the program holds neither its name nor its hash. `Logic/ZoraDomain_Adult_Common_1185` makes the adult
shopkeeper on the same expression. The domain an adult sees once the quest is complete, `ZoraDomain_Adult_Alternative`,
has no such ice. The quest goes to Complete as Link leaves the Water Temple (`Dm_SY_BancChange_EscapeDungeon`
`Event41`), after the blue warp past Morpha. The warp asks first and lets Link stay (read), and the logic's only way out
of Morpha's room is the warp. So the logic lets adult Link in once the temple is done, and a child at any time.

The fill keeps dungeon items, the Bow, the Slingshot, the Bomb Bag and Bombchus out of shops. A shop may refuse
arrows, seeds or bombs to a Link without the quiver, the bullet bag or the Goron Ruby, and which of these kinds the
four items fall under is unknown.

`shop_goods.tsv` has a row for each item a shop slot can hold, and the generator fails when it starts if one has no row.
A slot can hold what a shuffled chest or a gift holds, but for the dungeon items and what `KeptFromShops` keeps out,
the token a shuffled Gold Skulltula adds, and the shop filler. Six items are sold as the game's own goods, named in
`goods`. Every other item is sold from a goods actor of its own, which shows the item's own model. The game's own
goods rest the lowest point of their shop pose between 26 mm under their shelf's origin (the Hylian Shield) and 34 mm
over it (the heart), and the patcher raises each shelf so that its item rests on the origin. It also sizes the item as
the game sizes its own goods, whose shop poses shrink some and grow others: an item taller or reaching farther than the
game's goods shrinks to the largest size that fits them, and one smaller than the smallest of them grows toward its
size, by at most the 1.4 the game grows its masks.

- `item`: the remake item.
- `goods`: the game's goods actor that sells the item, or empty for goods of its own.
- `pose`: the pose of the item's model that a shop plays: `Pose_Shop` where its animations have one, else
  `Pose_Common`.
- `bottom` and `top`: the model's lowest and highest points in that pose, over the goods' origin, in millimeters.
- `width`: the model's width along its X axis, across the shelf, in that pose, in millimeters.
- `reach`: how far the model reaches from the upright through that origin, in millimeters.

`python3 -I -B tests/shop_goods.py <game.nup> <item>...` prints the row of each item, and the tables test checks every
row the same way. It reads the model and animation files the item's `ActorInfo` row names, poses the model's bones
with the pose's one frame and skins each vertex to them, and counts only the shapes the item's own bone visibility set
shows. In the bind pose that gives the `ActorInfo` bounds of every item of the table and every goods of the eight
shops, to 0.02 mm, but one. The Business Scrub's seed has its `ActorInfo` bounds posed: `Pose_Common`, with the model
lifted 50 mm, as `Rotate_Obj` lifts its root. On a shelf the goods play `Rotate_Stoped`, which lifts nothing.

That a shop plays `Pose_Shop`, and `Pose_Common` for a model with no `Pose_Shop`, was inferred from where the game's
goods rest: the masks, the Deku Shield and the tunics have no `Pose_Shop`, and in their bind pose the masks and the
Deku Shield would sink into the shelf or lie flat, where in `Pose_Common` they rest on it. Seen in the game, with all 25
items on shelves in the eight shops: each stands on its board at the size the rule gives it, so the game draws goods at
their shelf's `Scale`. The Lens of Truth shows, grown by 1.4. The Hammer leans in its `Pose_Common`, the end of its
handle on the board and its head up in the niche.

`kept_goods.tsv` has a row for each of the game's goods in SoH's list of what a seed keeps on sale, which
`GetMinVanillaShopItems` holds: 64 goods, some of them more than once. The count picks which goods stay on sale: the
first 64 less one for each shuffled slot. They wait in the item pool, and the fill picks their slots, among those the
count leaves, once the dungeon items and the songs hold theirs, so a slot may sell another shop's goods. SoH's fill
picks them first, counting every item of the pool held, the songs too. That is safe in SoH, whose pool always holds the
scales, and with the Silver Scale a child dives out of the Lost Woods without a shield. Here the scales stay at their
minigames unless "Minigames" is ticked. A child in a closed forest learns no song before he leaves it, so with a started
ocarina the one Deku Shield could go to a shop only a warp reaches, and the songs would then have no place he reaches.
SoH's list is not the game's own 64: ten kinds of the game's goods are on it nowhere (10 Deku Seeds, Five Deku Sticks,
the Magic Jar, Half-Full Lon Lon Milk, and six Bombchu packs but 10 and 20), and some goods stand on it more often than
in the game. The generator fails when it starts if one of SoH's goods has no row. The spoiler log names each kept slot's
goods by SoH's name without the price in brackets that SoH tells some apart by, with the price the slot asks.

The patcher writes each kept slot as it writes a shuffled one, but with the goods actor at offset 0 and no limit to its
count, so it sells again and again, and it leaves the game data list as it is. So a kept slot:

- asks the goods' base price. Three of the game's own slots ask less, which a kept slot does not: the Goron Shop's
  Five Bombs at 25 and the Zora Shop's fish at 30, by their slots' offsets, and the Market Bazaar's Hylian Shield, 20
  off once its gate opens.
- loses the slot's gates, as a shuffled slot does: the Kokiri Shop's wait for meeting the Deku Tree, and the sold-out
  gate of the Market Bazaar's item 2, which waits for the Goron Ruby. The shop's own checks by kind still refuse bombs
  before the Goron Ruby, so such a shelf can show goods the shopkeeper does not sell yet.
- shows how many a pack holds only where the game's shelf has a sign. 73 of the 120 shelves have none.

- `item`: the SoH item, by SoH's English name for it.
- `goods`: the remake's goods actor that sells it.
- `price`: what the remake asks for those goods, their `BuyingPrice` in `PouchActorInfo`. A test checks that it is.
  SoH's three Red Potions, at 30, 40 and 50 rupees, are all the remake's one Red Potion at 30, and its two 5 Bombs are
  the remake's one at 35.

`gifts.tsv` has a row for each place in the game's event flows that gives the item of one of 51 SoH locations: the six
House of Skulltula rewards, the heart pieces, bottles and scales that minigames and characters give, the eight prizes
that make a quiver, bullet bag, bomb bag, stick bag or nut bag bigger, five places where the story moves (the scene
after the last carpenter in the Gerudo Fortress, Darunia's dance, his son's talk once an adult stops him rolling, King
Zora's thanks once he is thawed, and Zelda's scene in the Temple of Time), the two eggs, Zelda's Letter, Biggoron's
sword, four Business Scrubs that sell once (the stick bag by the Lost Woods bridge, the nut bag in the Lost Woods
grotto, and a Piece of Heart in a Hyrule Field grotto and in the crater), the gifts of the six Great Fairies, Saria's
gift on the bridge and Zelda's at the moat. Each group ticked in "Gifts" puts its locations in the shuffle. Each adds
its item to the pool, and the plan writes the placed item at each of its places. A location of a group left out keeps
what the game gives, and the plan names none of its places.

- `location`: the SoH location, by SoH's English name for it.
- `flow`: the romfs path of the event flow.
- `event`: the event whose call gives the item, by its name, which no other event of the flow has. A heart scrub's
  sale also names its item in the string `Shop_SelectItemName`, which the program reads for the screen's recovery
  preview, so that event has a row too.
- `param`: the event's string parameter that names the item.
- `gives`: what the call gives in the unmodified game, by its remake name.
- `item`: what the location adds to the pool, by its remake name. Every row of a location names the same item.
- `group`: the group of "Gifts" that shuffles the location, by its name in a seed's settings. Every row of a location
  names the same group. "Shuffled" names Minigames, Characters, House of Skulltula and Story gifts. Every release from
  0.2.0 to 0.5.0 wrote it for 21 places: Characters, House of Skulltula, and Minigames without the six bigger bags.
- `place`: where the place stands, as an `area` of `places.tsv`, when that is not its location's SoH area, and empty
  otherwise. Hints name it there. SoH files the Great Fairy outside Ganon's Castle under Hyrule Castle; her mark stands
  in the scene the game names Ganondorf's Castle, where `skulltulas.tsv` places that scene's skulltula too.
- `cast`: the actor of the flow that shows the location's own item in its scene, which the flow makes by its name, as
  in `rewards.tsv`, and empty for a scene that shows none this way. Every row of a location names the same cast.
- `record`: the saved value that tells the location taken, in the form "A seed's list of checks" gives. Every row of a
  location names the same record. It is empty for a Great Fairy, whose claim in `fountain_claims.tsv` is her record,
  and for Biggoron, whose record is the claim the generator gives him.

Six scenes show their place's own item as their `cast` actor, and a place that holds another item shows that item: the
plan renames the actor to it (`cast_names`), once for each flow of the place and under the actor's own sub-name, as a
reward's scene does. Saria hands it over in her farewell `Dm_Kokiri_0150`, a timeline, with props of its own
(`Dm_Item_Ocarina_Fairy` and her own `Dm_Item_Ocarina_Fairy_Saria`), and the patcher writes no timeline, so the
hand-over still shows an ocarina; `Dm_Kokiri_0155` then binds the cast to Link's left hand, where its window shows it,
and plays nothing on it, so the cast takes the item's hold-up pose there, as a sage's scene's does. Zelda's scene in the
Temple of Time binds it to a locator and plays its `Rotate_GetDemo`; Zelda in the courtyard and Darunia's dance play the
scene's own animation on it, Darunia's bound to his right hand; Biggoron's talk brings it in and takes it offstage.
Zelda's give in the courtyard, the get flow's entry `GetInEvent_Zeldaletter` (`Dm_SY_GetInEvent`), takes her letter
offstage as Link's own is shown, by finding the actor of its name (`Event335`), so the plan renames that actor of the
get flow with her cast. With her cast alone renamed, a letter stood loose in her scene and her cast stayed beside her
during the hold-up (seen). The Lost Woods target binds a bullet bag to a locator and plays the scene's own animation on
it: the medium bag (`Event35`'s branch) to a Link without one, and the large bag (`Event18`'s branch) to a Link who
holds the medium, each an actor of the sub-name `LostWood`, from the query `Event38`. Its `cast` is the medium bag. The
shuffled place gives one item to every Link, so both of the query's cases go to the large bag's branch when it gives the
large bag, and to the medium bag's otherwise (`event_nexts`). A place that gives an item its scene casts keeps its
scene. A place whose gift is started gives junk, and its scene casts the gift, so the junk takes the cast's name. A
place may give a map or a compass named for its dungeon, an actor the mod adds, and its scene casts that copy (not
seen). No flow of the six waits on an animation of the cast, emits a link on it or names it by an actor value, and none
casts an item a seed can place but its `cast` and the place's own item, which the plan never renames to (read, and
checked by `tests/remake_tables_test.py`). Each holds the cast at a point or in a hand framed for its own small gift, so
a much larger item can show cut off, as in the reward scenes (inferred). The ocarinas' packs name no animation (read).
Seen in the game by an agent: Zelda's scene in the Temple of Time with the Ice Arrows, cutscenes skipped, the arrow
above Link in her light under "You got the ice arrow!", and her scene went on; Saria's farewell with a Piece of Heart,
cutscenes played, before the pose, Saria handing over an ocarina and Link then holding the Piece of Heart in its window.
Seen in the game by a player: Biggoron with the Longshot, held up over Link under "You found the Longshot!", and nothing
given when the receipt was shown again; Darunia's dance with the Ocarina of Time, which he held in his hand, the scene
ending and the ocarina given, not the bracelet. Link then held up empty hands under "You found the Ocarina of Time!", as
he did over the Fairy Ocarina from a chest on a mod without this edit: that hold-up is the give's own, and the ocarinas'
packs name no animation (read). The Lost Woods target's scrub showed the Boomerang, and Link held it up under "You found
the Boomerang!", for a Link without the medium bag ("scrub works no issues") and for one holding it ("no issues"). Zelda
in the courtyard, with her cast alone renamed, held out a Piece of Heart and gave it once: "so there is some sort of
issue in that the letter was there in the cutscene and the actors kept running into it otherwise the heart piece
worked".

A scene's `cast` actor is the placed item's own actor only when that actor has no body. The Piece of Heart's has one, a
pickup's sphere that hits only Link. Shown that way in Zelda's courtyard, it stopped him on his way to the window,
unseen; from the same save, with her own letter there, whose body hits only the camera, he walked to the window freely:
"link did not get tripped up when trying to walk to the window this time" (both seen by a player). So where the patcher
applies a `cast_names` row, a gift's or a reward's, for an item whose pack holds a rigid body, it names a copy instead,
`Prop_` and the item's name: the item's name, model, animations, poses and pouch content on the Boomerang's actor, which
has none, one copy for every scene of the seed that shows the item. The hold-up pose that a bound cast takes plays on
the copy, which has the item's poses. Eleven items a seed can place have a body (measured over the packs): both hearts,
whose bodies hit only Link; Zelda's Letter, the two eggs and the Claim Check, whose bodies hit only the camera; the two
tunics, whose bodies hit the ground and objects; and the three magic arrows, whose body names no hit mask. Every other
item is shown by its own actor, so a plan that places none of the eleven makes the mod it made before. Seen in the game
by an agent: Saria's farewell giving a Piece of Heart, cutscenes played, Link holding the copy upright in both hands in
its hold-up pose in the window, and the piece counted once; then Link walked forward, back and on into Kokiri Forest.
Seen in the game by a player: Zelda's courtyard giving a Piece of Heart shown by its copy, from the same save as the
block, asked whether anything stopped or slowed Link at the window or in the courtyard, whether Zelda held out the Piece
of Heart and whether Link held it up alone: "everything worked no issues", the piece counted once. Not seen yet: a copy
in the Great Deku Tree's farewell, and a magic arrow's copy in Zelda's scene in the Temple of Time, where the Ice Arrow
was seen as its own actor.

Three more scenes cast their own gift and keep it. The fishing pond names its two prizes only by actor values,
`DisplayItemActor`, which its entry `HideItem` passes to `NpcCommon:DisplayItemSet` to bring each in and take it
offstage, so no prize of the cast is shown, and the hand-over shows the placed item through the get call that its rows
rewrite (read): there is nothing to fix. A pond that hands over another item is not seen yet. The Ocarina of Time's cast
in `Dm_MelodyGet_Time` is not made by its name (`EventMemberCreateMethod` 4) and carries only two shine links. The
ocarina in the moat is `Obj_Ocarina_Time_A_01`, placed in `HyruleField_Child_Static` and drawn with the Ocarina of
Time's model, and the one Zelda throws in her escape is `Dm_Item_Ocarina_Time` of `Dm_HrlField_0060`, a flow that holds
a timeline (read). Both show the Ocarina of Time whatever the moat gives.

The House of Skulltula's sixth reward, for 100 tokens, comes in the cursed man's thanks once he is human again
(`GatheringTokenGold`, the entry `Reward100`, read). His talk with 100 tokens or more starts it. It gives the five
earlier rewards Link has not taken, each through its own event, then the sixth through `Event215`, which passes
`TakenRewardActor` to `TakenReward_Common_Event_200Rupee`. That entry gives `$TakenRewardActor` by name, through
`GetInEvent_NotTurn_PosCam_InvNPC` once he is human, as he is by then, and through `GetInEvent_NotTurn` before (read).
Only the check for the 100 tokens leads to `Event215`, after the fifth reward's record, and only `Reward100` reaches
that check with 100 tokens: a talk with fewer goes to the earlier rewards, whose checks stop at it (read). After the
sixth reward his thanks write the quest `GatheringTokenGold` Complete, and every later talk asks that and gives a Gold
Rupee of its own (`Event471`), so his reward comes once. No record of its own marks the sixth reward: a game left
between its give and the quest's write would give it again (inferred). "100 Gold Skulltulas" shuffles the place as SoH's
"Shuffle 100 GS Reward" does, which leaves it out of SoH's locations while off. Its item is `TBox_Rupee_Gold`, the
chests' Gold Rupee, which stands on a shop's shelf as the other rupees do (measured). SoH's rule asks for 100 tokens.
While the group shuffles the place, the fill keeps it in reach as it keeps Ganon in reach, so no token lies on it and
none lies behind its own item.

A bag prize or sale gives the bigger of two sizes from one event and the biggest from another: the biggest only to a
Link who already holds the bigger (read from the flows). It adds one size to the pool: the Market and Kakariko
galleries, the bowling alley and the Deku theater add the bigger bag, and the Lost Woods target, horseback archery, the
rolling Goron and the two bag scrubs the biggest. The places of one bag share a group: a kept place gives by what Link
holds and a shuffled one gives one size, so with the theater shuffled and the scrubs kept, a Link who bought from a
scrub first would get the bigger bag twice and never the biggest. A bigger bomb bag is the Bomb Bag to the logic, as
SoH's progressive bag is: in every mod one found first brings the small one and its bombs (below), and the small one is
what the rolling Goron asks for. No rule of SoH's logic reads what the other eight items set: their logic values, and
for the stick and nut bags the inventory slot of sticks or nuts (`logic.cpp:2317`). So a bigger quiver or bullet bag is
no Bow or Slingshot to the logic, as in the game. No shelf has been seen to sell a bag, so the fill keeps them out of
shops as it keeps the Bomb Bag. For a place whose group is left out, the logic counts what SoH's location list says the
place gives, so a row's item must be that, and the list gives the ten places their bags, the 40-token reward its 20
Bombchus, and the scrubs the remake's goods and prices.

Adult Anju gives the Pocket Egg in Kakariko, and Biggoron, on the summit, the Biggoron Sword for the Claim Check, the
game's Biggoron Receipt. "Biggoron Quest" shuffles both places as SoH shuffles them with its adult trade off: the
Claim Check and the sword are items of the pool and the Pocket Egg is not, as SoH's pool has them and its location list
gives Anju's place the Claim Check. Each place holds whatever the seed puts there. The chain's places leave the seed, so
only the pool's Claim Check counts for Biggoron's place, an adult with the receipt as SoH's rule asks. Only Anju's offer
gives a Pocket Egg (read), so a seed with the group ticked has none, and the chain does not start.

- Anju's offer stands while the trade quest is at Ready: her schedule's first entry and her talk ask it (read). Her
  offer asks nothing of the egg.
- Biggoron takes a shown Claim Check at every step of the quest (read). His hand-over asks whether the quest is
  complete, then takes a held Giant's Knife or broken knife, then asks whether 72 game hours have passed since the
  eye-drops scene wrote `GetSwordBigGoron_ElapsedTime`, gives, and writes the quest complete. With the quest complete
  Anju offers nothing, so a receipt shown before her talk would lose her place. A mod that shuffles his place writes no
  step: his hand-over goes on from its last line to the write of his talk flag in his talk after the quest, which now
  records a claim, `Kaepora_Once_14299450766367161284`, and his question at the hand-over whether the quest is complete
  (`Event49`) asks `Kaepora_Once_14299450766367161284_Exp`, an expression of the mod's own that reads the claim. His
  plain talk asks for the quest complete (`Event238`) only past Step10, which no seed of the group reaches (read), so it
  keeps the game's question. Its first question (`Event30`), whether the trade is past the broken sword, asks for his
  claim instead: once he has given, he talks as after the quest (above, with the characters' hints). An expression
  query reads no Bool (read in the program, seen in look DA1). So he gives once, in any order with Anju's talk (seen in
  both orders), as SoH's Biggoron gives once on a flag of its own while its trade never completes.
- His wait's question (`QueryGameDataCheckElapsedTime`) is false while the record is 0. Otherwise it subtracts the
  record from the world clock and passes once the difference reaches 72 × 60 (read in the program). In the game only the
  eye-drops scene writes the record, with the clock's value at that moment, so three days are the clock passing that
  moment by 4,320. The clock counts game minutes (inferred) and is saved as the UInt `0x3f8d9d86`, and a game counts on
  from the saved value (seen: 5000 became 5044). It is the world's clock, not the quest's, and it stood still while a
  child stayed in Kokiri Forest (measured from saves). The mod starts the record at 1, so a receipt found before any
  eye-drops scene gives once the clock reaches 4,321: three game days after a new game begins, SoH's forge time. Only a
  new game takes a start value; a save made before the mod keeps the record at 0, and his wait never ends there (seen).
  A new game under the mod took it: its first save held the record at 1 and the clock at 0 (seen).
- His hand-over takes no knife with the receipt, and the get flow's entry for his sword, which only his hand-over calls,
  no longer waits for the Biggoron Sword to be equipped, a wait that would never end with another item and no Master
  Sword equipped (read).
- Medigoron sells his knife only to a Link who holds no Biggoron Sword (`Npc_Goron_Medigoron_Adult` `Event19`), and the
  mod keeps that refusal. His place is not shuffled, and the logic counts the knife as held by a Link with the sword.
  Seen in a mod that sent his question on to the sale: a Link holding the sword paid 200 rupees for the Giant's Knife,
  which became his equipped weapon but did nothing for him and did not replace the Biggoron Sword.
- The Claim Check and the sword go only to a chest, a gift or a reward's place, as the eggs do. A chest's
  `Item_Sword_Biggoron` gives `Weapon_Sword_Biggoron`, an adult's two-handed sword, through the equipment its pouch row
  names, as a chest's `Item_Sword_Kokiri` gives the Kokiri Sword (read; seen: an adult equipped and swung it, and a
  child holds it but cannot use it, as in the game). No shop row names the sword: the remake has no
  `Shop_Sword_Biggoron`.

Malon gives the Weird Egg at the castle. While "Malon's Egg" shuffles her place, the egg is an item of the pool, and
her place holds whatever the seed puts there:

- Her talk writes Step03 of the castle quest, whatever she gives. The egg's timer in the program runs only for a Link
  whose save says he found the egg, at that step, and hatches it wherever he is (read from the program). Seen: a Weird
  Egg from a chest set its record, and the timer hatched the Chicken on the walk to the castle, around the Market. Both
  hatches seen fit a timer of about 90 seconds: it stood at 90.018 where it hatched the egg and at 78.648 where the area
  did first (inferred from the two saves). Eight areas of the yard behind the gate, where Link sneaks past the guards,
  hold the timer while he stands in one: `HyruleCastle_HatchTimerStopAreaPrefab_8c10` sets
  `HyruleCastle_StopWeirdEggHatchTimer`, which the program asks before the hatch (read). The gate guard's way leads into
  that yard and around the vine area, so a Link who pays him gets the Chicken from the timer once he has left the yard
  (inferred).
- At Step03 an area at the top of the vine climb, by the gossip stone, also hatches the Chicken when Link walks in
  (`Area_73af`, which `HyruleCastle_Prefab_ee1b` watches), for any Link: seen with no egg held. So a mod that shuffles
  her place gives that area a presence on `IsGet.Item_WeirdEgg`, and it stands only for a Link who found the egg. The
  game gives an area of Hyrule Field a presence of that kind, on `IsGet.Item_Hookshot`. Seen: with the presence and no
  egg, two climbs gave no Chicken; an egg from Malon's own hand, inside the grounds, hatched at the top of the climb at
  once.
- So Talon at the castle wakes for a Link who found the egg and talked to Malon, in either order. The gate guard, who
  opens the gate for 10 rupees to a Link whose save says he got the egg, asks for the egg in the rules too.
- The moat's two places, the Ocarina of Time and its song, wait for Zelda met, and the way to Zelda climbs past Talon,
  so a seed that shuffles her place needs the egg early, as a child.
- The egg goes only to a chest, a gift or a reward's place. A chest gave one (seen).

The egg's caption still says who gave it ("Malon gave you this egg").

Zelda gives her letter in the castle courtyard, in `Dm_HrlCastle_0050` `Event59`, through `GetInEvent_Zeldaletter`,
which shows the item's model, opens its window and adds it straight to the pouch (read). While "Zelda's Letter"
shuffles her place, the letter is an item of the pool, and her place holds whatever the seed puts there:

- Her meeting writes `Goto_HyruleCastle` Complete and `DoorOfTime` Step01 in `Goto_HyruleCastle_MeetZelda`, whatever she
  gives, and Impa's lesson follows (read). Only Kakariko's gate guard asks for the letter. Three other flows name it
  only as a scene's prop: her scene, the gate's scene `Dm_Kakariko_0010` and the give `Dm_SY_GetInEvent`. No logic
  module, placement or saved expression names it, and no actor pack but its own and the guard's (measured). So a letter
  found before the courtyard changes nothing there.
- Shown the letter, the guard takes it (`Npc_Hylia_Soldier_003` `Event57`), opens the gate and writes `Get_StoneOfFire`
  DeathMtTrailIn with no step check (`Event152`), whatever gave it (read). His reaction to a shown letter
  (`ShowItemReplaceEventParam` in his pack) stands while `Npc_Hylia_Soldier_003_GateOpen` is false and asks nothing
  else, and his talks ask for the letter at the Fire quest's two steps that Impa's send-off and his first talk write
  (read). Whether he takes a letter shown before Zelda has been met is unseen, so the gate's rule asks for the letter
  and for Zelda met. The masks and the trail beyond the gate follow that rule.
- A letter shown after the Fire quest has moved on sets it back to DeathMtTrailIn, as a late show of the letter from
  Zelda does (the Quests section below). A completed quest takes no write.
- Impa's and Saria's lessons, the moat and the gate wait for Zelda met, whatever her place gives. So with her place
  shuffled, the route names it as it names a boss's place (`scenePlaces` in `fill.cpp`), before each step that waits for
  her, and it keeps the castle from being called foolish. A seed that keeps her letter there keeps SoH's route, which
  names her place where a step waits for the letter.
- The letter goes only to a chest, a gift or a reward's place, as the eggs do.

The pause menu's Items tab has one spot for trade items, `Pa_ItemIcon_23` in
`UI/Pouch/PouchTable/PouchTable.game__ui__PouchTable.bgyml`. Its `Actor` list names 14 items: the 11 adult items in the
chain's order from the Claim Check back to the Pocket Egg, then Zelda's Letter, the Chicken (`Item_AlarmCucco`) and the
Weird Egg. An adult item's entry sets only `IsUsableAdult`, a child item's only `IsUsableChild` (measured). The pick,
`main+0xa6ef20`, walks the list and skips an item Link does not hold. A child takes the first held item that either age
can use, and an adult the first held item an adult can use (read). The Items page's refresh, `main+0xa713b0`, shows an
item of the other age gray, and A on a gray spot assigns nothing (`main+0x33bd5a0`; read, and seen). Each child item is
taken by its use: Talon's wake at the castle takes the Chicken, Kakariko's gate guard the letter, and the hatch the
Weird Egg (read). Biggoron leaves the receipt in the pouch (read). So in the game a child who holds the receipt sees it
in the spot, gray, and cannot use the Chicken, and Talon sleeps on (issue #220). Seen in the game by an agent, with the
list as the game has it: a child with the Chicken and the receipt sees the receipt, and one with the Chicken and the
letter sees the letter.

The same list decides what a spoil takes. When the Odd Mushroom, the Frog or the Eye Drops spoils, the game removes the
first held item of the list, whatever Link's age: `main+0x33a8d30` walks the list from its start, and the timer's own
spoil (`main+0x32aee2c`), the trade quest flow's removes and the area load's (`Sequence/OnLoadBancParam` node 90) all
take its answer (read). Each of them runs only while the step's delivery is held: the flows ask
`SubEvent_GetSwordBigGoron_TimerCountingStep`, which is Step04, Step09 or Step10 with that step's delivery in the pouch,
and the program asks the same in `main+0x924c0` (read). Seen in the game by an agent, with a list that put the child's
items first: an adult at Step04 who held the Odd Mushroom and the Chicken put the sword back and said yes to Navi's
warning about his delivery. The quest went back to Step03_03 and he became a child who held the mushroom; the Chicken
was gone.

Every mod lists the three timed deliveries first, then the Chicken, Zelda's Letter and the Weird Egg, then the other
eight adult items in the game's order, and keeps each entry's fields. At a spoil Link holds a delivery, and it now leads
the list whatever else he holds. In play a child holds no delivery (inferred): the pedestal's flow, which Kaepora does
not edit, runs the timer check `SubEvent_TimerCheck_ToChild`, which removes the delivery or keeps him an adult while its
timer counts (read). So a child's own items are the first he holds. An adult's pick skips the child's items, and he
holds one adult item at a time, so he sees what he sees in the game. The Chicken comes before the letter because Talon
takes it at his wake and the letter shows after it. The other way round, a seed that starts with the letter would hide
the Chicken for good, as the guard never takes a started letter (the section "What a new game starts with" below).
Wherever the logic counts on the letter shown, the Chicken is already gone: it opens the gate for a child only after
Zelda is met (`kakariko.cpp:14`), and a child reaches her only past Talon's wake (`castle_grounds.cpp:105` and `:127`).
Nothing asks for the egg shown, so it comes last. The file keeps its size, 14,412 bytes, and its size table entry
(measured). Seen in the game by an agent, with the mod: the same adult at Step04 said yes at the pedestal, and the child
held the Chicken, which the spot showed in color, and no mushroom; a child with the Chicken and the receipt assigns the
Chicken and wakes Talon with it; a child with the Chicken and the letter wakes Talon, and the game then puts the letter
on his button; an adult with the receipt and the Chicken assigns the receipt; and through the pedestal each way, each
age assigns its own item.

Two limits remain. A child who holds a timed delivery sees it in the spot, gray, as in the game. Only a save built by
hand has shown that state: at Step04 with the mushroom held and no timer counting, "Actually, never mind" at the
pedestal still sent Link back (seen). With the shortcut list sorted by use, an adult who holds a child's item and an
untimed adult item, such as the receipt, gets no trade item in that list: the list keeps an item only when no earlier
entry of its spot is held, then drops an item of the other age (`main+0xa6e0d0`; read, not seen). The Items page still
assigns his item.

Saria gives the Fairy Ocarina on the bridge out of Kokiri Forest, and Zelda the Ocarina of Time in the castle's moat.
While "Ocarinas" shuffles their places, both ocarinas are items of the pool, SoH's two Progressive Ocarinas, and each
place holds whatever the seed puts there. Of the two places that hold an ocarina, the one the plan lists first gives
`Item_Ocarina_Fairy` and the other `Item_Ocarina_Time`, as the hookshots take their names:

- Her request, `KokiriForest_ArriveLostWood` of `Goto_HyruleCastle`, starts as a child walks onto the bridge. It is
  placed in the child's forest alone, and its area goes away once her farewell, `Dm_Kokiri_0150`, has played. The
  request plays the farewell and then `Dm_Kokiri_0155`, whose `Event68` adds the item by `Actor`, with no window, and
  whose `Event77` shows the item's window by `ActorName`. The plan writes the placed item at both. The request then
  writes only `HyruleField_ChangeENV`, a Bool of the field's world settings and placements, and no quest step (read).
  So her place asks for a child, and no other rule waits for her scene.
- The Ocarina of Time lies in the moat only while the Door of Time's quest is at Step04, which Zelda's escape writes.
  Taking it plays `Dm_MelodyGet_Time`. Its entry adds the item in `Event70` by `Actor`, with no window, before the
  scene's cuts, which hold the item's window (`Event229`, by `ActorName`) and Zelda's lesson of the Song of Time, and
  its last call writes Step05. The plan writes the placed item at both events, and the moat and Zelda's hand still
  show the ocarina's model. The altar opens the door to the Song of Time at Step05, so the door's rule asks for her
  scene, an event the moat's place sets whatever it gives, as Malon's place sets her talk.
- "Saria's greeting" starts her talk outside Link's house played, and of the first-visit scenes that every seed starts
  played none is of the castle quest or of the moat (read from the greeting's start values and the generator's list).
  "Player skippable scenes" skips Saria's farewell, a timeline. Her request's skipped branch then fades the screen out
  before `Dm_Kokiri_0155`, a flowchart the skip never ends, whose fade-in answers only its own fade-out (read). So her
  gift scene runs on a black screen (inferred). `Dm_MelodyGet_Time` is a flowchart with no skip window, and the skip
  does not end it (read).
- The ocarinas go only to a chest, a gift or a reward's place, as the eggs do. No shelf, Gold Skulltula or loose spot
  has been seen to give an ocarina.
- A seed that starts with the Fairy Ocarina leaves Saria's out of the pool, with a Red Rupee in its stead, keeps the
  Ocarina of Time, and her place stays in the shuffle, as SoH's pool does with its ocarinas shuffled.

Seen in the game with no mod: a Fairy Ocarina held with the Ocarina of Time owned, and the Fairy Ocarina alone, each
opened the Door of Time to the Song of Time at its quest's Step05. Impa taught Zelda's Lullaby to a Link with no
ocarina, who mimed the notes, and a Fairy Ocarina given afterwards played the song. So the Door of Time asks for the
Song of Time on either ocarina once Zelda's scene at the moat has moved its quest to Step05, whatever the moat gives.
Malon's place and the windmill man's ask for an ocarina, and no other lesson's place asks for one.

Seen in the game with "Ocarinas" ticked:

- A chest gave the Fairy Ocarina, and it came out and played, and the window showed the item's own line.
- Saria gave the seed's item on the bridge with her scenes played. With "Player skippable scenes" ticked the item came
  with no window on screen.
- At the moat, a child who held the Ocarina of Time got the place's item, a Heart Container (six hearts from five),
  then the Song of Time, and the quest moved to Step05. The altar then opened the door, and the first pull made him an
  adult.
- At the moat, a Link with no ocarina owned or held learned the Song of Time, and the quest moved to Step05.
- An adult who owned both ocarinas and held the Fairy Ocarina played a warp song and arrived.

Not yet seen: the moat with "Player skippable scenes" ticked, an ocarina from a reward's place, and Malon's and the
windmill man's lessons with no ocarina.

The game builds the two ocarinas, the pieces Link plays, on no item base. Of the 97 items a seed places, they alone name
no `$parent`, and their own parts make each an accessory with the event AI `Common`, no level-of-detail part and the
calc order `After` (read). With the game's own packs, a chest's raise and a gift's hold-up of either show Link's hands
empty under the item's line (seen at Mido's chest, at Darunia's gift and at the House of Skulltula's first reward).

The generator names in the plan, as `moved_ocarinas`, each ocarina a seed hands over at a place other than the game's
own gift of it: Saria's for the Fairy Ocarina, the moat for the Ocarina of Time (`remake/gifts.tsv`). A start is no
place, so a seed that only starts with an ocarina names none. The patcher builds each named ocarina on
`Item_EventObject_Base`, the base the game builds the Goron's Bracelet on, an item Link also wears, and carries the base
and the members it names from the bracelet's pack:

- The ocarina keeps its own name, model, pouch content, parameters, links, accessory part and capture part. The base
  gives its event AI, level-of-detail part, model binding, physics part and system setting.
- The pack holds only what its actor names, as the game's packs do: five members of the game's pack go (the equipment
  blackboard and its table, the equipment death part, the `Common` event AI's member and its own model binding).
- Its `ActorInfo` row drops `CalcPriority` and takes the heaps the patcher gives an actor it builds on another's frame:
  the frame's, or the item's sizes plus half again where larger. That is the bracelet's own, 100,368 bytes of instance
  heap and 12,912 of render heap, where the game gives the ocarinas 52,792 and 52,952, and 7,528 and 7,560.
- The flows and timelines send an ocarina actor four commands: `EventTriggerEmitXLink`, `EventTriggerModelBind`,
  `EventTriggerParticipateEvent` and `EventGoOffstageForUser` (read). Both event AIs take each of them by the same node
  tree, as they take all 35 commands `Common` has (read).

Seen in the game by an agent at Mido's chest, one change to the Ocarina of Time at a time:

- The base's event AI alone, or its level-of-detail part alone: empty hands.
- On the base without the accessory part: the ocarina showed, and Link then played the Fairy Ocarina's model in its
  stead.
- On the base with the accessory and capture parts, the mod's form: the ocarina showed, and Link played it.
- The mod's form with the blackboard, the death or the position part kept as well, one at a time: the ocarina showed
  and played. All three kept on the base with the capture part and no accessory part: the ocarina showed, and Link
  played the Fairy Ocarina's model.
- The ocarina's own actor with no `$parent`, every own part kept but its event AI, model binding and system setting,
  which took the base's, and the base's level-of-detail and physics parts added: the chest showed "Open" and did not
  open; why is unknown.

Seen in the game by an agent with this form for both ocarinas: Mido's top left chest raised the Ocarina of Time and his
top right chest the Fairy Ocarina over Link's raised hands. After each chest Link took that ocarina out, held its model,
played the Prelude of Light and warped to the Temple of Time. Darunia danced to Saria's Song and his gift raised the
Ocarina of Time the same way, and Link then played the Prelude on it and warped.

Seen in the game with the form before the pack lost the five members and took the bracelet's heaps: the House of
Skulltula's first reward raised each ocarina over an adult's hands (by an agent), and a new game started with the Fairy
Ocarina reached control and warped with the Prelude on it (by an agent). At Darunia's a player saw the Ocarina of Time
over Link's raised hands, then took it out and played it ("done everything works"); his autosave holds it given and
equipped, and the bracelet not given.

Not yet seen with a built ocarina: one at a cow, at a song's place left over or at a dungeon reward's place; Saria's
and the moat's scenes; the scarecrow; the lessons; the ending's timeline, which casts the Ocarina of Time; and an adult
playing one.

A Business Scrub that sells once names its item in a call to the one-time sale of `Enemy_Scrub_Business_Common`. The
sale charges the call's price, 40 rupees at the bridge and the grotto and 100 at the field and the crater, adds the item
through `Dm_SY_GetInEvent:GetInEvent_NotTurn_2DShop`, the add a gift's call reaches, and then sets the scrub's own saved
flag, and the scrub is gone for good (seen). Its AI module creates it only while that flag is false. The flow asks
nothing of the item before the sale, and the bridge scrub's two questions of what Link holds only pick which of its
three calls gives (read from the flows and the modules). The field's scrub sells only to child Link, and only once Link
has read the password on the Fairy Thought outside, which only the adult field holds; to an adult its talk says a fairy
bought what it sold (read), though he stands there only until his sale, so those lines name no item. An adult buys at
the bridge, from the Lost Woods' copy of the scrub (seen). The sale is talk, which nothing under "Skip" skips.

A location with two or three rows gives its item from that many events of one flow, such as the frogs' game on a first
try and on a retry, and both give the placed item. Dampé's tour names the `.110` copy of its flow, the copy the game
reads: with the two copies saying different lines, Dampé said the `.110` copy's. After the 20-token reward the house
opens the Stone of Agony's guide whatever the reward gave, so the plan also points that question at the flag the guide
sets once shown, and the guide does not open there. The flow asks that flag once more after the 100-token reward, and
the guide opens then, as no earlier talk has set it (read from the flow).

Seen in the game:

- One talk in the House of Skulltula hands over all five rewards, each another item. One such talk gave the Giant's
  Wallet, the Golden Scale, the Adult's Wallet, the Silver Scale and a Red Rupee; another gave four Empty Bottles, and
  Ruto's Letter then went into a fifth bottle.
- The man on the roof, the lab's dive and the Skull Kid give another item. The lab's dive gave the Boomerang to a child
  and to an adult. Three more gifts give through the Skull Kid's call.
- Dampé's tour showed the Piece of Heart's model in the hole, and taking it gave the seed's Blue Rupee and no Piece of
  Heart.
- The Big Poe buyer's first prize sale gave the Iron Boots and the next sale only rupees. Horseback archery gave the
  Megaton Hammer for 770 points. The frogs' game gave the Boomerang when won on the retry.
- A chest gives Lon Lon Milk to a Link with no bottle, the Echo Gem, the Giant's Wallet and the Silver Scale.
- The Lost Woods target's scrub gave a placed Boomerang. He held the seed bag's model while the Boomerang's own get
  scene played, and the Boomerang was kept after a reload. The rolling Goron gave a placed Boomerang, and his scene
  played out. The other six bag prizes hand over through the same entries as gifts seen above (read from the flows).
- With the vine area as the game has it, Malon gave the Bomb Bag, and the Chicken hatched at the top of the climb with
  no egg held and woke Talon. For a Link with no record of the egg no way to Talon passes that area, as the gate guard
  opens his gate only for one with the record.
- With the vine area's presence, Malon gave another item and two climbs with no egg gave no Chicken. A Weird Egg from
  Mido's chest set its record, and the timer hatched the Chicken around the Market on the walk back, with the area's
  event not played; Talon woke and the castle quest reached Step04. A Weird Egg from Malon's own hand hatched at the top
  of the climb at once, the area's event played; Talon woke.
- Adult Anju gave an Empty Bottle. With no record of the Pocket Egg, no Pocket Cucco came over a couple of days. With
  `IsGet.Item_PocketEgg` set by hand and no egg held, the egg hatched at dawn and the Pocket Cucco woke Talon.
- The bridge's scrub sold a placed Piece of Heart for 40 rupees once, and no scrub stood on either side of the bridge
  afterwards, nor after a load. From the same save it sold a placed Zora's Sapphire, which showed in the menu, and the
  Water quest's step stayed at Ready. The crater's scrub offered a placed Boomerang for 100 rupees under the crater's
  own label, with nothing of a heart in the screen's preview, sold it to a child once and was gone after a load. Each
  sale took its price and set the item's record and the scrub's own flag.

So every way the 29, Malon, adult Anju and the Business Scrubs that sell once hand over their item has given another
item. Read from the game's files and not yet seen: a prize talk may still name the usual prize, and the map may keep a
heart on these places until each is won.

The lost dog's owner gives once a child brings her dog Richard home at night. In the game he waits for
`Npc_Hylia_Soldier_003_GateOpen`, which only Zelda's Letter shown to Kakariko's gate guard sets (read from the game's
files). His quest, `SubEvent_FindRichard`, stays at `NotReady` until the flag holds (`depends_on`). The three lost
Richards of `Logic/HrlMarket_Child_Dog_Prefab_7574` are made only while it holds. `Logic/Market_Child_Prefab_f3a2` takes
away the Richard beside his owner while it holds and `SubEvent_FindRichard_RichardRivival`, which a find sets, is false,
and the two areas in which she chases him while it holds, he has not gone home and a time-range node, 10:00 to 19:00,
holds. That node's tested hour is not wired to the clock, while the same kind of node for an interest spot in the module
is (read); what the unwired node yields is unknown. Every mod takes the dependence away from the quest's row of
`RSDB/Challenge`, as 40 of its 45 rows have none, and makes both modules read `HyruleField_ArriveEntrance`, which every
seed starts true ("What a new game starts with"). Each module names the flag once, and the new name is shorter, so each
file keeps its size. The Happy Mask Shop's keeper, its door and the child outside it still follow the flag. So the
logic's rule for the place is SoH's: a child at night. Seen in the game with the flag at 0 and the letter never shown:
at night the quest read Ready and her house stood empty, while with the row and the modules as the game has them she
stood in it; from 19:00 she stands at her night anchor in the square; a Play with the lost Richard the load drew sets
`Market_Npc_Hylia_052_Child_BringRichard`, which held while he followed Link across the Market, and a stray's Play sets
`Market_Npc_Hylia_052_Child_BringDog` instead; with that value written true her talk gave the placed item once and wrote
the quest Complete, before Zelda and after; Kakariko's gate stayed shut; and by day before Zelda the mask shop's door
led into the same shop with and without these edits. The gift after a catch in one run is inferred: the catch and the
gift were seen in separate runs, and her talk asks that one value (read).

A Great Fairy gives her item once Link has paid her offering. On a return visit she asks whether he has got her own
item, and sells it again if not (read from her flow). `fountain_claims.tsv` has a row for each of the six: by `location`
and `flow` as in `gifts.tsv`, the event of her paid path that writes `GreatFairy_AlreadyAppeared` (`paid`), the event
that asks on a return (`question`), and a saved Bool of the mod's own (`claim`), named `Kaepora_Once_` and the lowest
placement hash of her Triforce mark. The plan points both events' `GameDataName` at the Bool and lists it, and the
patcher adds it to the game data list. So she gives the placed item once, whatever it is. With "Great Fairies" left out
of "Gifts" the plan names neither, and the list and the fountains stay the game's. Her paid path writes
`GreatFairy_AlreadyAppeared` after her gift, and no path reaches that write without her `Pay` call; the healing all six
share writes it again, at the summit flow's `Event140` (read from the flows). Nothing reads it: no game file but the six
flows names it, and the program holds neither its name nor its hash as a constant (measured).

Seen in the game, with cutscenes skipped: the castle's Great Fairy gave a placed Boomerang once, took nothing after that
first paid visit and healed Link on every return; she gave a Deku Shield to a Link who held one, and a fourth Piece of
Heart, which added its heart. The summit's gave a placed Boomerang to a Link with a meter and to a Link with none. The
crater's and the one outside Ganon's Castle each gave a placed Boomerang, and her scene ended.
Each save held her claim true and her own item not got. The game took a list grown by one claim, and the list of a whole
seed's mod, with all six claims and the loose spots' keys.

The summit's Great Fairy, the crater's and the one outside Ganon's Castle give through entries of `Dm_SY_GetInEvent` of
their own, `GetInEvent_GreatFairyDin`, `GetInEvent_GreatFairyWisdom` and `GetInEvent_GreatFairyCourge`, which no game
file but her own flow calls (measured). After the hand-over each entry shows the hearts in the middle of her scene,
waits, and plays her blessing's birth: the meter's at the summit for a Link who had none, the doubled meter's at the
crater, and the halved damage's outside Ganon's Castle. Each scene ends in `TriForcePoint`'s `Recover`, which heals
life and magic to the maximum and then waits for the hearts to settle (`EventWaitHeartGaugeStable`, read). Seen in the
game: given a Heart Container or a fourth Piece of Heart while hurt, the summit's gave it and said her farewell, and the
scene never ended; so did the crater's with a Heart Container. Link could not move and no menu opened. That the wait
never ends once a heart is added to hearts shown mid-scene is inferred. The castle's Great Fairy, whose gift calls the
shared `GetInEvent_Demo_NotLookatObjectEntry`, gave a Heart Container to a hurt Link and her scene ended.

A shuffled Great Fairy holds another item than her own, as the fill keeps the fairy items in chests. So with "Great
Fairies" in "Gifts" the plan starts each of the three entries at `Event118`, the first event of the castle's, and each
hands her item over as the castle's does. Seen in the game: the summit's gave a Heart Container to a hurt child and the
crater's to a hurt adult, and each scene ended; the summit's gave Nayru's Love to a child with no meter, no birth
played, and the meter showed full as her farewell ended. With "Great Fairies" left out each gives her own item through
her own entry, as in the game.

The fill keeps the six fairy items, Din's Fire, Farore's Wind, Nayru's Love, the gift of halved damage and the two magic
blessings, in chests, as it keeps Ruto's Letter (`KeptInChests`), but for a spell on a Gold Skulltula (`skulltulas.tsv`,
above). Seen in the game, from chests: Farore's Wind brought the meter, the two magic blessings set their records and
doubled it, and the gift of halved damage set halved damage. The castle's and the crater's blessings stand for SoH's
Progressive Magic Meter, and either found first brings the meter (measured from the program).

`cows.tsv` has a row for each of the game's eight cows, which "Cows" in "Gifts" shuffles: by `location`, the cow's
`actor` in the game, its `placements` (each a scene file, `#` and the placed cow's hash, comma separated), the cow
`flow` and the `entry` of it that the gate heads, the plain cow's `copy` that its placed cows name, if it has one, and
the `age` of the Link its gate gives to: any, child or adult. SoH's two cows in the ranch's tower have no cow in the
remake, and SoH has no place for the cow of the Gerudo Fortress, so it is a place of Kaepora's own, "GF Cow", in the
horseback archery range (`RR_GF_HBA_RANGE`), whose hints name Gerudo Fortress. The stable's two cows stand side by side
on its west wall and face its aisle, and its door is in the east wall, so both stand to the left of the door as Link
comes in. As a player faces them, the northern one, nearer the door, is on the right, so it stands for SoH's "LLR
Stables Right Cow" and the southern one for its "Left" (seen in the game; the doorway's markers in the placements
agree). Each cow adds the filler to the pool, as SoH's pool takes junk for its cows. A cow plays its song event when
Link plays the ocarina by it, and once the song is Epona's moves on to its milk entry, which asks for an empty bottle
and fills it (read from the flows). The plan's gate heads that entry: a question on the cow's claim, `Kaepora_Once_` and
the lowest hash of its placed cows, whose true case goes on to the entry's own events, and otherwise the claim's write
and the hand-over `Dm_SY_GetInEvent:GetInEvent_NotLookatObjectTurnOff` of the placed item, which ends the branch. So the
first Epona's Song gives the item, bottle or not, and every later one milk.

- The house cow, `Animal_Cow_LinkHouse`, has its own song event and milk entry, `PushToBottleMilk_LinkHouse`. It stands
  only in the adult's forest, while `MiniGame_HorseRace_IsNewRecord` holds. Only the obstacle course's flow,
  `MiniGame_HorseRace`, writes it, and the course's quest leaves NotReady only once `Get_Epona` is Complete (its
  `DependFlagName`), so the cow's rule is SoH's `LOGIC_LINKS_COW`, the rule that frees Epona (read).
- The Gerudo Valley cow, `Animal_Cow_GerudoValley`, and the Gerudo Fortress cow, `Animal_Cow_GerudoFortress`, each have
  their own song event, but both songs call the shared `Cow_GiveMilk_gerudo`, and that calls
  `PushToBottleMilk_LinkHouse0`. The valley cow stands only in the child's valley and the fortress cow only for an adult
  (its presence asks `Sequence_IsChildhood` false), so the entry takes a child's gate and an adult's behind one question
  on `Sequence_IsChildhood`, as the game's own flows ask it: a child goes on to the valley cow's claim and an adult to
  the fortress cow's. The fortress cow stands in the shed by the range, and the Gerudo beside it,
  `Npc_Gerudo_003_Adult`, sends Link to the prison (`GerudoFortress_GotoPrison`) until the Gerudo accept him: her
  schedule and her AI ask `SageOfSpirit_IsAfter_Step01_Exp` (read), which a seed where the pass can come first points
  at the pass (see "Quests"). The range's way in asks the same, the Gerudo Pass, so the cow's rule asks an adult with
  Epona's Song and nothing more.
- The other five, `Animal_Cow`, share the one song event and milk entry. Each gets a copy of the plain cow, named
  `Animal_Cow_` and its lowest hash, which its placed cows name, as the house cow is the plain cow's pack with its own
  actor, table and song parameter. The copy's actor takes the valley cow's schedule, whose talk passes on the cow that
  starts it, and its rows in the actor tables are the house cow's. Its song and milk events have the plain events' rows,
  with entry points of its own: its song a copy of the plain song's call that names the copy, and its milk,
  `PushToBottleMilk_` and the hash, a copy of the plain milk's events with the copy speaking the plain cow's lines. The
  game data list keeps a played record of each new event, as it keeps one of each of the game's. A copy has no row of
  its own in the game's tag table, where the plain cow has three tags, two of them about sound, and the timer screen's
  table of events that hide it names no copy's song event, as it names the plain and the house cow's. What either
  changes is unknown.

Each event's row in `RSDB/GameAnalyzedEventInfo` lists the flows it may call, and for 2,312 of the game's 2,319
flowchart events it is exactly the flows the event reaches through its calls (measured). A call outside its row is
assumed to hang the game (not seen). Each entry point of a flowchart also lists the calls its own events reach. A call
into a flow and entry that no listed call names stopped the game when it ran (seen at Dampé's talk after his second
race chest). The patcher writes every entry point's list from its events, in the order the game's files keep it. It
refuses a gate when an event that reaches it reaches a flow its row leaves out, and never adds to a row. Every event
that reaches a cow's milk entry lists every flow the hand-over reaches, and none that reaches the song or the talk does
(read). Seen in the game with a seed's mod with "Cows" ticked:
- In the stable, the two copies side by side each gave their own item once, an Empty Bottle to a Link with none and
  then a Piece of Heart to a Link holding it, and milk after; one song started one cow. The autosave held both claims.
- In the trail's grotto, the copy gave a Blue Rupee once, and to the second song the cow's words for a Link with no
  empty bottle.
- In Link's house, the house cow gave a Purple Rupee once, and its milk lines after.
- At the Gerudo cows' shared entry, seen by an agent with Epona's Song played through the game testing tool: the
  fortress cow gave an adult its Purple Rupee once, and to the second song, with his only bottle holding a fairy, its
  words for a Link with no empty bottle; the valley cow gave a child with no bottle its Empty Bottle once, and milk into
  it to the second song. Each save held its own cow's claim and not the other's.
- Epona's Song from the front room of Impa's house did not reach her cow, and its claim stayed unset. Beside the cow, at
  the back of the house, the song gave a Blue Rupee once and set the claim.

Impa's cow stands behind bars at the back of her house, so the rules count it only from the back
(`RR_KAK_IMPAS_HOUSE_BACK`), where SoH counts it from the front room too. The back opens from the ledge behind the
house. The owl from the top of Death Mountain sets a child down on Impa's roof, an adult's Hookshot takes him up to it,
and from the roof either reaches the back (seen). A child also reaches the ledge by day by gliding there with a cucco
(seen), but the glide is very hard, so the rules do not count it, where SoH's rule for the ledge does. A prototype's
gate, built as the patcher builds it, gave a fourth Piece of Heart, which kept its heart after a reload. Not yet seen:
the Hyrule Field grotto's cow.

With "Player skippable scenes" under "Skip" the skip ends only a fairy's appearance. Her gift comes after that window on
both of her flow's paths, and the summit's gift has no window at all (read from the flows).

Every mod lets each Great Fairy come, and the owl on Death Mountain's summit fly a child down, without Din's Fire,
whatever the seed's settings. In the game the summit's Great Fairy gives Din's Fire, and the others wait for it. A
Triforce mark's ocarina entry, `TriForcePoint` `Sub_PlayOcarinaSequence_FairyFountain`, asks `IsGet.Item_DinFire` in
`Event8` at every fountain but the summit's. Without it the fairy does not come, and Navi says nothing seems to have
happened: once the Fire stone's quest is complete she adds that Darunia told Link to visit the Great Fairy at the summit
first, and before that she says to come back later. The owl's talk asks the same in `Npc_Kaepora_DeathMountainTrail`
`Event4`, and without it he says he will fly Link down once he has the Great Fairy's blessing (read; seen: he would not
fly down a child with a meter and no Din's Fire). In every mod `Event8` goes on to `Event26`, the fairy's appearance,
and `Event4` to `Event18`, his offer, where the game sends a Link who holds Din's Fire. After each fairy the mark's
`Check_Complete` asks for Din's Fire once more, in `Event137`, with the five other fairy items, only to complete the
quest `Meet_GreatFairy` once all six are held. It gates no gift: without them the entry goes on to the autosave. No
other event of the six fountains' flows or their shared entries asks for it: the summit's own `Event78` is her question
whether Link has her item, which her claim answers when "Great Fairies" is ticked. Nor does the owl's schedule, whose
entry on `Npc_Kaepora_DeathMountainTrail_Turn`, set after the summit's fairy, starts the same talk (read).

The flight lands a child on the roof of Impa's house in Kakariko, at `FromMountainTrail`, as SoH's flight does. The
landing starts no first-arrival scene: Kakariko's intro, `Dm_Kakariko_0000`, starts only from the seven ways in from
Hyrule Field, the trail and the graveyard, which name it as their `InitEventName`, and the flight changes the scene
itself, with its own arrival film (read). So a child whose first arrival is the flight sees no banner, and every seed
starts Kakariko visited all the same (see "What a new game starts with"). Seen in the game: a child who had never been
in Kakariko landed on top of Impa's house with no name banner, and could get off the roof on either side, toward the
roof that holds the empty bottle or toward the town.

So each fairy's rule asks for Zelda's Lullaby and the owl's for a child, as SoH's do, and outside Ganon's Castle and at
the Colossus also for the wallet that holds the offering, 500 and 300 rupees. Each fairy's own scene plays something of
its own around her gift. The crater's entry of the get flow, `GetInEvent_GreatFairyWisdom`, plays the meter's doubling
after her own gift and waits for it, through the node that plays the summit's birth, `ExecuteBornMPGauge` with
`IsDouble` set, which ends when its animation reaches its last frame and reads no meter (read from the program). Zora's
Fountain's fairy vanishes Link in Farore's Wind's style and brings him back, each waited (`Dm_FairyFountain_Frore`
`Event159` and `Event165`). The fountain outside Ganon's Castle plays the halved damage's scene on the hearts, which
every Link has, after her own gift. A shuffled fairy at either gives through the castle's entry instead (see the Great
Fairies' gifts above). The castle's and the Colossus's play effects on Link that nothing waits for (read). Seen in the
game, each for a Link with no Din's Fire: the crater's fairy gave a Red Rupee through her own entry to an adult with no
meter, her scene ended, he went on, and his meter stayed 0; Zora's Fountain's gave a Heart Container to a child with no
meter; the castle's gave a Piece of Heart to a child, and a second visit gave nothing more.

The five story places write their quest's step whatever they give: the carpenters' scene moves the Spirit quest to
Step02, Darunia's dance the Fire quest to DodongoCavernOpne, his son's talk the Fire Temple's quest to MoveStatue, which
moves Darunia's statue and opens his door (with the temple finished the engine refuses the write and the quest stays
Complete, seen), King Zora's talk the Water quest to Step05, and Zelda's scene the AllSage
quest to Complete and the Ganon quest to Step01 (read from the flows). The bridge to Ganon's Castle follows the Ganon
quest, so the rules ask for Zelda's scene, not the Light Arrows. The fortress's guards and the archery range follow the
Spirit quest in the game, and the Training Ground's keeper asks for 30 rupees and no card. Where the pass can come apart
from the rescue they follow the pass instead (see "Quests"), so the rules ask for the Gerudo's card, as SoH's do. Of the
game's flows and logic modules, one reads the card: a module that takes two of the fortress's sneak areas away. The
program also reads it, inferred to be for the fortress's key counter on the screen, and a map picture's table picks its
light by it (read).

From Gerudo Valley's entrance the way to the first carpenter's cell, Shiro's, climbs stairs a guard watches. SoH's rules
let anyone from the outskirts into its 1 Torch cell, as on the N64 that door stands before any guard. Here the way asks
what passing a guard asks (`gerudo_fortress.cpp`): a child, the Gerudo Pass, or the Bow or the Hookshot. Seen
in the game by an agent: an adult at the Spirit quest's Step01 with neither was caught on those stairs by day, by night
and after a wait at their foot. A catch plays "You there! What do you think you're doing?!" and a scene in the yard, and
puts him back in Gerudo Valley beside the carpenters' boss with the quest unchanged. The ground to either side of the
stairs ends at a wall and a rock. Not seen: the Bow or the Hookshot taking him past that guard. No place a seed shuffles
goes out of reach for an adult with neither item (measured with `kaepora-reach`): only three carpenters' keys do, which
stay where the game has them. The fill's searches meet the cells later, which moves some seeds' draws.

The Wasteland's gatekeeper, `Npc_Gerudo_006`, opens the gate in her first talk: after "Open the gate!" the gate's scene
plays and `Event63` sets `Gerudo_phantomdesert_gate`, on which `Logic/GerudoFortress_Common_305a` opens the shutter for
an adult. The same branch sets her talked flag (`Event6`) and writes the Spirit quest's Step02 with no test (`Event61`).
Her talk's first question (`Event22`) asks the talked flag, and after it `Event106` asks whether the quest is past
Step03, the walk into the Wasteland. Where Link can hold the pass apart from the rescue, with "Gerudo Pass" ticked or
the pass started, she follows the pass as every Gerudo does in such a seed (see "Quests"): a Link without it meets her
as a guard, who catches him, and she talks only to a Link who holds it, as SoH's gate asks for its card (read).
`Event22` asks `IsGet.Item_Token_Gerudo`, and `Event106` asks
`Kaepora_HaveTalked_Special_Npc_Gerudo_006_Talk_Event8_Exp`, an expression of the mod's own that reads her talked flag,
so she talks to a Link with the pass as after the desert once she has opened the gate, and her talk for a Link who has
not crossed it (`Event0`) goes on to `Event60`, her first talk past its mask question. Her later talk goes on from
"Remember... When you enter the desert" (`Event3`) to `Event45`, "The fact is, the mighty Ganondorf's right hand has yet
to return", past "You've mastered the desert, you say?", which a Link who has not crossed it now reaches. Her talked
flag goes on past her write of Step02, as with the songs shuffled (below): after the rescue the write sets Step02 onto
Step02, and in any other state it would move the quest the wrong way. So with the pass she opens the gate once and
writes no step. With the place left out and no pass started, the rescue hands over the pass, and her talk asks what the
game's does.

Seen in the game, with the rescue's place and the songs shuffled: with the pass and the quest at Step07, her first talk
opened the gate, set both flags and left the quest at Step07. Coming back from the Wasteland, Link walked in through
the open gate. Not yet seen: her later talk's lines.

Seen in the game: the scene after the fourth carpenter gave a placed Zora Tunic, and the Spirit quest then stood at
Step02 with no card held. Walking into the Wasteland at Step02 wrote Step03. With the pass already
found, the rescue played the same and gave its item once, and Link still held one pass. King Zora gives through
horseback archery's call and Zelda through the reward scenes', and each of those has given another item (seen); their
own scenes have not. Zelda's scene still shows the Light Arrows: two of its events pick the fanfare and the sparkle by
the arrows' name, and three more bind the arrows' model, set its detail and turn it (read). Its window names the seed's
item.

In the game King Zora's ice stands only while the Water Sage's quest is not complete, and his thanks come only after the
thaw (read from the placement files and his talk). A Link who finished the Water Temple first would never get what King
Zora hands over: his talk then sends a Link with no Zora Tunic to the Zora shop's keeper, who gives one, whatever King
Zora's place holds. Once that quest is complete an adult sees a domain of its own, `ZoraDomain_Adult_Alternative`, whose
ice has a presence on the quest complete, negated, so it never stands there. Every plan points that presence at the
thaw's played flag, `HavePlayedEvent.SageOfWater_KingZora_IsMelted_Ice`, still negated. Seen in the game: after the
temple, a King Zora never thawed stands in the ice, and Blue Fire thaws him. His scene gives the seed's item, and after
a save and a load the ice is gone and his talk gives nothing. The thaw's request has three inputs: the ice hit by Blue
Fire, the thaw's scene not yet played, and the saved Bool `SageOfWater_KingZora_RedIce` false. That Bool starts false,
and no game file writes it (read). The decoded program holds neither its name nor its hash (measured). Seen in the game,
in the game's own order: a King Zora thawed before the temple stands in no ice after it. The thawed domain's own ice key
stays clear in that order, so the presence alone keeps the ice away (read from the saves). After the temple Link walks
and climbs through Zora's Fountain to the Ice Cavern and fills a bottle with Blue Fire.

Darunia's scene binds a bracelet model to his hand whatever he gives (`Dm_Goron_0030` Events 0, 4, 11, 38 and 74), and
its give, `GetInEvent_Goron`, adds the item it is handed (read). He gives once, at the first Saria's Song after his
first meeting, at any step of the Fire quest (the Quests section below). His son gives through `GetInEvent_NotTurn`,
which does the same, and then moves the statue and opens the door whatever he gives (read). The son gives once, at his
talk at his step or at any later one (the Quests section below).

The Gerudo's card is a key item of the pouch, as the stones are, so it goes to a chest, a gift or a reward's place only.
Every shop sells a child a tunic in every mod (above), so a shuffled slot may hold the Zora Tunic or the Goron Tunic,
sold as the game's own goods at the slot's price. A slot a count leaves may sell the game's own, at 600 rupees
(`kept_goods.tsv`). The Light Arrows may go wherever the Fire and Ice Arrows go. Seen in the game: a chest gave the
pass; a chest, a Gold Skulltula and a loose spot gave the Zora Tunic; a Gold Skulltula and a Kokiri Shop shelf gave the
Light Arrows, the shelf to a child. A seed that starts with either tunic leaves its copy at King Zora's or Darunia's
son's place out of the pool, with a Red Rupee in its stead. The Goron Tunic's other readers are a Gerudo's and Navi's
lines and the shops' sale, which read its ownership and whether Link wears it (read).

The Goron Bracelet may go wherever the gauntlets go, with its row in `shop_goods.tsv`. The pouch add writes its `IsGet`
and the lift level whatever gives it (read from the program), and its other readers are a Goron shopkeeper's lines, an
ownership query in the program and the bomb flower's fruit, which read the same record (read). Each step of strength
includes the bracelet, so a seed that starts with any step leaves Darunia's out of the pool, with a Red Rupee in its
stead, as it leaves each gauntlet's chest copy that step holds.

Lifting asks the lift level. The program's one read of it returns the level capped by the lifter's own grade in
`PlayerLifterParam`: `High` for adult Link and `Low`, the bracelet's grade, for the child (read; that the cap is an age
cap is inferred from the data). A bomb flower's fruit asks `Low` for the lift and the bracelet's record for its pick
prompt (read). Its AI, the common `Obj_BombFlower_Fruit.root.ainb` (nodes 87 to 93) and the cavern mouth fruit's own
root (nodes 32 to 39), branches on `IsGet.Armor_Child_Gauntlet_Goron`. With the record set it leaves the prompt as it
is. With it unset, each update turns the prompt on or off by `QueryBombFruitCanPlayerPickNoGetGoronGauntlet`, code at
`main+0x29C9390`, which reads the fruit's contacts and never the lift level: true with no contact, otherwise true only
when a contact with a body of one kind, no higher than a third of the way up the fruit's box, has a normal more than the
fruit's `DisableAttensionAngle`, 30 degrees, from vertical (read). Which bodies it counts is not read; that it asks
where Link stands, beside the fruit and not on it, is inferred. So a child who holds either pair of gauntlets lifts what
the bracelet lifts, and the rules count either pair as the bracelet wherever they ask for its strength. Seen in the
game, with the record unset: a child holding the Golden Gauntlets and no bracelet, at `High`, picked the bomb flower
above Dodongo's Cavern, and its fruit opened the mouth. Seen in the game by an agent, with the record unset:

- At the same flower, a child holding only the Silver Gauntlets, at `Middle`, did the same from beside it. Standing on
  its leaves he got no "Pick Up" prompt and lifted nothing; why is not settled.
- At the Goron Shop's floor flower, a child holding only the Golden Gauntlets, from either of two sides, and one holding
  only the Silver Gauntlets got "Pick Up", picked the fruit and threw it, and it broke the shop's wall. The game would
  not let him stand on that flower.
- At a flower in Dodongo's Cavern's first room, a child holding only the Golden Gauntlets got "Pick Up", picked the
  fruit, carried it toward the wall to the lobby and threw it, and the wall broke.

A seed that starts with a step of strength starts the level at that step's grade: a new game started with the Silver
Gauntlets held `Middle` in its first autosave (seen), and a child with the start values of a seed started with the
Golden Gauntlets, at `High`, opened the mouth the same way (seen by an agent).

A shop refuses bottle contents to a Link with no empty bottle, and which kind the Empty Bottle and Lon Lon Milk fall
under is unknown, so the fill keeps both bottles out of shops, and 20 Bombchus with the other Bombchus. The scales, the
wallets and the Echo Gem may go to a shop slot, each with its row in `shop_goods.tsv`. The Kokiri Shop sold the
Adult's Wallet and the Silver Scale, and they left a wallet of 500 and a dive depth of 6.0; that build had no shelf
placement, and none of these has been seen on a shelf where `shop_goods.tsv` places it.

A chest that gives the Fairy Bow or the Fairy Slingshot also adds the quiver or the bullet bag and 30 arrows or 30
seeds, from the chest's own AI (`AI/TreasureBox.module.ainb`, read from the files); a chest's Fairy Bow left 30 arrows.
One talk in the House of Skulltula gave the Bomb Bag, the Fairy Bow and the Fairy Slingshot to a Link with none: the
Bomb Bag came with 20 bombs and room for 20, and the Bow and the Slingshot came with no quiver and no bullet bag, so
with room for no arrows or seeds. The Bomb Bag's own row in `RSDB/PouchActorInfo` gives its bombs: for any row that
lists actors to fill, the item's add raises the limit the row names and fills each listed actor to it (read from the
program). So in every mod the Bow's and the Slingshot's rows list what the small quiver's and bullet bag's rows list,
and the container too, which a shop asks for before it sells arrows or seeds (`DisplayShop.bfevfl`, read). The add skips
all of it when Link's limit is already at or above the row's, so a weapon that comes after a bigger quiver or bullet bag
brings neither its container nor ammunition (read from the program). So in every mod each medium and large quiver,
bullet bag, bomb bag, stick bag and nut bag also lists the small one of its kind, after its ammunition: one that comes
first brings the small one. Shops ask for the small quiver or bullet bag before they sell arrows or seeds, and the
rolling Goron for the small Bomb Bag; nothing in the game's files reads the small stick or nut bag (read). Seen in the
game, with the rows changed: a large quiver given to an adult with no Bow brought the small quiver, and the save held 50
arrows and a limit of 50 while the screen showed 0/50 with no Bow. The Bow after it, from a chest and from a gift, left
the 50 arrows and the limit at 50. A bigger quiver given to a Link with the Bow and 17 of 30 arrows left a limit of 40
and 40 arrows, with the Bow and both quivers held. In the same talk, a bigger bomb bag and then the Bomb Bag left 30 of
30 bombs, with both bags held. Seen in the game by an agent, with the weapon rows changed: one talk in the House of
Skulltula gave the Bow and the Slingshot, each with its small container, a limit of 30 and 30 arrows or seeds, and the
Bow shot; a chest's Bow left 30 arrows of 30. That the chest's AI adds the container before the weapon, so that the
weapon's own fill does nothing, is inferred; either order ends the same. The fill may place the Bow, the Slingshot and
the Bomb Bag at a gift, a loose spot or a Gold Skulltula, but for a skulltula with shop goods shuffled (above).

In every mod, bombs bring no bomb bag, as in SoH, which loses bombs found with no bag (`z_parameter.c`). The game's
shared pouch add runs `AI/OneShotSettingBagOnFirstGet.module.ainb` (in `Pack/Actor/PouchSystemActor.pack.zs`) beside
every add it makes. By the name of what the find bundles, the module gives a first find of Deku Seeds, bombs, Deku
Sticks or Deku Nuts, one whose `IsGet` is false, the small bag of its kind. The small bomb bag's and bullet bag's rows
fill it, to 20 bombs and 30 seeds; the small stick bag's and nut bag's rows only give room for 10 and 20, so a first
stick leaves one stick (read; seen in the game: one bought stick gives one stick). Any other find takes its last case,
which does nothing (read from the files). So in the game a chest of five bombs opened by a Link with no bag left the
small bag, room for 20 and 20 bombs (seen in the game by an agent). The mod points the module's case for bombs at its
last case. A chest, a gift, a reward's scene, and a sale at `SimpleShop` or a Business Scrub hand over through the
shared add; a loose spot, a Gold Skulltula's drop and a sale from a shop's shelf go through routines that do not run the
module, so they never brought the bag (read). Seen in the game by an agent, with the module changed: the same chest left
no bag, room for 0 and 0 bombs, and the menu showed the bomb at 0/0; a Link with the bag and 10 of 20 bombs got 15; and
five bombs, then the Bomb Bag, given as two gifts to a Link with no bag, left no bag and 0 bombs after the bombs, and
the bag, room for 20 and 20 bombs after the Bomb Bag. Five Bombchus with no bag also leave a count of 0 (seen in the
game by an agent). The module still gives seeds, sticks and nuts their bags. No seed hands out Deku Seeds, and a shop
sells them only to a Link with the small bullet bag. In every mod a Business Scrub sells them to any Link (above), and
through the shared add a first purchase brings the small bullet bag, filled to 30 (seen in the game by an agent).

In every mod the drop rules, `GameParameter/DropGlobalParam/Default.game__drop__DropGlobalParam.bgyml`, name
`HavePlayedEvent.Dm_Deku_0000` in the Deku Nut's row of `DropUnlockCondition`, in place of
`Get_StoneOfForest_IsAfter_GoInside_Exp`. The name is shorter and its string table stays in order, so the file keeps its
size. Read in the program: an actor whose row names a false value is locked. A pot, grass or a crate draws from
`DropTable_ResourceSupply_00`, whose nut row `ReplaceSetting` swaps for a Green Rupee on its `Unlock` condition, and a
pot before a boss (`Drop_ResourceSupply_BeforeBoss_PotChild` and `_PotChildHeart`, ten in Jabu-Jabu's Belly and one
grass patch in the Deku Tree) passes a locked nut over. In the game the quest goes past GoInside as Link first walks
into the Deku Tree, after the scene there, which every seed starts played (see "What a new game starts with"). SoH's
rules count nuts from pots in nine places and from a small crate in the Spirit Temple from the start (read in
`location_access`). Two rules of the drop stay the game's (read): `ReplaceSetting` also swaps a nut for a Green Rupee
while Link's count of nuts equals his limit, so a Link who has never held a nut, whose limit is 0, gets none from a
pot; and the Deku Baba's nut is a row of kind `Other`, which no rule swaps. Seen in the game by an agent: a child who
had never been in the Deku Tree, at full health, with 10 of 10 sticks, 0 of 20 nuts and no magic, threw a pot before
Jabu-Jabu's boss (`Drop_ResourceSupply_BeforeBoss_PotChild`), and it dropped a Deku Nut; the same throw with the mod of
0.9.1 dropped a recovery heart. In that table the kind Link holds least of wins unless it is locked, and with every
other kind full or locked the heart does (read in the program).

`songs.tsv` has a row for each of SoH's 12 song locations. Each is a scene that teaches a song with the shared lesson in
`Dm_SY_Ocarina`: the teacher plays an example tune, Link plays its notes, and the scene's gift names the song. With
"Songs" at "Shuffled among themselves", the twelve songs go to the twelve places, as SoH's song locations setting puts
them, and each place teaches the song placed there: its lesson takes that song's melody type and line, and its gift
the song.

- `location`: the SoH location, by SoH's English name for it.
- `song`: the song the place teaches in the game, by the remake's name.
- `melody`: that song's melody type. The shared lesson plays the tune and asks for the notes of the type it is given.
  It adds the song of that type to what Link knows only within its own group: types 0 to 5 and 12 in a lesson of the
  other teachers, the six warp songs, types 6 to 11, in Sheik's (read from `Dm_SY_Ocarina`). A lesson that teaches a
  song of the other group adds it by its gift alone.
- `lesson`: the scene's event flow.
- `examples`: the events that call the lesson's example, comma separated. Each passes the melody type and the line
  shown before the tune, as `MessageId`. The Sun's Song has two, for child and adult Link.
- `follows`: the events that call the lesson's notes, comma separated, each with the melody type.
- `line`: the message the examples show, by its file and label. The line goes with the song to the place that teaches
  it.
- `gift`: the flow and event that give the song with its window, as `flow:event`, by `ActorName`. The Sun's Song's
  gift is in a flow of its own.

A seed that starts with a song and shuffles the songs leaves the song out of the pool, and a Red Rupee joins the pool in
its stead, as SoH's pool puts junk in place of a started song. The songs take the other places, and a place they leave
over joins the later fill steps with the gifts, as SoH fills the song location left over with any item. Its lesson is
cut out and its gift hands over the placed item. SoH skips the song lessons in every randomizer seed, so its song
location left over hands over its item with no lesson too (read from SoH's time savers). Each of the twelve gifts calls
`GetPouchContent:GetPouchContentByActorName` with its `ActorName`, the call of the nine reward scenes and of Zelda's
scene in the Temple of Time, which has handed over items other than its own there (seen, above). That call sets the
window to the actor it is given, opens it, adds the actor to the pouch and saves when the actor's row asks. It asks
nothing of what the actor is (read).

`lesson_cuts.tsv` has the cut of each place's lesson: 16 rows, one for most places, two for the windmill and four for
the royal tomb, two for each age. Each row is one edit:

- `location`: the SoH location.
- `flow`: the romfs path of the lesson's flow.
- `kind`: `entry` for an entry point that starts at another event, or `next` for an event that goes on to another.
- `from`: the entry point or the event.
- `to`: the event it starts at or goes on to. Empty ends the branch.

Each lesson's flow starts at its first entry point, which calls the flow's own entry points in turn. The lesson's three
calls into `Dm_SY_Ocarina` (the example, the follow and the silent add) lie in a run of those entry points, with the
teacher's instrument, Link's ocarina poses and the cameras. A cut sends the event before that run on to the event after
it. Where the run shares an entry point with what must stay, the edit is inside that entry point: the windmill's second
row ends the branch that leads into the follow, and the tomb starts its fade out's entry point past the lesson. The
scene still runs as an event, so the game writes its played flag as it ends. Every cut keeps the scene's saved writes,
its calls into other flows and its gift, and reaches no lesson call (read from the game's flows, and checked for every
place by `tests/remake_tables_test.py`). The one question a cut drops is Malon's, which asks whether Link holds the
Ocarina of Time to pick which of his ocarinas shines. No lesson flow holds a window that a skip can take, a timeline or
a movie, so the cutscene skip changes nothing in a cut scene (read). The royal tomb turns the clock to 20:00 or 6:00 in
`GimmickFlow_RoyalFamilyTomb`, between the lesson's scene and its gift's scene `Dm_MelodyGet_Sun_03`, outside the cut
(read).

What keeps a place to one gift was read at three places, and each lies outside the cut. The royal tomb's caller,
`GimmickFlow_RoyalFamilyTomb`, asks `RoyalFamilyTomb_MelodyGet_Clear` at `Event2` and writes it at `Event28`, after the
gift's scene. The windmill man starts his lesson only while its played flag is false, as every seed that shuffles the
songs has him ask (below). The Ice Cavern's lesson follows a chest that opens once. The other places' guards were not
read. At every place seen, the gift came once.

The teacher's lines before the lesson and after the gift stay, so a teacher still announces a song and later speaks of
it as taught.

Seen in the game by a player at Impa, Saria and the moat: the lesson was skipped and no tune played. Impa handed over a
Purple Rupee and her escort followed; the autosave after the escort stood in Hyrule Field with 50 rupees, where the save
began with none. Saria's scene played through. The moat gave the Ocarina of Time and then a Purple Rupee; the autosave
after it held 129 rupees, where the save began with 79, the Ocarina of Time, the scene played, the Door of Time's quest
moved from Step03 to Step05, and the Song of Time still unknown. At the royal tomb as an adult the player's words were
"done no issues": read from the running game afterwards, the rupees stood at 50 where they began at 0 (the Purple
Rupee), the Sun's Song was still unknown, and Link was still an adult. The hour and a second reading of the stone were
as the look's sheet expected, by those words, and were not stated one by one. So the cut is seen at every row of the
table.

Seen in the game by an agent at every place but the moat, the royal tomb as a child only. Each run's seed started all
twelve songs, and its start set the place's own song back to unknown, as that is the song the lesson would add. At each
the talk ran up to the lesson, no lesson's window and no notes to play came, the item came once, the scene's played flag
was set and the place's own song stayed unknown. What follows the lesson still happened. Impa's escort took Link to
Hyrule Field. Malon set her lesson's flag, moved Epona's quest on, and Epona came. The tomb turned the clock to 20:00
and completed its quest. The windmill man's quest moved on. Sheik left each time, and the meeting count rose at five
places; the Kakariko lesson has no count of its own in the game. The crater, the Ice Cavern and the Temple of Time moved
their quests on, and Kakariko's arrival moved the Shadow quest on after the lesson. Impa's, Saria's and Sheik's in the
meadow ran the same with the cutscene skip on and off. Some lines around a cut still speak of a song as taught: Impa's
send-off, Navi's "You did it!" at the tomb, and Sheik's at the crater, the Colossus, Kakariko and the Temple of Time.
Link still holds up his ocarina after Saria's and Malon's gifts, and Sheik still draws his harp at the Colossus.

With "Songs" at "Dungeon rewards", the songs go to SoH's twelve places for its "Dungeon Rewards": the eight bosses'
heart spots, where each boss leaves its Heart Container (`loose_items.tsv`), the Lens of Truth's chest at the bottom of
the well and the last chest of the Gerudo Proving Grounds' maze (`chests.tsv`), and two song places, Sheik in the Ice
Cavern and Impa. As in SoH's fill, the dungeon items' step leaves those twelve to the songs, and the songs take them
next. Every song place is cut by its rows of `lesson_cuts.tsv`, so no lesson plays. The ten that hold an item hand it
over as a place left over does. Impa and the Ice Cavern's Sheik hand over their song through the same gift, which names
it by `ActorName`. With the lesson cut, the gift is the one call that adds the song, as it is today where a Sheik place
teaches a song of the other group (read). A song at a heart spot lies there as a note, and a song in either chest is
raised as one (below). The choice needs "Kokiri Forest" at "Open" or "Closed Deku": Queen Gohma's heart lies in her room
before the blue warp, and the Kokiri at the bridge lets young Link back into a "Closed" forest only once the Forest
stone's quest is complete, which the escape after the blue warp writes (read: `Npc_Kokiri_007_Child`, entry
`Get_StoneOfForest_IsCompleted_Exp_Talk`). It also needs the loose items shuffled and the ten dungeons that hold the
other places ticked, as a kept place keeps the game's item.

Seen in the game by a player, in a seed at "Dungeon rewards". At Impa: "done song came with no lesson only text and it
read correctly song warp worked after escort"; the autosaves after it hold the Prelude of Light and its get event from
the courtyard on, and the last comes after the Prelude's warp. At Queen Gohma's heart spot, which held the Serenade of
Water: "done everything looked and performed correctly", the note lying there and the Serenade's warp; the save holds
the Serenade and the heart's spot taken, and the last stands at Lake Hylia. At Saria, who held a Piece of Heart: "done
piece of heart with no lesson"; the save holds one Piece of Heart, her scene played and Saria's Song unknown. At Sheik
in the Ice Cavern, who held the Nocturne of Shadow, with the cutscene skip off: "done no issues and no lesson warp
worked"; the autosave in the cavern holds the Nocturne and the Water quest past Ready, and the next stands in the
graveyard after the Nocturne's warp. Nothing stuck, repeated or went wrong.

Seen in the game by an agent, in the same seed. Impa's talk ran to "Listen carefully.", then with no tune and no notes
Link learned the Prelude of Light, with its window and its warp line; she went on "Very good. You would do well to
remember this melody.", her escort ended in Hyrule Field with the Door of Time's quest at Step02, and the Prelude, added
to Zelda's Lullaby, which Link knew before her scene, then warped him to the Temple of Time. The same with the cutscene
skip on and off. That a cut scene teaches no song of its own shows elsewhere: in the design's run, all twelve songs were
unknown after Impa's scene cut with a rupee, and the player's saves from the Ice Cavern hold the Nocturne with Sheik's
own Serenade of Water unknown. With the skip on, Sheik in the Ice Cavern ended his lines, and with no harp and no notes
Link learned the Nocturne of Shadow; Sheik left, the meeting count went from 0 to 1, the Water quest went from Ready to
Step04, and the Nocturne then warped Link to the graveyard. Walking onto Queen Gohma's heart spot, Link held up the
Serenade of Water as a note under its line, the room's taken flag was set, and the Serenade then warped him to Lake
Hylia. The maze's last chest gave an adult the Requiem of Spirit. Saria, holding a Piece of Heart, handed it over once
with no lesson and taught no song. A song in the Lens of Truth's chest and at the other seven heart spots is not seen.

With "Songs" at "Anywhere", as SoH's "Anywhere", the songs have no places of their own: the song step is skipped, every
song place is cut by its rows of `lesson_cuts.tsv`, as with "Dungeon rewards", and the songs go where the other items
that open the way go. A place that holds a song hands it over through its gift. A song in a chest is raised as a note,
one at a loose spot or dropped by a Gold Skulltula lies there as a note, one on a shelf stands there as a note (below),
and a gift or a cow holds it up as a note. A gift and a cow make what Link holds up from the given item's own files by
its name (`Player_Event` `EventCreateShowItemFromActorFileName`, which 48 of the 51 gift places and every cow reach,
read), so the patcher writes the note for a song that a gift's text or a cow's gate names, as for one in a chest. A
place that teaches a song hands it over by its lesson's gift, which shows the song's window and holds nothing up, so a
song its gift names gets no note, and the mod of a seed whose songs are shuffled among themselves holds no note. Saria's
gift on the bridge and the moat's add their item and show its window while Link holds the scene's own ocarina, and
Zelda's scene with the Light Arrows and the places where a stone or a medallion is handed over give by the lessons' own
call. The choice needs "Kokiri Forest" at "Open" or "Closed Deku": a warp song found inside a "Closed" forest could
carry young Link out before the Forest stone's quest lets him back over the bridge.

Seen in the game: a song raised from a chest, taken where a boss leaves its Heart Container and bought from a shelf,
each as its note (above and below). A song handed over with no lesson is seen at five song places: by Impa and by Sheik
in the Ice Cavern (above), and with this choice, by a player, at Malon ("done no issues and no lesson warp worked"), at
Saria ("done no issues") and at the royal tomb ("done no issues"). The autosaves after each hold the song it handed over
known (the Prelude of Light, the Prelude, the Serenade of Water) and the place's own song unknown, Saria's scene played
and the tomb's clear flag set, and after Malon's and the tomb's the song had warped Link to the Temple of Time and to
Lake Hylia. The other seven song places hand over through the same path, their cut's rows and their gift's one call;
their cuts were seen handing over an item (above), not a song: by agents at six of them, and by a player at the moat.

Seen in the game by an agent, a song from a Gold Skulltula. The skulltula in the Great Deku Tree's compass room, on its
web, held the Serenade of Water: a blue note hung on the web where it died, the Boomerang brought it back, Link held it
up under "You learned the Serenade of Water!", and the Serenade then warped him to Lake Hylia. The Market guard house
box's held the Minuet of Forest: walking to where it died, Link held up a green note under "You learned the Minuet of
the Forest!", and the Minuet warped him to the Sacred Forest Meadow. Each song was known afterwards, and the token count
did not move. Seen in the game by a player at the guard house: "done I saw a note on the floor and link held up a note
and the warp worked"; the autosave holds the Minuet known, Link in the Sacred Forest Meadow after its warp, and the
token count as before.

Seen in the game by an agent, a song at a gift. The House of Skulltula's first reward, holding the Prelude of Light:
Link held up its yellow note under "You learned the Prelude of Light!" and its warp line, the Prelude was known
afterwards, and a second talk gave no second reward. The Gerudo Valley cow, holding the Minuet of Forest: for Epona's
Song Link held up its green note under "You learned the Minuet of the Forest!", a second Epona's Song gave the cow's
words and no song, and the Minuet warped him to the Sacred Forest Meadow. Saria's gift on the bridge, holding the
Nocturne of Shadow: Link held the scene's own Fairy Ocarina under "You learned the Nocturne of Shadow!" and its warp
line, the scene went on, and afterwards the Nocturne was known and the Fairy Ocarina not given. Malon's gift at the
castle, holding the Prelude of Light, in a mod that held no note for a gift's song: Link held up a green rupee, the
song's own model in the game, the Prelude was known and its warp took him to the Temple of Time.

Every seed that shuffles the songs also changes two scenes. The windmill man starts his lesson while it has not played,
not while Link does not know the Song of Storms. The Bolero's scene marks its own lesson played where it marked the
Bolero known.

And it holds two ways out of the Desert Colossus back, for both ages, as does a seed that starts with the Requiem of
Spirit, and a seed in which the Gerudo Pass can come before the rescue (see "Quests"). With the Requiem learned
elsewhere or started, Link can warp to the Colossus before the fortress, and with the pass he can walk there through
the gate and the desert. The temple's
hand chest, Iron Knuckle and Twinrova move the Spirit quest on with no test of its step, and past Step01 the fortress's
carpenters no longer call for help, no thief comes, and what the rescue gives is lost. So the Spirit Temple's front
entrance stands only once the quest is past Step01, which the rescue's scene writes, and the way into the Wasteland only
once the gatekeeper has set the gate's flag, so that the way back through the desert never ends outside a shut gate.
With the temple open before the desert, the gatekeeper's Step02, which comes before the temple in the game, can come
after it here and would set the quest back. Her talked flag goes on to `Event59`, past her write. The first walk into
the Colossus from the Wasteland writes Step04 with no test after the Colossus's scene (`Dm_SY_BancChangeArrive`
`Event82`), but the Wasteland's two doors play that walk only while the scene's played flag is false, and every seed
starts it true (see "What a new game starts with"), so no seed writes Step04. Nothing reads Step04 exactly, and of the
game's readers only four lines, hers and others', tell Step03 from a later step (`quest_reads.tsv`), so the quest
resting at Step03 after the desert changes only those lines. The rules ask the same: the temple from the Colossus waits
for the rescue, and the Wasteland from the Colossus for the gate.

Seen in the game:

- Impa's lesson with the Minuet of Forest's melody type, line and gift taught the Minuet and not Zelda's Lullaby, also
  to a Link with no ocarina, and her send-off followed.
- The windmill's lesson with Epona's Song taught it to a Link who knew the Song of Storms, and gave no second lesson.
- Sheik's lesson in the crater taught Epona's Song, and the Bolero stayed unknown. No tune played at the end of his
  scene. That none plays for the other songs outside his six is read from the same switch.
- The royal tomb taught the Song of Time, and Zelda's ocarina at the moat taught the Minuet, which then warped Link to
  the Sacred Forest Meadow.
- Malon taught Saria's Song and moved Epona's quest on, and the adult then called Epona with her song and raced Ingo.
- Without the Colossus's presences, an adult who had met the carpenters' boss, warped to the Colossus and walked into
  the Wasteland and back found no thief at the fortress. With both ways standing on `SageOfSpirit_IsAfter_Step02_Exp`,
  shut at Step01, he could enter neither the temple nor the Wasteland, and the first carpenter's thief came.
- With both ways standing on `SageOfSpirit_IsAfter_Step02_Exp`, Malon taught the Requiem of Spirit, and it warped a
  child to the Colossus. Sheik's scene played for him and taught Zelda's Lullaby, the temple's doorway and the way into
  the Wasteland stayed shut, and the Nocturne took him out to the graveyard's ledge. An adult who had met the
  carpenters' boss found the same.
- With the temple's door on `SageOfSpirit_IsAfter_Step01_Exp` and the way into the Wasteland on the gate's flag, an
  adult at Step02 with the gate shut heard Sheik's scene teach the Song of Time, and it left the quest at Step02. An
  invisible wall stood at the way into the Wasteland, he could walk into the Spirit Temple, and the Nocturne warped
  him out. A child at Step02 could not walk into the Wasteland, entered the temple and crawled through the hole in its
  entrance hall, with the quest at Step02 throughout. A child who opened the hand chest at Step02 left the quest at
  Step07.
- An adult at Step07 with the gate open, from a start spot placed by hand at the Colossus, first met a wall at the way
  into the Wasteland. After he turned round, the game took him into the Wasteland as if he had come from the Colossus,
  and from then on he could go either way. Walking into the Colossus from the Wasteland played its scene and left the
  quest at Step07. Seen once; what made the wall is not known.

Read from the game's data and not yet seen teaching another place's song: Sheik's lessons in the forest, the Ice Cavern,
Kakariko and the Temple of Time. Saria's taught the Sun's Song (seen by an agent).

A song raised from a chest shows a note of its own. In the game every song's actor names the green rupee's model,
`Obj_Rupee`, which 25 actors share, so a song held up shows a green rupee, and the game holds no model of a note (read).
For each song a plan places in a chest, at a loose spot, on a shop's shelf or at a Gold Skulltula, the patcher writes
two things:

- `Model/<song>.Obj_Rupee.bfres.zs`, a copy of the rupee's model with an eighth note in place of the rupee. The note's
  120 vertices and 92 triangles take the rupee's place in the model's memory pool. Only the shape's counts, sizes and
  bounds, the place its vertices start in the pool, and the color of the model's one material change. The rupee's
  textures are gray, and the material's parameter `68e131e72bcd91ad` colors them. The file keeps the rupee's size, so
  it takes the rupee's size table entry. The names inside it stay the rupee's: the engine finds a model by its file's
  path.
- The song's pack and its `ActorInfo` row, which name the note by `ModelProjectName`, the song's own name. The row takes
  the note's bounds: its shape's, lifted 0.1985 m by the rupee's bone `Skl_Root`, which its vertices hang on.

The note's texture places: the rupee's textures hold one patch for each of its facets, bright in the middle with a rim
(read). A note whose faces stretched over them showed the patches' rims, so every vertex of the note takes one place,
the middle of the rupee's front face, where all six textures are plain (measured on the textures). Seen by a player in a
playtest: with the faces stretched over the textures, a hex-like pattern of pale lines ran across the note; with every
vertex at the plain place the faces read smooth, with no facet lines, and a thin green edge under the flag read as a
reflection of the surroundings.

At a Gold Skulltula the drop is a copy of the token, which keeps the token's model: Link takes the token and holds the
token up, whatever it gives (seen in a playtest with the Bomb Bag, under "You found a bomb bag!"). So a song there shows
no note until that copy takes its item's model.

Each song takes SoH's color for it, from the song icons of SoH's file select
(`soh/soh/Enhancements/cosmetics/FileSelectMoreInfo.cpp`, lines 201 to 212, at `051e497`), in linear light. SoH's
song tracker icons and time splits give the same twelve colors.

The song's own actor names no animation, as in the game. With the rupee's animation on a song's actor, a chest that held
the song showed no "Open" prompt and stayed shut (seen by an agent, with a prototype); why is not known.

No seed places a song in a chest, at a loose spot, on a shelf or at a Gold Skulltula today: the songs go to the song
places alone, and a place a started song leaves over takes another item (measured over seeds 1 to 50 at the defaults,
with every shuffle on, and starting with two songs).

Seen in the game by an agent, with plans that set the songs by hand:

- A child opened the Kokiri Sword chest, which held the Minuet of Forest, and held up a green note under "You learned
  the Minuet of the Forest!". The Minuet, played on the Fairy Ocarina, offered "Warp to the Sacred Grove?" and landed
  him in the Sacred Forest Meadow.
- An adult opened Dodongo's Cavern's Bomb Bag chest and held up the Serenade of Water as a blue note under its line. The
  Serenade warped him to Lake Hylia.
- Mido's top left chest raised its own Blue Rupee as the game's blue rupee in the same mod.

A copy of a song at a loose spot or on a shelf takes the rupee's animation, and its `ActorInfo` row the rupee's two
animation resources, as the note is built on the rupee's skeleton. A copy reads the song's pack as the mod writes it, so
both carry the same model member. A song's goods stand on their shelf by the bounds in the song's row, since the rupee's
shelf pose, `Pose_Common`, is its bind pose. A song has no row in `shop_goods.tsv`: no shop slot holds a song, and the
generator refuses a row for an item no slot holds.

Seen in the game by an agent, with plans that set the songs by hand:

- The Nocturne of Shadow lay at Gohma's heart spot as a pink note, seen from beside the spot. From behind Link on the
  spot's line it is hidden, as anything lying there is. Walked into, it was taken and held up, turning, under "You
  learned the Nocturne of Shadow!", and the spot's flag went on.
- The Kokiri Shop's eight slots held eight songs, and in a second mod its first four held the other four. Each stood on
  its shelf as its note in its color, and ten of them were shown up close under the keeper's question naming them. The
  Bolero of Fire, bought for 10 rupees, was held up as a red note under its line.
- A Red Rupee at Gohma's heart spot lay there as the game's red rupee.
- Every note takes its song's hue, paler and glossier than SoH's flat color, as the rupee's glassy material shows
  through. Three pairs read close: Epona's Song and the Requiem of Spirit, the Sun's Song and the Prelude of Light,
  Saria's Song and the Minuet of Forest. Their colors in SoH are close too.

Seen in a playtest of four songs in Mido's chests, one on the Kokiri Shop's shelf and one at Gohma's heart spot: each
worked, the glassy finish makes the note stand out, and the three close pairs are told apart by color.

`rewards.tsv` has a row for each place in the game's event flows that hands over a Spiritual Stone or a medallion: the
scenes after the eight bosses, and Rauru's in the Chamber of Sages, SoH's "Gift from Rauru". Its columns are those of
`gifts.tsv` but `group`, and `cast`: the actor of the scene's flow that shows the reward, which the flow makes by its
name. The five sages' scenes are written in their `.110` copies, as Dampé's tour is. Each scene's call gives the item
and moves no quest: the blue warp's chain completes the boss's quest by an event of its own, before or after the scene,
and the scene shows the usual stone or medallion as its `cast` actor (read from the game's flows).

When a place gives another item, its scene shows that item: the plan renames the `cast` actor to the item
(`cast_names`), and the flow makes the item's actor in its place. A row with an empty `cast` keeps its scene's own
model. No flow casts another item a seed can place, so no rename meets a name its flow already has (read, and checked by
`tests/remake_tables_test.py`). The Great Deku Tree's farewell also opens the Key Items screen (`Event52`, reached only
from `Event156`), which says "Kokiri Emerald added to Key Items" whatever the scene gave (seen over the Fire Medallion);
when it gives anything else, its branch ends at `Event156`, before the screen.

The stones' scenes play an animation of their own on the cast, as on the stone. The sages' scenes and Rauru's bind the
cast to a locator and play nothing on it, so the item is drawn from its origin there (read). The Golden Gauntlets, whose
model starts 1.17 m above its origin, came down and were then out of the picture while Link held up his hands (seen,
before the pose). The game's own scenes hold up an item they bind by playing its `Rotate_GetDemo` after the bind, which
turns it in its hold-up pose: Zelda's scene in the Temple of Time (`Dm_TimeTemple_0130`, `Event15`) does so for the
Light Arrows. So when a renamed cast's flow binds it and plays nothing on it, the patcher adds that event after each
bind, with the same parameters. The 74 items a seed can place whose ActorInfo row lists animations each have that pose
in their AS; the 23 that list none, the stones, the medallions, the songs and the ocarinas, have none, are drawn near
their origin, and keep the bind's drawing (measured).

A scene's close-up is framed for its own reward: the stones span about 0.26 m and the medallions 0.37 m (measured, the
actor table's bounds). A larger item runs past its edges. The Light Arrows span 0.68 m, 0.61 m in their hold-up pose; in
the Great Deku Tree's farewell they filled the close-up and were cut off at its right and bottom edges (seen by an
agent), and a player who watched the scene found them not well aligned but passable for now. About 30 items a seed can
place span more than 1.5 times a medallion (measured).

A renamed cast loses the scene's glitter. The scene emits it on the cast by keys of the reward's own effect link user,
such as `Dm_Awake_Forest_Get_Glitter_00` of `Item_Medal_Forest` (read), and the given item's actor has no such user;
most items name no effect link at all (read). Seen by an agent: Phantom Ganon's scene shows the Forest Medallion with
its glitter, and the Light Medallion in its place with none.

The pose does not reach the stones' scenes. Each plays clips of its own on its cast: the cast's `UseEventAS` names the
scene's animation set, which takes the place of the item's (read). The clips move only the cast's `Root` and `Skl_Root`
bones (read), and the bones below keep the model's resting shape, which for most items sits where the stone does. Five
rest far from it: the Iron Boots and the Hover Boots 0.71 m below, the Lens of Truth 0.40 m above, and the Golden and
Silver Gauntlets 0.35 m above, spread 1.6 m wide as they are worn (measured). Shown as themselves in Ruto's scene, each
came down where its rest puts it and was out of the close-up at the hold-up (seen by an agent). A song's actor names no
animation (read), so the clips leave its note where the scene makes it: in King Dodongo's scene the note stayed on
Link's head, with only its top corner at the bottom edge of the hold-up (seen by an agent).

So where a scene plays clips of its own on its cast, the patcher shows these items by a copy. For an item whose model
at rest has the middle of its bounds more than 0.28 m from `Skl_Root`, it names `Held_` and the item's name: the copy a bodied item gets (below), with a model of its own,
`Model/Held_<item>.<model>.bfres.zs`, the size of the item's. That model is the item's with only its bones' rest values
changed: each bone under `Skl_Root` takes the item's hold-up pose (`Pose_GetDemo`, or else `Pose_Common`, which
`Rotate_GetDemo` plays; read, the order between the two inferred), and each bone that hangs on `Skl_Root` takes its place
in the pose about the model's origin. The vertices and the inverse bind matrices the game skins with stay the item's, so
the clips draw the item as its hold-up does, where the stone would be. The 0.28 m is half the height the close-up shows
at the stone: the Blue Rupee, 0.38 m tall, fills 0.69 of it in Ruto's scene (measured). Of the 97 items a seed can
place, the rule gives the five above, and no other item rests within 0.05 m of the line (measured by the patcher and,
from every vertex, by `tests/patch_test.py`). A song is shown there by the bodied items' copy, which is animated as the
rupee its note is drawn on. The copy is chosen per item, so every scene of a place names the same actor. Any other item
in such a scene is shown as it is in every other scene: by its own actor, or by a `Prop_` copy when it has a body. Seen
in the game by an agent, cutscenes skipped: in Ruto's scene each of the five came down onto Link's raised hands and was
in the close-up through "You found ...", the gauntlets and the boots filling it, and the Sun's Song's note came down and
stood in it through its window; in King Dodongo's scene the Golden Gauntlets did the same. Each item was given and the
scene's own stone not, the scene ended, and Link could move.

Three gifts' scenes play clips of their own on their cast too, and take the same copies: Darunia's bracelet, Zelda's
letter and the Lost Woods target's bag (read). None is seen with a copy, and two play clips that hold a scale on a root
bone (Zelda's letter `Root` at 0.7, the target `Skl_Root` at 0.234, read), which a held copy may not follow (inferred);
they are to be tested in the game. Zelda's scene in the Temple of Time plays the item's own `Rotate_GetDemo` on its cast
and names no animation set of its own, so it keeps the item's own actor.

With the Golden Gauntlets, Ruto's scene and King Dodongo's turn the picture black from the first line after the hold-up
until Link can move (seen by an agent). It is the give, not the cast: Ruto's scene showing its own Zora Sapphire while
giving the gauntlets went black the same way, the copy that shows the gauntlets in the close-up did not clear it, and
that copy shown while the scene gave a Blue Rupee left Ruto in view (seen by an agent). Given to a child from Mido's
chest, with no scene, the gauntlets turn the picture black for about a second as the window closes, where the Silver
Gauntlets from the same chest do not (seen by an agent). The Silver Gauntlets, the boots, the Lens and a song left Ruto
in view, and a sage's scene giving the Golden Gauntlets to adult Link stayed lit (seen by an agent). Why a child given
the Golden Gauntlets loses the picture is unknown. Their window gives a child the adult's line ("You can feel power
coursing through your arms ..."), where the Silver Gauntlets' gives a child its own ("They're too big for a kid ...")
(seen by an agent), so the game may have no child's path for this give (inferred). Whether an ocarina shows in a stone's
scene is unseen.

A Piece of Heart and a Heart Container have a body that hits only Link (read from their packs), so a scene shows either
through a copy that has none, as a gift's scene does (`gifts.tsv`'s `cast`, above).

Seen in the game by an agent, each scene ending, its own reward not given, and the item named in its window:
- Cutscenes skipped, before the pose: King Dodongo's scene with the Longshot and with the Zora Sapphire, Barinade's with
  a Blue Rupee and with the Fire Medallion, Phantom Ganon's with the Golden Gauntlets and with the Light Medallion, each
  item coming down where the scene's own reward does; the Great Deku Tree's farewell with the Light Arrows, ending with
  no Key Items screen.
- With the pose: Phantom Ganon's scene with the Lens of Truth and Rauru's with the Silver Gauntlets, cutscenes skipped,
  and Phantom Ganon's with the Golden Gauntlets, cutscenes played, each held above Link's hands through the hold-up, and
  the item's own value set after the scene.
- Ruto's scene with the Ocarina of Time and with the Golden Gauntlets, as above, each item's value set after the scene;
  after the gauntlets' scene Link could move in Zora's Fountain and open the pause menu.
- Cutscenes played: King Dodongo's scene with the Longshot, its value set after the scene, and Link then able to move on
  Death Mountain Trail and open the pause menu.

Seen by a player: the Great Deku Tree's farewell with the Light Arrows, not well aligned in the close-up but passable
for now, with no Key Items screen; the autosave after it has Link in Kokiri Forest with the Light Arrows and the Forest
stone's quest Complete.

With "Dungeon rewards" at "Shuffled" the nine join the shuffle, each written as a gift is, and the nine rewards join the
pool. A dungeon left out of "Shuffled dungeons" keeps its boss's reward. Seen in the game by an agent: a chest gave the
Kokiri Emerald, the Forest Medallion and the Zora Sapphire, each with its model, Link's hold-up pose and its named
window. A stone's pack names `AS/Dummy`, no file, and a medallion's `AS/DemoDummy`, which only cutscene props share, and
a medallion's pack has no sound link (read from the files); none of that showed in the chest's give. A gift raises an
item with the same pose (`Dm_SY_GetInEvent`, read), so a reward at a gift is inferred. No shop slot, Gold Skulltula or
loose spot has been seen to give one, so the fill places the rewards before those join it (`KeptInChestsAndCalls`). A
reward opens nothing in the remake, so it is no major item: no hint names one as an item to find, and none keeps its
area from being called foolish. The place after a boss, or Rauru's, keeps its area from being foolish whatever it holds.

An arrival event made of instant actions alone leaves the loading screen up for good while the game runs on under it
(seen in the game outside Ganon's Castle and at Hyrule Castle).

"Player skippable scenes" can empty an arrival event. Its program patch confirms a skip on the frame a scene allows
one. The runner of a flowchart or a timeline allows it only while the skip's fade screen is idle, and a movie's runner
allows it with no such test (read in the program, `0x3B43244`). Volvagia's first warp lands Link in adult Kakariko on
`Dm_SY_BancChange_EscapeDungeon` `FireTemple_SageOfFire_Kakariko`: a preload of the Chamber of Sages, a participate,
the movie `Dm_Kakariko_0025`, and the change to the Chamber. Only the movie takes time. Seen in the game with the
0.9.1 mod of a player's seed: the movie's played flag was written, the loading screen stayed up for good, and the
autosave reloaded in Volvagia's room. With the box unchecked, the movie played and the chain reached the crater. So with
the box checked a mod gives the movie's component list the skip setting of the game's opening movie,
`SkipSetting/DisableSkip`, as `Dm_Kokiri_0000`'s list has. The list grows from 212 bytes with no component to 336 bytes
with one, the bytes of the game's `Dm_StaffCredit_0005` list. The game's size table entry for each of its 109 component
lists is the list's size rounded up to 32 bytes, plus 5,128, plus 48 for each component, so the mod raises the entry
from 5,352 to 5,528, the entry `Dm_StaffCredit_0005` has. The movie keeps its place in the chain, as its played flag,
`HavePlayedEvent.Dm_Kakariko_0025`, stops adult Death Mountain Trail's falling rocks, brings its birds and changes its
weather (read). Seen in the game by an agent with the seed's fixed mod: Kakariko loaded, the movie played and wrote
its flag, and the chain went on through the Chamber to the crater with `SageOfFire` Complete, the place's item given
and an autosave. A Windows build of Lichii under Proton reached the crater in 4 runs of 4, three with that autosave
and one stopped by its driver's time limit as Link landed, and no log had the write to address 0x10 that a size
table entry too small for its file leaves.
`tests/remake_tables_test.py` takes every event the game starts as Link arrives after a scene change, those an entrance
adds and those a Wallmaster starts, counts each movie a mod with the box checked leaves skippable as instant, and checks
that every way through each event takes time. Without the skip setting, Volvagia's arrival is the only one of 201 entry
points that fails.

`tutorials.tsv` has the saved values that "Tutorial messages" starts a new game with, 60 of them, each as the lesson it
stops leaves it:

- `tutorial`: the lesson or guide screen the value stops.
- `value`: a Bool of the game data list.
- `start`: `true` or `false`.

Most are the marks `ActionGuide_IsEnd.<type>` that the program sets as a guide screen opens, and that the shared flow
`ActionGuide` asks before it opens one. The others are the guards of the lessons a character or Navi stops Link for (the
girl on the Kokiri Shop's roof, the girl in the shop, Navi's call practice and her Hylian Shield talk), the five Bools
that open a menu page's guide, and the Kokiri Forest prompts that a Bool of their own holds. Two guide screens open with
no check of their mark. Navi's, after the Deku Tree's first scene, never opens: every seed starts that scene played,
and with it `ActionGuide_IsEnd.Navi`, which only her guide sets and Link's call of Navi waits for (see "What a new game
starts with"). For the other the generator sends the event before it on past it: the castle Great Fairy's gift,
`Dm_FairyFountain_Power` `Event141`, ends its branch, past the spin attack's guide.
`tests/remake_tables_test.py` checks that each value is a Bool that a new game starts the other way. Left out (read from
the game's files): the lessons a player asks for (the training ground's, the roll attack sign's, the amiibo guide) and
their seven marks; the prompts that wait only on a quest step, in the Deku Tree and at three places in the forest; the
Market Potion Shop's bottle lesson, which hands over a bottle; and the fishing pond's lesson, whose guards were not
traced.
The quest tables say what the game's files hold about its quests: names and places, with no reading of which way a
scene goes. They are of the files of the game's update package, version 1.1.1, which is what the patcher reads; a file
only the base package holds is not in them. `tests/quests.py` writes them, and `tests/remake_tables_test.py` makes them
again and compares. After a change to that script or to the tests' readers, run
`python3 -I -B tests/quests.py <game.nup> remake`.

The tables do not hold every way a step changes. The game's program asks for a step itself at three places (read from
the program): the trade timer's reset to `SubEvent_GetSwordBigGoron` `Step09_01`, and two moves to the next step in the
routine that hatches an egg. The engine moves a quest on by itself when a `forced_by` step's flag or expression holds.
And it refuses a write onto a quest at `NotReady` or `Complete`.

A quest's step is the saved value `Step_<quest>`, and the game's quest table, `RSDB/Challenge`, gives its steps in the
order every comparison of steps reads. `quest_steps.tsv` has a row for each step of each of the 45 quests, in that
order, from `NotReady` to `Complete`.

- `quest` and `step`: the game's names.
- `depends_on`: on a quest's `NotReady` row, the flag or expression the quest table names as its `DependFlagName`.
- `forced_by`: the flag or expression the quest table names as the step's `ForceProgressGameData`.
- `participants`: the schedules of the characters who take part in the step, each the member
  `Component/AIScheduleParam/<name>.game__component__AIScheduleParam.bgyml` of `Pack/AIScheduleParam.pack.zs`.

`quest_writes.tsv` has a row for each place in the game's files that sets a quest's step, sorted by quest and step: each
event of an event flow that sets one, and each node of a logic graph (AINB) of a kind that does.

- `quest` and `step`: what the place sets. `quest` is empty where the place takes it from the event it carries out,
  and `step` is empty where the place sets the next step or takes it from the event. The scene loader's
  `SeqOneShotResetChallengeStepForTimerStop` names neither.
- `file`: the romfs path. A file inside an actor pack is `<pack>:<file>`. The game's `.110` copies of a flow have rows
  of their own.
- `at`: the event of an event flow, or the index of a node of a logic graph.
- `action`: the game's name for the event's action or the node, with where a node's quest comes from when the node
  does not fix it: `(blackboard <name>)` for a parameter of the actor's blackboard, whose value is in a file of its
  pack, or `(from <node>)` for the node that hands it on.
- `entries`: the flow's entry points that reach the event. The walk follows every next event and every case of a switch.
  It takes a fork's branches and its join as next events, so it shows what can be reached and not the order things play
  in. It follows a call of another entry of the same flow, and steps over a call of an entry that is already open on the
  way.
- `tests`: each switch of the flow that reads the same quest and stands on a way from an entry to the event, with the
  cases of it that lead on toward the event (`Event293:0`). For a node, each node that feeds it, directly or through
  others, and reads the same quest, with the outputs of it that are read (`6:IsEqual`).
- `untested_from`: each entry from which a way reaches the event past none of those switches. With no test, that is
  every entry that reaches it.

`tests` and `untested_from` say where the quest is asked on the way to a write, not what the answer is. They say nothing
of which case the game takes, or of what a case means. In a switch on a yes-or-no question, case 0 is the true one: in
963 of the 964 switches where the files show it, and wherever it has been seen in the game. A single switch's case is
still a reading until that switch is seen. They see only the write's own flow or graph. A test in a flow that calls this
one, in the actor that starts the event, or a played flag that lets a scene run once, is not among them, and in an
actor's AI, neither is the selector that picks the node.

`quest_reads.tsv` has a row for each place in the game's files that compares a quest's step, or names a quest beside its
steps: in an event flow, a logic graph, an actor's AI, a placement, a schedule or a table, sorted as `quest_writes.tsv`
is. A place compares a step through the saved value `Step_<quest>` itself, through a node that reads the step, or
through a saved expression of the game data list: 329 expressions compare a step themselves, and 391 reach such a
comparison through the expressions they name. Only BYML of version 7 is read; the game's other BYML files are effect
sets and node definitions. No cutscene timeline names a step write, a step's saved value or such an expression, and
`tests/quests.py` stops if one does. The step lists of the `FeverMaskParam` files are left out: they name no quest.

- `quest` and `step`: the quest, and the step it is compared with or named beside. `quest` is empty where the file
  takes it from elsewhere and no file of its pack gives it, and `step` is empty where the file does not fix it.
- `test`: `IsAfter` (strictly after), `IsEqual` or `IsBefore` (strictly before), with `not` before it when the
  expression negates that one comparison. `IsBefore` in an expression is read from the five that use it, each as the low
  end of a range. For a node that compares, the name of its output another node reads. Empty where a place names a
  step beside its quest, as a spawn point does, or reads a step and compares it with no fixed step.
- `file` and `at`: where, as in `quest_writes.tsv`. In a BYML file, `at` is the path to the string or number, with a
  placed actor by its hash.
- `via`: what the file names: `Step_<quest>`; a saved expression, then each expression it names on the way to the
  comparison, with `not` before one it negates; or the node that reads the step, with where its quest comes from as in
  `action`, and the node that compares what it reads. `(default)` marks a name an input holds only as its default:
  another node feeds that input, or it reads the actor's blackboard or an expression. `(hash)` marks an expression the
  file holds by its hash, under a name that hashes to it where another file or the quest's own expression names give
  one, and in hex where none does.

`tracker.tsv` has the cells of the tracker window, a grid of item pictures that light up as the player finds items, and
of marks that light up as the player beats the dungeons' bosses or, with some seeds, of the stones and medallions in the
marks' places. The window reads the saved values of the running game, and each cell shows what this table makes of them.
A row is one stage of a cell. A cell's rows come together, in the order of its stages, and only its first row fills the
columns before `picture` and after `when`.

- `block`, `row` and `column`: where the cell stands. A block is a group of cells drawn apart from the others: `items`,
  `equipment`, `quest` and `songs`, six across, `dungeons`, eight across, or seven with keys that fit any lock, and
  `maps`, ten across.
  `row` and `column` count from 0 within the block. A `column` that ends in `.5` centers the cell over two columns, as
  `2.5` over the third and the fourth.
- `name`: the cell's name in the player's words, the game's English name for its item or boss where it has one.
- `picture`: the stage's picture, by the name the game gives it.
- `value` and `type`: the saved value that tells the stage, and its type in the game data list, `Bool`, `Int` or `Enum`.
- `when`: the stage holds while an `Int` is at least this number, a `Bool` is `true`, or an `Enum` is this choice.
- `count`, `count_type` and `per`: the number the cell shows, where it has one: the saved value, an `Int`, divided by
  `per`, or by 1 where `per` is empty. `PlayerStatus.MaxLife` counts quarter hearts, so the hearts' `per` is 4.
- `total`: where the cell shows its count out of a number, that number, as the `5` of `2/5`.
- `tint`: the color a song's white symbol is drawn in, as `#rrggbb`, for the six warp songs.
- `label`: a dungeon's short name, drawn above its small keys, above its boss key where its small keys are not shown,
  above its boss's mark and above its map and its compass, or the first word of a stone's or a medallion's name, drawn
  above it. Neighbors in a row with the same label share it, drawn once and centered over them, as a dungeon's name over
  its map and compass. Such cells are listed one after the other in the table.
- `group`: the group the cell is shown with, and empty for a cell every seed shows. The quest block lists its cells once
  for each look. `counts` holds the three counts beside one group, `rewards` the stones and medallions and `bosses` the
  bosses' marks, each group alone. With both groups or neither, `counts_row` holds the counts in a row of their own, and
  with both `rewards_and_bosses` holds the 18 cells under it. By default a seed whose Door of Time or Rainbow Bridge
  waits for stones or medallions held shows `rewards`, and a seed whose door or bridge waits for bosses, or that waits
  for no stone or medallion, shows `bosses`. The player can show either, both or neither, and the window picks the
  groups of that look. `shared_keys`, the one small key count and the boss keys beside it, is shown with a seed whose
  small keys fit any lock, and `dungeon_keys`, each dungeon's small keys and the boss keys under them, with any other
  seed. `maps_and_compasses`, each dungeon's map and compass, is shown by default with a seed whose maps and compasses
  may leave their dungeons. So the table holds every place of every look.

A cell shows the picture of its last stage that holds, lit, and its first picture unlit when none holds. While no game
is in play, every cell shows its first picture unlit and no count. The game's menu state tells it, an Enum whose name is
unknown, read by its hash `0x578d41e1`: `Title` from the title film on, `None` in play, `Loading` during a load or a
new game's start and a choice for each screen of the pause menu. From the boot until the title film it reads `None`
too, its default, while the saved values hold theirs, so the tracker also waits for a scene: `Sequence_CurrentBanc`,
the scene's name, is empty until a game's first scene loads and never empty in play. `UI_Debug_IsOpenedTitle` cannot
tell it, as a new game puts it back to false, and nor can the saved values: after a return to the title they keep the
last game's values until the next load (measured in a running game).

An item shows what Link holds, its `PouchData.<actor>.StockNum`, under the actor's name the game saves it by, as
`Weapon_Range_Bow` for the Fairy Bow. Deku Sticks, Deku Nuts, Bombchus and Magic Beans light once found, by
`IsGet.<actor>`, as Link can use them up. A higher tier keeps the tiers below it held, so the Hookshot, the ocarinas and
the scales show the highest held. The sword's cell shows the Giant's Knife, the broken knife, or Biggoron's Sword over
either: a knife that breaks moves its `StockNum` to `Weapon_Sword_BrokenGiant`, and Medigoron takes the broken knife
when he sells a new one. The lift grade, the wallet's size and the magic meter's size give their level themselves. A
bottle shows its contents, and a trade item the last item of its chain that Link holds. The count of Deku Sticks, Deku
Nuts, bombs, arrows or seeds is the bag's size, the item a seed shuffles. A small key lights once one of its dungeon's
keys is found, and counts the keys found, `DungeonInfo.<dungeon>.SmallKeyTotalNum`, out of the dungeon's total, the
remake's own count of them. The pieces of heart show the pieces toward the next heart: the save keeps no count of all
the pieces found. These readings were checked against 1,504 saves the game wrote, none with a broken knife, and the
tables test checks each value against the game data list.

Eight of the nine boss marks light when the boss's quest, `Step_<quest>`, stands at `Complete`: Gohma's
`Get_StoneOfForest`, King Dodongo's `Get_StoneOfFire`, Barinade's `Get_StoneOfWater`, Phantom Ganon's `SageOfForest`,
Volvagia's `SageOfFire`, Morpha's `SageOfWater`, Twinrova's `SageOfSpirit` and Bongo Bongo's `SageOfShadow`. The doors
and scenes ask these quests: the Door of Time, the Prelude of Light, the Nocturne of Shadow and the Light Arrows wait
for them, and no door or scene of the game waits for a stone or a medallion. A seed's Door of Time at "Stones" and
Rainbow Bridge at "Medallions" or "Stones and medallions" do, as described below. In the game each quest turns
`Complete` at one event,
in the warp out of the boss's room (`Dm_SY_BancChange_EscapeDungeon`). So the mark lights as the warp lands or the
Chamber of Sages' scene ends, not as the boss falls: a save between the two holds Gohma's quest at `GoToWarpPoint` with
Gohma counted beaten. Kaepora's mods make six more events write `Complete`, and the game drops each write. Two stand one
event behind the game's own write of the same quest in the warp flow: `Event4` behind Gohma's `Event1`, and `Event208`
behind Phantom Ganon's `Event199`. The other four run only once their quest is `Complete` already: the owl's `Event80`
in `Get_StoneOfWater`, Zelda's `Event42` and Saria's Song's `Event172` on the Fire quest, and the stone check's
`Event148` in `DoorOfTime` on the Water quest. A boss's name is the game's own, its `ActorMsg/Enemy` message
`Enemy_DungeonBoss_<boss>_Name`, which names the Deku Tree's boss "Gohma" and the last boss "Ganon".

Ganon's mark lights when his kill count, `DefeatedEnemyNum.Enemy_DungeonBoss_Ganon`, is at least 1. His fight has no
warp out, and its quest, `Defeat_Ganon`, turns `Complete` only in memory (`Event37` of `Defeat_Ganon`): the save the
game writes after the credits holds `Step04`, so a mark on the quest would go dark at the next load. The count rises
when his actor dies. Both actors of his fight, `Enemy_DungeonBoss_Ganon` and `Enemy_DungeonBoss_Ganon_SecondHalfBattle`,
name it in their `EnemyCommonParam` with `IsIncrementDefeatedNumOnDeath`, as every boss names its own count, and no
flow, logic module or table writes it. Ganondorf's fight counts `DefeatedEnemyNum.Enemy_DungeonBoss_Ganondorf` instead.
The saves keep the count, so the mark stays lit when a cleared game is loaded: it is 1 in each of the 678 kept saves
made from the one cleared game, and 0 in every other. That the count rises at the fall is read from the game's files,
not seen: no testing tool can beat Ganon.

The window reads the Door of Time, Rainbow Bridge, Small keys and Maps and compasses choices from the spoiler log of the
seed in use each time it lists the seeds, and asks the generator's `RewardsAwaited` about the door and the bridge. With
a Door of Time at "Stones", or a Rainbow Bridge at "Medallions" or "Stones and medallions", the tracker shows the three
Spiritual Stones and the six medallions by default. It shows the boss marks by default where the door or the bridge
waits for bosses, as the generator's `WaitsForBosses` says, or where neither waits for a stone or a medallion. At
"Vanilla" the door waits for Zelda's escape, which follows King Dodongo and Barinade (the Door of Time's rule asks for
the moat's scene, and the scene's rule for both dungeons cleared). At "Vanilla" the bridge waits for her scene in the
Temple of Time, which follows Bongo Bongo and Twinrova, and at "All dungeons" for all eight bosses. So a door at
"Stones" with the default bridge shows both. Alone, the stones and medallions stand in the marks' places, each where the
mark of the boss that gives it in the game stands. The Light Medallion stands in Ganon's place, and with the stones and
medallions alone his mark has no place, since it lights only once the game is won. A stone or a medallion lights while
Link holds it, `PouchData.<item>.StockNum` at 1 or more. The door's and the bridge's checks read `IsGet.<item>`, which
the first get sets. The two records agree for all nine items in each of 2,239 kept saves (measured). Each stone and
medallion has a label, so the window keeps its size. With no seed in use, or with a spoiler log the window cannot read,
the tracker shows the marks and each dungeon's small keys.

The player's choice under "Show" comes first. "Stones and medallions" and "Bosses" stand after "Quest status" and wait
for it, and "Maps and compasses" stands after "Dungeon keys" and waits for nothing. The window keeps a choice in its
settings, `tracker/rewards`, `tracker/bosses` or `tracker/maps`, for every later seed. It drops a choice that equals
what the seed in use shows by default, so that entry follows each seed again. Without this, a player who shows the
medallions in a seed of marks and hides them again would find them hidden in a later seed whose bridge waits for them.
With both groups shown, the block is six across and four rows. The counts have the top row, each centered over two
columns, with no label strip. Under them stand the three stones beside their three bosses in the same order, then the
six medallions, then the temples' bosses, each under its medallion, with Ganon under the Light Medallion. With neither
shown, the counts stand in the same row alone.

A boss's mark is the dungeon map's, `MapIconBoss_01`. It is a skull of 55 by 63 pixels with a hard edge in the middle of
a picture made for the map, 128 pixels square (read from the game's file). The window cuts the square around the skull
whose side is the skull's height and a half, so the skull stands at two thirds of its cell's height, about the weight of
the stones and medallions beside it and clear of its label at every size. Cut to the skull alone it would fill its cell,
heavier than a medallion's 86% and 1.5 pixels under its label at Small (measured on pictures of the window). Stones and
medallions have flat pictures only on the save file screen, `DataFileImportantIcon_00` to `_08`. A song's picture is
`OcarinaMelodyIcon_` and its `MelodyType`, plus one from the Minuet on, as `_06` is the Scarecrow's Song.
`CollectHeartPiece_00` to `_02` hold one to three quarters of a heart. A heart container has no picture of its own, so
the hearts show the screen's heart, `HeartW_00_ASTC4x4`.

A dungeon's map and compass light while `DungeonInfo.<dungeon>.IsGetMap` and `IsGetCompass` are true: every one is
true in the complete game and false in a new game's first autosave (measured). The dungeon's own chest sets them, a new
game sets them with "Maps and compasses" at "Given at the start", and the program patch sets them for a copy found
anywhere (below, "A dungeon item outside its dungeon"). By default the tracker shows them with "Maps and compasses" at
"Any dungeon", "Overworld" or "Anywhere", the choices that let them leave their dungeons, so a seed with the default
settings keeps its size. The ten dungeons stand in the order of the tracker's other rows: the three child dungeons, the
five temples as the medallions stand, then the Bottom of the Well and the Ice Cavern. They stand five to a row, each
map beside its compass under the dungeon's label, and their cells are fitted to the strip's width as the dungeon keys'
are.

The Gerudo Fortress's keys, which no seed shuffles, the Kokiri Tunic and the Kokiri Boots, which Link always owns, and
the rupees are left out.

`colors.tsv` lists what a seed can color, as SoH's cosmetics editor lists it, in SoH's order. A row is one texture of
the game that holds part of an entry's color. An entry's rows come together, and only its first row fills the columns
before `texture`.

- `group`, `entry`, `name` and `advanced`: SoH's group, SoH's id of the entry, its name, and whether SoH's editor
  counts it among its advanced entries. The name is SoH's, but the game's own where the game calls the part otherwise
  ("Gold Skulltula", "Fire Keese" and "Ice Keese"). A part of the remake's that SoH lacks has an id that starts
  `Remake.` and the item's own name, and comes at the end of the group SoH would file it in: the Deku Shield and the
  ocarinas in Equipment, the Iron Boots and the Hover Boots in Link. The sword hilts' entries are in SoH's list and
  switched off in its editor (`CosmeticsEditor.cpp`, lines 205 to 209, at `051e497`); their ids and names are SoH's.
- `follows`: the entry whose color this one takes at Random, or none. An entry that is followed follows none, and the
  list is refused when it is read otherwise.
- `texture`: the texture file, `Tex/<texture>.bntx.zs`, by the name the game's alias table `System/Gfx/UnifyTex`
  gives a material's texture.
- `hue`, `saturation` and `value`: the band of the texture's texels that take the color, as HSV gives a texel's
  color: hue in degrees, wrapping past 360 when the second number is the lower, and saturation and value from 0 to 1.
- `copy` and `kept_by`: where other models draw the texture too, the models, by name, that draw it under the name
  `copy`, a name of the same length. The copy keeps the game's colors unless another entry's row names it as its
  `texture`, and then it takes that entry's color.

An entry with no texture holds its color in effects, which `effect_colors.tsv` gives it (Effect colors, below), or
in values of materials, which `material_colors.tsv` gives it (Material colors, below). An entry with values can have
textures too, which take its color at their strength (Material colors). An entry with effects has nothing else.

The color in the game of an entry of textures alone is the mean color of its first row's band, each texel counted by its
alpha, so that row's texture is ASTC, BC1, BC3 or BC7, which the patcher reads. Every texel in a band of the entry's
rows takes the color at its own brightness against the first band's mean brightness, so the parts keep the game's
shading, the one against the other. A channel that would pass full brightness stops there, so a color whose lit texels
would pass white comes out darker than drawn. Each entry draws its color from the seed's text, its id and its draw, a
number the window keeps with the entry's choice: the three channels are bytes of the MurmurHash3 of `<seed>/<id>` at
draw 0 and of `<seed>/<id>/<draw>` at any other, the same on every system. A press of "Random" or "Randomize all" sets
each unlocked entry of its group, or of the window, to Random if the window shows it. Then each of those entries that
is at Random gets its next draw, shown or hidden. A press of a row's "Reroll" gives its next draw to the entry that
gives the row its color: the row's own entry, or the entry it follows while it is at Random.

An entry that follows another takes the other's color at Random, whatever gives it that color: its draw from the seed,
a color picked for it, or the game's own at Vanilla, and then neither is written. A follower's color picked, or its
Vanilla, is its own, and a lock keeps its choice from the window's buttons, as for every entry, without changing what
it takes. Its swatch in the window shows the color it takes. The rule is Kaepora's own and holds whatever "Advanced"
is. SoH's editor, while "Advanced" is off, copies some colors onto others (`ApplySideEffects` in `CosmeticsEditor.cpp`):
for the spin attack, each level's secondary color onto its primary at twice its value, and no color of one level onto
the other. Improved Spin follows Spin Attack, as the two spins' colors bleed into each other (seen in the game, below).

The window writes the colors when a seed is put in use, into its copy in the mods folder, so the seed's own folder
stays as it was made. Each texture of the list is rewritten in its own format by the writers of `pictures.h`: ASTC is
redrawn, BC1 and BC3 keep their blocks with each block's endpoints recolored, and BC7 is written back as ASTC 4x4.
Where a part's texture or its copy takes a color, the models of `kept_by` are rewritten to name the copy, the game's
texture is added under the copy's name, recolored where a row names the copy, and the size table takes the copy's row. A
model the colors change is changed in every copy of it the seed's mod holds too, each from the seed's own file. The
patcher copies an item's model for a scene that holds it up into a project of its own under the model's own name,
`Model/Held_<item>.<model>.bfres.zs`, and no two projects of the game hold a model of one name (read). So the Golden
Gauntlets keep their silver band in such a scene as well (inferred; not seen). A seed's mod that holds one of the files
the colors write already is refused, by the file's name. The encoder writes whole blocks of texels, so a texel outside a
band moves too where its block holds texels in the band: by the encoder's loss, and by more where the two colors meet.
In a BC1 or BC3 block whose endpoints lie either side of a band, the texels between them take a mix of the new color and
the kept one.

Link's parts. Seen in the game by an agent means, below, in a mod whose colors this writing wrote, from a list that
held the row, with the part in a color far from the game's: on Link in play and on the Equipment page.

- The Kokiri Tunic: the child's `Mt_Vest_Player_Child_Alb` (ASTC 10x8), `Mt_Cloth_Parts_Player_Child_Alb` (ASTC 8x5),
  `Angin_Tile_A_Alb` (BC3, his cap and sleeves, and the adult's sleeves) and `Angin_Tile_A_Dark_Alb` (ASTC 5x4, his
  trousers), and the adult's `Mt_Vest_Player_Adult_Alb` (ASTC 8x8). Seen on both ages. Each vest has a brown patch whose
  olive-brown lies at 44 to 64 degrees, so the vests' band starts at 64 degrees and holds 98.5% and 98.2% of them. With
  the band from 54 degrees, seed 7 moved 9,747 of the child's patch's 19,972 texels and 15,709 of the adult's 38,807 by
  more than 16 in a channel; from 64 degrees, 76 and 25. The child's patch is the lacing marks above his belt: seen by
  an agent, magenta in a mod that painted the patch alone, and in the game's olive-brown beside a blue tunic with the
  band from 64 degrees. Mido draws `Angin_Tile_A_Alb` too, as his cap and trousers, and keeps it as
  `Angin_Tile_M_Alb`, which the Kokiri's row colors (below): seen, Mido in the game's green beside a recolored Link.
  His model, 5.9 MB, is past zstd's 4 MiB window at level 9, so a mod writes it in a frame that is not single-segment,
  as the game's own files hold 746 of 102,405 (measured), and the game loads it. The Fairy Ocarina's holder, the actor
  `Item_Ocarina_Fairy_Holder` that the ocarina names, draws `Angin_Tile_A_Alb` too, in its model
  `Item_OcarinaHolder_Fairy`, and takes the tunic's color. It is the cloth case at Link's hip: seen by an agent, in the
  tunic's red, holding the Fairy Ocarina before he plays and empty while he plays it. Saria names a texture of her own.
  Read and left out: the child's trouser parts `Mt_PantsParts_Player_Child_Alb` and the adult cap's
  `Mt_Angin_Acs_Player_Adult_Alb` (both BC1) showed no change when recolored.
- The Goron Tunic: `Mt_Angin_Armor_Adult_Goron_Alb` and `Mt_Vest_Armor_Adult_Goron_Alb` (ASTC 8x6). The band takes the
  red cloth at a saturation of 0.3 and above, so the gold trim and the gray armor plates keep the game's colors. Seen.
  The tunic as an item draws the same textures.
- The Zora Tunic: `Mt_Angin_`, `Mt_Vest_`, `Mt_Angin_Acs_` and `Mt_Parts_Armor_Adult_Zora_Alb` (ASTC) and
  `Mt_Feather_Armor_Adult_Zora_Alb` (BC1). The blue band leaves the white parts. Seen. Its purple sash,
  `Mt_Leater_Upper_Armor_Adult_Zora_Alb`, is the game's own and is not listed.
- The hair: `Mt_Hairs_Player_Adult_Alb` (BC7, written back as ASTC 4x4), which the alias table gives the child's hair
  too. Seen on both ages.
- The linen: the undershirt and tights under each tunic, as SoH colors Link's linen whichever tunic he wears:
  `Mt_Inner_Player_Adult_Alb` (ASTC 8x8) under the Kokiri Tunic, whole, `Mt_Inner_Armor_Adult_Goron_Alb` (ASTC 10x10),
  maroon, under the Goron Tunic, and `Mt_Inner_Armor_Adult_Zora_Alb` (ASTC), gray, whole, under the Zora Tunic. Under
  the Goron Tunic the linen keeps its maroon's darkness against the Kokiri undershirt's. Seen under all three.
- The boots: the adult's `Mt_Boots_Player_Adult_Alb` and the child's `Mt_Leather_Player_Child_Alb` (ASTC 8x5). The brown
  band leaves the fur and the metal. The child's leather is his belt and chest straps too, so they take the boots'
  color. Seen on both ages.

Other models draw these textures too (read, through the alias table, over all 6,464 models), and take the colors
unseen: Dark Link the cloth of the cap and sleeves, the adult's vest, the hair, the linen under the Kokiri Tunic and the
boots; the opening's child the child's six; the Kokiri, Goron and Zora Tunics as items their own; and two props of
the child's cap and shoes the child's vest, cloth parts, trousers and leather.

What moves outside a band with seed 7, in texels moved by more than 16 in a channel on the largest level (measured):
none on eight textures, and on the others the child's vest 889 of 36,187, which 691 dark texels at seams make, the
adult's vest 108 of 41,783, the Goron Tunic's cloth 2,093 of 416,569 at its gold trim's edge and its vest 18,444 of
1,679,427 in its braided rope, where red and gold threads lie in the same blocks, the Zora Tunic's parts 102 of
128,755 and its BC1 feathers 431 of 68,559 at their white strokes, the Goron linen 41 of 35,273, the adult's boots 274
of 107,338 and the child's leather 453 of 779,012.

The gear. Every texture below has one layer and is ASTC but the Hylian Shield's, BC1. The bands were chosen from each
texture's texels, and each entry was seen in the game by an agent at two colors far from the game's, in mods whose
textures this writing wrote, on Link in play (the boots worn and the hood put on with the D-pad, the swords drawn) and
on the Equipment page. With a mod of a seed this writing wrote with every part at Random, an agent saw the Hylian
Shield purple on Link's back and arm and the Master Sword's blade lime, the seed's draws (2026-11-30). In play with the
same mod the Mirror Shield's rim was seen in a picked gold and its mirror in the seed's copper, and the Hylian Shield's
face magenta with its eagle red, its Triforce gold and its rim silver.

| Entry | Texture | What the band holds, and what keeps the game's color | Seen |
| --- | --- | --- | --- |
| Iron Boots | `Mt_Boots_Armor_Adult_HeavyBoot_Alb` (8x6) | the gray metal; the maroon cloth and the fur keep theirs | worn |
| Hover Boots | `Mt_Boots_Armor_Adult_HoverBoot_Alb` (8x6) | the yellow fur, the soles and the eye emblem; the leather, the purple strap and the white wing keep theirs | worn |
| Body | `Mt_Weapon_Shield_Mirror_Alb` (8x6) | the red frame | yes |
| Mirror | the same, and `Mt_Weapon_Shield_Mirror_Sphere_Emc` (12x12) | the pastel plate with its relief, which is the emblem, and the plate's glow, whole; the frame, the studs and the back keep theirs | yes |
| Kokiri Sword Blade | `Mt_Weapon_Sword_Kokiri_Alb` (8x6) | the gray steel of the blade and the guard | drawn |
| Master Sword Blade | `Mt_Weapon_Sword_Master_Alb` (8x8) | the blade | in hand |
| Biggoron Sword Blade | `Mt_Weapon_Sword_Biggoron_Alb.00` (8x6) and `.01` (8x8), `Mt_Weapon_Sword_BrokenBiggoron_Alb.00` (8x6) and `.01` (8x8) | the steel; on the Giant's Knife also its steel pommel and medallion | the Biggoron Sword, the Giant's Knife and the Broken Giant's Knife; the broken Goron's Sword not |
| Kokiri Sword Hilt | `Mt_Weapon_Sword_Kokiri_Alb` | the wood; the red eye keeps its color | yes |
| Biggoron Sword Hilt | `Mt_Weapon_Sword_Biggoron_Alb.00` and `Mt_Weapon_Sword_BrokenBiggoron_Alb.00` | the blue guard; the `.01` textures have no blue | yes |
| Goron Bracelet | `Mt_Item_Gauntlet_Goron_Alb` (8x6) | the gold; the gem keeps its color | on the child's wrist |
| Silver Gauntlets | `Mt_Silver_Armor_Adult_Gauntlet_Silver_Alb` (8x8) | the gray | yes |
| Golden Gauntlets | `Mt_Gold_Armor_Adult_Gauntlet_Gold_Alb` (10x8) | the gold | yes |
| Boomerang Body | `Mt_Item_Boomerang_Alb` (8x6) | the reddish wood; the gold trim, the green bands and the gem keep theirs | yes |
| Slingshot String | `Mt_Weapon_Range_SlingShot_Alb` (8x6) | the beige cord and the wraps at its tips; the fork's wood and its red bands keep theirs | yes |
| Hammer Head | `Mt_Item_Hammer_Alb` (8x6) | the gray | yes |
| Hammer Handle | the same | the light wood under its dark wrap. Rust texels on the head's trim lie in the band and take the handle's color, in thin lines | yes, the lines too |
| Hookshot Chain | `Mt_Chain_Transparent_Alb` (8x5) | the whole chain; the hook keeps its color | fired |
| Bow Tips, String, Body and Handle | `Mt_Weapon_Range_Bow_Alb` (8x6) | the red painted ends; the rope strip and the grip's wrap; the wood; the blue pads at the grip | yes |
| Bombchu Face and Body | `Mt_Item_Bombchu_Alb` (8x8) | the blue top, the head and the ears; the yellow shell and the eyes | yes |
| Bunny Hood | `Mt_Body_Armor_Child_Mask_Bunny_Alb` (8x6) | the yellow fur; the inner ears and the black keep theirs | worn |
| Deku Shield | `Mt_Body_Weapon_Shield_Deku_Alb` (6x6) | the red spiral; the bark keeps its color | yes |
| Hylian Shield | `Mt_Weapon_Shield_Hylian_Alb` (BC1, its blocks' endpoints recolored) | the blue face; the eagle, the Triforce and the rim keep theirs | yes, in a mod a prototype of this writing wrote, and purple on Link's back and arm in a mod this writing wrote |
| Fairy Ocarina | `Mt_Item_Ocarina_Fairy_Alb.00` (8x8) | the clay; the holes and the green gem keep theirs. Saria's ocarina is `.01` and keeps its color | yes |
| Ocarina of Time | `Mt_Item_Ocarina_Time_Alb` (8x8) | the blue; the Triforce and the silver keep theirs | yes |

Read about the gear's files (every model's materials, through the alias table):

- The Golden Gauntlets' model draws `Mt_Silver_Armor_Adult_Gauntlet_Silver_Alb` too, in its wrist band, and keeps it
  as `Mt_Silver_Armor_Adult_Gauntlet_SilGld_Alb`. Seen: the band stayed silver while the Silver Gauntlets were orange
  and then green.
- The Biggoron Sword's model shows its `.00` or its `.01` textures by a material animation: `.00` has Biggoron's blue
  and gold hilt and draws the Biggoron Sword, `.01` a plain steel hilt and draws the Giant's Knife. The broken models
  do the same, and the Broken Giant's Knife was seen drawing `.01`.
- The shops' display copies, the Bunny Hood's among them, the running man's hood, the Bombchus in the desert
  merchant's baggage, the Longshot, the Master Sword in its pedestal, the bow's four models with an arrow nocked
  (normal, fire, ice and light) and the Biggoron Sword's and the Deku Shield's `_fracture` models draw the item's own
  textures, and take its color. Dark Link's shield and sword have textures of their own, which
  no row names.
- Several entries share a texture (the bow's four, the Bombchu's two, the hammer's two, the Kokiri Sword's and the
  Biggoron Sword's blade and hilt, the Mirror Shield's two), and no texel of their largest level lies in two bands
  (measured).

Left out of the gear: the Mirror Shield's Emblem, which has no texels of its own and is part of the Mirror; and the
Master Sword's hilt, the gems of the gauntlets, the bracelet and the boomerang, and the Hover Boots' glow, each a
material's value, not a texture.

What moves outside the gear's bands with seed 7, as above (measured): under 1% of the texels outside them on every
texture but four, the bow's 1,653 of 45,732, the hammer's 3,381 of 178,568, the Kokiri Sword's 165 of 5,813 and the
Silver Gauntlets' 103 of 9,213. The Hylian Shield's are 3,215 of 537,175.

The world and its characters. Every texture below has one layer and needs no copy of its own: every model that draws
one is the part its row names, or the same part on show (read, every model's materials through the alias table). Mido's
cap and trousers are Link's cloth under the copy Link's row gives Mido, which the Kokiri's row colors. Three Kokiri
models, `Npc_Kokiri_MC_002`, `_003` and `_004`, share `CmnTex_Chara_Mt_Cloth_Npc_Kokiri_MC_002_Alb`; Nabooru's Iron
Knuckle armor is drawn by her model and its `_Demo` copy; the Keese's glow by all three Keese, and it shows on the Ice
Keese alone (seen). Each entry was seen in the game by an agent at two colors far from the game's, in mods the scout
made by hand with prototypes of this writing, which wrote the same colors within 1/255 in each band (measured). With a
mod of a seed this writing wrote, an agent saw two Kokiri in a picked blue (2026-11-30), and in play with the same mod
a Kokiri girl was seen in it. The ASTC rewrite moves the alpha of some texels of the dogs' coats and the Kokiri's
cloths (measured); whether that shows at an edge is unseen.

| Entry | Texture | What the band holds, and what keeps the game's color | Seen |
| --- | --- | --- | --- |
| Block of Time | `Obj_SongOfTimeBlock_A_01_Alb` (BC7, written as ASTC 4x4) | every texel; its eye pattern keeps its shading | Fire Temple room 11's |
| Gossip Stone | `Mt_Body_Obj_GossipStone_A_01_Alb` (ASTC 8x6) | the stone; the red Sheikah eye keeps its color | the four by the Temple of Time |
| Fire Keese | `Mt_Body_Enemy_Keese_Alb.1` (ASTC 8x6) | the orange and red of the Fire Keese's body; its teal keeps its color | in its flames |
| Ice Keese | `Mt_Body_Enemy_Keese_Alb.2` and `Mt_Body_Enemy_Keese_Emc` (ASTC 8x6) | the blue of the Ice Keese's body and of the glow all three Keese name, which shows on the Ice Keese alone | yes, with the plain and the Fire Keese unchanged |
| Dog 1 | `Mt_Body_Animal_Dog_Alb.0` (ASTC 5x5) | the white coat; the pads, the nose and the eyes keep theirs | a white dog in the Market at night |
| Dog 2 | `Mt_Body_Animal_Dog_Alb.1` (ASTC 6x5) | the brown coat; the pink pads keep theirs | the brown dogs in the Market |
| Gold Skulltula | `Mt_Body_Enemy_Skulltula_Gold_Alb` (ASTC 8x6), `Mt_Body_Specular_Enemy_Skulltula_Gold_Emc` (ASTC 12x12) and `Mt_Obj_Token_Gold_Alb` (ASTC 8x8) | the gold plates, the specular map, which holds most of its gold, and the token's coin; the bone, the brown and the coin's dark eye sockets keep theirs | the Gold Skulltula, and its token held up |
| Kokiri | `CmnTex_Chara_Mt_Cloth_Npc_Kokiri_WC_001_Alb.00` and `.01` (ASTC 8x5), `CmnTex_Chara_Mt_Cloth_Npc_Kokiri_MC_002_Alb`, `Mt_Cloth_Npc_Kokiri_MC_001_Alb` and `Mt_Cloth_Npc_Kokiri_WC_Fado_Alb` (BC7, written as ASTC 4x4); Mido's copy of Link's cloth, `Angin_Tile_M_Alb` (BC3), and his own `Mt_Cloth_Npc_Kokiri_MC_Mido_Alb` (ASTC 8x5) | the green cloth; the brown belts and the red and yellow trim keep theirs. Mido's cap, vest, undershirt, trousers, boots with their insides and leg wraps take it; his brown belt, wristbands and headband and his beads keep theirs. Saria has cloth of her own | a girl, Fado and a boy in the cap; `.01` and the shopkeeper's `MC_001` not; Mido at his post, in one view with a girl and a boy |
| Gerudo | `Mt_Cloth_Npc_Gerudo_GEN_004_Alb` (ASTC 8x5) | the purple of the fortress guards, the Gerudo SoH's entry colors; the gold, the skin and the white keep theirs | the guards who catch Link |
| Iron Knuckles | `Mt_Armor_Enemy_IronKnuckle_Silver_Alb.0`, `.1` and `.2` (ASTC 8x6) and `Mt_Armor_Enemy_MiddleBoss_IronKnuckle_Nabooru_Alb` (ASTC 8x5) | the metal of the Silver, White and Black Iron Knuckles and of Nabooru's; the red cloth and the gold trim keep theirs | all four |

Mido's own cloth holds his vest, his boots and the wraps on his legs, all one dark and light green, and his undershirt
and the insides of his boots, a pale olive and an olive, beside his brown belt, wristbands and headband and his beads
(seen by an agent: the texture painted by bands of hue and value, on Mido in the game). Seen in the game: with his band
from 64 degrees, his undershirt and the insides of his boots stayed the game's green beside an orange vest. To a player
all of these read as green, so they take the color, and his boots with them: no band of hue tells his boots from his
vest, and SoH's Kokiri entry colors the Kokiri's boots with their clothes. His band runs from 40 to 165 degrees at a
saturation of 0.05 and above, and holds 85.4% of the texture's texels: the greens from 64 degrees (76.0%), the
undershirt's pale olive from 40 to 52 (4.4%) and the olive of his boots' insides and his vest's edging from 52 to 64
(5.0%). It leaves the browns, tans and reds below 40 degrees and above 165, his belt, straps, wristbands, headband and
beads among them (14.4%), and the grays (0.15%). His tan beads lie at 32 to 40 degrees, and stay within 8 in a channel
at orange and blue (measured). Link's cloth is green throughout, so Mido's copy takes the Kokiri's own band whole.

SoH colors the flames around its Fire and Ice Keese, its "Primary" and "Secondary", which in the remake are an
effect with no known way to color, so the two entries color the body that tells one Keese from the other. The White
Iron Knuckle's armor is brighter than the Silver's, whose texture is the first row, so a bright color stops at white on
it and its shading flattens.

Left out of the world and its characters: Navi's body and the red ice, each a material's value, not a texture. Navi's
second color has no part of her own: her glow follows her body (seen).

What moves outside these bands with seed 7, as above (measured): under 1% of the texels outside them on every texture
but three, the Gossip Stone's 1,452 of 39,529, the White Iron Knuckle's 1,276 of 59,201 and the Black's 331 of 31,783.
Mido's cloth moves 75 of 84,375.

## The heart piece above Dodongo's Cavern

The trail's Piece of Heart (`715147239509454487`, at (-39.66, 122.21, -26.00) in both ages'
`Banc/DeathMountainTrail/DeathMountainTrail_*_Static`) lies in a rock nook above the cavern's mouth. The nook's one open
side faces the bomb flower's ledge across the drop to the mouth, and a walk out of it falls about 13 units to the mouth
(seen). The way in is the leaf of the trail's magic bean. Seen in the game by an agent: an adult whose soil held a
planted bean rode the leaf up from the mouth, stepped off at its first stop in the nook and took the heart, and the leaf
goes on to the bomb flower's ledge; with no bean planted the soil stood bare. Adults and children alike stayed on the
ledge when they walked into its fence, and the child's trail has nine invisible walls,
`FldObj_AirWall_Player_Unridable`, three along that fence and six along a lower one beside it, which the adult's trail
does not have (read).

So the logic asks for adult Link and the planted bean. SoH's rule let a child in whenever he could take a hit, or with
the Bunny Hood, and an adult with nothing more, so a seed could put the Silver Scale there for a child who never reaches
it (issue #227).

The rock at the cavern's mouth covers the soil for a child (seen by an agent), and only the bomb flower's fruit breaks
it: bombs from the bag and bombchus left it standing (seen). So in the logic, planting this bean and bringing the soil's
Gold Skulltula with a child's bugs both ask for the bracelet's strength. SoH's rules also let bombs open the soil.

Unseen: the Hover Boots, a drop into the nook from the trail above, a child on a leaf, and a bean planted in play rather
than set in the save.

## Dodongo's Cavern's Lizalfos

Each of the cavern's two Lizalfos rooms has a front door that plays a scene and a back door that plays none (read from
`Banc/DodongoCavern/DodongoCavern_Static`):

| Room | Module | Front door, its scene | Back door | Lizalfos | Saved value |
| --- | --- | --- | --- | --- | --- |
| 5, the lower | `Gimmick_DodongoCavern_MiddleBoss01_2807` | `5859121431558704523` from room 4, `DodongoCavern_OpenShutterPlusZ_FocusOnEnemy` | `9415944883117694992` from room 6 | `11294355317777031047`, `142426840690835842` | `DodongoCavern_AppearLizalfos_1F` |
| 16, the upper | `Gimmick_DodongoCavern_MiddleBoss02_6dee` | `955735929808822097` from room 15, `DodongoCavern_OpenShutterPlusZ_FocusOnEnemy_02` | `2644993904249439673` from room 17 | `1539353330400110799`, `2541558834648863509` | `DodongoCavern_AppearLizalfos_2F` |

Each module creates its pair (node 18) while the front door's scene plays or once its saved value is true, which the
scene writes (node 15), and deletes the pair once the room is cleared. Both doors stay locked from inside the room
until the pair dies. Each Lizalfos is placed with `IsIntendedForEventAppear` true, and its brain
(`Enemy_MiddleBoss_Lizalfos.brain.root`, node 23) then keeps it hidden until its blackboard value `WasAppearInEvent`
holds, which only the scene's `EventTriggerSetWasAppearInEvent` sets. So a Link who came in by the lower room's back
door found no Lizalfos, both doors shut and a warp refused, and with `DodongoCavern_AppearLizalfos_1F` set the Lizalfos
were there, Navi targeted them and their kills opened the room, but they could not be seen (seen). No other file of the
game names either saved value (measured over every file).

The lower room has a third way in: the drop from the upper room above it. Room 16's module,
`DodongoCavern_Level_Room_16_Prefab_e9f3`, moves Link's restart point to the lower room's floor while he passes between
the two floors (`SwapRestartPos_d8f4`, until both upper Lizalfos are dead), and lifts the fight doors' refusal of a save
or a warp once he has left room 16 (nodes 5 and 7 to 12) (read). So an adult who went up first and dropped landed in
the lower room as from its back door: no Lizalfos, and both doors locked from inside (inferred). The logic asks the
lower room's kills of a Link who leaves the upper room that way, as SoH's does (read).

Every seed starts both saved values true, and every mod places the four Lizalfos with `IsIntendedForEventAppear` false,
which sends each brain straight to its wait (node 16) in place of the hidden state (read). So each pair stands in its
room from the start of a new game, whichever way Link comes in, the drop too. A save stores the start values, so a
game begun before this build keeps the rooms as the game has them.

Seen in the game, as an adult: by either room's back door, and by the drop from the cleared upper room, both Lizalfos
stood in view and died, and then the room's chest appeared and both its doors opened. By the lower room's front door the
scene played as in the game over the Lizalfos already standing there, and the kills opened the room as well. Entered by
a back door, no scene shows the doors locking and no bars show on them, but they stay locked until the kills. Seen in
the game by an agent: by either room's back door a child met both Lizalfos in view, and they fought. Unseen: a room a
real kill cleared, entered again; the upper room from the front through to the kills; a child's kill.

## Ganon's Castle's shadow trial

The shadow trial is room 8 of `Banc/InsideGanonCastle`. Read from its placements and its walking map:

- The timed torch, `Obj_CandleStick_TimeExtinguish_A_01` (`16327024096686467244`), stands over the pit about 20 units
  from the entrance ledge, with no floor of its own in the walking map. Once lit, it burns 22 seconds
  (`ExtinguishTime`). It is the room's only torch that is not lit from the start: three `Obj_CandleStick_A_01` burn from
  the start, one on the entrance ledge and two on the pots platform.
- Thirteen glass steps, `Obj_InsideGanonCastle_GlassTruth_A_05`, run from near the ledge past the torch to the pots
  platform. Six stand from the start, and the walking map has floor at them. Each of the other seven has an
  `AppearDelayFrame` of 20 to 80 and an `AlertFrame` of 210 to 300, and the torch's scene,
  `InsideGanonCastle_Dungeon_FocusOnGimmick_08_01`, shows the torch and those steps. So they appear when the torch is
  lit (inferred).
- The Golden Gauntlets chest's platform is about 10 units past the pots platform and about 35 from the torch. The
  Longshot reaches 20 (`HookshotParam.Range`). The chest appears in the scene
  `InsideGanonCastle_Dungeon_AppaerTreasureBox_08`. In the autosave below, a floor switch's record,
  `InsideGanonCastle_Dungeon_Room08_StepSwitch`, is set beside the opened chest.

Seen in the game by an agent: a Link started on the glass step 2.6 units from the unlit torch fell into the pit.

Seen in the game, from the entrance ledge, with the Lens of Truth and a magic meter unless said:

- The timed torch lights to a Fire Arrow, or to a plain arrow shot through a lit torch. Din's Fire does not light it.
- That light gets Link to the pots platform and no further. With just the Fairy Bow he leaves the pots platform the way
  he came.
- From the pots platform, the Hover Boots cross to the chest's platform. With the bow and the Hover Boots, Link pressed
  the platform's switch and opened the chest (read from the autosave the game wrote:
  `InsideGanonCastle_Dungeon_Room08_StepSwitch` and `InsideGanonCastle_Room08_Candle_ON` set, the chest open, no
  Hookshot).
- The Longshot fired at the torches does nothing.
- The Longshot got Link to the chest's platform in no case: alone, with Din's Fire, with plain arrows, or with the Fire
  Arrows. With the Longshot alone and no Lens, he stood on the first chest's platform and opened that chest (read from
  the autosave the game wrote); that the Longshot took him there is inferred.

So the ledge and the pots platform reach each other with the Fairy Bow, where SoH's lines ask the Fire Arrows. The torch
has no region: it has no floor, and the Longshot got Link neither to it nor past it, so every way that went through it
is gone, SoH's tricks with them. The pots platform's way to the chest's platform drops the Fire Arrows and keeps SoH's
other terms: the Hover Boots, the Hookshot once the chest is out, and a trick. Measured with `kaepora-reach` over every
set of the Longshot, Din's Fire, the Fire Arrows, the Hover Boots and the Fairy Bow: the pots platform is reached with a
bow and only then, and the chest's platform with a bow and the Hover Boots and only then. Every other line of the room
is SoH's. Not seen: the trial's end beyond the chest's platform and its switch, where the room holds an
`Obj_LiftRock_C_05` and two step switches (`Obj_StepSwitch_A_01`) and the logic asks the Megaton Hammer; and the glass
path found without the Lens of Truth.

## A dungeon item outside its dungeon

The game counts a dungeon item for the dungeon Link stands in, and outside every dungeon for none (read in the program:
the pouch add's small key case, the large chest's dungeon item nodes and every mod's own routine for the map, the
compass and the boss key each find the current dungeon first). The game's own small key put in Mido's chest counted for
no place, and one put in the Forest Temple opened no lock of the Fire Temple (seen in the game).

So a map or a compass that may be found outside its dungeon is an item of its own, named for the dungeon it counts for:
its kind and then the dungeon's place in the saved struct `DungeonInfo`, as `Map_ForestTemple`. A gift or a cow holds up
its item by at most 31 characters of the item's name: the player's `ExecuteEventCreateShowItem` node copies the name
into a string of 32 bytes (read in the program at `0x26AA800`). Seen by an agent at the House of Skulltula's first
reward, with one save: a name of 31 characters showed the item in Link's hands at once, and names of 32 and 36
characters showed empty hands, with the item's window some seconds late. The generator keeps the limit as
`HeldUpNameLength` beside the code that names the copies, and checks every name against it as it builds. The longest
name, `SmallKey_GerudoTrainingGround`, has 29. A chest's raise showed a name of 38 characters. The plan lists each copy
under `dungeon_item_copies`, and a chest, a loose spot or a gift names it as it names any item.

A copy is its item's pack with the copy's name in the two places the game takes an item's name from: the pack's
`ActorNameRef` and its `RSDB/ActorInfo` row's `ActorName`. Every other member of the pack, its animation's references
among them, and its rows in the other two tables are its item's, but for a small key's. The function that adds an item
to Link's pouch branches on the item's `PouchSpecialDeal`: the map, the compass and the boss key are `NotPushToPouch`,
which counts them for no dungeon, while the small key is `SmallKey`, which counts it for the dungeon Link stands in, and
its pouch content, `KeyItemSmallKey`, names the game's key as its `PouchActor` (read in the game's files and program).
So a small key's copy is `NotPushToPouch` in its `RSDB/PouchActorInfo` row, and its pack holds a pouch content of its
own, a child of the key's, that names the copy as its `PouchActor`, holds `NotPushToPouch` as its `SpecialDeal` and
keeps no stock, as the map's does. Its row is not stockable, as the map's is not: with the small key's row stockable, a
key and a 0 showed over Link after a copy's get, and with it not, nothing did (seen in the game by an agent). A copy of
the Forest Temple's key made that way counted for that temple from Mido's chest (seen in the game by an agent). From a
save that held the count as the chest's autosave wrote it, the temple's first locked door opened and took the key (seen
by an agent). A loose spot's pickup of a copy names the copy in both places too, as a pickup gives the item named in
those two places and not its `PouchActor` (seen: a pickup whose `PouchActor` alone named the copy gave the game's
compass). Each copy has its item's picture and shadow under its own name, `UI/Tex/Icon/<copy>.bntx.zs` and
`UI/Tex/IconSh/<copy>_Sh.bntx.zs`, as the game finds an item's picture by the name its `ActorNameRef` gives. Each takes
the size table row of the game's own picture it copies: the game gives every picture under those two folders its size
rounded up to 32, plus 8,264 (measured over the update's 257 rows).

A mod with a copy carries one more part of the program patch. `AwardDungeonItem`'s branch for an item that is none of
the game's three goes to a routine at `0x3C46500`, in the 772 bytes up to `0x3C46800` that no built-in patch of Lichii
writes (`src/core/file_sys/patch_manager.cpp` at the fork's `nx2` `b1510716d3`, read 2026-11-30). For an item named
`Map_` or `Compass_` and a place, the routine builds the saved value's name, such as
`DungeonInfo.ForestTemple.IsGetMap`, hashes it with the game's mmh3 (`0x1739E0`) and sets the Bool by that hash
(`0x682B20`), as the game's own flow action that sets a value by its name does (read in the program). It is 204 bytes of
code and 49 of strings. A mod with a boss key copy also carries the routine's part for boss keys at `0x3C46600`, 72
bytes of code and 22 of strings, and the routine's branch for a name that is neither a map nor a compass goes there. For
an item named `BossKey_` and a place it sets the place's `IsGetBossKey` the same way, then the unsaved Bool
`0xFA99A9B8` that the large chest's boss key node sets after the boss key (read in the program). A mod with a small key
copy carries the routine's part for small keys at `0x3C46660`, 116 bytes of code and 57 of strings, and the branch for
a name the part before it does not take goes there: the boss key part's, or with no boss key copy the base routine's
after the compass. For an item named `SmallKey_` and a place, it does what the game's key counter does for a key found
(`0x3283160`): it adds 1 to the place's `SmallKeyNum` and `SmallKeyTotalNum` by their hashes, with the function the
game's flow action for adding to a value by its name calls (`0xFC42D0`), and sets its `IsGetSmallKeyOnce`. It leaves
out two things the game does for its own key (all read in the program). The counter also passes
`Item_Dungeon_SmallKey`, 1 and 7 to `0x110D0B0` when the object at `[0x4E6B718]` exists; what reads that is unknown.
The pouch add's key credit sets `UI_RequestSmallKeyCountUpDemo` after the counter (`0x33AC500`), which asks the key
panel to count up to the count of the place Link stands in; a copy found outside its dungeon would count up a number
that is not its own. The three parts end at `0x3C4670D`, 243 bytes short of the room's end. No item of the game has a
name that starts with any of the four. A mod with no copy carries none of it, so its program patch is the one the game ran
before.

A mod whose small keys fit any lock carries, in place of the part for small keys, which it never needs, a routine that
keeps one shared count at `0x3C46660`: `DungeonInfo.FinalBattleField`'s `SmallKeyNum` and `SmallKeyTotalNum`, a saved
place of Ganon's last battlefield that no lock or key of the game counts (read in the game's files). Six words of the
game go to it. The pouch add's credit of a small key to the dungeon Link stands in (its call of `0x33AC500` at
`0x1110758`) and the large chest's key node's search for that dungeon (`0x28CB3B0`, and the branch after it) call its
key found, which adds 1 to the count and its total by their hashes (`0xFC42D0`), sets `IsGetSmallKeyOnce` of the eight
dungeons with locks and of the Gerudo Fortress, the mark the map page asks before it shows a place's keys, and sets
`UI_RequestSmallKeyCountUpDemo` as the game's credit does. The key counter (`0x3283160`), which a lock calls to spend a
key, takes one from the shared count while it holds one, as the game's counter does for a dungeon. The getters of a
place's count (`0xB2B260`) and total (`0x3282D00`), which a lock and the map page read, answer the shared ones, read by
hash (`0x837070`). The counter and the getters are reached only by calls, never through a pointer in the program's data
(measured). The routine is 224 bytes of code and 44 of hashes, and ends at `0x3C4676C`, 148 bytes short of the room's
end, so it fits beside the map routine and the boss key part. `llvm-mc` and `ld.lld` make the same bytes from its
source, linked at `0x3C46660` against the program, and each word the six replace is the program's own (measured). The
Treasure Chest Game keeps its keys in `MiniGame_SmallKeyNum`, a count of its own that its doors read and spend by name,
and the routine leaves it alone (read; seen by an agent with the routine at `0x3C46500`: the keeper's key and a door
moved only that count).

With "Maps and compasses" at "Any dungeon", "Overworld" or "Anywhere", every map and compass of a shuffled dungeon is
such a copy wherever it lands, in its own dungeon too, as SoH names each for its dungeon once they may leave it. Its
name puts the dungeon first, by the game's name for it in `remake/places.tsv`: "Lord Jabu-Jabu's Belly Map". Its get
line is the game's with the dungeon after the item, as a sentence in the game names it: "You found the dungeon map for
Lord Jabu-Jabu's belly!", "You found the compass for Dodongo Cavern!". A hint names it as its get line does, with no "a"
before it: "the compass for the bottom of the well". Its caption names the dungeon where the game's says "the area" or
"this dungeon". A dungeon unticked under "Shuffled dungeons" keeps the game's own map and compass, under the game's
names, in its chests.

The fill places them as SoH does. Once the songs and the rewards hold their places, "Any dungeon" and "Overworld" place
each dungeon's map and compass in turn with the logic, among the dungeons' places or the others. "Anywhere" leaves them
to the last fill, with no logic; till then they wait out of the pool, as a step before it would put them on any holder.
One filter in `fill.cpp` keeps them to the holders a copy was seen given by, counted for its dungeon and held up in
Link's hands from: a chest, a loose spot, a cow, and a gift whose event flow names its item by `ActorName` or
`TakenRewardActor`. A Gold Skulltula's token, a song place, a reward's scene, and a gift named by a minigame's
`ReveiveItem` or a business scrub's `Value` were not seen, and Saria's scene, which names its item by `Actor`, shows its
own ocarina in Link's hands; they take none. The shops keep every dungeon item off their shelves.

Seen in the game by an agent, with this patcher's mods, each copy counted for its own dungeon: from a small chest
(Mido's top right) and from the House of Skulltula's first reward, a map held up in Link's hands; from a large chest
(the Kokiri Sword's), a compass held up from the chest; from the Gerudo Valley cow, a compass held up in Link's hands.
From the Gerudo Fortress cow a map counted with nothing seen above Link, and the game's own map showed nothing there
either, while a Purple Rupee did. From a loose spot (the crater's wall) a compass counted with its words and nothing
held up, as the game's own compass there. From Saria's gift a compass counted while Link held the scene's own ocarina.
Seen by a player, with this patcher's mods: the House of Skulltula's first reward held up Lord Jabu-Jabu's Belly's map
under "You found the dungeon map for Lord Jabu-Jabu's belly!", and the game's autosave and a save made through its menu
hold it; Zelda's gift in the castle courtyard held up the Water Temple's map under "You found the dungeon map for the
Water Temple!" and counted it, while her scene still drew her own letter in her hand as she handed it over; and the
Great Deku Tree's page of the map, with a copy of its compass counted, shows the compass in its slot and two chest
marks.

With "Boss keys" at "Any dungeon", "Overworld" or "Anywhere", each of the five temples' boss keys is such a copy
wherever it lands, as `BossKey_ForestTemple`, and so is Ganon's with "Ganon's boss key" at one of the three, as
`BossKey_InsideGanonCastle`. Its words are made as a map's: the name puts the dungeon's name before the item's word,
"Forest Temple Boss Key", and the get line, the caption and a hint name the dungeon as the game's sentences do, "You
found the boss key for the Forest Temple!" and "...where the boss of the Forest Temple lurks!". Ganondorf's Castle's
items take the castle's name as its sentences give it, as its own name, "Inside Ganondorf's Castle", names where its
banner shows: "Ganondorf's Castle Boss Key", "You found the boss key for Ganondorf's Castle!", and a hint names "the
boss key for Ganondorf's Castle".

The generator sets SoH's `RSK_BOSS_KEYSANITY` and `RSK_GANONS_BOSS_KEY` from the two rows. Of SoH's code in Kaepora, the
fill, the starting items (at "Not needed") and the test of a major item read them, and the lines of the fill and of
`settings.cpp` for SoH's trigger choices of Ganon's key read `RSK_GANONS_BOSS_KEY`, at choices no row sets. A boss key
that may leave its dungeon is a major item, so a hint may name it, as SoH's do, each key by its own row. SoH's test
tells Ganon's key by get-item number `0xAD`, which is the Bottom of the Well's map, while Ganon's key is `0x9A`: there
Ganon's key follows the temples' row, and the well's map follows Ganon's. Upstream SoH has the same two lines at
`051e497`. Kaepora's copy tells Ganon's key by its own item.

The fill places the boss keys as SoH's `RandomizeDungeonItems` does, after the songs and the rewards and before the maps
and compasses: the boss keys of "Any dungeon" at once with the logic among the dungeons' places, and those of
"Overworld" among the others. Those of "Anywhere" stay in the pool, so that every step before counts them held, and go
first among the advancement items, among the same holders as a map: a chest, a loose spot or a gift that takes a map, a
cow's among them. A boss door opens on its dungeon's `IsGetBossKey`, which the copy sets wherever it is found: seen for
the Forest Temple's door and the one at the top of Ganon's tower, inferred for the other four, whose doors run the same
AI, `BossDoorChainLock`, which reads the value of the dungeon Link stands in.

Seen in the game by a player, with a mod of this generator and patcher (2026-11-30): in a new game, Mido's top right
chest gave the Forest Temple's copy, held up over Link's hands with "You found the boss key for the Forest Temple!", and
his top left chest gave Ganon's, and that new game's autosave holds both dungeons' `IsGetBossKey`, counted by the game.
The player then loaded two saves made from an agent's autosave, written after Mido's chest gave the Forest Temple's copy
in the agent's run. In the first, Link stands before the Forest Temple's boss door with that count the game's own, and
the door showed "Open" and opened, the temple never visited. In the second, Link stands in Ganon's tower with Ganon's
count set by hand to the value the copy wrote in another run of the agent's, and the boss door at the top of the tower
opened. Seen by an agent: Mido's top right chest counted the Forest Temple's copy for that temple alone, and the House
of Skulltula's first reward held Ganon's copy up at once and counted it. A large chest, a loose spot, a cow and a gift
named by `ActorName` hand over a boss key copy by the path they hand over a map's or compass's, by its name, which the
map and compass copies above were seen to take.

Read in the game's files: only the large chest's own scene writes a boss key's value, for the dungeon Link stands in,
and nothing writes or clears a dungeon's `DungeonInfo` values when Link enters it. A first visit writes only
`IsVisitLocation`. Seen in the game by a player: the Great Deku Tree's compass copy, found in Mido's house before the
tree was ever entered, stayed in that same record after the player's first walk into the tree, and the tree's map page
showed it.

Not seen: a boss key copy found inside another dungeon, as most are at "Any dungeon". Read in the program: found in the
Forest Temple, the Fire Temple's copy sets the Fire Temple's `IsGetBossKey` alone, which is saved, so the Forest
Temple's boss door stays chained. The unsaved request the copy sets after it is read by the HUD's key panel alone, no
boss door or map page: the panel plays its appear once, as for the game's own boss key, and clears the request at once.
Whether that appear shows the boss key's picture is not read.

With "Small keys" at "Any dungeon", "Overworld" or "Anywhere", each small key of a shuffled dungeon is such a copy
wherever it lands, as `SmallKey_ForestTemple`, the two keys of the loose spots too once "Loose items" shuffles them. Its
words are made as a boss key's: "Forest Temple Small Key", "You found a small key for the Forest Temple!", and the
caption "You can use it to unlock doors in the Forest Temple, / but it won't fit locks you find elsewhere.", which stays
true of a copy. A hint names "a small key for the Forest Temple".

The generator sets SoH's `RSK_KEYSANITY` from the row. Of SoH's code in Kaepora, the test of a major item, the starting
items and `Logic::IsFireLoopLocked` read it (read). A small key that may leave its dungeon is a major item, so a hint
may name it, as SoH's do. The starting items read it at "Not needed", which starts every key in hand as before, and at
"Vanilla", which adds keys only for the Spirit Temple's Master Quest layout, which Kaepora never has. SoH's
`IsFireLoopLocked` locks the Fire Temple's lowest door once keys may leave the temple, and then asks all eight keys at
it. Every mod opens that door (above), so Kaepora's copy returns false whatever the row says, and the temple's rules
keep counting the key SoH counts for the open door. Of Kaepora's own code, the fill's dungeon step assumed a key stays
in its dungeon; it leaves a key that may leave to the later steps (read).

The fill places them as SoH's `RandomizeDungeonItems` does: the small keys and boss keys of "Any dungeon" together, with
the logic, among the dungeons' places, and those of "Overworld" together among the others, before the maps and
compasses. Those of "Anywhere" stay in the pool and go with the boss keys first among the advancement items. They go
only to the holders a map, a compass or a boss key may go to.

A key-order search finds no order of spending keys that shuts a player out of a dungeon whose keys may lie outside it
(measured on this generator's rules and tables, 2026-11-30). For every way of putting a dungeon's keys among the places
a seed can put them at that the logic accepts, with any number of them outside the dungeon, no order of opening its
locks leaves a player with no key while a place the logic claims is out of reach. What the searches model: each lock
is a door that opens once, Link may open any locked door he stands at while he holds a key, and a key outside the
dungeon is in hand from the start. The places are the dungeon's shuffled chests and loose spots in `remake/chests.tsv`
and `remake/loose_items.tsv`, its boss's heart container and Ganon's tower's chest among them, and for the Spirit
Temple the two hand chests in the Desert Colossus's files too. Six dungeons are searched with every other item held and
both ages acting at once. The Gerudo Proving Grounds is searched for an adult with every item, and with each of seven
kinds of item missing. The Spirit Temple is searched on the generator's own compiled rules, child and adult apart, with
every item and with each of 240 cases of one item found only at one of its places. What they leave out: a key outside
that the player finds only late, which holds him to fewer keys than the search's; the six dungeons with an item
missing; and places outside the dungeon's own rule file.

| Dungeon | Keys | Places | Placements | Accepted | Unsound |
| --- | --- | --- | --- | --- | --- |
| Forest Temple | 5 | 13 | 2,380 | 402 | 0 |
| Fire Temple | 8, and the one SoH counts for the open door | 17 | 65,536 | 47,605 | 0 |
| Water Temple | 4 | 10 | 386 | 349 | 0 |
| Shadow Temple | 5 | 16 | 6,885 | 2,556 | 0 |
| Spirit Temple | 5 | 16 | 6,885 in each of 241 cases, 1,659,285 in all | 253,076 | 0 |
| Bottom of the Well | 2 | 13 | 92 | 92 | 0 |
| Gerudo Proving Grounds | 9 | 22 | 1,097,790 in each of 9 cases | 2,036 to 695,860 by case, 695,860 with every item | 0 |
| Ganondorf's Castle | 1 | 12 | 13 | 12 | 0 |

Seen in the game by an agent, with this patcher's mods, each value read in the game. Mido's top right chest held the
Forest Temple's copy up over Link's hands with its two lines and counted it for that temple alone, its `SmallKeyNum`,
`SmallKeyTotalNum` and `IsGetSmallKeyOnce` each 1, and the game's autosave holds them so, with the temple never visited.
His top left chest did the same for the Fire Temple's copy beside it. From a save with both counts set to 1, as those
autosaves hold them, the Forest Temple's first locked door opened and took the Forest Temple's key, the Fire Temple's
staying 1, and the Fire Temple's first locked door took the Fire Temple's, the Forest Temple's staying 1; from the same
counts, a first walk into the Fire Temple left both as they were. Two of the Fire Temple's copies, one in each of Mido's
top chests, counted 1 and then 2: the second run started from a save set to the values the first run's autosave holds,
and its own autosave holds 2. From a save set to those 2 keys, the temple's first locked door took one, and from a save
set to the 1 left, with that door open, the big lava room's door to the lava geyser room took the other, the total
staying 2. In the Forest Temple, its first room chest's copy counted 1 for the temple, and the map's page showed one
small key. From a save with that count, the map's page showed one small key, the temple's first locked door took it, and
the page then showed none. The Forest Temple's first room chest held up the Fire Temple's copy and counted it for the
Fire Temple alone, a key the unmodified game never gives inside another dungeon. The crater's wall spot gave the Water
Temple's copy, "You found a small key for the Water Temple!", and counted it. A lock reads and spends the count of the
dungeon Link stands in, so one dungeon's key opens no lock of another (seen in the game without a mod, above), and no
number showed over Link while a lock took a key.

When a copy's row was stockable, as the small key's is, a key and a 0 showed over Link after the copy's get: in Mido's
house, and in the Forest Temple with its count at 1, with or without `UI_RequestSmallKeyCountUpDemo`. With the row not
stockable, nothing showed, and the copy counted as before. Neither the game's own key nor a map's copy showed one (all
seen by an agent). Where the game shows a dungeon's key count while Link takes a key, spends one or walks in is not
settled: after its own key's get nothing showed, at a lock nothing showed, and what sets the key panel's two show flags
(`0xA69458` and `0xA68B54` in the program) is not read.

Not seen: a gift's scene that shows a small key copy. The Light Arrows scene's start, at which the gift scenes' own
looks reached control, did not reach it in three runs by an agent, two with a mod whose scene gives a copy and one with
a mod that leaves the scene alone, and Darunia's dance did not start in two.

With "Small keys" at "Any key fits any lock (experimental)" there is one kind of small key: the game's own, found
anywhere and good at any locked door. The fill and the logic are those of "Anywhere": the fill deals each key to its
dungeon as SoH's Anywhere places "Forest Temple Small Key", and a lock of a dungeon opens in the logic once the keys
dealt to that dungeon are found, so a seed draws as it would at "Anywhere": the same places, route and hints but for the
keys' names (measured over seeds 1 to 50 at the defaults and 1 to 30 with every shuffle, each twin ending at Ganon with
its route in reach and only true hints, and each seed patching; none needed another attempt). Only the game differs. The
plan gives the game's own small key wherever one lies, so the mod holds no copy of one, and the program patch keeps the
shared count above. So the seed promises keys enough for the locks it needs: spending each key in the dungeon it was
dealt to always works. It promises nothing about a key spent on a lock the seed does not need yet.

The Gerudo Fortress is counted in. Its four cells are a dungeon's own locks, `Obj_DoorChainLock_A_01` in
`DungeonSwitchShutterWithChainLockSet` modules, reading the count by `QueryDungeonGetSmallKeyNum` and spending it by
`OneShotDungeonUseSmallKey`, and its thieves' keys, `Obj_Dungeon_SmallKey_GerudoFortress_01` to `_04`, are pouch items
of the kind `SmallKey` (read). So under the shared count a thief's key raises it, and a cell spends from it (seen by an
agent, below). The logic needs nothing more for it. The four keys stay where the game has them, one by each cell, and
SoH's rules for the hideout ask all four at the rescue, after each cell's thief is beaten, so spending each thief's key
on its own cell is the dealt order there too. The spoiler log and a hint name every small key "Small Key", a thief's
too, as the game does: the dungeon the fill dealt a key to means nothing in the game. A new game starts the shared count
at 2, two spare keys the logic does not count, and marks every place with locks as having had a key, so the map page of
each of the eight dungeons with locks shows the count from the start (the four without keep their mark at 0, and their
pages were not looked at).

The small key's caption, `Item_Dungeon_SmallKey_GetCaption`, said "You can use it to unlock doors in this area, / but
it won't fit locks you find elsewhere.", which the choice makes false. A thief's key shows the same caption, after "You
found a small key!" (seen; the English packs hold no other line that says a key won't fit). The choice writes "You can
use it to unlock a door in any dungeon / or a cell in Gerudo Fortress." in both English packs; the other languages keep
the game's line. In the tracker's dungeon block one cell takes the place of the eight dungeons' small keys:
`DungeonInfo.FinalBattleField.SmallKeyTotalNum` out of 45, the 39 keys of the dungeons, the fortress's 4 and the 2 a
new game starts with. A carpenter free from the start under "Gerudo Fortress" brings no thief's key, so the new game
starts the total at one more for each, and the count of keys held at 2: the total reaches 45 from the save alone, and
the cell reads no setting of the seed. It starts the block's one row, and the six boss keys follow it, each under its
dungeon's label. The Treasure Chest Game's keys keep their own count.

How often some order of spending strands a player was measured on a model of the worst player, from the design of this
choice, with the fortress added (scripts kept outside the repository). A player's state is the keys spent at each of the
nine places with locks. What he reaches is the generator's own search with a place's rule passing when its count, less
the Fire Temple's open door, fits within the keys spent there; SoH's counts are the worst case over every order inside a
dungeon (measured with keys outside, above), so that is what any player who spent that many keys there reaches. He can
spend one more key at a place whose count the search asked for and did not meet, while he holds one: keys found, and the
spare keys, less keys spent. Every state the spends reach is searched; a state strands when he holds no key and Ganon is
out of reach. Seeds 1 to 50 at the defaults with the choice, and 1 to 100 with the two spare keys (draws equal to
"Anywhere"'s):

| Spare keys | Seeds some order strands | Locks open at the earliest strand, smallest and median |
| --- | --- | --- |
| 2, as the choice starts | 9 of 50, 15 of 100 | 26 and 32 of 41 over 50 seeds, 26 and 33 over 100 |
| None | 21 of 50 | 23 and 31 |
| None, each key only for its own dungeon's locks (the control) | 0 of 50 | - |

No search reached its limit of 300,000 states. The control finds no strand, as SoH's sound rules require, so the model's
own shortcuts invent none. The risk is late in a seed: no strand comes before 26 of the 41 locks are open with the two
spare keys. How many keys short each strand is was searched exactly, as every order of spending from that state with one
key more in hand, then two, and so on, over seeds 1 to 50: of the 589 strand states of the nine seeds, 385 are one key
short, 165 two, 24 three, 11 four and 4 five, and each seed's earliest strand is one key short. No strand leaves a cell
of the fortress shut, and none stands at one: in every strand the four cells are open, and the player stands at a lock
of the Forest Temple (563 of 589), the Spirit Temple (335), the Fire Temple (281), the Gerudo Proving Grounds (248) or
the Shadow Temple (243), among others. A thief's key spent in a temple is one more key spent where it was not dealt,
which these searches hold. Seen in the game by an agent, with this generator's and patcher's mods: Mido's top right
chest, a small chest, and the Kokiri Sword chest, a large chest, each gave the game's key with "You found a small key!"
and the new caption and raised the count from the 2 a new game starts with to 3, and the first chest's autosave holds 3
and 3; with the count set to 0, the Forest Temple's first room chest raised it to 1, the temple's own count staying 0,
and a thief's key raised it to 1 with the same two lines, the fortress's own staying 0. From saves set to what those
runs left, the Forest Temple's map page showed a key and 3, its first locked door took one and the page showed 2; the
Fire Temple's showed 1 and its first locked door took the key the Forest Temple's chest gave; the Forest Temple's door
took the thief's key alone; and with the two spare keys and no thief's key, the first carpenter's cell opened, 2 to 1.
No number showed over Link after a key was found, outside every dungeon or inside one. A new game started from the
title's menu, with the count set to 0 in the running game before, held the count and its total at 2 and every place's
mark, and the game's own autosave of the new game holds them so; from a save with those two keys, the Forest Temple's
first locked door took one, 2 to 1. A save made from the menu with the count at 3, the count then set to 7 in the
running game, and the save loaded back from the menu gave 3 again.

## What a new game starts with

A plan's start items name items as a chest or a gift names them. For each, the patcher writes what a find of it writes
in a save, from the item's row in `RSDB/PouchActorInfo` (measured in saves the game wrote after real finds; some saves
from before them were made by hand):

- The records go to the actor the item's pack names in `Components.ActorNameRef`: `Item_Range_Bow` names
  `Weapon_Range_Bow`, and `TBox_ArrowBundle_Large` names `Obj_ArrowBundle_Large`. Each such item's row equals its
  actor's in every field a start reads (read).
- Every item counts its find in `IsGet` and `HavePlayedGetEvent`, and one in `PouchData.<actor>.StockNum` where the
  list holds that count. An item listed again is found again. A row with a `FixedMaxNum`, the Gold Skulltula token
  (100) and the magic bean (10), adds one to its count with each find, up to that number, as a bean's get does (read).
  A seed's started tokens and its pack of beans are that many finds.
- A rupee raises `PlayerStatus.CurrentRupee` by its worth, its bundle of green rupees, up to the wallet's limit. The
  start holds the child wallet's limit of 200, which the start sequence gives every new game anyway.
- A bundle counts its own find in `IsGet`, and its ammunition's in both records, and adds the ammunition up to the
  limit the start holds, none when the start holds no container. Sticks and nuts bring their small bag.
- A bottle takes the first free of five slots: `PlayerStatus.AssignableItem.BottleInfo.Bottle<A-E>.IsValid`, the slot's
  pouch count `PouchData.Bottle<A-E>.StockNum` at 1, and a filled bottle's `BottleItem`, such as `MaxMilk` or `Letter`.
- A Piece of Heart counts one toward the next heart and adds one to an Int the save names only by its hash,
  `0x0e34c167`. What else that Int counts is not known. A plan's start value may name a value by its hash this way,
  and a value named twice, by its name or by its hash, is refused.
- A cure the pouch does not keep, such as the Large Magic Jar, writes only its played flag, as its find does.
- A song counts its find in `IsGet` and `HavePlayedGetEvent` alone, the only records of a song that changed in eight
  pairs of saves the game wrote around lessons (measured). The list holds no pouch count for a song.

A plan's start value is `true`, `false`, a whole number, or `{"choice": "<name>"}` for an Enum of the list, such as a
quest's step: `"Step_SageOfSpirit": {"choice": "Step02"}`. The patcher refuses a name the Enum's own list of choices
lacks.

Every seed starts true the nine values that lock the Fire Temple's chests in Goron cells, `Npc_Goron_001_Delete` to
`Npc_Goron_005_Delete` and `Npc_Goron_007_Delete` to `Npc_Goron_010_Delete`. Only a Goron's rescue talk sets his value,
and the game takes the Goron away once the Fire quest is complete, so in the game a chest left before Volvagia's warp
stays locked for good (read; see "Quests").

A seed starts with one of the five warp songs that land outside Kokiri Forest (the Bolero, the Serenade, the Requiem,
the Nocturne and the Prelude) only with "Kokiri Forest" at "Open" or "Closed Deku". In a "Closed" forest the Kokiri at
the bridge's forest end stops young Link walking in from Hyrule Field until the Deku Tree is done, as he stops him
walking out. Seen in the game, by an agent and in a player's look: with `KokiriForest_Npc_Kokiri_007_Child_Blocker_00`
set (it read 1 at the Kokiri), Link walked from the field over the bridge to the Kokiri, who said "I won't let you
pass!", and got no further; with it cleared, the agent's walk went on into the village. Saria's scene on the bridge
plays the first time he walks in, then puts him back in the field. So a warp song that took him out before the Deku Tree
would leave him outside. The Minuet lands in the Sacred Forest Meadow, from which the rules walk a child up the ladder
above the maze and home through the Lost Woods, over no bridge (read), so it starts in any forest.

Some started items need more than their records, each as SoH's own game starts it (read):

- Zelda's Letter also starts `Npc_Hylia_Soldier_003_GateOpen`, which Kakariko's gate guard writes when he takes the
  letter, as SoH's game sets its guard's flag for a started letter. The gate and the Happy Mask Shop's keeper and door
  read it. The guard's take also writes the Fire quest's DeathMtTrailIn, which only lines and the module every mod
  replaces read; with the flag started the quest stays Ready until Zelda's Lullaby opens Darunia's door (read). The
  first walk up the trail, which writes DeathMtTrailNpc in the game, plays in no seed (see "What a new game starts
  with"). A flag written into a save opened the shut gate without the guard's scene (seen).
- Magic Beans are ten finds of a bean, and `Get_MagicBeans` starts at 10: the bean seller counts his sales there and
  sells one bean each, ten in all (`Npc_Hylia_047_Child`), as SoH's game marks him sold out.

A seed starts with the Weird Egg, Zelda's Letter or the Biggoron Receipt only while it shuffles the place that gives
it: "Malon's Egg", "Zelda's Letter" or "Biggoron Quest". SoH adds a started egg or letter only while it shuffles them,
and a kept place hands over one of its own. With her place kept, Zelda's letter would also count Zelda met in SoH's
logic, which the remake has no record of but the castle quest's Complete, which would lose Malon's gift. With
Biggoron's place kept, his wait's record stays 0 until the eye-drops scene, and he refuses a receipt until then (seen),
while SoH's logic would give his sword for the receipt at once.

The start sequence, `Sequence/SetPouchAndStatusForGameStart`, sets `Life` and `MaxLife` to 12 and `MP`, `MPEconomy`
and `MPMax` to 0 after the list's defaults (read), so start values cannot carry them. A plan names the hearts a new
game starts with, from 1 to 20, as SoH's setting does. A start of other than three hearts, or that holds a Heart
Container or an item that brings magic, sets the sequence's own numbers in place: life and its limit 4 for each heart
and each Heart Container, at most 20 hearts, as the game's own limit of 20 (inferred from the program), and `MP` and
`MPMax` ten times the largest `MPMax` of a started item's row, the meter full. A Heart Container's find raised
`MaxLife` by 4 and filled `Life`, a first find of an item whose row's `MPMax` is 24 set both 240, and the Great Fairy's
gift of doubled magic, whose row holds 48, set both 480 (measured). Her two gifts of magic write nothing else beside
their records, the improved spin attack included (measured in a save after both, read in the program).

A started Big Poe takes a bottle slot with the content `BigPoe`, as a caught one. The poe collector counts any bottle
that holds one, with no record of the catch (read), and bought two set by hand (seen).

Seen in the game by an agent, with a mod that starts a thing of each kind: a new game started from the title showed
five hearts, a meter twice the single gift's length, and in its menu the Biggoron Sword, the Lenses of Truth, Din's
Fire, ten beans, Ruto's Letter and three empty bottles. Its records read both magic gifts, 30 tokens and
`Get_MagicBeans` at 10. In saves set to that new game's life and meter, Din's Fire cast and shortened the meter, the 30
tokens bought the House of Skulltula's 10-token reward, and a fourth Piece of Heart over the five hearts made a sixth.

A start does not write what a find writes beside these: a sword or a shield in Link's hand (`PlayerStatus.EquipWeapon`,
`EquipShield`), the menu's counts (`UI_GetAssignableItemNum`, `UI_GetWeaponShieldArmorNum`), an item's place among the
items a button can take, or the first item a button takes, or two counts a token's find raises beside its own, Int64
`0x15ea6aa2` and Int `0x080c4764` (measured). The House of Skulltula reads only the token's own count (read). A started
sword goes on from the menu and swings (seen in an earlier look). The start refuses the dungeon items, the Treasure
Chest Game's key and the Great Fairy's gift of halved damage, whose find also sets `PlayerStatus.IsDefenseUP`
(measured). No seed places them where a start gives: the dungeon items go to their own dungeon's chests, the game's key
stays in its unshuffled chests, and the fairy's gift goes to chests only.

## Effect colors

The game plays an effect, such as the glow on the sword while a spin is charged, through its effect link file,
`ELink2/elink2.Product.110.belnk`. It reads the update's file and not the base game's `.100` (inferred: a mod that
changed only the `.110` file changed the effects' colors). The file is an XLNK resource of version 0x24. Its users are
the things that play effects, each named by the CRC-32 of the name the program gives it, such as `NormalArrow`,
`Npc_Navi` and `Weapon_Sword_Kokiri`. `Player` is the child (seen: coloring its calls colored the child's spin).
`Player_Adult` is the adult by its name, and no look has colored its calls (inferred). Each asset call of a user plays
an effect set of an `Effect/` bundle, with a record of parameters that other calls may share. Among the parameters
are `Red`, `Green` and `Blue`, which the game's own file sets on 1,282 asset calls: the poison bog's splashes are the
water splashes played with (0.349, 0.996, 0.184) (read). All but four of the game's 17,176 asset calls name their
effect set in `RuntimeAssetName`. The four are three calls of `Dm_Locator` (`Dm_ForestTemple_BossOut_C06` to `_C08`)
and one of `Dm_Npc_Hylia_Rauru` (`Dm_SageRoom_0020_Dust_Light_01`). Each sets `DelayResolveEset`, and how the game
finds their effect sets is unknown (read).

`SetEffectColors` (`patcher/effect_link.h`) gives every call of a user that plays a named effect set a Red, a Green and
a Blue. It matches a call by its `RuntimeAssetName`, so no color reaches the four calls that name none. Calls share
their parameters (17,176 asset calls share 10,366 records), so no record changes in place. Each record a colored call
uses is copied to the end of the record table with the three values set, once for each color it takes, and the call
points at the copy. A value that the direct value table lacks is added to its end. Everything after those two tables
moves by the bytes added, so the header's file size, its counts of values, records and direct values, its five positions
and every user's position change with it. Nothing in a user holds a position in the file (read). The header's count of
values is the number of values the records hold, as in the game's own files (measured on `.100` and `.110`). With no
color, the file is the game's byte for byte. The game's size table row for the file is its size rounded up to 32, plus
264 (`EffectLinkOverhead`).

When it plays an effect set, the game multiplies each channel of the set's own colors by the call's value (read in the
set's compiled programs, and measured in a frame: the values reach the parameter block of the set's instance). So 1
keeps a channel, a value above 1 brightens it, and a channel the effect does not draw stays dark. Which channels each
part of an effect reads is compiled into its program in the `Effect/` bundle.

- Seen in the game by an agent, with this writer's file: the child's spin and charge sets, the spin's light and its
  push on the ground's mist and the water at (0, 2, 0) turned the blade's glow and some of the spin's sparkles green
  after the button was let go, and lit Link and the ground green, while the large swirl over the ground and the
  sparkles in it stayed light blue. So the spin's line light, `Ply_Attack_Rotation_Light_00` and `_01`, takes the color
  too (inferred: with its in-line color in `Effect/static` set to red and no call colored, it lit Link red). With a
  prototype's file, at (2, 0.5, 0.5), nothing turned red.
- Seen in the game by a player, with a prototype's file for the same calls and the line light's in-line color made
  green as well: the glow on the sword turned green while the button was held, and the swirl and its sparkles stayed
  light blue.
- Read and unseen: Din's Fire's flames, Nayru's Love's barrier and Farore's Wind's body read only alpha and keep
  their colors; their sparks, edges and glows read the color. Each part's program was read; which program belongs to
  which part is inferred. The sword's trail is `Wpn_Sword_Slash_00`, which five of the six `Weapon_Sword_*` users play,
  all but `Weapon_Sword_DarkLinkSword`, as `Item_DekuStick` and three enemies do (read).
- Out of the file's reach: the spin's large swirl, whose color is compiled into its programs in `Effect/static`. The
  spin's entries color it there, as the end of this section says.

`effect_colors.tsv` gives each effect entry of `colors.tsv` the calls that take its color: a row for each user and
effect set, with the set's own color in linear light, its brightest channel at 1. A chosen color becomes each call's
Red, Green and Blue as the color in linear light divided by that call's own, channel by channel, in steps of 1/4096, so
each call draws its own color at the chosen one, and one entry's calls may hold different own colors. Every call of an
entry takes the color, whatever it is. An effect's color is its light, so an effect entry's random color keeps the hue
the seed draws at full brightness, its largest channel at 255; a picked color is taken as it is. An entry's color in the
window's Vanilla swatch is its first row's own. With every effect entry at Vanilla, a mod has no effect link file. The
entries, with SoH's entries each stands for:

- Spin Attack: `SpinAttack.Level1Secondary`, named Spin Attack, the spin without magic, and
  `SpinAttack.Level2Secondary`, named Improved Spin, the spin with magic, each SoH's primary and secondary of its level
  in one. The names are the game's: "Spin Attack", and the gift that adds the magic, "Gift of Improved Spin". The first
  is the calls the child (`Player`) and the adult (`Player_Adult`) make under `Charge` and `RotationCut_Charge`: the
  glow on the blade (`Ply_ChargeLv2_Loop_00` to `_02`), the sparkle at its tip (`Ply_ChargeLv2_Omen_00`), the spin
  (`Ply_Attack_Rotation_00`) and its light (`Ply_Attack_Rotation_Light_00`). The second is those under `ChargeFull`
  and `RotationCut_ChargeFull`: `Ply_ChargeLv2_Start_00`, `Ply_ChargeLv3_Loop_00` to `_03`,
  `Ply_ChargeLv3_Omen_00`, `Ply_Attack_Rotation_01` and `Ply_Attack_Rotation_Light_01` (read: the calls' paths). The
  Great Fairy's scene when she gives the gift plays some of each with Link's calls, so it shows both colors. Own color:
  the spin's light blue, (0.122, 0.552, 1), its line light's in-line color in `Effect/static`, for every call. Each
  entry colors its swirl in `Effect/static` too.
- Trails: `Trails.KokiriSword`, `MasterSword` and `BiggoronSword`, SoH's, as `Wpn_Sword_Slash_00` played by
  `Weapon_Sword_Kokiri`, `Weapon_Sword_Master`, and `Weapon_Sword_Biggoron` with the Giant's Knife,
  `Weapon_Sword_Giant` and `Weapon_Sword_BrokenGiant`, as SoH's Biggoron trail holds both. Each sword plays it from
  its own `Effect/Weapon_Sword_*` bundle, whose trail program reads every channel (read). Own color: white, as the
  trail is drawn.

- Navi: `Navi.IdleSecondary`, named Beside Link, SoH's Idle Secondary; `Navi.NPCPrimary`, named At a Person or Thing,
  SoH's NPC and Props entries in one, as the remake has one look for both; and `Navi.EnemyPrimary`, named At an Enemy,
  SoH's Enemy entries. Each is the calls of `Npc_Navi` and of `Dm_Npc_Navi`, her actor in scenes, that play these sets
  (read: the calls' paths):
  - Beside Link: under `Wait / 無し`, `Npc_Navi_Wait_00` of `Effect/static`, and in scenes `Npc_Navi_Wait_01` of
    `Effect/Dm_Npc_Navi`. Each takes the call's color with no factor in its outer glow and draws its core between its
    in-line colors, (1, 0.9, 0.7) and (0.65, 0.62, 1), and its light is (0.75, 0.95, 1): own color white (read with
    nvdisasm in programs 378 and 380 of `Effect/static`; programs 0 to 3 of `Effect/Dm_Npc_Navi` read every channel).
    The fairy dust she leaves, `Npc_Navi_Trail_00` and `_01`, reads only alpha and keeps its color. The entry follows
    `Navi.IdlePrimary`, her body (`colors.tsv`'s `follows`): at Random it takes her body's color, which is a light's and
    so at full brightness, and a color picked for it stays its own.
  - At a Person or Thing: under `Wait / NPC` and `Wait / ギミック`, `Npc_Navi_LockOn_Gimmick_00` while Link holds the target
    on it (`ロックオン`) and `Npc_Navi_Attention_Gimmick_00` while she points it out (`アテンション`).
  - At an Enemy: under `Wait / 敵` and `Wait / 敵相当のギミック`, `Npc_Navi_LockOn_Enemy_00` and `Npc_Navi_Attention_Enemy_00`,
    inside Jabu-Jabu (`ジャブジャブ様のお腹`) `_01` of each, and under `LockOn_St` the burst as the target is taken,
    `Npc_Navi_LockOn_St_Enemy_00`.

  Own colors, read with nvdisasm in the programs of each set's glows and in their in-line colors: a lock-on set draws
  its core glow at (4, 0.875, 0.48) and (1, 0.1, 0.05) times the call's color (programs 343 and 359, and 363 for the
  person's set's second core; the second core of `Npc_Navi_LockOn_Enemy_01`, 353, twice that), its far glow at (4,
  0.3686, 0.2196) and (0.85, 0.05, 0) (341, 357) and its outer glow at its in-line (1, 0.3, 0.3); its own color is its
  core's, (1, 0.21875, 0.12), and so is the burst's, whose core is the same (367). One tint reaches all of a set's
  parts, so at a chosen color the core draws that color and the haze around it leans toward blue: at white, a white core
  in a faint violet haze (seen by an agent). A pointing-out set takes the call's color with no factor in its outer glow
  (315, 323, 331) and draws its core and far glows between (1, 0.9, 0.7), (0.65, 0.62, 1) and (0.6, 1, 0.75) (317, 319,
  329, 333, 335), as her plain glow does: own color white. Left at the game's colors, as their programs read only alpha:
  the circle as the target on a person or a thing is taken (`Npc_Navi_LockOn_St_Gimmick_00`) and both `LockOn_Ed` sets,
  as it is let go. Her scene sets keep the game's colors too, as no row reaches them: `Npc_Navi_FarGlow_Demo_00`,
  `_WeakSoftParticleGlow_Demo_00`, `_SlowGlow_Demo_00`, `_ColideFence_Demo_00`, `_LowAltitudeFlight_Demo_00` with its
  push on the ground's mist, `_MiasmaBody_Demo_00` and `_Miasma_Demo_00`, and her water splash, none of them in
  `Effect/static` (read).

  A pointing-out set and a lock-on set each hold a point light, an emitter of the same set, so the call's one tint
  reaches glow and light alike. The pointing-out light's in-line color is (0.75, 0.95, 1), near the set's white. The
  lock-on light's is (1, 0.6, 0.45), far from its core's (1, 0.21875, 0.12), so with one tint the light drew one color
  and the glow another: made from the light, the glow showed pink and white at a chosen white (seen by an agent) and
  gold at a chosen yellow (seen in the game: "navi is a pale yellow when just indicating over the baba and a gold when
  targeting"); made from the core, the light lit the path bright blue-white at a chosen white (seen by an agent). So an
  entry at a color writes its lock-on lights' in-line color too, as "Navi's light at a target" below says.

Left out:

- The arrows' trails. Seen in the game: "the player cannot see what you are talking about and it seems no to work".
- Navi's glow while she talks, `Npc_Navi_Talk_00` and `_01`. Seen in the game, with At an Enemy at yellow and a row for
  her talk at purple, while she talked about a Deku Baba with the target held: "here glow was different in this stage
  remember". The picture of that moment shows her yellow in a yellow-green glow, with no purple. Her talk with no target
  held has no sight of its own. Her talk's calls keep the game's colors.

Seen and not seen with these rows:

- The spin, both rows at one color, seen by an agent at its release, at red, green, blue and white, in mods whose
  effect link file `main`'s writer wrote with this tint for every spin and charge call of both users, with the child:
  the blade, the streak behind it, the sparkles and the light on Link took the color. Those mods held no effect bundle,
  and the large swirl stayed light blue. At white the blade showed white and its streak cyan.
- The charge while the button is held, seen by a player at green: the glow on the sword green. At a color with red it
  is not seen. A look cannot take a picture while a button is held: the emulator's debug server answers one request
  at a time, and a held button is one request.
- The swords' trails, seen by an agent in mods this writing wrote, at magenta (`#ff00ff`): the Kokiri Sword's in a
  child's swings at a Deku Baba, the Master Sword's in an adult's swing in the Temple of Time. In the first mod, which
  held no effect bundle, the spin at red showed the blade and the light on Link red and the large swirl light blue.
- Seen by its neighbors only: the Biggoron Sword's trail, the same call as the Kokiri Sword's and the Master Sword's
  from its own bundle, whose program reads every channel (read). Not seen: the adult's spin.
- The spin's sets hold line lights, so Link and the ground near them take the color (read; seen).
- Not explained: in one run of eight in the Temple of Time, `20261130-181316-5bt3`, with a mod that held rows for the
  arrows' trails and Navi's glows, the whole room was lit teal from the run's first picture, before any effect of a row
  played. The same mod, by its digest, with the same save and steps, run again (`20261130-181926-2hrz`), drew the room
  as the game does, as did that mod with the fire arrow's row alone and without it, and every later run in the room. The
  arrows' trail sets hold no light (read). The cause is not found.
- Navi at Mido, At a Person or Thing, seen by an agent as the target was let go after 90 frames held: at white a white
  core in a faint violet haze, and the path and rocks lit as with the game's colors (`20261207-055821-r1jw`); at yellow
  her glow yellow and the rocks near her lit yellow (`20261207-055921-zj6k`). With the game's colors she is red and pink
  there (`20261206-192846-qtot`). The mods of those runs are not kept. That they held the lights written rests on their
  records, which list `Effect/static` among their files, and on the rocks lit as in the game's own run; mods made again
  from the same seed and choices hold them (measured).
- Seen in the game, with the tint made from the lock-on light and no light written: at a person or a thing at green,
  "once locked on she goes full green and pulses green"; at an enemy at yellow, "navi is a pale yellow when just
  indicating over the baba and a gold when targeting the light is dispersed on the ground correctly".
- Not seen: her glow while the target is held, as a picture is taken once the button is let go; Navi at an enemy with
  the lights written, the burst among it; inside Jabu-Jabu; her glow in a story scene, where her actor for scenes draws
  the game's white body and its calls take the color (inferred).
- Navi beside Link, Navi and Beside Link at blue, seen by an agent: her middle blue in a pale blue glow
  (`20261207-055821-r1jw`); the game's own glow there is pale blue too. Seen in the game at blue, in a dark hall with
  her light on the walls: "Navi is correct." Seen in the game at blue by day, in a leg of which the words were
  "everything else was good".

The layout is the xlink2 library's resource as WoomLink (github.com/shadowninja108/WoomLink) describes it. WoomLink
reproduces the library and has a build for resource version 36, which is 0x24. It was read as documentation only. One
public program writes the format, dt-12345/xlink2 (github.com/dt-12345/xlink2): a command-line tool and no library,
under GPL-3.0, a work in progress of one maintainer. It handles version 0x24 on the Switch 2, and it lays the file out
anew rather than keeping the game's bytes. No library writes the format.

The spin's large swirl takes no color from the effect link file. It is the emitter `MainEffect` of
`Ply_Attack_Rotation_00`, the spin, and of `Ply_Attack_Rotation_01`, the improved spin, in
`Effect/static.Nin_Ounce_NVN2.vsetb.byml`, and each emitter draws in two passes. Their pixel shaders are graphics
programs 551 and 552 for the spin and 555 and 556 for the improved spin in the bundle's first shader binary (inferred
from the order of the programs: nothing in the bundle names an emitter's program, and counting each effect set's
emitters and their passes in the set list's order gives as many passes as programs). None of the four reads the call's
color (read with nvdisasm). Each computes the swirl's color from its position t, a varying from 0 to 1, as three
channels piecewise linear in t, with keys, as 0 to 255, of (62, 1275, 249) at 0, (115, 710, 765) at 0.2, (38, 131, 255)
at 0.53 and (38, 147, 255) at 1. It multiplies them by 5t² and noise, so the swirl is brightest at t = 1, light blue.
The keys and their slopes are 26 immediates of move and fused multiply-add instructions in the 31 that start with a move
of 1.0392: 24 are a color channel's, and two place t in the middle segment. Each value belongs to one channel only
(read).

`SetSwirlColors` (`patcher/spin_swirl.h`) finds the four passes by their content: the four bytes of the move's 1.0392
are in the bundle four times, each the immediate of such a move, in program order, in 1.1.1 and in 1.0.0 (measured). It
multiplies each color immediate of a pass by its channel's factor, in place, so the gradient keeps its shape and its
fade, and the bundle keeps its size and its size table row. The passes are the spin's two, then the improved spin's two.
A channel's factor is the entry's color at full brightness (its largest channel raised to 255, black taken as white), in
linear light in steps of 1/4096, over the swirl's own color at t = 1, (38, 147, 255) / 255. So a red, a green, a blue
and a white end the swirl at that color, and no color makes it dark, where the glow and the light take a picked color as
it is. The writer refuses the bundle, naming the file and saying to set Spin Attack and Improved Spin to Vanilla, when
the move of 1.0392 starts other than four passes, or when the 31 instructions from a pass's move hold other than 26
immediates of the gradient's known values. It counts them and does not check which they are. With both spin entries at
Vanilla a mod has no effect bundle, and with one at Vanilla that entry's passes keep the game's values. The bundle holds
50 MiB, and a mod with it is 11 MB larger, compressed as "How a mod's files are compressed" says.

- Seen in the game by an agent, in a mod of this writer's bundle alone at level 9, with the spin at red and the improved
  spin at green: the improved spin's swirl and the sparkles in it green, as a child, after each of two holds, while the
  blade's glow and its streak kept the game's light blue, as that mod held no effect link file.
- Seen in the game by an agent, in mods whose effect link file this writing wrote and whose bundle a prototype of this
  writer wrote, with the spin at red and the improved spin at green, and at blue and white: the improved spin's swirl
  green and white, as a child and as an adult. At green the blade, its streak and the light on the ground were
  green too. At white the blade showed white with a pink edge and its streak cyan, as without the swirl. The
  prototype's bundle at red and green holds the same content as this writer's (measured).
- Seen in the game, in a mod that held this writing's bundle and effect link file with Spin Attack at red and Improved
  Spin at green: the two spins' swirls red and green, and the two colors bleed into each other. So at Random the
  improved spin takes the spin's color (`colors.tsv`'s `follows`).
- Not seen: the glow while the button is held, at a color with red. A look's pictures come after the button is let go.
  An agent's hold of 2 seconds with the gift and magic gave the improved spin, and without them the pictures at red and
  blue showed a plain sweep with none of the spin's effects, for no reason found.
- Not seen on 1.0.0: the game testing tool does not run it.

### Navi's light at a target

Navi's point light at a target is the emitter `PointLight` of each of her lock-on sets in `Effect/static`,
`Npc_Navi_LockOn_Gimmick_00` at a person or a thing, and `Npc_Navi_LockOn_Enemy_00` and `_01` at an enemy. It holds its
color in line as a property: a descriptor of 16 bytes, the property's name hash `d7a7e2f196d1ae04`, its type and place
`0x5809` and its table `0x0C0D`, then four floats, (1, 0.6, 0.45, 0). Those 32 bytes are in `Effect/static` three times
and nowhere else in it, each the light of one of the three sets, in the bundle's order the person's, then the enemy's
inside Jabu-Jabu, then the enemy's elsewhere (read with a reader of the sets' records and their emitters, in 1.1.1 and
in 1.0.0). Five other effect bundles of the game hold the same 32 bytes, Gohma's twice and those of the three Iron
Knuckles and Nabooru's once each; the patcher reads none of them. The pointing-out sets' lights hold (0.75, 0.95, 1), as
her plain glow's does, and are not written.

`SetNaviLights` (`patcher/navi_lights.h`) finds the three by those 32 bytes and writes the light of each target whose
entry holds a color, in place, so the bundle keeps its size and its size-table row. The color written is the same for
every chosen color: the lock-on glow's own, (1, 0.21875, 0.12), times the luminance of the game's light, 0.6742, in
linear light in steps of 1/4096, which is (0.6743, 0.1475, 0.0808). The call's tint, the chosen color over the glow's
own, carries the color: the glow draws the chosen color and the light the chosen color at the game light's luminance. At
white the light draws (0.674, 0.674, 0.673), where the game's is (1, 0.6, 0.45): as bright, and whiter, so above the
game's in green and blue. A saturated color throws less light than the game's: full blue 7% of its luminance, full red
21%. The writer refuses the bundle, naming the file and saying to set At a Person or Thing and At an Enemy to Vanilla,
when the 32 bytes are in it other than three times. With both entries at Vanilla, no light is written, and a mod holds
the bundle only for a spin's color. The bundle is written in the one place that writes it for the swirls.

## A seed's list of checks

A seed's folder holds `checks.json` beside `spoiler.json`: every place the seed shuffles, by area, with the saved values
that tell it taken. The client's Checks window reads it with the spoiler log and follows the running game. The file is
read by later releases, so it holds only the game's own names and plain numbers.

`areas` follow the order of `places.tsv`, and an area with no place of the seed is left out. Each has its `name`, its
`scenes`, and its `places` in SoH's order of locations. A place is listed under the area a hint names for it, after the
`place` columns of `gifts.tsv` and `skulltulas.tsv`. Each place has the spoiler log's `name` and a list `taken`: the
place is taken when any entry holds.

- `{"bool": name}`: a Bool that is true.
- `{"int": name, "at_least": number}`: an Int at or above the number.
- `{"enum": name, "none_of": [choice, ...]}`: an Enum at none of the choices.
- `{"key": hash}`: the per-actor key of a placed actor, by the actor's hash in decimal as the tables write it, on. Seen
  in the game: a Gold Skulltula's key and a loose item's key turn on as the get text closes, and stay on through scene
  changes, a save and a load. A skulltula's kill is another value, which no save keeps.

Each kind of place takes its record from its table, by one rule:

- a chest: `IsTreasureBoxOpen.<hash>` of each of its chests, so a chest the files keep twice has two;
- a loose item and a Gold Skulltula: the key of its `hash`;
- a shop slot: `Shop_SoldNum.<shopkeeper>.<slot>` at 1 for each of its shopkeepers, the count the patcher keeps at one
  sale;
- a reward and a song place: `HavePlayedEvent` of its flow's scene, as `HavePlayedEvent.Dm_Kokiri_0130` for Queen
  Gohma's, the flow's file name up to its first dot;
- a cow: its claim, from `cows.tsv`; a Great Fairy: her claim, from `fountain_claims.tsv`; Biggoron: his claim;
- any other gift, the Treasure Chest Game's prize and the two loose keys: the table's `record`.

A table's `record` is a Bool's name; an Int's name, `>=` and a number, as `GhostShop_CouponNum >= 500` for the Big Poe
buyer, whose count goes up by 100 at a sale and then gives; or an Enum's name, `not in` and the choices that leave the
place untaken, comma separated, as `Step_SubEvent_GetSwordBigGoron not in NotReady,Ready` for adult Anju, whose quest
leaves `Ready` as she gives. With the game file, a test checks that each record a table names is a saved value of its
type and that a new game starts it untaken. The Ocarina of Time and the Song of Time share one record,
`HavePlayedEvent.Dm_MelodyGet_Time`, as one scene gives both.

## Material colors

A material of a model holds values of four floats that its shader reads, each named by the 64-bit hash of its name
(`patcher/materials.h`). Some of them color a part: Navi's body, the red ice, the Master Sword's hilt, and the gems of
the Goron's Bracelet and the Boomerang. A hash means different things in
different shaders: on Link's cloth `68e131e7` is red while the cloth draws green (read), so only the values seen to
color a part are rows.

`material_colors.tsv` gives each material entry of `colors.tsv` the values that take its color, a row for each value:

- `entry`: the entry's id in `colors.tsv`.
- `model`: the model, as its file is named, `Model/<model>.bfres.zs`: its project, a dot, and the model's name.
- `material` and `parameter`: the material, by name, and the value, by its hash. Every material of the name in the
  model takes it.
- `red`, `green` and `blue`: the value in the game, in linear light, to four places. Each value's fourth float stays
  as the game has it.
- `light`: whether the entry's color is a light, as an effect's is. It is the same on every row of an entry.
- `copy` and `drawn_by`: where the model's project draws the model for other actors too, the actors of `drawn_by` draw
  a copy of the project named `copy`, which holds the written model, and every other actor draws the game's.

An entry's color in the game, its Vanilla swatch, is its strongest value: the value whose brightest channel is the
brightest, the first of the entry's rows among equals. A chosen color becomes each value as the color in linear light
times the value's strength, its brightest channel over the strongest value's, in steps of 1/4096. So the values keep
the game's strengths, the one against the other, none passes full brightness, and the strongest value takes the
chosen color itself. The values of one entry often hold several hues in the game (the hilt's teal, violet and yellow);
each takes the chosen color's hue. Each model a row names is written whole, at its own size, and keeps its row in the
size table. With every material entry at Vanilla, a mod has none of these files. For every entry but Navi's the
strongest value's brightest channel is 1, so a value is the chosen color in linear light times the value's own
brightest channel.

An entry with values can have rows in `colors.tsv` too: textures that take its color with its values. Their first band's
mean counts as one more value. The bands take the chosen color at the mean's strength, its brightest channel over the
strongest value's, both in linear light, and each texel at its own brightness against that mean, as a texture entry's
texels do. The mean is read from the game's texture when the colors are written; the strongest value is the list's,
which a test holds to the game's model. At Vanilla nothing is written, and the swatch shows the strongest value.

Navi is drawn bright: the middle of her body takes the value's color, and her wings, the white rim of her body and
the glow around her stay white (seen at blue, red and green). Her entry is a light: its random color keeps the hue
the seed draws at full brightness, its largest channel at 255, as an effect's does, so her body is never darker in its
brightest channel than the game draws it. A picked color is taken as it is. The light she casts on what is around her
does not follow the value: with her body blue, red, green and the game's white, the walls beside her in the Forest
Temple's east hall read the same within six levels of 255 a channel (measured on the pictures of runs
`20261206-185449-nw5q`, `-185655-nqv2`, `-185837-bamx` and `-193335-n5xb`). In mods that also set the colors of her
effect set `Npc_Navi_Wait_00` in `Effect/static`, to red, green and blue in one and orange in another, those walls
took red and orange (seen by an agent). So her light follows those colors (inferred). That file is 9.27 MB as the game
stores it, and no row writes it.

Navi's model, `Npc_Navi.Npc_Navi`, is also the model of the Kokiri's fairies: `Npc_Fairy`, `Npc_Fairy_Saria` and
`Dm_Npc_Fairy` draw it, and `Npc_Navi_Color` gives them another frame of the body's albedo, a 1x1 texture, red for
them and white for her (read). The value is one for all of them. So Navi's actor, `Npc_Navi`, draws a copy of the
project, `Npc_Navi_Colored`: her pack's model info, `Component/ModelInfo/Npc_Navi.engine__component__ModelInfo.bgyml`,
and her row in the actor table name it, the written model is `Model/Npc_Navi_Colored.Npc_Navi.bfres.zs`, and the
project's animation file, which holds `Npc_Navi_Color`, is copied to `Model/Npc_Navi_Colored.anim.bfres.zs`. No other
pack holds her model info (measured over every actor pack). The model and the animation file take the size table's
rows of the game's own, as they are as large; the model info's row and the pack's are raised by their growth, and the
actor table's. The actor table is the seed's where its mod holds one. A mod with Navi at a color gains three files,
the model, the animation file and her pack, about 0.23 MB in all, and writes the actor table again.

A scene casts Navi in one of two ways (read from each scene's flow). 50 flows cast her own actor, `Npc_Navi`, which
draws the copy, and name its clips by paths of their own: among them the scene of opening a large chest
(`Dm_SY_Treasurebox`), Gohma's introduction, a Great Fairy's, and the five scenes of a sage's medallion. In the scene
of opening the Kokiri Sword's chest, which a seed at the default settings plays, Navi flew about Link in her color
and the scene ended with the sword held up (seen by an agent, run `20261206-213613-mgag`). 78 flows cast her through
`Dm_Npc_Navi`, whose model, `Npc_Navi.Dm_Npc_Navi`, holds the same value on `Mt_Body_Dm` (0.72, 0.67, 0.59) and is
drawn by `Dm_Npc_Fairy_HighModel` too (read). It is not in the row, so in those scenes she keeps the game's white
(inferred). A row would need a copy of that project's model, 1.67 MB in every mod with Navi at a color.

The entries, with SoH's entries and the words of the window:

- Navi: `Navi.IdlePrimary`, SoH's "Idle Primary", named Navi in the group Navi: `e647277d` on `Mt_Body` and
  `Mt_Body_AlphaMask` of her model, her body. Seen by an agent on this writing's mods at blue, red and green, by day
  in Kokiri Forest and in the Forest Temple's dark east hall, and at blue in the scene of a large chest: the middle of
  her body in the color, and at the game's white without a row. A Kokiri girl's fairy beside a blue Navi kept the
  game's pink (run `20261206-193131-8wku`). Seen in the game: a blue Navi beside Link by day and in the dark hall,
  the light she casts on its walls as the game has it, and the Kokiri girl's fairy in the game's pink beside her. At a
  target her body keeps its blue inside the target's glow while she points something out, and the glow covers her at
  a full lock. SoH's "Idle Secondary", her outer color, has no row: no part of her holds it apart from her body's
  value.
- Red Ice: `World.RedIce`, SoH's "Red Ice", in World: four values (`e647277d`, `68e131e7`, `0187464e`, `961383b7`)
  of the front material and three of the back of `Obj_RedIce_A_01`, `_02`, `_04`, `_06` (two) and `_07`, whose
  albedos are gray (measured). `Obj_RedIce_A_03`, before the Zora Shop, holds no red and is pale frost in the game
  (seen by an agent), so it is not a row.
- Master Sword Hilt and Sheath: `Swords.MasterHilt`, SoH's "Master Sword Hilt", in Swords, advanced: `68e131e7`,
  `e647277d` and `0187464e` on `Mt_Weapon_Sword_Master` of `Weapon_Sword_Master.Weapon_Sword_Master`, the sword Link
  holds, and of `Weapon_Sword_Master.Land_HrlCity_MasterSword`, the sword in its pedestal. The blade is the albedo's
  (`Swords.MasterBlade`); written cyan and red, the albedo's hilt band showed nowhere (seen by an agent). The sheath on
  Link's back takes the same color. Its blue is one band of `Mt_Weapon_Sheath_Master_Alb` (ASTC 8x8), the albedo of the
  sheath's own model, `Weapon_Sheath_Master`, whose color values are all white (read). The band is chosen from the
  texture's texels: hue 200 to 260 and saturation from 0.1 take the blue and its faint outlines, whose value runs from
  0.28 to 0.49 on every level. Six texels of the steel clip's light blue-gray, `#b2bdc8` at (238..239, 168..170) of the
  largest level, hue 210 and saturation 0.11, stand at 0.78, and no texel of that hue and saturation lies between, so
  the value stops at 0.6. The band holds 36,224, 9,229, 2,398, 684, 195, 50, 12 and 2 texels from the largest level down
  and none on the two smallest, all in the sheath's face panel, and none of the gold trim, the steel clip or the strap
  (measured on every level). Its mean is (0.0370, 0.0475, 0.1428) in linear light, `#363e6a`, against the hilt's
  strongest value `e647277d`, (0.8317, 0.4283, 1), so the sheath takes the color at 0.1428 (measured). Written at the
  color itself, as an entry of textures alone writes it, the sheath came out far lighter than the hilt: on the Equipment
  page a green sheath read 14 times the hilt's luminance, where the game's blue sheath reads 4.4 times its hilt's
  (measured on the pictures). At 0.143 it read 4.4 times, and at orange and at green the sheath and the hilt read as one
  color, by day from behind and on the Equipment page (seen by an agent, on mods whose sheath agrees with this writing's
  within a mean of 0.045 a channel on the largest level, where the encoder's own error on this texture is 0.56 to 1.0,
  but for the clip's block: those mods recolored its six texels). On this writing's mod with the entry at `#ff8000`: the
  sheath's face red-orange and the hilt a darker red-orange, by day from behind, with the sword drawn and on the
  Equipment page, and the gold trim, its gray studs and the Triforce as the game has them, with no hole, seam or colored
  dot where the sheath meets the hilt (seen by an agent, run `20261207-053512-3hci`); whether the six clip texels are
  drawn on a face the camera sees is not known. Dark Link's sheath, `Weapon_Sheath_Master_Dark`, samples the same
  texture under a metal map and an emission of its own (read); what shows on him is not seen. The Kokiri Sword's and the
  Biggoron Sword's sheaths hold no texel in the band (measured).
- Goron Bracelet Gem: `Remake.BraceletGem`, the remake's own, in Gloves, advanced: the three values of
  `Mt_Item_Gauntlet_Goron_Glass` in `Item_Gauntlet_Goron.Item_Gauntlet_Goron`.
- Boomerang Gem: `Equipment.BoomerangGem`, SoH's "Boomerang Gem", in Equipment, advanced: the three values of
  `Mt_Item_Boomerang_Gem` in `Item_Boomerang.Item_Boomerang`.

Seen by an agent at two colors each, in mods whose values were within 0.00054 of what this writing gives: the
bracelet's gem on a child's wrist, the boomerang's gem at its elbow, and the hilt on Link's back and in his hand. Seen
by an agent on this writing's mod: King Zora's ice (`Obj_RedIce_A_02`) green at `#1edc3c` (run
`20261206-190018-m2bm`). Seen in the game, in a mod that held these rows: the hilt orange at `#ff8000` in the Forest
Temple's dark hall, the bracelet's gem blue and the boomerang's gem cyan. Not seen: the hilt of the sword in its
pedestal, which the light over the pedestal washed out at `#0095ff` (run `20261206-190225-w9qk`), and the other four
red ice models. No scene holds up a copy of a model these rows write: the items a scene shows by a copy of their model
are the Golden and Silver Gauntlets, the Lens of Truth and the Iron and Hover Boots (`patch-held-copy-items`), and no
seed places the Master Sword.

## How a mod's files are compressed

Each file of a mod that the game keeps compressed is one zstd frame with the header the game's own files have: the
content size, the ID of the dictionary when the file has one, and no checksum. The patcher compresses at zstd's level
19, the highest level whose window is 8 MiB. That is the game's own window: of the 102,185 zstd frames in the game's
update package, the 101,441 of up to 8 MiB of content are single segments, whose window is their content, and the 744
larger ones have a window of 8 MiB (measured).

The patcher compresses a mod's files side by side, in one call that runs as many workers as the machine has threads.
A worker takes one file after another, and a file's frame is the same whatever the number of workers.

The colors written into a mod when a seed is put in use go through the same call, once each texture is recolored on a
task of its own. Recolored one after another, seed 1's colors took 8.87 s, against 2.34 s with a task a texture
(measured).

What level 19 costs and gives, against level 9 compressed one file after another, measured on seed 1 at the default
settings, best of 7 runs on a machine of 32 threads at a load of 23 to 37:

| | Level 9 | Level 19, 1 worker | 4 workers | 32 workers |
| --- | ---: | ---: | ---: | ---: |
| Peak memory | 459 MiB | 565 MiB | 717 MiB | 1,627 MiB |
| Processor time | 1.51 s | 11.62 s | 12.87 s | 18.09 s |
| Time to make the mod | 1.52 s | 11.66 s | 3.82 s | 1.87 s |
| Load at that run | 24 | 35 | 29 | 28 |
| The mod | 19.37 MiB | 17.44 MiB | 17.44 MiB | 17.44 MiB |

Writing seed 1's colors into that mod, as the window does when the seed is put in use, measured the same way:

| | Level 9 | Level 19, 1 worker | 4 workers | 32 workers |
| --- | ---: | ---: | ---: | ---: |
| Peak memory | 485 MiB | 551 MiB | 662 MiB | 808 MiB |
| Processor time | 8.71 s | 9.63 s | 10.92 s | 11.41 s |
| Time to write the colors | 1.64 s | 2.98 s | 2.30 s | 2.34 s |
| Load at that run | 35 | 30 | 28 | 28 |
| The mod with its colors | 26.93 MiB | 24.62 MiB | 24.62 MiB | 24.62 MiB |

Over seeds 1 to 20 a mod is a tenth smaller at level 19: 17.4 MiB against 19.3 MiB on average at the default settings,
and 17.9 MiB against 20.0 MiB under the tests' `EVERY_SETTING_CHANGED`, which shuffles ten of the twelve dungeons, keeps
keys, maps and compasses in their own chests, and ticks every gift group but Great Fairies and Cows (measured).

Seen in the game by a player, with a mod written that way at level 19 (seed 1, four goods per shop shuffled), from a new
game: the opening was skipped and Link could move in his house, Mido's bottom right chest gave the seed's Piece of
Heart in place of the game's Blue Rupee, the Kokiri Shop showed its goods and sold one, and Mido named the place of the
Kokiri Sword. Nothing failed to load or stalled. Between them these read an event flow, the game data list, a placement
file, actor packs with their table rows and size table entries, and a text pack: every kind of file the patcher
compresses.

A file of more than 8 MiB of content is compressed at level 9, whose window is 4 MiB, within the game's. Among a mod's
files only the effect bundle that holds the spin's swirl is that large, 50 MiB, and the largest other holds 5.7 MiB
(measured over seed 7 with every color written). A seed with a spin entry at a color writes it, as every entry starts
at Random. One thread compresses such a file while the other files are done, and level 19 takes about a quarter of a
second per MiB. Measured on the game's effect bundle, on a machine of 32 threads at a load of 56 to 83, with 4 of its
cores and with all:

| | Level 19, 1 thread | Level 19, zstd's workers | Level 9, 1 thread |
| --- | ---: | ---: | ---: |
| Time on 4 cores | 21.7 to 31.2 s | 4.9 to 8.5 s | 0.50 to 0.58 s |
| Time on 32 | 13.0 to 21.6 s | 8.4 to 14.4 s | 0.47 to 0.60 s |
| Peak memory | 185 MB | 253 MB | 115 MB |
| The file | 9.02 MB | 9.19 MB | 11.02 MB |

Level 9 is where one thread stops paying: levels 6 to 8 give 12.1 to 12.3 MB in the same time, and levels 10 to 12
save 0.1 MB in twice the time or more (measured the same way).

## Quests

A quest is one saved value, `Step_<quest>`, and the game moves it as Link acts. A write names the step it sets, and asks
nothing of the step the quest stands at unless a switch stands on the way to it, which `tests` in `quest_writes.tsv`
shows. The engine refuses only a write onto a quest at `NotReady` or `Complete`. In the game's own order of play the
writes come in order. A seed lets a player take another order, and a write can then set a quest back to a step it had
passed: what waited for the later step shuts again, and what Link handed over to pass it is gone.

Every mod changes the places below, whatever the seed's settings. The tables are of the game's files, so a row named
here shows the game's own write or question, and the change is what this section says of it. A change takes one of five
shapes:

- The write names another quest with the step `Complete`: a quest that is complete wherever the write can run, so the
  engine drops it.
- The switch before the write asks another flag or expression.
- The event before the write goes on to a later event, past the write.
- A placed actor's presence names another flag.
- An entry of an NPC's schedule holds on another flag, and may start another talk.

The warp after Gohma, `Dm_SY_BancChange_EscapeDungeon` `Event4`, sets `Goto_HyruleCastle` to Step01 with no test. A Link
who woke Talon before Gohma stood at Step04 and was set back: Talon was gone from the crates, and Zelda only asked
whether something was the matter (seen in the game). `Event4` names `Get_StoneOfForest` and `Complete`, which `Event1`
of the same entry has just written. Seen in the game: the step is kept, and Zelda's scene plays and gives the letter.
From Gohma with the quest at Ready every scene on the road to Zelda plays too: Kaepora Gaebora's scene moves the quest
from Ready to Step02, so nothing needs Step01.

Kaepora Gaebora at the foot of Zora's River, `Get_StoneOfWater` `Event80`, sets `Get_StoneOfWater` to Step02 with no
test. He waits there once the Dodongo's Cavern Bomb Bag Chest is open. A Link who had shown King Zora Ruto's Letter
stood at Step07 and was set back, and King Zora sat in the passage to Zora's Fountain again (seen in the game). Only the
letter's show, `Event65`, writes Step07, and the letter is gone by then. `Event80` runs only after Impa's talk, which
comes only once the Fire quest is complete (read), so it names `Get_StoneOfFire` and `Complete`. Seen in the game in
both orders: the owl's scene plays and the Water quest keeps its step.

The diving game's first win, `Get_StoneOfWater` `Event45`, sets `Get_StoneOfWater` to Step05. The switches before it,
`Event293` and `Event471`, ask only that the quest be past Step03 and past Step03_Impa. After the letter's show a first
win set the quest back from Step07: King Zora could not be talked to, and after a load he sat in the passage again (seen
in the game). `Event293` asks `Sequence_IsAlternative_ZoraDomainAdult`, the expression by which the game shows an adult
the thawed domain once the Water Sage's quest is complete. It is false for every child, and only a child plays the
diving game (read), so the win writes no step. Seen in the game: a win after the show keeps Step07, gives its prize and
leaves the passage open. In the usual order the quest stays at Step04 through the win, until the lake's letter moves it
on. No reader tells Step04 from Step05 (read).

The first walk into Zora's Domain from the river, the entry `Goto_ZoraDomain` of `Dm_SY_BancChangeArrive`, plays the
domain's intro and then sets `Get_StoneOfWater` to Step03 or Step03_Impa, in `Event44` or `Event45`, with no test. The
tunnel from Lake Hylia has no such arrival. So a child with a scale can show the letter first and walk in from the river
after it, and the arrival then sets the quest back from Step07 with the letter gone (read). The river's two doors play
that entry only while the intro's played flag, `HavePlayedEvent.Dm_Zora_0000`, is false, and every seed starts it true
(see "What a new game starts with"), so no write reaches Step03 or Step03_Impa in a seed. King Zora's first talk takes
the quest on from Ready, and what read Step03 waits for that talk or for the letter's show: among them
`Logic/ZoraRiver_Common_08f0`, which keeps seven invisible walls at the river's two boulders while the boulders are
whole and the quest is below Step03.

`Logic/ZoraRiver_Common_08f0` places its seven walls in both ages' rivers, `Banc/ZoraRiver/ZoraRiver_Adult_Static` and
`ZoraRiver_Child_Static`. With the Door of Time open an adult can come before the Water quest, and SoH lets him by with
nothing. SoH lets a child who reached the upper river from the Lost Woods leave down the river with the Bronze Scale,
and the river's owl carries him past the walls only once. Every mod gives the adult's walls a presence on
`Sequence_IsChildhood` and the child's the same presence negated, so the walls stand in neither river. Seen in the game
with the door open: an adult with no bomb and no hammer, the Water quest at Ready and both boulders whole, walked up the
river to the waterfall. Seen in the game by an agent, at Ready with both boulders whole: a child in the water was
carried over the small waterfall to the river's foot, and a child with nothing that breaks a boulder did not pass from
the field side. The boulders fill the doorway, the small waterfall's current pushes him back, and rock closes the line's
west end. At its east end the line also crossed a shelf of the upper river's bank, 5.6 above the pool at the river's
foot: a child who walked off the shelf's tip landed in that pool, and rock rising from the water stopped every swim and
dash back up.

Lake Hylia keeps a wall of the same kind. `FldObj_AirWall_All` `2935529029587700987` in
`Banc/HyruleField/HyruleField_Adult_Dynamic` boxes in the Hookshot target above the Water Temple's gate,
`Obj_LakeHrl_SwitchHit_A_01`, while `SageOfWater_IsAfter_Step03_Exp` is false. From outside the temple only Sheik's
lesson in the Ice Cavern takes the quest past Step03: `SageOfWater` `Event282` or `Event280` writes Step04 or Step05,
and King Zora's thaw before the lesson writes no step (read). SoH's lock waits for the Hookshot alone, and a seed can
put what the lesson needs behind the temple. Every mod points that presence at `AllSage_IsAfter_Ready_Exp`, still
negated, so the wall never stands for an adult. The child's lake keeps its own. Seen in the game: with the quest at
Ready and King Zora frozen, the Hookshot pulled the target, the gate's film played and Link walked into the temple,
whose arrival wrote Step06, with `AllSage` at Step01 and with it Complete, as the Light Arrows scene writes it. Without
the edit the hook did not catch at Ready or with King Zora thawed, and it caught once the lesson had played. Seen in the
game by an agent: without the edit it did not catch with the quest at Step03 either.

The lesson can now come after the temple is started, and it writes Step04 or Step05 with no test, so it sets the quest
back. In the temple only Morpha's room reads the step: it writes Step07_1_Safety once its boss lock is open and the
quest is before Step07_2, and her appearance scene writes Step07_2 (`Logic/WaterTemple_Level_Room_23_Prefab_eb85`,
read). Seen in the game, from saves at Morpha's door that hold what each order writes, the quest at Step07_1 with no
lesson and at Step05 after a lesson taken past Ruto's scene: the fight started and was won, the warp's scene gave the
Water Medallion and set Link down at a full lake, and the quest ended Complete. Once the quest is Complete the engine
drops the lesson's write (read). Seen in the game: with the quest Complete and the lesson never taken, the Iron Boots
chest's scene played Sheik's lesson, its notes played along for a Link with no ocarina, it taught the song its place
held, and the quest stayed Complete.

The big tree on the lake's islet keeps a wall of the same kind in the same file, `FldObj_AirWall_Hookshot`
`9829790505452123995`, a plate only the hook hits, over the vines in front of the hollow at the tree's top, where its
Gold Skulltula sits. It stands while `WaterTemple_Room07_00` is false, and only the opening of the Water Temple Longshot
Chest sets that flag, whatever the chest holds (`Logic/WaterTemple_Level_Room_07_Prefab_aa21`, read). SoH gives the
skulltula to an adult with the Longshot. Every mod points that presence at `AllSage_IsAfter_Ready_Exp`, still negated,
so the wall never stands for an adult. The child's tree keeps its own and holds no skulltula. Seen in the game by an
agent at night from the Serenade's warp pad, with the chest never opened: on 0.10.0 the Longshot stopped below the
vines, and with the edit it caught them, Link climbed into the hollow, and the sword took the skulltula and its token.
With the wall gone the Hookshot did not reach the vines from there.

The first walk from Hyrule Field into the Market, the entry `Dm_SY_BancChangeArrive_Market` of the same flow, plays the
Market's scene and then calls `Goto_HyruleCastle_EntryMarket`, whose `Event51` sets `Goto_HyruleCastle` to Step02_01
with no test. A child who reached the castle from the Temple of Time without that walk can stand at Step03 or Step04,
the steps Malon and Talon write, and the walk then sets him back (read). A child warped into the temple with the songs
shuffled can take that order, and so can every child of an adult start. Seen in the game: a child who started at the
temple held the quest at Step02_01 in place of Ready after his first walk in from the field. The Market's three doors
play that entry only while the scene's played flag, `HavePlayedEvent.Dm_HrlCastle_0005`, is false, and every seed
starts it true, so no walk in calls the write. The Market's own request, `Logic/Market_Child_Prefab_c061`, calls it at
Step02 exactly, which no seed reaches: the owl's talk that writes Step02 starts played (see "What a new game starts
with"). The four readers of Step02_01 ask only whether the quest is past it.

The stone check of the Door of Time, the entry `DoorOfTime_CheckStoneNum` of the flow `DoorOfTime`, runs at each stone
dungeon's first completion, and `DoorOfTime` is `NotReady` until Link meets Zelda (`depends_on`). With both stones done
before Zelda, the engine refuses the check's write of Step03 in `Event37`, and the next event, `Event77`, raises Hyrule
Field's drawbridge all the same. Only Zelda's escape at Step03 lowers it, so the child cannot reach Zelda (the raised
bridge seen in the game, the rest read). `Event37` goes on to `Event4`, past `Event77`. And the last event of Impa's
send-off, `Event62`, goes on to `Event38`, the check's first event, so the send-off counts the stones done before Zelda.
Seen in the game with both stones done: the bridge is down, Zelda's escape plays at the drawbridge right after Impa's
scene, and the moat then holds the Ocarina of Time.

Impa teaches her song only while `DoorOfTime` stands at Step01, and stands in the courtyard only until the quest is past
it (`DoorOfTime_IsAfter_Step01_Exp` on her placement in `quest_reads.tsv`). With the Goron's Ruby got before Zelda,
Zelda's talk after her scene, `Npc_Hylia_Zelda_Child` `Event42`, and Saria's Song on the ocarina,
`Dm_SY_Ocarina_SariaSong` `Event172`, each set the quest to Srep2_1_1, and Impa was gone with what her lesson holds
(seen in the game). Every way to either write passes the true case of `Get_StoneOfFire_IsCompleted_Exp` (measured), so
both name `Get_StoneOfFire` and `Complete`. Seen in the game: Impa stays after the talk and after the song, and teaches.

A warp song takes a child out of the courtyard after Zelda's scene and before Impa's lesson, with `DoorOfTime` at Step01
(seen in the game). The stone check writes Step2_1 in `Event147`, Step2_2 in `Event148` or Step03 in `Event37` whatever
step the quest stands at, so a stone dungeon finished after the warp sends Impa away with what her lesson holds (read).
`Event38` asks `Kaepora_BothStones_AND_DoorOfTime_IsAfter_Step01_Exp`, an expression of the mod's own that joins
`Get_StoneOfFire_IsCompleted_Exp`, `Get_StoneOfWater_IsCompleted_Exp` and `DoorOfTime_IsAfter_Step01_Exp`. So `Event37`
writes Step03 only once both stones are done and the quest is past Step01. At the earliest that is the send-off's own
run of the check, where the expression reads the Step02 that the send-off's `Event7` has just written. `Event39` then
always holds, and no path reaches `Event147`. `Event148` runs only with the Water quest complete, so it names
`Get_StoneOfWater` and `Complete`. The quest stays at Step01 until the send-off, so Impa stays and teaches, and at
Step02 until both stones are done. Only `Npc_Hylia_037_Child` `Event53` and Saria's talk in the meadow, `Event41`, tell
Step02 from Step2_1 and Step2_2, and both only choose a line (read). Seen in the game: with both stones done and the
quest at Step01, Impa teaches, her send-off plays Zelda's escape, and the moat holds the Ocarina of Time. With the
Goron's Ruby got and the quest at Step01, the warp after Barinade keeps Step01. A child holds a warp song before Zelda
only with the songs shuffled, with the Door of Time open, where his adult self can learn one from Sheik first, or with a
warp song started, which in a "Closed" forest can only be the Minuet (above). The check asks no age, so an adult's stone
dungeon after the warp keeps Step01 as well. Seen in the game with the door
open: an adult who beat King Dodongo with the quest at Step01 completed `Get_StoneOfFire` and got the Goron's Ruby,
and the quest stayed at Step01 with `DoorOfTime_GetStoneCount` still 2.

With "Door of Time" at "Stones", Zelda's escape waits for the three stones held. Her escape's module,
`Logic/HyruleField_Child_Prefab_0ce5`, makes its area while the quest stands at Step03 exactly. The plan swaps "Step03"
for "Step02", which Impa's send-off writes, and a presence on the area (`HyruleField_Child_Static`, hash
5374506228817442823) asks `Kaepora_MoatRewards_Exp`, an expression of the mod's own that joins the three
`IsGet.Item_Stone_*`. `Event38` goes on to the stone count in `Event4`, so the check writes no step and the quest stays
at Step02 until the escape writes Step04. The area asks as Link walks in, not while he stands in it. Seen in the game:
holding the three stones with King Dodongo and Barinade unbeaten, the walk to the drawbridge brought the escape and
Step04, and the moat then showed the Ocarina of Time's glow. With both bosses beaten and the Zora Sapphire then found in
a chest, the next walk to the drawbridge brought the escape. With the quest at Step05 and the stone quests at
KakarikoVillageNpc and Ready, the Fairy Ocarina alone opened the door to the Song of Time. The Market and the castle
grounds at Step04 showed their people and guards, and the Bombchu Shop stays shut until King Dodongo falls (read). The
moat's pickup and the Song of Time's scene read only the Door of Time's quest (read, and not seen: five runs never took
the ocarina). Impa's send-off, Saria's talk on her song, and the lines the game picks by the stone bosses (Zelda's in
the courtyard, Impa's and Navi's as Link leaves Kakariko, Navi's after King Dodongo and the last page of the Goron
Ruby's and the Zora Sapphire's get windows) are rewritten so they send Link to no boss's people for a stone and stay
true whatever stones he holds. Seen in the game with "Player skippable scenes" unticked: Impa's send-off showed its five
new lines, each within its box, and left the quest at Step02 and `Get_StoneOfFire` at KakarikoVillageNpc. With the Water
quest complete and the Fire quest not, Zelda in the courtyard said "Oh! You look like you've been through a lot!" and
then her new lines on the stones.

After a warp out, the send-off can come after the letter is shown to Kakariko's guard. The send-off's `Event62` then
sets `Get_StoneOfFire` back to KakarikoVillageNpc with no test, and the walk into Kakariko sets it to
KakarikoVillageLetter. Seen in the game, from a save set as the letter's show leaves it: both writes happen, the gate to
Death Mountain Trail stays open, and the guard talks of a shield. So nothing is lost.

The Forest Temple's exit, `Dm_SY_BancChange_EscapeDungeon` `Event208`, sets `AllSage` to Step01_00 with no test, right
after `Event199` completes `SageOfForest`. Zelda's scene in the Temple of Time starts as Link walks in while `AllSage`
stands at Step02 exactly (`Logic/Market_Adult_Prefab_c668`), and only `AllSage` `Event20` writes Step02, once the Shadow
and the Spirit sages have both woken. With those two woken before the Forest Temple, the exit set the quest back and the
walk in played nothing. Only an arrival by the Prelude of Light still played the scene (seen in the game). `Event208`
names `SageOfForest` and `Complete`, the quest and step of `Event199`. Seen in the game: in that order the quest stays
at Step02 and the walk in plays Zelda's scene. In the usual order it stays at Step01 after the exit, and the adventure
log keeps Step01's line until the Prelude's lesson or a later sage moves the quest on (read).

Zelda's scene in the Temple of Time starts two ways (read). Her module asks as adult Link walks into its area, a strip
across the temple, and not on a start or a landing inside it, so the Prelude of Light's landing brings nothing until he
walks out of the strip and back in (seen in the game). The Prelude's arrival, `Dm_SY_Ocarina` `Event290`, starts her
scene itself once Rauru's scene, `Dm_SageRoom_0010`, has played and hers has not (`Event289`). Rauru's scene and the
write of Step02 are the game's check for the last sage, `AllSage` entry `SageRoom_AllSage_LastSage`, which goes on once
the Shadow and the Spirit sages have both woken and which only their scenes in the Chamber of Sages call, in
`Dm_SY_BancChange_EscapeDungeon` `Event130` and `Event139`. Rauru says "This ally awaits your arrival at the Temple of
Time.", and Step02's quest log page says "Head to the Temple of Time." The Chamber makes child Saria while both of
those sages' gets have played and Rauru's scene has not, for his scene (`Logic/SageRoom_520d`).

With "Rainbow Bridge" at "All dungeons", her module is a copy of the Prelude lesson's, `Logic/Market_Adult_Prefab_edc2`,
with her own area and request, and asks `Kaepora_EightBosses_Exp`, true once the three stone quests and the five sage
quests are complete. Her area stands while `AllSage` is not complete, which her scene writes. `Event290` asks the same
expression in place of Rauru's scene. The Shadow and the Spirit sages' scenes go on past the check (`Event126` to
`Event110`, `Event177` to `Event267`), so Rauru's scene never plays and `AllSage` keeps its step until her scene
completes it, and his scene counts as played from the start, so Saria is not made for it. Seen in the game: with all
eight bosses beaten, the Prelude's arrival played her scene with Link standing still, and so did a walk into her area
after Phantom Ganon or Queen Gohma last. The bridge appeared at the chasm after her scene. A second arrival, a
wait and a walk out of her area and back played nothing, and the bridge still stood. With Bongo Bongo and Twinrova
beaten and Queen Gohma not, Twinrova's chain went from the Spirit sage's scene to the Desert Colossus with no Rauru's
scene, and `AllSage` stayed at Step01_01, whose quest log page tells of Sheik's Prelude lesson and lists no sage left to
awaken. The Prelude's arrival, a wait and a walk through her area then played nothing. Saria's absence from a later
sage's scene in the Chamber is read, not seen.

With "Medallions" or "Stones and medallions" the edits are the same, and her module, her area and the Prelude's arrival
ask `Kaepora_TempleRewards_Exp`, an expression of the mod's own over the `IsGet` records of the six medallions, or of
the three stones and the six medallions. Seen in the game with "Medallions": holding the six medallions with Twinrova
unbeaten, the Prelude's arrival played her scene with Link standing still and gave the Light Arrow, and the bridge then
appeared at the chasm. With every boss beaten and five medallions held, the arrival played nothing. After her scene,
Twinrova's chain still played the Spirit sage's scene and its give and landed at the Desert Colossus, and `AllSage`
stayed complete and `Defeat_Ganon` at Step01. Her words in the scene, that all six sages have been awakened, and the
first sentence of the quest log's page on it, that Link awakened the five sages, are rewritten to say that he holds the
medallions. Seen in the game with "Player skippable scenes" unticked: the scene showed "Link... You've overcome many
trials to get here, and now all six medallions are in your hands.", and the page for "Awakening the Five Sages" then
showed the new first sentence and the rest of the page as the game has it.

With "Medallions" or "Stones and medallions" Sheik's lessons at the Temple of Time and in Kakariko wait for medallions
held too. The Prelude lesson's module, `Logic/Market_Adult_Prefab_edc2`, asks `Kaepora_ForestMedallion_Exp`, an
expression of the mod's own over `IsGet.Item_Medal_Forest`, in place of `SageOfForest_IsCompleted_Exp`, which about a
hundred other readers share. Zelda's module takes the bytes of the game's `_edc2`, not of the mod's, so the swap in one
does not reach the other. The plan redefines `SageOfShadow_Kakariko_Burning` as the Forest, Fire and Water Medallions
held, and its readers follow it (read): the four ways into the adult village play the fire, the flashback and the
Nocturne lesson while `SageOfShadow_BurningEventShouldPlayed` holds, and lead into `KakarikoVillage_Adult_Alternative`
while `Sequence_IsAlternative_KakarikoAdult` does; the well, the trail, the graveyard and Hyrule Field preload the
village by the same expression; Navi's remarks on the village and the smoke and fire seen from Hyrule Field and the
trail stand while `SageOfShadow_KakarikoVillage_After_Dm_Kakariko_0030` holds; the graveyard's weather
(`Logic/Graveyard_Common_8707`) and Saria's talk through her song (`Dm_SY_Ocarina_SariaSong`) read it. Every Kakariko
place of `chests.tsv`, `loose_items.tsv`, `skulltulas.tsv`, `cows.tsv` and `shops.tsv` stands in both adult villages'
files, and the burned village leaves out only a hookshot wall, a shutter and two invisible walls of the other. Seen in
the game with "Medallions": an adult holding the Forest Medallion alone, Phantom Ganon unbeaten, walked to the pedestal
and Sheik taught the Prelude, and with Phantom Ganon beaten and no Forest Medallion nothing played there. Holding the
three medallions with none of their bosses beaten, the walk into Kakariko played the fire, the flashback and the
Nocturne lesson, left him in the burned village and moved `SageOfShadow` to GoToDungeon. With the three bosses beaten
and the Water Medallion missing, the village stayed unburned and nothing played. After the fire, a walk in and out
loaded the burned village and the graveyard again, and the Nocturne landed him by the Shadow Temple's way in. Holding
the six medallions, the lesson moved `AllSage` from Step01 to Step01_01, and the Prelude's arrival then played Zelda's
scene, which completed it. A walk into her area before the lesson played her scene too. The lesson's write after it
leaves `AllSage` complete (read: the game drops a step write onto a complete quest).

A child who holds the Forest Medallion when he first pulls the sword takes the lesson at once, after Rauru's and
Sheik's scenes and before he can walk out (seen). The lesson moves `AllSage` past Step01, the only step at which the
scene at the temple's door plays (read), so with these choices `HavePlayedEvent.Dm_TimeTemple_0065` starts true (below).
Seen in the game: after that first pull and the lesson, the adult's Map tab showed the temple's map. The lesson's lines
that told of awakened sages say what Link holds: Navi's "We found the Forest Medallion!" and "It's working—we found a
medallion!", and Sheik's "You are making steady progress toward gathering the medallions of the sages." Seen in the
game: Navi's second line and Sheik's. At the Forest Temple's exit the game's Navi sends Link to Sheik at the Temple of
Time, where nothing waits before he holds the Forest Medallion. Her line there says "If we find the Forest Medallion,
Sheik will want to see it at the Temple of Time." instead (seen in the game with the scenes played, within its box).

Adult Malon, `Npc_Hylia_Malon_Adult` `Event177`, sets `Get_Epona` to GuideToLonLonRanchAdult after a lost bet race on
another horse, whenever the switch `Event179` finds the quest not past ReadyForGetEponaSong. A Link who met child Malon
at the ranch and had not learned her song was set back a step, and she then started no lesson (seen in the game).
`Event179` asks `Get_Epona_IsAfter_Ready_Exp`, so the write moves only a quest still at Ready. Seen in the game: after a
lost race the step stays and the child then learns the song, and an adult who learned it as a child still wins Epona and
rides out.

Child Malon refuses her lesson while `Forbid_MelodyGet_Epona` is set (`ReplaceEventParam` of her actor), and it is set
in a new game. Her ranch talk clears it in `Event72`, on the case of `Event79` that finds
`IsNpc_Hylia_Malon_Child_Talk_02_Played` unset, which `Event71` sets just before: so only her first talk clears it. The
ranch's module, `Logic/LonLonRanch_Child_NoTerrain_Prefab_5286`, makes the lesson's area only while `Get_Epona` stands
at ReadyForGetEponaSong, clears the flag while Malon stands in it and sets it while she does not or the area is not made.
The song scene sets it in `Dm_MelodyGet_Epona` `Event81`. Nothing else writes it (read). So a child who talked to her
with no ocarina, freed Epona as an adult and came back found her lesson gone. Seen in the game, from the save the game
wrote after the rescue made a child with her talk's records: the flag was set as Link arrived, and the ocarina played
freely beside her. Cleared by hand, the flag stayed clear and the lesson started, so the ranch sets it as Link arrives,
not all the time (seen).

`Event79` asks `HavePlayedEvent.Dm_MelodyGet_Epona`, which `Event74` has just found unset, so her talk at her singing
spot before the lesson ends in her line asking for an instrument and clears the flag. On her morning walk, on her walk
home from 20:00 and asleep, `Event66` sends her talk to other branches, which clear nothing (read, unseen). After the
lesson `Event74` sends her talk elsewhere, and nothing clears the flag again. Seen in the game, from the same save: the
ocarina first played freely; a talk ended in "Do you have an instrument? Maybe you could accompany me!" and cleared the
flag; the ocarina then started the lesson, which taught the place's song with its window and left the quest Complete.
After it a talk asked after her papa and the ocarina played freely. The flag stayed clear while Link walked about the
ranch, and a save loaded there found it set again, so a later visit needs another talk. Her first ranch talk with an
ocarina, at Ready, still led to the lesson. Read, unseen: the mend adds one set-back, when an adult who wins Ingo's
second race leaves by a warp song before he rides Epona out, and the child's lesson then writes AfterGetEponaSong over
AfterWonGambleRace, so that the adult races Ingo again and loses no place. A talk also opens the lesson for the rest of
the visit, after she leaves her spot too, since the ranch sets the flag only as Link arrives and her lesson asks for
nothing but the flag.

With the lesson open in every order, the logic frees Epona as SoH's rule does: an adult at the ranch by day with
Epona's Song from any place, and the lesson keeps its own rule, a child with an ocarina by day once Malon is home. Seen
in the game: an adult who knew Epona's Song from Sheik and had never taken the lesson, in a game where Talon had been
woken and Malon's ranch talks were unplayed, won Ingo's races and rode Epona out, and `Get_Epona` read Complete. Ingo's
talk asks whether the quest is past ReadyForGetEponaSong and past ReadyForGambleRace (`Event12`, `Event14`) only to
decide whether `Event90` writes ReadyForGambleRace; both branches then say the same lines on the way to the ride (read).
An adult at ReadyForGetEponaSong, after a child's ranch talk with no ocarina, and an adult in a world where Talon never
woke free Epona the same way (read, unseen): nothing at the adult ranch reads the castle quest, Talon or the lesson's
records.

Each stone's escape scene runs Epona's step check, `SubEvent_GetEponaSong` `GetEponaSong_StepCheck`: the Fire stone's
from `Dm_SY_BancChange_EscapeDungeon` `Event159` and the Water stone's from `Event160`, each once, as the stone's quest
first becomes Complete. Unless a child has passed the ranch's gate in Hyrule Field since Talon woke (`Event40` asks the
flag `Logic/HyruleField_Common_5e73` sets there once the castle quest is past Step03_02), with the Fire quest complete
(`Event37`) it sets `IsMalonAppear_HyruleCastleSecondTime`, or with the Water quest complete as well
`IsMalonAppear_Market` (`Event38`). Nothing else sets either flag true (read). The castle flag stands a second child
Malon 2 mm from the castle's own, with a covered wagon, its horse and a second Talon asleep. The castle's own Malon
stands until Talon wakes (`Goto_HyruleCastle_IsAfter_Step03_02_Exp`, negated), both follow one schedule, and its entry
for the castle flag gives her visit's talk in place of the egg talk. So a Link who finished Dodongo's Cavern before the
egg talk met two Malons on one seat and never heard the egg talk: the castle quest never reached Step03, the egg never
hatched and Talon never woke (seen on a player's stream of 0.12.1, where Link finished the cavern as an adult). The
game's own order wakes Talon before Link reaches Death Mountain (inferred from the gates: a child goes up only past
Kakariko's guard, who asks for Zelda's letter, and Zelda waits past Talon). Every mod makes `Event37` ask an expression
of the mod's own, the Fire quest complete and the castle quest past Step03_02, so before Talon wakes the check sets
neither flag, and after it the check does what the game's does. A Link who finishes the Fire stone while Talon sleeps
meets no castle visit. If he then wakes Talon and finishes the Water stone before a child's walk past the ranch's gate,
the Water stone's check sets the Market flag, and Malon visits the Market, as in the game's order where the Water stone
comes first. The visits only thank Link and invite him to the ranch. Her first talk at the ranch writes `Get_Epona`
ReadyForGetEponaSong without asking the quest's step, so it does not need the visit's GuideToLonLonRanch, and nothing
else in the game asks for that step (read). With Epona's quest Complete the engine drops that write, and the lesson
still starts from the talk, as above. Seen in the game by an agent, each from King Dodongo's warp taken in play by a
child, through the escape scene to Death Mountain Trail:

- With the egg talk unheard, the Fire quest went to Complete and neither flag was set. At the castle Malon gave the
  egg talk, "Huh. That's an interesting outfit." to "You got a weird egg!", and the castle quest went to Step03. That
  no second Malon stood is inferred from the flag read false and her placement's presence; a picture cannot tell two
  models 2 mm apart. On the game's own check the same walk set the castle flag.
- With Talon woken (the castle quest set to Step04), the check set the castle flag. At the castle a second Talon slept
  beside Malon's seat, her talk was "Hello, fairy child!" and "Thanks for your help with my papa the other day!", and
  `Get_Epona` went to GuideToLonLonRanch.
- From the save after the egg talk, with Talon woken by hand and a Fairy Ocarina given, Malon's first talk at the
  ranch moved `Get_Epona` from Ready to ReadyForGetEponaSong, and her lesson taught the song her place held.

Not seen: the covered wagon at its place, which the castle flag also stands; an adult taking King Dodongo's warp, whose
escape goes through `Event57` to the same scene and check (read); the Water stone's escape; a Link who wakes Talon in
play.

Darunia dances at each Saria's Song from his first meeting on, at every step of `Get_StoneOfFire` (`Event35` and
`Event185`), and the switch after the dance, `Event39`, starts his gift's scene, `Dm_Goron_0030`, while the quest is not
past SariaMelodyPlay. The scene gives in `Event127` and sets the quest to DodongoCavernOpne in `Event121`. The cavern's
mouth sets DungeonStart (`Logic/DeathMountainTrail_Child_Prefab_ffa7`) and King Dodongo's warp Complete, so a Link who
opened the cavern first lost the gift. Five writes that each run once set the quest back to SariaMelodyPlay or below:
his first meeting, Impa's send-off, Zelda's Letter shown at Kakariko's gate, the first walk up the trail and Saria's
lesson. After the dance each lets the next song give again (read). In a seed the trail's first walk writes nothing, as
its scene starts played (see "What a new game starts with"). Seen in the game, with that scene unplayed: the trail's
first walk set the quest back from DungeonStart. `Event39` asks `Kaepora_HavePlayedEvent_Dm_Goron_0030_Exp`, an
expression of the mod's own that reads the scene's played flag, `HavePlayedEvent.Dm_Goron_0030`, which the game sets as
the scene plays (seen). So he gives at the first song after his meeting, at any step, and at no later one. His first
meeting plays as a child walks into his room at any step (`Logic/GoronCity_Child_Prefab_5b76`), so a child who meets him
after an adult has cleared the cavern gets the gift as well. The scene's write sets the quest back to DodongoCavernOpne
from DungeonStart, and is refused on a completed quest (read). Seen in the game: with the cavern opened first, the first
song gave, and a second song and one after the trail's first walk, its scene unplayed, gave nothing; with the quest
complete and Darunia never met, his meeting played, the first song gave, and the second gave nothing.

Darunia's son gives his tunic only as a participant of `SageOfFire`, at Ready, StopDaruniaJr and TalkDaruniaJr. His
talk at TalkDaruniaJr, `1396283892_1460050088_2425371882_C1_T`, gives it in `SageOfFire` `Event18`, and the door scene
after it sets `SageOfFire_Step02_DoorOpen` and the quest to MoveStatue. The crater's arrival from Goron City
(`Logic/DeathMountainCrater_Adult_Prefab_a0e2`), Sheik's lesson there (`_e63c`) and the Fire Temple's first room
(`Logic/FireTemple_Level_Room_00_Prefab_1ae5`) each set a later step from any earlier one, and past his step only his
own schedule, `Component/AIScheduleParam/Npc_Goron_DaruniaJr_Adult`, applies, with no talk that gives. Seen in the game,
with the quest at MeetSheik and no Goron Tunic: he stood at his post and gave nothing. SoH asks the stop for his gift
whichever way Link comes in. Every mod changes his schedule's entry [0], which holds while
`SageOfFire_Step01_DaruniaJr_BombHit` is false and stands him at his post with his plain talk. It holds while `DoorOpen`
is false instead, still reversed, and takes the actions and events of the default entry of his schedule at
StopDaruniaJr, `SageOfFire_StopDaruniaJr_Npc_Goron_DaruniaJr_Adult` in `Pack/AIScheduleParam.pack.zs`: the roll on
`Run_GoronRoll_02`, the near event `1396283892_2764576692_2425371882_D_N` and the talk
`1396283892_2764576692_2425371882_D_T`, which enters `SageOfFire` at `Step01_Npc_Goron_DaruniaJr_Adult_Talk` and gives
only once a bomb has stopped him (read). The schedule is 2,384 bytes in the game and 2,856 in a mod, and its size table
entry goes from 13,216 to 13,696. Only the gift's door scene sets `DoorOpen`, so past his step he rolls until he is
stopped, and gives once. Seen in the game by an agent with the quest at MeetSheik and at Complete, from the ledge over
his ring: he passed twice in 40 seconds, the second thrown bomb stopped him, and no near event came in the 40 seconds
after. Neither the step test in his attention files nor any test of `Logic/GoronCity_Adult_Prefab_118a` held his talk
back. His talk gave the seed's item and the door scene played, and a second talk opened his topics or a line and gave
nothing. With no bomb, A pressed as he rolled past opened nothing on three passes. His gift writes MoveStatue back from
the later step, and the quest lands on EnterCrater: `Logic/GoronCity_Adult_Prefab_d9d1` writes EnterCrater whenever the
quest is before it and Darunia's statue stands in `Area_64c2`, and it forces the statue there while the quest is past
MoveStatue (read; seen at MeetSheik). The crater's arrival and the temple's first room set their steps again as Link
passes them, but EnterTemple, GetBossKey, MeetBoss and DefeatBoss do not come again (read). `BombHit` is not saved, so
in the game's order he takes entry [0] again from MoveStatue on. In a mod `DoorOpen` is set by then, so he takes his
default entry, one unit from his post, with the balloon "It's up to you! Gowo!" in place of "Dad... Where are you?"
(read).

In the game the son rolls only once Goron City's adult arrival scene, `SageOfFire_CityIn`, has played (read). The doors
from Death Mountain Trail add the scene to an adult's arrival while it is unplayed (`GoronCity_Adult_InitDemo`). The
four doors from the Lost Woods ask `GoronCity_Adult_InitDemo_FromLostWood`, which also needs the passage's cracked rock
broken, and add `GoronCity_Arrive_FromLostWood`. The cracked rock plays the scene's other form,
`SageOfFire_CityIn_CrackWall`, as it breaks, through a request that is gone once the scene has played
(`Logic/GoronCity_Adult_Prefab_44ad`). At the trail's door the city's first scene, `Dm_Goron_0000`, comes first and
holds the son's scene back while `Dm_Goron_0000` is unplayed. So an adult who walks in from the trail before young Link
has been there finds the son standing still. The scene has his lines "Who are you?", "Are you one of THEM?! One of
Ganondorf's people?! Y-you'll never get me!" and "I'm not gonna wait for you. Bet yer mad, huh?! Good luck tryin' to
stop me!", Navi's "Hey! Wait!" and a balloon of hers, while the camera looks at him. It sets
`SageOfFire_GenerateDaruniaJr` (`SageOfFire` `Event462`), its own played flag and the quest's StopDaruniaJr (`Event4`).
The only reader of `GenerateDaruniaJr` is `Logic/GoronCity_Adult_Prefab_118a`, which creates the rolling son on it. The
same module removes the scene's two copies of him once the scene has played, and one unused arrival entry reads the
played flag too. The crater's door plays no scene, and the crater sets the quest to MeetSheik before Link reaches the
door (`Logic/DeathMountainCrater_Adult_Prefab_a0e2`). Seen in the game by an agent with a mod that leaves both values
false and the quest at MeetSheik: nobody stood at his post and no talk opened.

In every seed both values start true, so the scene never plays. The son rolls from an adult's first visit, whichever way
Link comes in, until a bomb stops him (above). The quest is left at Ready, where the scene would set StopDaruniaJr,
because nothing needs it moved. A thrown bomb writes nothing: the quest stays at Ready and
`SageOfFire_Step01_DaruniaJr_BombHit` false until his talk, whose door scene writes MoveStatue (seen). Two readers tell
Ready from StopDaruniaJr: his per-step schedules and the quest log, whose entry first shows at the gift (seen, below).
The schedules in `Pack/AIScheduleParam.pack.zs` differ (read): `FeedbackTypeWhenWalk` is `DontFeedback` at Ready and
`DoLookAndDontFeedback` at StopDaruniaJr, and `IsTurnToTerror` is false at Ready and true at StopDaruniaJr. His near
event at Ready (`SageOfFire` `Event418`) has no once-only flag, so "Can't catch me!" shows on every pass, and his talk
at Ready lacks the test for the roll's stop animation (`Event27`). `quest_reads.tsv` reads StopDaruniaJr only as
IsAfter, in his six attention files, and that test is false at Ready and at StopDaruniaJr alike. Seen in the game by an
agent with the mods of seed 2113402382: no scene played on an adult's first walk in from the trail, with "Skip" at its
default and with "Player skippable scenes" unchecked. None played for a child's save grown up that walked in from the
trail, or from the Lost Woods with the rock unbroken, where a bomb broke it. Link then watched from the ledge over the
son's ring, in the same visit after each of the three walks from the trail and from a save of the Lost Woods walk. The
son passed every 18 seconds with his balloon "Can't catch me!". After a walk in from the trail that left him rolling,
the quest stood at MeetSheik as Link came in from the crater to Darunia's room. Loaded from there on the ledge, he still
rolled, a thrown bomb stopped him, his talk gave the seed's item and the door scene played, and a second talk opened his
topics and gave nothing. A bomb thrown from the ledge stopped him at Ready. His talk then gave the seed's item, the door
scene played, and the quest went on to MoveStatue. At Ready the quest log's entry first shows after the gift, under the
banner "New Event: Disaster in Goron City". With a mod that leaves both values false, at StopDaruniaJr, where the scene
leaves the quest, the same talk showed "Event Update" (seen).

Once the Fire Temple is finished his entries [1] to [5] apply as well. Entry [1] holds on `SageOfFire_IsCompleted_Exp`,
at `AnchorAction2` in front of Darunia's door. Entries [2] to [5] hold on `SageOfFire_FromCrater`, `_FromCrater_FarJr`,
`_FromDeathMt` and `_FromDeathMt2`: unsaved Bools, set only while the quest is complete and his temple talk
(`Npc_Goron_DaruniaJr_SageOfFireClearTalked`) is not done. The arrivals from the trail and the crater set `FromDeathMt`
and `FromCrater` (`SageOfFire_CityInFromDeathMt` and `_CityInFromCrater`), and the areas of
`Logic/GoronCity_Adult_Prefab_a09c` and `_64b3` set `FromDeathMt2` and `FromCrater_FarJr` (read). All five start his
talk after the temple, which gives nothing. With the temple finished and entry [0] alone changed, [0] and [1] both held,
and he stood in front of Darunia's door and gave nothing (seen). The rule that picks between two entries is not read, so
every mod changes entries [1] to [5] too. Each holds on an expression of the mod's own, such as
`Kaepora_SageOfFire_IsCompleted_AND_DoorOpen_Exp`, that holds while its own flag and `DoorOpen` both do, and keeps its
talk. Until his gift sets `DoorOpen`, entry [0] is the only one that holds, at any step and after any arrival, so with
the temple finished he rolls until he is stopped and gives once. From then on the five hold as in the game (read). Seen
in the game by an agent with the temple finished, loaded in Goron City: he gave once, and nothing more. `DoorOpen` went
to 1 and the quest stayed Complete, as the engine refuses his gift's write of MoveStatue. A second talk in the same
visit gave nothing. After Link left and came back he was not at his post, and he stood at Darunia's door with the
balloon "Welcome back!", where two talks gave only his lines. So his talk follows the changed flag at once, and his spot
at the next load. After a walk in from the trail his talk after the temple sets `FromDeathMt2`, so entry [5] can hold
beside [1], with its spot by the trail's entrance; where he then stands is not settled, and both start the talk that
gives nothing (read).

`Logic/GoronCity_Adult_Prefab_118a` also makes the adult city's two shutters, Darunia's
(`Obj_Goron_SwitchShutter_A_01_065a`) and the Goron Shop's (`_A_02_6d61`). Each opens on `SageOfFire_Step02_DoorOpen`,
and each is removed once `SageOfFire` is past TalkDaruniaJr, so an adult who comes in from the crater, after Sheik's
lesson there or after the Fire Temple's first room finds the shop and Darunia's room open before the son has given
(read). SoH asks the son's stop for the shop (`RR_GC_SHOP` in `goron_city.cpp`). Every mod makes the shop shutter's
`Logic_Delete` read no node and hold false, the form of the module's other unwired true-or-false inputs, so the shutter
follows `DoorOpen` alone. Four bytes change and the module keeps its 12,716 bytes. The shutter's node still lists node 2
among its plugs under `Logic_Delete`, where the module's other unwired inputs have no plug (measured), and the game
follows the input (seen, below). Darunia's shutter is as the game has
it, so a Link who comes in from the crater walks out of his room. When the shop's shutter turns on, the module sets
`Npc_Goron_011_Shop_Adult_Surprise` and clears `EnteringStore_Hello_Standby` (read). Seen in the game by an agent with
the mods of seed 2113402382: before any stop, at MeetSheik, Ready and Complete, the shutter stood and A at it opened
nothing, and at MeetSheik a Link in Darunia's room walked out into the city. A bomb stopped the son at each of those
steps and his talk gave the seed's item. The door scene after it showed both shutters sliding open, and in the same
visit `Surprise` went to 1 and `Hello_Standby` to 0. Loaded in the city after the gift, at each of the three steps, the
shop stood open and the shopkeeper offered his goods, and at Ready Darunia's room stood open to its statue. Back in from
the crater after the gift, the shop stood open and the shopkeeper offered his goods, and his balloon and first line were
"The door opened!" and "Whoa! Someone new? And at a time like this?". With the shop's `Logic_Delete` as the game has it,
in the same state, both were "Everyone's gone...". Two later visits after the gift, each begun from a save, brought the
same balloon and first line with either module: "The door opened!" and "Whoa! Someone new? And at a time like this?",
then "Everyone's gone..." and "No one's here, so no one is buying anything! Except maybe you? Please?".

With "Biggoron Quest" ticked, a mod changes one more write. Biggoron's hand-over for the Claim Check,
`Npc_Goron_Biggoron_Adult` `Event89`, sets `SubEvent_GetSwordBigGoron` to Complete after his gift, and his question
`Event49` asks `SubEvent_GetSwordBigGoron_IsCompleted_Exp`, so he gives once. A receipt found elsewhere can come before
adult Anju's talk, and she offers her gift only while the quest stands at Ready (her schedule's
`SubEvent_GetSwordBigGoron_IsAfter_Ready_Exp` in `quest_reads.tsv`), so the write would lose her place (read). The event
before the write, `Event112`, goes on to `Event21`, the write of his talk flag in his talk after the quest, which now
records the claim `Kaepora_Once_14299450766367161284`, and `Event49` asks `Kaepora_Once_14299450766367161284_Exp`, an
expression of the mod's own that reads it. So his hand-over writes no step of the quest: he gives once in either order
with Anju's talk, and the quest never completes, as in SoH. Seen in the game in both orders: Biggoron first, he gave his
place's item, his claim went to 1 and the quest stayed at Ready, and Anju then gave hers and moved it to StartSubEvent;
Anju first, he then gave his, the claim went to 1 and the quest stayed at StartSubEvent. With both given, the receipt
shown again got only his line about carrying it, and Anju gave nothing.

Two presences are among them. King Zora's ice, told with the story gifts above, is `SageOfWater` at `Complete` on
`Actors/3341274640047764997/Presence/FlagName` of `Banc/ZoraDomain/ZoraDomain_Adult_Alternative_Static` in
`quest_reads.tsv`. Lake Hylia's wall, told with Zora's River above, is `SageOfWater` past `Step03` on
`Actors/2935529029587700987/Presence/FlagName` of `Banc/HyruleField/HyruleField_Adult_Dynamic`. The tree's wall beside
it asks a flag of the Water Temple and no quest, so `quest_reads.tsv` has no row for it.

With "Gerudo Pass" ticked among the gifts, or the pass among the "Start with" items, Link can hold the Gerudo Pass
apart from the carpenters' rescue, and the Gerudo follow the pass, as SoH's guards follow its card. In the game they
follow the Spirit quest: each reader that decides whether the Gerudo accept Link asks whether `SageOfSpirit` is past
Step01, which the scene after the last carpenter writes (`SageOfSpirit` `Event146`), and the same scene hands over the
pass (read). A catch then plays the guard's lines and puts an adult without the Hookshot out by the carpenters' boss at
the valley's end of the fortress, and jails one with it, in a cell he leaves with it.

The Light sage's quest, `SageOfLight`, stands at Ready in a new game, and only the first pull's last scene writes it,
to Complete (`AllSage` `Event1`). No flow, module, schedule, placement or pack member of the game names the quest, its
step value or one of its expressions, and neither does the program, by text, by hash or as a constant its code builds
(measured). The plan gives its Ready step the pass's record as the value it moves on by (`forced_steps`, as the Forest
quest's Step03 follows `IsGet.Item_Hookshot`), so the quest goes on to Complete once Link holds the pass. Each reader on
the pass's side then asks the pass:

| Readers | Files | Edit |
| --- | --- | --- |
| Step comparisons that turn a guard on, or make a Gerudo, at Step01 or before: outside, rooms 2, 5 and 6, the archery attendant, the gatekeeper and her partner on the wall | `Logic/GerudoFortress_Level_Exterior_01_a401`, `_Level_Room_02_5d06`, `_Level_Room_05_ee1c`, `_Level_Room_06_ade9`, `Logic/MiniGame_HorsebackArchery_8380`, `Logic/GerudoFortress_Common_1d80`, `_178b` | `SageOfSpirit` and `Step01` read as `SageOfLight` and `Ready` |
| `SageOfSpirit_IsAfter_Step01_Exp` named by room 6's jail door and its Gerudo once Link is accepted, the schedules of fourteen Gerudo, and the archery attendant's at the archery's Ready step | `_Level_Room_06_ade9`, `_Level_Room_06_1561`, `Npc_Gerudo_003_Adult`, `004`, `006`, `007`, `009` to `018`, and that member of `Pack/AIScheduleParam.pack.zs` | `Kaepora_GerudoPass_Exp`, an expression of the mod's own on the pass |
| The catch's questions, the jail scene's and a room 2 guard's balloon | `SageOfSpirit` `Event99`, `Event123`, `Event389`; `Dm_Gerudo_0010` `Event40`, `Event93`; `Npc_Gerudo_013` `Event20` | ask `Kaepora_GerudoPass_Exp` |
| The game's expressions that join the step with another value | `GerudoFortress_GoToPrison_AND_Step01_Exp`, `NPC_Gerudo_005_HaveNotFirstTalk`, `GerudoFortress_Npc_Gerudo_018_LookPrison_After_Step01` | redefined with the pass in the step's place |

Of 196 readers of the step and its expressions, 115 decide whether the Gerudo accept Link, 75 belong to the rescue,
and the rest tell a later step or a map's state (measured from the game's files). No module, schedule, flow, placement
or pack member holds readers of both sides, so each file follows one. Two of the game's expressions are read by both,
`SageOfSpirit_IsAfter_Step01_Exp` and `SageOfSpirit_IsNotAfter_Ready_EXP`, so neither is redefined. The 15 castle
soldiers share the guards' AI, which names the rescue's expression only as a default, and stay as they are. So do the
Gerudo's look-at interest and their reaction to a small hit (42 pack members), which catch nobody.

The rescue keeps what is its own: the cells, the thieves and their keys, and the scene after the last carpenter with
its item. The carpenters are Step01's participants and the cells' modules take the thieves away past Step01, so a
quest the pass moved would lose the rescue (read). The valley's bridge and tent, the carpenters' boss and the running
man follow the step, as SoH's follow the rescue. The Spirit Temple's door at the Colossus waits for the rescue too, and
the gatekeeper's talk asks for the pass and writes no step (both above).

Two writes of `SageOfLight` Complete would let the Gerudo accept a Link without the pass: the first pull's last scene,
which an adult start plays too, goes on from `Event153` to `Event18`, past `Event1`, and Rauru's write after the first
pull with "Door of Time" at "Open" or "Song only" names Ready.

With the pass first, the Gerudo let Link be at Step01, or at Ready if he has not met the carpenters' boss, and the
gate opens. The cells still call, the thieves come, and the rescue plays as in the game and gives its item. The walk
into the Wasteland at Step01 writes nothing: it writes Step03 at Step02 exactly (read). With the rescue first and no
pass, the Gerudo catch Link as before it. A "Free" fortress with the pass ticked starts after the rescue without the
pass, so the same. With the group unticked and no pass started, the rescue hands over the pass in its own scene, or a
"Free" fortress starts with both, and no file changes.

Seen in the game by an agent, with a seed's mod with only "Gerudo Pass" ticked among the gifts:
- With the pass and no carpenter free, an adult went up the stairs a guard watches and across the yard by day and was
  not caught. The same mod without the pass caught him on the stairs: "You there!", "You trespass upon the fortress of
  the Gerudo! Into a cell with you!", and he stood in Gerudo Valley by the carpenters' tent after the load.
- After the rescue, with no pass and neither the Bow nor a Hookshot, the same catch and the same lines put him out in
  the valley by the tent, and so did a "Free" fortress's new game with the pass ticked. With the Hookshot and no pass
  after the rescue, a guard caught him on the stairs, and the catch threw him into the jail's cell under its high
  window, its iron door shut, with the quest still at Step02.
- With the pass and no carpenter free, room 2's guards chatted and one talked to Link, and none caught him. In room 6 he
  walked among its guards, and guard 018, whose schedule's strings the swap leaves out of sorted order, walked her route
  to its end and talked as her schedule's default entry says ("How dare you come here..."); none caught him. The
  gatekeeper talked, the gate's scene played, the gate opened, and the quest stayed at Step01 after her talk and after
  the walk out onto the sand. The Proving Grounds Attendant took 30 rupees and opened her gate. The archery attendant's
  talk opened, with her lines for a Link with no horse and no bow, and with the Fairy Bow and Epona she offered her
  range and asked for his horse.
- With the pass, Shiro's talk in his cell brought his thief. With her key, his cell opened, the captain's scene played
  and gave the seed's item, a Red Rupee, the quest went to Step02, Link still held one pass, and he walked off
  uncaught.
- With the pass, the gate's flag set and the quest at Step01, Sheik's lesson at the Colossus played to its end and
  left the quest at Step01. Link then walked into the temple's doorway and stood in its dark with the Colossus's map
  on the screen, and no load took him into the temple.

Not yet seen: whether the Bow or a Hookshot takes an adult past a guard without the pass, as SoH's rules count; a
thief dropping her key with the pass held; the first pull with the door open; an adult start.

A mod also rests on a step in these places, where no write changes:

- The pedestal's module, `Logic/Market_Adult_Prefab_89da`, takes the sword's interaction away while `SageOfForest` is
  not complete. Every mod makes it ask `AllSage_IsAfter_Ready_Exp`, so every adult can put the Master Sword back:
  `AllSage` waits on nothing, stands at Ready in a new game, and passes it only in the first pull's last scene,
  `Market_Adult_AllSage_Start`, whose `Event18` writes Step01.
- Sheik's schedule sends him to `AnchorAction1` of `Banc/Market/Market_Adult_Static` until `SageOfForest` is complete.
  Every mod moves that anchor from in front of the pedestal to behind it.
- Kakariko's gate up Death Mountain is two shutters of `Banc/KakarikoVillage/KakarikoVillage_Child_Static`,
  `Obj_Kakariko_SwitchShutter_A_01` `12026576868161567636` across the way and `4581682640851705628` beside it. The
  file's `PlgGdTable` binds the first one's group to `Npc_Hylia_Soldier_003_GateOpen`, which the guard sets when he
  takes Zelda's Letter, and the second one's to `Npc_Hylia_Soldier_003_GateClose`, which his quarrel over the Keaton
  Mask sets (read). The first slides open on its flag (seen), and the second across the way on its flag (inferred). The
  game makes the first while `Get_StoneOfFire` is before DeathMtTrailIn
  (`Logic/KakarikoVillage_Child_OpenGate_Prefab_1fcc`, node 2), and the second while it is after KakarikoVillageLetter
  (`Logic/KakarikoVillage_Child_GateClose_Prefab_6b8b`, node 2). A child passes that step without the letter: Goron
  City's wall, broken from the Lost Woods, writes KokiriForestIn (`Logic/Gimmick_GoronCity_BrokenRock_4403`). So the
  gate stood open for a child who never showed the letter (seen twice, once on 0.7.1, once with the quest Complete and
  the flag at 0). Every mod makes the first shutter while `Defeat_Ganon` is before Complete, and the second while
  `Get_StoneOfFire` is after Complete. `Defeat_Ganon` waits on nothing and turns Complete only at Ganon's last blow: of
  2,100 saves kept from play and looks, from a new game's first autosave to the complete game, every one holds it at
  Ready or a later step and none at NotReady or Complete (measured). No step follows Complete, and where the game means
  "at or after" it reads `IsAfter` and `IsEqual` together, as the Door of Time's module does (read). So the first
  shutter stands in every state a save can hold and slides open on the guard's flag alone, as SoH's gate opens in a
  seed, and the second never stands. The quarrel now moves nothing, and nothing else reads either module (read). Seen in
  the game with a mod of this change: from the village side, a child of a new game found the gate shut, and so did a
  child with the Fire quest Complete and the flag at 0, who stopped against it; with the flag at 1 it stood open and he
  walked through. With the quest past the letter's step and the gate shut, the guard took the letter, the gate slid
  open, Link walked through, and it stood open after a reload; the guard's write set the quest back, and the walk up the
  trail then wrote DeathMtTrailNpc. Down the trail from Goron City, before King Dodongo and after him, Link stood behind
  the shut gate, could neither talk to the guard nor show him the letter through it, and walked back up the trail. In
  the quarrel the guard said he shuts the gate and its scene played, but the gate stayed open and Link walked through.
- With "Kokiri Forest" at "Closed" or "Closed Deku", Mido's schedule loses its last entry, the one on
  `Goto_HyruleCastle_IsCompleted_Exp`. With "Closed", the schedule of the Kokiri at the bridge, `Npc_Kokiri_007_Child`,
  loses its own.
- With "Door of Time" at "Open", the door's module, `Logic/Market_Common_f252`, asks `AllSage` at Ready or after in
  place of `DoorOfTime` at Step06 or after (node 8), so the door stands open for both ages from a new game on. The
  child's pedestal, `Logic/Market_Child_Prefab_e700`, starts the first pull on `AllSage` at Ready exactly in place of
  `DoorOfTime` at Step06 exactly (node 2), and node 5 starts the later pulls on `AllSage` past Ready, as in the game.
  Rauru's write after the first pull, `DoorOfTime` `Event93`, names `SageOfLight`, which `Market_Adult_AllSage_Start`
  `Event1` completes next. Where the Gerudo follow the pass, the write names that quest's Ready and the scene goes on
  past `Event1`, so the quest follows the pass alone (see "Quests"). So a pull before Zelda, the stones or the Ocarina
  of Time leaves `DoorOfTime` at its step,
  and Impa, the escape, the moat's Ocarina of Time and the Song of Time still wait for the child. Seen in the game:
  the door open for a child before Zelda, and after the first pull `DoorOfTime` still at NotReady. Seen in the game
  after a first pull before Zelda: Zelda's scene and letter, Impa's lesson and her send-off came (`DoorOfTime` Step02
  after it); Barinade's warp with the Goron's Ruby got brought Step03; then Zelda's escape, the moat's Ocarina of Time,
  the Song of Time, the altar's scene and a later pull came (`DoorOfTime` Step06). An adult can also beat King Dodongo
  first. Seen in the game: his win plays the child's two films, `Dm_DeathMtTrail_0020` and `Dm_DeathMtTrail_0025`,
  with adult Link at a child's size, the place gives inside the second, `Get_StoneOfFire` goes to `Complete`, and the
  stone check runs.
- With "Door of Time" at "Song only", the Song of Time at the altar opens the door at any step of `DoorOfTime`, and
  the quest keeps its step. The altar's ocarina point (`Obj_TimeTemple_SpiritStoneBase_A_01`'s `ReplaceEventParam`)
  starts the door's scene unless `Market_Child_TimeTempleDoor_OcarinaReacts` holds, which in the game is any step but
  Step05, or the door's flag `Market_Child_TimeTempleDoor_Opened` set. The plan redefines that expression as the flag
  alone. The scene, `DoorOfTime_OpenDoor`, goes on from `Event92` to `Event69`, past its question of the quest past
  Step04 (`Event60`), and ends at `Event145`, before its write of Step06 (`Event57`). The door's module still opens the
  door at Step06, so the door in `Market_Child_Static` and `Market_Adult_Static` stands only while the flag is false.
  The first pull and Rauru's write are "Open"'s. The quest never reaches Step06, so its log page stays at the step it
  had (read). Seen in the game: a child who had never met Zelda, and a child after Impa's send-off with King Dodongo and
  Barinade unbeaten, played the song on the Fairy Ocarina at the altar, and the door opened with `DoorOfTime` at
  NotReady and at Step02. After a menu save and a reload the doorway stood open, the child walked through, drew the
  sword and grew up, with the quest where it was. The adult walked out through the doorway, and a child who had put the
  sword back walked in again after a reload and drew it again. With the door opened so, Zelda's courtyard scene moved
  the quest to Step01, and with both stone quests complete Impa's send-off and Zelda's escape brought Step03 and Step04.
  Without the Song of Time, its notes and Zelda's Lullaby at the altar opened nothing. After the scene and after a
  reload the altar showed no Spiritual Stones. The lines that say the door needs the three stones and the Ocarina of
  Time, or that it is shut when Link may have opened it, say instead that the song alone opens it: Zelda's first talk
  in the courtyard (`Dm_HrlCastle_0050_0006`, `_0007`, `_0008`, `_0010`, and the second and third boxes of `_0016`),
  her talk after it (`Npc_Hylia_Zelda_Child` `Talk_06`, and the second and third boxes of `Talk_09`), and the quest
  log's page on her (`Info_Goto_HyruleCastle` `Complete`). Seen in the game: each showed as written, within its box or
  its page.
- With "Gerudo Fortress" at "Free", a new game starts as after the carpenters' rescue, as SoH's game starts its free
  carpenters. Of the 129 values the rescue changed in a menu save (measured, a save before the rescue against one
  after it), these are the ones the game's files read, and each freed carpenter starts with his five:
  `GerudoFortress_Saved_Npc_Hylia_0NN_Adult` true, which the cell's module reads to take the carpenter away and the
  tent's placement to stand him there; `GerudoFortress_DestroyGerudoThief_Npc_Hylia_0NN_Adult` true, so his thief
  neither comes nor leaves her key; `GerudoFortress_Npc_Hylia_0NN_Adult_IsCallingHelp` false;
  `IsGet_SmallKey_GerudoFortress.SmallKey0N` true, the thief's key taken; and `IsChainLockDoorOpen.<hash>` true for
  his cell's shutter (013 `3863558049542520938`, 014 `12201947902126135747`, 015 `13654920463841843247`, 016
  `13796324535605592497`). `GerudoFortress_Meet_FourCarpenter_NumOfCarpenterHelped` counts the carpenters helped and
  `_02` the ones left, 4 and 0, which the cells' and the carpenters' boss's talks branch on. `Step_SageOfSpirit`
  starts at Step02, the step the scene after the last carpenter writes (`SageOfSpirit` `Event146`). The valley's
  mended bridge follows it, and so do the guards, the gate, the archery range and the Training Ground's keeper unless
  "Gerudo Pass" is ticked (read). The
  carpenters' boss, `Npc_Hylia_012_Adult`, plays his introduction on the valley path while
  `GerudoValley_Npc_Hylia_012_Adult_GarudoIntroduce` is false and writes Step01 with no test (`Event121`), which would
  turn the fortress against Link again, so that value starts true. `HavePlayedEvent.Dm_Gerudo_0023`, the last cell's
  scene, starts true too: the map marks carpenter 016's cell by it. The rescue's place leaves the seed, and the seed
  starts with the Gerudo Pass unless "Gerudo Pass" is ticked. Ticked, the pass joins the pool in place of one Red
  Rupee with no place of its own, as SoH's pool holds a shuffled card, and the Gerudo follow the pass (see
  "Quests"), so they catch Link from the start until he finds it. Seen in the game by an agent, on saves with these
  values written by the look: an adult among the fortress's guards by day was not caught; the gatekeeper opened the
  gate to a Link with the pass; the archery range's and the Proving Grounds' attendants talked,
  and the latter took 30 rupees and opened the gate; the valley's bridge stood mended; carpenter 013's room held an
  open cell with no carpenter, thief or key; the walk into the Wasteland wrote Step03; and the Requiem's landing led
  into the Spirit Temple. Not yet seen: a new game started from the title with the quest at Step02, and the freed
  carpenters at the tent. With "Fast", carpenters 013, 014 and 015 start freed with their five values each, the counts
  start at 3 and 1, and the quest stays where play puts it. The cell's flow, `SageOfSpirit_RescueCarpenter`, adds one
  to the count and plays `Meet_FourCarpenter_ClearEvent` when it is not 1, 2 or 3 (`StepCheck_Clear`,
  `Check_NumOfCarpenterHelped`, read), so the first carpenter freed is the last. Carpenter 016, Shiro, stays: his cell
  is the westmost, nearest the outskirts, as SoH's Fast leaves its 1 Torch carpenter (inferred). His thief still comes
  and drops key 04, which opens his cell (read). The rescue's place stays as "Vanilla" has it. A carpenter free from
  the start leaves no thief and no key, so his SoH place holds junk, as SoH's pool puts a Recovery Heart there. Seen
  in the game by an agent, with three carpenters' values set and the count at 3: opening the last cell played Shiro's
  talk, the captain's scene and "You got a Gerudo pass!", and the quest went to Step02. Not yet seen: the fight with
  the last thief under "Fast".
- With the songs shuffled, the Requiem started, or the Gerudo Pass shuffled or started, the Spirit Temple's door at the
  Colossus stands on `SageOfSpirit_IsAfter_Step01_Exp` (above).
- With "Malon's Egg" ticked, the area at the top of the castle's vines stands only for a Link who got the Weird Egg. It
  hatches the Chicken while `Goto_HyruleCastle` is at Step03, the step Malon's talk writes.
- With "Ganon's trials" at "None", nothing writes `Defeat_Ganon` Step04, and the boss door's write of Step05 goes
  forward (read).
- With "Opening movie" under "Skip", `HavePlayedEvent.Dm_Kokiri_0030` starts true. It is the flag that forces
  `Meet_DekuTree` to Ready, Navi waking Link.
- With "Age" at "Adult", or at "Random" when the seed draws an adult, a new game starts by the Master Sword's pedestal
  through the first pull's own last scenes, with the opening movie skipped. The four sequence modules that name Kokiri
  Forest as the first scene, `Sequence/FormalSequence.root`, `Title.module`, `NormalTitle.module` and `Opening.module`,
  name the Chamber of Sages, and `Opening.module` starts `SageRoom_MeetRauru` in place of `Opening_Introduction`.
  Rauru's entry goes on from `Event142`, its preload of the temple, to `Event96`, the move there, past his films
  `Dm_SageRoom_0000` and `Dm_SageRoom_0005`. The move starts `AllSage` `Market_Adult_AllSage_Start`, whose entry starts
  at `Event2`, past Sheik's films `Dm_TimeTemple_0050` and `Dm_TimeTemple_0055`. From there it stands Link by the
  pedestal and writes `AllSage` Step01, `SageOfForest` Step01 and `SageOfLight` Complete, as every first pull does,
  but for the last where the Gerudo follow the pass (see "Quests").
  `Sequence_IsChildhood` starts false, and the pull's films `HavePlayedEvent.Dm_TimeTemple_0030` and `_0040` start
  played. The start gives the Master Sword, and what Rauru's place holds in place of `Dm_SageRoom_0005` `Event48`.
  `DoorOfTime` stays at NotReady, so Impa, the escape, the moat's Ocarina of Time and the Song of Time still wait for
  the child. Sheik's second film sets `HrlField_HasEnteredFirstTime_Adult` (read in its flow), and while that value is
  true the program stops the world's time at 20:00 (read in the program). Passed, it stays false, and the time runs
  from the first frame. Seen in the game: a new game passed
  quickly through Rauru's and Sheik's scenes to the pedestal, as an adult with the Master Sword and the Light Medallion.
  "Return" made him a child there, who walked out to the Market and whose next pull played only the short change of age.
  With the two values every seed starts, the time ran from night into day. That child's Map tab said "Unavailable right
  now" (seen): the forest's name banner, in the scene that plays as Link first walks out of his house, is the only
  writer of `IsVisitLocation.KokiriForest`, which every seed starts true (below), and the forest's banner area and the
  close of its first guide wait for Saria's run-up after it (read). So an adult start starts Saria's greeting
  played (`HavePlayedEvent.Dm_Kokiri_0045`, `_0050` and `_0060`) whatever "Saria's greeting" says: with her run-up
  alone played, she was not by the house for the returned child, and her talk never came (seen). Seen in the game by
  an agent with the Market and Hyrule Field visited and the quest log open (below): the log listing its quests and the
  Map tab drawing Hyrule Castle Town by the pedestal.
- In every seed `IsVisitLocation.<area>` starts true for each of the 36 areas of `RSDB/Location`, `IngoRanch` with
  `LonLonRanch` as the game writes them. 33 of those areas are marked `IsShowLocationUIFirstTimeInDemo`: until such an
  area is visited, its `LocationArea` asks for no banner and the banner manager writes no visit (read in the program).
  The only writers then are the large name banner a flow opens, `UISystemActor.EventTriggerOpenLocationUI`, which the
  36 scenes the game plays on a first arrival open, and the small banner of a warp song's landing or of Farore's Wind
  (read). The Map tab shows "???" in place of an unvisited area's map, the world map keeps it under clouds with no
  name, a neighbor's map leaves the exit into it unnamed, and the minimap hides in it (read in the program; the minimap
  inferred). Seen in the game by an agent for Goron City: with its value false the world map kept the city under clouds,
  the trail's map named no exit into it and the Map tab inside it read "???"; with it true all three showed. Other
  readers have an area of their own (read in the game's files). Three owls go by them: in Hyrule Field the owl whose
  talk, `Dm_HrlField_0040`, names Lake Hylia and Gerudo Valley leaves once Gerudo Valley is visited
  (`Logic/HyruleField_Child_Prefab_445a`), and the owl who asks for `Dm_HrlField_0050` leaves once Lake Hylia is
  (`Logic/HyruleField_Child_Prefab_b9db`), so neither stands in a seed; the owl at Lake Hylia, `Npc_Kaepora_LakeHylia`,
  stands there once the lake is visited and the castle quest is complete, until the Temple of Time's
  `Dm_TimeTemple_0086` has played (`Logic/HyruleField_LakeHylia_Child_Prefab_32f1`), so in a seed he stands from the
  castle quest's end. A range of the music table waits for Gerudo Valley's visit and another for the Water Temple's;
  Navi's talk after the Song of Time picks its line by the Temple of Time's, and a balloon of hers in the field by the
  Market's.
- In every seed the scenes the game plays the first time Link arrives in a place start played, the camera's first look
  over it: 33 of the 36 events that open an area's large name banner (read in the game's flows). Each starts by the
  played flag its place asks before it plays it. That is the scene's own at all but two places, which ask another flag
  and then play the scene with no test of its own. On the child's first walk into Hyrule Field the field starts the
  owl's entry while his talk (`Dm_HrlField_0010`) has not played, and the entry plays the field's scene and the sunrise
  before the talk. The shutter of Ganon's Castle's lobby plays the lobby's scene while
  `GanonCastle_Dungeon_SeeTowerBarrier` is false, and sets it after. The field's arrival at Lon Lon Ranch
  (`Entry_LonLonRanch`), which plays the ranch's scene, starts played too, as Malon's module at the ranch reads its
  flag. So does Goron City's adult arrival
  scene, `SageOfFire_CityIn`, with the flag that creates Darunia's son (above). The talk that rides on these scenes
  goes with them: the owl's in Hyrule Field with the sunrise before it, the owl's at Hyrule Castle, Rauru's lines about
  the barriers, and Navi's first talk in the Deku Tree and her heat warning in Death Mountain Crater (read). Navi's
  guide after the Deku Tree's scene is the only writer of `ActionGuide_IsEnd.Navi`, which her call waits for all game,
  so it starts true too. The owl's talk in the field gives the amiibo item, `Pouch_Amiibo` (`Goto_HyruleCastle`
  `Event205`), which the Items tab shows only while one is held and a shop asks for before it offers Zelda Notes
  (`DisplayShop` `Event105`), so every seed starts `IsGet.Pouch_Amiibo` true and one in the pouch, as the talk leaves
  them. What the scenes and their callers write was read for each: the visit, which every area starts with (above);
  quest steps that would set a quest back in a seed; and three quest steps whose readers tell them from the step
  before (`remake/quest_reads.tsv`). `Get_StoneOfFire` GoronCityDarniaroomNpcTalk01, Goron City's arrival, at which a
  Goron's talk (`Npc_Goron_005_Child`) writes the next step, and `SageOfSpirit` Step04, the Colossus's arrival from the
  Wasteland, which four lines of two Gerudo and the Wasteland's guide Poe ask for, gate nothing. `Get_StoneOfForest`
  MeetBoss, which the walk into the Deku Tree writes after its scene, is asked for by a line of Link's bed
  (`LinkSleepInBed` `Event81`), so the quest stays at GoInside until GoToBossRoom; the game's drop rules ask for it in
  the Deku Nut's row too, and every mod's rules name another value (above). The castle quest, `Goto_HyruleCastle`, never
  stands at Step02: its only writer is the owl's talk. So the Market's request at Step02
  (`Logic/Market_Child_Prefab_c061`), which writes Step02_01, never fires, and the quest goes from Ready to Step03 at
  Malon's talk at the castle, as the warp after Gohma writes no Step01 in a seed (below). Three more things go (read):
  eight air walls at Lon Lon Ranch's gate in both ages' field, which stand while the ranch's scene, `Dm_LonLon_0010`, is
  unplayed; an area of five Stalchildren in the child's field once the castle quest is complete, which
  `Logic/HyruleField_Child_Prefab_e16a` deletes once Zora's Domain's scene has played; and an area in the Water Temple's
  first room that forbids placed enemies, which only the walk in that plays its scene creates.
  Kokiri Forest's first scene is left to "Saria's greeting": Link's house plays it from its door until Saria's run-up
  has played, and the greeting starts that played (above). Dodongo's Cavern's scene plays as Link walks past the
  cavern's first cracked wall once the wall is broken, and its played flag is also one of the two values that delete
  that wall on every load (`Logic/Gimmick_DodongoCavern_FirstDemo_5e49`, node 7); the other is
  `DodongoCavern_NaviHelp_00_00`, which the wall's break sets (node 6). So that scene starts unplayed, and in every
  plan its part `C01`, which its first part calls, starts at its banner, `Event11`, and ends there. Jabu-Jabu's
  swallow, `Get_StoneOfWater` `StoneOfWater_ArriveJabuJabuBelly`, goes on to the belly's scene with no test of a flag,
  so in every plan `Event147`, its music, goes on to `Event197`, past the scene. Saria's farewell on the forest's
  bridge, `Goto_HyruleCastle` `KokiriForest_ArriveLostWood`, sets `HyruleField_ChangeENV` (`Event218`), which gives
  Hyrule Field the clear-sky palette `MainField_Bluesky_First` (`WorldMgr/WorldParam/HyruleField_Child`), and only the
  owl's talk in the field clears it (`Event217`), so in every plan `Event44`, the farewell's last scene, goes on to
  `Event42`, its scene change, past the write. Seen in the game by an agent on a mod of the same seed and settings
  without that edit, standing in the field from the same start: with the value true the field turned orange after four
  minutes of play, and with it false it stayed in daylight. Seen in the game by an agent, on a plan of 0.9.1 with these
  start values: with Dodongo's flag true the first cracked wall was gone from a new game, and with it false the wall
  stood. Seen in the game by an agent with mods of seed 2113402382 at five settings, each with "Player skippable scenes"
  unchecked and without Goron City's two values (above), which only an adult's Goron City and its doors from the trail
  and the Lost Woods read: of 67 looks at first arrivals, one never reached control at its start and 66 arrived. No
  first-visit scene played but Kokiri Forest's, with "Saria's greeting" unchecked, and the cut of Dodongo's Cavern's.
  The scenes that did play were the story scenes two doors carry beside the first visit, Kakariko's fire for an adult,
  which still held Link when each of its three looks ended, and Goron City's arrival scene, `SageOfFire_CityIn`, on an
  adult's first walk in from the trail; and the warp songs' landings. The two Goron City looks ran again with the two
  values. On the adult's first walk in from the trail no scene played, Link stood at the trail's landing in control
  under the small banner, and the quest stayed at Ready. Jabu-Jabu's swallow set Link down in the belly, standing and in
  control. The Map tab drew the area in 61 of them; the others ended in Kakariko's fire or in the tower beyond the lobby
  of Ganon's Castle, whose Map tab reads "Unavailable right now" in the game too. The lobby shows no area name with its
  scene played. The 19 looks of the first priority, again with that box checked, as it is by default, and also without
  the two values, gave the same verdicts: Jabu-Jabu's swallow, whose fountain film the box skips, set Link down in the
  belly with the loading screen gone, his hearts shown and the Map tab drawn; Dodongo's Cavern's cut showed its banner;
  and Goron City's arrival scene played on an adult's first walk in. Kakariko's fire for an adult was skipped, and
  Sheik's talk and lesson after it held Link when the looks ended. The only quest steps written were the story scenes'
  own, the swallow's `Get_StoneOfWater` Step09, and `SageOfWater` Step03, which the walk into the Ice Cavern writes with
  its scene or without (read). With the cavern's scene cut, a bomb opened the first wall, the banner showed, and the
  wall was still gone after an adult walked out of the cavern and back in, and after a child's load with the bomb's
  value alone.
- In every seed `HyruleField_ArriveEntrance` and `HavePlayedEvent.Dm_HrlField_0020` start true. The program holds the
  world's time until the first is true, which only the owl's scene on the child's first walk into Hyrule Field sets, and
  stops the afternoon at 15:00 until the second, the played flag of Impa's send-off film, is true (read; the stop at
  15:00 seen in the game). SoH's logic gives a child day and night from the start. Seen in the game with both values: a
  child's new game read 06:19 in Kokiri Forest and 13:43 in Hyrule Field, and the time ran on to night. In a seed the
  owl's scene, which sets the clock to 07:00 in the game, starts played (above). Nothing on the send-off's way asks the
  film's flag (read), and Impa's lesson, her yes and the send-off's scene played with it already true, leaving
  `DoorOfTime` at Step02 and `Get_StoneOfFire` at KakarikoVillageNpc as in the game (seen). The flag also picks the
  later lines of two Market talks, and lets the owl at Zora's River wait for a child who has not learned Saria's Song
  (read).
- In every seed `UI_IsFinishChallengeMenuOpenEvent` starts true, so the quest log, "Threads of Time", is open from the
  first frame. While it is false the minus menu names that tab "???" and its page is empty (seen). Its only writer is
  the owl's talk on the child's first walk out of Kokiri Forest, `Goto_HyruleCastle_Kaepora_00`, which sets it with no
  test, gives `Pouch_Amiibo` and writes `Goto_HyruleCastle` Step02 (read). The field module asks for that talk only
  while it is unplayed, and takes its area away once `Goto_HyruleCastle` is past Step01. So in the game a child who
  talks to Malon at the castle first never meets the owl: the child an adult start brings back did so, and his quest log
  stayed empty (seen). In a seed the talk starts played (above), so no child meets him. The value and
  `UI_IsOpenChallengeMenuOnce` are read by name in `Sequence/ChallengeLog`, `Main` and `PlusMenu`, for the tab the menu
  opens on and the log's first opening, and by hash in the program (read). The program loads the first value's hash at
  `main+0x2CF1994` and `main+0x3385F68`, and the second's at five places (measured). The first sits in a getter at
  `main+0x3385F50`, which the minus menu and the log's page call, and in a function at `main+0x2CF1960` that the quest
  step handler calls: while the value is true it queues a step's change for the notice on the screen, and while it is
  false it does nothing. The program writes the second value true as the log's first opening ends (`main+0x33D62D8`). In
  every reader the false branch does less than the true one (read). In Link's house the first press of minus opened on
  the log (seen), as it does after the owl in the game. A new game begun from the title screen with the forest Open
  started with the value true and set `UI_IsOpenChallengeMenuOnce` at the log's first opening (seen, and read from the
  saves the game wrote).
  So the forest's step writes, which the game makes while the log is shut, now reach the notice. Seen in the game by an
  agent, by play with the forest Open: Mido's first talk wrote `Meet_DekuTree` Step02 and showed no notice. The Great
  Deku Tree's first talk showed "New Event", "The Great Deku Tree" and "Open Threads of Time" at the top right for about
  four seconds, as the owl's talk shows for the castle quest, and Link ran while it showed. With the tree's scene
  unplayed, the walk into the tree wrote MeetBoss and showed none. No notice read "MsgNotFound".
  The log shows each quest it lists by the text of its current step in `ChallengeMsg/Info_<quest>`, and two quests
  have no text before they are done: "Link Wakes Up", `Meet_DekuTree`, and "The Great Deku Tree", `Get_StoneOfForest`,
  each hold only their name and `Complete` (read). In the game the log opens after both are complete. Opened from the
  first frame, the list holds "Link Wakes Up" alone, which reads "MsgNotFound" as its description and its open step
  until the Great Deku Tree's first talk, `Dm_Kokiri_0075` `Event39`, completes it. That talk sets "The Great Deku Tree"
  at `GoInside`, which reads "MsgNotFound" the same way until the warp after Gohma completes it. Seen in the game by an
  agent in three states: a new game's, at the Step01 the opening wrote, and two written into the save, `Meet_DekuTree`
  Complete with `Get_StoneOfForest` at `GoInside`, and both Complete, where both read the game's text. The log was not
  seen at Step02, Step03 or the steps inside the tree, and neither text file holds a line for any of them (read). A
  third quest, the castle's, has no text at Step01 either: with Step01 written into a save, the log listed "Princess of
  Hyrule Castle" with "MsgNotFound" as its description and its open step (seen in the game by an agent). Its only
  writer, the warp after Gohma, is rewritten in every plan (above), and the owl's talk that writes Step02 starts played,
  so the castle quest goes from Ready to Step03, Malon's, which has text. The log lists no other quest a new child holds
  (seen). In the game, a child who meets the owl before Gohma, as an Open or a Closed Deku forest allows, sees the same
  lines in a log the owl opened (inferred).
- In every seed the 16 values `Appear_SCARECROW_<place>` start true, one for each place the Scarecrow's Song calls
  Pierre: `LAKE_HYLIA_01` to `_03`, `ZORA_FOUNTAIN_01`, `SACRED_FOREST_MEADOW_01`, `DEATH_MOUNTAIN_CRATER_01` and `_02`,
  `GERUDO_FORTRESS_01`, `DODONGO_CAVERN_01`, `FOREST_TEMPLE_01`, `FIRE_TEMPLE_01`, `WATER_TEMPLE_01`, `SHADOW_TEMPLE_01`
  and `_02`, `GERUDO_TRAINING_GROUND_01` and `SPIRIT_TEMPLE_01`. Each place's Pierre, `Npc_Pierre_CallOcarina`, is
  present while its value holds, and the place's call areas, `AreaCanCallPierre`, and its sparkle,
  `Obj_ScarecrowMarker_B_00`, while it does not (read in the scene files). He stands for adult Link. The eight places
  outside the dungeons are in the adult's scene files only. The room modules of Dodongo's Cavern's and the Spirit
  Temple's places, `DodongoCavern_Level_Room_02_Prefab_8264` and `SpiritTemple_Level_Room_08_Prefab_4fc0`, create the
  place's `AppearPierre_Prefab_a308` only on `HoldIsChildhoodOrAdulthood`'s Adulthood (read). The other six dungeon
  places carry no age gate and lie where the rules let only an adult go: the Forest and Water Temples ask the
  Hookshot at their doors, the Fire Temple an adult, the Training Ground the adult's fortress, and the Shadow Temple's
  two lie past the Hover Boots (read). Each value is saved and false in a new game,
  and only `AppearPierre_ByScarecrowSong` writes them: the song played in a call area runs `AppearPierre_FlagReset`,
  which sets all 16 false, then sets the place's own true (read). The two call areas of `SHADOW_TEMPLE_02` carry no
  presence, the only ones a new game keeps. So the song played there clears the other fifteen, and from then on the
  game's own rule holds: one Pierre stands, the last one called, and the song calls each again (read). Every shape of
  his body sticks the Hookshot (`Wall_StickHookshot`, read), which reaches 10 units and the Longshot 20
  (`HookshotParam.Range`, read). `Logic::ScarecrowsSong` is true, so SoH's rules ask only the Hookshot or the Longshot
  to reach him, and `LH Freestanding PoH` asks the Longshot: he stands on the laboratory's lower roof, 9 above the
  ground, and no line from the ground reaches him within 10 (read; the shortest, 16.4 to 17.1, ends on his hat).
  `DMCPadToFarPlatform` asks the Hookshot where SoH asks the Longshot: the crater's second Pierre stands on a rock rib
  in the Hookshot's reach of the ledge by the warp pad, and the far platform lies past him (seen). The
  lake's quest is the game's own (read); with the quest already done, Bonooru's talk runs with the lake's Pierres
  standing (seen by an agent). Pierre's lines at his places greet a player who called him. What was seen with the 16
  values and no ocarina:
  - Lake Hylia. Seen in the game: the grass pillar's and the fishing pond's Pierres are reached with the Hookshot alone,
    and the laboratory's roof needs the Longshot. With the Longshot onto him, Link goes on up to the heart piece's place
    on the tower's top: a menu save holding the Longshot stands 0.43 units from `LH Freestanding PoH`'s
    `Obj_Heart_Piece`, at its height. On the pillar's top, ZL locked on to him, the Hookshot struck him and pulled Link
    to him (seen by an agent). From the laboratory's call area only the top of his hat shows above the lower roof, and
    the Hookshot and the Longshot each hit the roof's edge (seen by an agent). A start at the center of the fishing
    pond's call area was moved by the game down to the lake's bed, 42 units below him; the start lay below the edge of
    the drained floor that runs round the island at 120.7 to 128.1 (read from the navmesh), which is where a player
    stands to hookshot him.
  - Gerudo Fortress. Seen in the game: from the roof that holds his call area, the Hookshot reaches him and Link lands
    on the lower roof that holds the chest. He stands 10.0 flat from that roof's edge (read), at the Hookshot's whole
    reach.
  - Death Mountain Crater. Seen in the game: from the ledge by the warp pad that holds the second Pierre's call area,
    the Hookshot and the Longshot each take Link up to him on the tip of his rock rib and on to the far platform with
    the green rupees. The way down from the upper crater by him asks a trick Kaepora leaves off and keeps SoH's
    Longshot; it is not seen, nor whether Link walks past him on the rib both ways.
  - The Fire Temple. Seen in the game: from the floor under his platform, where his call areas lie, the Hookshot onto
    him carries Link up through the temple's top floors to the scarecrow chests. His arm reaches over the platform's
    edge within 7.2 of that floor (read).
  - Dodongo's Cavern. Pierre stands on his ledge for an adult (seen by an agent). In the same room a child finds no
    Pierre (seen in the game).
  - The Gerudo Training Ground: he stands beside the shuttered doorway of his room, off the walk to it, and Link walks
    up to the doorway past him (seen by an agent).
- In every seed the nine values `Npc_Goron_001_Delete` to `Npc_Goron_005_Delete` and `Npc_Goron_007_Delete` to
  `Npc_Goron_010_Delete` start true; the Fire Temple has no Goron 006. Each locks one of the temple's chests in a
  Goron's cell: the chest's module, such as `Logic/FireTemple_Level_Room_02_Prefab_3004` for the Near Boss Chest,
  wires its `ActorLogicTreasureBox`'s `Unlock` to the value, and the Boss Key Chest's to the value and Link outside a
  small area behind it (read). Only the Goron's rescue talk sets it, once his cage is open (`Npc_Goron_00N_Adult`
  `Talk`). His own module, such as `Logic/FireTemple_Level_Room_02_Prefab_f1d5`, takes him away once
  `SageOfFire_IsCompleted_Exp` holds, and the quest goes to Complete as Volvagia's warp lands Link in the crater
  (`Dm_SY_BancChange_EscapeDungeon` `Event40`). The schedules of Gorons 001 to 005 then start a talk that sets nothing
  a chest reads (read). So in the game a chest whose Goron was not talked to before the warp never opens; the game's
  own nine hold the temple's keys. Nothing else in the game's files or its program reads the nine values (measured, by
  name and by hash). The cage still opens only on its floor switch or the hammer, which is all `fire_temple.cpp` asks
  (read for all nine cells). Seen in the game by an agent, with the quest Complete written into the save and cell 005
  open: with the values false the Goron was gone and the Near Boss Chest stayed shut, as in the game with no mod; with
  them true the chest opened and gave its item, and so did the Boss Key Chest. With the quest before Complete, A beside
  the chest started the Goron's talk and his rescue, and he left; in cell 008, where the Goron sits beside the chest,
  A did the same from each of three sides. After Volvagia's warp taken in play, which went through Kakariko and the
  Chamber of Sages to the crater and wrote the quest Complete, cell 005 held no Goron, and with the values true its
  chest opened and gave its item. From the same save with the cage shut, a step on cell 005's floor switch raised the
  bars, they stayed up once Link stepped off, and the chest gave its item (seen by an agent).
