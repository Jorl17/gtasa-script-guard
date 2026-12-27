# Script Guard

Skips a script command for a person, car or object that no longer exists. Without it, the game crashes.

An add-on for GTA San Andreas. It is part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game. That repository lists all the parts.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). Other versions have other addresses, and Steam and Rockstar copies must be downgraded first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- [CLEO](https://github.com/cleolibrary/CLEO4) 4.4.4, with [CLEO+](https://github.com/JuniorDjjr/CLEOPlus) 1.2.0.

## Install

1. Install everything under "What you need".
2. Build the add-on, see "Build". There are no ready builds here yet.
3. Close the game and put the `.asi` file into a new folder in `modloader`, for example `modloader/Script Guard/`.
4. Start the game. The `.log` file next to the add-on says whether it works. To remove the add-on, delete the file again.

I install my own setup with [App Recipes](https://github.com/Jorl17/app-recipes), my personal tool that puts a whole modded game together from a recipe. You do not need it for this add-on.

## How it works

AppRecipes.ScriptGuard.asi 1.0.1: prevents script crashes in GTA San Andreas 1.0 US.

Scripts refer to peds, cars and objects by a handle. The game can delete one of them while a script waits. Most
commands of the game and of CLEO+ do not check for this, so they read through a null pointer and the game crashes.

Before one of the commands in commands.h runs, we look up its handles. When one of them no longer exists, we skip the
command. A skipped condition is false. The same command on an existing ped, car or object is not changed.

Other mods watch and change the functions with which the game reads parameters. [Open San Andreas](https://libertycity.net/files/gta-san-andreas/97979-open-san-andreas-interiors-in-the-style.html), for example, counts how many
were read, to change the angles and places in the shops that it moved. We therefore only look: we work out each handle from
the bytes of the script, call no function of the game for it, and write nothing.

The first skip at each place in a script is in AppRecipes.ScriptGuard.log, next to the .asi.

## Addresses

What we read, call or change in `gta_sa.exe` 1.0 US, with the names from the source:

| Address | Name | |
|---|---|---|
| `0x8A6168` | `HANDLER_TABLE` | the functions that run the commands, one for each hundred opcodes |

## Build

`sh build.sh`, with the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (i686) in `PATH`.

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods to their authors. This project has no connection to them.
