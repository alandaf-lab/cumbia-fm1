#!/bin/sh
# 1.2: los modificadores, partes nuevas, guardar y cargar, tu acordeón
set -e
mkdir -p build/host
sed 's/^int main(void)/static int ui_test_main(void)/' tests/ui_test.c > build/host/ui_test_nomain.c
gcc -O1 -w -DFELUCCA_SLICE=0 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Ifirmware/bsp/chip -Ifirmware/bsp/boards/fm1 \
    -Itests -Ibuild/host -o build/host/cumbia_v12_test tests/cumbia_v12_test.c -lm
build/host/cumbia_v12_test

# FM-1 Big Screen: la pantalla por SysEx se decodifica igual
gcc -O1 -Wall -o build/host/big_screen_test tests/big_screen_test.c && build/host/big_screen_test

# Big Screen sobre un cable de 96 B/ms con el guion del video: cuántos cuadros llegan y qué tan atrás va
sed 's/^int main(int argc/int video_main(int argc/; s/            cb_ui_draw();/            sim_frame(); cb_ui_draw();/; s/        nsamp += CTL;/        nsamp += CTL; sim_tick();/; s/            put_frame();/            put_frame(); sim_video();/' \
    tests/cumbia_video.c | sed '1i static void sim_frame(void); static void sim_tick(void); static void sim_video(void);' > build/host/cumbia_video_sim.c
gcc -O1 -w -DFELUCCA_SLICE=0 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Ifirmware/bsp/chip -Ifirmware/bsp/boards/fm1 \
    -Itests -Ibuild/host -o build/host/big_screen_sim tests/big_screen_sim.c -lm
[ -f build/kit_perc.bin ] && build/host/big_screen_sim 7 20 build/host/bs.wav 96 || true
