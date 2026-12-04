# MGSV Turned Co-op

An unofficial **2-player co-op mod** for **Metal Gear Solid V: The Phantom Pain** that runs on the **current Steam
version** of the game. Play story missions with a friend: start together, land together, clear the objectives
together and exfil together.

> [!WARNING]
> **Early alpha.** Expect bugs, desyncs and the occasional crash. It is tested by two players on mission 3 only.
> Read the **[MUST READ](https://konnektorhun1.github.io/mgsv-turned-coop/#mustread)** page before you install.

**Website:** https://konnektorhun1.github.io/mgsv-turned-coop/ &nbsp;·&nbsp;
**Download:** [latest release](https://github.com/KonnektorHUN1/mgsv-turned-coop/releases/latest) &nbsp;·&nbsp;
**What's synced:** [Sync Status](https://konnektorhun1.github.io/mgsv-turned-coop/#status)

## How it works

Each player runs their own copy of the game. The mod connects the two games through Steam and keeps the important
parts in sync:

- **Starting a mission:** the host invites the partner with a Steam game invite and picks the mission. The partner's
  loadout screen follows the host and confirms by itself, and the host waits on the loading screen so you **land
  together**, in the same Pequod.
- **During the mission:** objectives are shared, so a target done in one game counts in both. Enemies, alerts and
  kills are shared. If you go down, you respawn after about 10 seconds.
- **Support helicopter:** either player can call the Pequod. It comes to the **same landing zone** in both games,
  your partner climbs in next to you, and it waits until you're both aboard.
- **Ending the mission:** it ends only when **both** players are out (by Pequod, or on foot out of the hot zone).

It is built on [Dynamite](https://github.com/unknown321/dynamite) by unknown321, the original MGSV co-op mod, which
only works on an older version of the game. This mod ports it to the current Steam version and adds the features
above.

## Quick start

You need: Windows, the normal Steam version of MGSV: The Phantom Pain (one copy per player, kept up to date), Steam
online, each other as Steam friends, and the **same mod build** on both PCs.

1. Download the zip from the [latest release](https://github.com/KonnektorHUN1/mgsv-turned-coop/releases/latest) and
   unpack it.
2. In Steam: right-click the game > **Properties** > **Installed Files** > **Browse**. Copy
   `dynamite-modernized-windows-amd64.exe` into that folder and double-click it.
3. Choose **1** (install), answer **y** (host) or **n** (client), and wait for "Done". From now on just press
   **Play** in Steam.
4. Both wait in the ACC (the helicopter between missions). **Host:** hold **V** and press **Right arrow** to invite.
   **Partner:** accept the invite in Steam (answer **No** if the game asks about an MGO invite).
5. **Host:** pick the mission (mission 3 is the tested one), the landing zone and the time, and confirm.
   **Partner:** don't open menus; pick your gear when your loadout screen opens.

Your saves are not changed: the mod backs them up and plays on separate `DYNAMITE_...` copies. FOBs and other
online features don't work while it is installed. To uninstall, run the exe again and choose **2**.

The full guide, with what the mod changes on your PC, is on the
[MUST READ](https://konnektorhun1.github.io/mgsv-turned-coop/#mustread) page.

## Known problems

- Heavily scripted missions (for example the Sahelanthropus fights) are broken. Regular missions, like eliminating
  a target or rescuing a hostage, should mostly work, but only mission 3 is fully tested.
- You can't see each other in the ACC yet (in progress).
- Enemy positions and outfits can differ between the two games.
- Vehicles, buddies and animals aren't synced.
- Restarting from the pause menu loads forever; quit to the ACC instead.
- Fultoning your partner fails the mission.

## Source and license

- The mod's source code is on the [`mod-source`](https://github.com/KonnektorHUN1/mgsv-turned-coop/tree/mod-source)
  branch. The `main` branch holds the website ([WEBSITE.md](WEBSITE.md)).
- License: GPL-3.0 with the Commons Clause, the same as Dynamite: you may use, share and change it, but not sell it.

Unofficial fan project. Not affiliated with or endorsed by Konami. You need your own legitimate copy of the game.
