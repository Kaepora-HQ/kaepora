# What is randomized

With the default settings, a seed shuffles the chests, the gifts of every group but **100 Gold Skulltulas**, **Gerudo Pass**, **Malon's Egg**, **Zelda's Letter**, **Ocarinas** and **Cows**, the loose items, the songs among themselves, and the stones and medallions among the bosses and Rauru. **Shop goods**, **Gold Skulltulas** and **Kokiri Sword** start at **Vanilla**, and so does **Ganon's boss key**. Change any of it in **Settings…**.

## Chests

A seed moves the items that chests hold, in the overworld and in every dungeon, including the chests only the remake has and the first chest of Dampé's race, which holds the Hookshot in the game. Every seed can be finished.

In the Goron City grotto with six signs, cutting the signs in the right order shows one chest, and a wrong order shows another. Each chest holds an item of its own. Leave and come back to cut again for the other one.

Kaepora checks that each item you need can be reached with what you find before it. **All checks reachable** decides whether the same holds for the items you do not need. At **Off**, its default, such an item may lie where you cannot get it, as a dungeon's boss key behind its own boss door. At **On**, you can get every item the seed places.

In **Settings…**, **Shuffled dungeons** lists the twelve dungeons. A dungeon you untick keeps the items the game has in its chests. The overworld has no such choice.

**Kokiri Sword** decides the sword's chest in Kokiri Forest. At **Vanilla**, its default, the chest holds the Kokiri Sword, as in the game. At **Shuffled**, the sword joins the shuffle and its chest holds one of the seed's items.

Some chests stay as the game has them. [The chest table](https://github.com/Kaepora-HQ/kaepora/blob/main/remake/chests.tsv) lists every chest in the game, and gives the reason for each one that is not shuffled.

## Keys, maps and compasses

At **Own dungeon**, the default of **Small keys**, **Boss keys** and **Maps and compasses**, a dungeon's small keys, boss key, map and compass stay inside that dungeon, in any of its chests, or at one of its loose spots when **Loose items** is **Shuffled**.

**Small keys** and **Boss keys** each have six choices. **Vanilla** leaves each key where the game has it, and **Own dungeon** keeps each somewhere in its own dungeon. **Any dungeon** puts each in a dungeon, not always its own. **Overworld** puts each outside every dungeon. **Anywhere** puts each in a dungeon or outside one. **Not needed** starts the game with every small-key door unlocked, or with every boss key but Ganon's in hand. With **Not needed** on either row no shuffled place holds one of those keys, and the chests that held them hold other items.

**Ganon's boss key** decides that one key apart from the others, whatever **Boss keys** says. At **Vanilla**, its default, it is where the game has it. **Anywhere in the castle** puts it in any chest of Ganondorf's Castle. **Any dungeon**, **Overworld** and **Anywhere** put it where those choices of **Boss keys** put the other boss keys. **Not needed** starts the game with it in hand, and its chest holds another item. With **Inside Ganondorf's Castle** unticked under **Shuffled dungeons**, the castle keeps its own chests, so the key stays in its chest at every choice, and **Not needed** still starts the game with it too.

**Maps and compasses** has six choices. **Vanilla** leaves each map and compass in the chest the game keeps it in, and **Own dungeon** keeps each somewhere in its own dungeon. **Any dungeon** puts each in a dungeon, not always its own. **Overworld** puts each outside every dungeon. **Anywhere** puts each in a dungeon or outside one. **Given at the start** hands you every map and compass at once. No shuffled place then holds a map or a compass, and the chests that held them hold other items.

At **Any dungeon**, **Overworld** and **Anywhere**, each small key, boss key, map and compass of a shuffled dungeon is named for its dungeon, as the Forest Temple Small Key or the Forest Temple Map, and counts for that dungeon wherever you find it. Ganon's is Ganondorf's Castle Boss Key. Its dungeon's page of the map shows a map or compass once you have walked into the dungeon. A small key opens a locked door of its own dungeon and of no other, and a boss key opens its dungeon's boss door, even one found before you first walk in. A dungeon left unticked under **Shuffled dungeons** keeps the game's own keys, map and compass, under their own names, in its chests. A chest, a loose spot, a cow or a gift may hold one, but not these gifts: a dungeon reward's place, Saria's gift on the bridge, the Ocarina of Time at the castle's moat, the shooting galleries, Bombchu Bowling, the fishing pond, the lab's diving game, the cucco games and Anju's cucco trade, the lost dog, the rolling Goron as a child, and the Deku Scrubs in the crater and in the field's grotto. A Gold Skulltula, a song's place and a shop never hold one either.

A dungeon left unticked under **Shuffled dungeons** keeps its own chests, and **Loose items** at **Vanilla** keeps the two loose small keys where they lie, so those places still hand you a key, map or compass.

**Small keys** has one more choice, **Any key fits any lock (experimental)**. The keys lie where **Anywhere** puts them, but there is only one kind of small key. Any key you find opens a locked door in any dungeon, or a carpenter's cell in Gerudo Fortress, and a thieves' key from the fortress opens a dungeon's door too. You start with two spare keys, and the map page of every dungeon with locked doors shows how many keys you hold. Hints and the spoiler log call each one a Small Key.

This choice is at your own risk. The seed promises keys enough for the doors it needs, not for every door you open, and the game never gives a key back. A key spent on a door you do not need yet can leave you, late in the seed, a key short at a door you need, with none left to find. In about one seed in six some order of opening doors does that, most often leaving you one key short. It comes late: no order does it before 26 of the 41 locked doors and cells are open.

## Shops

**Shop goods** puts the shelves of the eight shops into the shuffle. **One per shop shuffled** to **Seven per shop shuffled** shuffles that many shelves in every shop with the other items, and **A random number per shop** picks from one to seven for each shop. A shop can then sell the Longshot, and a red rupee joins the shuffled items for each shuffled shelf. **Goods shuffled among the shops** shuffles no shelf with the other items and only deals shop goods out over the shelves again, so a shop can sell what another one sold. With **Vanilla**, shops sell what they always sold.

With any choice but **Vanilla**, the shelves that hold no shuffled item are filled from one list of shop goods, on shelves in any shop. The more shelves you shuffle, the shorter the list. A seed always sells the Deku Shield, the Hylian Shield, the Goron Tunic, the Zora Tunic, 5 Deku Nuts, 20 Bombs, 10 Bombchus and a Deku Stick somewhere. A few goods are not on the list and are sold nowhere: 10 Deku Seeds, Five Deku Sticks, the Magic Jar, Half-Full Lon Lon Milk, and the Bombchu, Three, Five, Eight, 15 and 30 Bombchus. Goods stay for sale after you buy them. Each costs its usual price on any shelf, so the lower price one shop asked for bombs, a fish or the Hylian Shield is gone. A shelf shows how many a pack holds only where that shelf had a sign before.

**Shop prices** sets what the shuffled shelves cost. **Cheap** gives each its own price, from nothing up to 95 rupees, and **Balanced** goes up to 295. **Vanilla** keeps the price the shelf had. **One price** gives every shuffled shelf the price you type, and **Between two prices** picks each one between the two you type, up to 995 rupees. A seed never asks you to pay more than your wallet can hold when you get there. With **Goods shuffled among the shops** no shelf is shuffled with the other items, so **Shop prices** is switched off.

Any shop with a tunic on a shelf sells it to a child too, who cannot wear one until he grows up. In the game the Goron Shop and the Zora Shop sell theirs only to adult Link. A potion shop with Blue Fire on a shelf sells it before you have had any, to anyone who brings an empty bottle. In the game it stays sold out until then.

Adult Link cannot get into the Zora Shop until the Water Temple is done: in this game the ice at its door does not melt, and nobody is behind the counter. Young Link can shop there at any time.

## Gold Skulltulas

Set **Gold Skulltulas** to **In dungeons**, **In the overworld** or **All**, and what those skulltulas leave behind joins the shuffle. When a skulltula dies, it leaves the seed's item, and you take it as you would take a token.

The tokens they would have given join the shuffled items, so a token can turn up in a chest. A dungeon you untick under **Shuffled dungeons** keeps its skulltulas as the game has them. With **Vanilla**, every skulltula gives its token.

Moving from **Vanilla** to **In dungeons**, **In the overworld** or **All** also ticks the Echo Gem under **Start**, **Items**, so a new game starts with it. Untick it there to leave it in the seed. Going back to **Vanilla** unticks it again, unless you had ticked it yourself.

## Gifts

Under **Shuffle**, **Gifts** opens a list. Tick a group, or set **Deku Scrubs**, and what those characters and minigames hand over joins the shuffle. A group left unticked, or at **Vanilla**, gives what the game gives. By default every group but **100 Gold Skulltulas**, **Gerudo Pass**, **Malon's Egg**, **Zelda's Letter**, **Ocarinas** and **Cows** is ticked, and **Deku Scrubs** is at **One Time Rewards**.

- **Minigames:** both fishing prizes, the Zora diving game, horseback archery's two prizes, Bombchu Bowling's two prizes, the frogs' two prizes, the ocarina memory game in the Lost Woods, both shooting galleries, the target in the Lost Woods, the rolling Goron in Goron City, Talon's cuccos, Anju's cuccos and Dampé's digging tour.
- **Characters:** the Skull Kid, the man on the roof, the lost dog's owner, the Big Poe buyer and the lakeside laboratory's dive.
- **House of Skulltula:** the five rewards for Gold Skulltula tokens.
- **100 Gold Skulltulas:** the cursed man's last reward in the House of Skulltula, for all 100 tokens.
- **Great Fairies:** the gifts of the six Great Fairies.
- **Story gifts:** Darunia's dance, his son's thanks once you stop him rolling, King Zora's thanks and Zelda's scene in the Temple of Time.
- **Gerudo Pass:** the scene after the carpenters' rescue.
- **Malon's Egg:** what Malon hands you at the castle.
- **Zelda's Letter:** what Zelda hands you in the castle courtyard.
- **Ocarinas:** Saria's gift on the bridge and the Ocarina of Time in the castle's moat.
- **Cows:** what each cow gives the first time you play Epona's Song to it.
- **Biggoron Quest:** what Anju hands you as an adult, and what Biggoron hands you for his receipt.
- **Deku Scrubs**, set to **One Time Rewards:** the Deku theater's two prizes, the two Deku Scrubs that sell a bigger bag, and the two that sell a Piece of Heart.

Each bigger quiver, Deku-seed bag, bomb bag, Deku-stick bag and Deku-nut bag is then an item of its own and can turn up elsewhere. A bigger quiver or Deku-seed bag is not a weapon: you still need the Fairy Bow or the Fairy Slingshot to shoot.

You still do what the game asks for each one. What you are handed is the seed's item, and a scene that shows what it hands over shows that item, but for Saria's hand-over and the ocarina in the castle's moat. The things they would have given join the shuffled items, so the Golden Scale can turn up in a chest. A gift may be the Fairy Bow or the Fairy Slingshot, and so may what a Gold Skulltula or a loose spot gives. Each comes with its quiver or bullet bag and 30 arrows or seeds, as it does from a chest, unless you already hold a bigger quiver or bullet bag: then the weapon comes alone.

With **Gerudo Pass** ticked, the pass is one of the shuffled items, and the scene after the rescue hands you the seed's item. The Gerudo let you through as soon as you hold the pass: through Gerudo Fortress, onto the horseback archery range and into the Gerudo Proving Grounds, and the gatekeeper opens the way out to the Mirage Desert. Find the pass first and all of that is open before you free a single carpenter. Free the carpenters first and the Gerudo still catch you until you hold the pass. The rescue itself mends the bridge in Gerudo Valley, and the Spirit Temple stays shut until the carpenters are free. A seed that starts with the Gerudo Pass plays the same way: the Gerudo let you through from the start, and any carpenter they hold still waits in his cell. The Rainbow Bridge appears once Zelda has met you in the Temple of Time, whatever she gave you, and you still need the Light Arrows to beat Ganondorf.

With **100 Gold Skulltulas** ticked, the man in the House of Skulltula hands you the seed's item once you bring him all 100 tokens, and the Gold Rupee he would give is one of the shuffled items. A seed may need that item, and then it needs every token. Talk to him again and he gives a Gold Rupee each time, as in the game.

With **Malon's Egg** ticked, her egg is one of the shuffled items, and Malon at the castle hands you the seed's item. You need both the egg and her talk, in either order. Once you have both, the egg hatches into the Chicken by itself after about a minute and a half, or at once at the top of the vines on the way up to the castle.

With **Zelda's Letter** ticked, her letter is one of the shuffled items, and Zelda hands you the seed's item. Impa still teaches you a song after it. The guard at Kakariko's gate takes the letter wherever you found it and opens the trail up Death Mountain. The seed counts on you showing it to him only once you have met Zelda.

With **Ocarinas** ticked, the Fairy Ocarina and the Ocarina of Time are among the shuffled items. Saria hands you the seed's item on the bridge as you leave the forest as a child, and what Zelda leaves you in the castle's moat is the seed's item too. Saria still hands over an ocarina in her scene, and the window that names her gift shows it in Link's hands. The moat still shows the Ocarina of Time, and Zelda still teaches her song. Either ocarina plays every song, so you may find the Ocarina of Time first and the Fairy Ocarina later. You need an ocarina to play a song, and to start Malon's lesson and the windmill man's. Every other lesson teaches its song with no ocarina in hand, and Link mimes the notes. Unless the **Door of Time** is at **Song only** or **Open**, it opens to the Song of Time once Zelda's scene at the moat has played, whatever she left you. If you start with the Fairy Ocarina, the seed shuffles the Ocarina of Time alone, and Saria still hands you the seed's item. With **Player skippable scenes** ticked, Saria's farewell on the bridge is skipped and her gift arrives on a dark screen, so check your items to see what she gave.

With **Cows** ticked, each of the game's eight cows hands you one of the seed's items the first time you play Epona's Song beside it. You need no bottle for that. Afterwards it fills a bottle with milk, as in the game. They stand in Link's house in Kokiri Forest, in a grotto in Hyrule Field, two in the stable at Lon Lon Ranch, in Impa's house in Kakariko Village, in a grotto on the Death Mountain Trail, in Gerudo Valley and in Gerudo Fortress. The cow in Impa's house stands behind bars at the back: you reach it from the ledge behind the house, not from the front room. The cow in Link's house comes only once adult Link has won the obstacle course at Lon Lon Ranch. The cow in Gerudo Valley is there only for young Link, and the one in Gerudo Fortress only for adult Link.

With **Biggoron Quest** ticked, Anju as an adult and Biggoron on Death Mountain hand you the seed's items, and the Biggoron Receipt and the Biggoron Sword are among the shuffled items. The Pocket Egg is not, so the trade that starts with it never begins. Show Biggoron the receipt for his item. He is ready three game days after your game begins, and until then he tells you it is still in the works. He hands his item over once, and his lines name it while he makes it and as he hands it over. Anju makes her offer whether you see her before him or after.

A Deku Scrub still asks its price: 40 rupees by the bridge in the Lost Woods and in the Lost Woods grotto, 100 in the Hyrule Field grotto and in Death Mountain Crater. The one in the Hyrule Field grotto sells only to young Link, and only once adult Link has read the password on the tree outside.

A Great Fairy still asks for her offering. What she hands you is the seed's item, and she hands it over once.

## Songs

With **Songs** at **Shuffled among themselves**, its default, the twelve songs change places among the twelve places that teach one, so Impa may teach the Minuet of the Forest and Malon may teach Saria's Song. For each song a seed starts with, one of those places skips its lesson and hands you an item instead.

With **Dungeon rewards**, the twelve songs are found where dungeons end: where the eight bosses leave their Heart Containers, in the Lens of Truth's chest at the bottom of the well, in the last chest of the Gerudo Proving Grounds' maze, from Sheik in the Ice Cavern and from Impa. No lesson plays. Impa and Sheik in the Ice Cavern hand you their song like any item, and the other ten places that teach a song in the game hand you one of the seed's items. For each song a seed starts with, one of the twelve places holds an item instead. The choice needs **Kokiri Forest** at **Open** or **Closed Deku**, **Loose items** at **Shuffled**, and every dungeon that holds one of its places ticked under **Shuffled dungeons**. In a **Closed** forest, a warp song taken where Queen Gohma leaves her Heart Container could carry young Link out, and he cannot walk back in.

With **Anywhere**, the twelve songs are shuffled with the other items, so a song may be in a chest, lie in the open, stand on a shop's shelf, be what a Gold Skulltula leaves or be what anyone hands you. No lesson plays. A song is handed over like any item, and each place that teaches a song in the game hands you whatever the seed put there, a song or anything else. The choice needs **Kokiri Forest** at **Open** or **Closed Deku**. In a **Closed** forest, a warp song found there could carry young Link out, and he cannot walk back in.

Two things change with any of these choices, and with a seed that starts with the Requiem of Spirit. If you learn the Requiem of Spirit early and warp to the Evil Desert Colossus, the Spirit Temple stays shut there until you have freed the carpenters, and the way into the Mirage Desert until the gatekeeper has opened the fortress's gate. Without that, the early visit could cost you what the freed carpenters hand over. The temple stays shut the same way when the Gerudo Pass takes you through the desert to the Colossus before you have freed the carpenters. Until the gate is open nobody walks out of the Colossus, so warp there only once you know another warp song. The same goes for the Bolero of Fire and the middle of Death Mountain Crater, which an adult leaves only with the Hookshot, the Hover Boots or a grown bean plant.

With **Vanilla**, every song is where the game has it.

## Loose items

With **Loose items** at **Shuffled**, its default, the items that lie in the open join the shuffle: 14 heart pieces, the eight heart containers the bosses leave, the Fire Arrow at Lake Hylia, the bottle at the bottom of Lake Hylia, and the loose small keys in the bottom of the well and the Shadow Temple. The two keys stay where they are while **Small keys** is **Vanilla**. Ruto's Letter itself is always in a chest, and a hint calls it a Bottle, as the game does.

The seed's item lies where the game's did, and you take it by walking into it. A heart piece, a heart container and an item the seed left in its own spot are the game's own, and you take them as the game has you. A boss still shows a heart container as it falls, and what lies there afterwards is the seed's item. A dungeon you untick under **Shuffled dungeons** keeps its own. With **Vanilla**, each spot holds what the game has.

## Dungeon rewards

Nine places hand over a Spiritual Stone or a medallion: the eight dungeon bosses and Rauru. With **Dungeon rewards** at **Shuffled among themselves**, its default, those nine hand over the nine rewards in a new order, so Queen Gohma may leave you the Fire Medallion. Set it to **Shuffled**, and the nine places join the shuffle with everything else: a boss can then leave you the Hookshot, and a stone or a medallion can turn up somewhere else. A dungeon you untick under **Shuffled dungeons** keeps its boss's own. The scene shows what it hands you, a song as a note in the song's color, without the glitter it gives a stone or a medallion. Its close-up is framed for a stone or a medallion, so a larger item can run past its edges.

The stones and medallions open nothing by themselves unless the **Door of Time** or the **Rainbow Bridge** is set to ask for them. The Prelude of Light and the Nocturne of Shadow wait for their bosses too, unless the **Rainbow Bridge** asks for the medallions. The Bombchu Shop and Bombchu Bowling, Darunia's son, King Zora's thaw, the Great Fairy on Death Mountain's summit and the other doors and scenes the story ties to them still wait for their bosses, as the game has it. With **Vanilla**, each boss gives what the game has.

## Hints

With **Gossip stones** at **Give hints**, a stone speaks without the Mask of Truth, and most stones say something true about your seed.

A stone may name the place an item went, say that a place is on the way to finishing the game, or tell you an area holds nothing you need. A few only joke. The hints are in English. With the game in another language, the stones keep the game's own rumors.

With **Vanilla**, the stones are as the game has them, and ask for the mask.

With **Hints from characters** at **Give hints**, Mido tells you where he hid the Kokiri Sword and where you can buy a Deku Shield every time you talk to him, at his post on the way to the Great Deku Tree and after he has moved, whatever you carry and whatever **Kokiri Forest** says. With **Kokiri Sword** at **Vanilla** he names Kokiri Forest, where its chest stands. If you start with the Kokiri Sword, he has nothing to tell and keeps his own lines.

Kakariko's gate guard tells you where Zelda's Letter is each time he keeps you from Death Mountain, with **Zelda's Letter** ticked among the **Gifts**. King Zora tells you where Ruto's Letter is each time he keeps you from Zora's Fountain, with **Loose items** at **Shuffled**. With **Gerudo Pass** ticked among the **Gifts**, a Gerudo who catches you in Gerudo Fortress without the pass, the keeper of the desert's gate among them, tells you where it is. None of them says it once the way is open, or if you start with what they ask for.

The altar in the Temple of Time tells a child where the three Spiritual Stones are and what opens the Door of Time, and an adult where the six medallions are, what the Rainbow Bridge asks for and where Ganon's boss key is. A reward you start with as an adult is already yours.

With **Ocarinas** ticked, Saria tells you where both ocarinas are every time you talk to her, in Kokiri Forest and in the Sacred Grove, unless you start with the Fairy Ocarina.

Dampé's diary, in his hut in the graveyard, tells you on its last page where both hookshots are, unless you start with one.

Ganondorf tells you where the Light Arrows are, in his speech before your fight, when **Skip** leaves **Player skippable scenes** out. Skipped, his scene is not shown.

With **Door of Time** at **Song only** or **Open**, Sheik in the Temple of Time names what Zelda leaves you at the castle's moat in the past, after whatever else he says, as long as he stands there.

Others tell you what their own prize is, when your seed shuffles it:

- The cursed children in the House of Skulltula each name the reward for their number of tokens. A child you already have the tokens for is gone, so if you start with tokens, the children for them say nothing.
- Their father names the reward for all 100 tokens every time you talk to him from the moment he gives you the one for 50 until you hold 100 tokens, with **100 Gold Skulltulas** ticked.
- The sign at the horseback archery range names both prizes.
- The sign in the Happy Mask Shop names what the Deku Scrubs of the Forest Stage give for the Skull Mask and the Mask of Truth.
- Biggoron names what he gives for his receipt until he has given it, with **Biggoron Quest** ticked.
- The frogs in Zora's River name the prize of their game until you win it.
- Malon names what the cow you win with a new record gives you, with **Cows** ticked, every time you talk to her as an adult, but for your first talk at the ranch after Epona is free if Talon is not back yet and a talk while your race runs. Showing her the Pocket Cucco is no talk.

A gossip stone never names a place a character names. With **Vanilla**, they all keep their own lines.

Whatever you choose, these characters name the prize your seed put at their place, since their own lines would be wrong: the owner of the Treasure Chest Game, Dampé at his race and in his diary, the Deku Scrubs that sell once, Anju with her cuccos, the Poe Collector, the frogs as they explain their game, the woman at the horseback archery range, Biggoron while he makes it, as he hands it over and after, the Forest Stage's elder, Saria after she says goodbye, the Bombchu Bowling clerk, the shooting galleries' owner, the teacher of the Zora diving game, the fishing pond's owner, the rolling Goron, Darunia's son as an adult, the sons freed from the House of Skulltula's curse, Anju as an adult, Talon with his cuccos, Dampé on his digging tour, the Great Fairies and the Gerudo who tells their tales, the teachers of songs, Nabooru, the Gerudo and Gorons who speak of a temple's treasure, Kakariko's talk of the well, Zelda, King Zora, Malon, the Zora who speak of the fishing pond, and Navi when you open a big chest.

## How the game starts

Five settings decide how soon the world opens. They cover the way out of Kokiri Forest, the Door of Time, the Gerudo Fortress, the Rainbow Bridge and Ganon's trials.

- **Kokiri Forest.** **Closed** is the game as you know it. **Closed Deku** opens the way out of the forest from the start, and Mido still wants a sword and a shield before he lets you through to the Great Deku Tree. **Open** opens both. With any of the three, a seed may never send you into the Great Deku Tree when nothing it needs waits there. Of the door and bridge choices, only a **Rainbow Bridge** at **All dungeons** asks for Queen Gohma herself, and the others ask for her only when she holds a reward they read. In a **Closed** forest a seed that does not need her takes you out through the Lost Woods.
- **Door of Time.** **Vanilla** is the game's own rule: the door opens when you play the Song of Time at the altar, once Zelda has met you at the castle's moat, which she does after you beat King Dodongo and Barinade. **Stones** has Zelda meet you at the moat once you hold all three Spiritual Stones instead, wherever you found them. The door then opens to the Song of Time as with **Vanilla**. With **Dungeon rewards** at **Shuffled among themselves**, the three stones always sit on Queen Gohma, King Dodongo and Barinade, because a child has to be able to reach them, so **Stones** then asks for one boss more than **Vanilla**. **Song only** opens the door to the Song of Time played at the altar, on any ocarina, and asks for nothing else. Zelda, Impa, her scene at the moat and what the moat holds still wait for you as a child. **Open** has the door standing open from the start, so you can pull the Master Sword and grow up at any time. Zelda, Impa, her scene at the moat and the Song of Time still wait for you as a child, and you can put the sword back to be a child again. If you beat King Dodongo as an adult first, Darunia thanks you with adult Link drawn at a child's size.
- **Gerudo Fortress.** **Vanilla** is the game as you know it: the Gerudo hold four carpenters, and freeing them all hands you the Gerudo Pass. **Fast** starts with three of them free, so the first one you free is the last. **Free** starts with all four free: the bridge in Gerudo Valley is mended, the cells stand empty, and you start with the Gerudo Pass. With any of the three, the Gerudo catch you until you hold the pass, and the gatekeeper opens the gate to the Mirage Desert only once you do. If **Gerudo Pass** is ticked among the gifts, the pass is among the shuffled items instead, under **Free** too.
- **Rainbow Bridge.** With **All dungeons**, **Vanilla**, **Medallions** or **Stones and medallions**, the bridge appears once Zelda has met you in the Temple of Time as an adult. **All dungeons**, its default, has her wait until you have beaten all eight dungeon bosses: Queen Gohma, King Dodongo, Barinade, Phantom Ganon, Volvagia, Morpha, Bongo Bongo and Twinrova, in any order. **Vanilla** is the game's own rule: she comes after Bongo Bongo and Twinrova alone. The medallions and the Light Arrows do not count in either. **Medallions** has her wait until you hold all six medallions, and **Stones and medallions** until you hold the three Spiritual Stones as well. With either, where the rewards are decides which bosses a seed needs. Sheik's two lessons that the story ties to medallions then wait for them too: at the Temple of Time once you hold the Forest Medallion, and in Kakariko once you hold the Forest, Fire and Water Medallions. **Always open** has the bridge standing from the start.
- **Ganon's trials.** **All six** leaves the barrier around Ganondorf's tower to you. **None** takes it away.

## Age

Under **Start**, **Age** decides whether Link begins as a child or as an adult. **Child** starts in Link's house, as in the game. **Adult** starts as an adult at the Master Sword's pedestal in the Temple of Time, at night, with the Master Sword and what the Sage of Light gives after the first pull. The sword starts in your menu, so equip it before you fight. There is no opening, and the game passes quickly through the scenes of the first pull. Put the sword back to become a child. **Random** picks a child or an adult with the seed, and the spoiler log says which.

An adult start needs the Door of Time **Open** and Kokiri Forest not **Closed**. Otherwise **Age** stays at **Child**.

## What a seed skips

Under **Start**, **Skip** lists what a seed leaves out of the game. Every box starts checked. Uncheck one to keep that part as the game has it.

- **Opening movie.** The narrated movie and the scene of Navi waking Link. A new game starts with Link in his house and Navi beside him, about 15 seconds after you begin. The whole opening takes about six minutes. An adult start has no opening, so with **Age** at **Adult** this box stays checked. With **Random** it counts when the seed starts as a child.
- **Player skippable scenes.** Every scene the game would let you skip. The seed skips each one the moment it starts, as if you had pressed Skip: the screen goes black for a moment and the game goes on. Boss introductions and part of the credits are among them. The scene of Navi waking Link is one too, so it is skipped even with **Opening movie** unchecked. After Volvagia, the movie of Death Mountain seen from Kakariko still plays.
- **Tutorial messages.** The lessons the game stops you for, such as the two at the Kokiri Shop that teach targeting and the shield, and the guide screens that follow your first find of an item. Two lessons still play: the Potion Shop's in the Market, which hands you a bottle, and the fishing pond's.
- **Saria's greeting.** Saria's welcome outside Link's house, with the forest's first scene before it. If you start with the Kokiri Sword, unchecking this box brings back only her talk: the game leaves out the forest's scene and her run-up for a Link who holds the sword. An adult start has no greeting, so with **Age** at **Adult** this box stays checked. With **Random** it counts when the seed starts as a child.

Other scenes in which someone talks to you in a text box, and item, song and ocarina scenes, still play.

## What you start with

Under **Start**, **Items** opens a list. Tick an item and every new game of that seed begins with it. Where the seed shuffles the place that gives that item, it keeps the item out of the shuffled places and puts a small prize in the pool in its stead.

Twenty-six items are boxes: the Kokiri Sword and the Biggoron Sword, the three shields, the Iron and Hover Boots, the Goron and Zora Tunics, the Megaton Hammer, the Boomerang, Din's Fire, Farore's Wind and Nayru's Love, the Fire, Ice and Light Arrows, the Lenses of Truth, Magic Beans, the Echo Gem, the Gerudo Pass, Ruto's Letter, a Big Poe, the Weird Egg, Zelda's Letter and the Biggoron Receipt. A seed still places its Deku Shields, as a Deku Shield can burn. A spell, a magic arrow or the Lenses of Truth brings a magic meter, as finding one does.

- Magic Beans are a pack of ten, and the bean seller has sold them all.
- Ruto's Letter and the Big Poe each come in a bottle of their own. The poe collector in the Market buys the Big Poe from adult Link, and the bottle is then yours.
- Zelda's Letter opens Kakariko's gate from the start, as if you had shown it to the guard.
- The Weird Egg, Zelda's Letter and the Biggoron Receipt need their place shuffled: **Malon's Egg**, **Zelda's Letter** and **Biggoron Quest** among the **Gifts**. Otherwise Malon and Zelda hand you their own, and Biggoron gives for a receipt only after the trade that ends with it. With **Biggoron Quest**, he is ready for a started receipt three days into the game.

Twelve more come in steps, and each has a row where you choose how far up it starts: the Fairy Slingshot, the Fairy Bow and the Bomb Bag by how much they hold; the Hookshot or the Longshot; the Goron Bracelet or the Silver or Golden Gauntlets; the Silver or Golden Scale; the Adult's or Giant's Wallet; magic, as the Gift of Improved Spin, which brings a magic meter and the improved spin attack, or the Gift of Doubled Magic with it; Deku Sticks and Deku Nuts by how many you can carry; the Fairy Ocarina; and one to three Empty Bottles. A step includes the ones before it, and a bag starts full.

A place that is not shuffled and always gives one of these, such as Saria on the bridge, still gives it, though you hold it already. An item for adult Link shows gray in the menu until you are an adult.

**Hearts** sets the hearts a new game starts with, from 1 to 20. The game starts with three. Heart Containers and Pieces of Heart add to them as usual. With more than three, the seed takes the extra hearts' worth of Heart Containers and Pieces of Heart out of the shuffled places, so the seed still holds 20 hearts in all, and puts small prizes in their stead. **Tokens** sets the Gold Skulltula tokens it starts with, from 0 to 100. They count at the House of Skulltula as the ones you collect do. Where the seed shuffles the Gold Skulltulas, each started token takes one token out of them in the same way.

**Songs** opens a list of the twelve songs. Tick one and every new game of that seed begins knowing it. You still need an ocarina to play it. With **Songs** at **Shuffled among themselves**, one lesson is left without a song for each song you start with: the scene skips the lesson and hands you one of the seed's items instead. A started **Requiem of Spirit** or **Bolero of Fire** can strand Link. Young Link cannot walk out of the Colossus or the middle of the crater. Adult Link leaves the Colossus only once the desert's gate is open, and the middle of the crater only with the Hookshot, the Hover Boots or a grown bean. Play either only once you know another warp song. The five warp songs that land outside Kokiri Forest (the Bolero of Fire, the Serenade of Water, the Requiem of Spirit, the Nocturne of Shadow and the Prelude of Light) can start only with **Kokiri Forest** at **Open** or **Closed Deku**. In a **Closed** forest young Link could warp out before the Great Deku Tree lets him leave, and he cannot walk back in over the bridge.

## The Lens of Truth

**Lens of Truth** decides whether a seed may make you find the Lens before it asks you to cross what you cannot see.

With **Needed**, it may. With **Never needed**, no seed waits for the Lens, so you may have to find your way past what is hidden without it. The Treasure Chest Game's prize always takes the Lens, so with **Never needed** it stays as the game has it.

## Colors

**Colors…** chooses a color for these parts, as Ship of Harkinian's cosmetics editor colors them, in its groups:

- **Link:** his three tunics, his linen, his boots and his hair, the Iron Boots and the Hover Boots. The Kokiri Tunic's color reaches the cloth case at Link's hip that holds the Fairy Ocarina too. Mido never wears Link's tunic color.
- **Mirror Shield:** its red body and its mirror.
- **Swords:** the blades of the Kokiri Sword, the Master Sword and the Biggoron Sword, the Giant's Knife's with them, and the hilts of the Kokiri Sword, the Master Sword and the Biggoron Sword. The Master Sword in its pedestal takes its hilt's color too, and so does the blue of the sheath on Link's back, in a darker shade that stands to the hilt as the game's blue does, so the two read as one color. Dark Link's sheath draws the same texture.
- **Gloves:** the Goron's Bracelet and its gem, and the Silver and Golden Gauntlets. The Golden Gauntlets keep their silver band.
- **Equipment:** the Boomerang and its gem, the Slingshot's string, the Megaton Hammer's head and handle, the Hookshot's chain, the bow's tips, string, body and handle, the Bombchus' face and body, the Bunny Hood, the Deku Shield, the Hylian Shield, the Fairy Ocarina and the Ocarina of Time.
- **Spin Attack:** the spin attack, and the spin with the magic of the Gift of Improved Spin: the glow on the sword, the sparkles, the light on Link and the large swirl around him.
- **Trails:** the trails of the Kokiri Sword, the Master Sword and the Biggoron Sword, the Giant's Knife's with it.
- **World:** the Blocks of Time, the Gossip Stones and the red ice.
- **Navi:** the middle of Navi's body; the glow around her as she flies beside you, with the light it casts; and the glow she shows at a person or a thing and at an enemy, both while she points one out and while you hold the target on it, with the light it throws. Her wings and the Kokiri's fairies keep the game's colors. While she points something out, her body keeps its color inside the glow at the target, and at a full lock the glow covers her. Held on a target, the haze around her glow leans a little toward blue. She has her color in many scenes, such as when you open a large chest; in some scenes of the story her body keeps the game's white while her glow takes its color.
- **NPCs:** the Fire Keese and the Ice Keese, the white dogs and the brown dogs, the Gold Skulltulas and their tokens, the Kokiri children, Mido among them, the Gerudo guards and the Iron Knuckles. Saria keeps her own clothes.

An effect, such as a trail or a glow, takes one color. The game mixes it into the effect's own shades, so parts of a trail or a glow can show lighter, darker or a little off the color you pick. **Random** gives an effect a color at full brightness, as an effect's color is its light; a dark color you pick makes a faint effect, but the spin's large swirl shows its hue at full brightness. **Random** gives Navi a color at full brightness too, as it gives an effect. At **Random**, **Improved Spin** takes the color of **Spin Attack**, as the two spins' colors bleed into each other; pick a color for it to give it its own. In the same way, at **Random** Navi's glow, **Beside Link**, takes the color of her body, **Navi**, so she is one color.

Each part is **Vanilla**, **Random** or **Custom**, and starts at **Random**. A random color comes from the seed's text, so a seed looks the same every time you use it until you draw new colors. **Reroll** draws a part another random color for the same seed. **Random** above a group and **Randomize all** draw a new color for every part they set, and the window keeps what you drew with your choices. A draw belongs to the part and not to the seed, so a seed you made earlier also takes a new color for that part the next time you use it. **Custom** takes a color you pick with **Choose…**.

**Random** and **Reset** set every part of a group to **Random** or **Vanilla**, and **Randomize all** and **Reset all** every part there is. Each passes over a part whose **Lock** is ticked. **Advanced** shows the parts that Ship of Harkinian's editor shows only in its advanced mode, such as the hair. While it is unticked, **Random** and **Randomize all** leave the choice of those parts as it is, and still draw a new color for each one at **Random**.

The colors are written when you use a seed, not when you make it. While a seed is in use and does not have the colors your choices give it, the Colors window and the **Colors** line under **Settings** say so, and the seed takes them when the window closes. A game that is running shows them once you restart it.

## What else a seed changes

A seed changes a few rules of the game, so that no order of play leaves it unfinishable.

- **Strength only goes up.** In the game, a weaker strength item picked up after a stronger one lowers what Link can lift. With a seed it never goes down.
- **Diving only gets deeper.** In the game, a Silver Scale picked up after the Golden Scale lowers how deep Link dives. With a seed it never goes down.
- **The Master Sword goes back at any time.** In the game, adult Link can return the sword and be a child again only once the Forest Temple is done. With a seed he can from the start, and Sheik waits behind the pedestal, out of the way. One thing to watch: a child who warps to the Evil Desert Colossus or into Death Mountain Crater cannot walk out. Learn a warp song that lands somewhere else first: the Minuet, the Serenade, the Nocturne or the Prelude.
- **Bombs need no strength.** Link can take a bomb out of the bag before he has a strength item.
- **Bombs bring no bag.** In the game, the first bombs you find bring a bomb bag and 20 bombs with them. With a seed only the Bomb Bag does, and bombs you find before it are lost, as Bombchus are.
- **Deku Nuts drop from the start.** In the game, pots, grass and crates give Deku Nuts only once you have been inside the Great Deku Tree. With a seed they can from the start, once you have found your first Deku Nuts.
- **The Kokiri Sword chest gives only what it holds.** In the game, the scene after that chest puts a Kokiri Sword in Link's hand, whatever the chest held. With another item in the chest, a seed leaves the scene out.
- **The Kokiri Shop gives no free Deku Shield.** In the game, once Mido has let young Link by or the Great Deku Tree has spoken to him, the shopkeeper hands him a Deku Shield whenever he comes in with none on his arm, until he has beaten Queen Gohma or met Zelda. With a seed the shopkeeper gives nothing and opens his shop, so a Deku Shield is one you find, buy or start with.
- **A Deku Scrub always has something to sell.** In the game, a Deku Scrub hides what Link cannot use yet: Deku Seeds until he has had the Fairy Slingshot, and the Business Scrub Seed until he has had one or bombs. A seed can bring him to a scrub with nothing left to sell, and turning it down a second time freezes the game. With a seed a scrub never hides either. Deku Seeds bought without the slingshot come with a Deku-seed bag, and you still need the Fairy Slingshot to shoot them.
- **Darunia's son gives whenever you stop him.** In the game he hands over his gift only if you stop him rolling before you go on to the crater. With a seed he keeps rolling until you stop him, even after you have been to the crater or finished the Fire Temple, so what he hands over is never lost.
- **Darunia's son is rolling when you first reach Goron City.** In the game, an adult who walks into Goron City from the trail before young Link has been there sees only the camera's look over the city, and Darunia's son stands still and will not talk until you leave and come back. With a seed he is rolling from your first visit, whichever way you come in, and the scene that sets him off never plays.
- **As an adult, the Goron Shop opens only once Darunia's son has given.** In the game, the adult's Goron Shop and Darunia's room also open by themselves once you have been through the crater, met Sheik there or stepped into the Fire Temple. With a seed the shop stays shut until you stop Darunia's son and he gives. Darunia's room is as the game has it.
- **The Fire Temple's cell chests never lock.** In the game, the chest in a Goron's cell stays locked until you have talked to its Goron, and the Gorons are gone from the temple once you have beaten Volvagia and left by his warp, so a chest you passed by stays locked for good. With a seed the nine chests in the cells are unlocked from the start: open the cell and the chest is yours, before Volvagia or after. A Goron who is still in his cell talks first, as in the game.
- **Every race at Dampé's is timed.** In the game only a Link who owns the Hookshot gets the timer, and the first race ends at the Hookshot's chest only for a Link without one. With a seed every race is timed, his first chest waits until you open it, whatever you own, and his second prize comes for a finish within a minute after that.
- **Dampé offers another race after every chest, and lifts you to the exit.** In the game you leave his goal room with the Hookshot or a warp, and his first chest ends the race with no offer of another. With a seed he asks after any chest whether you'll race again: say yes and the next race starts, say no and he sets you on the ledge by the door. One thing to watch: without the Hookshot, do not walk back into the grave through the windmill's door, because the room below the ledge has no way out without one.
- **Time runs from the start.** In the game the afternoon stops at 3 PM until Impa sends you off from the castle, so before you meet Zelda the day never turns to night on its own. With a seed the day and night turn from the beginning.
- **The quest log is open from the start.** In the game, Threads of Time opens only after the owl's talk on your first walk out of Kokiri Forest, and a seed can lead you past him. With a seed it is open from the first frame. Its first two quests, Link Wakes Up and The Great Deku Tree, read MsgNotFound until each is done, because the game has no text for them before then.
- **Every place is on your map from the start.** In the game, a place shows on the Map tab and the world map only once you have arrived there. With a seed every place is there from a new game. Two of the owl's talks in Hyrule Field go with it, because he waits there only until you have been to a place: the one that points you to Lake Hylia and Gerudo Valley, and the one at Lake Hylia's gate.
- **No first look over a place.** In the game, the camera sweeps over a place the first time you arrive, and you cannot skip it. With a seed it never plays, and some talk goes with it: the owl's on your first walk into Hyrule Field and the sunrise before it, the owl's at Hyrule Castle, Navi's first talk in the Great Deku Tree and her warning about the heat in Death Mountain Crater, and Rauru's words about the barriers in Ganondorf's Castle. The owl also hands you the amiibo item in that first talk, so with a seed it is in your Items tab from a new game. Kokiri Forest's look still plays as you first walk out of Link's house, unless you skip Saria's greeting or start with the Kokiri Sword, and Dodongo Cavern still shows its name when you break its first wall.
- **No Great Fairy waits for Din's Fire.** In the game every Great Fairy but the one at the top of Death Mountain comes only once you hold Din's Fire, and the owl up there flies young Link down to Kakariko only then. With a seed each Great Fairy comes when you play Zelda's Lullaby at her fountain, and the owl offers young Link the flight whenever you talk to him.
- **Kakariko's gate opens only for Zelda's Letter.** In the game, the gate up Death Mountain also stands open once young Link has reached Goron City another way, such as from the Lost Woods. With a seed it stays shut until the guard takes the letter, so a child who comes down the trail first finds it shut from behind. The guard no longer shuts the gate again over his Keaton Mask.
- **Malon still teaches after Epona is free.** In the game, a child who talked to Malon at the ranch with no ocarina, and then freed Epona as an adult, can never take her lesson. With a seed, talk to her by day, while she stands singing: she asks for your instrument each time until the lesson, and it starts when you take out the ocarina beside her.
- **With Biggoron Quest, Talon goes home when you free Epona.** In the game, Talon sleeps in Kakariko until the Pocket Cucco wakes him, and Malon offers her obstacle course only once he is back at the ranch. A seed with **Biggoron Quest** among the **Gifts** holds no Pocket Egg, so he would never wake, and the cow in Link's house could never be won. With such a seed he is back at Lon Lon Ranch as soon as you ride Epona out, and Malon offers the course by day from then on. Without **Biggoron Quest** he waits for the cucco, as in the game.
- **Dodongo Cavern's Lizalfos wait in their rooms.** In the game they appear only when you come in by the front door, and a Link who comes in from the back is shut in an empty room. With a seed they stand there from the start of a new game, whichever door you use.
- **Pierre the scarecrow stands at his places from the start.** In the game you teach the scarecrow Bonooru a song as a child, play it to him again as an adult, and only then can you call Pierre with it at his spots, where he is a Hookshot target. With a seed he stands at every one of them for adult Link from the start, with no song and no ocarina. The two scarecrows at Lake Hylia still take your song. If you learn the Scarecrow's Song anyway and play it at his second spot in the Shadow Temple, the game goes back to its own rule: only the Pierre you last called stands, and you call each one with the song. At the laboratory by Lake Hylia he stands out of the Hookshot's reach and wants the Longshot.
- **Young Link's trade item shows first.** In the game, the menu's one spot for trade items shows an adult's item before a child's, even to young Link, who cannot use it. A seed can hand him the Biggoron Receipt early, and it would hide his Chicken. With a seed the spot shows young Link's own items first: the Chicken, then Zelda's Letter, then the Weird Egg. If you hold both the Chicken and Zelda's Letter, wake Talon first, and the letter shows once he has taken the Chicken. Adult Link sees his own item as before.
- **A few doors and scenes.** Four dungeon doors start open. A seed lets you do things in an order the game never expected, so some scenes are changed to keep up. Story scenes, the Zora diving game and your first walk into Zora's Domain no longer set a quest back. King Zora stays frozen after the Water Temple until you thaw him, so what he hands over is never lost. The Hookshot target above the Water Temple's gate works before you have met Sheik in the Ice Cavern. If you meet him there after you have started the temple, his lesson sets the temple's quest back a step, but the temple still finishes as usual. Once the temple is finished, the lesson changes nothing. The Longshot catches the vines on the big tree at Lake Hylia before you have opened the Water Temple's Longshot chest. If you finish both stone dungeons before you meet Zelda, her escape plays as soon as Impa has sent you off, and the drawbridge is no longer raised before it.
