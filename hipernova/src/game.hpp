// Oyun simülasyonu: çizim ve sesten tamamen bağımsızdır, bu yüzden
// tests/sim_tests.cpp içinde ekransız olarak binlerce kez oynatılabilir.
#pragma once
#include <vector>
#include "mathx.hpp"
#include "track.hpp"

struct Input {
    float steer = 0;    // -1 sol, +1 sağ
    bool jump = false;  // bu karede basıldı
    bool jumpHeld = false;
    bool dash = false;  // bu karede basıldı
};

enum class Ent : uint8_t { Wall, Mover, Crystal, LowBar, Orb, Ring, Boost, JumpPad, Drone, Heart, Plasma, Beam, Portal };

struct Entity {
    Ent type = Ent::Orb;
    double s = 0;
    float x = 0, h = 0;              // merkez
    float hw = 0.5f, hh = 0.5f, hl = 0.5f;  // yarı boyutlar
    float x0 = 0, amp = 0, freq = 0, phase = 0;
    float sv = 0;                    // yol boyunca kendi hızı
    float t = 0;                     // yaş
    float pull = 0;                  // mıknatıs etkisi
    int kind = 0;
    uint32_t id = 0;
    bool dead = false, passed = false;
};

enum class Ev : uint8_t {
    Orb, Smash, WallSmash, DroneKill, NearMiss, Hit, Fall, Jump, Land, Dash, HyperStart, HyperEnd, Boost, Ring,
    Heart, Tier, ComboBreak, Launch, BossIn, BossShot, BeamWarn, BeamFire, BossHit, BossDie, Bolt, Zone, GameOver, NoEnergy
};

struct GEvent {
    Ev type;
    double s;
    float x, h, v;
    int i;
};

enum Upgrade { UP_MAGNET, UP_JUMP, UP_SHIELD, UP_CHAIN, UP_HYPER, UP_GOLD, UP_DASH, UP_WING, UP_COUNT };

struct Player {
    double s = 0;
    float x = 0, h = 0, vx = 0, vh = 0, speed = 0;
    bool grounded = true, launched = false, grinding = false;
    int jumps = 0;
    float dashT = 0, energy = 60, hyper = 0, hyperT = 0, boostT = 0, invuln = 0;
    int shields = 3, maxShields = 3;
    float spin = 0, spinV = 0, flip = 0, flipV = 0;  // havadaki gösteri dönüşleri
};

struct Bolt {
    double s;
    float x, h, vx, vh, t;
    uint32_t target;  // 0 = boss
    float dmg;
};

struct Boss {
    bool active = false, dying = false;
    float hp = 0, maxHp = 1, x = 0, h = 7, t = 0, dist = 300, attackT = 0, flash = 0, dieT = 0;
    double s = 0;
    int kind = 0, attackN = 0;
};

class Game {
public:
    static constexpr double VIEW = 540;     // çizilen yol uzunluğu
    static constexpr float DASH_TIME = 0.42f;
    static constexpr float COMBO_TIME = 3.2f;
    static constexpr float CLEAR = 2.3f;    // güvenli koridorun yarı genişliği

    void reset(uint64_t seed);
    void step(const Input& in, float realDt);
    Input bot(bool greedy = true) const;

    float safeX(double s) const;
    int zoneAt(double s) const;
    int mult() const { return 1 + std::min(combo / 8, 19); }
    bool hyper() const { return p.hyperT > 0; }
    bool dashing() const { return p.dashT > 0; }
    float dashCost() const { return 25.0f * std::pow(0.8f, float(up[UP_DASH])); }
    float zoneProgress() const { return sat(float((p.s - zoneStart) / zoneLen)); }

    Player p;
    Track track;
    std::vector<Entity> ents;
    std::vector<Bolt> bolts;
    std::vector<GEvent> events;  // çizim/ses katmanı her karede okur ve temizler
    Boss boss;

    double score = 0;
    int orbs = 0, combo = 0, bestCombo = 0, smashes = 0, nearMisses = 0, bosses = 0;
    float comboT = 0;
    int orbChain = 0;
    float orbChainT = 0;
    int up[UP_COUNT] = {};
    int zone = 0;
    double zoneStart = 0, zoneLen = 3000;
    float time = 0;       // oyun içi süre
    float timeScale = 1;
    float slowT = 0, slowAmt = 1, stopT = 0;
    bool over = false;
    float overT = 0;
    std::vector<std::pair<double, int>> zones;    // yol konumu -> bölge
    std::vector<std::pair<double, double>> tunnels;

private:
    void sub(float dt, const Input& in, bool jump, bool dash);
    void movePlayer(float dt, const Input& in, bool jump, bool dash);
    void updateEntities(float dt, double prevS);
    void updateBolts(float dt);
    void updateBoss(float dt);
    void spawnAhead();
    void pattern();
    void bossPattern();
    void spawnPortals();
    void hurt(const char* why);
    void smash(Entity& e, bool byDash);
    void addCombo(int n, float x, float h);
    void addScore(double v) { score += v * mult() * (hyper() ? 2 : 1); }
    void addHyper(float v);
    void fireBolts(int n, uint32_t target, float dmg);
    void emit(Ev t, double s, float x, float h, float v = 0, int i = 0) { events.push_back({t, s, x, h, v, i}); }
    void slow(float amt, float dur) { if (dur > slowT || amt < slowAmt) { slowAmt = amt; slowT = dur; } }

    // --- üretici yardımcıları ---
    Entity& add(Ent t, double s, float x, float h, float hw, float hh, float hl);
    float nextSafe(float reach);
    void node(double s, float x) { safe_.push_back({s, x}); }
    void orbLine(double a, double b, float step, float h = 1.1f);
    float rowDist() const;
    float cruise() const;
    float diff() const { return sat(time / 260.0f); }

    std::vector<std::pair<double, float>> safe_;
    std::vector<Entity> pending_;
    double cursor_ = 0;
    float lastSafe_ = 0;
    int lastPat_ = -1, patN_ = 0;
    Rng rng_;
    uint32_t nextId_ = 1;
    float wingT_ = 0;
    bool portalsOut_ = false;
    float grindT_ = 0;
};
