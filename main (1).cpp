/* =========================================================================
   FLAPPY ARCADE ADVANCED - main.cpp
   Sebuah game bergaya Flappy Bird dengan banyak fitur arcade modern:
   - Sistem nyawa (3 nyawa + invincibility)
   - Sistem level (kesulitan meningkat setiap 20 skor)
   - 8 jenis rintangan tambahan (selain pipa)
   - 6 jenis power up
   - Sistem coin
   - Sistem misi acak
   - Sistem combo
   - Background dinamis (pagi/siang/senja/malam + hujan/badai)
   - Animasi (sayap, awan, rumput, daun, matahari, partikel)
   - Boss stage setiap level 5
   - Achievement
   - Statistik game over
   Dibuat menggunakan FreeGLUT + OpenGL Primitive murni (tanpa gambar/file
   tambahan). Semua objek digambar menggunakan glBegin/glEnd primitif.
   ========================================================================= */

#include <GL/freeglut.h>
#include <vector>
#include <string>
#include <sstream>
#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <ctime>
#include <iostream>
#include <fstream>
#include <functional>
#include <cstring>

// =========================================================================
// KONSTANTA & ENUM
// =========================================================================

const int WIN_W = 900;
const int WIN_H = 600;

// Viewport aktual (dengan letterbox, diisi oleh reshape()) - disimpan di sini
// agar pemetaan koordinat mouse tetap akurat meski rasio aspek jendela/layar
// berbeda dari 900x600 (mis. saat Fullscreen di monitor 16:9).
int viewportX = 0, viewportY = 0, viewportW = WIN_W, viewportH = WIN_H;
const float GROUND_Y = 80.0f;
const float GRAVITY = -900.0f;
const float FLAP_VELOCITY = 340.0f;
const float BIRD_X = 220.0f;

enum class GameState { MENU, CHARACTER_SELECT, SHOP, HOW_TO_PLAY, LEADERBOARD, SETTINGS, CREDITS, PLAYING, PAUSED, GAMEOVER };
enum class ShopTab { CHARACTERS, ITEMS };

enum class ObstacleType {
    ENEMY_BIRD,
    DRONE,
    BALLOON,
    WINDMILL,
    FLOATING_ROCK,
    SPIKE,
    STORM_CLOUD,
    ROCKET
};

enum class PowerUpType {
    SHIELD,
    HEART,
    SLOW_MOTION,
    DOUBLE_SCORE,
    TINY_BIRD,
    COIN_MAGNET
};

enum class TimeOfDay { MORNING, NOON, DUSK, NIGHT };

// =========================================================================
// STRUCTS
// =========================================================================

struct Bird {
    float x = BIRD_X;
    float y = WIN_H / 2.0f;
    float velY = 0.0f;
    float rotation = 0.0f;
    float wingPhase = 0.0f;
    float radius = 18.0f;
    bool tiny = false; // efek power up Tiny Bird
};

// Karakter burung yang bisa dipilih pemain di menu Character Select.
// Setiap karakter punya warna khas, sedikit variasi statistik (ukuran &
// kekuatan lompatan) dan deskripsi singkat agar terasa punya identitas.
enum class Rarity { COMMON, RARE, EPIC, LEGENDARY, MYTHIC };

struct Character {
    std::string name;
    std::string title;       // julukan singkat
    std::string description; // deskripsi untuk layar pemilihan karakter
    std::string lore;        // cerita singkat latar belakang karakter
    std::string passive;     // kemampuan pasif (selalu aktif)
    float bodyR, bodyG, bodyB;
    float wingR, wingG, wingB;
    float trailR, trailG, trailB;
    float sizeMod = 1.0f;   // pengali radius tubuh burung
    float flapMod = 1.0f;   // pengali kekuatan lompatan
    int   agilityStars = 3;  // 1-5, dipakai utk kompatibilitas lama
    int   powerStars = 3;    // 1-5
    int   price = 0;         // harga coin untuk membuka (0 = unlocked sejak awal)
    Rarity rarity = Rarity::COMMON;
    // Statistik 0-100 ditampilkan sebagai progress bar di Character Menu & Shop
    int statSpeed = 60, statPower = 60, statDefense = 60, statHealth = 60, statAgility = 60;
    Character() : name("Robin"), title("Si Klasik"), description(""), lore(""), passive(""),
        bodyR(1.0f), bodyG(0.85f), bodyB(0.15f),
        wingR(0.95f), wingG(0.6f), wingB(0.1f),
        trailR(1.0f), trailG(0.8f), trailB(0.2f) {}
};

// Warna & label untuk tiap tingkat kelangkaan karakter
void getRarityInfo(Rarity r, std::string &label, float &cr, float &cg, float &cb) {
    switch (r) {
        case Rarity::COMMON:    label = "Common";    cr = 0.75f; cg = 0.75f; cb = 0.78f; break;
        case Rarity::RARE:      label = "Rare";      cr = 0.35f; cg = 0.65f; cb = 1.0f;  break;
        case Rarity::EPIC:      label = "Epic";      cr = 0.7f;  cg = 0.35f; cb = 0.95f; break;
        case Rarity::LEGENDARY: label = "Legendary"; cr = 1.0f;  cg = 0.65f; cb = 0.15f; break;
        case Rarity::MYTHIC:    label = "Mythic";    cr = 1.0f;  cg = 0.25f; cb = 0.4f;  break;
    }
}

struct Pipe {
    float x;
    float gapY;      // posisi tengah celah
    float gapHeight; // tinggi celah
    float width = 70.0f;
    bool scored = false;
};

struct Obstacle {
    ObstacleType type;
    float x, y;
    float vx, vy;
    float size = 24.0f;
    float phase = 0.0f;   // untuk animasi zig-zag / naik-turun
    float baseY = 0.0f;   // posisi acuan untuk gerak naik-turun
    float rotation = 0.0f; // untuk baling-baling kincir
    bool alive = true;
    float lightningTimer = 0.0f; // untuk awan badai
};

struct PowerUpItem {
    PowerUpType type;
    float x, y;
    float radius = 14.0f;
    bool alive = true;
    float bobPhase = 0.0f;
};

struct Coin {
    float x, y;
    float radius = 10.0f;
    bool alive = true;
    float spinPhase = 0.0f;
};

struct Particle {
    float x, y;
    float vx, vy;
    float life;
    float maxLife;
    float r, g, b;
};

struct FireBall {
    float x, y;
    float vx, vy;
    bool alive = true;
};

struct Boss {
    bool active = false;
    float x, y;
    float baseY;
    float phase = 0.0f;
    int hp = 10;
    int maxHp = 10;
    float shootTimer = 0.0f;
    float callTimer = 0.0f;
    float orbTimer = 0.0f;
    float surviveTimer = 0.0f;
    float requiredSurvive = 20.0f;
};

// "Orb Emas": muncul selama boss fight; bird harus menangkapnya untuk
// melukai boss secara langsung — inilah cara mengalahkan boss.
struct BossOrb {
    float x, y;
    float vx, vy;
    float phase = 0.0f;
    bool alive = true;
    float radius = 9.0f;
};

// Satu baris skor di Leaderboard, menyimpan konteks lengkap dari satu sesi permainan.
struct LeaderboardEntry {
    int score = 0;
    int coins = 0;
    std::string characterName = "Robin";
    float timeSurvived = 0.0f;
    int highestCombo = 0;
    int bossesDefeated = 0;
};

struct Achievement {
    std::string name;
    bool unlocked;
    Achievement() : name(""), unlocked(false) {}
    Achievement(const std::string &n, bool u) : name(n), unlocked(u) {}
};

struct Mission {
    std::string description;
    int type; // 0 = pass pipes, 1 = collect coins, 2 = survive time, 3 = no-hit time
    int targetInt = 0;
    float targetTime = 0.0f;
    int progressInt = 0;
    float progressTime = 0.0f;
    bool completed = false;
};

struct Cloud {
    float x, y;
    float speed;
    float scale;
};

struct GrassBlade {
    float x;
    float phase;
};

struct Leaf {
    float x, y;
    float vx, vy;
    float rotation;
};

struct RainDrop {
    float x, y;
    float speed;
};

struct BackgroundBird {
    float x, y;
    float speed;
    float wingPhase;
};

// Partikel kilau kecil yang melayang lambat ke atas - hanya tampil di
// layar menu (bukan saat gameplay) agar terasa hidup tanpa mengganggu.
struct AmbientSpark {
    float x, y;
    float speed;
    float phase;
    float size;
};

// =========================================================================
// STATE GLOBAL
// =========================================================================

GameState gameState = GameState::MENU;
GameState backTarget = GameState::MENU; // ke mana tombol "Back"/ESC kembali - diisi tiap kali membuka sub-menu

Bird bird;
std::vector<Pipe> pipes;
std::vector<Obstacle> obstacles;
std::vector<PowerUpItem> powerUps;
std::vector<Coin> coinList;
std::vector<Particle> particles;
std::vector<FireBall> fireballs;
std::vector<Achievement> achievements;
std::vector<Cloud> clouds;
std::vector<GrassBlade> grassBlades;
std::vector<Leaf> leaves;
std::vector<RainDrop> rainDrops;
std::vector<BackgroundBird> bgBirds;
std::vector<AmbientSpark> ambientSparks;

Boss boss;
Mission currentMission;

std::vector<Character> characters;
int selectedCharacter = 0;
float charSwitchAnim = 1.0f; // 0 = baru saja diganti (slide/fade in), 1 = selesai/menetap

void setSelectedCharacter(int idx) {
    if (characters.empty()) return;
    int n = static_cast<int>(characters.size());
    selectedCharacter = ((idx % n) + n) % n;
    charSwitchAnim = 0.0f;
}
std::vector<bool> charUnlocked;      // status buka-kunci per karakter (indeks selaras dgn `characters`)
std::vector<int>  charUpgradeLevel;  // 0..3, tiap level menambah sedikit bonus skor

std::vector<BossOrb> bossOrbs;

// --- Ekonomi & progres pemain yang tersimpan permanen (save file) ---
int walletCoins = 0;          // coin yang bisa dibelanjakan di toko (terpisah dari skor run ini)
bool itemExtraLife = false;   // mulai dengan 4 nyawa
bool itemHeadStartShield = false; // mulai tiap run dengan shield aktif
bool itemCoinBooster = false; // +50% coin yang didapat
bool itemMagnetBoost = false; // durasi & radius coin magnet lebih besar
std::vector<LeaderboardEntry> leaderboardEntries; // top skor lokal, terurut menurun
int bossesDefeatedThisRun = 0;

// --- Navigasi menu ---
int menuSelection = 0;
ShopTab shopTab = ShopTab::CHARACTERS;
int shopSelection = 0;
int settingsSelection = 0;
int gameOverSelection = 0; // 0=Retry,1=Karakter,2=Leaderboard,3=Menu Utama
int pauseSelection = 0;    // 0=Resume,1=Restart,2=Karakter,3=Pengaturan,4=Menu Utama,5=Keluar dari Permainan
const int SETTINGS_ROW_COUNT = 7; // Difficulty, Master, Music, SFX, Language, Fullscreen, Reset Progress

// Difficulty benar-benar memengaruhi kecepatan dunia & jarak spawn rintangan
// (bukan cuma placeholder). Normal (index 1) = nilai default permainan saat
// ini, jadi tidak mengubah balancing yang sudah ada; Easy sedikit melambat,
// Hard sedikit mempercepat.
int difficultyIndex = 1; // 0=Easy,1=Normal,2=Hard
const char *DIFFICULTY_NAMES[3] = {"Easy", "Normal", "Hard"};
float difficultySpeedMult() {
    switch (difficultyIndex) { case 0: return 0.85f; case 2: return 1.15f; default: return 1.0f; }
}
float difficultyGapMult() { // celah pipa/rintangan: makin besar = makin lega
    switch (difficultyIndex) { case 0: return 1.12f; case 2: return 0.92f; default: return 1.0f; }
}

bool resetConfirmPending = false; // butuh konfirmasi kedua sebelum benar-benar reset

// Volume disimpan & benar-benar bisa diubah/tersimpan, tapi proyek ini
// dibangun murni dengan freeglut yang TIDAK punya API audio sama sekali,
// jadi nilai ini belum memutar suara sungguhan - baru siap dipakai begitu
// modul audio (mis. OpenAL/SDL_mixer) ditambahkan di versi berikutnya.
int masterVolume = 80, musicVolume = 70, sfxVolume = 90; // 0-100

// Bahasa UI: 0 = Indonesia, 1 = English. Menerjemahkan label/judul/menu inti.
int languageIndex = 0;
const char *LANGUAGE_NAMES[2] = {"Indonesia", "English"};

bool isFullscreen = false; // status nyata, diubah lewat glutFullScreenToggle()

// --- Efek & animasi UI tambahan (screen shake, trail, transisi menu) ---
float screenShakeTimer = 0.0f;
float screenShakeMag = 0.0f;
float trailSpawnTimer = 0.0f;
float menuPulse = 0.0f;          // dipakai untuk animasi berkedip teks & glow judul
float screenFadeAnim = 1.0f;     // 0 = layar baru saja dibuka (fade+slide in), 1 = menetap
GameState lastGameStateForFade = GameState::MENU;
float uiTransition = 0.0f;       // fade sederhana saat berpindah layar
bool newHighScoreFlag = false;   // ditampilkan di layar game over jika skor tertinggi baru dipecahkan

int score = 0;
int highScore = 0;
int coins = 0;
int level = 1;
int lives = 3;
int maxLives = 3;

bool invincible = false;
float invincibleTimer = 0.0f;

bool shieldActive = false;
float shieldTimer = 0.0f;
bool slowMotionActive = false;
float slowMotionTimer = 0.0f;
bool doubleScoreActive = false;
float doubleScoreTimer = 0.0f;
bool tinyBirdActive = false;
float tinyBirdTimer = 0.0f;
bool coinMagnetActive = false;
float coinMagnetTimer = 0.0f;

int combo = 0;
int comboMax = 0;

float gameTime = 0.0f;      // waktu berjalan sejak mulai bermain
float noHitTimer = 0.0f;    // waktu sejak terakhir terkena damage (untuk misi & achievement)
float pipeSpawnTimer = 0.0f;
float obstacleSpawnTimer = 0.0f;
float powerUpSpawnTimer = 0.0f;
float coinSpawnTimer = 0.0f;

int pipesPassed = 0;
int obstaclesAvoided = 0;

TimeOfDay timeOfDay = TimeOfDay::MORNING;
float dayCycleTimer = 0.0f;
const float DAY_CYCLE_DURATION = 25.0f; // detik per fase

bool isRaining = false;
bool isStorming = false;
float weatherTimer = 0.0f;
float lightningFlash = 0.0f;

float sunAngle = 0.0f;
float riverPhase = 0.0f; // fase animasi aliran air sungai

int lastMissionScoreCheckpoint = 0;

// =========================================================================
// UTILITAS RANDOM
// =========================================================================

float randRange(float lo, float hi) {
    return lo + static_cast<float>(rand()) / (static_cast<float>(RAND_MAX / (hi - lo)));
}

// Deklarasi awal (didefinisikan menjelang main()) agar bisa dipanggil dari
// fungsi-fungsi gameplay yang letaknya lebih awal dalam file ini.
void addLeaderboardScore(const LeaderboardEntry &entry);
void saveGameData();
void loadGameData();

// =========================================================================
// FUNGSI GAMBAR DASAR (PRIMITIVE HELPERS)
// =========================================================================

// Menggambar teks bitmap pada posisi (x,y)
void drawText(float x, float y, const std::string &text, void *font = GLUT_BITMAP_HELVETICA_18) {
    glRasterPos2f(x, y);
    for (char c : text) {
        glutBitmapCharacter(font, c);
    }
}

// Menggambar lingkaran terisi
void drawCircle(float cx, float cy, float radius, int segments = 24) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int i = 0; i <= segments; ++i) {
        float theta = 2.0f * 3.14159265f * static_cast<float>(i) / static_cast<float>(segments);
        glVertex2f(cx + radius * cosf(theta), cy + radius * sinf(theta));
    }
    glEnd();
}

// Menggambar garis luar (outline) lingkaran
void drawCircleOutline(float cx, float cy, float radius, int segments = 24) {
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < segments; ++i) {
        float theta = 2.0f * 3.14159265f * static_cast<float>(i) / static_cast<float>(segments);
        glVertex2f(cx + radius * cosf(theta), cy + radius * sinf(theta));
    }
    glEnd();
}

// Menggambar persegi panjang terisi
void drawRect(float x, float y, float w, float h) {
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

// Menggambar outline persegi panjang
void drawRectOutline(float x, float y, float w, float h) {
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

// Menggambar segitiga terisi
void drawTriangle(float x1, float y1, float x2, float y2, float x3, float y3) {
    glBegin(GL_TRIANGLES);
    glVertex2f(x1, y1);
    glVertex2f(x2, y2);
    glVertex2f(x3, y3);
    glEnd();
}

// =========================================================================
// UI HELPERS PROFESIONAL (panel membulat, teks berbayang, rating bintang)
// =========================================================================

// Teks dengan bayangan lembut di belakangnya agar lebih mudah dibaca dan
// terlihat lebih "premium" dibanding teks polos bawaan GLUT.
void drawTextShadow(float x, float y, const std::string &text, void *font,
                     float r, float g, float b, float shadowStrength = 0.55f) {
    glColor4f(0.0f, 0.0f, 0.0f, shadowStrength);
    drawText(x + 2.0f, y - 2.0f, text, font);
    glColor3f(r, g, b);
    drawText(x, y, text, font);
}

// Judul besar dengan efek glow (beberapa lapis warna transparan) supaya
// terasa seperti judul game arcade profesional.
void drawTitleGlow(float x, float y, const std::string &text, float r, float g, float b) {
    void *font = GLUT_BITMAP_TIMES_ROMAN_24;
    // Perkiraan lebar teks (Times Roman 24 rata-rata ~13px/karakter) dipakai
    // untuk menempatkan "glow blob" lembut di belakang judul. Ini menggantikan
    // pendekatan lama (menggambar teks berulang kali dengan offset), yang pada
    // font bitmap terlihat seperti judul "berbayang ganda" alih-alih glow halus.
    float textW = static_cast<float>(text.size()) * 13.0f;
    float cx = x + textW * 0.5f;
    float cy = y + 8.0f;

    glColor4f(r, g, b, 0.07f);
    drawCircle(cx, cy, textW * 0.62f + 26.0f, 28);
    glColor4f(r, g, b, 0.11f);
    drawCircle(cx, cy, textW * 0.46f + 18.0f, 28);
    glColor4f(r, g, b, 0.16f);
    drawCircle(cx, cy, textW * 0.32f + 10.0f, 26);

    // Bayangan tunggal (memberi kedalaman) lalu teks utama - masing-masing
    // digambar TEPAT SATU KALI agar judul tidak tampak dobel.
    glColor4f(0.03f, 0.03f, 0.03f, 0.65f);
    drawText(x + 2.0f, y - 3.0f, text, font);
    glColor3f(r, g, b);
    drawText(x, y, text, font);
    glColor3f(1, 1, 1);
}

// Panel semi-transparan dengan sudut membulat (didekati menggunakan
// lingkaran di setiap sudut) untuk HUD & menu bergaya UI modern.
void drawRoundedPanel(float x, float y, float w, float h, float radius,
                       float r, float g, float b, float alpha) {
    glColor4f(r, g, b, alpha);
    drawRect(x + radius, y, w - 2.0f * radius, h);
    drawRect(x, y + radius, w, h - 2.0f * radius);
    drawCircle(x + radius, y + radius, radius, 16);
    drawCircle(x + w - radius, y + radius, radius, 16);
    drawCircle(x + radius, y + h - radius, radius, 16);
    drawCircle(x + w - radius, y + h - radius, radius, 16);
    glColor4f(1, 1, 1, 1);
}

void drawRoundedPanelOutline(float x, float y, float w, float h, float radius,
                              float r, float g, float b, float alpha) {
    glColor4f(r, g, b, alpha);
    glLineWidth(2.0f);
    glBegin(GL_LINE_LOOP);
    const int seg = 10;
    auto arcPoint = [&](float cx, float cy, float startAng, int i) {
        float ang = startAng + (3.14159265f / 2.0f) * (static_cast<float>(i) / seg);
        glVertex2f(cx + radius * cosf(ang), cy + radius * sinf(ang));
    };
    for (int i = 0; i <= seg; ++i) arcPoint(x + w - radius, y + radius, -3.14159265f / 2.0f, i);
    for (int i = 0; i <= seg; ++i) arcPoint(x + w - radius, y + h - radius, 0.0f, i);
    for (int i = 0; i <= seg; ++i) arcPoint(x + radius, y + h - radius, 3.14159265f / 2.0f, i);
    for (int i = 0; i <= seg; ++i) arcPoint(x + radius, y + radius, 3.14159265f, i);
    glEnd();
    glColor4f(1, 1, 1, 1);
}

// Menggambar sebuah progress bar bergaya modern (dengan outline & rounded).
void drawProgressBar(float x, float y, float w, float h, float ratio,
                      float r, float g, float b) {
    ratio = std::max(0.0f, std::min(1.0f, ratio));
    drawRoundedPanel(x, y, w, h, h * 0.5f, 0.12f, 0.12f, 0.14f, 0.75f);
    if (ratio > 0.02f) {
        drawRoundedPanel(x, y, w * ratio, h, h * 0.5f, r, g, b, 0.95f);
    }
    drawRoundedPanelOutline(x, y, w, h, h * 0.5f, 1, 1, 1, 0.4f);
}

// Menggambar rating bintang sederhana (bintang terisi vs kosong) untuk
// menampilkan statistik karakter di layar Character Select.
void drawStarRating(float x, float y, int filled, int total = 5) {
    for (int i = 0; i < total; ++i) {
        float sx = x + i * 16.0f;
        if (i < filled) glColor3f(1.0f, 0.85f, 0.2f);
        else glColor4f(1.0f, 1.0f, 1.0f, 0.25f);
        // bintang didekati dengan dua segitiga bertumpuk
        drawTriangle(sx - 6.0f, y, sx + 6.0f, y, sx, y + 8.0f);
        drawTriangle(sx - 6.0f, y + 5.0f, sx + 6.0f, y + 5.0f, sx, y - 3.0f);
    }
    glColor3f(1, 1, 1);
}

// Baris statistik kecil: label di kiri, progress bar di tengah, angka di kanan.
// Dipakai bersama oleh Character Menu & Shop agar tampilannya konsisten.
void drawStatRow(float x, float y, float w, const std::string &label, int value100,
                  float r, float g, float b) {
    glColor4f(0.85f, 0.87f, 0.92f, 0.9f);
    drawText(x, y, label, GLUT_BITMAP_HELVETICA_10);
    float barX = x + 62.0f;
    float barW = w - 62.0f - 30.0f;
    drawProgressBar(barX, y - 3.0f, barW, 9.0f, value100 / 100.0f, r, g, b);
    std::ostringstream vs; vs << value100;
    glColor3f(1, 1, 1);
    drawText(barX + barW + 6.0f, y, vs.str(), GLUT_BITMAP_HELVETICA_10);
}

// Lencana kelangkaan kecil (mis. "EPIC") dengan warna sesuai tingkat.
void drawRarityBadge(float x, float y, Rarity rarity) {
    std::string label; float r, g, b;
    getRarityInfo(rarity, label, r, g, b);
    float w = 18.0f + static_cast<float>(label.size()) * 7.0f;
    drawRoundedPanel(x, y, w, 20.0f, 10.0f, r, g, b, 0.85f);
    drawRoundedPanelOutline(x, y, w, 20.0f, 10.0f, 1, 1, 1, 0.5f);
    glColor3f(1, 1, 1);
    drawText(x + 9.0f, y + 5.0f, label, GLUT_BITMAP_HELVETICA_10);
    glColor3f(1, 1, 1);
}

// Efek "masuk layar": panel meluncur naik sedikit sambil memudar masuk.
// Dipakai oleh semua layar menu (Main Menu, Shop, Leaderboard, dst) agar
// transisi antar-layar terasa konsisten & halus.
float screenRiseOffset() { return (1.0f - screenFadeAnim) * 18.0f; }
float screenFadeAlpha(float base) { return base * (0.15f + 0.85f * screenFadeAnim); }

// Helper terjemahan sederhana: mengembalikan teks Indonesia atau Inggris
// sesuai pilihan di Pengaturan > Bahasa. Dipakai di judul, label, dan teks
// petunjuk pada layar-layar inti (Menu, Jeda, Pengaturan, Kredit, dst).
// Catatan: belum semua teks di seluruh game (deskripsi toko, lore karakter,
// nama misi) diterjemahkan - lihat CHECKPOINT untuk daftar sisanya.
const char *tr(const char *idText, const char *enText) {
    return (languageIndex == 0) ? idText : enText;
}

// =========================================================================
// DUKUNGAN MOUSE (hover, klik) UNTUK SEMUA MENU
// =========================================================================
// Pola: setiap fungsi draw*() menyimpan posisi/ukuran tombolnya ke dalam
// sebuah Rect setiap frame (dipakai untuk cek hover memakai mouseX/mouseY
// terkini). Saat tombol mouse diklik, handleMouseClick() memakai Rect hasil
// gambar frame terakhir untuk menentukan tombol mana yang ditekan, lalu
// memanggil aksi yang SAMA dengan yang dipakai tombol SPASI - sehingga
// navigasi keyboard & mouse selalu konsisten.

struct Rect { float x = 0, y = 0, w = 0, h = 0; };

float mouseX = -1000.0f, mouseY = -1000.0f; // posisi kursor dalam koordinat dunia (WIN_W x WIN_H)
bool mouseIsDown = false; // tombol kiri mouse sedang ditekan (dipakai utk animasi "tertekan")

bool isMouseOver(float x, float y, float w, float h) {
    return mouseX >= x && mouseX <= x + w && mouseY >= y && mouseY <= y + h;
}
bool isMouseOver(const Rect &r) { return isMouseOver(r.x, r.y, r.w, r.h); }

// Rect tombol per layar, diisi ulang setiap kali layar tsb digambar.
Rect backButtonRect;
Rect mainMenuItemRects[8];
Rect gameOverButtonRects[4];
Rect settingsRowRects[7];
Rect shopTabRects[2];
Rect shopArrowRects[2];      // 0 = kiri, 1 = kanan
Rect shopActionRect;         // area tombol Beli/Upgrade pada kartu
Rect charSelectArrowRects[2];
Rect pauseButtonRects[6];
Rect howToArrowRects[2];

// Tombol "? Back" konsisten di pojok kiri-atas setiap sub-menu (Main Menu
// tidak memilikinya). Selalu kembali ke `backTarget`, yang diisi oleh layar
// pemanggil (Main Menu, atau Menu Jeda untuk Karakter/Pengaturan).
void drawBackButton(float panelX, float panelY, float panelH) {
    float bw = 84.0f, bh = 30.0f;
    float bx = panelX + 14.0f;
    float by = panelY + panelH - bh - 12.0f;
    backButtonRect.x = bx;
    backButtonRect.y = by;
    backButtonRect.w = bw;
    backButtonRect.h = bh;
    bool hover = isMouseOver(backButtonRect);
    bool pressed = hover && mouseIsDown;
    float pby = pressed ? by + 1.5f : by;
    drawRoundedPanel(bx, pby, bw, bh, 14.0f, hover ? 1.0f : 0.2f, hover ? 0.4f : 0.2f, hover ? 0.2f : 0.24f, pressed ? 0.8f : (hover ? 0.55f : 0.4f));
    drawRoundedPanelOutline(bx, pby, bw, bh, 14.0f, 1, 1, 1, hover ? 0.6f : 0.25f);
    glColor4f(1, 1, 1, hover ? 1.0f : 0.8f);
    drawText(bx + 14.0f, pby + 10.0f, tr("\xE2\x97\x84 Kembali", "\xE2\x97\x84 Back"), GLUT_BITMAP_HELVETICA_12);
    glColor3f(1, 1, 1);
}

// Menjalankan aksi tombol Back (dipanggil dari ESC, klik mouse, atau SPASI
// pada layar yang tidak punya aksi lain terikat ke SPASI).
void goBack() {
    resetConfirmPending = false;
    gameState = backTarget;
}

// =========================================================================
// COLLISION HELPERS
// =========================================================================

bool circleCircleCollide(float ax, float ay, float ar, float bx, float by, float br) {
    float dx = ax - bx;
    float dy = ay - by;
    float distSq = dx * dx + dy * dy;
    float rad = ar + br;
    return distSq <= rad * rad;
}

bool circleRectCollide(float cx, float cy, float cr, float rx, float ry, float rw, float rh) {
    float closestX = std::max(rx, std::min(cx, rx + rw));
    float closestY = std::max(ry, std::min(cy, ry + rh));
    float dx = cx - closestX;
    float dy = cy - closestY;
    return (dx * dx + dy * dy) <= (cr * cr);
}

// =========================================================================
// PARTICLE SYSTEM
// =========================================================================

// Memunculkan partikel di posisi tertentu dengan warna tertentu
void spawnParticles(float x, float y, float r, float g, float b, int count) {
    for (int i = 0; i < count; ++i) {
        Particle p;
        p.x = x;
        p.y = y;
        float angle = randRange(0.0f, 6.2831f);
        float speed = randRange(40.0f, 160.0f);
        p.vx = cosf(angle) * speed;
        p.vy = sinf(angle) * speed;
        p.maxLife = randRange(0.4f, 0.9f);
        p.life = p.maxLife;
        p.r = r; p.g = g; p.b = b;
        particles.push_back(p);
    }
}

// Update seluruh partikel aktif
void updateParticles(float dt) {
    for (auto &p : particles) {
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        p.vy += -200.0f * dt;
        p.life -= dt;
    }
    particles.erase(std::remove_if(particles.begin(), particles.end(),
        [](const Particle &p) { return p.life <= 0.0f; }), particles.end());
}

// Menggambar seluruh partikel aktif
void drawParticles() {
    for (auto &p : particles) {
        float alpha = p.life / p.maxLife;
        glColor4f(p.r, p.g, p.b, alpha);
        drawCircle(p.x, p.y, 3.5f * alpha + 1.0f, 8);
    }
    glColor4f(1, 1, 1, 1);
}

// =========================================================================
// BACKGROUND: WARNA LANGIT BERDASARKAN WAKTU
// =========================================================================

// =========================================================================
// WORLD PROGRESSION (Presentation Sprint - Priority 2)
// =========================================================================
// Setelah tiap boss dikalahkan, dunia berganti tema visual (langit, tanah,
// pipa, partikel ambient, aksen boss). Ini murni kosmetik - kecepatan,
// collision, spawn timer, dan seluruh gameplay TIDAK berubah sama sekali.
struct WorldTheme {
    std::string nameId, nameEn;
    float skyR, skyG, skyB;
    float dirtR, dirtG, dirtB;
    float grassR, grassG, grassB;
    float pipeBodyR, pipeBodyG, pipeBodyB;
    float pipeEdgeR, pipeEdgeG, pipeEdgeB;
    float pipeLipR, pipeLipG, pipeLipB;
    float particleR, particleG, particleB;
    float accentR, accentG, accentB; // dipakai untuk tint boss & efek transisi
};

const int WORLD_COUNT = 7;
WorldTheme worldThemes[WORLD_COUNT] = {
    // 0. Hutan (default/awal)
    {"Hutan", "Forest",              0.55f, 0.80f, 0.95f,  0.45f, 0.32f, 0.18f,  0.25f, 0.65f, 0.25f,
                                       0.20f, 0.70f, 0.25f,  0.10f, 0.40f, 0.15f,  0.15f, 0.55f, 0.20f,
                                       0.75f, 0.55f, 0.25f,  0.50f, 0.10f, 0.50f},
    // 1. Gurun Pasir
    {"Gurun Pasir", "Desert",         0.95f, 0.80f, 0.55f,  0.80f, 0.60f, 0.35f,  0.85f, 0.70f, 0.35f,
                                       0.80f, 0.45f, 0.15f,  0.45f, 0.22f, 0.05f,  0.90f, 0.55f, 0.20f,
                                       0.95f, 0.85f, 0.55f,  0.85f, 0.45f, 0.10f},
    // 2. Pantai
    {"Pantai", "Beach",               0.55f, 0.85f, 0.95f,  0.90f, 0.80f, 0.55f,  0.95f, 0.85f, 0.60f,
                                       0.15f, 0.65f, 0.65f,  0.05f, 0.35f, 0.35f,  0.25f, 0.80f, 0.75f,
                                       0.85f, 0.95f, 1.00f,  0.10f, 0.65f, 0.75f},
    // 3. Gunung Salju
    {"Gunung Salju", "Snow Mountain", 0.75f, 0.85f, 0.95f,  0.55f, 0.58f, 0.62f,  0.92f, 0.95f, 0.98f,
                                       0.35f, 0.55f, 0.75f,  0.18f, 0.30f, 0.45f,  0.65f, 0.82f, 0.95f,
                                       1.00f, 1.00f, 1.00f,  0.35f, 0.65f, 0.95f},
    // 4. Kota Cyber
    {"Kota Cyber", "Cyber City",      0.10f, 0.06f, 0.22f,  0.15f, 0.15f, 0.20f,  0.20f, 0.18f, 0.28f,
                                       0.85f, 0.10f, 0.75f,  0.40f, 0.02f, 0.35f,  0.15f, 0.85f, 0.95f,
                                       0.20f, 0.95f, 1.00f,  0.90f, 0.15f, 0.85f},
    // 5. Gunung Berapi
    {"Gunung Berapi", "Volcano",      0.35f, 0.08f, 0.06f,  0.15f, 0.10f, 0.10f,  0.25f, 0.10f, 0.08f,
                                       0.35f, 0.30f, 0.32f,  0.15f, 0.12f, 0.13f,  0.95f, 0.35f, 0.05f,
                                       1.00f, 0.55f, 0.10f,  0.95f, 0.25f, 0.05f},
    // 6. Luar Angkasa
    {"Luar Angkasa", "Space",         0.03f, 0.02f, 0.10f,  0.25f, 0.24f, 0.30f,  0.35f, 0.33f, 0.42f,
                                       0.45f, 0.35f, 0.85f,  0.22f, 0.15f, 0.45f,  0.65f, 0.55f, 0.98f,
                                       1.00f, 1.00f, 1.00f,  0.55f, 0.40f, 0.95f},
};

int currentWorld = 0;
float worldTransitionTimer = 0.0f;      // > 0 berarti sedang menampilkan animasi transisi dunia
const float WORLD_TRANSITION_DURATION = 2.0f;

// Memulai transisi halus ke dunia berikutnya (dipanggil saat boss dikalahkan)
void advanceWorld() {
    currentWorld = (currentWorld + 1) % WORLD_COUNT;
    worldTransitionTimer = WORLD_TRANSITION_DURATION;
}

// Menggabungkan hue tema dunia dengan siklus siang/malam & cuaca yang sudah
// ada, sehingga sistem day-night lama tetap berjalan di atas tiap dunia.
// (Didefinisikan setelah getSkyColor() di bawah, karena bergantung padanya.)
void getWorldSkyColor(float &r, float &g, float &b);

void getSkyColor(float &r, float &g, float &b) {
    switch (timeOfDay) {
        case TimeOfDay::MORNING: r = 0.65f; g = 0.85f; b = 0.95f; break;
        case TimeOfDay::NOON:    r = 0.45f; g = 0.75f; b = 0.98f; break;
        case TimeOfDay::DUSK:    r = 0.85f; g = 0.55f; b = 0.45f; break;
        case TimeOfDay::NIGHT:   r = 0.06f; g = 0.08f; b = 0.20f; break;
    }
    if (isStorming) { r *= 0.4f; g *= 0.4f; b *= 0.45f; }
    else if (isRaining) { r *= 0.7f; g *= 0.7f; b *= 0.75f; }
}

void getWorldSkyColor(float &r, float &g, float &b) {
    float skyR, skyG, skyB;
    getSkyColor(skyR, skyG, skyB);
    float brightness = (skyR + skyG + skyB) / 3.0f;
    float factor = std::min(1.35f, brightness / 0.6f);
    const WorldTheme &wt = worldThemes[currentWorld];
    r = std::min(1.0f, wt.skyR * factor);
    g = std::min(1.0f, wt.skyG * factor);
    b = std::min(1.0f, wt.skyB * factor);
}

// Update siklus waktu (pagi->siang->senja->malam->pagi...)
void updateDayCycle(float dt) {
    dayCycleTimer += dt;
    if (dayCycleTimer >= DAY_CYCLE_DURATION) {
        dayCycleTimer = 0.0f;
        switch (timeOfDay) {
            case TimeOfDay::MORNING: timeOfDay = TimeOfDay::NOON; break;
            case TimeOfDay::NOON:    timeOfDay = TimeOfDay::DUSK; break;
            case TimeOfDay::DUSK:    timeOfDay = TimeOfDay::NIGHT; break;
            case TimeOfDay::NIGHT:   timeOfDay = TimeOfDay::MORNING; break;
        }
    }

    // Cuaca berubah secara acak dari waktu ke waktu
    weatherTimer += dt;
    if (weatherTimer > 18.0f) {
        weatherTimer = 0.0f;
        float roll = randRange(0.0f, 1.0f);
        if (roll < 0.15f) { isStorming = true; isRaining = true; }
        else if (roll < 0.4f) { isRaining = true; isStorming = false; }
        else { isRaining = false; isStorming = false; }
    }

    if (isStorming) {
        lightningFlash -= dt;
        if (lightningFlash <= 0.0f && randRange(0.0f, 1.0f) < 0.02f) {
            lightningFlash = 0.15f;
        }
    }
}

// =========================================================================
// BACKGROUND DECOR INIT & UPDATE
// =========================================================================

void initBackgroundDecor() {
    clouds.clear();
    for (int i = 0; i < 6; ++i) {
        Cloud c;
        c.x = randRange(0.0f, static_cast<float>(WIN_W));
        c.y = randRange(380.0f, 540.0f);
        c.speed = randRange(8.0f, 22.0f);
        c.scale = randRange(0.7f, 1.6f);
        clouds.push_back(c);
    }
    grassBlades.clear();
    for (int i = 0; i < 40; ++i) {
        GrassBlade g;
        g.x = randRange(0.0f, static_cast<float>(WIN_W));
        g.phase = randRange(0.0f, 6.28f);
        grassBlades.push_back(g);
    }
    leaves.clear();
    for (int i = 0; i < 4; ++i) {
        Leaf l;
        l.x = randRange(0.0f, static_cast<float>(WIN_W));
        l.y = randRange(230.0f, 430.0f); // jauh dari panel HUD atas & bawah
        l.vx = randRange(-24.0f, -8.0f);
        l.vy = randRange(-10.0f, 10.0f);
        l.rotation = 0.0f;
        leaves.push_back(l);
    }
    bgBirds.clear();
    for (int i = 0; i < 3; ++i) {
        BackgroundBird b;
        b.x = randRange(0.0f, static_cast<float>(WIN_W));
        b.y = randRange(430.0f, 505.0f); // di atas area HUD, di bawah awan
        b.speed = randRange(16.0f, 34.0f);
        b.wingPhase = randRange(0.0f, 6.28f);
        bgBirds.push_back(b);
    }
    ambientSparks.clear();
    for (int i = 0; i < 16; ++i) {
        AmbientSpark s;
        s.x = randRange(0.0f, static_cast<float>(WIN_W));
        s.y = randRange(0.0f, static_cast<float>(WIN_H));
        s.speed = randRange(6.0f, 16.0f);
        s.phase = randRange(0.0f, 6.28f);
        s.size = randRange(1.5f, 3.0f);
        ambientSparks.push_back(s);
    }
}

void updateBackgroundDecor(float dt) {
    for (auto &c : clouds) {
        c.x -= c.speed * dt;
        if (c.x < -120.0f) c.x = WIN_W + 100.0f;
    }
    for (auto &g : grassBlades) {
        g.phase += dt * 2.0f;
    }
    for (auto &l : leaves) {
        l.x += l.vx * dt;
        l.y += l.vy * dt;
        l.rotation += dt * 90.0f;
        if (l.x < -20.0f) {
            l.x = WIN_W + 20.0f;
            l.y = randRange(200.0f, 550.0f);
        }
    }
    for (auto &b : bgBirds) {
        b.x -= b.speed * dt;
        b.wingPhase += dt * 8.0f;
        if (b.x < -30.0f) b.x = WIN_W + 30.0f;
    }
    for (auto &s : ambientSparks) {
        s.y += s.speed * dt;
        s.phase += dt * 2.2f;
        if (s.y > WIN_H + 10.0f) {
            s.y = -10.0f;
            s.x = randRange(0.0f, static_cast<float>(WIN_W));
        }
    }
    sunAngle += dt * 3.0f;
    riverPhase += dt * 4.0f; // animasi air sungai mengalir

    if (isRaining) {
        // spawn rain drops
        if (rainDrops.size() < 150) {
            for (int i = 0; i < 4; ++i) {
                RainDrop rd;
                rd.x = randRange(0.0f, static_cast<float>(WIN_W));
                rd.y = randRange(400.0f, 600.0f);
                rd.speed = randRange(300.0f, 500.0f);
                rainDrops.push_back(rd);
            }
        }
        for (auto &rd : rainDrops) {
            rd.y -= rd.speed * dt;
        }
        rainDrops.erase(std::remove_if(rainDrops.begin(), rainDrops.end(),
            [](const RainDrop &r) { return r.y < GROUND_Y; }), rainDrops.end());
    } else {
        rainDrops.clear();
    }
}

// =========================================================================
// DRAW BACKGROUND
// =========================================================================

void drawSun() {
    if (timeOfDay == TimeOfDay::NIGHT) return;
    float sx = 760.0f + 20.0f * cosf(sunAngle * 0.05f);
    float sy = 480.0f + 10.0f * sinf(sunAngle * 0.05f);
    glColor3f(1.0f, 0.85f, 0.3f);
    drawCircle(sx, sy, 40.0f, 30);
    glColor3f(1.0f, 0.95f, 0.6f);
    // sinar matahari sederhana
    for (int i = 0; i < 8; ++i) {
        float ang = sunAngle * 0.3f + i * (3.14159f / 4.0f);
        float x1 = sx + cosf(ang) * 48.0f;
        float y1 = sy + sinf(ang) * 48.0f;
        float x2 = sx + cosf(ang) * 60.0f;
        float y2 = sy + sinf(ang) * 60.0f;
        glLineWidth(2.0f);
        glBegin(GL_LINES);
        glVertex2f(x1, y1);
        glVertex2f(x2, y2);
        glEnd();
    }
}

void drawMoonAndStars() {
    if (timeOfDay != TimeOfDay::NIGHT) return;
    glColor3f(0.9f, 0.9f, 0.85f);
    drawCircle(760.0f, 480.0f, 34.0f, 30);
    glColor3f(0.06f, 0.08f, 0.20f);
    drawCircle(775.0f, 470.0f, 30.0f, 30); // crescent effect
    glColor3f(1.0f, 1.0f, 1.0f);
    // bintang statis sederhana (posisi pseudo-random tetap berdasarkan index)
    for (int i = 0; i < 30; ++i) {
        float sx = fmodf(i * 137.5f, static_cast<float>(WIN_W));
        float sy = 250.0f + fmodf(i * 91.3f, 300.0f);
        drawCircle(sx, sy, 1.6f, 6);
    }
}

void drawClouds() {
    glColor4f(1.0f, 1.0f, 1.0f, 0.9f);
    for (auto &c : clouds) {
        drawCircle(c.x, c.y, 20.0f * c.scale, 16);
        drawCircle(c.x + 22.0f * c.scale, c.y + 6.0f * c.scale, 26.0f * c.scale, 16);
        drawCircle(c.x + 46.0f * c.scale, c.y, 18.0f * c.scale, 16);
    }
}

void drawBackgroundBirds() {
    glColor4f(0.45f, 0.48f, 0.55f, 0.5f);
    for (auto &b : bgBirds) {
        float flap = sinf(b.wingPhase) * 6.0f;
        drawTriangle(b.x - 8.0f, b.y, b.x, b.y + flap, b.x + 8.0f, b.y);
    }
    glColor3f(1, 1, 1);
}

// Kilau ambient yang hanya tampil di layar menu, memberi kesan "hidup"
// tanpa membebani performa (sedikit partikel, primitif sederhana).
void drawAmbientSparks() {
    for (auto &s : ambientSparks) {
        float twinkle = 0.25f + 0.35f * (0.5f + 0.5f * sinf(s.phase));
        glColor4f(1.0f, 0.95f, 0.75f, twinkle);
        drawCircle(s.x, s.y, s.size, 8);
    }
    glColor3f(1, 1, 1);
}

// Menggambar sungai kecil yang mengalir di dasar tanah (efek animasi air)
void drawRiver() {
    float riverH = 22.0f;
    glColor3f(0.25f, 0.55f, 0.85f);
    drawRect(0.0f, 0.0f, static_cast<float>(WIN_W), riverH);
    // Garis-garis gelombang yang bergerak untuk mensimulasikan aliran air
    glColor4f(0.75f, 0.9f, 1.0f, 0.8f);
    glLineWidth(2.0f);
    float spacing = 40.0f;
    for (float baseX = -spacing; baseX < static_cast<float>(WIN_W) + spacing; baseX += spacing) {
        float x = fmodf(baseX - riverPhase * 12.0f, static_cast<float>(WIN_W) + spacing * 2.0f);
        if (x < -spacing) x += static_cast<float>(WIN_W) + spacing * 2.0f;
        float y1 = 6.0f + sinf(riverPhase + baseX * 0.05f) * 3.0f;
        float y2 = 14.0f + cosf(riverPhase * 1.3f + baseX * 0.05f) * 3.0f;
        glBegin(GL_LINES);
        glVertex2f(x, y1);
        glVertex2f(x + 18.0f, y1);
        glEnd();
        glBegin(GL_LINES);
        glVertex2f(x + 8.0f, y2);
        glVertex2f(x + 26.0f, y2);
        glEnd();
    }
    glColor3f(1, 1, 1);
}

void drawGround() {
    const WorldTheme &wt = worldThemes[currentWorld];
    glColor3f(wt.dirtR, wt.dirtG, wt.dirtB);
    drawRect(0.0f, 0.0f, static_cast<float>(WIN_W), GROUND_Y);
    drawRiver();
    glColor3f(wt.grassR, wt.grassG, wt.grassB);
    drawRect(0.0f, GROUND_Y - 12.0f, static_cast<float>(WIN_W), 12.0f);
    // rumput/aksen permukaan bergoyang (warna & bentuk generik lintas dunia)
    glColor3f(wt.grassR * 0.6f, wt.grassG * 0.85f, wt.grassB * 0.6f);
    glLineWidth(2.0f);
    for (auto &g : grassBlades) {
        float sway = sinf(g.phase) * 4.0f;
        glBegin(GL_LINES);
        glVertex2f(g.x, GROUND_Y);
        glVertex2f(g.x + sway, GROUND_Y + 14.0f);
        glEnd();
    }
}

// Partikel ambient jatuh yang bentuk & warnanya berganti sesuai dunia saat
// ini (daun di Hutan, pasir di Gurun, buih di Pantai, salju di Gunung Salju,
// percikan neon di Kota Cyber, abu/ember di Gunung Berapi, debu bintang di
// Luar Angkasa) - HANYA tampilan yang berubah, gerak/fisika partikel sama.
void drawLeaves() {
    const WorldTheme &wt = worldThemes[currentWorld];
    glColor4f(wt.particleR, wt.particleG, wt.particleB, 0.55f);
    for (auto &l : leaves) {
        glPushMatrix();
        glTranslatef(l.x, l.y, 0.0f);
        glRotatef(l.rotation, 0, 0, 1);
        switch (currentWorld) {
            case 3: // Snow Mountain: kepingan salju bulat kecil
                drawCircle(0.0f, 0.0f, 3.0f, 8);
                break;
            case 4: // Cyber City: percikan neon berbentuk garis kecil
                glLineWidth(2.0f);
                glBegin(GL_LINES);
                glVertex2f(-4.0f, 0.0f);
                glVertex2f(4.0f, 0.0f);
                glEnd();
                break;
            case 6: // Space: debu bintang berkelip
                drawCircle(0.0f, 0.0f, 1.8f, 6);
                break;
            default: // Hutan / Gurun / Pantai / Volcano: bentuk segitiga generik (daun/pasir/buih/ember)
                drawTriangle(-4.0f, -3.0f, 4.0f, -3.0f, 0.0f, 5.0f);
                break;
        }
        glPopMatrix();
    }
    glColor3f(1, 1, 1);
}

void drawRain() {
    glColor4f(0.6f, 0.7f, 0.9f, 0.7f);
    glLineWidth(1.5f);
    for (auto &rd : rainDrops) {
        glBegin(GL_LINES);
        glVertex2f(rd.x, rd.y);
        glVertex2f(rd.x - 4.0f, rd.y - 12.0f);
        glEnd();
    }
}

void drawLightningFlash() {
    if (lightningFlash > 0.0f) {
        glColor4f(1.0f, 1.0f, 1.0f, 0.35f);
        drawRect(0.0f, 0.0f, static_cast<float>(WIN_W), static_cast<float>(WIN_H));
    }
}

void drawBackground() {
    float r, g, b;
    getWorldSkyColor(r, g, b);
    glColor3f(r, g, b);
    drawRect(0.0f, 0.0f, static_cast<float>(WIN_W), static_cast<float>(WIN_H));

    drawSun();
    drawMoonAndStars();
    drawClouds();
    drawBackgroundBirds();
    drawLeaves();
    drawGround();
    if (isRaining) drawRain();
    drawLightningFlash();
    glColor3f(1, 1, 1);
}

// =========================================================================
// BIRD
// =========================================================================

void resetBird() {
    bird.x = BIRD_X;
    bird.y = WIN_H / 2.0f;
    bird.velY = 0.0f;
    bird.rotation = 0.0f;
    bird.wingPhase = 0.0f;
    bird.tiny = false;
    float sizeMod = characters.empty() ? 1.0f : characters[selectedCharacter].sizeMod;
    bird.radius = 18.0f * sizeMod;
}

// Menggambar karakter burung utama menggunakan primitif OpenGL
void drawBird() {
    // Efek berkedip saat invincible
    bool visible = true;
    if (invincible) {
        int blink = static_cast<int>(invincibleTimer * 10.0f);
        visible = (blink % 2 == 0);
    }
    if (!visible) return;

    float scale = bird.tiny ? 0.55f : 1.0f;

    glPushMatrix();
    glTranslatef(bird.x, bird.y, 0.0f);
    glRotatef(bird.rotation, 0, 0, 1);
    glScalef(scale, scale, 1.0f);

    // shield visual
    if (shieldActive) {
        glColor4f(0.4f, 0.8f, 1.0f, 0.5f);
        drawCircleOutline(0, 0, bird.radius + 8.0f, 30);
        drawCircleOutline(0, 0, bird.radius + 10.0f, 30);
    }

    static Character fallbackCh;
    const Character &ch = characters.empty() ? fallbackCh : characters[selectedCharacter];

    // Badan (warna sesuai karakter yang dipilih)
    glColor3f(ch.bodyR, ch.bodyG, ch.bodyB);
    drawCircle(0.0f, 0.0f, bird.radius, 24);
    glColor3f(0.1f, 0.1f, 0.1f);
    drawCircleOutline(0.0f, 0.0f, bird.radius, 24);

    // Sayap (animasi mengepak halus)
    float wingFlap = sinf(bird.wingPhase) * 12.0f;
    glColor3f(ch.wingR, ch.wingG, ch.wingB);
    drawTriangle(-4.0f, 0.0f, -22.0f, wingFlap, -4.0f, -10.0f);

    // Paruh
    glColor3f(0.95f, 0.45f, 0.05f);
    drawTriangle(bird.radius - 2.0f, 3.0f, bird.radius + 12.0f, 0.0f, bird.radius - 2.0f, -5.0f);

    // Mata
    glColor3f(1, 1, 1);
    drawCircle(7.0f, 6.0f, 5.0f, 12);
    glColor3f(0, 0, 0);
    drawCircle(8.5f, 6.0f, 2.4f, 10);

    glPopMatrix();
    glColor3f(1, 1, 1);
}

void updateBird(float dt) {
    bird.velY += GRAVITY * dt;
    bird.y += bird.velY * dt;
    bird.rotation = std::max(-30.0f, std::min(60.0f, bird.velY * 0.08f));
    bird.wingPhase += dt * 12.0f;

    if (bird.y - bird.radius < GROUND_Y) {
        bird.y = GROUND_Y + bird.radius;
        if (!invincible) {
            // Menyentuh tanah dianggap tabrakan
        }
    }
    if (bird.y + bird.radius > WIN_H) {
        bird.y = WIN_H - bird.radius;
        bird.velY = 0.0f;
    }
}

void flapBird() {
    float flapMod = characters.empty() ? 1.0f : characters[selectedCharacter].flapMod;
    bird.velY = FLAP_VELOCITY * flapMod;
    if (!characters.empty()) {
        const Character &ch = characters[selectedCharacter];
        spawnParticles(bird.x - bird.radius * 0.5f, bird.y - bird.radius * 0.3f,
                        ch.trailR, ch.trailG, ch.trailB, 3);
    }
    // TODO: Play Wing Sound
}

// =========================================================================
// ACHIEVEMENTS
// =========================================================================

// =========================================================================
// CHARACTER SYSTEM (pemilihan karakter di menu)
// =========================================================================

void initCharacters() {
    characters.clear();

    Character robin;
    robin.name = "Robin";
    robin.title = "Si Klasik";
    robin.description = "Burung serbaguna dengan keseimbangan sempurna antara kecepatan dan kendali. Pilihan terbaik untuk pemula maupun pemain santai.";
    robin.bodyR = 1.0f; robin.bodyG = 0.85f; robin.bodyB = 0.15f;
    robin.wingR = 0.95f; robin.wingG = 0.6f; robin.wingB = 0.1f;
    robin.trailR = 1.0f; robin.trailG = 0.8f; robin.trailB = 0.2f;
    robin.sizeMod = 1.0f; robin.flapMod = 1.0f;
    robin.agilityStars = 3; robin.powerStars = 3;
    robin.lore = "Burung pertama yang dijinakkan di Lembah Angin. Robin terbang bersama pilot pemula sejak generasi pertama.";
    robin.passive = "Pasif: Kendali Stabil - tidak ada bonus/malus, murni seimbang.";
    robin.rarity = Rarity::COMMON;
    robin.statSpeed = 60; robin.statPower = 55; robin.statDefense = 60; robin.statHealth = 60; robin.statAgility = 60;
    characters.push_back(robin);

    Character phoenix;
    phoenix.name = "Ember";
    phoenix.title = "Sang Phoenix";
    phoenix.description = "Melesat dengan lompatan lebih tinggi dan jejak api membara. Cocok untuk pemain agresif yang berani ambil risiko.";
    phoenix.bodyR = 0.95f; phoenix.bodyG = 0.25f; phoenix.bodyB = 0.1f;
    phoenix.wingR = 1.0f; phoenix.wingG = 0.55f; phoenix.wingB = 0.05f;
    phoenix.trailR = 1.0f; phoenix.trailG = 0.45f; phoenix.trailB = 0.1f;
    phoenix.sizeMod = 0.95f; phoenix.flapMod = 1.08f;
    phoenix.agilityStars = 4; phoenix.powerStars = 5;
    phoenix.price = 150;
    phoenix.lore = "Ditemukan di puncak gunung berapi, Ember menyerap panas bumi ke dalam bulunya sejak menetas.";
    phoenix.passive = "Pasif: Api Membara - lompatan lebih tinggi, jejak api saat terbang.";
    phoenix.rarity = Rarity::RARE;
    phoenix.statSpeed = 80; phoenix.statPower = 85; phoenix.statDefense = 45; phoenix.statHealth = 55; phoenix.statAgility = 75;
    characters.push_back(phoenix);

    Character frost;
    frost.name = "Glacia";
    frost.title = "Si Elang Es";
    frost.description = "Tenang, stabil, dan mudah dikendalikan berkat lompatan yang lebih halus. Jejak kristal esnya memukau di setiap kepakan.";
    frost.bodyR = 0.55f; frost.bodyG = 0.8f; frost.bodyB = 0.95f;
    frost.wingR = 0.3f; frost.wingG = 0.55f; frost.wingB = 0.85f;
    frost.trailR = 0.6f; frost.trailG = 0.85f; frost.trailB = 1.0f;
    frost.sizeMod = 1.1f; frost.flapMod = 0.92f;
    frost.agilityStars = 2; frost.powerStars = 3;
    frost.price = 250;
    frost.lore = "Lahir di puncak es abadi, Glacia bergerak tenang seperti angin salju yang tak pernah terburu-buru.";
    frost.passive = "Pasif: Sayap Kristal - lompatan lebih halus, badan lebih tahan benturan.";
    frost.rarity = Rarity::EPIC;
    frost.statSpeed = 45; frost.statPower = 60; frost.statDefense = 85; frost.statHealth = 80; frost.statAgility = 35;
    characters.push_back(frost);

    Character shadow;
    shadow.name = "Nyx";
    shadow.title = "Gagak Bayangan";
    shadow.description = "Kecil, gesit, dan sulit tersentuh rintangan. Jejak ungu gelapnya cocok untuk pemain berpengalaman yang mengejar skor tinggi.";
    shadow.bodyR = 0.35f; shadow.bodyG = 0.15f; shadow.bodyB = 0.4f;
    shadow.wingR = 0.55f; shadow.wingG = 0.2f; shadow.wingB = 0.65f;
    shadow.trailR = 0.7f; shadow.trailG = 0.3f; shadow.trailB = 0.9f;
    shadow.sizeMod = 0.85f; shadow.flapMod = 1.0f;
    shadow.agilityStars = 5; shadow.powerStars = 2;
    shadow.price = 400;
    shadow.lore = "Muncul hanya saat senja, Nyx adalah legenda di kalangan penerbang - jarang terlihat, mustahil dikejar.";
    shadow.passive = "Pasif: Bayangan Tipis - tubuh lebih kecil, lebih sulit tersentuh rintangan.";
    shadow.rarity = Rarity::LEGENDARY;
    shadow.statSpeed = 90; shadow.statPower = 40; shadow.statDefense = 35; shadow.statHealth = 45; shadow.statAgility = 95;
    characters.push_back(shadow);
}

void initAchievements() {
    achievements.clear();
    achievements.push_back(Achievement("First Flight", false));
    achievements.push_back(Achievement("Score 50", false));
    achievements.push_back(Achievement("Score 100", false));
    achievements.push_back(Achievement("Coin Collector", false));
    achievements.push_back(Achievement("Survive 5 Minutes", false));
    achievements.push_back(Achievement("No Damage", false));
    achievements.push_back(Achievement("Boss Slayer", false));
}

std::vector<std::string> recentUnlocks;
float recentUnlockTimer = 0.0f;

void unlockAchievement(const std::string &name) {
    for (auto &a : achievements) {
        if (a.name == name && !a.unlocked) {
            a.unlocked = true;
            recentUnlocks.push_back(name);
            recentUnlockTimer = 3.0f;
        }
    }
}

// Mengecek pencapaian berdasarkan state permainan saat ini
void checkAchievements() {
    if (pipesPassed >= 1) unlockAchievement("First Flight");
    if (score >= 50) unlockAchievement("Score 50");
    if (score >= 100) unlockAchievement("Score 100");
    if (coins >= 100) unlockAchievement("Coin Collector");
    if (gameTime >= 300.0f) unlockAchievement("Survive 5 Minutes");
    // No Damage: bertahan minimal 60 detik tanpa pernah terkena rintangan
    if (noHitTimer >= 60.0f) unlockAchievement("No Damage");
}

// =========================================================================
// MISSION SYSTEM
// =========================================================================

void pickRandomMission() {
    int r = rand() % 4;
    Mission m;
    switch (r) {
        case 0:
            m.type = 0; m.description = "Lewati 10 pipa"; m.targetInt = 10; break;
        case 1:
            m.type = 1; m.description = "Kumpulkan 20 coin"; m.targetInt = 20; break;
        case 2:
            m.type = 2; m.description = "Bertahan selama 2 menit"; m.targetTime = 120.0f; break;
        case 3:
            m.type = 3; m.description = "Jangan terkena rintangan selama 1 menit"; m.targetTime = 60.0f; break;
    }
    m.progressInt = 0;
    m.progressTime = 0.0f;
    m.completed = false;
    currentMission = m;
}

// Update progres misi aktif berdasarkan event permainan
void updateMissionProgress(float dt) {
    if (currentMission.completed) return;
    switch (currentMission.type) {
        case 0: currentMission.progressInt = pipesPassed; break;
        case 1: currentMission.progressInt = coins; break;
        case 2: currentMission.progressTime = gameTime; break;
        case 3: currentMission.progressTime = noHitTimer; break;
    }

    bool done = false;
    if (currentMission.type == 0 || currentMission.type == 1) {
        done = currentMission.progressInt >= currentMission.targetInt;
    } else {
        done = currentMission.progressTime >= currentMission.targetTime;
    }

    if (done) {
        currentMission.completed = true;
        score += 25; // bonus score
        pickRandomMission();
    }
}

// =========================================================================
// PIPE SYSTEM
// =========================================================================

// Faktor kesulitan tambahan yang meningkat terus menerus seiring waktu
// bermain (DIFFICULTY SYSTEM: semakin lama bermain, semakin sulit),
// terpisah dari kenaikan level berbasis skor.
float getTimeDifficultyFactor() {
    // Setiap 15 detik bermain, kesulitan sedikit meningkat, dengan batas atas
    // agar permainan tetap dapat dimainkan.
    float factor = 1.0f + std::min(1.2f, gameTime / 15.0f * 0.05f);
    return factor;
}

// Menentukan kecepatan pipa & rintangan berdasarkan level saat ini DAN lama waktu bermain
float getWorldSpeed() {
    float base = (160.0f + static_cast<float>(level - 1) * 18.0f) * getTimeDifficultyFactor() * difficultySpeedMult();
    if (slowMotionActive) base *= 0.45f;
    return base;
}

float getPipeGapHeight() {
    float gap = (210.0f - static_cast<float>(level - 1) * 10.0f) / getTimeDifficultyFactor() * difficultyGapMult();
    return std::max(110.0f, gap);
}

void spawnPipe() {
    Pipe p;
    p.x = static_cast<float>(WIN_W) + 60.0f;
    p.gapHeight = getPipeGapHeight();
    float margin = 90.0f;
    p.gapY = randRange(GROUND_Y + margin + p.gapHeight / 2.0f,
                        static_cast<float>(WIN_H) - margin - p.gapHeight / 2.0f);
    p.scored = false;
    pipes.push_back(p);
}

void drawPipe(const Pipe &p) {
    const WorldTheme &wt = worldThemes[currentWorld];
    glColor3f(wt.pipeBodyR, wt.pipeBodyG, wt.pipeBodyB);
    float topH = (p.gapY + p.gapHeight / 2.0f);
    float bottomY = p.gapY - p.gapHeight / 2.0f;
    // pipa atas
    drawRect(p.x, topH, p.width, static_cast<float>(WIN_H) - topH);
    // pipa bawah
    drawRect(p.x, GROUND_Y, p.width, bottomY - GROUND_Y);
    glColor3f(wt.pipeEdgeR, wt.pipeEdgeG, wt.pipeEdgeB);
    drawRectOutline(p.x, topH, p.width, static_cast<float>(WIN_H) - topH);
    drawRectOutline(p.x, GROUND_Y, p.width, bottomY - GROUND_Y);
    // bibir pipa
    glColor3f(wt.pipeLipR, wt.pipeLipG, wt.pipeLipB);
    drawRect(p.x - 5.0f, topH - 22.0f, p.width + 10.0f, 22.0f);
    drawRect(p.x - 5.0f, bottomY, p.width + 10.0f, 22.0f);
    glColor3f(1, 1, 1);
}

void updatePipes(float dt) {
    float speed = getWorldSpeed();
    for (auto &p : pipes) {
        p.x -= speed * dt;
        if (!p.scored && p.x + p.width < bird.x) {
            p.scored = true;
            pipesPassed++;
            combo++;
            comboMax = std::max(comboMax, combo);
            int comboBonus = 1 + (combo / 3);
            int upgradeLvl = (!characters.empty() && selectedCharacter < static_cast<int>(charUpgradeLevel.size()))
                                  ? charUpgradeLevel[selectedCharacter] : 0;
            int gained = (doubleScoreActive ? 2 : 1) * comboBonus + upgradeLvl;
            score += gained;
        }
    }
    pipes.erase(std::remove_if(pipes.begin(), pipes.end(),
        [](const Pipe &p) { return p.x + p.width < -50.0f; }), pipes.end());
}

// =========================================================================
// OBSTACLE SYSTEM (8 jenis rintangan tambahan)
// =========================================================================

// Menentukan jenis rintangan mana yang aktif berdasarkan level saat ini
bool isObstacleTypeUnlocked(ObstacleType type) {
    int idx = static_cast<int>(type);
    // Level 4: rintangan tambahan mulai muncul, level 5: semua aktif
    if (level < 4) return false;
    if (level == 4) return idx < 3; // sebagian rintangan
    return true; // level 5+ semua aktif
}

void spawnObstacle() {
    std::vector<ObstacleType> available;
    for (int i = 0; i < 8; ++i) {
        ObstacleType t = static_cast<ObstacleType>(i);
        if (isObstacleTypeUnlocked(t)) available.push_back(t);
    }
    if (available.empty()) return;

    Obstacle o;
    o.type = available[rand() % available.size()];
    o.x = static_cast<float>(WIN_W) + 50.0f;
    o.baseY = randRange(GROUND_Y + 100.0f, static_cast<float>(WIN_H) - 100.0f);
    o.y = o.baseY;
    o.phase = randRange(0.0f, 6.28f);
    o.alive = true;

    switch (o.type) {
        case ObstacleType::ENEMY_BIRD:
            o.vx = -randRange(150.0f, 320.0f); // kecepatan acak
            o.size = 16.0f;
            break;
        case ObstacleType::DRONE:
            o.vx = -getWorldSpeed() * 0.9f;
            o.size = 18.0f;
            break;
        case ObstacleType::BALLOON:
            o.vx = -getWorldSpeed() * 0.6f;
            o.size = 22.0f;
            break;
        case ObstacleType::WINDMILL:
            o.vx = -getWorldSpeed();
            o.size = 30.0f;
            o.y = GROUND_Y + 40.0f;
            o.baseY = o.y;
            break;
        case ObstacleType::FLOATING_ROCK:
            o.vx = -getWorldSpeed() * 1.1f;
            o.size = 20.0f;
            break;
        case ObstacleType::SPIKE:
            o.vx = -getWorldSpeed();
            o.size = 16.0f;
            // duri menempel di atas atau bawah
            o.y = (rand() % 2 == 0) ? static_cast<float>(WIN_H) - 30.0f : GROUND_Y + 30.0f;
            o.baseY = o.y;
            break;
        case ObstacleType::STORM_CLOUD:
            o.vx = -getWorldSpeed() * 0.5f;
            o.size = 34.0f;
            o.y = randRange(400.0f, 540.0f);
            o.baseY = o.y;
            break;
        case ObstacleType::ROCKET:
            o.vx = -randRange(420.0f, 620.0f); // sangat cepat
            o.size = 18.0f;
            break;
    }
    obstacles.push_back(o);
}

void updateObstacle(Obstacle &o, float dt) {
    o.phase += dt * 3.0f;
    o.x += o.vx * (slowMotionActive ? 0.45f : 1.0f) * dt;

    switch (o.type) {
        case ObstacleType::ENEMY_BIRD:
            o.y = o.baseY + sinf(o.phase) * 30.0f;
            break;
        case ObstacleType::DRONE:
            // gerak zig-zag
            o.y = o.baseY + sinf(o.phase * 2.5f) * 60.0f;
            break;
        case ObstacleType::BALLOON:
            // naik turun perlahan
            o.y = o.baseY + sinf(o.phase * 0.8f) * 80.0f;
            break;
        case ObstacleType::WINDMILL:
            o.rotation += dt * 220.0f;
            break;
        case ObstacleType::FLOATING_ROCK:
            // gerak horizontal murni, sedikit oscilasi vertikal kecil
            o.y = o.baseY + sinf(o.phase * 0.5f) * 8.0f;
            break;
        case ObstacleType::SPIKE:
            break; // statis vertikal, hanya bergerak horizontal
        case ObstacleType::STORM_CLOUD:
            o.y = o.baseY + sinf(o.phase * 0.4f) * 15.0f;
            o.lightningTimer -= dt;
            if (o.lightningTimer <= 0.0f && randRange(0.0f, 1.0f) < 0.01f) {
                o.lightningTimer = 1.0f;
                FireBall bolt; // digunakan kembali sebagai representasi petir jatuh
                bolt.x = o.x;
                bolt.y = o.y - 10.0f;
                bolt.vx = 0.0f;
                bolt.vy = -500.0f;
                fireballs.push_back(bolt);
            }
            break;
        case ObstacleType::ROCKET:
            break; // lurus horizontal cepat
    }
}

void drawObstacle(const Obstacle &o) {
    switch (o.type) {
        case ObstacleType::ENEMY_BIRD: {
            glColor3f(0.6f, 0.15f, 0.15f);
            drawCircle(o.x, o.y, o.size, 16);
            float flap = sinf(o.phase * 3.0f) * 8.0f;
            glColor3f(0.4f, 0.1f, 0.1f);
            drawTriangle(o.x - 6.0f, o.y, o.x - o.size - 4.0f, o.y + flap, o.x - 6.0f, o.y - 8.0f);
            glColor3f(1.0f, 0.6f, 0.0f);
            drawTriangle(o.x + o.size - 3.0f, o.y + 2.0f, o.x + o.size + 8.0f, o.y, o.x + o.size - 3.0f, o.y - 3.0f);
            break;
        }
        case ObstacleType::DRONE: {
            glColor3f(0.2f, 0.2f, 0.25f);
            drawRect(o.x - o.size, o.y - 6.0f, o.size * 2.0f, 12.0f);
            glColor3f(0.5f, 0.7f, 0.9f);
            float spin = o.phase * 20.0f;
            drawCircleOutline(o.x - o.size, o.y + 8.0f, 8.0f + sinf(spin) * 1.5f, 10);
            drawCircleOutline(o.x + o.size, o.y + 8.0f, 8.0f + sinf(spin) * 1.5f, 10);
            glColor3f(1.0f, 0.0f, 0.0f);
            drawCircle(o.x, o.y, 3.0f, 8);
            break;
        }
        case ObstacleType::BALLOON: {
            glColor3f(0.9f, 0.3f, 0.5f);
            drawCircle(o.x, o.y, o.size, 20);
            glColor3f(0.5f, 0.5f, 0.5f);
            glLineWidth(1.5f);
            glBegin(GL_LINES);
            glVertex2f(o.x, o.y - o.size);
            glVertex2f(o.x, o.y - o.size - 18.0f);
            glEnd();
            drawRect(o.x - 6.0f, o.y - o.size - 26.0f, 12.0f, 8.0f);
            break;
        }
        case ObstacleType::WINDMILL: {
            glColor3f(0.75f, 0.75f, 0.75f);
            drawRect(o.x - 5.0f, GROUND_Y, 10.0f, o.y - GROUND_Y);
            glPushMatrix();
            glTranslatef(o.x, o.y, 0.0f);
            glRotatef(o.rotation, 0, 0, 1);
            glColor3f(0.9f, 0.9f, 0.95f);
            for (int i = 0; i < 4; ++i) {
                glPushMatrix();
                glRotatef(90.0f * i, 0, 0, 1);
                drawTriangle(0.0f, 0.0f, o.size, 8.0f, o.size, -8.0f);
                glPopMatrix();
            }
            glColor3f(0.3f, 0.3f, 0.3f);
            drawCircle(0.0f, 0.0f, 5.0f, 10);
            glPopMatrix();
            break;
        }
        case ObstacleType::FLOATING_ROCK: {
            glColor3f(0.45f, 0.4f, 0.38f);
            drawCircle(o.x, o.y, o.size, 10);
            glColor3f(0.3f, 0.28f, 0.25f);
            drawCircleOutline(o.x, o.y, o.size, 10);
            break;
        }
        case ObstacleType::SPIKE: {
            glColor3f(0.5f, 0.5f, 0.55f);
            bool top = o.y > (WIN_H / 2.0f);
            float dir = top ? -1.0f : 1.0f;
            for (int i = -1; i <= 1; ++i) {
                float bx = o.x + i * 14.0f;
                drawTriangle(bx - 8.0f, o.y, bx + 8.0f, o.y, bx, o.y + dir * o.size);
            }
            break;
        }
        case ObstacleType::STORM_CLOUD: {
            glColor4f(0.35f, 0.35f, 0.4f, 0.95f);
            drawCircle(o.x, o.y, o.size * 0.6f, 14);
            drawCircle(o.x - o.size * 0.5f, o.y - 4.0f, o.size * 0.5f, 14);
            drawCircle(o.x + o.size * 0.5f, o.y - 4.0f, o.size * 0.5f, 14);
            glColor3f(1.0f, 1.0f, 0.4f);
            if (o.lightningTimer > 0.7f) {
                drawTriangle(o.x - 4.0f, o.y - o.size * 0.6f, o.x + 4.0f, o.y - o.size * 0.6f, o.x - 8.0f, o.y - o.size * 1.3f);
            }
            break;
        }
        case ObstacleType::ROCKET: {
            glColor3f(0.8f, 0.1f, 0.1f);
            drawTriangle(o.x + o.size, o.y, o.x - o.size, o.y + 10.0f, o.x - o.size, o.y - 10.0f);
            glColor3f(1.0f, 0.6f, 0.0f);
            drawTriangle(o.x - o.size, o.y + 6.0f, o.x - o.size - 14.0f, o.y, o.x - o.size, o.y - 6.0f);
            break;
        }
    }
    glColor3f(1, 1, 1);
}

void updateObstacles(float dt) {
    for (auto &o : obstacles) {
        updateObstacle(o, dt);
    }
    for (auto &o : obstacles) {
        if (o.alive && o.x < bird.x - 60.0f) {
            // sudah lewat -> hitung sebagai dihindari jika belum terkena
        }
    }
    obstacles.erase(std::remove_if(obstacles.begin(), obstacles.end(),
        [](const Obstacle &o) { return o.x < -80.0f || !o.alive; }), obstacles.end());

    // update petir jatuh dari awan badai
    for (auto &f : fireballs) {
        f.x += f.vx * dt;
        f.y += f.vy * dt;
        if (f.y < GROUND_Y) f.alive = false;
    }
    fireballs.erase(std::remove_if(fireballs.begin(), fireballs.end(),
        [](const FireBall &f) { return !f.alive; }), fireballs.end());
}

void drawFireballs() {
    glColor3f(1.0f, 1.0f, 0.3f);
    for (auto &f : fireballs) {
        drawCircle(f.x, f.y, 5.0f, 8);
    }
    glColor3f(1, 1, 1);
}

// =========================================================================
// POWER UP SYSTEM
// =========================================================================

void spawnPowerUp() {
    PowerUpItem p;
    p.type = static_cast<PowerUpType>(rand() % 6);
    p.x = static_cast<float>(WIN_W) + 40.0f;
    p.y = randRange(GROUND_Y + 80.0f, static_cast<float>(WIN_H) - 80.0f);
    p.alive = true;
    p.bobPhase = randRange(0.0f, 6.28f);
    powerUps.push_back(p);
}

void getPowerUpColor(PowerUpType type, float &r, float &g, float &b) {
    switch (type) {
        case PowerUpType::SHIELD:       r = 0.3f; g = 0.7f; b = 1.0f; break;
        case PowerUpType::HEART:        r = 1.0f; g = 0.2f; b = 0.35f; break;
        case PowerUpType::SLOW_MOTION:  r = 0.6f; g = 0.4f; b = 0.9f; break;
        case PowerUpType::DOUBLE_SCORE: r = 1.0f; g = 0.85f; b = 0.1f; break;
        case PowerUpType::TINY_BIRD:    r = 0.4f; g = 0.9f; b = 0.5f; break;
        case PowerUpType::COIN_MAGNET:  r = 0.9f; g = 0.6f; b = 0.2f; break;
    }
}

char getPowerUpSymbol(PowerUpType type) {
    switch (type) {
        case PowerUpType::SHIELD: return 'S';
        case PowerUpType::HEART: return 'H';
        case PowerUpType::SLOW_MOTION: return 'T';
        case PowerUpType::DOUBLE_SCORE: return '2';
        case PowerUpType::TINY_BIRD: return 't';
        case PowerUpType::COIN_MAGNET: return 'M';
    }
    return '?';
}

void drawPowerUps() {
    for (auto &p : powerUps) {
        float bob = sinf(p.bobPhase) * 6.0f;
        float r, g, b;
        getPowerUpColor(p.type, r, g, b);
        glColor3f(r, g, b);
        drawCircle(p.x, p.y + bob, p.radius, 16);
        glColor3f(1, 1, 1);
        drawCircleOutline(p.x, p.y + bob, p.radius, 16);
        std::string sym(1, getPowerUpSymbol(p.type));
        drawText(p.x - 4.0f, p.y + bob - 6.0f, sym, GLUT_BITMAP_HELVETICA_12);
    }
}

// Menerapkan efek power up yang diambil oleh burung
void applyPowerUp(PowerUpType type) {
    switch (type) {
        case PowerUpType::SHIELD:
            shieldActive = true;
            shieldTimer = 5.0f;
            break;
        case PowerUpType::HEART:
            if (lives < maxLives) lives++;
            break;
        case PowerUpType::SLOW_MOTION:
            slowMotionActive = true;
            slowMotionTimer = 5.0f;
            break;
        case PowerUpType::DOUBLE_SCORE:
            doubleScoreActive = true;
            doubleScoreTimer = 10.0f;
            break;
        case PowerUpType::TINY_BIRD:
            tinyBirdActive = true;
            tinyBirdTimer = 8.0f;
            bird.tiny = true;
            bird.radius = 10.0f;
            break;
        case PowerUpType::COIN_MAGNET:
            coinMagnetActive = true;
            coinMagnetTimer = itemMagnetBoost ? 13.0f : 8.0f;
            break;
    }
}

void updatePowerUpTimers(float dt) {
    if (shieldActive) { shieldTimer -= dt; if (shieldTimer <= 0) shieldActive = false; }
    if (slowMotionActive) { slowMotionTimer -= dt; if (slowMotionTimer <= 0) slowMotionActive = false; }
    if (doubleScoreActive) { doubleScoreTimer -= dt; if (doubleScoreTimer <= 0) doubleScoreActive = false; }
    if (tinyBirdActive) {
        tinyBirdTimer -= dt;
        if (tinyBirdTimer <= 0) { tinyBirdActive = false; bird.tiny = false; bird.radius = 18.0f; }
    }
    if (coinMagnetActive) { coinMagnetTimer -= dt; if (coinMagnetTimer <= 0) coinMagnetActive = false; }
}

void updatePowerUps(float dt) {
    float speed = getWorldSpeed();
    for (auto &p : powerUps) {
        p.x -= speed * dt;
        p.bobPhase += dt * 4.0f;
        if (p.alive && circleCircleCollide(bird.x, bird.y, bird.radius, p.x, p.y + sinf(p.bobPhase) * 6.0f, p.radius)) {
            applyPowerUp(p.type);
            spawnParticles(p.x, p.y, 1.0f, 1.0f, 0.4f, 14);
            p.alive = false;
        }
    }
    powerUps.erase(std::remove_if(powerUps.begin(), powerUps.end(),
        [](const PowerUpItem &p) { return !p.alive || p.x < -50.0f; }), powerUps.end());
}

// =========================================================================
// COIN SYSTEM
// =========================================================================

void spawnCoin() {
    Coin c;
    c.x = static_cast<float>(WIN_W) + 30.0f;
    c.y = randRange(GROUND_Y + 70.0f, static_cast<float>(WIN_H) - 70.0f);
    c.alive = true;
    c.spinPhase = 0.0f;
    coinList.push_back(c);
}

void drawCoins() {
    glColor3f(1.0f, 0.85f, 0.1f);
    for (auto &c : coinList) {
        float squish = fabsf(cosf(c.spinPhase));
        glPushMatrix();
        glTranslatef(c.x, c.y, 0.0f);
        glScalef(squish, 1.0f, 1.0f);
        drawCircle(0.0f, 0.0f, c.radius, 16);
        glColor3f(0.8f, 0.6f, 0.05f);
        drawCircleOutline(0.0f, 0.0f, c.radius, 16);
        glColor3f(1.0f, 0.85f, 0.1f);
        glPopMatrix();
    }
    glColor3f(1, 1, 1);
}

void updateCoins(float dt) {
    float speed = getWorldSpeed();
    for (auto &c : coinList) {
        c.spinPhase += dt * 4.0f;
        // Coin Magnet: tertarik ke arah burung
        if (coinMagnetActive) {
            float dx = bird.x - c.x;
            float dy = bird.y - c.y;
            float dist = sqrtf(dx * dx + dy * dy);
            if (dist < (itemMagnetBoost ? 320.0f : 220.0f) && dist > 1.0f) {
                c.x += (dx / dist) * 260.0f * dt;
                c.y += (dy / dist) * 260.0f * dt;
            } else {
                c.x -= speed * dt;
            }
        } else {
            c.x -= speed * dt;
        }
        if (c.alive && circleCircleCollide(bird.x, bird.y, bird.radius, c.x, c.y, c.radius)) {
            c.alive = false;
            int gained = itemCoinBooster ? 2 : 1;
            coins += gained;
            walletCoins += gained;
            score += (doubleScoreActive ? 2 : 1);
            spawnParticles(c.x, c.y, 1.0f, 0.85f, 0.1f, 10);
            // TODO: Play Coin Sound
        }
    }
    coinList.erase(std::remove_if(coinList.begin(), coinList.end(),
        [](const Coin &c) { return !c.alive || c.x < -40.0f; }), coinList.end());
}

// =========================================================================
// BOSS SYSTEM
// =========================================================================

void spawnBoss() {
    boss.active = true;
    boss.x = static_cast<float>(WIN_W) - 140.0f;
    boss.baseY = WIN_H / 2.0f;
    boss.y = boss.baseY;
    boss.phase = 0.0f;
    boss.hp = 10 + (level / 5) * 4;
    boss.maxHp = boss.hp;
    boss.shootTimer = 1.5f;
    boss.callTimer = 3.0f;
    boss.orbTimer = 1.6f;
    boss.surviveTimer = 0.0f;
    boss.requiredSurvive = 999.0f; // bertahan saja tidak lagi cukup; harus mengumpulkan orb
    bossOrbs.clear();
    // Bersihkan rintangan lain saat boss muncul agar fokus ke boss
    obstacles.clear();
    pipes.clear();
}

void updateBoss(float dt) {
    if (!boss.active) return;
    boss.phase += dt;
    boss.y = boss.baseY + sinf(boss.phase * 1.2f) * 130.0f;
    boss.surviveTimer += dt;

    boss.shootTimer -= dt;
    if (boss.shootTimer <= 0.0f) {
        boss.shootTimer = 1.4f;
        FireBall fb;
        fb.x = boss.x;
        fb.y = boss.y;
        float dx = bird.x - boss.x;
        float dy = bird.y - boss.y;
        float dist = sqrtf(dx * dx + dy * dy);
        float spd = 260.0f;
        fb.vx = (dx / dist) * spd;
        fb.vy = (dy / dist) * spd;
        fireballs.push_back(fb);
    }

    boss.callTimer -= dt;
    if (boss.callTimer <= 0.0f) {
        boss.callTimer = 4.0f;
        Obstacle o;
        o.type = ObstacleType::ENEMY_BIRD;
        o.x = boss.x - 10.0f;
        o.baseY = boss.y + randRange(-60.0f, 60.0f);
        o.y = o.baseY;
        o.vx = -randRange(180.0f, 260.0f);
        o.size = 16.0f;
        o.phase = 0.0f;
        obstacles.push_back(o);
    }

    // --- Orb Emas: cara utama melukai & mengalahkan boss ---
    boss.orbTimer -= dt;
    if (boss.orbTimer <= 0.0f) {
        boss.orbTimer = randRange(1.8f, 2.6f);
        BossOrb orb;
        orb.x = boss.x - 70.0f;
        orb.y = boss.y + randRange(-90.0f, 90.0f);
        orb.vx = -randRange(90.0f, 130.0f);
        orb.vy = randRange(-20.0f, 20.0f);
        orb.phase = 0.0f;
        orb.alive = true;
        bossOrbs.push_back(orb);
    }
    for (auto &orb : bossOrbs) {
        if (!orb.alive) continue;
        orb.phase += dt * 4.0f;
        orb.x += orb.vx * dt;
        orb.y += orb.vy * dt + sinf(orb.phase) * 12.0f * dt;
        if (orb.x < -30.0f) orb.alive = false;
        if (circleCircleCollide(bird.x, bird.y, bird.radius, orb.x, orb.y, orb.radius)) {
            orb.alive = false;
            boss.hp -= 1;
            score += 8;
            spawnParticles(orb.x, orb.y, 1.0f, 0.9f, 0.2f, 14);
            screenShakeTimer = 0.12f;
            screenShakeMag = 3.5f;
        }
    }
    bossOrbs.erase(std::remove_if(bossOrbs.begin(), bossOrbs.end(),
                                   [](const BossOrb &o) { return !o.alive; }),
                    bossOrbs.end());

    // Boss dikalahkan jika HP habis (via orb) — atau bertahan sangat lama sebagai jaring pengaman
    if (boss.hp <= 0 || boss.surviveTimer >= boss.requiredSurvive) {
        boss.active = false;
        bossOrbs.clear();
        bossesDefeatedThisRun++;
        score += 150;
        walletCoins += 40;
        coins += 6;
        spawnParticles(boss.x, boss.y, 1.0f, 0.3f, 0.3f, 50);
        spawnParticles(boss.x, boss.y, 1.0f, 0.85f, 0.2f, 30);
        screenShakeTimer = 0.5f;
        screenShakeMag = 16.0f;
        unlockAchievement("Boss Slayer");
        advanceWorld(); // Priority 2: dunia baru setelah tiap boss dikalahkan
    }
}

void drawBossOrbs() {
    for (auto &orb : bossOrbs) {
        if (!orb.alive) continue;
        float pulse = 1.0f + sinf(orb.phase) * 0.2f;
        glColor4f(1.0f, 0.85f, 0.2f, 0.35f);
        drawCircle(orb.x, orb.y, orb.radius * 1.8f * pulse, 16);
        glColor3f(1.0f, 0.9f, 0.3f);
        drawCircle(orb.x, orb.y, orb.radius * pulse, 14);
        glColor3f(1.0f, 1.0f, 0.8f);
        drawCircleOutline(orb.x, orb.y, orb.radius * pulse, 14);
    }
    glColor3f(1, 1, 1);
}

// (Bar HP boss lama sudah digantikan oleh versi ringkas di drawTopRightStatus())

// Animasi transisi dunia: flash warna yang memudar + pita nama dunia baru.
// Flash ini juga berguna menutupi pergantian warna latar/tanah/pipa secara
// instan agar terasa seperti transisi yang disengaja, bukan "loncatan".
void drawWorldTransition() {
    if (worldTransitionTimer <= 0.0f) return;
    const WorldTheme &wt = worldThemes[currentWorld];
    float t = 1.0f - (worldTransitionTimer / WORLD_TRANSITION_DURATION); // 0..1

    // Flash cepat di awal (0..0.35), lalu memudar habis di akhir (0.35..1)
    float flashAlpha = (t < 0.35f) ? (t / 0.35f) : std::max(0.0f, 1.0f - (t - 0.35f) / 0.65f);
    glColor4f(wt.accentR, wt.accentG, wt.accentB, flashAlpha * 0.55f);
    drawRect(0.0f, 0.0f, static_cast<float>(WIN_W), static_cast<float>(WIN_H));

    // Pita nama dunia: masuk lalu keluar, mengambang di tengah layar
    float bannerAlpha = (t < 0.15f) ? (t / 0.15f) : (t > 0.75f ? std::max(0.0f, 1.0f - (t - 0.75f) / 0.25f) : 1.0f);
    float bannerW = 360.0f;
    float bx = WIN_W / 2.0f - bannerW / 2.0f;
    float by = WIN_H / 2.0f + 40.0f + (1.0f - bannerAlpha) * 20.0f;
    drawRoundedPanel(bx, by, bannerW, 56.0f, 18.0f, 0.04f, 0.04f, 0.08f, 0.75f * bannerAlpha);
    drawRoundedPanelOutline(bx, by, bannerW, 56.0f, 18.0f, wt.accentR, wt.accentG, wt.accentB, bannerAlpha);
    std::string label = std::string(tr("DUNIA BARU: ", "NEW WORLD: ")) + tr(wt.nameId.c_str(), wt.nameEn.c_str());
    float tw = static_cast<float>(label.size()) * 9.5f;
    drawTextShadow(WIN_W / 2.0f - tw / 2.0f, by + 20.0f, label, GLUT_BITMAP_HELVETICA_18, 1.0f, 1.0f, 1.0f, 0.5f);
    glColor3f(1, 1, 1);
}

void drawBoss() {
    if (!boss.active) return;
    const WorldTheme &wt = worldThemes[currentWorld];
    glPushMatrix();
    glTranslatef(boss.x, boss.y, 0.0f);
    glColor3f(wt.accentR * 0.6f + 0.1f, wt.accentG * 0.2f + 0.05f, wt.accentB * 0.6f + 0.1f);
    drawCircle(0.0f, 0.0f, 46.0f, 26);
    glColor3f(wt.accentR * 0.25f, wt.accentG * 0.1f, wt.accentB * 0.25f);
    drawCircleOutline(0.0f, 0.0f, 46.0f, 26);
    glColor3f(1.0f, 1.0f, 1.0f);
    drawCircle(-14.0f, 10.0f, 9.0f, 12);
    drawCircle(14.0f, 10.0f, 9.0f, 12);
    glColor3f(wt.accentR, wt.accentG * 0.3f, wt.accentB * 0.3f);
    drawCircle(-14.0f, 10.0f, 4.0f, 8);
    drawCircle(14.0f, 10.0f, 4.0f, 8);
    glColor3f(wt.accentR * 0.4f, wt.accentG * 0.1f, wt.accentB * 0.4f);
    drawTriangle(-20.0f, -10.0f, 20.0f, -10.0f, 0.0f, -30.0f);
    glPopMatrix();
    glColor3f(1, 1, 1);
}

// =========================================================================
// LEVEL SYSTEM
// =========================================================================

void updateLevel() {
    int newLevel = 1 + (score / 20);
    if (newLevel != level) {
        level = newLevel;
        spawnParticles(bird.x, bird.y, 0.3f, 1.0f, 0.3f, 20);
        // Boss muncul setiap level kelipatan 5
        if (level % 5 == 0 && !boss.active) {
            spawnBoss();
        }
    }
}

// =========================================================================
// RESET / GAME OVER
// =========================================================================

void resetGame() {
    resetBird();
    pipes.clear();
    obstacles.clear();
    powerUps.clear();
    coinList.clear();
    particles.clear();
    fireballs.clear();

    score = 0;
    coins = 0;
    level = 1;
    lives = itemExtraLife ? 4 : 3;
    maxLives = itemExtraLife ? 4 : 3;
    combo = 0;
    comboMax = 0;
    gameTime = 0.0f;
    noHitTimer = 0.0f;
    pipesPassed = 0;
    obstaclesAvoided = 0;

    invincible = false;
    invincibleTimer = 0.0f;
    shieldActive = itemHeadStartShield;
    shieldTimer = itemHeadStartShield ? 5.0f : 0.0f;
    slowMotionActive = false;
    doubleScoreActive = false;
    tinyBirdActive = false;
    coinMagnetActive = false;

    boss = Boss();
    bossOrbs.clear();
    bossesDefeatedThisRun = 0;
    currentWorld = 0;
    worldTransitionTimer = 0.0f;

    pipeSpawnTimer = 0.0f;
    obstacleSpawnTimer = 0.0f;
    powerUpSpawnTimer = 0.0f;
    coinSpawnTimer = 0.0f;

    timeOfDay = TimeOfDay::MORNING;
    dayCycleTimer = 0.0f;
    isRaining = false;
    isStorming = false;

    pickRandomMission();
    initBackgroundDecor();
}

void triggerGameOver() {
    gameState = GameState::GAMEOVER;
    backTarget = GameState::MENU;
    gameOverSelection = 0;
    newHighScoreFlag = (score > highScore);
    if (score > highScore) highScore = score;

    LeaderboardEntry entry;
    entry.score = score;
    entry.coins = coins;
    entry.characterName = (!characters.empty() && selectedCharacter < static_cast<int>(characters.size()))
                               ? characters[selectedCharacter].name : "Robin";
    entry.timeSurvived = gameTime;
    entry.highestCombo = comboMax;
    entry.bossesDefeated = bossesDefeatedThisRun;
    addLeaderboardScore(entry);

    saveGameData();
    screenShakeTimer = 0.45f;
    screenShakeMag = 14.0f;
    // TODO: Play Game Over Sound
}

// Mengurangi nyawa akibat tabrakan, memicu invincibility sementara
void loseLife() {
    if (invincible) return;
    // TODO: Play Hit Sound
    if (shieldActive) {
        shieldActive = false; // shield menyerap 1 kali damage
        invincible = true;
        invincibleTimer = 1.0f;
        spawnParticles(bird.x, bird.y, 0.4f, 0.8f, 1.0f, 16);
        screenShakeTimer = 0.15f;
        screenShakeMag = 4.0f;
        return;
    }
    lives--;
    combo = 0;
    noHitTimer = 0.0f;
    // Ledakan kecil (partikel) saat kehilangan nyawa
    spawnParticles(bird.x, bird.y, 1.0f, 0.2f, 0.2f, 18);
    // Screen shake agar tabrakan terasa lebih berdampak
    screenShakeTimer = 0.35f;
    screenShakeMag = 10.0f;
    if (lives <= 0) {
        triggerGameOver();
    } else {
        invincible = true;
        invincibleTimer = 2.0f;
        // burung kembali ke posisi aman
        bird.y = WIN_H / 2.0f;
        bird.velY = 0.0f;
    }
}

// =========================================================================
// COLLISION CHECK UTAMA
// =========================================================================

void checkCollisions() {
    if (invincible) return;

    // Tabrakan dengan tanah
    if (bird.y - bird.radius <= GROUND_Y + 1.0f) {
        loseLife();
        return;
    }

    // Tabrakan dengan pipa
    for (auto &p : pipes) {
        float topH = (p.gapY + p.gapHeight / 2.0f);
        float bottomY = p.gapY - p.gapHeight / 2.0f;
        bool hitTop = circleRectCollide(bird.x, bird.y, bird.radius, p.x, topH, p.width, static_cast<float>(WIN_H) - topH);
        bool hitBottom = circleRectCollide(bird.x, bird.y, bird.radius, p.x, GROUND_Y, p.width, bottomY - GROUND_Y);
        if (hitTop || hitBottom) {
            loseLife();
            return;
        }
    }

    // Tabrakan dengan rintangan
    for (auto &o : obstacles) {
        if (!o.alive) continue;
        if (circleCircleCollide(bird.x, bird.y, bird.radius, o.x, o.y, o.size * 0.8f)) {
            o.alive = false;
            loseLife();
            return;
        }
    }

    // Tabrakan dengan bola api / petir
    for (auto &f : fireballs) {
        if (!f.alive) continue;
        if (circleCircleCollide(bird.x, bird.y, bird.radius, f.x, f.y, 6.0f)) {
            f.alive = false;
            loseLife();
            return;
        }
    }

    // Tabrakan dengan boss
    if (boss.active && circleCircleCollide(bird.x, bird.y, bird.radius, boss.x, boss.y, 46.0f)) {
        loseLife();
    }
}

// =========================================================================
// SPAWNING TIMER MANAGEMENT
// =========================================================================

void updateSpawners(float dt) {
    if (boss.active) return; // saat boss aktif, hentikan spawn rintangan biasa

    float speedFactor = slowMotionActive ? 1.3f : 1.0f;
    // Jumlah rintangan & pipa bertambah seiring waktu bermain (difficulty system)
    float timeDiff = getTimeDifficultyFactor();

    pipeSpawnTimer += dt;
    float pipeInterval = std::max(0.9f, (1.9f - static_cast<float>(level) * 0.08f) / timeDiff) * speedFactor;
    if (pipeSpawnTimer >= pipeInterval) {
        pipeSpawnTimer = 0.0f;
        spawnPipe();
    }

    if (level >= 4) {
        obstacleSpawnTimer += dt;
        float obstacleInterval = std::max(0.8f, (3.0f - static_cast<float>(level) * 0.1f) / timeDiff);
        if (obstacleSpawnTimer >= obstacleInterval) {
            obstacleSpawnTimer = 0.0f;
            spawnObstacle();
        }
    }

    powerUpSpawnTimer += dt;
    if (powerUpSpawnTimer >= 7.0f) {
        powerUpSpawnTimer = 0.0f;
        if (randRange(0.0f, 1.0f) < 0.7f) spawnPowerUp();
    }

    coinSpawnTimer += dt;
    if (coinSpawnTimer >= 2.2f) {
        coinSpawnTimer = 0.0f;
        spawnCoin();
    }
}

// =========================================================================
// HUD
// =========================================================================

void drawHearts(float startX, float startY, float scale = 1.0f) {
    for (int i = 0; i < maxLives; ++i) {
        float x = startX + i * 24.0f * scale;
        float y = startY;
        if (i < lives) glColor3f(1.0f, 0.28f, 0.38f);
        else glColor4f(1.0f, 1.0f, 1.0f, 0.22f);
        drawCircle(x, y, 5.5f * scale, 12);
        drawCircle(x + 6.5f * scale, y, 5.5f * scale, 12);
        drawTriangle(x - 5.5f * scale, y - 1.0f, x + 12.0f * scale, y - 1.0f, x + 3.25f * scale, y - 12.0f * scale);
        if (i < lives) { glColor4f(1, 1, 1, 0.5f); drawCircle(x - 1.5f * scale, y + 2.0f * scale, 1.6f * scale, 8); }
    }
    glColor3f(1, 1, 1);
}

// HUD_PANEL_ALPHA: opasitas seragam untuk seluruh panel HUD agar awan, boss
// dan partikel latar tidak pernah "tembus" ke belakang teks/ikon HUD.
const float HUD_PANEL_ALPHA = 0.82f;

// Panel kiri-atas: skor besar & jelas, coin di baris bawah dengan ikon koin.
void drawTopLeftPanel() {
    float panelW = 168.0f, panelH = 64.0f;
    float px = 14.0f, py = WIN_H - panelH - 12.0f;
    drawRoundedPanel(px, py, panelW, panelH, 14.0f, 0.04f, 0.04f, 0.07f, HUD_PANEL_ALPHA);
    drawRoundedPanelOutline(px, py, panelW, panelH, 14.0f, 1, 1, 1, 0.22f);

    glColor4f(0.75f, 0.85f, 1.0f, 0.85f);
    drawText(px + 14.0f, py + panelH - 16.0f, tr("SKOR", "SCORE"), GLUT_BITMAP_HELVETICA_10);
    std::ostringstream ss; ss << score;
    drawTextShadow(px + 14.0f, py + panelH - 36.0f, ss.str(), GLUT_BITMAP_HELVETICA_18, 1, 1, 1, 0.45f);

    // Ikon koin (lingkaran kuning kecil + outline) diikuti jumlah coin.
    float cx = px + 20.0f, cy = py + 15.0f;
    glColor3f(1.0f, 0.82f, 0.15f);
    drawCircle(cx, cy, 7.0f, 14);
    glColor4f(0.5f, 0.35f, 0.0f, 0.8f);
    drawCircleOutline(cx, cy, 7.0f, 14);
    glColor3f(1.0f, 0.9f, 0.4f);
    drawText(cx - 2.5f, cy - 3.5f, "$", GLUT_BITMAP_HELVETICA_10);
    std::ostringstream coinSs; coinSs << coins;
    glColor3f(1.0f, 0.88f, 0.3f);
    drawText(cx + 14.0f, cy - 5.0f, coinSs.str(), GLUT_BITMAP_HELVETICA_12);
    glColor3f(1, 1, 1);
}

// Panel level + dunia (tengah atas), kecil, tidak mengganggu jalur pipa.
void drawTopCenterLevel() {
    const WorldTheme &wt = worldThemes[currentWorld];
    std::ostringstream lvl;
    lvl << tr("LEVEL ", "LEVEL ") << level << "   \xE2\x80\xA2   " << tr(wt.nameId.c_str(), wt.nameEn.c_str());
    float pulse = 1.0f + sinf(menuPulse * 3.0f) * 0.02f;
    float w = (150.0f + static_cast<float>(lvl.str().size()) * 1.4f) * pulse;
    float x = WIN_W / 2.0f - w / 2.0f;
    float y = WIN_H - 34.0f;
    drawRoundedPanel(x, y, w, 26.0f, 13.0f, wt.accentR * 0.15f + 0.05f, wt.accentG * 0.15f + 0.3f, wt.accentB * 0.15f + 0.6f, HUD_PANEL_ALPHA);
    drawRoundedPanelOutline(x, y, w, 26.0f, 13.0f, wt.accentR, wt.accentG, wt.accentB, 0.5f);
    glColor3f(1, 1, 1);
    drawText(WIN_W / 2.0f - w / 2.0f + 16.0f, y + 8.0f, lvl.str(), GLUT_BITMAP_HELVETICA_12);
}

// Kanan-atas: nyawa berjejer rapi, dan HP boss ringkas (hanya saat boss aktif).
void drawTopRightStatus() {
    float panelW = 150.0f, panelH = 40.0f;
    float px = WIN_W - panelW - 14.0f;
    float py = WIN_H - panelH - 10.0f;
    drawRoundedPanel(px, py, panelW, panelH, 14.0f, 0.04f, 0.04f, 0.07f, HUD_PANEL_ALPHA);
    drawRoundedPanelOutline(px, py, panelW, panelH, 14.0f, 1, 1, 1, 0.22f);
    drawHearts(px + 20.0f, py + panelH * 0.5f, 1.0f);

    if (boss.active) {
        float barW = panelW, barH = 12.0f;
        float bx = px, by = py - barH - 26.0f;
        drawRoundedPanel(bx - 6.0f, by - 6.0f, barW + 12.0f, barH + 30.0f, 10.0f, 0.12f, 0.03f, 0.03f, HUD_PANEL_ALPHA);
        drawRoundedPanelOutline(bx - 6.0f, by - 6.0f, barW + 12.0f, barH + 30.0f, 10.0f, 1.0f, 0.4f, 0.3f, 0.4f);
        glColor3f(1.0f, 0.65f, 0.55f);
        drawText(bx, by + barH + 6.0f, tr("BOSS", "BOSS"), GLUT_BITMAP_HELVETICA_12);
        float ratio = static_cast<float>(boss.hp) / static_cast<float>(boss.maxHp);
        drawProgressBar(bx, by, barW, barH, ratio, 0.9f, 0.18f, 0.18f);

        glColor4f(1.0f, 0.9f, 0.3f, 0.9f);
        drawText(bx - 96.0f, by - 16.0f, tr("Tangkap Orb Emas untuk melukai Boss!", "Catch the Golden Orb to hurt the Boss!"), GLUT_BITMAP_HELVETICA_10);
    }
    glColor3f(1, 1, 1);
}

// Kiri-bawah: progress misi aktif, dengan judul & progress bar yang lebih jelas.
void drawMissionPanel() {
    float panelW = 240.0f, panelH = 54.0f;
    float px = 14.0f, py = 12.0f;
    drawRoundedPanel(px, py, panelW, panelH, 14.0f, 0.04f, 0.04f, 0.07f, HUD_PANEL_ALPHA);
    drawRoundedPanelOutline(px, py, panelW, panelH, 14.0f, 1, 1, 1, 0.2f);

    glColor4f(1.0f, 0.85f, 0.4f, 0.95f);
    drawText(px + 14.0f, py + panelH - 18.0f, tr("\xE2\x98\x85 MISI", "\xE2\x98\x85 MISSION"), GLUT_BITMAP_HELVETICA_10);
    glColor4f(0.88f, 0.9f, 1.0f, 0.92f);
    std::string desc = currentMission.description;
    if (desc.size() > 28) desc = desc.substr(0, 26) + "..";
    drawText(px + 68.0f, py + panelH - 18.0f, desc, GLUT_BITMAP_HELVETICA_10);

    float ratio;
    std::ostringstream progSs;
    if (currentMission.type == 0 || currentMission.type == 1) {
        ratio = currentMission.targetInt > 0 ? static_cast<float>(currentMission.progressInt) / currentMission.targetInt : 0.0f;
        progSs << currentMission.progressInt << "/" << currentMission.targetInt;
    } else {
        ratio = currentMission.targetTime > 0 ? currentMission.progressTime / currentMission.targetTime : 0.0f;
        progSs << static_cast<int>(currentMission.progressTime) << "/" << static_cast<int>(currentMission.targetTime) << "s";
    }
    drawProgressBar(px + 14.0f, py + 14.0f, panelW - 74.0f, 11.0f, ratio, 0.3f, 0.9f, 0.5f);
    glColor3f(1, 1, 1);
    drawText(px + panelW - 54.0f, py + 15.0f, progSs.str(), GLUT_BITMAP_HELVETICA_10);
}

// Kanan-bawah: combo besar & status power-up aktif — dipisah agar combo lebih menonjol.
void drawAbilityPanel() {
    bool anyStatus = shieldActive || slowMotionActive || doubleScoreActive || tinyBirdActive || coinMagnetActive;
    bool showCombo = combo >= 2;
    if (!anyStatus && !showCombo) return;

    int statusLines = (int)shieldActive + (int)slowMotionActive +
                       (int)doubleScoreActive + (int)tinyBirdActive + (int)coinMagnetActive;

    float panelW = 168.0f;
    float comboH = showCombo ? 40.0f : 0.0f;
    float statusH = anyStatus ? (14.0f + std::max(1, statusLines) * 18.0f) : 0.0f;
    float gap = (showCombo && anyStatus) ? 8.0f : 0.0f;
    float py = 12.0f;
    float px = WIN_W - panelW - 14.0f;

    if (anyStatus) {
        drawRoundedPanel(px, py, panelW, statusH, 14.0f, 0.04f, 0.04f, 0.07f, HUD_PANEL_ALPHA);
        drawRoundedPanelOutline(px, py, panelW, statusH, 14.0f, 1, 1, 1, 0.2f);
        float ty = py + statusH - 18.0f;
        glColor3f(0.5f, 0.85f, 1.0f);
        if (shieldActive)      { drawText(px + 14.0f, ty, tr("\xE2\x97\x8F Perisai", "\xE2\x97\x8F Shield"), GLUT_BITMAP_HELVETICA_10); ty -= 18.0f; }
        if (slowMotionActive)  { drawText(px + 14.0f, ty, tr("\xE2\x97\x8F Slow-Mo", "\xE2\x97\x8F Slow-Mo"), GLUT_BITMAP_HELVETICA_10); ty -= 18.0f; }
        if (doubleScoreActive) { drawText(px + 14.0f, ty, tr("\xE2\x97\x8F Skor 2x", "\xE2\x97\x8F 2x Score"), GLUT_BITMAP_HELVETICA_10); ty -= 18.0f; }
        if (tinyBirdActive)    { drawText(px + 14.0f, ty, tr("\xE2\x97\x8F Burung Kecil", "\xE2\x97\x8F Tiny Bird"), GLUT_BITMAP_HELVETICA_10); ty -= 18.0f; }
        if (coinMagnetActive)  { drawText(px + 14.0f, ty, tr("\xE2\x97\x8F Magnet", "\xE2\x97\x8F Magnet"), GLUT_BITMAP_HELVETICA_10); ty -= 18.0f; }
        glColor3f(1, 1, 1);
    }

    if (showCombo) {
        float cby = py + statusH + gap;
        float comboPulse = 1.0f + sinf(menuPulse * 6.0f) * 0.05f;
        drawRoundedPanel(px, cby, panelW, comboH, 16.0f, 1.0f, 0.55f, 0.05f, HUD_PANEL_ALPHA);
        drawRoundedPanelOutline(px, cby, panelW, comboH, 16.0f, 1.0f, 0.85f, 0.3f, 0.5f);
        std::ostringstream comboSs; comboSs << "COMBO x" << combo;
        glPushMatrix();
        glTranslatef(px + panelW * 0.5f - static_cast<float>(comboSs.str().size()) * 5.2f * comboPulse, cby + comboH * 0.5f - 8.0f, 0.0f);
        glScalef(comboPulse, comboPulse, 1.0f);
        drawTextShadow(0.0f, 0.0f, comboSs.str(), GLUT_BITMAP_HELVETICA_18, 1.0f, 0.92f, 0.35f, 0.5f);
        glPopMatrix();
        glColor3f(1, 1, 1);
    }
}

void drawHUD() {
    glColor3f(1, 1, 1);
    drawTopLeftPanel();
    drawTopCenterLevel();
    drawTopRightStatus();
    drawMissionPanel();
    drawAbilityPanel();

    // Notifikasi achievement (banner melayang, kecil, sekilas saja)
    if (recentUnlockTimer > 0.0f && !recentUnlocks.empty()) {
        std::string msg = "\xE2\x98\x85 " + recentUnlocks.back();
        float bannerW = 24.0f + msg.size() * 7.5f;
        float bx = WIN_W / 2.0f - bannerW / 2.0f;
        float by = WIN_H - 62.0f;
        float alpha = std::min(1.0f, recentUnlockTimer);
        drawRoundedPanel(bx, by, bannerW, 24.0f, 12.0f, 0.15f, 0.1f, 0.02f, 0.82f * alpha);
        drawRoundedPanelOutline(bx, by, bannerW, 24.0f, 12.0f, 1.0f, 0.85f, 0.3f, 0.4f * alpha);
        glColor4f(1.0f, 0.9f, 0.2f, alpha);
        drawText(bx + 10.0f, by + 7.0f, msg, GLUT_BITMAP_HELVETICA_12);
        glColor3f(1, 1, 1);
    }
}

// =========================================================================
// MENU & GAME OVER SCREENS
// =========================================================================

const char *MENU_OPTIONS[] = {
    "MULAI PERMAINAN",
    "PILIH KARAKTER",
    "TOKO",
    "LEADERBOARD",
    "CARA BERMAIN",
    "PENGATURAN",
    "KREDIT",
    "KELUAR"
};
const char *MENU_OPTIONS_EN[] = {
    "START GAME",
    "CHARACTER",
    "SHOP",
    "LEADERBOARD",
    "HOW TO PLAY",
    "SETTINGS",
    "CREDITS",
    "EXIT"
};
const int MENU_OPTION_COUNT = 8;

void drawMenu() {
    float floatY = sinf(menuPulse * 1.4f) * 6.0f;
    float rise = screenRiseOffset();

    // Panel utama menu
    float panelW = 430.0f, panelH = 560.0f;
    float px = WIN_W / 2.0f - panelW / 2.0f;
    float py = WIN_H / 2.0f - panelH / 2.0f - rise;
    drawRoundedPanel(px, py, panelW, panelH, 24.0f, 0.03f, 0.03f, 0.07f, screenFadeAlpha(0.95f));
    drawRoundedPanelOutline(px, py, panelW, panelH, 24.0f, 1.0f, 0.85f, 0.3f, screenFadeAlpha(0.45f));

    // --- "Logo" gaya indie: judul besar + sub-badge kecil di bawahnya ---
    drawTitleGlow(WIN_W / 2.0f - 150.0f, py + panelH - 66.0f + floatY, "FLAPPY ARCADE", 1.0f, 0.85f, 0.25f);
    drawTitleGlow(WIN_W / 2.0f - 46.0f, py + panelH - 96.0f + floatY, "ADVANCED", 0.6f, 0.85f, 1.0f);
    glColor4f(1, 1, 1, screenFadeAlpha(0.55f));
    drawText(WIN_W / 2.0f - 118.0f, py + panelH - 118.0f,
              tr("Kumpulkan coin, hindari rintangan, jadi legenda!", "Collect coins, dodge obstacles, become a legend!"),
              GLUT_BITMAP_HELVETICA_10);

    // Dompet & high score
    std::ostringstream hs;
    hs << tr("Skor Tertinggi", "High Score") << ": " << highScore << "      " << tr("Coin", "Coins") << ": " << walletCoins;
    glColor4f(1.0f, 0.85f, 0.2f, screenFadeAlpha(1.0f));
    drawText(WIN_W / 2.0f - 90.0f, py + panelH - 140.0f, hs.str(), GLUT_BITMAP_HELVETICA_12);
    glColor3f(1, 1, 1);

    // Daftar opsi menu (navigasi atas/bawah, atau hover/klik mouse)
    float itemH = 42.0f;
    float listTop = py + panelH - 188.0f;
    for (int i = 0; i < MENU_OPTION_COUNT; ++i) {
        float iy = listTop - i * itemH;
        mainMenuItemRects[i].x = px + 30.0f;
        mainMenuItemRects[i].y = iy - 10.0f;
        mainMenuItemRects[i].w = panelW - 60.0f;
        mainMenuItemRects[i].h = 32.0f;
        bool hovered = isMouseOver(mainMenuItemRects[i]);
        if (hovered) menuSelection = i; // hover mouse memindahkan seleksi, tetap sinkron dgn keyboard
        bool sel = (i == menuSelection);
        bool pressed = sel && hovered && mouseIsDown;
        float pulse = sel ? (0.65f + 0.35f * sinf(menuPulse * 5.0f)) : 0.0f;
        float iyDraw = pressed ? iy - 1.5f : iy;
        if (sel) {
            drawRoundedPanel(px + 30.0f, iyDraw - 10.0f, panelW - 60.0f, 32.0f, 14.0f, 1.0f, 0.55f, 0.1f, pressed ? 0.55f : (0.35f * pulse + 0.2f));
        }
        const char *label = tr(MENU_OPTIONS[i], MENU_OPTIONS_EN[i]);
        if (sel) drawTextShadow(px + 54.0f, iyDraw, label, GLUT_BITMAP_HELVETICA_18, 1, 1, 1);
        else { glColor4f(1, 1, 1, screenFadeAlpha(0.75f)); drawText(px + 54.0f, iyDraw, label, GLUT_BITMAP_HELVETICA_18); }
        if (sel) {
            glColor3f(1.0f, 0.85f, 0.2f);
            drawText(px + 34.0f, iyDraw, "\xE2\x96\xB6", GLUT_BITMAP_HELVETICA_12);
        }
    }
    glColor3f(1, 1, 1);
    drawText(px + 40.0f, py + 20.0f, tr("\xE2\x86\x91\xE2\x86\x93 Pilih   SPASI/Klik: Konfirmasi", "\xE2\x86\x91\xE2\x86\x93 Select   SPACE/Click: Confirm"), GLUT_BITMAP_HELVETICA_10);
}

// =========================================================================
// LAYAR PEMILIHAN KARAKTER
// =========================================================================

void drawCharacterSelect() {
    if (characters.empty()) return;
    const Character &ch = characters[selectedCharacter];
    bool unlocked = selectedCharacter < static_cast<int>(charUnlocked.size()) && charUnlocked[selectedCharacter];
    int upgradeLvl = selectedCharacter < static_cast<int>(charUpgradeLevel.size()) ? charUpgradeLevel[selectedCharacter] : 0;

    // Easing untuk animasi transisi ganti karakter: fade + slide + scale
    float t = charSwitchAnim;
    float ease = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); // cubic ease-out
    float slide = (1.0f - ease) * 26.0f;
    float scaleAnim = 0.82f + 0.18f * ease;
    float fadeAnim = ease;

    float panelW = 700.0f, panelH = 540.0f;
    float px = WIN_W / 2.0f - panelW / 2.0f;
    float py = WIN_H / 2.0f - panelH / 2.0f - screenRiseOffset();
    drawRoundedPanel(px, py, panelW, panelH, 22.0f, 0.03f, 0.03f, 0.07f, screenFadeAlpha(0.95f));
    drawRoundedPanelOutline(px, py, panelW, panelH, 22.0f, ch.trailR, ch.trailG, ch.trailB, screenFadeAlpha(0.55f));

    drawTitleGlow(WIN_W / 2.0f - 150.0f, py + panelH - 42.0f, tr("CHARACTER SHOWCASE", "CHARACTER SHOWCASE"), 1.0f, 0.9f, 0.4f);

    // Kartu kiri (preview) - panel tersendiri agar konsisten dgn gaya kartu Toko
    float dividerX = px + 300.0f;
    float cardTop = py + panelH - 62.0f;
    float cardBottom = py + 66.0f;
    drawRoundedPanel(px + 20.0f, cardBottom, dividerX - px - 34.0f, cardTop - cardBottom, 16.0f, 0.06f, 0.06f, 0.09f, 0.55f);
    drawRoundedPanelOutline(px + 20.0f, cardBottom, dividerX - px - 34.0f, cardTop - cardBottom, 16.0f, ch.trailR, ch.trailG, ch.trailB, 0.35f);
    glColor4f(1, 1, 1, 0.1f);
    drawRect(dividerX, py + 50.0f, 1.5f, panelH - 130.0f);
    glColor3f(1, 1, 1);

    // =========================== KOLOM KIRI: PREVIEW ===========================
    float colLx = px + 160.0f;
    float previewY = py + panelH - 210.0f;

    charSelectArrowRects[0].x = px + 8.0f;

    charSelectArrowRects[0].y = previewY - 24.0f;

    charSelectArrowRects[0].w = 34.0f;

    charSelectArrowRects[0].h = 48.0f;
    charSelectArrowRects[1].x = dividerX - 42.0f;
    charSelectArrowRects[1].y = previewY - 24.0f;
    charSelectArrowRects[1].w = 34.0f;
    charSelectArrowRects[1].h = 48.0f;
    bool hoverL = isMouseOver(charSelectArrowRects[0]);
    bool hoverR = isMouseOver(charSelectArrowRects[1]);
    glColor4f(1, 1, 1, hoverL ? 1.0f : 0.75f);
    drawTriangle(px + 30.0f, previewY + 22.0f, px + 30.0f, previewY - 22.0f, px + 8.0f, previewY);
    glColor4f(1, 1, 1, hoverR ? 1.0f : 0.75f);
    drawTriangle(dividerX - 30.0f, previewY + 22.0f, dividerX - 30.0f, previewY - 22.0f, dividerX - 8.0f, previewY);
    glColor3f(1, 1, 1);

    float bob = sinf(menuPulse * 3.0f) * 6.0f;
    float wingFlap = sinf(menuPulse * 10.0f) * 12.0f;
    glColor4f(ch.trailR, ch.trailG, ch.trailB, 0.20f * fadeAnim + 0.02f);
    drawCircle(colLx + slide, previewY + bob, 72.0f, 32);
    glColor4f(ch.trailR, ch.trailG, ch.trailB, 0.12f * fadeAnim + 0.01f);
    drawCircle(colLx + slide, previewY + bob, 90.0f, 32);

    glPushMatrix();
    glTranslatef(colLx + slide, previewY + bob, 0.0f);
    glScalef(scaleAnim * 1.25f, scaleAnim * 1.25f, 1.0f);
    float dim = (unlocked ? 1.0f : 0.35f);
    glColor4f(ch.bodyR * dim, ch.bodyG * dim, ch.bodyB * dim, fadeAnim);
    drawCircle(0.0f, 0.0f, 34.0f, 28);
    glColor4f(0.1f, 0.1f, 0.1f, fadeAnim);
    drawCircleOutline(0.0f, 0.0f, 34.0f, 28);
    glColor4f(ch.wingR * dim, ch.wingG * dim, ch.wingB * dim, fadeAnim);
    drawTriangle(-6.0f, 0.0f, -38.0f, wingFlap, -6.0f, -18.0f);
    glColor4f(0.95f * dim, 0.45f * dim, 0.05f * dim, fadeAnim);
    drawTriangle(29.0f, 6.0f, 50.0f, 0.0f, 29.0f, -8.0f);
    if (unlocked) {
        glColor4f(1, 1, 1, fadeAnim);
        drawCircle(12.0f, 10.0f, 8.0f, 12);
        glColor4f(0, 0, 0, fadeAnim);
        drawCircle(15.0f, 10.0f, 3.5f, 10);
    }
    glPopMatrix();
    glColor3f(1, 1, 1);

    if (!unlocked) {
        glColor4f(1, 1, 1, 0.85f);
        drawText(colLx - 8.0f, previewY - 72.0f, "LOCKED", GLUT_BITMAP_HELVETICA_12);
    }

    // Nama, judul, badge rarity (kolom kiri, slot tetap)
    float nameY = previewY - 106.0f;
    glColor4f(1, 1, 1, fadeAnim);
    drawTitleGlow(colLx - static_cast<float>(ch.name.size()) * 7.0f + slide, nameY, ch.name, ch.trailR, ch.trailG, ch.trailB);
    glColor4f(1, 1, 1, 0.75f * fadeAnim);
    drawText(colLx - static_cast<float>(ch.title.size()) * 4.0f + slide, nameY - 20.0f, ch.title, GLUT_BITMAP_HELVETICA_12);
    drawRarityBadge(colLx - 34.0f, nameY - 46.0f, ch.rarity);

    // Status unlock/upgrade (kolom kiri, bawah)
    float statusY = py + 78.0f;
    if (!unlocked) {
        std::ostringstream priceSs; priceSs << "Harga: " << ch.price << " coin";
        glColor3f(1.0f, 0.55f, 0.3f);
        drawText(px + 46.0f, statusY, "Terkunci", GLUT_BITMAP_HELVETICA_12);
        drawText(px + 46.0f, statusY - 18.0f, priceSs.str(), GLUT_BITMAP_HELVETICA_10);
    } else {
        std::ostringstream upSs; upSs << "Upgrade Level " << upgradeLvl << " / 3";
        glColor3f(0.6f, 1.0f, 0.6f);
        drawText(px + 46.0f, statusY, upSs.str(), GLUT_BITMAP_HELVETICA_12);
    }
    glColor3f(1, 1, 1);

    // =========================== KOLOM KANAN: DETAIL ===========================
    float rx = dividerX + 30.0f;
    float rw = panelW - (dividerX - px) - 60.0f;
    float ry = py + panelH - 76.0f;

    glColor4f(0.6f, 0.85f, 1.0f, 0.95f);
    drawText(rx, ry, "\xE2\x9A\x99 Kemampuan Pasif", GLUT_BITMAP_HELVETICA_12);
    ry -= 18.0f;
    glColor4f(0.88f, 0.9f, 0.96f, 0.9f);
    drawText(rx, ry, ch.passive, GLUT_BITMAP_HELVETICA_10);
    ry -= 30.0f;

    glColor4f(1.0f, 0.85f, 0.5f, 0.95f);
    drawText(rx, ry, "\xF0\x9F\x93\x9C Lore", GLUT_BITMAP_HELVETICA_12);
    ry -= 18.0f;
    {
        std::istringstream words(ch.lore);
        std::string word, line;
        int lineCount = 0;
        while (words >> word && lineCount < 2) {
            std::string tryLine = line.empty() ? word : line + " " + word;
            if (tryLine.size() > 40) {
                glColor4f(0.82f, 0.84f, 0.9f, 0.85f);
                drawText(rx, ry, line, GLUT_BITMAP_HELVETICA_10);
                ry -= 15.0f;
                lineCount++;
                line = word;
            } else line = tryLine;
        }
        if (!line.empty() && lineCount < 2) { glColor4f(0.82f, 0.84f, 0.9f, 0.85f); drawText(rx, ry, line, GLUT_BITMAP_HELVETICA_10); ry -= 15.0f; }
    }
    ry -= 14.0f;

    glColor4f(1, 0.9f, 0.4f, 0.95f);
    drawText(rx, ry, "\xE2\x98\x85 Statistik", GLUT_BITMAP_HELVETICA_12);
    ry -= 24.0f;
    drawStatRow(rx, ry, rw, "Speed",    ch.statSpeed,    0.35f, 0.75f, 1.0f);   ry -= 23.0f;
    drawStatRow(rx, ry, rw, "Power",    ch.statPower,    1.0f, 0.45f, 0.25f);  ry -= 23.0f;
    drawStatRow(rx, ry, rw, "Defense",  ch.statDefense,  0.5f, 0.85f, 0.5f);   ry -= 23.0f;
    drawStatRow(rx, ry, rw, "Health",   ch.statHealth,   1.0f, 0.4f, 0.5f);    ry -= 23.0f;
    drawStatRow(rx, ry, rw, "Agility",  ch.statAgility,  0.85f, 0.6f, 1.0f);
    glColor3f(1, 1, 1);

    // --- Indikator posisi (dots) ---
    float centerX = WIN_W / 2.0f;
    float dotsY = py + 40.0f;
    float dotsStartX = centerX - (static_cast<float>(characters.size()) * 9.0f) / 2.0f;
    for (size_t i = 0; i < characters.size(); ++i) {
        if (static_cast<int>(i) == selectedCharacter) glColor3f(1.0f, 0.85f, 0.2f);
        else if (i < charUnlocked.size() && charUnlocked[i]) glColor4f(0.6f, 1.0f, 0.6f, 0.6f);
        else glColor4f(1, 1, 1, 0.25f);
        drawCircle(dotsStartX + i * 18.0f, dotsY, 4.0f, 10);
    }
    glColor3f(1, 1, 1);

    // --- Petunjuk kontrol ---
    glColor4f(1, 1, 1, 0.7f);
    const char *hint = unlocked
        ? "\xE2\x86\x90 \xE2\x86\x92 Pilih karakter    SPASI: Mulai Bermain    ESC: Kembali"
        : "\xE2\x86\x90 \xE2\x86\x92 Pilih karakter    SPASI: Buka di Toko    ESC: Kembali";
    drawText(WIN_W / 2.0f - 175.0f, py + 14.0f, hint, GLUT_BITMAP_HELVETICA_10);
    glColor3f(1, 1, 1);

    drawBackButton(px, py, panelH);
}

// =========================================================================
// TOKO (SHOP)
// =========================================================================

struct ShopItemDef { std::string name, desc, category, duration; float iconR, iconG, iconB; int price; };
const ShopItemDef SHOP_ITEMS[4] = {
    {"Nyawa Ekstra",   "Mulai tiap permainan dengan 4 nyawa, bukan 3.",              "Upgrade Permanen", "Selamanya", 1.0f, 0.25f, 0.35f, 300},
    {"Perisai Awal",   "Mulai tiap permainan dengan Shield aktif 5 detik.",          "Item Awal",         "5 detik/run", 0.4f, 0.8f, 1.0f, 250},
    {"Coin Booster",   "Semua coin yang didapat bernilai 2x lipat.",                 "Ekonomi",           "Selamanya", 1.0f, 0.85f, 0.15f, 350},
    {"Magnet Radius+", "Coin Magnet menarik lebih jauh & bertahan lebih lama.",      "Power-Up Boost",    "Selamanya", 0.9f, 0.6f, 0.2f, 200},
};

// Toast konfirmasi pembelian yang muncul sebentar setelah transaksi berhasil.
float shopToastTimer = 0.0f;
std::string shopToastText;

bool *shopItemFlag(int idx) {
    switch (idx) {
        case 0: return &itemExtraLife;
        case 1: return &itemHeadStartShield;
        case 2: return &itemCoinBooster;
        default: return &itemMagnetBoost;
    }
}

int shopListCount() {
    return shopTab == ShopTab::CHARACTERS ? static_cast<int>(characters.size()) : 4;
}

// Membungkus teks ke beberapa baris pendek berdasarkan panjang karakter maksimum per baris.
std::vector<std::string> wrapText(const std::string &text, size_t maxChars) {
    std::vector<std::string> lines;
    std::istringstream words(text);
    std::string word, line;
    while (words >> word) {
        std::string tryLine = line.empty() ? word : line + " " + word;
        if (tryLine.size() > maxChars) { lines.push_back(line); line = word; }
        else line = tryLine;
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

// Menggambar ikon berbeda untuk tiap item Toko (bukan cuma lingkaran polos)
// agar tiap item punya identitas visual yang jelas sekilas pandang.
// idx: 0 = Nyawa Ekstra (hati), 1 = Perisai Awal (shield), 2 = Coin Booster
// (tumpukan koin), 3 = Magnet Radius+ (magnet U).
void drawShopItemIcon(float cx, float cy, int idx, float r, float g, float b) {
    glColor4f(r, g, b, 0.25f);
    drawCircle(cx, cy, 46.0f, 26);
    glColor4f(0.05f, 0.05f, 0.07f, 0.55f);
    drawCircle(cx, cy, 30.0f, 24);
    glColor3f(r, g, b);
    drawCircleOutline(cx, cy, 30.0f, 24);

    switch (idx) {
        case 0: { // Hati (nyawa ekstra)
            glColor3f(r, g, b);
            drawCircle(cx - 7.0f, cy + 4.0f, 9.0f, 14);
            drawCircle(cx + 7.0f, cy + 4.0f, 9.0f, 14);
            drawTriangle(cx - 15.0f, cy + 2.0f, cx + 15.0f, cy + 2.0f, cx, cy - 18.0f);
            break;
        }
        case 1: { // Perisai
            glColor3f(r, g, b);
            drawTriangle(cx - 14.0f, cy + 14.0f, cx + 14.0f, cy + 14.0f, cx + 14.0f, cy - 2.0f);
            drawTriangle(cx - 14.0f, cy + 14.0f, cx + 14.0f, cy - 2.0f, cx, cy - 20.0f);
            drawTriangle(cx - 14.0f, cy + 14.0f, cx, cy - 20.0f, cx - 14.0f, cy - 2.0f);
            glColor4f(0.05f, 0.05f, 0.07f, 0.9f);
            drawTriangle(cx - 9.0f, cy + 8.0f, cx + 9.0f, cy + 8.0f, cx + 9.0f, cy - 3.0f);
            drawTriangle(cx - 9.0f, cy + 8.0f, cx + 9.0f, cy - 3.0f, cx, cy - 13.0f);
            drawTriangle(cx - 9.0f, cy + 8.0f, cx, cy - 13.0f, cx - 9.0f, cy - 3.0f);
            break;
        }
        case 2: { // Tumpukan koin
            for (int i = 0; i < 3; ++i) {
                float oy = cy - 10.0f + i * 9.0f;
                glColor3f(r, g, b);
                drawCircle(cx, oy, 15.0f, 20);
                glColor4f(0.05f, 0.05f, 0.07f, 0.6f);
                drawCircleOutline(cx, oy, 15.0f, 20);
            }
            glColor3f(1, 1, 1);
            drawText(cx - 4.0f, cy + 12.0f, "$", GLUT_BITMAP_HELVETICA_12);
            break;
        }
        default: { // Magnet berbentuk U
            glColor3f(r, g, b);
            drawRect(cx - 14.0f, cy - 4.0f, 8.0f, 22.0f);
            drawRect(cx + 6.0f, cy - 4.0f, 8.0f, 22.0f);
            drawCircle(cx, cy - 4.0f, 14.0f, 20);
            glColor4f(0.05f, 0.05f, 0.07f, 0.9f);
            drawCircle(cx, cy - 4.0f, 8.0f, 16);
            glColor3f(1.0f, 0.3f, 0.3f);
            drawRect(cx - 14.0f, cy + 14.0f, 8.0f, 6.0f);
            glColor3f(0.8f, 0.8f, 0.85f);
            drawRect(cx + 6.0f, cy + 14.0f, 8.0f, 6.0f);
            break;
        }
    }
    glColor3f(1, 1, 1);
}

// Tombol Beli/Upgrade bergaya konsisten: latar solid + outline + highlight saat hover.
void drawShopActionButton(const Rect &rect, bool hovered, float r, float g, float b, const std::string &label) {
    float alpha = hovered ? 0.85f : 0.55f;
    drawRoundedPanel(rect.x, rect.y, rect.w, rect.h, 12.0f, r, g, b, alpha);
    drawRoundedPanelOutline(rect.x, rect.y, rect.w, rect.h, 12.0f, 1, 1, 1, hovered ? 0.65f : 0.35f);
    float textW = static_cast<float>(label.size()) * 10.5f;
    drawTextShadow(rect.x + rect.w * 0.5f - textW * 0.5f, rect.y + rect.h * 0.5f - 6.0f, label, GLUT_BITMAP_HELVETICA_18, 1, 1, 1, 0.5f);
    glColor3f(1, 1, 1);
}

void drawShop() {
    float panelW = 640.0f, panelH = 540.0f;
    float px = WIN_W / 2.0f - panelW / 2.0f;
    float py = WIN_H / 2.0f - panelH / 2.0f - screenRiseOffset();
    drawRoundedPanel(px, py, panelW, panelH, 22.0f, 0.03f, 0.03f, 0.07f, screenFadeAlpha(0.95f));
    drawRoundedPanelOutline(px, py, panelW, panelH, 22.0f, 1.0f, 0.85f, 0.3f, screenFadeAlpha(0.4f));

    drawTitleGlow(WIN_W / 2.0f - 60.0f, py + panelH - 40.0f, tr("TOKO", "SHOP"), 1.0f, 0.9f, 0.4f);

    std::ostringstream wSs; wSs << "\xE2\x97\x8F " << walletCoins;
    glColor3f(1.0f, 0.85f, 0.2f);
    drawText(px + panelW - 110.0f, py + panelH - 36.0f, wSs.str(), GLUT_BITMAP_HELVETICA_18);

    // --- Tab ---
    float tabY = py + panelH - 76.0f;
    bool charTab = (shopTab == ShopTab::CHARACTERS);
    shopTabRects[0].x = px + 40.0f;
    shopTabRects[0].y = tabY;
    shopTabRects[0].w = 150.0f;
    shopTabRects[0].h = 28.0f;
    shopTabRects[1].x = px + 200.0f;
    shopTabRects[1].y = tabY;
    shopTabRects[1].w = 110.0f;
    shopTabRects[1].h = 28.0f;
    bool hoverTab0 = isMouseOver(shopTabRects[0]);
    bool hoverTab1 = isMouseOver(shopTabRects[1]);
    drawRoundedPanel(px + 40.0f, tabY, 150.0f, 28.0f, 12.0f, charTab ? 1.0f : 0.3f, charTab ? 0.6f : 0.3f, 0.15f, (charTab || hoverTab0) ? 0.65f : 0.3f);
    drawTextShadow(px + 66.0f, tabY + 8.0f, "Karakter", GLUT_BITMAP_HELVETICA_12, 1, 1, 1, 0.4f);
    drawRoundedPanel(px + 200.0f, tabY, 110.0f, 28.0f, 12.0f, !charTab ? 1.0f : 0.3f, !charTab ? 0.6f : 0.3f, 0.15f, (!charTab || hoverTab1) ? 0.65f : 0.3f);
    drawTextShadow(px + 226.0f, tabY + 8.0f, "Item", GLUT_BITMAP_HELVETICA_12, 1, 1, 1, 0.4f);
    glColor4f(1, 1, 1, 0.6f);
    drawText(px + panelW - 220.0f, tabY + 9.0f, "TAB: Ganti kategori", GLUT_BITMAP_HELVETICA_10);
    glColor3f(1, 1, 1);

    int count = shopListCount();
    if (count <= 0) { drawBackButton(px, py, panelH); return; }
    if (shopSelection >= count) shopSelection = count - 1;

    // Panah navigasi kiri/kanan antar item dalam kategori aktif
    float navY = py + panelH / 2.0f - 30.0f;
    shopArrowRects[0].x = px + 4.0f;
    shopArrowRects[0].y = navY - 24.0f;
    shopArrowRects[0].w = 30.0f;
    shopArrowRects[0].h = 48.0f;
    shopArrowRects[1].x = px + panelW - 34.0f;
    shopArrowRects[1].y = navY - 24.0f;
    shopArrowRects[1].w = 30.0f;
    shopArrowRects[1].h = 48.0f;
    bool hoverArrowL = isMouseOver(shopArrowRects[0]);
    bool hoverArrowR = isMouseOver(shopArrowRects[1]);
    glColor4f(1, 1, 1, hoverArrowL ? 1.0f : 0.5f);
    drawTriangle(px + 26.0f, navY + 20.0f, px + 26.0f, navY - 20.0f, px + 6.0f, navY);
    glColor4f(1, 1, 1, hoverArrowR ? 1.0f : 0.5f);
    drawTriangle(px + panelW - 26.0f, navY + 20.0f, px + panelW - 26.0f, navY - 20.0f, px + panelW - 6.0f, navY);
    glColor3f(1, 1, 1);

    // =========================== KARTU BESAR (RPG STYLE) ===========================
    float cardX = px + 34.0f, cardY = py + 60.0f;
    float cardW = panelW - 68.0f, cardH = tabY - cardY - 20.0f;

    if (shopTab == ShopTab::CHARACTERS) {
        const Character &c = characters[shopSelection];
        bool unlocked = shopSelection < static_cast<int>(charUnlocked.size()) && charUnlocked[shopSelection];
        int lvl = shopSelection < static_cast<int>(charUpgradeLevel.size()) ? charUpgradeLevel[shopSelection] : 0;

        drawRoundedPanel(cardX, cardY, cardW, cardH, 16.0f, 0.07f, 0.07f, 0.1f, 0.82f);
        std::string rlabel; float rr, rg, rb; getRarityInfo(c.rarity, rlabel, rr, rg, rb);
        drawRoundedPanelOutline(cardX, cardY, cardW, cardH, 16.0f, rr, rg, rb, 0.6f);

        // Preview bulat di kiri kartu
        float pvX = cardX + 94.0f, pvY = cardY + cardH - 104.0f;
        float dim = unlocked ? 1.0f : 0.35f;
        glColor4f(c.trailR, c.trailG, c.trailB, 0.2f);
        drawCircle(pvX, pvY, 48.0f, 26);
        glColor3f(c.bodyR * dim, c.bodyG * dim, c.bodyB * dim);
        drawCircle(pvX, pvY, 27.0f, 24);
        glColor3f(0.1f, 0.1f, 0.1f);
        drawCircleOutline(pvX, pvY, 27.0f, 24);
        glColor3f(c.wingR * dim, c.wingG * dim, c.wingB * dim);
        drawTriangle(pvX - 4.0f, pvY, pvX - 30.0f, pvY + sinf(menuPulse * 8.0f) * 8.0f, pvX - 4.0f, pvY - 14.0f);
        if (!unlocked) { glColor3f(1, 1, 1); drawText(pvX - 26.0f, pvY - 48.0f, "LOCKED", GLUT_BITMAP_HELVETICA_10); }
        glColor3f(1, 1, 1);

        // Nama, title, rarity
        float nx = cardX + 176.0f;
        float ny = cardY + cardH - 36.0f;
        drawTextShadow(nx, ny, c.name + "  -  " + c.title, GLUT_BITMAP_HELVETICA_18, 1, 1, 1);
        drawRarityBadge(nx, ny - 27.0f, c.rarity);

        // Deskripsi (2 baris)
        float dy = ny - 58.0f;
        for (auto &line : wrapText(c.description, 54)) { glColor4f(0.88f, 0.88f, 0.94f, 0.9f); drawText(nx, dy, line, GLUT_BITMAP_HELVETICA_10); dy -= 15.0f; }
        dy -= 6.0f;
        glColor4f(0.6f, 0.85f, 1.0f, 0.95f);
        drawText(nx, dy, tr("Pasif: ", "Passive: ") + c.passive.substr(c.passive.find('-') != std::string::npos ? c.passive.find('-') + 2 : 0), GLUT_BITMAP_HELVETICA_10);
        dy -= 22.0f;

        // Statistik ringkas
        drawStatRow(nx, dy, cardW - (nx - cardX) - 30.0f, "Speed",   c.statSpeed,   0.35f, 0.75f, 1.0f); dy -= 19.0f;
        drawStatRow(nx, dy, cardW - (nx - cardX) - 30.0f, "Power",   c.statPower,   1.0f, 0.45f, 0.25f); dy -= 19.0f;
        drawStatRow(nx, dy, cardW - (nx - cardX) - 30.0f, "Defense", c.statDefense, 0.5f, 0.85f, 0.5f);

        // Status & harga (bawah kartu) - tombol seragam dengan tab Item
        shopActionRect.x = cardX + 20.0f;
        shopActionRect.y = cardY + 18.0f;
        shopActionRect.w = cardW - 40.0f;
        shopActionRect.h = 40.0f;
        bool hoverAction = isMouseOver(shopActionRect);
        if (!unlocked) {
            std::ostringstream ss; ss << tr("BELI - ", "BUY - ") << c.price << " coin";
            drawShopActionButton(shopActionRect, hoverAction, 0.9f, 0.45f, 0.1f, ss.str());
        } else if (lvl < 3) {
            int upCost = 100 * (lvl + 1);
            std::ostringstream ss; ss << tr("UPGRADE ke Lv.", "UPGRADE to Lv.") << (lvl + 1) << " - " << upCost << " coin";
            drawShopActionButton(shopActionRect, hoverAction, 0.2f, 0.7f, 0.25f, ss.str());
        } else {
            drawShopActionButton(shopActionRect, false, 0.7f, 0.55f, 0.05f, tr("LEVEL MAKSIMUM (3/3)", "MAX LEVEL (3/3)"));
        }
        glColor3f(1, 1, 1);
    } else {
        const ShopItemDef &it = SHOP_ITEMS[shopSelection];
        bool owned = *shopItemFlag(shopSelection);

        drawRoundedPanel(cardX, cardY, cardW, cardH, 16.0f, 0.07f, 0.07f, 0.1f, 0.82f);
        drawRoundedPanelOutline(cardX, cardY, cardW, cardH, 16.0f, it.iconR, it.iconG, it.iconB, 0.6f);

        // Ikon dedicated per item (bukan lingkaran polos)
        float ix = cardX + 94.0f, iy = cardY + cardH - 104.0f;
        drawShopItemIcon(ix, iy, shopSelection, it.iconR, it.iconG, it.iconB);

        float nx = cardX + 176.0f;
        float ny = cardY + cardH - 36.0f;
        drawTextShadow(nx, ny, it.name, GLUT_BITMAP_HELVETICA_18, 1, 1, 1);
        glColor4f(0.85f, 0.65f, 1.0f, 0.9f);
        drawText(nx, ny - 22.0f, it.category, GLUT_BITMAP_HELVETICA_10);

        float dy = ny - 50.0f;
        for (auto &line : wrapText(it.desc, 50)) { glColor4f(0.88f, 0.88f, 0.94f, 0.9f); drawText(nx, dy, line, GLUT_BITMAP_HELVETICA_12); dy -= 16.0f; }
        dy -= 10.0f;
        glColor4f(0.7f, 1.0f, 0.8f, 0.9f);
        drawText(nx, dy, tr("Durasi Efek: ", "Effect Duration: ") + it.duration, GLUT_BITMAP_HELVETICA_10);

        shopActionRect.x = cardX + 20.0f;
        shopActionRect.y = cardY + 18.0f;
        shopActionRect.w = cardW - 40.0f;
        shopActionRect.h = 40.0f;
        bool hoverAction = isMouseOver(shopActionRect);
        if (owned) {
            drawShopActionButton(shopActionRect, false, 0.15f, 0.55f, 0.2f, tr("\xE2\x9C\x93 DIMILIKI", "\xE2\x9C\x93 OWNED"));
        } else {
            std::ostringstream ss; ss << tr("BELI - ", "BUY - ") << it.price << " coin";
            drawShopActionButton(shopActionRect, hoverAction, 0.85f, 0.6f, 0.05f, ss.str());
        }
        glColor3f(1, 1, 1);
    }

    // --- Indikator posisi (dots) ---
    float dotsY = py + 34.0f;
    float dotsStartX = WIN_W / 2.0f - (static_cast<float>(count) * 9.0f) / 2.0f;
    for (int i = 0; i < count; ++i) {
        if (i == shopSelection) glColor3f(1.0f, 0.85f, 0.2f);
        else glColor4f(1, 1, 1, 0.3f);
        drawCircle(dotsStartX + i * 18.0f, dotsY, 4.0f, 10);
    }
    glColor3f(1, 1, 1);

    // --- Toast konfirmasi pembelian ---
    if (shopToastTimer > 0.0f) {
        float alpha = std::min(1.0f, shopToastTimer);
        float toastW = 30.0f + static_cast<float>(shopToastText.size()) * 8.0f;
        float tx = WIN_W / 2.0f - toastW / 2.0f;
        float ty = py + panelH + 10.0f;
        drawRoundedPanel(tx, ty, toastW, 30.0f, 14.0f, 0.15f, 0.55f, 0.2f, 0.85f * alpha);
        glColor4f(1, 1, 1, alpha);
        drawText(tx + 14.0f, ty + 9.0f, shopToastText, GLUT_BITMAP_HELVETICA_12);
        glColor3f(1, 1, 1);
    }

    glColor4f(1, 1, 1, 0.7f);
    drawText(WIN_W / 2.0f - 200.0f, py + 12.0f, "\xE2\x86\x91\xE2\x86\x93 Ganti item   SPASI: Beli/Upgrade   TAB: Kategori   ESC: Kembali", GLUT_BITMAP_HELVETICA_10);
    glColor3f(1, 1, 1);

    drawBackButton(px, py, panelH);
}

// Mencoba membeli/upgrade item yang sedang dipilih di toko.
void tryShopPurchase() {
    if (shopTab == ShopTab::CHARACTERS) {
        if (shopSelection < 0 || shopSelection >= static_cast<int>(characters.size())) return;
        bool unlocked = charUnlocked[shopSelection];
        if (!unlocked) {
            int price = characters[shopSelection].price;
            if (walletCoins >= price) {
                walletCoins -= price;
                charUnlocked[shopSelection] = true;
                spawnParticles(WIN_W / 2.0f, WIN_H / 2.0f, 1.0f, 0.85f, 0.2f, 24);
                shopToastText = "\xE2\x9C\x93 " + characters[shopSelection].name + " berhasil dibuka!";
                shopToastTimer = 2.0f;
                saveGameData();
            }
        } else {
            int lvl = charUpgradeLevel[shopSelection];
            if (lvl < 3) {
                int cost = 100 * (lvl + 1);
                if (walletCoins >= cost) {
                    walletCoins -= cost;
                    charUpgradeLevel[shopSelection]++;
                    spawnParticles(WIN_W / 2.0f, WIN_H / 2.0f, 0.6f, 1.0f, 0.6f, 24);
                    shopToastText = "\xE2\x9C\x93 " + characters[shopSelection].name + " naik ke Level " + std::to_string(charUpgradeLevel[shopSelection]) + "!";
                    shopToastTimer = 2.0f;
                    saveGameData();
                }
            }
        }
    } else {
        bool *flag = shopItemFlag(shopSelection);
        if (!*flag) {
            int price = SHOP_ITEMS[shopSelection].price;
            if (walletCoins >= price) {
                walletCoins -= price;
                *flag = true;
                spawnParticles(WIN_W / 2.0f, WIN_H / 2.0f, 0.6f, 0.85f, 1.0f, 24);
                shopToastText = "\xE2\x9C\x93 " + SHOP_ITEMS[shopSelection].name + " dibeli!";
                shopToastTimer = 2.0f;
                saveGameData();
            }
        }
    }
}

// =========================================================================
// LEADERBOARD
// =========================================================================

// Mencari karakter berdasarkan nama (dipakai Leaderboard untuk menggambar
// portrait mini dengan warna karakter yang benar-benar dipakai saat itu).
const Character *findCharacterByName(const std::string &name) {
    for (size_t i = 0; i < characters.size(); ++i) {
        if (characters[i].name == name) return &characters[i];
    }
    return nullptr;
}

// Medali bulat berlapis (emas/perak/perunggu) digambar dari primitif -
// menggantikan glyph emoji lama yang tidak selalu tampil di font bitmap.
void drawMedal(float cx, float cy, int rank) {
    float r, g, b;
    switch (rank) {
        case 0: r = 1.0f;  g = 0.82f; b = 0.2f;  break; // emas
        case 1: r = 0.78f; g = 0.82f; b = 0.88f; break; // perak
        default: r = 0.8f; g = 0.5f;  b = 0.25f; break; // perunggu
    }
    glColor4f(r, g, b, 0.25f);
    drawCircle(cx, cy, 20.0f, 22);
    glColor3f(r, g, b);
    drawCircle(cx, cy, 15.0f, 22);
    glColor4f(0.1f, 0.08f, 0.02f, 0.6f);
    drawCircleOutline(cx, cy, 15.0f, 22);
    glColor3f(0.15f, 0.1f, 0.02f);
    std::ostringstream rs; rs << (rank + 1);
    drawText(cx - 4.0f, cy - 5.0f, rs.str(), GLUT_BITMAP_HELVETICA_12);
    glColor3f(1, 1, 1);
}

void drawLeaderboard() {
    float panelW = 600.0f, panelH = 500.0f;
    float px = WIN_W / 2.0f - panelW / 2.0f;
    float py = WIN_H / 2.0f - panelH / 2.0f - screenRiseOffset();
    drawRoundedPanel(px, py, panelW, panelH, 22.0f, 0.03f, 0.03f, 0.07f, screenFadeAlpha(0.95f));
    drawRoundedPanelOutline(px, py, panelW, panelH, 22.0f, 1.0f, 0.85f, 0.3f, screenFadeAlpha(0.4f));

    drawTitleGlow(WIN_W / 2.0f - 110.0f, py + panelH - 44.0f, tr("LEADERBOARD", "LEADERBOARD"), 1.0f, 0.9f, 0.4f);

    if (leaderboardEntries.empty()) {
        glColor4f(1, 1, 1, 0.7f);
        drawText(px + 60.0f, py + panelH / 2.0f, tr("Belum ada skor. Mainkan dulu!", "No scores yet. Go play!"), GLUT_BITMAP_HELVETICA_12);
    } else {
        float rowH = 82.0f;
        float rowTop = py + panelH - 92.0f;
        for (size_t i = 0; i < leaderboardEntries.size() && i < 5; ++i) {
            const LeaderboardEntry &e = leaderboardEntries[i];
            float ry = rowTop - static_cast<float>(i) * rowH;
            bool best = (i == 0);
            float rowY = ry - rowH + 16.0f, rowHh = rowH - 10.0f;

            drawRoundedPanel(px + 24.0f, rowY, panelW - 48.0f, rowHh, 14.0f,
                              best ? 1.0f : 1.0f, best ? 0.85f : 1.0f, best ? 0.3f : 1.0f, best ? 0.2f : 0.1f);
            drawRoundedPanelOutline(px + 24.0f, rowY, panelW - 48.0f, rowHh, 14.0f, 1, 1, 1, best ? 0.4f : 0.15f);

            float rowMidY = rowY + rowHh * 0.5f;

            // Peringkat / medali (digambar, bukan emoji) - lebih besar & jelas
            if (i < 3) drawMedal(px + 52.0f, rowMidY, static_cast<int>(i));
            else { glColor4f(0.8f, 0.8f, 0.85f, 0.9f); std::ostringstream rs; rs << "#" << (i + 1); drawText(px + 40.0f, rowMidY - 6.0f, rs.str(), GLUT_BITMAP_HELVETICA_18); }

            // Portrait mini karakter (warna sesuai karakter yang dipakai saat itu)
            float portX = px + 96.0f;
            const Character *pc = findCharacterByName(e.characterName);
            if (pc != nullptr) {
                glColor3f(pc->bodyR, pc->bodyG, pc->bodyB);
                drawCircle(portX, rowMidY, 16.0f, 20);
                glColor4f(0.05f, 0.05f, 0.05f, 0.7f);
                drawCircleOutline(portX, rowMidY, 16.0f, 20);
                glColor3f(pc->wingR, pc->wingG, pc->wingB);
                drawTriangle(portX - 2.0f, rowMidY, portX - 15.0f, rowMidY + 5.0f, portX - 2.0f, rowMidY - 6.0f);
            } else {
                glColor4f(1, 1, 1, 0.3f);
                drawCircle(portX, rowMidY, 16.0f, 20);
            }
            glColor3f(1, 1, 1);

            // Skor besar
            float textX = px + 132.0f;
            glColor3f(1.0f, 0.9f, 0.4f);
            std::ostringstream scSs; scSs << e.score << " pts";
            drawText(textX, ry - 14.0f, scSs.str(), GLUT_BITMAP_HELVETICA_18);

            // Detail baris kedua: karakter, waktu, combo, coin
            glColor4f(0.85f, 0.88f, 0.95f, 0.9f);
            std::ostringstream detail;
            detail << e.characterName << "   |   " << tr("Waktu", "Time") << ": " << static_cast<int>(e.timeSurvived) << "s"
                   << "   |   Combo: x" << e.highestCombo << "   |   " << tr("Coin", "Coins") << ": " << e.coins;
            drawText(textX, ry - 34.0f, detail.str(), GLUT_BITMAP_HELVETICA_10);

            if (e.bossesDefeated > 0) {
                glColor3f(1.0f, 0.5f, 0.5f);
                std::ostringstream bs; bs << "\xE2\x9A\x94 " << tr("Boss Dikalahkan: ", "Bosses Defeated: ") << e.bossesDefeated;
                drawText(textX, ry - 52.0f, bs.str(), GLUT_BITMAP_HELVETICA_10);
            }
            glColor3f(1, 1, 1);
        }
    }

    glColor4f(1, 1, 1, 0.7f);
    drawText(WIN_W / 2.0f - 90.0f, py + 18.0f, tr("SPASI / ESC: Kembali", "SPACE / ESC: Back"), GLUT_BITMAP_HELVETICA_10);
    glColor3f(1, 1, 1);

    drawBackButton(px, py, panelH);
}

// =========================================================================
// CARA BERMAIN
// =========================================================================

int howToPlayPage = 0; // 0 = Dasar, 1 = Lanjutan
const int HOWTO_PAGE_COUNT = 2;

// Menggambar ikon kecil bergaya piktogram di sisi kiri tiap baris How-To-Play.
// `kind` memilih bentuk ikon; semuanya digambar murni dari primitif OpenGL.
void drawHowToIcon(float cx, float cy, int kind) {
    switch (kind) {
        case 0: { // Tombol SPASI (kotak "key")
            drawRoundedPanel(cx - 20.0f, cy - 12.0f, 40.0f, 24.0f, 6.0f, 0.25f, 0.6f, 0.95f, 0.9f);
            glColor3f(1, 1, 1);
            drawText(cx - 14.0f, cy - 4.0f, "SPASI", GLUT_BITMAP_HELVETICA_10);
            break;
        }
        case 1: { // Pipa / rintangan
            glColor3f(0.2f, 0.7f, 0.3f);
            drawRect(cx - 8.0f, cy - 14.0f, 16.0f, 16.0f);
            drawRect(cx - 8.0f, cy + 2.0f, 16.0f, 16.0f);
            glColor3f(1.0f, 1.0f, 1.0f);
            break;
        }
        case 2: { // Coin
            glColor3f(1.0f, 0.85f, 0.15f);
            drawCircle(cx, cy, 13.0f, 20);
            glColor3f(0.7f, 0.55f, 0.05f);
            drawCircleOutline(cx, cy, 13.0f, 20);
            glColor3f(1, 1, 1);
            break;
        }
        case 3: { // Hati / nyawa
            glColor3f(1.0f, 0.25f, 0.35f);
            drawCircle(cx - 6.0f, cy + 3.0f, 7.0f, 12);
            drawCircle(cx + 6.0f, cy + 3.0f, 7.0f, 12);
            drawTriangle(cx - 13.0f, cy, cx + 13.0f, cy, cx, cy - 15.0f);
            glColor3f(1, 1, 1);
            break;
        }
        case 4: { // Power-up (bintang)
            glColor3f(0.6f, 0.85f, 1.0f);
            drawTriangle(cx - 13.0f, cy - 4.0f, cx + 13.0f, cy - 4.0f, cx, cy + 13.0f);
            drawTriangle(cx - 13.0f, cy + 2.0f, cx + 13.0f, cy + 2.0f, cx, cy - 13.0f);
            glColor3f(1, 1, 1);
            break;
        }
        case 5: { // Combo (panah ganda)
            glColor3f(1.0f, 0.6f, 0.15f);
            drawTriangle(cx - 14.0f, cy - 8.0f, cx - 14.0f, cy + 8.0f, cx - 2.0f, cy);
            drawTriangle(cx, cy - 8.0f, cx, cy + 8.0f, cx + 14.0f, cy);
            glColor3f(1, 1, 1);
            break;
        }
        case 6: { // Wajah boss
            glColor3f(0.55f, 0.15f, 0.65f);
            drawCircle(cx, cy, 15.0f, 22);
            glColor3f(1, 1, 1);
            drawCircle(cx - 5.0f, cy + 3.0f, 3.0f, 10);
            drawCircle(cx + 5.0f, cy + 3.0f, 3.0f, 10);
            glColor3f(0.8f, 0.1f, 0.1f);
            drawCircle(cx - 5.0f, cy + 3.0f, 1.4f, 8);
            drawCircle(cx + 5.0f, cy + 3.0f, 1.4f, 8);
            glColor3f(0.1f, 0.05f, 0.1f);
            drawTriangle(cx - 6.0f, cy - 4.0f, cx + 6.0f, cy - 4.0f, cx, cy - 10.0f);
            glColor3f(1, 1, 1);
            break;
        }
        case 7: { // Orb emas
            float pulse = 1.0f + sinf(menuPulse * 4.0f) * 0.12f;
            glColor4f(1.0f, 0.85f, 0.2f, 0.35f);
            drawCircle(cx, cy, 16.0f * pulse, 18);
            glColor3f(1.0f, 0.9f, 0.3f);
            drawCircle(cx, cy, 9.0f * pulse, 16);
            glColor3f(1, 1, 1);
            break;
        }
        case 8: { // Toko (tas belanja)
            glColor3f(0.8f, 0.55f, 0.25f);
            drawRect(cx - 12.0f, cy - 12.0f, 24.0f, 20.0f);
            glColor4f(0, 0, 0, 0);
            drawCircleOutline(cx, cy + 8.0f, 8.0f, 14);
            glColor3f(1, 1, 1);
            break;
        }
        default: { // Trofi / leaderboard
            glColor3f(1.0f, 0.8f, 0.2f);
            drawRect(cx - 10.0f, cy - 10.0f, 20.0f, 14.0f);
            drawTriangle(cx - 10.0f, cy + 4.0f, cx + 10.0f, cy + 4.0f, cx, cy + 16.0f);
            glColor3f(1, 1, 1);
            drawRect(cx - 4.0f, cy - 16.0f, 8.0f, 6.0f);
            break;
        }
    }
}

struct HowToRow { int icon; std::string text; };
const std::vector<HowToRow> HOWTO_PAGE0 = {
    {0, "Tekan SPASI untuk mengepakkan sayap dan terbang ke atas"},
    {1, "Hindari pipa & rintangan (drone, batu, duri, dan lainnya)"},
    {2, "Kumpulkan coin emas untuk mengisi dompet & belanja di Toko"},
    {3, "Jaga nyawamu - permainan berakhir jika nyawa habis"},
    {4, "Ambil power-up: Shield, Slow-Mo, 2x Skor, Tiny Bird, Magnet"},
};
const std::vector<HowToRow> HOWTO_PAGE1 = {
    {5, "Lewati pipa secara beruntun untuk menaikkan Combo skor"},
    {6, "Setiap level kelipatan 5, seekor BOSS akan muncul"},
    {7, "Tangkap Orb Emas untuk melukai Boss - jangan sentuh badannya!"},
    {8, "Kunjungi Toko untuk membuka karakter baru & item permanen"},
    {9, "Cetak skor tertinggi untuk naik ke papan Leaderboard"},
};

void drawHowToPlay() {
    float panelW = 580.0f, panelH = 460.0f;
    float px = WIN_W / 2.0f - panelW / 2.0f;
    float py = WIN_H / 2.0f - panelH / 2.0f - screenRiseOffset();
    drawRoundedPanel(px, py, panelW, panelH, 22.0f, 0.03f, 0.03f, 0.07f, screenFadeAlpha(0.95f));
    drawRoundedPanelOutline(px, py, panelW, panelH, 22.0f, 1.0f, 0.85f, 0.3f, screenFadeAlpha(0.4f));

    drawTitleGlow(WIN_W / 2.0f - 110.0f, py + panelH - 42.0f, tr("CARA BERMAIN", "HOW TO PLAY"), 1.0f, 0.9f, 0.4f);

    const std::vector<HowToRow> &rows = (howToPlayPage == 0) ? HOWTO_PAGE0 : HOWTO_PAGE1;
    glColor4f(1.0f, 0.85f, 0.3f, 0.9f);
    drawText(px + 40.0f, py + panelH - 74.0f, howToPlayPage == 0 ? "1. DASAR PERMAINAN" : "2. COMBO, BOSS, & TOKO", GLUT_BITMAP_HELVETICA_12);

    float rowH = 64.0f;
    float top = py + panelH - 116.0f;
    for (size_t i = 0; i < rows.size(); ++i) {
        float ry = top - static_cast<float>(i) * rowH;
        drawRoundedPanel(px + 34.0f, ry - 30.0f, panelW - 68.0f, 50.0f, 12.0f, 1, 1, 1, 0.05f);
        drawHowToIcon(px + 68.0f, ry - 4.0f, rows[i].icon);
        glColor4f(0.92f, 0.92f, 0.97f, 0.95f);
        for (auto &line : wrapText(rows[i].text, 46)) {
            drawText(px + 100.0f, ry - 2.0f, line, GLUT_BITMAP_HELVETICA_12);
            break; // baris sudah dirancang agar muat dalam satu baris pada lebar panel ini
        }
        glColor3f(1, 1, 1);
    }

    // --- Indikator halaman + panah navigasi klik ---
    float dotsY = py + 44.0f;
    for (int i = 0; i < HOWTO_PAGE_COUNT; ++i) {
        if (i == howToPlayPage) glColor3f(1.0f, 0.85f, 0.2f); else glColor4f(1, 1, 1, 0.3f);
        drawCircle(WIN_W / 2.0f - 12.0f + i * 24.0f, dotsY, 5.0f, 12);
    }
    glColor3f(1, 1, 1);

    howToArrowRects[0].x = px + 8.0f;

    howToArrowRects[0].y = dotsY - 20.0f;

    howToArrowRects[0].w = 34.0f;

    howToArrowRects[0].h = 40.0f;
    howToArrowRects[1].x = px + panelW - 42.0f;
    howToArrowRects[1].y = dotsY - 20.0f;
    howToArrowRects[1].w = 34.0f;
    howToArrowRects[1].h = 40.0f;
    bool hoverHL = isMouseOver(howToArrowRects[0]);
    bool hoverHR = isMouseOver(howToArrowRects[1]);
    glColor4f(1, 1, 1, hoverHL ? 1.0f : 0.5f);
    drawTriangle(px + 28.0f, dotsY + 14.0f, px + 28.0f, dotsY - 14.0f, px + 10.0f, dotsY);
    glColor4f(1, 1, 1, hoverHR ? 1.0f : 0.5f);
    drawTriangle(px + panelW - 28.0f, dotsY + 14.0f, px + panelW - 28.0f, dotsY - 14.0f, px + panelW - 10.0f, dotsY);
    glColor3f(1, 1, 1);

    glColor4f(1, 1, 1, 0.7f);
    drawText(WIN_W / 2.0f - 150.0f, py + 18.0f, "\xE2\x86\x90\xE2\x86\x92 Ganti Halaman   SPASI / ESC: Kembali", GLUT_BITMAP_HELVETICA_10);
    glColor3f(1, 1, 1);

    drawBackButton(px, py, panelH);
}

// =========================================================================
// PENGATURAN (SETTINGS)
// =========================================================================

void drawSettings() {
    float rise = screenRiseOffset();
    float panelW = 460.0f, panelH = 456.0f;
    float px = WIN_W / 2.0f - panelW / 2.0f;
    float py = WIN_H / 2.0f - panelH / 2.0f - rise;
    drawRoundedPanel(px, py, panelW, panelH, 22.0f, 0.03f, 0.03f, 0.07f, screenFadeAlpha(0.95f));
    drawRoundedPanelOutline(px, py, panelW, panelH, 22.0f, 1.0f, 0.85f, 0.3f, screenFadeAlpha(0.4f));

    drawTitleGlow(WIN_W / 2.0f - 110.0f, py + panelH - 44.0f, tr("PENGATURAN", "SETTINGS"), 1.0f, 0.9f, 0.4f);

    float rowH = 50.0f;
    float top = py + panelH - 104.0f;

    auto rowRect = [&](int idx) {
        Rect r;
        r.x = px + 24.0f; r.y = top - idx * rowH - 16.0f; r.w = panelW - 48.0f; r.h = 40.0f;
        return r;
    };
    auto rowSelected = [&](int idx) { settingsRowRects[idx] = rowRect(idx); return (settingsSelection == idx) || isMouseOver(settingsRowRects[idx]); };

    // --- Difficulty (real: memengaruhi kecepatan dunia & celah rintangan) ---
    {
        float ry = top; bool sel = rowSelected(0);
        if (sel) drawRoundedPanel(rowRect(0).x, rowRect(0).y, rowRect(0).w, rowRect(0).h, 12.0f, 1.0f, 0.85f, 0.3f, 0.18f);
        glColor4f(1, 1, 1, sel ? 1.0f : 0.75f);
        drawText(px + 44.0f, ry, tr("Tingkat Kesulitan", "Difficulty"), GLUT_BITMAP_HELVETICA_12);
        glColor3f(0.7f, 1.0f, 0.7f);
        drawText(px + panelW - 150.0f, ry, DIFFICULTY_NAMES[difficultyIndex], GLUT_BITMAP_HELVETICA_12);
        glColor4f(1, 1, 1, sel ? 0.9f : 0.4f); drawText(px + panelW - 60.0f, ry, "\xE2\x97\x84 \xE2\x96\xB6", GLUT_BITMAP_HELVETICA_10);
    }
    // --- Volume (nyata, tersimpan; belum ada backend audio di freeglut) ---
    auto volRow = [&](int idx, const char *labelId, const char *labelEn, int value) {
        float ry = top - idx * rowH; bool sel = rowSelected(idx);
        if (sel) drawRoundedPanel(rowRect(idx).x, rowRect(idx).y, rowRect(idx).w, rowRect(idx).h, 12.0f, 1.0f, 0.85f, 0.3f, 0.18f);
        glColor4f(1, 1, 1, sel ? 1.0f : 0.75f);
        drawText(px + 44.0f, ry, tr(labelId, labelEn), GLUT_BITMAP_HELVETICA_12);
        drawProgressBar(px + panelW - 220.0f, ry - 3.0f, 130.0f, 10.0f, value / 100.0f, 0.4f, 0.8f, 1.0f);
        std::ostringstream vs; vs << value;
        glColor3f(1, 1, 1);
        drawText(px + panelW - 78.0f, ry, vs.str(), GLUT_BITMAP_HELVETICA_10);
    };
    volRow(1, "Volume Utama", "Master Volume", masterVolume);
    volRow(2, "Volume Musik", "Music Volume", musicVolume);
    volRow(3, "Volume Efek (SFX)", "SFX Volume", sfxVolume);

    // --- Language (real: menerjemahkan judul & label inti UI) ---
    {
        float ry = top - 4 * rowH; bool sel = rowSelected(4);
        if (sel) drawRoundedPanel(rowRect(4).x, rowRect(4).y, rowRect(4).w, rowRect(4).h, 12.0f, 1.0f, 0.85f, 0.3f, 0.18f);
        glColor4f(1, 1, 1, sel ? 1.0f : 0.75f);
        drawText(px + 44.0f, ry, tr("Bahasa", "Language"), GLUT_BITMAP_HELVETICA_12);
        glColor3f(0.7f, 1.0f, 0.7f);
        drawText(px + panelW - 150.0f, ry, LANGUAGE_NAMES[languageIndex], GLUT_BITMAP_HELVETICA_12);
        glColor4f(1, 1, 1, sel ? 0.9f : 0.4f); drawText(px + panelW - 60.0f, ry, "\xE2\x97\x84 \xE2\x96\xB6", GLUT_BITMAP_HELVETICA_10);
    }
    // --- Fullscreen (real: glutFullScreenToggle) ---
    {
        float ry = top - 5 * rowH; bool sel = rowSelected(5);
        if (sel) drawRoundedPanel(rowRect(5).x, rowRect(5).y, rowRect(5).w, rowRect(5).h, 12.0f, 1.0f, 0.85f, 0.3f, 0.18f);
        glColor4f(1, 1, 1, sel ? 1.0f : 0.75f);
        drawText(px + 44.0f, ry, tr("Layar Penuh", "Fullscreen"), GLUT_BITMAP_HELVETICA_12);
        glColor3f(0.7f, 1.0f, 0.7f);
        drawText(px + panelW - 150.0f, ry, isFullscreen ? tr("AKTIF", "ON") : tr("MATI", "OFF"), GLUT_BITMAP_HELVETICA_12);
    }
    // --- Reset Progress ---
    {
        float ry = top - 6 * rowH; bool sel = rowSelected(6);
        if (sel) drawRoundedPanel(rowRect(6).x, rowRect(6).y, rowRect(6).w, rowRect(6).h, 12.0f, 1.0f, 0.2f, 0.2f, 0.25f);
        glColor3f(1.0f, 0.4f, 0.4f);
        drawText(px + 44.0f, ry, resetConfirmPending ? tr("Tekan lagi untuk KONFIRMASI reset!", "Press again to CONFIRM reset!")
                                                       : tr("Reset Progress", "Reset Progress"), GLUT_BITMAP_HELVETICA_12);
    }
    glColor3f(1, 1, 1);

    glColor4f(1, 1, 1, 0.65f);
    drawText(px + 40.0f, py + 14.0f, tr("\xE2\x86\x91\xE2\x86\x93 Pilih   \xE2\x86\x90\xE2\x86\x92 Ubah   SPASI/Klik: Konfirmasi",
                                          "\xE2\x86\x91\xE2\x86\x93 Select   \xE2\x86\x90\xE2\x86\x92 Change   SPACE/Click: Confirm"), GLUT_BITMAP_HELVETICA_10);
    glColor3f(1, 1, 1);

    drawBackButton(px, py, panelH);
}

// Menyesuaikan baris pengaturan yang sedang dipilih (dipanggil dari tombol kiri/kanan)
void adjustSettingsRow(int dir) {
    switch (settingsSelection) {
        case 0: difficultyIndex = ((difficultyIndex + dir) % 3 + 3) % 3; break;
        case 1: masterVolume = std::max(0, std::min(100, masterVolume + dir * 10)); break;
        case 2: musicVolume  = std::max(0, std::min(100, musicVolume + dir * 10)); break;
        case 3: sfxVolume    = std::max(0, std::min(100, sfxVolume + dir * 10)); break;
        case 4: languageIndex = ((languageIndex + dir) % 2 + 2) % 2; break;
        case 5: isFullscreen = !isFullscreen; glutFullScreenToggle(); break;
        default: break;
    }
    resetConfirmPending = false;
    saveGameData();
}

// Menjalankan aksi baris pengaturan yang sedang dipilih (dipanggil dari SPASI/klik)
void activateSettingsRow() {
    if (settingsSelection == 0) {
        difficultyIndex = (difficultyIndex + 1) % 3;
        resetConfirmPending = false;
        saveGameData();
    } else if (settingsSelection >= 1 && settingsSelection <= 3) {
        int *vol = (settingsSelection == 1) ? &masterVolume : (settingsSelection == 2) ? &musicVolume : &sfxVolume;
        *vol += 10;
        if (*vol > 100) *vol = 0;
        resetConfirmPending = false;
        saveGameData();
    } else if (settingsSelection == 4) {
        languageIndex = (languageIndex + 1) % 2;
        resetConfirmPending = false;
        saveGameData();
    } else if (settingsSelection == 5) {
        isFullscreen = !isFullscreen;
        glutFullScreenToggle();
        resetConfirmPending = false;
    } else if (settingsSelection == 6) {
        if (resetConfirmPending) {
            // Reset total progres pemain ke nilai awal
            walletCoins = 0;
            highScore = 0;
            leaderboardEntries.clear();
            for (size_t i = 0; i < charUnlocked.size(); ++i) charUnlocked[i] = (i < characters.size() && characters[i].price <= 0);
            for (size_t i = 0; i < charUpgradeLevel.size(); ++i) charUpgradeLevel[i] = 0;
            itemExtraLife = itemHeadStartShield = itemCoinBooster = itemMagnetBoost = false;
            for (auto &a : achievements) a.unlocked = false;
            saveGameData();
            resetConfirmPending = false;
        } else {
            resetConfirmPending = true;
        }
    }
}

// =========================================================================
// KREDIT (CREDITS)
// =========================================================================

void drawCredits() {
    float rise = screenRiseOffset();
    float panelW = 460.0f, panelH = 360.0f;
    float px = WIN_W / 2.0f - panelW / 2.0f;
    float py = WIN_H / 2.0f - panelH / 2.0f - rise;
    drawRoundedPanel(px, py, panelW, panelH, 22.0f, 0.03f, 0.03f, 0.07f, screenFadeAlpha(0.95f));
    drawRoundedPanelOutline(px, py, panelW, panelH, 22.0f, 1.0f, 0.85f, 0.3f, screenFadeAlpha(0.4f));

    drawTitleGlow(WIN_W / 2.0f - 70.0f, py + panelH - 44.0f, "KREDIT", 1.0f, 0.9f, 0.4f);

    const char *lines[] = {
        "FLAPPY ARCADE ADVANCED",
        "",
        "Dikembangkan sebagai proyek akhir mata kuliah",
        "Grafika Komputer (Computer Graphics)",
        "Universitas Ahmad Dahlan",
        "",
        "Dibangun dengan C++ & OpenGL/GLUT (freeglut)",
        "Desain UI/UX, gameplay, & seluruh aset visual",
        "digambar langsung dengan primitif OpenGL",
        "",
        "Terima kasih sudah bermain!",
    };
    float ty = py + panelH - 90.0f;
    for (const char *l : lines) {
        glColor4f(0.9f, 0.9f, 0.96f, screenFadeAlpha(0.92f));
        drawText(WIN_W / 2.0f - static_cast<float>(strlen(l)) * 3.4f, ty, l, GLUT_BITMAP_HELVETICA_12);
        ty -= 22.0f;
    }

    glColor4f(1, 1, 1, 0.65f);
    drawText(WIN_W / 2.0f - 90.0f, py + 18.0f, "SPASI / ESC: Kembali", GLUT_BITMAP_HELVETICA_10);
    glColor3f(1, 1, 1);

    drawBackButton(px, py, panelH);
}

const char *GAMEOVER_BUTTONS[4] = {"COBA LAGI", "KARAKTER", "LEADERBOARD", "MENU UTAMA"};
const char *GAMEOVER_BUTTONS_EN[4] = {"RETRY", "CHARACTER", "LEADERBOARD", "MAIN MENU"};

void drawGameOverScreen() {
    glColor4f(0, 0, 0, 0.6f);
    drawRect(0, 0, static_cast<float>(WIN_W), static_cast<float>(WIN_H));

    float panelW = 400.0f, panelH = 470.0f;
    float px = WIN_W / 2.0f - panelW / 2.0f;
    float py = WIN_H / 2.0f - panelH / 2.0f - screenRiseOffset();
    drawRoundedPanel(px, py, panelW, panelH, 20.0f, 0.05f, 0.03f, 0.04f, screenFadeAlpha(0.95f));
    drawRoundedPanelOutline(px, py, panelW, panelH, 20.0f, 0.9f, 0.2f, 0.2f, screenFadeAlpha(0.5f));

    drawTitleGlow(WIN_W / 2.0f - 95.0f, py + panelH - 40.0f, tr("GAME OVER", "GAME OVER"), 0.95f, 0.25f, 0.25f);

    float bannerTopY = py + panelH - 72.0f;
    if (newHighScoreFlag) {
        float bannerW = 220.0f;
        float bx = WIN_W / 2.0f - bannerW / 2.0f;
        float bannerBlink = 0.7f + 0.3f * sinf(menuPulse * 6.0f);
        drawRoundedPanel(bx, bannerTopY, bannerW, 24.0f, 12.0f, 1.0f, 0.8f, 0.1f, 0.5f * bannerBlink + 0.2f);
        drawTextShadow(bx + 16.0f, bannerTopY + 8.0f, tr("\xE2\x98\x85 REKOR BARU! \xE2\x98\x85", "\xE2\x98\x85 NEW RECORD! \xE2\x98\x85"), GLUT_BITMAP_HELVETICA_12, 1.0f, 0.95f, 0.5f);
    } else if (bossesDefeatedThisRun > 0) {
        float bannerW = 240.0f;
        float bx = WIN_W / 2.0f - bannerW / 2.0f;
        drawRoundedPanel(bx, bannerTopY, bannerW, 24.0f, 12.0f, 1.0f, 0.5f, 0.2f, 0.4f);
        drawTextShadow(bx + 12.0f, bannerTopY + 8.0f, tr("\xE2\x9A\x94 Boss Berhasil Dikalahkan!", "\xE2\x9A\x94 Boss Defeated!"), GLUT_BITMAP_HELVETICA_12, 1.0f, 0.85f, 0.6f);
    }

    float y = py + panelH - 104.0f;
    auto statLine = [&](const std::string &label, const std::string &value, float r, float g, float b) {
        glColor4f(0.85f, 0.85f, 0.9f, 0.9f);
        drawText(px + 30.0f, y, label, GLUT_BITMAP_HELVETICA_12);
        glColor3f(r, g, b);
        drawText(px + panelW - 30.0f - value.size() * 8.5f, y, value, GLUT_BITMAP_HELVETICA_12);
        y -= 24.0f;
    };

    std::ostringstream v1; v1 << score;              statLine(tr("Skor Akhir", "Final Score"), v1.str(), 1.0f, 0.9f, 0.3f);
    std::ostringstream v2; v2 << highScore;           statLine(tr("Skor Tertinggi", "Highest Score"), v2.str(), 1.0f, 0.75f, 0.2f);
    std::ostringstream v3; v3 << level;               statLine(tr("Level Tercapai", "Level Reached"), v3.str(), 0.6f, 0.9f, 1.0f);
    std::ostringstream v4; v4 << coins << " (+" << coins << " coin)"; statLine(tr("Coin Didapat", "Coins Earned"), v4.str(), 1.0f, 0.85f, 0.15f);
    std::ostringstream v5; v5 << static_cast<int>(gameTime) << "s"; statLine(tr("Waktu Bertahan", "Time Survived"), v5.str(), 0.8f, 0.8f, 0.85f);
    std::ostringstream v6; v6 << "x" << comboMax;     statLine(tr("Combo Tertinggi", "Max Combo"), v6.str(), 1.0f, 0.5f, 0.2f);
    std::ostringstream v7; v7 << bossesDefeatedThisRun; statLine(tr("Boss Dikalahkan", "Bosses Defeated"), v7.str(), 1.0f, 0.4f, 0.4f);

    glColor4f(0.7f, 0.9f, 1.0f, 0.9f);
    std::string missionLine = (currentMission.completed ? "\xE2\x9C\x93 " : "\xE2\x9C\x97 ") + currentMission.description;
    drawText(px + 30.0f, y - 4.0f, tr("Misi:", "Mission:"), GLUT_BITMAP_HELVETICA_10);
    glColor3f(currentMission.completed ? 0.6f : 1.0f, currentMission.completed ? 1.0f : 0.5f, currentMission.completed ? 0.6f : 0.5f);
    drawText(px + 30.0f, y - 20.0f, missionLine.substr(0, 44), GLUT_BITMAP_HELVETICA_10);
    glColor3f(1, 1, 1);

    // --- 4 tombol aksi, navigasi kiri/kanan, dengan animasi seleksi & tekan ---
    float btnY = py + 26.0f;
    float btnW = (panelW - 60.0f) / 2.0f - 8.0f;
    float btnH = 34.0f;
    for (int i = 0; i < 4; ++i) {
        int col = i % 2, row = i / 2;
        float bx = px + 30.0f + col * (btnW + 16.0f);
        float by = btnY + (1 - row) * (btnH + 10.0f);
        gameOverButtonRects[i].x = bx;
        gameOverButtonRects[i].y = by;
        gameOverButtonRects[i].w = btnW;
        gameOverButtonRects[i].h = btnH;
        bool hovered = isMouseOver(gameOverButtonRects[i]);
        if (hovered) gameOverSelection = i;
        bool sel = (i == gameOverSelection);
        bool pressed = sel && hovered && mouseIsDown;
        float pulse = sel ? (0.55f + 0.35f * sinf(menuPulse * 5.0f)) : 0.0f;
        float pby = pressed ? by + 1.5f : by;
        drawRoundedPanel(bx, pby, btnW, btnH, 16.0f, sel ? 1.0f : 0.25f, sel ? 0.35f : 0.25f, sel ? 0.2f : 0.28f, pressed ? 0.7f : (sel ? (0.45f * pulse + 0.35f) : 0.35f));
        drawRoundedPanelOutline(bx, pby, btnW, btnH, 16.0f, 1, 1, 1, sel ? 0.5f : 0.15f);
        const char *label = tr(GAMEOVER_BUTTONS[i], GAMEOVER_BUTTONS_EN[i]);
        if (sel) drawTextShadow(bx + 14.0f, pby + 11.0f, label, GLUT_BITMAP_HELVETICA_12, 1, 1, 1);
        else { glColor4f(1, 1, 1, 0.7f); drawText(bx + 14.0f, pby + 11.0f, label, GLUT_BITMAP_HELVETICA_12); }
    }
    glColor4f(1, 1, 1, 0.6f);
    drawText(px + 30.0f, py - 16.0f, tr("\xE2\x86\x90\xE2\x86\x92\xE2\x86\x91\xE2\x86\x93 Pilih   SPASI/Klik: Konfirmasi", "\xE2\x86\x90\xE2\x86\x92\xE2\x86\x91\xE2\x86\x93 Select   SPACE/Click: Confirm"), GLUT_BITMAP_HELVETICA_10);
    glColor3f(1, 1, 1);

    drawBackButton(px, py, panelH);
}

// Menjalankan aksi tombol yang sedang dipilih di layar Game Over.
void activateGameOverButton() {
    switch (gameOverSelection) {
        case 0: resetGame(); gameState = GameState::PLAYING; break;
        case 1: gameState = GameState::CHARACTER_SELECT; break;
        case 2: gameState = GameState::LEADERBOARD; break;
        case 3: gameState = GameState::MENU; menuSelection = 0; break;
        default: break;
    }
}

// =========================================================================
// MENU JEDA (PAUSE) - muncul saat ESC ditekan selama bermain
// =========================================================================

const char *PAUSE_BUTTONS_ID[6] = {"RESUME", "RESTART", "KARAKTER", "PENGATURAN", "MENU UTAMA", "KELUAR PERMAINAN"};
const char *PAUSE_BUTTONS_EN[6] = {"RESUME", "RESTART", "CHARACTER", "SETTINGS", "MAIN MENU", "QUIT GAME"};
const int PAUSE_BUTTON_COUNT = 6;

void drawPauseMenu() {
    // Overlay gelap di atas adegan permainan yang dibekukan
    glColor4f(0, 0, 0, 0.55f);
    drawRect(0, 0, static_cast<float>(WIN_W), static_cast<float>(WIN_H));

    float panelW = 340.0f, panelH = 500.0f;
    float px = WIN_W / 2.0f - panelW / 2.0f;
    float py = WIN_H / 2.0f - panelH / 2.0f - screenRiseOffset();
    drawRoundedPanel(px, py, panelW, panelH, 22.0f, 0.03f, 0.03f, 0.07f, screenFadeAlpha(0.95f));
    drawRoundedPanelOutline(px, py, panelW, panelH, 22.0f, 1.0f, 0.85f, 0.3f, screenFadeAlpha(0.45f));

    drawTitleGlow(WIN_W / 2.0f - 55.0f, py + panelH - 50.0f, tr("JEDA", "PAUSED"), 1.0f, 0.9f, 0.4f);

    float btnW = panelW - 60.0f, btnH = 44.0f;
    float top = py + panelH - 110.0f;
    for (int i = 0; i < PAUSE_BUTTON_COUNT; ++i) {
        float by = top - i * (btnH + 14.0f);
        float bx = px + 30.0f;
        pauseButtonRects[i].x = bx;
        pauseButtonRects[i].y = by;
        pauseButtonRects[i].w = btnW;
        pauseButtonRects[i].h = btnH;
        bool hovered = isMouseOver(pauseButtonRects[i]);
        if (hovered) pauseSelection = i;
        bool sel = (i == pauseSelection);
        bool pressed = sel && hovered && mouseIsDown;
        float pulse = sel ? (0.55f + 0.35f * sinf(menuPulse * 5.0f)) : 0.0f;
        float pby = pressed ? by + 1.5f : by; // sedikit "tertekan" ke bawah saat diklik
        drawRoundedPanel(px + 30.0f, pby, btnW, btnH, 18.0f,
                          sel ? 1.0f : 0.25f, sel ? 0.55f : 0.25f, sel ? 0.15f : 0.28f,
                          pressed ? 0.75f : (sel ? (0.4f * pulse + 0.35f) : 0.3f));
        drawRoundedPanelOutline(px + 30.0f, pby, btnW, btnH, 18.0f, 1, 1, 1, sel ? 0.55f : 0.15f);
        const char *label = tr(PAUSE_BUTTONS_ID[i], PAUSE_BUTTONS_EN[i]);
        float tx = px + 30.0f + btnW / 2.0f - static_cast<float>(strlen(label)) * 4.5f;
        if (sel) drawTextShadow(tx, pby + 15.0f, label, GLUT_BITMAP_HELVETICA_12, 1, 1, 1);
        else { glColor4f(1, 1, 1, 0.75f); drawText(tx, pby + 15.0f, label, GLUT_BITMAP_HELVETICA_12); }
    }
    glColor3f(1, 1, 1);

    glColor4f(1, 1, 1, 0.6f);
    drawText(px + 30.0f, py + 16.0f, tr("\xE2\x86\x91\xE2\x86\x93 Pilih   SPASI/Klik: Konfirmasi   ESC: Resume",
                                          "\xE2\x86\x91\xE2\x86\x93 Select   SPACE/Click: Confirm   ESC: Resume"), GLUT_BITMAP_HELVETICA_10);
    glColor3f(1, 1, 1);
}

// Menjalankan aksi tombol yang sedang dipilih di menu jeda.
void activatePauseButton() {
    switch (pauseSelection) {
        case 0: gameState = GameState::PLAYING; break;
        case 1: resetGame(); gameState = GameState::PLAYING; break;
        case 2: backTarget = GameState::PAUSED; gameState = GameState::CHARACTER_SELECT; break;
        case 3: backTarget = GameState::PAUSED; settingsSelection = 0; gameState = GameState::SETTINGS; break;
        case 4: gameState = GameState::MENU; menuSelection = 0; break;
        case 5: exit(0); break;
        default: break;
    }
}

// =========================================================================
// UPDATE UTAMA
// =========================================================================

void updateGame(float dt) {
    gameTime += dt;
    noHitTimer += dt;

    updateDayCycle(dt);
    updateBackgroundDecor(dt);

    updateBird(dt);

    // Jejak partikel halus di belakang burung selama terbang, agar gerakan
    // terasa lebih hidup (warnanya menyesuaikan karakter yang dipilih).
    trailSpawnTimer += dt;
    if (trailSpawnTimer >= 0.035f && !characters.empty()) {
        trailSpawnTimer = 0.0f;
        const Character &ch = characters[selectedCharacter];
        Particle p;
        p.x = bird.x - bird.radius * 0.6f;
        p.y = bird.y;
        p.vx = -40.0f - fabsf(bird.velY) * 0.15f;
        p.vy = bird.velY * 0.1f;
        p.maxLife = 0.35f;
        p.life = p.maxLife;
        p.r = ch.trailR; p.g = ch.trailG; p.b = ch.trailB;
        particles.push_back(p);
    }

    if (invincible) {
        invincibleTimer -= dt;
        if (invincibleTimer <= 0.0f) invincible = false;
    }

    updatePowerUpTimers(dt);
    updatePipes(dt);
    updateObstacles(dt);
    updatePowerUps(dt);
    updateCoins(dt);
    updateParticles(dt);
    updateBoss(dt);
    updateSpawners(dt);

    updateLevel();
    checkCollisions();
    updateMissionProgress(dt);
    checkAchievements();

    if (recentUnlockTimer > 0.0f) recentUnlockTimer -= dt;
    if (worldTransitionTimer > 0.0f) worldTransitionTimer -= dt;

    if (bird.y - bird.radius < GROUND_Y - 5.0f) {
        // pengaman tambahan jika lolos dari check utama
    }
}

// =========================================================================
// GLUT CALLBACKS
// =========================================================================

void display() {
    glClear(GL_COLOR_BUFFER_BIT);
    glLoadIdentity();

    // Screen shake: geser sedikit seluruh adegan saat tabrakan / game over
    if (screenShakeTimer > 0.0f) {
        float mag = screenShakeMag * (screenShakeTimer / 0.45f);
        float sx = randRange(-mag, mag);
        float sy = randRange(-mag, mag);
        glTranslatef(sx, sy, 0.0f);
    } else if (gameState != GameState::PLAYING) {
        // Gentle camera drift: hanya di layar menu, agar terasa hidup tanpa mengganggu gameplay
        float driftX = sinf(menuPulse * 0.35f) * 5.0f;
        float driftY = cosf(menuPulse * 0.27f) * 3.5f;
        glTranslatef(driftX, driftY, 0.0f);
    }

    drawBackground();
    if (gameState != GameState::PLAYING && gameState != GameState::PAUSED) drawAmbientSparks();

    if (gameState == GameState::PLAYING || gameState == GameState::GAMEOVER || gameState == GameState::PAUSED) {
        for (auto &p : pipes) drawPipe(p);
        for (auto &o : obstacles) drawObstacle(o);
        drawFireballs();
        drawBoss();
        drawBossOrbs();
        drawCoins();
        drawPowerUps();
        drawParticles();
        drawBird();
        if (gameState == GameState::PLAYING) drawHUD();
        drawWorldTransition();
    }

    if (gameState == GameState::MENU) {
        drawMenu();
    } else if (gameState == GameState::CHARACTER_SELECT) {
        drawCharacterSelect();
    } else if (gameState == GameState::SHOP) {
        drawShop();
    } else if (gameState == GameState::LEADERBOARD) {
        drawLeaderboard();
    } else if (gameState == GameState::HOW_TO_PLAY) {
        drawHowToPlay();
    } else if (gameState == GameState::SETTINGS) {
        drawSettings();
    } else if (gameState == GameState::CREDITS) {
        drawCredits();
    } else if (gameState == GameState::GAMEOVER) {
        drawGameOverScreen();
    } else if (gameState == GameState::PAUSED) {
        drawPauseMenu();
    }

    glutSwapBuffers();
}

int lastTimeMs = 0;

void timerFunc(int value) {
    int currentMs = glutGet(GLUT_ELAPSED_TIME);
    float dt = (currentMs - lastTimeMs) / 1000.0f;
    if (dt > 0.05f) dt = 0.05f; // batasi delta agar stabil (menghindari lompatan besar)
    lastTimeMs = currentMs;

    menuPulse += dt;
    if (gameState != lastGameStateForFade) { lastGameStateForFade = gameState; screenFadeAnim = 0.0f; }
    if (screenFadeAnim < 1.0f) screenFadeAnim = std::min(1.0f, screenFadeAnim + dt * 3.5f);
    if (charSwitchAnim < 1.0f) charSwitchAnim = std::min(1.0f, charSwitchAnim + dt * 3.2f);
    if (shopToastTimer > 0.0f) shopToastTimer -= dt;
    if (screenShakeTimer > 0.0f) screenShakeTimer -= dt;

    if (gameState == GameState::PLAYING) {
        updateGame(dt);
    } else {
        // tetap animasikan background pada menu/game over agar tidak statis
        updateDayCycle(dt);
        updateBackgroundDecor(dt);
        updateParticles(dt);
    }

    glutPostRedisplay();
    glutTimerFunc(16, timerFunc, 0); // sekitar 60 FPS
}

// Menjalankan aksi opsi menu utama yang sedang dipilih (SPASI atau klik mouse).
void activateMenuSelection() {
    backTarget = GameState::MENU; // semua sub-menu yang dibuka dari sini akan kembali ke Main Menu
    switch (menuSelection) {
        case 0: // Mulai Permainan
            resetGame();
            gameState = GameState::PLAYING;
            break;
        case 1: gameState = GameState::CHARACTER_SELECT; break;
        case 2: shopTab = ShopTab::CHARACTERS; shopSelection = 0; gameState = GameState::SHOP; break;
        case 3: gameState = GameState::LEADERBOARD; break;
        case 4: gameState = GameState::HOW_TO_PLAY; break;
        case 5: gameState = GameState::SETTINGS; settingsSelection = 0; break;
        case 6: gameState = GameState::CREDITS; break;
        case 7: exit(0); break;
        default: break;
    }
}

void keyboard(unsigned char key, int x, int y) {
    (void)x; (void)y;
    if (key == ' ') {
        if (gameState == GameState::MENU) {
            activateMenuSelection();
        } else if (gameState == GameState::CHARACTER_SELECT) {
            bool unlocked = !charUnlocked.empty() && selectedCharacter < static_cast<int>(charUnlocked.size())
                             && charUnlocked[selectedCharacter];
            if (unlocked) {
                resetGame();
                gameState = GameState::PLAYING;
            } else {
                // Karakter masih terkunci -> langsung arahkan ke Toko untuk membelinya
                shopTab = ShopTab::CHARACTERS;
                shopSelection = selectedCharacter;
                backTarget = GameState::CHARACTER_SELECT;
                gameState = GameState::SHOP;
            }
        } else if (gameState == GameState::SHOP) {
            tryShopPurchase();
        } else if (gameState == GameState::LEADERBOARD || gameState == GameState::HOW_TO_PLAY) {
            gameState = backTarget;
        } else if (gameState == GameState::SETTINGS) {
            activateSettingsRow();
        } else if (gameState == GameState::CREDITS) {
            gameState = backTarget;
        } else if (gameState == GameState::PLAYING) {
            flapBird();
        } else if (gameState == GameState::GAMEOVER) {
            activateGameOverButton();
        } else if (gameState == GameState::PAUSED) {
            activatePauseButton();
        }
    } else if (key == 27) { // ESC
        if (gameState == GameState::CHARACTER_SELECT || gameState == GameState::SHOP ||
            gameState == GameState::LEADERBOARD || gameState == GameState::HOW_TO_PLAY ||
            gameState == GameState::SETTINGS || gameState == GameState::CREDITS ||
            gameState == GameState::GAMEOVER) {
            gameState = backTarget;
            resetConfirmPending = false;
        } else if (gameState == GameState::PLAYING) {
            pauseSelection = 0;
            gameState = GameState::PAUSED;
        } else if (gameState == GameState::PAUSED) {
            gameState = GameState::PLAYING;
        } else if (gameState == GameState::MENU) {
            exit(0);
        } else {
            exit(0);
        }
    } else if (key == 'a' || key == 'A') {
        if (gameState == GameState::CHARACTER_SELECT && !characters.empty()) {
            setSelectedCharacter(selectedCharacter - 1);
        } else if (gameState == GameState::GAMEOVER) {
            if (gameOverSelection % 2 == 1) gameOverSelection -= 1;
        } else if (gameState == GameState::HOW_TO_PLAY) {
            howToPlayPage = (howToPlayPage - 1 + HOWTO_PAGE_COUNT) % HOWTO_PAGE_COUNT;
        }
    } else if (key == 'd' || key == 'D') {
        if (gameState == GameState::CHARACTER_SELECT && !characters.empty()) {
            setSelectedCharacter(selectedCharacter + 1);
        } else if (gameState == GameState::GAMEOVER) {
            if (gameOverSelection % 2 == 0) gameOverSelection += 1;
        } else if (gameState == GameState::HOW_TO_PLAY) {
            howToPlayPage = (howToPlayPage + 1) % HOWTO_PAGE_COUNT;
        }
    } else if (key == 'w' || key == 'W') {
        if (gameState == GameState::MENU) menuSelection = (menuSelection - 1 + MENU_OPTION_COUNT) % MENU_OPTION_COUNT;
        else if (gameState == GameState::SHOP) { int c = shopListCount(); if (c > 0) shopSelection = (shopSelection - 1 + c) % c; }
        else if (gameState == GameState::SETTINGS) { settingsSelection = (settingsSelection - 1 + SETTINGS_ROW_COUNT) % SETTINGS_ROW_COUNT; resetConfirmPending = false; }
        else if (gameState == GameState::GAMEOVER) { if (gameOverSelection >= 2) gameOverSelection -= 2; }
        else if (gameState == GameState::PAUSED) { pauseSelection = (pauseSelection - 1 + PAUSE_BUTTON_COUNT) % PAUSE_BUTTON_COUNT; }
    } else if (key == 's' || key == 'S') {
        if (gameState == GameState::MENU) menuSelection = (menuSelection + 1) % MENU_OPTION_COUNT;
        else if (gameState == GameState::SHOP) { int c = shopListCount(); if (c > 0) shopSelection = (shopSelection + 1) % c; }
        else if (gameState == GameState::SETTINGS) { settingsSelection = (settingsSelection + 1) % SETTINGS_ROW_COUNT; resetConfirmPending = false; }
        else if (gameState == GameState::GAMEOVER) { if (gameOverSelection < 2) gameOverSelection += 2; }
        else if (gameState == GameState::PAUSED) { pauseSelection = (pauseSelection + 1) % PAUSE_BUTTON_COUNT; }
    } else if (key == '\t') {
        if (gameState == GameState::SHOP) {
            shopTab = (shopTab == ShopTab::CHARACTERS) ? ShopTab::ITEMS : ShopTab::CHARACTERS;
            shopSelection = 0;
        }
    }
}

// Navigasi menggunakan tombol panah (kiri/kanan untuk karakter, atas/bawah untuk menu & toko)
void specialKeys(int key, int x, int y) {
    (void)x; (void)y;
    if (gameState == GameState::CHARACTER_SELECT && !characters.empty()) {
        if (key == GLUT_KEY_LEFT) {
            setSelectedCharacter(selectedCharacter - 1);
        } else if (key == GLUT_KEY_RIGHT) {
            setSelectedCharacter(selectedCharacter + 1);
        }
    } else if (gameState == GameState::MENU) {
        if (key == GLUT_KEY_UP) menuSelection = (menuSelection - 1 + MENU_OPTION_COUNT) % MENU_OPTION_COUNT;
        else if (key == GLUT_KEY_DOWN) menuSelection = (menuSelection + 1) % MENU_OPTION_COUNT;
    } else if (gameState == GameState::SHOP) {
        int c = shopListCount();
        if (c > 0) {
            if (key == GLUT_KEY_UP) shopSelection = (shopSelection - 1 + c) % c;
            else if (key == GLUT_KEY_DOWN) shopSelection = (shopSelection + 1) % c;
        }
        if (key == GLUT_KEY_LEFT || key == GLUT_KEY_RIGHT) {
            shopTab = (shopTab == ShopTab::CHARACTERS) ? ShopTab::ITEMS : ShopTab::CHARACTERS;
            shopSelection = 0;
        }
    } else if (gameState == GameState::SETTINGS) {
        if (key == GLUT_KEY_UP) { settingsSelection = (settingsSelection - 1 + SETTINGS_ROW_COUNT) % SETTINGS_ROW_COUNT; resetConfirmPending = false; }
        else if (key == GLUT_KEY_DOWN) { settingsSelection = (settingsSelection + 1) % SETTINGS_ROW_COUNT; resetConfirmPending = false; }
        else if (key == GLUT_KEY_LEFT) adjustSettingsRow(-1);
        else if (key == GLUT_KEY_RIGHT) adjustSettingsRow(1);
    } else if (gameState == GameState::GAMEOVER) {
        if (key == GLUT_KEY_LEFT) { if (gameOverSelection % 2 == 1) gameOverSelection -= 1; }
        else if (key == GLUT_KEY_RIGHT) { if (gameOverSelection % 2 == 0) gameOverSelection += 1; }
        else if (key == GLUT_KEY_UP) { if (gameOverSelection >= 2) gameOverSelection -= 2; }
        else if (key == GLUT_KEY_DOWN) { if (gameOverSelection < 2) gameOverSelection += 2; }
    } else if (gameState == GameState::PAUSED) {
        if (key == GLUT_KEY_UP) pauseSelection = (pauseSelection - 1 + PAUSE_BUTTON_COUNT) % PAUSE_BUTTON_COUNT;
        else if (key == GLUT_KEY_DOWN) pauseSelection = (pauseSelection + 1) % PAUSE_BUTTON_COUNT;
    } else if (gameState == GameState::HOW_TO_PLAY) {
        if (key == GLUT_KEY_LEFT) howToPlayPage = (howToPlayPage - 1 + HOWTO_PAGE_COUNT) % HOWTO_PAGE_COUNT;
        else if (key == GLUT_KEY_RIGHT) howToPlayPage = (howToPlayPage + 1) % HOWTO_PAGE_COUNT;
    }
}

// =========================================================================
// DISPATCHER KLIK MOUSE
// =========================================================================
// Menguji posisi klik terhadap Rect yang disimpan oleh frame gambar
// terakhir, lalu memanggil aksi yang SAMA dengan tombol SPASI/keyboard,
// sehingga navigasi mouse & keyboard selalu konsisten.

void handleMouseClick() {
    // Tombol "Back" pojok kiri-atas berlaku di semua sub-menu (bukan Main Menu)
    if (gameState != GameState::MENU && gameState != GameState::PLAYING && gameState != GameState::PAUSED) {
        if (isMouseOver(backButtonRect)) { goBack(); return; }
    }

    switch (gameState) {
        case GameState::MENU:
            for (int i = 0; i < MENU_OPTION_COUNT; ++i) {
                if (isMouseOver(mainMenuItemRects[i])) { menuSelection = i; activateMenuSelection(); return; }
            }
            break;
        case GameState::CHARACTER_SELECT:
            if (isMouseOver(charSelectArrowRects[0])) { setSelectedCharacter(selectedCharacter - 1); return; }
            if (isMouseOver(charSelectArrowRects[1])) { setSelectedCharacter(selectedCharacter + 1); return; }
            break;
        case GameState::SHOP:
            if (isMouseOver(shopTabRects[0])) { shopTab = ShopTab::CHARACTERS; shopSelection = 0; return; }
            if (isMouseOver(shopTabRects[1])) { shopTab = ShopTab::ITEMS; shopSelection = 0; return; }
            if (isMouseOver(shopArrowRects[0])) { int c = shopListCount(); if (c > 0) shopSelection = (shopSelection - 1 + c) % c; return; }
            if (isMouseOver(shopArrowRects[1])) { int c = shopListCount(); if (c > 0) shopSelection = (shopSelection + 1) % c; return; }
            if (isMouseOver(shopActionRect)) { tryShopPurchase(); return; }
            break;
        case GameState::SETTINGS:
            for (int i = 0; i < SETTINGS_ROW_COUNT; ++i) {
                if (isMouseOver(settingsRowRects[i])) { settingsSelection = i; activateSettingsRow(); return; }
            }
            break;
        case GameState::HOW_TO_PLAY:
            if (isMouseOver(howToArrowRects[0])) { howToPlayPage = (howToPlayPage - 1 + HOWTO_PAGE_COUNT) % HOWTO_PAGE_COUNT; return; }
            if (isMouseOver(howToArrowRects[1])) { howToPlayPage = (howToPlayPage + 1) % HOWTO_PAGE_COUNT; return; }
            break;
        case GameState::GAMEOVER:
            for (int i = 0; i < 4; ++i) {
                if (isMouseOver(gameOverButtonRects[i])) { gameOverSelection = i; activateGameOverButton(); return; }
            }
            break;
        case GameState::PAUSED:
            for (int i = 0; i < PAUSE_BUTTON_COUNT; ++i) {
                if (isMouseOver(pauseButtonRects[i])) { pauseSelection = i; activatePauseButton(); return; }
            }
            break;
        case GameState::LEADERBOARD:
        case GameState::CREDITS:
        case GameState::PLAYING:
        default:
            break; // layar ini hanya punya tombol Back (sudah ditangani di atas)
    }
}

// BUG FIX (Presentation Sprint): dunia logika digambar selalu dalam ruang
// tetap WIN_W x WIN_H (900x600), tapi glutMouseFunc/glutMotionFunc memberi
// koordinat dalam PIKSEL JENDELA SEBENARNYA. Selama jendela berukuran persis
// 900x600 ini kebetulan sama, tapi begitu Fullscreen diaktifkan (resolusi
// layar != 900x600), semua klik/hover jadi meleset total karena belum
// diskalakan. Fungsi ini menyamakan koordinat mouse ke ruang logika kita.
void updateMouseWorldCoords(int x, int y) {
    int winH = glutGet(GLUT_WINDOW_HEIGHT);
    if (winH <= 0) winH = WIN_H;
    int vw = (viewportW > 0) ? viewportW : WIN_W;
    int vh = (viewportH > 0) ? viewportH : WIN_H;
    float relX = static_cast<float>(x - viewportX);
    float relY = static_cast<float>((winH - y) - viewportY);
    mouseX = relX * (static_cast<float>(WIN_W) / static_cast<float>(vw));
    mouseY = relY * (static_cast<float>(WIN_H) / static_cast<float>(vh));
}

void mouseButtonFunc(int button, int state, int x, int y) {
    if (button != GLUT_LEFT_BUTTON) return;
    updateMouseWorldCoords(x, y);
    if (state == GLUT_DOWN) {
        mouseIsDown = true;
        handleMouseClick();
    } else {
        mouseIsDown = false;
    }
    glutPostRedisplay();
}

void mouseMotionFunc(int x, int y) {
    updateMouseWorldCoords(x, y);
    glutPostRedisplay();
}

void reshape(int w, int h) {
    if (w <= 0) w = 1;
    if (h <= 0) h = 1;
    // Pertahankan rasio aspek 900:600 dengan letterbox (bar hitam) alih-alih
    // meregangkan gambar - penting untuk presentasi saat Fullscreen aktif.
    float targetAspect = static_cast<float>(WIN_W) / static_cast<float>(WIN_H);
    float windowAspect = static_cast<float>(w) / static_cast<float>(h);
    if (windowAspect > targetAspect) {
        viewportH = h;
        viewportW = static_cast<int>(h * targetAspect);
        viewportX = (w - viewportW) / 2;
        viewportY = 0;
    } else {
        viewportW = w;
        viewportH = static_cast<int>(w / targetAspect);
        viewportX = 0;
        viewportY = (h - viewportH) / 2;
    }
    glViewport(viewportX, viewportY, viewportW, viewportH);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, WIN_W, 0, WIN_H);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

void initGL() {
    glClearColor(0.5f, 0.8f, 0.95f, 1.0f);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, WIN_W, 0, WIN_H);
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glLineWidth(1.5f);
}

// =========================================================================
// SIMPAN / MUAT DATA PEMAIN (file teks lokal "flappy_save.txt")
// =========================================================================

const std::string SAVE_FILE_NAME = "flappy_save.txt";

void addLeaderboardScore(const LeaderboardEntry &entry) {
    leaderboardEntries.push_back(entry);
    std::sort(leaderboardEntries.begin(), leaderboardEntries.end(),
              [](const LeaderboardEntry &a, const LeaderboardEntry &b) { return a.score > b.score; });
    if (leaderboardEntries.size() > 5) leaderboardEntries.resize(5);
}

void saveGameData() {
    std::ofstream out(SAVE_FILE_NAME);
    if (!out.is_open()) return; // gagal menulis (mis. tidak ada izin folder) -> lewati diam-diam
    out << "highScore " << highScore << "\n";
    out << "walletCoins " << walletCoins << "\n";
    out << "itemExtraLife " << (itemExtraLife ? 1 : 0) << "\n";
    out << "itemHeadStartShield " << (itemHeadStartShield ? 1 : 0) << "\n";
    out << "itemCoinBooster " << (itemCoinBooster ? 1 : 0) << "\n";
    out << "itemMagnetBoost " << (itemMagnetBoost ? 1 : 0) << "\n";
    out << "difficultyIndex " << difficultyIndex << "\n";
    out << "masterVolume " << masterVolume << "\n";
    out << "musicVolume " << musicVolume << "\n";
    out << "sfxVolume " << sfxVolume << "\n";
    out << "languageIndex " << languageIndex << "\n";
    out << "isFullscreen " << (isFullscreen ? 1 : 0) << "\n";

    out << "charUnlocked";
    for (bool u : charUnlocked) out << " " << (u ? 1 : 0);
    out << "\n";

    out << "charUpgrade";
    for (int lvl : charUpgradeLevel) out << " " << lvl;
    out << "\n";

    out << "leaderboardCount " << leaderboardEntries.size() << "\n";
    for (auto &e : leaderboardEntries) {
        out << "lbEntry " << e.score << " " << e.coins << " " << e.characterName << " "
            << e.timeSurvived << " " << e.highestCombo << " " << e.bossesDefeated << "\n";
    }

    out << "achievements";
    for (auto &a : achievements) out << " " << (a.unlocked ? 1 : 0);
    out << "\n";
}

void loadGameData() {
    std::ifstream in(SAVE_FILE_NAME);
    if (!in.is_open()) return; // belum pernah bermain sebelumnya -> pakai nilai default

    std::string key;
    while (in >> key) {
        if (key == "highScore") { in >> highScore; }
        else if (key == "walletCoins") { in >> walletCoins; }
        else if (key == "itemExtraLife") { int v; in >> v; itemExtraLife = v != 0; }
        else if (key == "itemHeadStartShield") { int v; in >> v; itemHeadStartShield = v != 0; }
        else if (key == "itemCoinBooster") { int v; in >> v; itemCoinBooster = v != 0; }
        else if (key == "itemMagnetBoost") { int v; in >> v; itemMagnetBoost = v != 0; }
        else if (key == "difficultyIndex") { in >> difficultyIndex; difficultyIndex = std::max(0, std::min(2, difficultyIndex)); }
        else if (key == "masterVolume") { in >> masterVolume; }
        else if (key == "musicVolume") { in >> musicVolume; }
        else if (key == "sfxVolume") { in >> sfxVolume; }
        else if (key == "languageIndex") { in >> languageIndex; languageIndex = std::max(0, std::min(1, languageIndex)); }
        else if (key == "isFullscreen") { int v; in >> v; isFullscreen = v != 0; }
        else if (key == "charUnlocked") {
            for (size_t i = 0; i < charUnlocked.size(); ++i) {
                int v; if (!(in >> v)) break;
                charUnlocked[i] = (v != 0);
            }
        } else if (key == "charUpgrade") {
            for (size_t i = 0; i < charUpgradeLevel.size(); ++i) {
                int v; if (!(in >> v)) break;
                charUpgradeLevel[i] = v;
            }
        } else if (key == "leaderboardCount") {
            int n; in >> n;
            leaderboardEntries.clear();
        } else if (key == "lbEntry") {
            LeaderboardEntry e;
            in >> e.score >> e.coins >> e.characterName >> e.timeSurvived >> e.highestCombo >> e.bossesDefeated;
            leaderboardEntries.push_back(e);
        } else if (key == "achievements") {
            for (auto &a : achievements) {
                int v; if (!(in >> v)) break;
                a.unlocked = (v != 0);
            }
        }
    }
}
// =========================================================================
// MAIN
// =========================================================================

int main(int argc, char **argv) {
    srand(static_cast<unsigned int>(time(nullptr)));

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowSize(WIN_W, WIN_H);
    glutCreateWindow("Flappy Arcade Advanced");

    initGL();
    initCharacters();
    initAchievements();
    initBackgroundDecor();

    // Siapkan status unlock/upgrade per karakter (Robin gratis, sisanya terkunci)
    charUnlocked.assign(characters.size(), false);
    charUpgradeLevel.assign(characters.size(), 0);
    for (size_t i = 0; i < characters.size(); ++i) {
        if (characters[i].price <= 0) charUnlocked[i] = true;
    }

    loadGameData(); // muat progres pemain (coin, unlock, upgrade, leaderboard, achievement) jika ada
    if (isFullscreen) glutFullScreenToggle(); // pulihkan mode layar penuh dari sesi sebelumnya

    pickRandomMission();
    resetBird(); // agar radius burung sesuai karakter default saat preview di menu

    lastTimeMs = glutGet(GLUT_ELAPSED_TIME);

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(specialKeys);
    glutMouseFunc(mouseButtonFunc);
    glutMotionFunc(mouseMotionFunc);          // saat tombol mouse ditekan & digeser
    glutPassiveMotionFunc(mouseMotionFunc);   // saat mouse digerakkan tanpa menekan tombol (hover)
    glutTimerFunc(16, timerFunc, 0);

    glutMainLoop();
    return 0;
} 
