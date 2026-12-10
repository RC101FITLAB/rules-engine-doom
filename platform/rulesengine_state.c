/* Rules Engine: what Wick can know while she plays (GPL-2.0, like Doom itself).
   When Rules Engine asks (re_watch(1)), each tic this reports, as a short JSON line, what a player could know from where she stands:
   her health, armour, ammo and weapon; the monsters she can actually see (by Doom's own line-of-sight check), with their angle and
   distance from where she is facing; items in sight nearby; how far she could walk in nine directions; the nearest doors, switches
   and exits she has already seen (lines on her automap); and whether the wall in front of her can be used. Nothing about monsters behind
   walls, nothing she couldn't see herself.
   re_newgame(skill) starts a game on E1M1, so she doesn't have to work the menus. */
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include "doomdef.h"
#include "doomstat.h"
#include "d_player.h"
#include "p_local.h"
#include "info.h"
#include "tables.h"
#include "m_fixed.h"
#include "r_state.h"
#include "g_game.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
EM_JS(void, js_state, (const char *s), { if (Module.onState) Module.onState(UTF8ToString(s)); });
#define KEEP EMSCRIPTEN_KEEPALIVE
#else
void js_state(const char *s);
#define KEEP
#endif

extern boolean menuactive;
static int watching = 0, tick = 0;
KEEP void re_watch(int on) { watching = on; }
KEEP void re_newgame(int skill) { G_DeferedInitNew((skill_t)(skill < 0 ? 0 : skill > 4 ? 4 : skill), 1, 1); }

static int deg(angle_t a) { return (int)(((long long)(a >> 16) * 360) >> 16); }   /* 0..359 */
static int rel(angle_t to, angle_t facing) { int d = deg(to - facing); return d > 180 ? d - 360 : d; }   /* -180..180, positive = to her left */

/* how far she could walk along an angle before a wall, a closed door, a step too high or a gap too low stops her (in map units) */
static int probe(mobj_t *mo, angle_t a) {
    int fl = mo->flags, d, out = 1024; fixed_t dx = finecosine[a >> ANGLETOFINESHIFT], dy = finesine[a >> ANGLETOFINESHIFT], z = mo->z;
    mo->flags &= ~MF_PICKUP;   /* looking must not pick anything up */
    for (d = 48; d <= 1024; d += 48) {
        fixed_t x = mo->x + FixedMul(dx, d << FRACBITS), y = mo->y + FixedMul(dy, d << FRACBITS);
        if (!P_CheckPosition(mo, x, y) || tmceilingz - tmfloorz < mo->height || tmfloorz - z > 24 * FRACUNIT || tmceilingz - z < mo->height) { out = d - 48; break; }
        z = tmfloorz;
    }
    mo->flags = fl; return out;
}

static int usable;
static boolean use_trav(intercept_t *in) {
    line_t *l = in->d.line;
    if (!l->special) { P_LineOpening(l); if (openrange <= 0) return false; return true; }   /* a plain wall ends the look */
    usable = l->special; return false;
}
static const char *line_kind(int s) {
    switch (s) { case 11: case 51: return "exit"; case 52: case 124: return "walkexit";
        case 1: case 26: case 27: case 28: case 31: case 32: case 33: case 34: case 117: case 118: return "door"; }
    return "switch";
}
static const char *mname(int t) {
    switch (t) { case MT_POSSESSED: return "zombie"; case MT_SHOTGUY: return "shotgunner"; case MT_TROOP: return "imp"; case MT_SERGEANT: return "demon";
        case MT_SHADOWS: return "spectre"; case MT_HEAD: return "cacodemon"; case MT_BRUISER: return "baron"; case MT_SKULL: return "lost soul"; case MT_CHAINGUY: return "chaingunner"; }
    return "monster";
}
static const char *iname(int t) {
    switch (t) { case MT_MISC2: case MT_MISC10: case MT_MISC11: case MT_MISC12: return "health"; case MT_MISC0: case MT_MISC1: case MT_MISC3: return "armour";
        case MT_SHOTGUN: case MT_CHAINGUN: case MT_MISC25: case MT_MISC26: case MT_MISC27: case MT_MISC28: case MT_SUPERSHOTGUN: return "weapon";
        case MT_CLIP: case MT_MISC17: case MT_MISC18: case MT_MISC19: case MT_MISC20: case MT_MISC21: case MT_MISC22: case MT_MISC23: return "ammo";
        case MT_MISC4: case MT_MISC5: case MT_MISC6: case MT_MISC7: case MT_MISC8: case MT_MISC9: return "key"; }
    return "item";
}

/* the rooms (sectors) she has stood in, and the way to the nearest one she hasn't: searched only through openings on her own
   automap (lines she has seen), so it's what a player could work out from what they've seen. Doors count as openings. */
static unsigned char *vis; static int *par, *psec, *q, visN = -1, visKey = -1;
static int frontier(mobj_t *mo, int *fa, int *fd, int *fdoor) {
    int cs = (int)(mo->subsector->sector - sectors), qh = 0, qt = 0, i, k, target = -1, key = gameepisode * 100 + gamemap;
    if (visN != numsectors || visKey != key) { free(vis); free(par); free(psec); free(q); vis = calloc(numsectors, 1); par = malloc(numsectors * sizeof(int)); psec = malloc(numsectors * sizeof(int)); q = malloc(numsectors * sizeof(int)); visN = numsectors; visKey = key; }
    if (!vis || !par || !psec || !q) return 0;
    vis[cs] = 1; for (i = 0; i < numsectors; i++) par[i] = -2; par[cs] = -1; q[qt++] = cs;
    while (qh < qt && target < 0) { int sc = q[qh++]; sector_t *S = &sectors[sc];
        for (k = 0; k < S->linecount; k++) { line_t *l = S->lines[k]; sector_t *O; int o, door;
            if (!l->backsector || !(l->flags & ML_MAPPED)) continue; O = l->frontsector == S ? l->backsector : l->frontsector; o = (int)(O - sectors); if (o < 0 || o >= numsectors || par[o] != -2) continue;
            door = l->special && !strcmp(line_kind(l->special), "door");
            if (!door && ((S->ceilingheight < O->ceilingheight ? S->ceilingheight : O->ceilingheight) - (S->floorheight > O->floorheight ? S->floorheight : O->floorheight) < 56 * FRACUNIT || O->floorheight - S->floorheight > 24 * FRACUNIT)) continue;
            par[o] = (int)(l - lines); psec[o] = sc; q[qt++] = o; if (!vis[o]) { target = o; break; } } }
    if (target < 0) return 0;
    { int x = target; line_t *l; int mx, my; while (psec[x] != cs) x = psec[x]; l = &lines[par[x]];
      mx = (l->v1->x >> FRACBITS) / 2 + (l->v2->x >> FRACBITS) / 2; my = (l->v1->y >> FRACBITS) / 2 + (l->v2->y >> FRACBITS) / 2;
      *fa = rel(R_PointToAngle2(mo->x, mo->y, mx << FRACBITS, my << FRACBITS), mo->angle); *fd = P_AproxDistance((mx << FRACBITS) - mo->x, (my << FRACBITS) - mo->y) >> FRACBITS; *fdoor = l->special != 0; }
    return 1;
}
static char buf[6144];
static int ap(int n, const char *fmt, ...) {   /* append to buf; never runs past its end, whatever happens */
    va_list v; int r; if (n < 0 || n >= (int)sizeof buf - 1) return n; va_start(v, fmt); r = vsnprintf(buf + n, sizeof buf - n, fmt, v); va_end(v);
    if (r < 0) return n; return n + r < (int)sizeof buf - 1 ? n + r : (int)sizeof buf - 1; }
void re_state_tick(void) {
    player_t *p; mobj_t *mo; thinker_t *th; int n, i, k, nm = 0, ni = 0;
    if (!watching) return;
    if (++tick % 2) return;   /* about 17 reports a second */
    p = &players[consoleplayer]; mo = p->mo;
    n = ap(0, "{\"gs\":%d,\"menu\":%d,\"demo\":%d,\"map\":%d", (int)gamestate, menuactive ? 1 : 0, demoplayback ? 1 : 0, gamemap);
    if (gamestate != GS_LEVEL || !mo) { n = ap(n, "}"); js_state(buf); return; }
    n = ap(n, ",\"hp\":%d,\"ar\":%d,\"w\":%d,\"am\":%d,\"x\":%d,\"y\":%d,\"a\":%d,\"k\":%d,\"tk\":%d,\"dead\":%d",
        p->health, p->armorpoints, (int)p->readyweapon, weaponinfo[p->readyweapon].ammo < NUMAMMO ? p->ammo[weaponinfo[p->readyweapon].ammo] : 999,
        mo->x >> FRACBITS, mo->y >> FRACBITS, deg(mo->angle), p->killcount, totalkills, p->playerstate == PST_DEAD ? 1 : 0);
    n = ap(n, ",\"m\":[");   /* monsters in sight */
    for (th = thinkercap.next; th != &thinkercap && n < (int)sizeof buf - 400; th = th->next) {
        mobj_t *m; int dist;
        if (th->function.acp1 != (actionf_p1)P_MobjThinker) continue;
        m = (mobj_t *)th; if (m == mo) continue;
        dist = P_AproxDistance(m->x - mo->x, m->y - mo->y) >> FRACBITS;
        if ((m->flags & MF_COUNTKILL) && m->health > 0 && dist < 2400 && nm < 8 && P_CheckSight(mo, m)) {
            n = ap(n, "%s{\"t\":\"%s\",\"a\":%d,\"d\":%d,\"hp\":%d,\"at\":%d}", nm ? "," : "", mname(m->type), rel(R_PointToAngle2(mo->x, mo->y, m->x, m->y), mo->angle), dist, m->health, m->target == mo ? 1 : 0); nm++; }
    }
    n = ap(n, "],\"i\":["); ni = 0;
    for (th = thinkercap.next; th != &thinkercap && n < (int)sizeof buf - 300; th = th->next) {
        mobj_t *m; int dist;
        if (th->function.acp1 != (actionf_p1)P_MobjThinker) continue;
        m = (mobj_t *)th; if (!(m->flags & MF_SPECIAL)) continue;
        dist = P_AproxDistance(m->x - mo->x, m->y - mo->y) >> FRACBITS;
        if (dist < 900 && ni < 6 && P_CheckSight(mo, m)) { n = ap(n, "%s{\"t\":\"%s\",\"a\":%d,\"d\":%d}", ni ? "," : "", iname(m->type), rel(R_PointToAngle2(mo->x, mo->y, m->x, m->y), mo->angle), dist); ni++; }
    }
    n = ap(n, "],\"r\":[");   /* open distance at -120..120 degrees, 30 apart (positive = left) */
    for (k = -4; k <= 4; k++) n = ap(n, "%s%d", k > -4 ? "," : "", probe(mo, mo->angle + (angle_t)(k * (ANG90 / 3))));
    n = ap(n, "],\"s\":[");   /* the nearest doors, switches and exits */
    { int best[4] = { -1, -1, -1, -1 }, bd[4] = { 1 << 30, 1 << 30, 1 << 30, 1 << 30 }, j;
      for (i = 0; i < numlines; i++) { line_t *l = &lines[i]; int mx, my, d; if (!l->special || !(l->flags & ML_MAPPED)) continue; mx = (l->v1->x >> FRACBITS) / 2 + (l->v2->x >> FRACBITS) / 2; my = (l->v1->y >> FRACBITS) / 2 + (l->v2->y >> FRACBITS) / 2; d = P_AproxDistance((mx << FRACBITS) - mo->x, (my << FRACBITS) - mo->y) >> FRACBITS; if (d > 2000) continue;
        for (j = 0; j < 4; j++) if (d < bd[j]) { int q; for (q = 3; q > j; q--) { bd[q] = bd[q - 1]; best[q] = best[q - 1]; } bd[j] = d; best[j] = i; break; } }
      for (j = 0; j < 4 && best[j] >= 0; j++) { line_t *l = &lines[best[j]]; int mx = (l->v1->x >> FRACBITS) / 2 + (l->v2->x >> FRACBITS) / 2, my = (l->v1->y >> FRACBITS) / 2 + (l->v2->y >> FRACBITS) / 2;
        n = ap(n, "%s{\"k\":\"%s\",\"a\":%d,\"d\":%d,\"id\":%d}", j ? "," : "", line_kind(l->special), rel(R_PointToAngle2(mo->x, mo->y, mx << FRACBITS, my << FRACBITS), mo->angle), bd[j], best[j]); } }
    usable = 0; { fixed_t x2 = mo->x + (USERANGE >> FRACBITS) * finecosine[mo->angle >> ANGLETOFINESHIFT], y2 = mo->y + (USERANGE >> FRACBITS) * finesine[mo->angle >> ANGLETOFINESHIFT]; P_PathTraverse(mo->x, mo->y, x2, y2, PT_ADDLINES, use_trav); }
    { int fa, fd, fdoor; if (frontier(mo, &fa, &fd, &fdoor)) n = ap(n, "],\"f\":{\"a\":%d,\"d\":%d,\"door\":%d", fa, fd, fdoor) , n = ap(n, "}"); else n = ap(n, "]"); }
    n = ap(n, ",\"use\":%d,\"uk\":\"%s\"}", usable, usable ? line_kind(usable) : "");
    js_state(buf);
}
