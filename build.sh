#!/usr/bin/env bash
# Builds Doom (doomgeneric, GPL-2.0) to WebAssembly with Freedoom's levels (BSD). Run by .github/workflows/build.yml.
set -euo pipefail
D=src-dg/doomgeneric
SRC="dummy am_map doomdef doomstat dstrings d_event d_items d_iwad d_loop d_main d_mode d_net f_finale f_wipe g_game hu_lib hu_stuff info i_cdmus i_endoom i_joystick i_scale i_sound i_system i_timer memio m_argv m_bbox m_cheat m_config m_controls m_fixed m_menu m_misc m_random p_ceilng p_doors p_enemy p_floor p_inter p_lights p_map p_maputl p_mobj p_plats p_pspr p_saveg p_setup p_sight p_spec p_switch p_telept p_tick p_user r_bsp r_data r_draw r_main r_plane r_segs r_sky r_things sha1 sounds statdump st_lib st_stuff s_sound tables v_video wi_stuff w_checksum w_file w_main w_wad z_zone w_file_stdc i_input i_video doomgeneric"
FLAGS="-O2 -w -DNORMALUNIX -DLINUX -D_DEFAULT_SOURCE -DDOOMGENERIC_RESX=320 -DDOOMGENERIC_RESY=200"
mkdir -p build site
for f in $SRC; do emcc $FLAGS -c "$D/$f.c" -o "build/$f.o"; done
emcc $FLAGS -I"$D" -c platform/doomgeneric_rulesengine.c -o build/platform.o
emcc $FLAGS -I"$D" -c platform/rulesengine_state.c -o build/state.o
emcc build/*.o -O2 -o site/doom.js -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 -sENVIRONMENT=web -sFORCE_FILESYSTEM=1 \
  --preload-file wad/freedoom1.wad@freedoom1.wad
cp web/index.html site/index.html
cp LICENSE site/LICENSE.txt; cp wad/COPYING.txt site/FREEDOOM-COPYING.txt; cp src-dg/README.md site/DOOMGENERIC-README.md
ls -la site
