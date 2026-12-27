#!/bin/sh
# Builds AppRecipes.ScriptGuard.asi. The 32-bit clang of llvm-mingw must be in PATH.
set -e
cd "$(dirname "$0")"
i686-w64-mingw32-clang -O2 -Wall -Wextra -Werror -shared -s -static script_guard.c -o AppRecipes.ScriptGuard.asi
