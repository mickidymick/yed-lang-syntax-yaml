#!/usr/bin/env bash
gcc -o yaml.so yaml.c $(yed --print-cflags) $(yed --print-ldflags)
