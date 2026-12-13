# Convenient Cows

A plugin for [D2RLoader](https://d2rloader.net) (Diablo II: Resurrected).

Click the exploding cow in Tristram and the red portal to the Secret Cow Level opens right there, next to the cow. No Wirt's Leg and no tome needed. The cube recipe keeps working exactly as before; this is a second way in, not a replacement.

## What it does

- **Click the cow in Tristram.** It explodes as it always does, and a red portal to the Moo Moo Farm opens a few steps away.
- **Same rule as the cube.** The portal opens only for a player the cube recipe would open it for: that player has killed Baal on the game's difficulty (Diablo, for a classic character), and no cow portal has been opened in this game yet. Otherwise the click does only the usual explosion.
- **Still one cow portal per game.** The plugin sets the same per-game flag the cube sets. Whichever way opens the portal first, the other refuses for the rest of that game.
- **The way back leads to Tristram.** The exit portal inside the Moo Moo Farm brings you out next to the cow, not in the Rogue Encampment. Use a town portal to get to town.
- **The cow explodes once.** If a player who is not eligible clicks it first, that cow cannot open the portal later in the same game. The cube recipe still can.

Only the cow in Tristram counts. The same exploding cow placed anywhere else, and the exploding chest, are left alone.

## Multiplayer

The plugin works in the part of the game that runs the world, so it is active in single player and when you host a TCP/IP game. It works for whoever clicks the cow, you or a player who joined, and only the host needs it. When you join someone else's game it does nothing.

## Install

Install it from the D2RLoader hub, or copy `d2rl-convenient-cows.dll` into `d2rloader\plugins` in your game folder with the game closed.

At the first start the plugin writes its settings file, `d2rloader\config\convenient-cows.toml`:

```toml
enabled = true
```

Set it to `false` and the plugin hooks nothing at all. The file is read when the game starts.

## Good to know

- **Game and loader version.** Built for game version 3.4.95041 with D2RLoader 1.4.0-beta; it runs unchanged with 1.4.1-beta. At every start the plugin looks up each game routine it uses by its bytes and cross-checks them. If anything differs, for example after a game update, it hooks nothing and says so in its log. It never guesses.
- **Tested with** D2RLoader 1.4.1-beta and 1.4.0-beta on the Steam release of the game, version 3.4.95041, in single player with an expansion character on Hell. Not tried: TCP/IP games, classic characters, other loader versions, the Battle.net release.
- **Character history.** D2RLoader records plugins of this kind in a character's history. A character played with the plugin and later started without it shows a "Requires plugin" note on the character screen. The note changes nothing in the game.
- **Log.** `d2rloader\logs\convenient-cows.log` has one line at start saying whether the plugin is ready, and one line for every click on the cow in Tristram: who clicked, whether they were eligible and why, and where the portal opened or why it did not. The loader starts the log afresh at every start.

## How it works

Clicking an object runs that object's "operate" routine in the game. The plugin hooks the exploding cow's routine through the loader. The game's own routine always runs first, unchanged. Only when it has just exploded the cow in Tristram, set off by a player, does the plugin do what the cube's cow portal routine does, using the game's own routines with the cube's own arguments: check the per-game flag and the player's quest, find a free spot (searching from the cow instead of from the player in town), open the red portal to the Moo Moo Farm, and set the flag. The one cube rule left out is "the player must stand in the Rogue Encampment".

The details, with the game's addresses, are at the top of `src/convenient-cows.cpp`.

## Build from source

You need [w64devkit](https://github.com/skeeto/w64devkit) (MinGW-w64 GCC). Version 0.1.0 was built with w64devkit 2.11.0 (GCC 16.2.0).

```powershell
.\build.ps1 -Compiler "C:\path\to\w64devkit\bin"
```

The result is `build\d2rl-convenient-cows.dll`. The same sources and compiler give the same file byte for byte. For 0.1.0 its SHA-256 is:

```
F98DB6FE73B259C4DF61E9ABE7474E4B7A5180003160051137FCFA9D3DF7FF23
```

`tests\test_cows.cpp` is an offline test that needs no running game. Its first part searches a copy of the game's memory image, which is not part of this repository; how to run it is described at the top of the file.

## Licence

MIT, see [LICENSE](LICENSE). The headers in `sdk/` are the D2RLoader plugin SDK (SDK 0.4.0, plugin ABI 5), also MIT, see `sdk/LICENSE`.

This is a fan-made plugin. It is not affiliated with or endorsed by Blizzard Entertainment or the D2RLoader project.
