#!/usr/bin/env bash

cd burning_ship
gcc main.c -o bship -lm -lxcb
mv bship ..

cd ../mandelbrot
gcc main.c -o mbrot -lm -lxcb -lX11
mv mbrot ..