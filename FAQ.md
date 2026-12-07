# FAQ

## Kaepora says my seed is in use, but the game is not randomized. Why?

Usually the **Mods folder** in Kaepora is not the folder your emulator loads the game's mods from, so the game starts without the seed. Check that **Play with** names the emulator you play with. If the window shows a button such as **Use Lichii's folder** or **Use Fritchii's folder**, click it. Otherwise, find the folder in your emulator:

- In Lichii, right-click the game and choose **Open folder → Mods** (**Open Mod Data Location** in older versions of Lichii). On Windows the folder is usually `C:\Users\<you>\AppData\Roaming\lichii\load\0400486024DEC000`.
- In Fritchii, right-click the game and choose **Open Mod Data Location**. On Windows the folder is usually `C:\Users\<you>\AppData\Roaming\fritchii\load\0400486024DEC000`.

In Kaepora, click **Choose…** beside **Mods folder** and pick that folder, then click **Use this seed** again. Then start a new game.

Fritchii also starts every new mod switched off, so the first seed in its folder does nothing until you turn it on. With the game closed, right-click it in Fritchii, choose **Configure Game**, turn on **Kaepora** in the list of add-ons, and click **OK**. While a game runs, that list is gray. If Fritchii shows no game, click its **Add Folder** button and choose the folder that holds your game file first. Fritchii keeps **Kaepora** on for later seeds. The window says when Fritchii has it switched off.

With Longshot, Kaepora puts the seed in the profile Longshot starts with: the start-up profile, if one is set in the Longshot Launcher, and else the profile you played last. The window names it. If the window says Longshot has Kaepora switched off, click **Use this seed** again.

With Triforce, Kaepora puts the seed in the mods folder of the game Triforce built last, and the window names that folder. If you play a game in another folder, click **Choose…** beside **Triforce (optional)** and pick the game's program in that folder: `Triforce.exe` on Windows, and `bin/triforce` on Linux. A seed from Triforce's own randomizer that is switched on wins over Kaepora's seed in the files both change. Kaepora names it after **Use this seed**: switch it off in Triforce.

## The game runs slowly or stutters. What should I change?

How smoothly the game runs depends on your emulator's settings and your computer. These steps are for Lichii. Try them in order, and check the game after each one.

1. **Use Lichii's recommended settings.** Choose **Help → Apply Recommended Settings…**. A new install of Lichii already starts with them, so this matters if you changed settings or have used Lichii for a while. It sets **GPU Mode** to Fast, video decoding to the graphics card and asynchronous presentation on, and puts the other performance settings on its list back to their defaults. **Help → Restore My Previous Settings** undoes it.
2. **Build shaders before the game starts.** Open **Emulation → Configure…**, choose **Graphics**, then the **Advanced** tab. Set **Precache shaders before game start** to **Always**. The first launch spends a few minutes on the loading screen. Later launches only build what is new. Do this after step 1, because step 1 turns it off.
3. **If the picture flickers,** set **GPU Mode** to **Accurate** on the same Advanced tab.
4. **Check the resolution.** Lichii starts at **1×**. If you raised **Resolution** on the **Graphics** tab, set it back to 1×. On a slow computer, try **0.75×**.
5. **Check the console mode.** Lichii starts in **Handheld** mode, which is lighter on your computer than Docked mode. If you switched to Docked, try Handheld again with the **Docked / Handheld** button in the bar at the bottom of Lichii's window.
6. **Let the game lower its own resolution.** Right-click the game in Lichii's list and choose **Configure Game**. On the **Add-Ons** tab, turn off **Max Resolution (built-in)**. The game then draws a smaller picture whenever your graphics card is busy, as it does on a Switch 2.

Lichii needs at least 16 GB of RAM for Switch 2 games, and 32 GB is better.

## Why does the game stutter the first time I enter a place?

The first time the game draws something new, Lichii has to build a shader for it, and that takes a moment. Lichii keeps every shader it builds, so your next visit is smooth. Step 2 above builds many of them before you start playing.

If places you visited long ago still stutter, also turn on **Build all cached shaders before game start** on the same Advanced tab. Loading then takes longer and uses more memory.

## Which resolution should I choose?

Lichii can play the game like a Switch 2 in your hands or in its dock. It starts in **Handheld** mode. Switch with the **Docked / Handheld** button in the bar at the bottom of Lichii's window. Lichii's **Resolution** setting multiplies the size the game draws at:

| Resolution | Handheld | Docked |
| --- | --- | --- |
| 0.75× | 1440×810 | 1920×1080 |
| 1× (Lichii's default) | 1920×1080 | 2560×1440 |
| 1.5× | 2880×1620 | 3840×2160 (4K) |
| 2× | 3840×2160 (4K) | 5120×2880 |

Choose the row whose size matches your screen. A higher setting looks sharper and needs a faster graphics card.

Lichii's menu lists the original Switch's sizes, such as "1X (720p/1080p)", and marks some choices as experimental. Go by this chart instead.

## Lichii says my game is version 1.1.1, or 2.0.0. Which one does Kaepora need?

Both are the same version of the game, and it is the one Kaepora works with. The game's own name for it is 1.1.1. Lichii shows 2.0.0 for a game file that carries no version name: it then reads the update's number, v131072, as 2.0.0. Which one you see depends on the tool that made your `.nup` file. A file made with Lichii's **Convert to NUP** shows 1.1.1.

The game without its update is version 1.0.0, and Kaepora does not work with it.
