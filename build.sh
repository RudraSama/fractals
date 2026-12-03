#!/usr/bin/env bash

FLAGS="-lm -lxcb"

cd burning_ship
gcc main.c -o bship $FLAGS
mv bship ..

cd ../mandelbrot
gcc main.c -o mbrot $FLAGS
mv mbrot ..

cd ..