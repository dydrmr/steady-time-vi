#!/bin/sh
# Builds SteadyTime.asi with zig (https://ziglang.org, or: pip install ziglang).
# ./build.sh test also runs the tests (needs g++ and, for the second one, Wine).
set -e
cd "$(dirname "$0")"
ZIG="${ZIG:-zig}"
mkdir -p build
{ echo '// Made by build.sh from SteadyTime.ini.'; echo '#pragma once'; printf 'inline constexpr char kDefaultIni[] = R"ini('; tr -d '\r' < SteadyTime.ini; echo ')ini";'; } > build/default_ini.lf
python3 - <<'P'
t = open('build/default_ini.lf').read()
head, rest = t.split('R"ini(')
body = rest.split(')ini"')[0]
lines = ''.join('\n    "%s\\r\\n"' % l.replace('\\', '\\\\').replace('"', '\\"') for l in body.rstrip('\n').split('\n'))
open('build/default_ini.h', 'w').write(head + lines + ';\n')
P
WIN="$ZIG c++ -target x86_64-windows-gnu -std=c++20 -O2 -s -Wall -Wextra"
$WIN -shared -Isdk -Ibuild -o build/SteadyTime.dll src/core/*.cpp src/vicehook/*.cpp
mv build/SteadyTime.dll build/SteadyTime.asi
[ "$1" = test ] || exit 0
g++ -std=c++20 -Wall -Wextra -fsanitize=address,undefined -o build/core_test src/core/*.cpp tests/core_test.cpp
build/core_test
$WIN -shared -o build/ViceHook.dll tests/fake_vicehook.cpp
$WIN -o build/plugin_test.exe tests/plugin_test.cpp
cd build && env -i HOME="$HOME" PATH="$PATH" WINEDEBUG=-all wine plugin_test.exe
