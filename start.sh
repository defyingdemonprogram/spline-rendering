#!/bin/env bash

set -xe
CFLAGS="-Wextra -Wall -ggdb"
LIBS="./raylib/raylib-5.5_linux_amd64/lib"
INCLUDE="./raylib/raylib-5.5_linux_amd64/include"
mkdir -p build

gcc $CFLAGS main.c -I"$INCLUDE" -o ./build/main -L"$LIBS" -l:libraylib.a -lm
./build/main
