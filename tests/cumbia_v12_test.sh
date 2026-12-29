#!/bin/sh
# 1.2: los modificadores, partes nuevas, guardar y cargar, tu acordeón
set -e
mkdir -p build/host
sed 's/^int main(void)/static int ui_test_main(void)/' tests/ui_test.c > build/host/ui_test_nomain.c
gcc -O1 -w -DFELUCCA_SLICE=0 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Ifirmware/bsp/chip -Ifirmware/bsp/boards/fm1 \
    -Itests -Ibuild/host -o build/host/cumbia_v12_test tests/cumbia_v12_test.c -lm
build/host/cumbia_v12_test

# el lector de pantalla (fm1-reader / FM-1 Live)
gcc -O1 -w -DFELUCCA_SLICE=0 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Ifirmware/bsp/chip -Ifirmware/bsp/boards/fm1 \
    -Itests -Ibuild/host -o build/host/cumbia_lector_test tests/cumbia_lector_test.c -lm
build/host/cumbia_lector_test
