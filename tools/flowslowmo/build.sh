#!/bin/bash
# Builds flowslowmo (Qt 6, OpenGL 3.3) next to its source: ./build.sh
cd "$(dirname "$0")" && g++ -O2 -std=c++17 -fPIC -Wall -o flowslowmo flowslowmo.cpp $(pkg-config --cflags --libs Qt6Gui Qt6OpenGL)
