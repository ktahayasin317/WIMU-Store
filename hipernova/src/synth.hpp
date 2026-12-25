// Tüm müzik ve efektler burada, çalışma anında üretilir: tek bir ses dosyası yok.
// Müzik katmanları oyunun temposuna göre açılır; orb sesleri çalan akora uyar.
#pragma once
#include <atomic>
#include <cstdint>
#include <vector>

enum class Sfx : uint8_t {
    Orb, Smash, WallSmash, Drone, Near, Hit, Jump, Land, Dash, Hyper, HyperEnd, Boost, Ring, Heart, Tier, Break,
    Launch, Bolt, BossIn, BossHit, BossDie, BossShot, Warn, Beam, Zone, Over, Ui, Ok, Tick, Deny
};

class Synth {
public:
    static constexpr int SR = 44100;
    static constexpr float BPM = 140.0f;

    Synth();
    void render(float* out, int frames);  // ses iş parçacığından çağrılır (stereo)
    void play(Sfx id, float a = 0, float pan = 0, float gain = 1);  // oyun iş parçacığından

    // Oyun -> müzik
    std::atomic<float> intensity{0};  // 0 menü .. 1 tam gaz
    std::atomic<float> hyper{0};
    std::atomic<float> boss{0};
    std::atomic<float> muffle{0};     // 1 = su altı filtresi (ağır çekim, duraklatma, ölüm)
    std::atomic<float> musicVol{0.8f}, sfxVol{0.9f};
    std::atomic<int> zone{0};
    // Müzik -> oyun: vuruş sayacı (ör. 12.25 = 12. vuruşun çeyreği)
    std::atomic<float> beat{0};
    std::atomic<float> peak{0};

private:
    struct Cmd { Sfx id; float a, pan, gain; };
    static constexpr int QN = 256;
    Cmd q_[QN];
    std::atomic<uint32_t> qw_{0}, qr_{0};

    struct Svf {  // durum değişkenli filtre
        float a = 0, b = 0;
        void run(float in, float g, float k, float& lp, float& bp, float& hp) {
            hp = (in - (k + g) * a - b) / (1 + g * (g + k));
            bp = g * hp + a;
            a = g * hp + bp;
            lp = g * bp + b;
            b = g * bp + lp;
        }
    };
    struct Osc {
        float ph = 0;
        float saw(float dt);
        float sq(float dt);
    };
    struct Fx {  // efekt sesi
        int type = 0;
        float t = 0, dur = 0, f0 = 0, f1 = 0, amp = 0, pan = 0, ph = 0, ph2 = 0, mod = 0, delay = 0, rev = 0, q = 1;
        Svf f;
        bool on = false;
    };
    static constexpr int NFX = 72;
    Fx fx_[NFX];
    int fxI_ = 0;
    void fx(int type, float dur, float f0, float f1, float amp, float pan, float rev = 0.2f, float delay = 0, float mod = 0, float q = 1);
    void trigger(const Cmd& c);
    float scaleNote(int idx) const;  // çalan akora uyan nota (Hz)

    void stepMusic();
    static float hz(float midi);
    float noise() { rng_ = rng_ * 1664525u + 1013904223u; return float(int32_t(rng_)) / 2147483648.0f; }
    uint32_t rng_ = 1;

    // sıralayıcı
    double sinceStep_ = 1e9;
    int64_t step_ = -1;
    int chord_[3] = {0, 3, 7};
    int root_ = 45;
    float inten_ = 0, hyp_ = 0, bos_ = 0, muf_ = 0, mvol_ = 0, svol_ = 0;
    int curZone_ = 0;

    // çalgılar
    float kickT_ = 9, kickPh_ = 0, hatT_ = 9, hatD_ = 0.03f, hatA_ = 0, clapT_ = 9, crashT_ = 9, snareT_ = 9;
    Svf hatF_, clapF_, crashF_;
    Osc bassO_[2]; Svf bassF_; float bassT_ = 9, bassHz_ = 55, bassA_ = 1;
    struct Arp { Osc a, b; Svf f; float t = 9, hz = 440, pan = 0, amp = 0; } arp_[4];
    int arpI_ = 0;
    struct Pad { Osc o[3]; float hz = 220, cur = 220; } pad_[4];
    Svf padL_, padR_;
    Osc lead_[5]; Svf leadF_; float leadHz_ = 440, leadCur_ = 440, leadT_ = 9, leadG_ = 0;
    float sc_ = 1;

    // mekân
    std::vector<float> dL_, dR_;
    int dI_ = 0;
    struct Comb { std::vector<float> b; int i = 0; float lp = 0; };
    struct Allp { std::vector<float> b; int i = 0; };
    Comb comb_[2][6];
    Allp allp_[2][3];
    float reverb(int ch, float in);
    Svf mufL_, mufR_;
    float limiter_ = 1, dcL_ = 0, dcR_ = 0;
};
