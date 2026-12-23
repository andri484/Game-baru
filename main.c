#include <tonc.h>

// Ukuran layar GBA Mode 3
#define SCREEN_W 240
#define SCREEN_H 160

// Warna 15-bit BGR (Format GBA)
#define CLR_BG      RGB15(2, 3, 8)     // Biru tua gelap
#define CLR_PLAYER  RGB15(6, 26, 31)   // Biru muda (Cyan)
#define CLR_STAR    RGB15(31, 28, 4)   // Kuning cerah
#define CLR_DANGER  RGB15(31, 6, 6)    // Merah bahaya
#define CLR_LIFE    RGB15(10, 31, 10)  // Hijau nyawa
#define CLR_TEXT    RGB15(31, 31, 31)  // Putih

// Generator angka acak sederhana (LCG)
static u32 seed = 12345;
int rand_range(int min, int max) {
    seed = seed * 1664525 + 1013904223;
    return min + ((seed >> 16) % (max - min + 1));
}

// Menggambar kotak warna solid langsung ke VRAM Mode 3
void draw_rect(int x, int y, int w, int h, u16 color) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0) return;

    for (int row = 0; row < h; row++) {
        u16 *dst = &vid_mem[(y + row) * SCREEN_W + x];
        for (int col = 0; col < w; col++) {
            dst[col] = color;
        }
    }
}

// Cek tabrakan antar dua kotak (AABB)
int check_hit(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
    return (ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by);
}

int main(void) {
    // Aktifkan Mode 3 (Bitmap 240x160 16-bit) dan Background 2
    REG_DISPCNT = DCNT_MODE3 | DCNT_BG2;

    // Variabel pemain
    int px = 104, py = 140;
    int pw = 32, ph = 8;
    int speed = 3;

    // Variabel objek jatuh (bintang & meteor merah)
    int star_x = 120, star_y = 10, star_size = 8, star_vy = 2;
    int bad_x = 60, bad_y = -40, bad_size = 10, bad_vy = 2;

    // Status permainan
    int score = 0;
    int lives = 3;
    int game_over = 0;
    int frame_count = 0;

    // Bersihkan layar awal
    draw_rect(0, 0, SCREEN_W, SCREEN_H, CLR_BG);

    while (1) {
        vid_vsync(); // Sinkronisasi 60 FPS agar tidak flickering
        key_poll();  // Baca input tombol GBA
        frame_count++;

        // --- LAYAR GAME OVER ---
        if (game_over) {
            // Gambar kotak merah di tengah tanda Game Over
            draw_rect(60, 55, 120, 50, CLR_DANGER);
            draw_rect(64, 59, 112, 42, CLR_BG);

            // Tekan START untuk mengulang
            if (key_hit(KEY_START)) {
                px = 104;
                score = 0;
                lives = 3;
                star_y = 10;
                bad_y = -40;
                star_vy = 2;
                bad_vy = 2;
                game_over = 0;
                seed += frame_count;
                draw_rect(0, 0, SCREEN_W, SCREEN_H, CLR_BG);
            }
            continue;
        }

        // --- 1. HAPUS POSISI LAMA (ERASE) ---
        draw_rect(px, py, pw, ph, CLR_BG);
        draw_rect(star_x, star_y, star_size, star_size, CLR_BG);
        draw_rect(bad_x, bad_y, bad_size, bad_size, CLR_BG);
        draw_rect(0, 0, SCREEN_W, 14, CLR_BG); // Area HUD atas

        // --- 2. UPDATE LOGIKA & KONTROL ---
        // Gerak kiri & kanan (tahan B untuk dash lebih cepat)
        int current_speed = key_is_down(KEY_B) ? speed + 2 : speed;
        if (key_is_down(KEY_LEFT))  px -= current_speed;
        if (key_is_down(KEY_RIGHT)) px += current_speed;

        // Batasi pemain agar tidak keluar layar
        if (px < 2) px = 2;
        if (px > SCREEN_W - pw - 2) px = SCREEN_W - pw - 2;

        // Gerakkan bintang & meteor ke bawah
        star_y += star_vy;
        bad_y += bad_vy;

        // Jika bintang tertangkap pemain
        if (check_hit(px, py, pw, ph, star_x, star_y, star_size, star_size)) {
            score++;
            star_y = 16;
            star_x = rand_range(10, SCREEN_W - 18);
            // Naikkan kecepatan tiap kelipatan 5 poin
            if (score % 5 == 0 && star_vy < 5) {
                star_vy++;
                bad_vy++;
            }
        }
        // Jika bintang jatuh melewati bawah layar
        else if (star_y > SCREEN_H) {
            lives--;
            star_y = 16;
            star_x = rand_range(10, SCREEN_W - 18);
        }

        // Jika meteor merah mengenai pemain
        if (check_hit(px, py, pw, ph, bad_x, bad_y, bad_size, bad_size)) {
            lives--;
            bad_y = -20;
            bad_x = rand_range(10, SCREEN_W - 20);
        }
        // Jika meteor lewat bawah layar
        else if (bad_y > SCREEN_H) {
            bad_y = -20;
            bad_x = rand_range(10, SCREEN_W - 20);
        }

        // Cek kondisi kalah
        if (lives <= 0) {
            lives = 0;
            game_over = 1;
        }

        // --- 3. GAMBAR ULANG POSISI BARU (DRAW) ---
        // Gambar indikator nyawa (kotak hijau di kiri atas)
        for (int i = 0; i < lives; i++) {
            draw_rect(6 + (i * 12), 4, 8, 6, CLR_LIFE);
        }

        // Gambar bar skor (kotak kuning memanjang di kanan atas)
        int score_bar = score * 3;
        if (score_bar > 150) score_bar = 150;
        draw_rect(80, 4, score_bar, 6, CLR_STAR);

        // Gambar pemain, bintang, dan meteor
        draw_rect(px, py, pw, ph, CLR_PLAYER);
        draw_rect(star_x, star_y, star_size, star_size, CLR_STAR);
        draw_rect(bad_x, bad_y, bad_size, bad_size, CLR_DANGER);
    }

    return 0;
}
