/* タイトル画面とデモプレイ (アトラクトモード) */
#include "game.h"
#include "version.h"

static int title_cursor;
static int sound_sel = -1;        /* サウンドテストで選んだ曲 (-1=未使用) */

/* サウンドテストの曲名 (assets/music のファイル名順) */
static const char* const song_names[SONG_COUNT] = {
    "TITLE", "FACTORY", "GUARDIAN", "SKYWAY", "CORE",
    "OVERLORD", "CLEAR", "GAME OVER", "ENDING", "FOUNDRY", "HIGHWAY",
};
static u8 demo_count;              /* デモの回数 (ステージを交互にする) */
static u8 saved_easy, saved_hard;  /* デモ前に選ばれていた難易度 */

void title_enter(void) {
    if (game.demo) {
        /* デモから戻ったら選んでいた難易度を復元 */
        game.easy = saved_easy;
        game.hard = saved_hard;
    }
    game.demo = 0;
    game_set_state(GS_TITLE);
    REG_BGVOFS(BG_HUD) = 0;
    bg_dim = 0;
    dma3_copy32(PAL_BG, &theme_pals[0], 16);
    dma3_copy32(PAL_BG + BGPAL_MID * 16, &theme_mid_pals[0], 8);
    REG_DISPCNT = DCNT_MODE0 | DCNT_OBJ_1D | DCNT_BG0 | DCNT_BG2 | DCNT_BG3 | DCNT_OBJ;
    text_clear();
    cam_x = 0;
    cam_y = 0;
    title_cursor = 0;
    sound_sel = -1;
    music_play(SONG_TITLE);
}

/* ---- デモプレイ (アトラクトモード) ---- */
#define DEMO_IDLE 1200  /* タイトルで 20 秒放置で開始 */
#define DEMO_LEN  1500  /* 25 秒で終了 */
static u16 demo_jump;
static u16 demo_prev_ai;

/* デモ用の簡易 AI: 右へ走って斬り、穴や壁の手前で跳ぶ */
static u16 demo_keys(void) {
    u16 k = KEY_RIGHT;
    if ((game.frame % 14) < 2) k |= KEY_SLASH;
    int feet = FROM_FP(player.b.y) + player.b.h;
    int fx = FROM_FP(player.b.x) + player.b.w + 4;
    if (player.b.on_ground && !demo_jump) {
        int below = level_cell(fx >> 4, (feet + 2) >> 4);
        int wall = level_solid((fx + 2) >> 4, (feet - 4) >> 4) || level_solid((fx + 2) >> 4, (feet - 20) >> 4);
        if ((below != CELL_SOLID && below != CELL_ONEWAY) || wall) demo_jump = 22;
    }
    if (demo_jump) {
        demo_jump--;
        if (demo_jump < 21) k |= KEY_JUMP;
    }
    return k;
}

static void demo_start(void) {
    saved_easy = game.easy;
    saved_hard = game.hard;
    game.demo = 1;
    game.stage = (u8)(demo_count++ & 1); /* ステージ1 と 2 を交互に */
    game.lives = 1;
    game.score = 0;
    game.easy = 0;
    game.hard = 0;
    demo_jump = 0;
    game_set_state(GS_STAGE_INTRO);
}

/* デモ中の入力: 実際のボタンが押されたらデモを終えてタイトルへ。それ以外は AI の入力に置き換え */
void demo_input(void) {
    static u16 demo_prev;
    u16 real = key_cur;
    if (real & ~demo_prev & KEY_MASK) {
        key_cur = key_prev = 0;
        title_enter();
    } else if (game.state == GS_PLAY && game.state_t > DEMO_LEN) {
        title_enter();
    } else if ((game.state == GS_DEAD && game.state_t > 60) || game.state == GS_GAMEOVER || game.state == GS_CLEAR) {
        title_enter();
    } else {
        key_prev = demo_prev_ai;
        key_cur = demo_keys();
        demo_prev_ai = key_cur;
    }
    demo_prev = real;
    if (game.demo && (game.frame & 32)) text_put_center(2, "DEMO PLAY", BGPAL_HUD_Y);
    else if (game.demo) text_put_center(2, "         ", BGPAL_HUD);
}

/* 操作説明の行 (A/B 入れ替えに合わせて書き換える) */
static void title_draw_controls(void) {
    char buf[30] = "B:SLASH  A:JUMP  R:DASH";
    buf[0] = BTN_SLASH_CH;
    buf[9] = BTN_JUMP_CH;
    text_put_center(19, buf, BGPAL_HUD_C);
    text_put(0, 0, btn_swap ? "SELECT:A/B SWAP" : "SELECT:A/B     ", btn_swap ? BGPAL_HUD_Y : BGPAL_HUD);
}

void title_update(void) {
    u32 t = game.state_t;
    if (t > DEMO_IDLE && sound_sel < 0) { /* 試聴中はデモを始めない */
        demo_start();
        return;
    }
    REG_BGHOFS(BG_SKY) = (u16)(t >> 2);
    REG_BGVOFS(BG_SKY) = 96;
    REG_BGHOFS(BG_MID) = (u16)(t >> 1);
    REG_BGVOFS(BG_MID) = 96;
    if (t == 1) {
        text_clear();
        u16* m = SCREENBLOCK(SBB_HUD);
        for (int y = 0; y < 6; y++)
            for (int x = 0; x < 30; x++) m[(y + 1) * 32 + x] = logo_map[y * 30 + x];
        /*
         * 画面の行割り (30x20 文字):
         *   0 ビルド番号 / 1-6 ロゴ / 8 副題 / 10 難易度 / 11-12 ステージ選択と記録
         *   14 PRESS START / 16 ハイスコア / 17 サウンドテスト / 19 操作 (A/B 入れ替えに追従)
         */
        text_put(16, 0, "BUILD " GAME_VERSION, BGPAL_HUD);
        text_put_center(8, "- ROBOT BLADE ACTION -", BGPAL_HUD_C);
        if (save_hiscore) {
            text_put(1, 16, "HI", BGPAL_HUD_C);
            text_num(4, 16, save_hiscore, 7, BGPAL_HUD);
            text_put(12, 16, "CHAIN", BGPAL_HUD_C);
            text_num(18, 16, save_best_chain, 3, BGPAL_HUD);
            if (save_clear_diff) {
                /* クリアした難易度: CLR ENH (未クリアの難易度は -) */
                text_put(22, 16, "CLR", BGPAL_HUD_Y);
                for (int i = 0; i < 3; i++) {
                    int on = save_clear_diff & (1 << i);
                    char one[2] = {on ? "ENH"[i] : '-', 0};
                    text_put(26 + i, 16, one, on ? BGPAL_HUD_Y : BGPAL_HUD);
                }
            } else if (save_cleared) {
                text_put(22, 16, "* CLEAR", BGPAL_HUD_Y);
            }
        }
        title_draw_controls();
    }
    /* SELECT: A/B (ジャンプと斬り) の入れ替え。設定はセーブする */
    if (t > 1 && key_hit(KEY_SELECT)) {
        btn_swap = !btn_swap;
        save_settings();
        title_draw_controls();
        sfx_play(SFX_SELECT);
    }
    /* 難易度選択 (左右で切り替え) */
    if (key_hit(KEY_LEFT | KEY_RIGHT)) {
        /* 0=EASY 1=NORMAL 2=HARD: 左で易しく、右で難しく (端で折り返し) */
        int d = game.easy ? 0 : game.hard ? 2 : 1;
        d = (d + (key_hit(KEY_LEFT) ? 2 : 1)) % 3;
        game.easy = (u8)(d == 0);
        game.hard = (u8)(d == 2);
        sfx_play(SFX_SELECT);
    }
    /* ステージセレクト (到達済みステージまで, 上下で選択) */
    if (save_reached > 0 && key_hit(KEY_UP | KEY_DOWN)) {
        int n = save_reached + 1;
        title_cursor = (title_cursor + (key_hit(KEY_UP) ? 1 : n - 1)) % n;
        sfx_play(SFX_SELECT);
    }
    /* サウンドテスト (クリア後のおまけ, L/R で曲を選んで再生) */
    if (save_cleared && key_hit(KEY_L | KEY_R)) {
        if (sound_sel < 0) sound_sel = 0;
        else sound_sel = (sound_sel + (key_hit(KEY_R) ? 1 : SONG_COUNT - 1)) % SONG_COUNT;
        music_play(sound_sel);
        game.state_t = 2; /* 試聴中はデモを始めない */
        t = 2;
    }
    if (t > 1) {
        if (save_cleared) {
            char buf[24] = "L/R SOUND TEST         ";
            if (sound_sel >= 0) {
                const char* nm = song_names[sound_sel];
                buf[4] = 'B'; buf[5] = 'G'; buf[6] = 'M'; buf[7] = ' ';
                buf[8] = (char)('0' + (sound_sel + 1) / 10);
                buf[9] = (char)('0' + (sound_sel + 1) % 10);
                buf[10] = ' ';
                int i = 0;
                for (; nm[i] && i < 12; i++) buf[11 + i] = nm[i];
                for (; i < 12; i++) buf[11 + i] = ' ';
            }
            text_put(4, 17, buf, sound_sel >= 0 ? BGPAL_HUD_Y : BGPAL_HUD_C);
        }
        text_put_center(10, game.easy ? "<  EASY   >" : game.hard ? "<  HARD   >" : "<  NORMAL >",
                        game.easy ? BGPAL_HUD_C : game.hard ? BGPAL_HUD_Y : BGPAL_HUD);
        if (save_reached > 0 || save_rank[0] || save_best_time[0] || save_chips[0]) {
            /* 開始ステージと、そのステージの最高ランク */
            char buf[24] = "STAGE 1 ^v  RANK -";
            buf[6] = (char)('1' + title_cursor);
            if (!save_reached) buf[8] = buf[9] = ' ';
            if (save_rank[title_cursor]) buf[17] = "CBAS"[save_rank[title_cursor] - 1];
            text_put_center(11, buf, title_cursor ? BGPAL_HUD_Y : BGPAL_HUD);
            /* そのステージのベストタイムと集めたデータチップ: TIME 01:23  CHIP 2/3 */
            {
                const LevelDef* ld = &levels[title_cursor];
                int total = 0;
                for (int i = 0; i < ld->nobjs; i++) total += ld->objs[i].type == OBJ_CHIP;
                /* 20 文字を中央 (列 5-24) に: 左右の自機にかからない */
                text_put(5, 12, "TIME --:--", BGPAL_HUD_C);
                if (save_best_time[title_cursor]) text_time(10, 12, save_best_time[title_cursor], BGPAL_HUD);
                char cb[10] = "CHIP 0/0";
                cb[5] = (char)('0' + chip_count(save_chips[title_cursor]));
                cb[7] = (char)('0' + total);
                text_put(17, 12, cb, chip_count(save_chips[title_cursor]) >= total ? BGPAL_HUD_Y : BGPAL_HUD);
            }
        }
        text_put_center(14, (t >> 5) & 1 ? "PRESS START" : "           ", BGPAL_HUD_Y);
    }
    oam_begin();
    /* 左右の自機はメニュー (列 6-23) にかからない位置に置く */
    oam_put(SPR_PLAYER_IDLE0 + ((t >> 5) & 1), 4, 74, 0, chips_all_collected() ? OBJPAL_GOLD : OBJPAL_NORMAL, 0);
    oam_put(SPR_PLAYER_IDLE0 + ((t >> 5) & 1), 204, 74, 1, OBJPAL_GHOST, 0);
    if (t > 20 && key_hit(KEY_START | KEY_A)) {
        sfx_play(SFX_SELECT);
        game.stage = (u8)title_cursor;
        game.lives = START_LIVES;
        game.score = 0;
        game.next_extend = EXTEND_FIRST;
        game.run_chips = 0;
        save_settings(); /* 選んだ難易度を覚えておく */
        game.kills = 0;
        game.deaths = 0;
        game.chain_best = 0;
        game.total_time = 0;
        for (int i = 0; i < 5; i++) game.run_rank[i] = 0;
        game_set_state(GS_STAGE_INTRO);
    }
}
