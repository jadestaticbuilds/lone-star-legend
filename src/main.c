// LONE STAR LEGEND - an original western adventure for GBA.
// The town's Star Badge has been stolen by the Dust Bandit.
// Find the 3 Star Shards in the Wild Flats, face him, bring the star home.
// All art, names and code are original homebrew work.
#include "gba.h"
#include "../art/gfx.h"
#include "../art/map.h"

// Referenced so emulators detect the save hardware type.
static const char save_id[] __attribute__((used)) = "SRAM_V110";

// ------------------------------------------------------------------ rng
static u32 rng_state = 0x20261225;
static u32 rng(void) {
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}
static u32 rng_range(u32 n) { return rng() % n; }

// ------------------------------------------------------------------ input
static u16 keys_now, keys_prev;
static void keys_poll(void) {
    keys_prev = keys_now;
    keys_now = ~REG_KEYINPUT & 0x3FF;
}
static int key_hit(u16 k) { return (keys_now & k) && !(keys_prev & k); }
static int key_held(u16 k) { return keys_now & k; }

// ------------------------------------------------------------------ video
#define TEXT_MAP  ((u16*)0x0600F800)   // BG0 screenblock 31
#define WORLD_MAP ((u16*)0x0600C000)   // BG2 screenblocks 24-27
#define TILE_OBJ_BASE ((u32*)0x06010000)

#define OT_PLAYER 0     // 12 frames x 4 tiles = 48
#define OT_WEED   48    // 2 frames x 4 = 8
#define OT_CRIT   56    // 2 frames x 4 = 8
#define OT_BOSS   64    // 32x32 = 16
#define OT_LASSO  80    // 2 frames x 4 = 8
#define OT_SHARD  88    // 4
#define OT_HEART  92    // 3 variants x 4 = 12

#define PAL_PLAYER 0
#define PAL_SHERIFF 1
#define PAL_MA 2
#define PAL_WEED 3
#define PAL_CRIT 4
#define PAL_BOSS 5
#define PAL_ITEM 6
#define PAL_TEXT 7

static OAMEntry oam[128];
static void oam_hide_all(void) {
    for (int i = 0; i < 128; i++) { oam[i].attr0 = 0x0200; oam[i].attr1 = 0; oam[i].attr2 = 0; oam[i].fill = 0; }
}
static void oam_push(void) {
    u32* dst = MEM_OAM; u32* src = (u32*)oam;
    for (int i = 0; i < 256; i++) dst[i] = src[i];
}
static void sprite_p(int idx, int x, int y, int size, int tile, int pal, int hflip, int vflip) {
    oam[idx].attr0 = (y & 0xFF) | (0 << 13);
    oam[idx].attr1 = (x & 0x1FF) | (size << 14) | (hflip ? (1 << 12) : 0) | (vflip ? (1 << 13) : 0);
    oam[idx].attr2 = tile | (pal << 12);
    oam[idx].fill = 0;
}
static void sprite(int idx, int x, int y, int size, int tile, int pal, int hflip) {
    sprite_p(idx, x, y, size, tile, pal, hflip, 0);
}
// sprite sizes for square sprites: 0=8x8 1=16x16 2=32x32 3=64x64

// ------------------------------------------------------------------ text
static void text_clear(void) { cpu_fill16(TEXT_MAP, 139, 1024); }
static void tput(int x, int y, int tile) {
    if (x >= 0 && x < 32 && y >= 0 && y < 32) TEXT_MAP[y * 32 + x] = (u16)tile;
}
static void draw_char(int x, int y, char c) {
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c < 32 || c > 95) c = ' ';
    tput(x, y, c - 32);
}
static void draw_str(int x, int y, const char* s) {
    while (*s) { draw_char(x, y, *s); x++; s++; }
}
static void draw_int(int x, int y, int v) {
    char buf[8]; int n = 0;
    if (v == 0) { draw_char(x, y, '0'); return; }
    while (v > 0) { buf[n++] = '0' + (v % 10); v /= 10; }
    for (int i = n - 1; i >= 0; i--) draw_char(x++, y, buf[i]);
}
static void draw_box(int x, int y, int w, int h) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int t = 128;
            if (j == 0 && i == 0) t = 133; else if (j == 0 && i == w - 1) t = 134;
            else if (j == h - 1 && i == 0) t = 135; else if (j == h - 1 && i == w - 1) t = 136;
            else if (j == 0) t = 129; else if (j == h - 1) t = 130;
            else if (i == 0) t = 131; else if (i == w - 1) t = 132;
            tput(x + i, y + j, t);
        }
}
static void show_msg(const char* a, const char* b, const char* c) {
    draw_box(0, 13, 30, 7);
    if (a) draw_str(2, 14, a);
    if (b) draw_str(2, 16, b);
    if (c) draw_str(2, 18, c);
}

// ------------------------------------------------------------------ game data
enum { DIR_DOWN, DIR_UP, DIR_LEFT, DIR_RIGHT };
enum { ST_TITLE, ST_INTRO, ST_WORLD, ST_MSG, ST_PAUSE, ST_DEAD, ST_WIN };
static int game_state = ST_TITLE;
static int gframe = 0;

#define SPAWN_X (8 * 8)
#define SPAWN_Y (16 * 8)
static int pl_x = SPAWN_X, pl_y = SPAWN_Y;   // pixel pos, top-left of 16x16 sprite
static int pl_dir = DIR_DOWN;
static int pl_frame = 0, pl_anim = 0;
static int pl_hp = 6;                        // half-hearts, max 6 = 3 hearts
static int pl_iframes = 0;
static int cam_x = 0, cam_y = 0;
static int lasso_timer = 0, lasso_dir = DIR_DOWN;
static u32 swing_id = 0;

typedef struct { int tx, ty, pal; const char* line1; const char* line2; } NPC;
static const NPC NPCS[2] = {
    { 10, 11, PAL_SHERIFF, "MORNIN'. NAME'S SHERIFF RYE.", "THE DUST BANDIT TOOK OUR STAR." },
    { 13, 17, PAL_MA,      "OH, A LASSO! YOU'LL NEED IT.", "HEARTS FIX YOU RIGHT UP, HON." },
};
typedef struct { int tx, ty; const char* line1; const char* line2; } Sign;
static const Sign SIGNS[2] = {
    { 7, 13,  "STARLIGHT TOWN", "POP. 43. MIND THE HORSES." },
    { 15, 13, "EAST: THE WILD FLATS.", "SHARDS GLOW WHERE THEY FELL." },
};

static const int SHARD_POS[3][2] = { {22, 5}, {20, 25}, {33, 21} };
static int shard_taken[3] = { 0, 0, 0 };
static int shards = 0;
static int boss_defeated = 0;

enum { EN_WEED, EN_CRIT };
typedef struct {
    int x, y, vx, vy, hp, alive, type, timer;
    u32 last_swing;
    int state, state_t, cvx, cvy;   // boss AI
} Enemy;
static Enemy enemies[5];
static Enemy boss;
static int boss_spawned = 0;
static int wild_visited = 0;
static const struct { u8 type, tx, ty; s8 vx, vy; } SPAWNS[5] = {
    { EN_WEED, 24, 10,  1,  1 },
    { EN_WEED, 30, 17, -1,  1 },
    { EN_WEED, 26, 27,  1, -1 },
    { EN_CRIT, 28,  7,  0,  0 },
    { EN_CRIT, 24, 21,  0,  0 },
};
static void reset_enemies(void) {
    for (int i = 0; i < 5; i++) {
        enemies[i].x = SPAWNS[i].tx * 8; enemies[i].y = SPAWNS[i].ty * 8;
        enemies[i].vx = SPAWNS[i].vx; enemies[i].vy = SPAWNS[i].vy;
        enemies[i].type = SPAWNS[i].type;
        enemies[i].hp = SPAWNS[i].type == EN_WEED ? 1 : 2;
        enemies[i].alive = 1; enemies[i].timer = (int)rng_range(60);
        enemies[i].last_swing = 0;
    }
}

typedef struct { int x, y, active, timer; } Pickup;
static Pickup pickups[2];

// ------------------------------------------------------------------ save (SRAM, magic "LSL1")
// [0..3] magic, [4] shard mask, [5] boss defeated, [6] player tile x,
// [7] player tile y, [8] checksum
static void save_game(void) {
    u8 mask = 0;
    for (int i = 0; i < 3; i++) if (shard_taken[i]) mask |= (1 << i);
    MEM_SRAM[0] = 'L'; MEM_SRAM[1] = 'S'; MEM_SRAM[2] = 'L'; MEM_SRAM[3] = '1';
    MEM_SRAM[4] = mask;
    MEM_SRAM[5] = boss_defeated ? 1 : 0;
    MEM_SRAM[6] = (u8)(pl_x / 8);
    MEM_SRAM[7] = (u8)(pl_y / 8);
    MEM_SRAM[8] = (u8)((mask + MEM_SRAM[5] + MEM_SRAM[6] + MEM_SRAM[7]) ^ 0xA5);
}
static int save_peek(void) {
    if (MEM_SRAM[0] != 'L' || MEM_SRAM[1] != 'S' || MEM_SRAM[2] != 'L' || MEM_SRAM[3] != '1')
        return 0;
    u8 want = (u8)((MEM_SRAM[4] + MEM_SRAM[5] + MEM_SRAM[6] + MEM_SRAM[7]) ^ 0xA5);
    return MEM_SRAM[8] == want;
}
static int tile_at(int tx, int ty);
static int load_game(void) {
    if (!save_peek()) return 0;
    u8 mask = MEM_SRAM[4];
    shards = 0;
    for (int i = 0; i < 3; i++) { shard_taken[i] = (mask >> i) & 1; if (shard_taken[i]) shards++; }
    boss_defeated = MEM_SRAM[5] ? 1 : 0;
    int tx = MEM_SRAM[6], ty = MEM_SRAM[7];
    if (tx >= MAP_W || ty >= MAP_H || tile_solid[tile_at(tx, ty)]) { tx = 8; ty = 16; }
    pl_x = tx * 8; pl_y = ty * 8;
    pl_hp = 6; pl_iframes = 0;
    boss_spawned = 0;
    reset_enemies();
    return 1;
}
static void new_game(void) {
    for (int i = 0; i < 3; i++) shard_taken[i] = 0;
    shards = 0; boss_defeated = 0; boss_spawned = 0;
    pl_x = SPAWN_X; pl_y = SPAWN_Y; pl_dir = DIR_DOWN;
    pl_hp = 6; pl_iframes = 0;
    reset_enemies();
}

// ------------------------------------------------------------------ world helpers
static int tile_at(int tx, int ty) {
    if (tx < 0 || ty < 0 || tx >= MAP_W || ty >= MAP_H) return 25;  // cactus = solid
    return game_map[ty * MAP_W + tx];
}
static int npc_at_tile(int tx, int ty) {
    for (int i = 0; i < 2; i++) if (NPCS[i].tx == tx && NPCS[i].ty == ty) return i;
    return -1;
}
// collision box: feet of a 16x16 sprite at (x,y)
static int box_solid(int x, int y) {
    int x0 = x + 3, x1 = x + 12, y0 = y + 10, y1 = y + 15;
    int tx0 = x0 / 8, tx1 = x1 / 8, ty0 = y0 / 8, ty1 = y1 / 8;
    for (int ty = ty0; ty <= ty1; ty++)
        for (int tx = tx0; tx <= tx1; tx++) {
            if (tile_solid[tile_at(tx, ty)]) return 1;
            if (npc_at_tile(tx, ty) >= 0) return 1;
        }
    return 0;
}
static int rects_overlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
    return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
}
static void build_world_map(void) {
    for (int y = 0; y < MAP_H; y++)
        for (int x = 0; x < MAP_W; x++) {
            u16* base = WORLD_MAP + (x >= 32 ? 1024 : 0) + (y >= 32 ? 2048 : 0);
            base[(y % 32) * 32 + (x % 32)] = game_map[y * MAP_W + x] | (1 << 12);
        }
}
static void update_camera(void) {
    cam_x = pl_x + 8 - 120;
    cam_y = pl_y + 8 - 80;
    if (cam_x < 0) cam_x = 0;
    if (cam_y < 0) cam_y = 0;
    if (cam_x > MAP_W * 8 - 240) cam_x = MAP_W * 8 - 240;
    if (cam_y > MAP_H * 8 - 160) cam_y = MAP_H * 8 - 160;
    REG_BG2HOFS = cam_x;
    REG_BG2VOFS = cam_y;
}

// ------------------------------------------------------------------ video setup
static void enter_world_video(void) {
    REG_DISPCNT = 0;
    cpu_copy16(MEM_BG_PAL + 0, text_pal, 16);
    MEM_BG_PAL[0] = 0x1084;  // dark backdrop behind text layer
    cpu_copy16(MEM_BG_PAL + 16, bg_pal, 16);
    cpu_copy16(MEM_OBJ_PAL + PAL_PLAYER * 16, player_pal, 16);
    cpu_copy16(MEM_OBJ_PAL + PAL_SHERIFF * 16, sheriff_pal, 16);
    cpu_copy16(MEM_OBJ_PAL + PAL_MA * 16, ma_pal, 16);
    cpu_copy16(MEM_OBJ_PAL + PAL_WEED * 16, weed_pal, 16);
    cpu_copy16(MEM_OBJ_PAL + PAL_CRIT * 16, crit_pal, 16);
    cpu_copy16(MEM_OBJ_PAL + PAL_BOSS * 16, boss_pal, 16);
    cpu_copy16(MEM_OBJ_PAL + PAL_ITEM * 16, item_pal, 16);
    cpu_copy16(MEM_OBJ_PAL + PAL_TEXT * 16, text_pal, 16);
    dma_copy32((void*)0x06000000, font_tiles, sizeof(font_tiles) / 4);        // CB0
    dma_copy32((void*)0x06008000, ow_tiles, sizeof(ow_tiles) / 4);            // CB2
    dma_copy32((void*)0x06010000, sprite_tiles, sizeof(sprite_tiles) / 4);    // OBJ
    build_world_map();
    text_clear();
    REG_BG0CNT = BGCNT(0, 31, 0, 0);
    REG_BG2CNT = BGCNT(2, 24, 1, 1);
    REG_DISPCNT = DCNT_MODE0 | DCNT_BG0 | DCNT_BG2 | DCNT_OBJ | DCNT_OBJ_1D;
}
static void title_video(void) {
    REG_DISPCNT = 0;
    dma_copy32((void*)0x06000000, title_bitmap, sizeof(title_bitmap) / 4);
    u32* obj = TILE_OBJ_BASE;
    for (int w = 0; w < (int)(sizeof(font_obj_tiles) / 4); w++) obj[512 * 8 + w] = font_obj_tiles[w];
    cpu_copy16(MEM_OBJ_PAL + PAL_TEXT * 16, text_pal, 16);
    cpu_copy16(MEM_OBJ_PAL + PAL_ITEM * 16, item_pal, 16);
    oam_hide_all();
    REG_DISPCNT = DCNT_MODE3 | DCNT_BG2 | DCNT_OBJ | DCNT_OBJ_1D;
}
// draw a string with 8x8 OBJ font sprites on the title screen; returns next idx
static int title_str(int idx, int x, int y, const char* s) {
    while (*s && idx < 120) {
        char c = *s;
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c < 32 || c > 95) c = ' ';
        sprite(idx++, x, y, 0, 512 + (c - 32), PAL_TEXT, 0);
        x += 8; s++;
    }
    return idx;
}

// ------------------------------------------------------------------ messages / dialogue
static const char* msg_l1; static const char* msg_l2; static const char* msg_l3;
static void set_msg(const char* a, const char* b, const char* c) {
    msg_l1 = a; msg_l2 = b; msg_l3 = c;
    game_state = ST_MSG;
}
// tile just past the player's feet box in the facing direction
static void faced_tile(int* tx, int* ty) {
    int fx, fy;
    if (pl_dir == DIR_DOWN)       { fx = pl_x + 8;  fy = pl_y + 16; }
    else if (pl_dir == DIR_UP)    { fx = pl_x + 8;  fy = pl_y + 9; }
    else if (pl_dir == DIR_LEFT)  { fx = pl_x + 2;  fy = pl_y + 12; }
    else                          { fx = pl_x + 13; fy = pl_y + 12; }
    *tx = fx / 8; *ty = fy / 8;
}
static int faced_interactable(void) {
    int tx, ty;
    faced_tile(&tx, &ty);
    if (npc_at_tile(tx, ty) >= 0) return 1;
    for (int i = 0; i < 2; i++)
        if (SIGNS[i].tx == tx && SIGNS[i].ty == ty) return 1;
    return 0;
}
static void try_interact(void) {
    int tx, ty;
    faced_tile(&tx, &ty);
    int n = npc_at_tile(tx, ty);
    if (n >= 0) { set_msg(NPCS[n].line1, NPCS[n].line2, 0); return; }
    for (int i = 0; i < 2; i++)
        if (SIGNS[i].tx == tx && SIGNS[i].ty == ty) { set_msg(SIGNS[i].line1, SIGNS[i].line2, 0); return; }
}

// ------------------------------------------------------------------ combat
static void lasso_rect(int* x, int* y, int* w, int* h) {
    *w = 12; *h = 12;
    if (lasso_dir == DIR_DOWN)       { *x = pl_x + 2;  *y = pl_y + 14; }
    else if (lasso_dir == DIR_UP)    { *x = pl_x + 2;  *y = pl_y - 10; }
    else if (lasso_dir == DIR_LEFT)  { *x = pl_x - 10; *y = pl_y + 2; }
    else                             { *x = pl_x + 14; *y = pl_y + 2; }
}
static void hurt_player(int from_x, int from_y) {
    if (pl_iframes > 0) return;
    pl_hp -= 1;
    pl_iframes = 60;
    int dx = (pl_x + 8) - from_x, dy = (pl_y + 8) - from_y;
    int nx = pl_x, ny = pl_y;
    if (dx >= 0) nx += 8; else nx -= 8;
    if (!box_solid(nx, pl_y)) pl_x = nx;
    if (dy >= 0) ny += 8; else ny -= 8;
    if (!box_solid(pl_x, ny)) pl_y = ny;
    if (pl_hp <= 0) { pl_hp = 0; game_state = ST_DEAD; }
}
static void enemy_move(Enemy* e, int nx, int ny, int big);
static void drop_heart(int x, int y) {
    for (int i = 0; i < 2; i++)
        if (!pickups[i].active) {
            pickups[i].active = 1; pickups[i].x = x; pickups[i].y = y; pickups[i].timer = 600;
            return;
        }
}
static void hit_enemy(Enemy* e, int is_boss) {
    e->hp -= 1;
    e->last_swing = swing_id;
    int cx = is_boss ? e->x + 16 : e->x + 8;
    int cy = is_boss ? e->y + 16 : e->y + 8;
    int dx = cx - (pl_x + 8), dy = cy - (pl_y + 8);
    int step = is_boss ? 3 : 6;
    int kx = dx >= 0 ? step : -step, ky = dy >= 0 ? step : -step;
    enemy_move(e, e->x + kx, e->y, is_boss);   // slide along obstacles, never embed
    enemy_move(e, e->x, e->y + ky, is_boss);
    if (e->hp <= 0) {
        e->alive = 0;
        if (is_boss) {
            boss_defeated = 1;
            save_game();
            game_state = ST_WIN;
        } else if (rng_range(100) < 40) {
            drop_heart(e->x, e->y);
        }
    }
}
static void lasso_update(void) {
    if (lasso_timer > 0) {
        lasso_timer--;
        if (lasso_timer >= 6) {  // active frames of the swing
            int hx, hy, hw, hh;
            lasso_rect(&hx, &hy, &hw, &hh);
            for (int i = 0; i < 5; i++) {
                Enemy* e = &enemies[i];
                if (e->alive && e->last_swing != swing_id &&
                    rects_overlap(hx, hy, hw, hh, e->x + 2, e->y + 2, 12, 12))
                    hit_enemy(e, 0);
            }
            if (boss_spawned && boss.alive && boss.last_swing != swing_id &&
                rects_overlap(hx, hy, hw, hh, boss.x + 4, boss.y + 4, 24, 24))
                hit_enemy(&boss, 1);
        }
    }
}

// ------------------------------------------------------------------ enemy AI
static void enemy_move(Enemy* e, int nx, int ny, int big) {
    // axis separated, tile collision on the feet/body box
    int bx = big ? 6 : 3, by = big ? 20 : 10, bw = big ? 20 : 10, bh = big ? 10 : 6;
    int x0 = nx + bx, x1 = nx + bx + bw - 1, y0 = ny + by, y1 = ny + by + bh - 1;
    int solid = 0;
    for (int ty = y0 / 8; ty <= y1 / 8 && !solid; ty++)
        for (int tx = x0 / 8; tx <= x1 / 8; tx++)
            if (tile_solid[tile_at(tx, ty)]) solid = 1;
    if (!solid) { e->x = nx; e->y = ny; }
}
static void update_enemies(void) {
    for (int i = 0; i < 5; i++) {
        Enemy* e = &enemies[i];
        if (!e->alive) continue;
        e->timer++;
        if (e->type == EN_WEED) {
            int nx = e->x + e->vx, ny = e->y + e->vy;
            int oldx = e->x, oldy = e->y;
            enemy_move(e, nx, e->y, 0);
            if (e->x == oldx) e->vx = -e->vx;
            enemy_move(e, e->x, ny, 0);
            if (e->y == oldy) e->vy = -e->vy;
            if (e->x < 17 * 8) { e->x = 17 * 8; e->vx = 1; }
            if (e->x > MAP_W * 8 - 16) { e->x = MAP_W * 8 - 16; e->vx = -1; }
            if (e->y < 8) { e->y = 8; e->vy = 1; }
            if (e->y > MAP_H * 8 - 24) { e->y = MAP_H * 8 - 24; e->vy = -1; }
        } else {
            if ((e->timer & 1) == 0) {
                int dx = pl_x - e->x, dy = pl_y - e->y;
                int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
                if (adx < 60 && ady < 60) {
                    int nx = e->x, ny = e->y;
                    if (adx > 2) nx += dx > 0 ? 1 : -1;
                    if (ady > 2) ny += dy > 0 ? 1 : -1;
                    enemy_move(e, nx, ny, 0);
                } else if (e->timer % 90 == 0) {
                    int d = (int)rng_range(4);
                    int nx = e->x + (d == 0 ? 6 : d == 1 ? -6 : 0);
                    int ny = e->y + (d == 2 ? 6 : d == 3 ? -6 : 0);
                    enemy_move(e, nx, ny, 0);
                }
            }
        }
        if (rects_overlap(pl_x + 2, pl_y + 4, 12, 12, e->x + 2, e->y + 2, 12, 12))
            hurt_player(e->x + 8, e->y + 8);
    }
    // boss
    if (boss_spawned && boss.alive) {
        Enemy* b = &boss;
        b->timer++;
        b->state_t++;
        if (b->state == 0) {           // telegraph, then charge
            if (b->state_t >= 45) {
                int dx = pl_x - b->x, dy = pl_y - b->y;
                int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
                b->cvx = dx > 4 ? 2 : dx < -4 ? -2 : 0;
                b->cvy = dy > 4 ? 2 : dy < -4 ? -2 : 0;
                if (adx > ady * 2) b->cvy = 0;
                if (ady > adx * 2) b->cvx = 0;
                if (b->cvx == 0 && b->cvy == 0) b->cvx = 2;
                b->state = 1; b->state_t = 0;
            }
        } else if (b->state == 1) {    // charging
            int ox = b->x, oy = b->y;
            enemy_move(b, b->x + b->cvx, b->y + b->cvy, 1);
            if ((b->x == ox && b->y == oy) || b->state_t > 55) { b->state = 2; b->state_t = 0; }
        } else {                        // resting
            if (b->state_t >= 50) { b->state = 0; b->state_t = 0; }
        }
        if (rects_overlap(pl_x + 2, pl_y + 4, 12, 12, b->x + 5, b->y + 8, 22, 20))
            hurt_player(b->x + 16, b->y + 16);
    }
}
static void maybe_spawn_boss(void) {
    if (shards >= 3 && !boss_defeated && !boss_spawned) {
        boss.x = 35 * 8 - 8; boss.y = 5 * 8 - 8;
        boss.hp = 8; boss.alive = 1; boss.timer = 0;
        boss.state = 0; boss.state_t = 0; boss.last_swing = 0;
        boss_spawned = 1;
        set_msg("A SHADOW FALLS ON THE OLD", "CORRAL. THE DUST BANDIT", "RIDES AT LAST!");
    }
}

// ------------------------------------------------------------------ world update
static void update_world(void) {
    // movement
    int moving = 0;
    int nx = pl_x, ny = pl_y;
    if (key_held(KEY_LEFT))       { pl_dir = DIR_LEFT;  nx -= 1; moving = 1; }
    else if (key_held(KEY_RIGHT)) { pl_dir = DIR_RIGHT; nx += 1; moving = 1; }
    else if (key_held(KEY_UP))    { pl_dir = DIR_UP;    ny -= 1; moving = 1; }
    else if (key_held(KEY_DOWN))  { pl_dir = DIR_DOWN;  ny += 1; moving = 1; }
    if (moving) {
        if (!box_solid(nx, pl_y)) pl_x = nx;
        if (!box_solid(pl_x, ny)) pl_y = ny;
        if (++pl_anim >= 8) { pl_anim = 0; pl_frame = (pl_frame + 1) % 3; }
    } else {
        pl_frame = 0; pl_anim = 0;
    }
    if (pl_iframes > 0) pl_iframes--;
    // actions
    if (key_hit(KEY_A)) {
        if (faced_interactable()) { try_interact(); return; }
        if (lasso_timer == 0) {
            lasso_timer = 10; lasso_dir = pl_dir; swing_id++;
        }
    }
    if (key_hit(KEY_B)) try_interact();
    if (key_hit(KEY_START)) { game_state = ST_PAUSE; return; }
    lasso_update();
    if (game_state != ST_WORLD) return;  // a lasso hit may have ended the game
    update_enemies();
    if (game_state != ST_WORLD) return;  // player may have died
    // pickups
    for (int i = 0; i < 2; i++) {
        if (!pickups[i].active) continue;
        if (--pickups[i].timer <= 0) { pickups[i].active = 0; continue; }
        if (rects_overlap(pl_x + 2, pl_y + 4, 12, 12, pickups[i].x + 2, pickups[i].y + 2, 12, 12)) {
            pickups[i].active = 0;
            pl_hp += 2; if (pl_hp > 6) pl_hp = 6;
        }
    }
    // shards
    for (int i = 0; i < 3; i++) {
        if (shard_taken[i]) continue;
        int sx = SHARD_POS[i][0] * 8 + 4, sy = SHARD_POS[i][1] * 8 + 4;
        int dx = (pl_x + 8) - sx, dy = (pl_y + 8) - sy;
        if (dx * dx + dy * dy < 100) {
            shard_taken[i] = 1; shards++;
            save_game();
            if (shards >= 3) {
                maybe_spawn_boss();
            } else {
                static char buf[24] = "GOT A STAR SHARD! 0/3";
                buf[18] = '0' + shards;
                set_msg(buf, "THE BADGE DRAWS NEARER.", 0);
            }
            return;
        }
    }
    maybe_spawn_boss();
    // wild resets when the player returns to town
    if (pl_x >= 17 * 8) wild_visited = 1;
    else if (wild_visited) {
        wild_visited = 0;
        reset_enemies();
        if (boss_spawned && boss.alive) boss.hp = 8;
    }
}

// ------------------------------------------------------------------ world draw
static void draw_world(void) {
    update_camera();
    oam_hide_all();
    int idx = 0;
    // player (flicker while invincible)
    if (!(pl_iframes > 0 && ((pl_iframes >> 1) & 1))) {
        int frame = pl_dir * 3 + pl_frame;
        sprite(idx++, pl_x - cam_x, pl_y - cam_y - 2, 1, OT_PLAYER + frame * 4, PAL_PLAYER, 0);
    }
    // lasso
    if (lasso_timer > 0) {
        int lx = pl_x, ly = pl_y, hf = 0, vf = 0;
        if (lasso_dir == DIR_DOWN)       { lx = pl_x;      ly = pl_y + 12; }
        else if (lasso_dir == DIR_UP)    { lx = pl_x;      ly = pl_y - 12; vf = 1; }
        else if (lasso_dir == DIR_LEFT)  { lx = pl_x - 12; ly = pl_y + 2;  hf = 1; }
        else                             { lx = pl_x + 12; ly = pl_y + 2; }
        int fr = lasso_timer > 5 ? 0 : 1;
        sprite_p(idx++, lx - cam_x, ly - cam_y, 1, OT_LASSO + fr * 4, PAL_ITEM, hf, vf);
    }
    // NPCs
    for (int i = 0; i < 2; i++) {
        int sx = NPCS[i].tx * 8 - cam_x - 4;
        int sy = NPCS[i].ty * 8 - cam_y - 6;
        if (sx >= -16 && sx <= 240 && sy >= -16 && sy <= 160)
            sprite(idx++, sx, sy, 1, OT_PLAYER + 0, NPCS[i].pal, 0);
    }
    // enemies
    int eframe = (gframe >> 3) & 1;
    for (int i = 0; i < 5; i++) {
        Enemy* e = &enemies[i];
        if (!e->alive) continue;
        int sx = e->x - cam_x, sy = e->y - cam_y;
        if (sx < -16 || sx > 240 || sy < -16 || sy > 160) continue;
        if (e->type == EN_WEED)
            sprite(idx++, sx, sy, 1, OT_WEED + eframe * 4, PAL_WEED, 0);
        else
            sprite(idx++, sx, sy, 1, OT_CRIT + eframe * 4, PAL_CRIT, pl_x < e->x ? 1 : 0);
    }
    // boss
    if (boss_spawned && boss.alive) {
        int sx = boss.x - cam_x, sy = boss.y - cam_y;
        int shake = (boss.state == 0 && boss.state_t > 30) ? ((gframe & 2) ? 1 : -1) : 0;
        if (sx >= -32 && sx <= 240 && sy >= -32 && sy <= 160)
            sprite(idx++, sx + shake, sy, 2, OT_BOSS, PAL_BOSS, pl_x < boss.x ? 1 : 0);
    }
    // shards
    for (int i = 0; i < 3; i++) {
        if (shard_taken[i]) continue;
        int sx = SHARD_POS[i][0] * 8 - 4 - cam_x;
        int sy = SHARD_POS[i][1] * 8 - 4 - cam_y + ((gframe >> 4) & 1 ? -1 : 0);
        if (sx >= -16 && sx <= 240 && sy >= -16 && sy <= 160)
            sprite(idx++, sx, sy, 1, OT_SHARD, PAL_ITEM, 0);
    }
    // heart pickups
    for (int i = 0; i < 2; i++) {
        if (!pickups[i].active) continue;
        if (pickups[i].timer < 120 && (gframe & 4)) continue;  // expiring blink
        int sx = pickups[i].x - cam_x, sy = pickups[i].y - cam_y;
        if (sx >= -16 && sx <= 240 && sy >= -16 && sy <= 160)
            sprite(idx++, sx, sy, 1, OT_HEART, PAL_ITEM, 0);
    }
    // HUD hearts (fixed high OAM slots so menus can hide world sprites only)
    for (int i = 0; i < 3; i++) {
        int v = pl_hp >= 2 * i + 2 ? 0 : pl_hp == 2 * i + 1 ? 1 : 2;
        sprite(120 + i, 4 + i * 18, 4, 1, OT_HEART + v * 4, PAL_ITEM, 0);
    }
}
static void hide_world_sprites(void) {
    for (int i = 0; i < 120; i++) oam[i].attr0 = 0x0200;
}

// ------------------------------------------------------------------ intro
static const char* INTRO_PAGES[3][3] = {
    { "STARLIGHT TOWN, 1887.", "OUR STAR BADGE HUNG PROUD", "OVER THE SHERIFF'S DOOR." },
    { "LAST NIGHT THE DUST BANDIT", "SWIPED IT AND RODE EAST,", "SCATTERING ITS SHARDS." },
    { "FIND THE 3 STAR SHARDS IN", "THE WILD FLATS. FACE HIM.", "BRING THE STAR HOME." },
};
static int intro_page = 0;

// ------------------------------------------------------------------ title
static int title_sel = 0;
static void update_title(void) {
    int has_save = save_peek();
    oam_hide_all();
    int idx = 0;
    if (has_save) {
        if (key_hit(KEY_UP) || key_hit(KEY_DOWN)) title_sel ^= 1;
        idx = title_str(idx, 88, 104, "CONTINUE");
        idx = title_str(idx, 88, 120, "NEW GAME");
        idx = title_str(idx, 78, title_sel == 0 ? 104 : 120, ">");
        if (key_hit(KEY_A) || key_hit(KEY_START)) {
            if (title_sel == 0 && load_game()) {
                enter_world_video();
                game_state = ST_WORLD;
            } else {
                new_game();
                enter_world_video();
                intro_page = 0;
                game_state = ST_INTRO;
            }
        }
    } else {
        if ((gframe >> 4) & 1) idx = title_str(idx, 76, 110, "PRESS START");
        if (key_hit(KEY_A) || key_hit(KEY_START)) {
            new_game();
            enter_world_video();
            intro_page = 0;
            game_state = ST_INTRO;
        }
    }
}

// ------------------------------------------------------------------ main
int main(void) {
    oam_hide_all();
    oam_push();
    title_video();
    int dead_timer = 0;
    while (1) {
        vblank_wait();
        keys_poll();
        gframe++;
        switch (game_state) {
        case ST_TITLE:
            update_title();
            break;
        case ST_INTRO:
            draw_world();
            hide_world_sprites();
            show_msg(INTRO_PAGES[intro_page][0], INTRO_PAGES[intro_page][1], INTRO_PAGES[intro_page][2]);
            if (key_hit(KEY_A) || key_hit(KEY_B) || key_hit(KEY_START)) {
                intro_page++;
                if (intro_page >= 3) { text_clear(); game_state = ST_WORLD; }
            }
            break;
        case ST_WORLD:
            update_world();
            if (game_state == ST_WORLD || game_state == ST_MSG || game_state == ST_DEAD)
                draw_world();
            if (game_state == ST_DEAD) dead_timer = 0;
            break;
        case ST_MSG:
            draw_world();
            hide_world_sprites();
            show_msg(msg_l1, msg_l2, msg_l3);
            if (key_hit(KEY_A) || key_hit(KEY_B) || key_hit(KEY_START)) {
                text_clear();
                game_state = ST_WORLD;
            }
            break;
        case ST_PAUSE:
            draw_world();
            hide_world_sprites();
            draw_box(5, 4, 20, 11);
            draw_str(11, 5, "PAUSED");
            draw_str(7, 7, "STAR SHARDS:");
            draw_int(20, 7, shards);
            draw_str(21, 7, "/3");
            draw_str(7, 9, "A: LASSO");
            draw_str(7, 10, "B: TALK / READ");
            draw_str(7, 12, "START: RESUME");
            if (key_hit(KEY_START)) { text_clear(); game_state = ST_WORLD; }
            break;
        case ST_DEAD:
            draw_world();
            show_msg("THE DUST SETTLES OVER YOU...", "YOU WAKE BACK IN TOWN.", 0);
            if (++dead_timer > 110) {
                dead_timer = 0;
                pl_x = SPAWN_X; pl_y = SPAWN_Y; pl_dir = DIR_DOWN;
                pl_hp = 6; pl_iframes = 90;
                reset_enemies();
                text_clear();
                game_state = ST_WORLD;
            }
            break;
        case ST_WIN:
            oam_hide_all();
            text_clear();
            draw_box(2, 5, 26, 10);
            draw_str(5, 7, "THE STAR SHINES AGAIN!");
            draw_str(4, 9, "THE BADGE IS WHOLE, AND");
            draw_str(4, 10, "STARLIGHT TOWN IS SAFE.");
            draw_str(5, 12, "THANKS, PARTNER.");
            draw_str(8, 14, "PRESS START");
            sprite(0, 52, 40, 1, OT_SHARD, PAL_ITEM, 0);
            sprite(1, 172, 40, 1, OT_SHARD, PAL_ITEM, 0);
            if (key_hit(KEY_START) || key_hit(KEY_A)) {
                title_sel = 0;
                title_video();
                game_state = ST_TITLE;
            }
            break;
        }
        oam_push();
    }
    return 0;
}
