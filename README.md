# Script Guard

Prevents many crashes that are caused by scripts, both by those of the game and by those of [CLEO](https://github.com/cleolibrary/CLEO4) mods. When a script uses a person, car or object that no longer exists, the command is skipped instead of crashing the game.

This is one part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). If you have the Steam or the Rockstar version, downgrade it to 1.0 US first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- [CLEO](https://github.com/cleolibrary/CLEO4) 4.4.4. [CLEO+](https://github.com/JuniorDjjr/CLEOPlus) 1.2.0 is optional, and its commands are checked too when it is installed.
- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw), to build the add-on. There is no finished file to download yet.

## Install

1. Install everything under "What you need".
2. Download this repository and build the add-on, see [Build and tests](#build-and-tests). You get the file `AppRecipes.ScriptGuard.asi`.
3. Close the game. Make a new folder in `modloader`, for example `modloader/Script Guard`, and copy `AppRecipes.ScriptGuard.asi` into it.
4. Start the game. Then open `AppRecipes.ScriptGuard.log`, which is in the same folder. A line that starts with `1.0.1 on` means that the add-on works.

To remove the add-on, delete that folder.

I normally install my whole game with [App Recipes](https://github.com/Jorl17/app-recipes), my personal installer. You do not need it here.

## How it works

**The problem.** In a script, a person, car or object is a number, the handle. The game can delete the thing while the script waits. Most commands of the game and of [CLEO+](https://github.com/JuniorDjjr/CLEOPlus) have no check for this. They read through a null pointer, and the game crashes.

**The fix.** `commands.h` lists the commands that crash in this way. Before one of them runs, we look up the handles. When one of the things no longer exists, we skip the command. If the command is a condition, the result is false. Commands for things that exist run as before.

**Other mods.** Some mods watch the functions with which the game reads the parameters of a command. [Open San Andreas](https://libertycity.net/files/gta-san-andreas/97979-open-san-andreas-interiors-in-the-style.html), for example, counts them to correct positions in the shops that it moved. So we do not call these functions. We read each handle from the bytes of the script and write nothing.

In the log, there is a line for the first skip at each place in a script, with the name of the script, the command and the handle. This also helps to find mistakes in scripts.

### Addresses in gta_sa.exe 1.0 US

We read, call or change these addresses:

| Address | Name in the source | What it is |
|---|---|---|
| `0x464080` | `(no name)` | CollectParameters, whose code we read to find the variables of the scripts |
| `0x4859D0` | `(no name)` | sets the result of a condition |
| `0x8A6168` | `HANDLER_TABLE` | the functions that run the commands, one for each hundred opcodes |
| `0xB74490` | `POOLS` | the list of people |
| `0xB74494` | `POOLS` | the list of vehicles |
| `0xB7449C` | `POOLS` | the list of objects |

## Build and tests

Put the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) in `PATH` and run this in a shell such as [Git Bash](https://git-scm.com/downloads):

    sh build.sh

`build.sh` builds only the add-on.

`test/shop.c` is a test that you can run. It runs a command that crashed in the clothes shop, with the code of your own `gta_sa.exe`, and compares how we read each kind of parameter with the game:

    i686-w64-mingw32-clang -O1 -static -Wl,--image-base=0x400000,--no-dynamicbase -o shop.exe test/shop.c
    shop.exe <gta_sa.exe>

With the other files in `test` I found the commands for `commands.h` and checked the result. They do not run from this repository alone. They need files that are not here: `salib.json`, the command library of [Sanny Builder](https://sannybuilder.com), and the lists that the scripts write for each other.

- `gen.py` writes one test for each command, and `probe.c` runs them with things that exist, are missing or are -1.
- `fakecleo.c` is a stand-in for [CLEO](https://github.com/cleolibrary/CLEO4), and `hidden.c` starts a program without a visible window.
- `audit.py`, `classify.py`, `table.py` and `verify.py` read the results.
- `newspaper.py` corrects one script that crashed.

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods belong to their authors. This project has no connection to them.
