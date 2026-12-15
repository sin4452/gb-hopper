#include <gb/gb.h>
#include <rand.h>
#include <stdint.h>

#define FP_SHIFT 4
#define SCREEN_W 160
#define SCREEN_H 144
#define PLAYER_W 8
#define PLAYER_H 8
#define PLAT_W   24
#define MAX_PLATS 8

#define GRAVITY    2
#define JUMP_VEL  -54
#define MOVE_SPEED 24

// 1ジャンプで確実に届く縦間隔（px）
#define MIN_PLAT_GAP 16
#define MAX_PLAT_GAP 27

#define SAVE_ADDR  ((SaveBlock *)0xA000)
#define SAVE_MAGIC 0x4850

typedef struct {
    uint16_t magic;
    uint16_t record;
    uint16_t play_count;
    uint16_t play_seconds;
} SaveBlock;

typedef struct {
    int16_t x;
    int16_t y;
    int8_t vx;
    uint8_t type; // 0: 通常, 1: 移動, 2: 1回で消える足場
    uint8_t active;
} Platform;

typedef struct {
    uint16_t freq_reg;
    uint8_t  dur;
} BgmNote;

// 0: 空白, 1: プレイヤー, 2..4: 通常足場, 5..7: 移動足場, 8..10: 壊れる足場
const uint8_t spr_tiles[] = {
    0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
    0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
    // 1: Hopperキャラ
    0x3C,0x3C, 0x7E,0x42, 0xFF,0xA5, 0xFF,0x81,
    0xFF,0xBD, 0x7E,0x42, 0x3C,0x3C, 0x66,0x66,
    // 2..4: 通常足場
    0x7F,0x7F, 0xFF,0x80, 0xFF,0x80, 0x7F,0x7F,
    0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
    0xFF,0xFF, 0xFF,0x00, 0xFF,0x00, 0xFF,0xFF,
    0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
    0xFE,0xFE, 0xFF,0x01, 0xFF,0x01, 0xFE,0xFE,
    0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
    // 5..7: 移動足場
    0x7F,0x00, 0xD5,0x7F, 0xAB,0x7F, 0x7F,0x00,
    0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
    0xFF,0x00, 0x55,0xFF, 0xAA,0xFF, 0xFF,0x00,
    0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
    0xFE,0x00, 0x57,0xFE, 0xAB,0xFE, 0xFE,0x00,
    0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
    // 8..10: 1回足場
    0x7F,0x00, 0x80,0x7F, 0x7F,0x00, 0x00,0x00,
    0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
    0xFF,0x00, 0x00,0xFF, 0xFF,0x00, 0x00,0x00,
    0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
    0xFE,0x00, 0x01,0xFE, 0xFE,0x00, 0x00,0x00,
    0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
};

// 背景フォント（0: 空白, 1..10: 0-9, 11..36: A-Z, 37:!, 38:-, 39::, 40:>）
const uint8_t bkg_font[] = {
    // 0: 空白
    0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
    0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
    // 1..10 (数字 0..9)
    0x3C,0x3C, 0x66,0x66, 0x6E,0x6E, 0x76,0x76, 0x66,0x66, 0x66,0x66, 0x3C,0x3C, 0x00,0x00,
    0x18,0x18, 0x38,0x38, 0x18,0x18, 0x18,0x18, 0x18,0x18, 0x18,0x18, 0x7E,0x7E, 0x00,0x00,
    0x3C,0x3C, 0x66,0x66, 0x06,0x06, 0x1C,0x1C, 0x30,0x30, 0x60,0x60, 0x7E,0x7E, 0x00,0x00,
    0x3C,0x3C, 0x66,0x66, 0x06,0x06, 0x1C,0x1C, 0x06,0x06, 0x66,0x66, 0x3C,0x3C, 0x00,0x00,
    0x0C,0x0C, 0x1C,0x1C, 0x3C,0x3C, 0x6C,0x6C, 0x7E,0x7E, 0x0C,0x0C, 0x0C,0x0C, 0x00,0x00,
    0x7E,0x7E, 0x60,0x60, 0x7C,0x7C, 0x06,0x06, 0x06,0x06, 0x66,0x66, 0x3C,0x3C, 0x00,0x00,
    0x3C,0x3C, 0x60,0x60, 0x7C,0x7C, 0x66,0x66, 0x66,0x66, 0x66,0x66, 0x3C,0x3C, 0x00,0x00,
    0x7E,0x7E, 0x66,0x66, 0x06,0x06, 0x0C,0x0C, 0x18,0x18, 0x18,0x18, 0x18,0x18, 0x00,0x00,
    0x3C,0x3C, 0x66,0x66, 0x66,0x66, 0x3C,0x3C, 0x66,0x66, 0x66,0x66, 0x3C,0x3C, 0x00,0x00,
    0x3C,0x3C, 0x66,0x66, 0x66,0x66, 0x3E,0x3E, 0x06,0x06, 0x66,0x66, 0x3C,0x3C, 0x00,0x00,
    // 11:A, 12:B, 13:C, 14:D, 15:E, 16:F, 17:G, 18:H, 19:I, 20:J, 21:K, 22:L, 23:M
    0x18,0x18, 0x3C,0x3C, 0x66,0x66, 0x7E,0x7E, 0x66,0x66, 0x66,0x66, 0x66,0x66, 0x00,0x00,
    0x7C,0x7C, 0x66,0x66, 0x66,0x66, 0x7C,0x7C, 0x66,0x66, 0x66,0x66, 0x7C,0x7C, 0x00,0x00,
    0x3C,0x3C, 0x66,0x66, 0x60,0x60, 0x60,0x60, 0x60,0x60, 0x66,0x66, 0x3C,0x3C, 0x00,0x00,
    0x78,0x78, 0x6C,0x6C, 0x66,0x66, 0x66,0x66, 0x66,0x66, 0x6C,0x6C, 0x78,0x78, 0x00,0x00,
    0x7E,0x7E, 0x60,0x60, 0x60,0x60, 0x7C,0x7C, 0x60,0x60, 0x60,0x60, 0x7E,0x7E, 0x00,0x00,
    0x7E,0x7E, 0x60,0x60, 0x60,0x60, 0x7C,0x7C, 0x60,0x60, 0x60,0x60, 0x60,0x60, 0x00,0x00,
    0x3C,0x3C, 0x66,0x66, 0x60,0x60, 0x6E,0x6E, 0x66,0x66, 0x66,0x66, 0x3E,0x3E, 0x00,0x00,
    0x66,0x66, 0x66,0x66, 0x66,0x66, 0x7E,0x7E, 0x66,0x66, 0x66,0x66, 0x66,0x66, 0x00,0x00,
    0x3C,0x3C, 0x18,0x18, 0x18,0x18, 0x18,0x18, 0x18,0x18, 0x18,0x18, 0x3C,0x3C, 0x00,0x00,
    0x1E,0x1E, 0x0C,0x0C, 0x0C,0x0C, 0x0C,0x0C, 0x6C,0x6C, 0x6C,0x6C, 0x38,0x38, 0x00,0x00,
    0x66,0x66, 0x6C,0x6C, 0x78,0x78, 0x70,0x70, 0x78,0x78, 0x6C,0x6C, 0x66,0x66, 0x00,0x00,
    0x60,0x60, 0x60,0x60, 0x60,0x60, 0x60,0x60, 0x60,0x60, 0x60,0x60, 0x7E,0x7E, 0x00,0x00,
    0x63,0x63, 0x77,0x77, 0x7F,0x7F, 0x6B,0x6B, 0x63,0x63, 0x63,0x63, 0x63,0x63, 0x00,0x00,
    // 24:N, 25:O, 26:P, 27:Q, 28:R, 29:S, 30:T, 31:U, 32:V, 33:W, 34:X, 35:Y, 36:Z
    0x66,0x66, 0x76,0x76, 0x7E,0x7E, 0x7E,0x7E, 0x6E,0x6E, 0x66,0x66, 0x66,0x66, 0x00,0x00,
    0x3C,0x3C, 0x66,0x66, 0x66,0x66, 0x66,0x66, 0x66,0x66, 0x66,0x66, 0x3C,0x3C, 0x00,0x00,
    0x7C,0x7C, 0x66,0x66, 0x66,0x66, 0x7C,0x7C, 0x60,0x60, 0x60,0x60, 0x60,0x60, 0x00,0x00,
    0x3C,0x3C, 0x66,0x66, 0x66,0x66, 0x66,0x66, 0x6A,0x6A, 0x6C,0x6C, 0x36,0x36, 0x00,0x00,
    0x7C,0x7C, 0x66,0x66, 0x66,0x66, 0x7C,0x7C, 0x6C,0x6C, 0x66,0x66, 0x66,0x66, 0x00,0x00,
    0x3C,0x3C, 0x66,0x66, 0x60,0x60, 0x3C,0x3C, 0x06,0x06, 0x66,0x66, 0x3C,0x3C, 0x00,0x00,
    0x7E,0x7E, 0x18,0x18, 0x18,0x18, 0x18,0x18, 0x18,0x18, 0x18,0x18, 0x18,0x18, 0x00,0x00,
    0x66,0x66, 0x66,0x66, 0x66,0x66, 0x66,0x66, 0x66,0x66, 0x66,0x66, 0x3C,0x3C, 0x00,0x00,
    0x66,0x66, 0x66,0x66, 0x66,0x66, 0x66,0x66, 0x66,0x66, 0x3C,0x3C, 0x18,0x18, 0x00,0x00,
    0x63,0x63, 0x63,0x63, 0x63,0x63, 0x6B,0x6B, 0x7F,0x7F, 0x77,0x77, 0x63,0x63, 0x00,0x00,
    0x66,0x66, 0x66,0x66, 0x3C,0x3C, 0x18,0x18, 0x3C,0x3C, 0x66,0x66, 0x66,0x66, 0x00,0x00,
    0x66,0x66, 0x66,0x66, 0x3C,0x3C, 0x18,0x18, 0x18,0x18, 0x18,0x18, 0x18,0x18, 0x00,0x00,
    0x7E,0x7E, 0x06,0x06, 0x0C,0x0C, 0x18,0x18, 0x30,0x30, 0x60,0x60, 0x7E,0x7E, 0x00,0x00,
    // 37:!, 38:-, 39::, 40:>
    0x18,0x18, 0x18,0x18, 0x18,0x18, 0x18,0x18, 0x18,0x18, 0x00,0x00, 0x18,0x18, 0x00,0x00,
    0x00,0x00, 0x00,0x00, 0x00,0x00, 0x7E,0x7E, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
    0x00,0x00, 0x18,0x18, 0x18,0x18, 0x00,0x00, 0x18,0x18, 0x18,0x18, 0x00,0x00, 0x00,0x00,
    0x00,0x00, 0x30,0x30, 0x18,0x18, 0x0C,0x0C, 0x18,0x18, 0x30,0x30, 0x00,0x00, 0x00,0x00,
};

// ゲームボーイ音源周波数レジスタ値（2048 - 131072 / Hz）
#define N_C4   1546 // 261.63Hz
#define N_D4   1602 // 293.66Hz
#define N_Eb4  1627 // 311.13Hz
#define N_F4   1673 // 349.23Hz
#define N_G4   1714 // 392.00Hz
#define N_Ab4  1732 // 415.30Hz
#define N_Bb4  1767 // 466.16Hz
#define N_B4   1783 // 493.88Hz
#define N_C5   1798 // 523.25Hz
#define N_D5   1825 // 587.33Hz
#define N_Eb5  1837 // 622.25Hz
#define N_F5   1860 // 698.46Hz
#define N_G5   1881 // 783.99Hz
#define N_Ab5  1890 // 830.61Hz
#define N_REST 0

// チップチューン版「冬」第1楽章（速い16分音符刻み＋跳躍フレーズ風アレンジ）
static const BgmNote winter_chiptune_bgm[] = {
    // 1. 速い刻み＆駆け上がりイントロ
    {N_C5,  4}, {N_C5,  4}, {N_D5,  4}, {N_Eb5, 4},
    {N_C5,  4}, {N_D5,  4}, {N_Eb5, 4}, {N_F5,  4},
    {N_G5,  4}, {N_F5,  4}, {N_Eb5, 4}, {N_D5,  4},
    {N_Eb5, 4}, {N_D5,  4}, {N_C5,  4}, {N_B4,  4},

    // 2. Cマイナー疾走モチーフ（急降下＆反復）
    {N_C5,  4}, {N_G4,  4}, {N_Eb4, 4}, {N_C4,  4},
    {N_C5,  4}, {N_G4,  4}, {N_Eb4, 4}, {N_C4,  4},
    {N_B4,  4}, {N_G4,  4}, {N_D4,  4}, {N_B4,  4},
    {N_C5,  4}, {N_G4,  4}, {N_Eb4, 4}, {N_C4,  4},

    // 3. 上昇〜高音へ突き抜けるフレーズ
    {N_Eb5, 4}, {N_C5,  4}, {N_G4,  4}, {N_Eb4, 4},
    {N_F5,  4}, {N_D5,  4}, {N_Bb4, 4}, {N_F4,  4},
    {N_G5,  4}, {N_Eb5, 4}, {N_C5,  4}, {N_G4,  4},
    {N_Ab5, 4}, {N_G5,  4}, {N_F5,  4}, {N_D5,  4},

    // 4. 刻み〜クライマックス〜ループ繋ぎ
    {N_Eb5, 4}, {N_Eb5, 4}, {N_D5,  4}, {N_D5,  4},
    {N_C5,  4}, {N_C5,  4}, {N_B4,  4}, {N_G4,  4},
    {N_C5,  8}, {N_G4,  4}, {N_C5,  4},
    {N_D5,  8}, {N_B4,  4}, {N_D5,  4},
    {N_Eb5, 4}, {N_D5,  4}, {N_C5,  4}, {N_B4,  4},
    {N_C5,  12},{N_REST,4},
};

#define WINTER_BGM_LEN (sizeof(winter_chiptune_bgm) / sizeof(winter_chiptune_bgm[0]))

SaveBlock save_data;
Platform plats[MAX_PLATS];
int16_t px, py, vy;
uint16_t score, level;
uint8_t sound_enabled = 1;
uint8_t frame_tick = 0;

uint8_t bgm_idx = 0;
uint8_t bgm_timer = 0;

uint8_t char_to_tile(char c) {
    if (c >= '0' && c <= '9') return (uint8_t)(c - '0' + 1);
    if (c >= 'A' && c <= 'Z') return (uint8_t)(c - 'A' + 11);
    if (c >= 'a' && c <= 'z') return (uint8_t)(c - 'a' + 11);
    if (c == '!') return 37;
    if (c == '-') return 38;
    if (c == ':') return 39;
    if (c == '>') return 40;
    return 0;
}

void print_text(uint8_t x, uint8_t y, const char *s) {
    uint8_t buf[20];
    uint8_t len = 0;
    while (s[len] && len < 20) {
        buf[len] = char_to_tile(s[len]);
        len++;
    }
    if (len > 0) set_bkg_tiles(x, y, len, 1, buf);
}

void print_u16(uint8_t x, uint8_t y, uint16_t v) {
    uint8_t buf[5];
    for (int8_t i = 4; i >= 0; i--) {
        buf[i] = (v % 10) + 1;
        v /= 10;
    }
    set_bkg_tiles(x, y, 5, 1, buf);
}

void clear_screen(void) {
    uint8_t row[20];
    for (uint8_t i = 0; i < 20; i++) row[i] = 0;
    for (uint8_t y = 0; y < 18; y++) set_bkg_tiles(0, y, 20, 1, row);
}

void hide_all_sprites(void) {
    for (uint8_t i = 0; i < 40; i++) move_sprite(i, 0, 0);
}

void init_palette(void) {
    BGP_REG  = 0x1B;
    OBP0_REG = 0x1B;
}

void init_sound(void) {
    NR52_REG = 0x80;
    NR50_REG = 0x77;
    NR51_REG = 0xFF;
    NR21_REG = 0x80;
    NR22_REG = 0x51;
}

void silence_bgm(void) {
    NR22_REG = 0x00;
    NR24_REG = 0x00;
}

void reset_bgm(void) {
    bgm_idx = 0;
    bgm_timer = 0;
}

void update_bgm(void) {
    if (!sound_enabled) {
        silence_bgm();
        return;
    }
    if (bgm_timer > 0) {
        bgm_timer--;
        return;
    }
    const BgmNote *n = &winter_chiptune_bgm[bgm_idx];
    if (n->freq_reg == N_REST) {
        NR22_REG = 0x00;
    } else {
        // 50%矩形波＋速い減衰でチップチューンらしい輪郭を出す
        NR21_REG = 0x80;
        NR22_REG = 0x51;
        NR23_REG = (uint8_t)(n->freq_reg & 0xFF);
        NR24_REG = (uint8_t)(0x80 | ((n->freq_reg >> 8) & 0x07));
    }
    bgm_timer = n->dur;
    bgm_idx++;
    if (bgm_idx >= WINTER_BGM_LEN) {
        bgm_idx = 0;
    }
}

void sfx_jump(void) {
    if (!sound_enabled) return;
    NR10_REG = 0x16;
    NR11_REG = 0x40;
    NR12_REG = 0xF3;
    NR13_REG = 0x00;
    NR14_REG = 0x86;
}

void sfx_break(void) {
    if (!sound_enabled) return;
    NR41_REG = 0x10;
    NR42_REG = 0xA2;
    NR43_REG = 0x32;
    NR44_REG = 0x80;
}

void sfx_gameover(void) {
    if (!sound_enabled) return;
    silence_bgm();
    NR10_REG = 0x79;
    NR11_REG = 0x80;
    NR12_REG = 0xF7;
    NR13_REG = 0x20;
    NR14_REG = 0x84;
}

void load_save(void) {
    ENABLE_RAM;
    if (SAVE_ADDR->magic == SAVE_MAGIC) {
        save_data.magic = SAVE_ADDR->magic;
        save_data.record = SAVE_ADDR->record;
        save_data.play_count = SAVE_ADDR->play_count;
        save_data.play_seconds = SAVE_ADDR->play_seconds;
    } else {
        save_data.magic = SAVE_MAGIC;
        save_data.record = 0;
        save_data.play_count = 0;
        save_data.play_seconds = 0;
        *SAVE_ADDR = save_data;
    }
    DISABLE_RAM;
}

void write_save(void) {
    ENABLE_RAM;
    *SAVE_ADDR = save_data;
    DISABLE_RAM;
}

int16_t get_highest_plat_y(void) {
    int16_t min_y = SCREEN_H;
    for (uint8_t i = 0; i < MAX_PLATS; i++) {
        if (plats[i].active && plats[i].y < min_y) {
            min_y = plats[i].y;
        }
    }
    return min_y;
}

uint8_t has_recent_breakable(void) {
    for (uint8_t i = 0; i < MAX_PLATS; i++) {
        if (plats[i].active && plats[i].type == 2 && plats[i].y < 40) {
            return 1;
        }
    }
    return 0;
}

void spawn_platform(uint8_t idx, int16_t y_pos) {
    (void)y_pos;

    int16_t top_y = get_highest_plat_y();
    uint8_t gap_span = (uint8_t)(MAX_PLAT_GAP - MIN_PLAT_GAP + 1);
    int16_t gap = (int16_t)(MIN_PLAT_GAP + ((uint16_t)rand() % gap_span));
    int16_t next_y = top_y - gap;
    if (next_y > SCREEN_H - 16) {
        next_y = SCREEN_H - 16;
    }

    plats[idx].x = (int16_t)((uint16_t)rand() % (uint16_t)(SCREEN_W - PLAT_W));
    plats[idx].y = next_y;
    plats[idx].active = 1;
    plats[idx].type = 0;
    plats[idx].vx = 0;

    uint8_t r = (uint8_t)rand() & 15;

    if (score >= 1600 && !has_recent_breakable() && r < 2) {
        plats[idx].type = 2;
    } else if (score >= 800 && r < 5) {
        plats[idx].type = 1;
        plats[idx].vx = (((uint8_t)rand() & 1) ? 1 : -1);
    }
}

void init_run(void) {
    clear_screen();
    score = 0;
    level = 1;
    reset_bgm();

    save_data.play_count++;
    write_save();

    px = (SCREEN_W / 2 - 4) << FP_SHIFT;
    py = (SCREEN_H - 32) << FP_SHIFT;
    vy = JUMP_VEL;

    plats[0].x = SCREEN_W / 2 - PLAT_W / 2;
    plats[0].y = SCREEN_H - 16;
    plats[0].vx = 0;
    plats[0].type = 0;
    plats[0].active = 1;

    for (uint8_t i = 1; i < MAX_PLATS; i++) {
        plats[i].active = 0;
        plats[i].y = plats[i - 1].y;
    }
    for (uint8_t i = 1; i < MAX_PLATS; i++) {
        spawn_platform(i, 0);
    }

    print_text(0, 0, "S:");
    print_u16(2, 0, score);
    print_text(13, 0, "L:");
    print_u16(15, 0, level);
}

void update_sprites(void) {
    move_sprite(0, (px >> FP_SHIFT) + 8, (py >> FP_SHIFT) + 16);

    for (uint8_t i = 0; i < MAX_PLATS; i++) {
        uint8_t base = 1 + i * 3;
        if (!plats[i].active) {
            for (uint8_t j = 0; j < 3; j++) move_sprite(base + j, 0, 0);
            continue;
        }
        uint8_t t_start = 2;
        if (plats[i].type == 1) t_start = 5;
        else if (plats[i].type == 2) t_start = 8;

        uint8_t sx = (uint8_t)plats[i].x + 8;
        uint8_t sy = (uint8_t)plats[i].y + 16;
        for (uint8_t j = 0; j < 3; j++) {
            set_sprite_tile(base + j, t_start + j);
            move_sprite(base + j, sx + j * 8, sy);
        }
    }
}

uint8_t title_menu(void) {
    uint8_t sel = 0;
    uint8_t prev_keys = joypad();
    uint16_t seed = 0;
    silence_bgm();

    while (1) {
        seed++;
        clear_screen();
        hide_all_sprites();

        print_text(4, 2, "- HOPPER -");
        print_text(3, 4, "VER 0.22 BY OBON");

        print_text(5, 8,  sel == 0 ? ">START GAME" : " START GAME");
        print_text(5, 10, sel == 1 ? ">RECORD"     : " RECORD");
        print_text(5, 12, sel == 2 ? ">CREDIT"     : " CREDIT");

        print_text(1, 15, sound_enabled ? "SEL:SOUND ON" : "SEL:SOUND OFF");
        print_u16(15, 15, save_data.record);

        while (1) {
            seed++;
            uint8_t keys = joypad();
            uint8_t pressed = keys & ~prev_keys;
            prev_keys = keys;

            if (pressed & J_UP) {
                sel = (sel == 0) ? 2 : (uint8_t)(sel - 1);
                break;
            }
            if (pressed & J_DOWN) {
                sel = (sel == 2) ? 0 : (uint8_t)(sel + 1);
                break;
            }
            if (pressed & J_SELECT) {
                sound_enabled = !sound_enabled;
                break;
            }
            if (pressed & (J_A | J_START)) {
                initrand(seed);
                sfx_jump();
                if (sel == 0) return 1;

                clear_screen();
                if (sel == 1) {
                    print_text(3, 3, "BEST RECORD");
                    print_u16(7, 5, save_data.record);
                    print_text(2, 8, "PLAY COUNT");
                    print_u16(14, 8, save_data.play_count);
                    print_text(2, 10, "PLAY TIME");
                    print_u16(14, 10, save_data.play_seconds);
                } else {
                    print_text(3, 4, "HOPPER V0.22");
                    print_text(3, 6, "NOV 2017 OBON");
                    print_text(2, 9, "GB PORT GBDK2020");
                }
                print_text(4, 15, "PRESS A/START");
                while (1) {
                    uint8_t k2 = joypad();
                    uint8_t p2 = k2 & ~prev_keys;
                    prev_keys = k2;
                    if (p2 & (J_A | J_START | J_B)) {
                        prev_keys = joypad();
                        break;
                    }
                    wait_vbl_done();
                }
                break;
            }
            wait_vbl_done();
        }
    }
}

void pause_loop(void) {
    uint8_t prev = joypad();
    silence_bgm();
    print_text(7, 8, "PAUSE");
    while (1) {
        uint8_t k = joypad();
        uint8_t p = k & ~prev;
        prev = k;
        if (p & J_SELECT) {
            sound_enabled = !sound_enabled;
        }
        if (p & (J_START | J_A)) {
            print_text(7, 8, "     ");
            break;
        }
        wait_vbl_done();
    }
}

void gameover_screen(uint8_t is_new_record) {
    sfx_gameover();
    write_save();

    print_text(5, 7, "GAME OVER");
    if (is_new_record) {
        print_text(4, 9, "NEW RECORD!");
    }
    print_text(3, 12, "PRESS A/START");

    uint8_t prev = joypad();
    for (uint8_t i = 0; i < 25; i++) wait_vbl_done();
    while (1) {
        uint8_t k = joypad();
        uint8_t p = k & ~prev;
        prev = k;
        if (p & (J_A | J_START)) {
            sfx_jump();
            break;
        }
        wait_vbl_done();
    }
}

void main(void) {
    init_sound();
    init_palette();
    load_save();

    set_bkg_data(0, 41, bkg_font);
    set_sprite_data(0, 11, spr_tiles);
    set_sprite_tile(0, 1);

    SHOW_BKG;
    SHOW_SPRITES;
    DISPLAY_ON;

    while (1) {
        title_menu();
        init_run();

        uint8_t prev_keys = joypad();
        uint8_t new_rec = 0;

        while (1) {
            uint8_t keys = joypad();
            uint8_t pressed = keys & ~prev_keys;
            prev_keys = keys;

            if (pressed & J_SELECT) {
                sound_enabled = !sound_enabled;
            }
            if (pressed & J_START) {
                pause_loop();
                prev_keys = joypad();
            }

            update_bgm();

            frame_tick++;
            if (frame_tick >= 60) {
                frame_tick = 0;
                save_data.play_seconds++;
            }

            if (keys & J_LEFT)  px -= MOVE_SPEED;
            if (keys & J_RIGHT) px += MOVE_SPEED;
            if (px < -(4 << FP_SHIFT)) px += (SCREEN_W << FP_SHIFT);
            if (px >= ((SCREEN_W - 4) << FP_SHIFT)) px -= (SCREEN_W << FP_SHIFT);

            vy += GRAVITY;
            py += vy;

            int16_t spx = px >> FP_SHIFT;
            int16_t spy = py >> FP_SHIFT;

            for (uint8_t i = 0; i < MAX_PLATS; i++) {
                if (!plats[i].active) continue;

                if (plats[i].type == 1) {
                    plats[i].x += plats[i].vx;
                    if (plats[i].x <= 0 || plats[i].x >= SCREEN_W - PLAT_W) {
                        plats[i].vx = -plats[i].vx;
                    }
                }

                if (vy > 0) {
                    int16_t foot = spy + PLAYER_H;
                    int16_t prev_foot = ((py - vy) >> FP_SHIFT) + PLAYER_H;
                    if (prev_foot <= plats[i].y + 2 && foot >= plats[i].y &&
                        spx + PLAYER_W - 2 >= plats[i].x &&
                        spx + 2 <= plats[i].x + PLAT_W) {
                        py = (plats[i].y - PLAYER_H) << FP_SHIFT;
                        vy = JUMP_VEL;
                        sfx_jump();
                        if (plats[i].type == 2) {
                            plats[i].active = 0;
                            sfx_break();
                        }
                    }
                }
            }

            if (spy < SCREEN_H / 2) {
                int16_t diff = (SCREEN_H / 2) - spy;
                py = (SCREEN_H / 2) << FP_SHIFT;
                score += diff;
                if (score > save_data.record) {
                    save_data.record = score;
                    new_rec = 1;
                }
                uint8_t next_lvl = (uint8_t)(1 + (score / 800));
                if (next_lvl != level) {
                    level = next_lvl;
                    print_u16(15, 0, level);
                }
                print_u16(2, 0, score);

                for (uint8_t i = 0; i < MAX_PLATS; i++) {
                    plats[i].y += diff;
                    if (plats[i].y >= SCREEN_H) {
                        plats[i].active = 0;
                    }
                }
                for (uint8_t i = 0; i < MAX_PLATS; i++) {
                    if (!plats[i].active) {
                        spawn_platform(i, 0);
                    }
                }
            }

            if ((py >> FP_SHIFT) > SCREEN_H) {
                gameover_screen(new_rec);
                break;
            }

            update_sprites();
            wait_vbl_done();
        }
    }
}
