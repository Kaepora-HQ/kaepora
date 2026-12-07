# Kaepora

Kaepora is a randomizer for the Switch 2 remake of Ocarina of Time. It moves the game's items to new places, so the Hookshot could be anywhere. Every seed can be finished, and the same seed, settings and version of Kaepora give the same game on every computer.

Website and downloads: <https://kaepora.org>

## What you need

- **Your own copy of the game**, version 1.1.1, as a `.nup` game file. Lichii and Fritchii show some game files of this version as 2.0.0. Kaepora contains none of Nintendo's data, and neither do its downloads.
- **The [Lichii](https://github.com/zortos293/Lichii) or [Fritchii](https://github.com/Frizti/Fritchii) emulator, [Longshot](https://git.magicbean.dev/MagicBeanDev/Longshot) 4.0 or later, or [Triforce](https://triforceproject.com)**. Set Longshot up with the Longshot Launcher. With Triforce, build the game once in Triforce. Kaepora writes a mod that the emulator, Longshot or Triforce loads over the game. Fritchii, Longshot and Triforce have no version for macOS.
- **A computer** with Linux, Windows 10 or 11, or macOS 15 or later on Apple silicon.

## Download

Get the newest version from the [download page](https://kaepora.org) or from [Releases](https://github.com/Kaepora-HQ/kaepora/releases).

| System | File |
| --- | --- |
| Linux | `kaepora-linux-x86_64.AppImage`, or `kaepora-linux-x86_64.tar.gz` |
| Windows | `kaepora-windows-x86_64-setup.exe`, or `kaepora-windows-x86_64.zip` |
| macOS | `kaepora-macos-arm64.zip` |

On a Mac, macOS blocks Kaepora the first time you open it. The download page has the three steps that let it through.

## Make a seed and play it

1. Open Kaepora and click **Choose…** beside **Game file** to pick your game file. In **Play with**, choose what you play with: Lichii, Fritchii, Longshot or Triforce. You do this once. Kaepora fills in the **Mods folder** with the folder your emulator loads the game's mods from. If the window says your emulator does not load the game's mods from that folder, click the button beside it, such as **Use Fritchii's folder**, or see the [FAQ](FAQ.md) for where to find it. With Longshot there is no folder to choose: Kaepora puts seeds in the profile the Longshot Launcher plays, and the window names it. With Triforce there is none either: Kaepora puts seeds in the mods folder of the game Triforce built last, and the window names that folder.
2. Type a seed, or click **Random**. A seed is any text. Capital letters do not matter.
3. To change what the seed shuffles, click **Settings…**.
4. Click **Create seed**.
5. Select the seed in the list and click **Use this seed**. Kaepora copies the seed into your emulator's mods folder. Fritchii starts a new mod switched off, so with Fritchii you turn it on once: with the game closed, right-click it in Fritchii, choose **Configure Game**, turn on **Kaepora**, and click **OK**. If Fritchii shows no game, click its **Add Folder** button and choose the folder that holds your game file first. Fritchii keeps **Kaepora** on for later seeds. With Longshot, Kaepora switches the seed on in your profile itself. A seed that skips scenes for you has code of its own, which Longshot asks you to accept: click **Accept in Longshot…** and accept it in Longshot's window. Longshot asks once, and again after you delete the seed in use. It then builds the game again the next time you press **Play**, which takes about half a minute. With Triforce, Kaepora leaves that code out, because Triforce would hold back the whole seed until it builds the game again, which takes minutes. Skip each scene yourself with the button the game shows. If a seed from Triforce's own randomizer is switched on, Kaepora names it after **Use this seed**: switch it off in Triforce before you play.
6. Click **Play**, and start a new game. The first time Longshot starts the game on a computer, it prepares the game's shaders for a few minutes first. Triforce does the same the first time and after each update of Triforce, which can take many minutes, and it may first ask whether to update.

Kaepora keeps every seed you make. A save you started on an older seed still has its seed: select it and click **Use this seed** again before you load that save. A seed made by an older version of Kaepora plays only in an emulator. With Longshot or Triforce, **Use this seed** refuses it and says so. Create a new seed to play with either.

**Colors…** chooses a color for each part a seed can color, in the way of Ship of Harkinian's cosmetics editor. Each part is **Vanilla**, the game's own color, **Random**, a color drawn from the seed, or **Custom**, a color you pick. Every part starts at **Random**, so each seed has colors of its own, the same every time you use it.

If you get stuck, **Open spoiler log** shows where every item went and one route that finishes the game.

### Share a seed

Two players get the same game only with the same seed, the same settings and the same version of Kaepora. A seed code carries all three.

1. Select your seed in the list and click **Copy seed code**.
2. Send the code to the other player.
3. They copy the code and click **Paste seed code**. Kaepora fills in the seed and its settings.
4. They click **Create seed**.

A code works only in the version of Kaepora that made it. In another version, Kaepora says which version the code is from.

If the game runs slowly or stutters, see the [FAQ](FAQ.md).

### The tracker

The tracker is a window of the game's item pictures. A picture lights up when you find its item. The nine boss marks are the exception. Eight light once you have beaten that boss and taken the warp out of its room, and Ganon's lights when he falls. In this game the doors and scenes wait for the bosses, not for the stones and medallions, so a medallion found in a chest lights nothing. With a Door of Time or Rainbow Bridge choice that asks for the stones or medallions, those nine cells show the three Spiritual Stones and the six medallions instead, and each lights when you hold it.

1. Start the game with **Play**. The tracker reads the game through the emulator, Longshot or Triforce, which let it only when **Play** started the game.
2. Click **Tracker**. Under the list of seeds, Kaepora says what the tracker is doing.
3. Right-click the tracker to change the size of its pictures, its background color, or the groups it shows.

To show the tracker on stream with OBS, use a Browser source. It shows the game through the tracker's background, and it follows the game while the tracker is minimized or covered.

1. Right-click the tracker and choose **Browser source…**.
2. In OBS, add a **Browser** source. Paste the link that Kaepora gives, and set the width and height that Kaepora names.
3. Move the **Background** slider to choose how much of the game shows through, from see-through to solid.

The page is there while the tracker is open. If the source stays empty, open the tracker. Then open the source's properties in OBS and click **Refresh cache of current page**. If you change the size of the pictures or the groups shown, set the source's new width and height.

If OBS runs on a second computer, start the game and Kaepora on the first:

1. In **Browser source…**, tick **Let other computers on my network show the tracker**.
2. In OBS on the second computer, paste one of the links listed under the box.
3. Both computers must be on the same network. If the page does not load, allow port 21199 through the first computer's firewall.

To capture the window itself instead:

1. Add a source that captures a window, and choose the window **Kaepora Tracker**. On Windows the source is **Window Capture**. On macOS it is **macOS Screen Capture**, with its method set to **Window Capture**. On Linux it is **Window Capture (PipeWire)** under Wayland, or **Window Capture (Xcomposite)** under X11.
2. Key the background color out with a **Color Key** filter, or choose a background color that suits your layout.
3. Do not minimize the tracker. OBS cannot capture a minimized window.

### Checks

The checks window lists every place your seed shuffles, area by area, with how many of each area's places you have taken. A place shows what it held once you take it, and nothing before, so the list never tells you where an item is. It shows what the running game holds: a place you took and then lost by loading an older save shows as not taken again.

1. Use a seed and start the game with **Play**. The window reads the game through the emulator or Longshot, as the tracker does.
2. Click **Checks**.
3. To find a place, an area, or an item you have taken, type in the search field.
4. Tick **Hide taken** to show only the places you have not taken.
5. **Follow Link** opens the area Link walks into and closes the others. The game keeps Lake Hylia and Lon Lon Ranch inside Hyrule Field, so there it opens all three. Untick it to open areas yourself.

A seed made by an older version of Kaepora has no list of its checks. Make a new seed to follow its checks.

## What a seed changes

A seed moves the items that chests hold. With the default settings, it also moves what characters and minigames hand you, the items that lie in the open, the songs, and the stones and medallions among the bosses and Rauru, as Ship of Harkinian's default settings do. Its settings decide what joins the shuffle and how the game starts. Adult Link can put the Master Sword back at any time, to be a child again before the Forest Temple. [What is randomized](RANDOMIZED.md) has every part, and <https://kaepora.org/randomized> shows the same page with the current counts.

## Build from source

You need CMake 3.28 or later, Ninja, a C++20 compiler (GCC or Clang), Python 3, and the libraries nlohmann_json, spdlog and zstd. The window also needs Qt 6.12 or later with Widgets and Network. Without Qt, everything except the window still builds. On Windows and macOS the build downloads the three libraries itself. On every system it downloads ARM's astc-encoder, which decodes the game's pictures.

```sh
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build
```

The build is a Release build unless you name another type, as with `-DCMAKE_BUILD_TYPE=Debug`.

Some tests read the game file. To run them, name your game file when you configure:

```sh
cmake -S . -B build -G Ninja -DKAEPORA_GAME_NUP=/path/to/game.nup
```

The build makes four programs:

| Program | What it does |
| --- | --- |
| `kaepora` | The window that players use. |
| `kaepora-seedgen` | Makes a seed: its spoiler log, and the plan of what goes where. |
| `kaepora-patch` | Writes a plan into a mod folder that the emulator loads. |
| `kaepora-reach` | Asks the logic whether a location can be reached. The tests use it. |

## Where the logic comes from

Kaepora's logic is the randomizer of [Ship of Harkinian](https://github.com/HarbourMasters/Shipwright), changed where the remake differs from the original game. The files under `shipwright/` come from Ship of Harkinian and libultraship and keep their own notices. `tools/upstream.py` follows their changes.

## License

Kaepora's own code is under the MIT license. See `LICENSE`.

Kaepora is a fan project. It is not affiliated with Nintendo.
