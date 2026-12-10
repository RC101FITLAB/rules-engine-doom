/* Rules Engine platform layer for doomgeneric (GPL-2.0, like Doom itself).
   Doom draws each frame into DG_ScreenBuffer; we hand it to the page, which either shows it or passes it on to Rules Engine.
   Keys arrive from the page in a small queue. No sound in this first version. */
#include <emscripten.h>
#include <stdint.h>
#include "doomkeys.h"
#include "doomgeneric.h"

EM_JS(void, js_frame, (uint32_t *p, int w, int h), { if (Module.onFrame) Module.onFrame(HEAPU8.subarray(p, p + w * h * 4), w, h); });
EM_JS(int, js_key, (void), { var q = Module.keys || (Module.keys = []); return q.length ? q.shift() : -1; });

void DG_Init(void) {}
void re_state_tick(void);
void DG_DrawFrame(void) { js_frame(DG_ScreenBuffer, DOOMGENERIC_RESX, DOOMGENERIC_RESY); re_state_tick(); }   /* and, when Rules Engine asks, what Wick can know (rulesengine_state.c) */
void DG_SleepMs(uint32_t ms) { (void)ms; }   /* the browser drives the loop */
uint32_t DG_GetTicksMs(void) { return (uint32_t)emscripten_get_now(); }
int DG_GetKey(int *pressed, unsigned char *key) { int k = js_key(); if (k < 0) return 0; *pressed = (k >> 8) & 1; *key = (unsigned char)(k & 0xff); return 1; }
void DG_SetWindowTitle(const char *title) { (void)title; }

int main(int argc, char **argv) {
    doomgeneric_Create(argc, argv);
    emscripten_set_main_loop(doomgeneric_Tick, 35, 1);   /* Doom's own 35 tics a second, on timers so it keeps running inside a frame */
    return 0;
}
