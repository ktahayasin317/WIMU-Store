#include "synth.hpp"
#include <algorithm>
#include <cmath>

static constexpr float TAUf = 6.28318530718f;
static constexpr float ISR = 1.0f / Synth::SR;

float Synth::hz(float m) { return 440.0f * std::pow(2.0f, (m - 69.0f) / 12.0f); }

// PolyBLEP: testere/kare dalgada örtüşme cızırtısını giderir.
static inline float blep(float t, float dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1; }
    if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
    return 0;
}
float Synth::Osc::saw(float dt) {
    ph += dt;
    if (ph >= 1) ph -= 1;
    return 2 * ph - 1 - blep(ph, dt);
}
float Synth::Osc::sq(float dt) {
    ph += dt;
    if (ph >= 1) ph -= 1;
    float q = ph + 0.5f;
    if (q >= 1) q -= 1;
    return (ph < 0.5f ? 1.0f : -1.0f) + blep(ph, dt) - blep(q, dt);
}
static inline float cut(float f) { return std::tan(3.14159265f * std::min(f, 18000.0f) * ISR); }

// Her bölge için kök nota ve 4 akorluk döngü: {kök farkı, üçlü, beşli}
struct Prog { int root; int ch[4][3]; };
static const Prog kProg[5] = {
    {45, {{0, 3, 7}, {-4, 0, 3}, {3, 7, 10}, {-2, 2, 5}}},    // Am F C G
    {38, {{0, 3, 7}, {3, 7, 10}, {-2, 2, 5}, {5, 9, 12}}},    // Dm F C G
    {40, {{0, 3, 7}, {-4, 0, 3}, {-2, 2, 5}, {-5, -2, 2}}},   // Em C D Bm
    {42, {{-4, 0, 3}, {-2, 2, 5}, {0, 3, 7}, {3, 7, 10}}},    // D E F#m A
    {36, {{0, 3, 7}, {0, 3, 7}, {-4, 0, 3}, {-2, 2, 5}}},     // Cm Cm Ab Bb
};
static const int kBossCh[4][3] = {{0, 3, 7}, {1, 5, 8}, {0, 3, 7}, {-2, 1, 5}};

static const int kArp[4][16] = {
    {0, 2, 3, 5, 4, 3, 2, 3, 0, 2, 3, 5, 6, 5, 3, 2},
    {0, 3, 1, 4, 2, 5, 3, 4, 0, 3, 1, 4, 5, 4, 3, 1},
    {6, 5, 3, 5, 4, 3, 2, 3, 6, 5, 3, 5, 4, 2, 1, 2},
    {0, 0, 3, 0, 4, 0, 5, 3, 0, 0, 3, 0, 6, 5, 4, 3},
};
// Hiper mod ezgisi: akor sesi numarası (-1 = uzat, -2 = sus)
static const int kLead[64] = {
    5, -1, -1, 5, -1, -1, 4, -1, 5, -1, -1, -1, 7, -1, 6, -1,
    5, -1, -1, 4, -1, -1, 3, -1, 4, -1, -1, -1, 5, -1, -1, -2,
    4, -1, -1, 5, -1, -1, 7, -1, 6, -1, -1, -1, 5, -1, 4, -1,
    6, -1, -1, 6, -1, -1, 7, -1, 8, -1, -1, -1, 7, -1, 6, 5,
};

Synth::Synth() {
    dL_.assign(SR, 0);
    dR_.assign(SR, 0);
    static const int cs[6] = {1557, 1617, 1491, 1422, 1277, 1356};
    static const int as[3] = {556, 441, 341};
    for (int c = 0; c < 2; c++) {
        for (int i = 0; i < 6; i++) comb_[c][i].b.assign(cs[i] + c * 23, 0);
        for (int i = 0; i < 3; i++) allp_[c][i].b.assign(as[i] + c * 23, 0);
    }
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 3; j++) pad_[i].o[j].ph = float((i * 7 + j * 3) % 10) * 0.1f;
    for (int i = 0; i < 5; i++) lead_[i].ph = i * 0.19f;
}

float Synth::reverb(int c, float in) {
    float o = 0;
    for (auto& k : comb_[c]) {
        float y = k.b[k.i];
        k.lp = y * 0.72f + k.lp * 0.28f;
        k.b[k.i] = in + k.lp * 0.86f;
        if (++k.i >= int(k.b.size())) k.i = 0;
        o += y;
    }
    for (auto& a : allp_[c]) {
        float b = a.b[a.i], y = b - o;
        a.b[a.i] = o + b * 0.5f;
        if (++a.i >= int(a.b.size())) a.i = 0;
        o = y;
    }
    return o * 0.16f;
}

void Synth::play(Sfx id, float a, float pan, float gain) {
    uint32_t w = qw_.load(std::memory_order_relaxed);
    if (w - qr_.load(std::memory_order_acquire) >= QN) return;
    q_[w % QN] = {id, a, pan, gain};
    qw_.store(w + 1, std::memory_order_release);
}

float Synth::scaleNote(int idx) const {
    // Akor sesleri + 9'lu ile dizilen, her zaman uyumlu merdiven.
    int n[4] = {chord_[0], chord_[0] + 2, chord_[1], chord_[2]};
    // 2'li, akor minör/majör fark etmeden hoş bir geçiş sesi verir.
    int oct = idx / 4;
    return hz(float(root_ + 24 + n[idx % 4] + 12 * oct));
}

// type: 0 FM çan, 1 sinüs süpürme (davul/patlama), 2 bant gürültü, 3 alçak gürültü, 4 testere süpürme,
//       5 yüksek gürültü, 6 kare vızıltı
void Synth::fx(int type, float dur, float f0, float f1, float amp, float pan, float rev, float delay, float mod, float q) {
    Fx* v = nullptr;
    for (int i = 0; i < NFX && !v; i++) {
        Fx& c = fx_[(fxI_ + i) % NFX];
        if (!c.on) v = &c;
    }
    if (!v) v = &fx_[fxI_ % NFX];
    fxI_++;
    *v = Fx{};
    v->type = type; v->dur = dur; v->f0 = f0; v->f1 = f1; v->amp = amp;
    v->pan = std::max(-1.0f, std::min(1.0f, pan));
    v->rev = rev; v->delay = delay; v->mod = mod; v->q = q; v->on = true;
}

void Synth::trigger(const Cmd& c) {
    float g = c.gain, p = c.pan;
    switch (c.id) {
        case Sfx::Orb: {
            int n = std::min(int(c.a), 19);
            float f = scaleNote(n % 20 < 12 ? n % 12 : 12 + (n - 12) % 4);
            fx(0, 0.34f, f, f, 0.17f * g, p, 0.35f, 0, 2.0f);
            fx(0, 0.16f, f * 2, f * 2, 0.06f * g, p, 0.3f, 0.03f, 3.0f);
            break;
        }
        case Sfx::Ring: {
            float f = scaleNote(4 + int(c.a) * 2 % 12);
            for (int i = 0; i < 3; i++) fx(0, 0.55f, f * (1 + i * 0.5f), f * (1 + i * 0.5f), 0.11f * g, (i - 1) * 0.5f, 0.5f, i * 0.03f, 1.0f);
            break;
        }
        case Sfx::Smash:
            fx(5, 0.32f, 5200, 9000, 0.34f * g, p, 0.35f);
            fx(1, 0.16f, 190, 60, 0.5f * g, p, 0.05f);
            for (int i = 0; i < 6; i++) {
                float f = scaleNote(12 + (rng_ >> (i * 3)) % 8) * (1 + noise() * 0.01f);
                fx(0, 0.22f + 0.3f * std::fabs(noise()), f, f, 0.065f * g, p + noise() * 0.6f, 0.5f, i * 0.018f, 3.5f);
            }
            break;
        case Sfx::WallSmash:
            fx(3, 0.4f, 1800, 200, 0.6f * g, p, 0.3f);
            fx(1, 0.3f, 150, 38, 0.75f * g, p, 0.1f);
            fx(5, 0.2f, 3500, 6000, 0.2f * g, p, 0.3f);
            break;
        case Sfx::Drone:
            fx(1, 0.35f, 220, 36, 0.7f * g, p, 0.15f);
            fx(3, 0.5f, 3000, 160, 0.55f * g, p, 0.35f);
            fx(4, 0.25f, 1400, 120, 0.16f * g, p, 0.3f);
            break;
        case Sfx::Near:
            fx(2, 0.3f, 700, 3800, 0.6f * g, p, 0.25f, 0, 0, 2.5f);
            fx(0, 0.3f, scaleNote(11), scaleNote(11), 0.09f * g, p, 0.5f, 0.05f, 1.5f);
            fx(0, 0.35f, scaleNote(15), scaleNote(15), 0.09f * g, p, 0.5f, 0.1f, 1.5f);
            break;
        case Sfx::Hit:
            fx(1, 0.5f, 170, 28, 1.0f * g, 0, 0.2f);
            fx(3, 0.55f, 2600, 90, 0.8f * g, 0, 0.35f);
            fx(6, 0.35f, 320, 50, 0.24f * g, 0, 0.2f);
            break;
        case Sfx::Jump: fx(4, 0.2f, 180, 620, 0.14f * g, p, 0.2f); fx(2, 0.22f, 500, 2400, 0.28f * g, p, 0.15f, 0, 0, 1.5f); break;
        case Sfx::Land: fx(1, 0.2f, 120, 42, (0.35f + 0.4f * c.a) * g, p, 0.1f); fx(3, 0.18f, 900, 200, 0.3f * g, p, 0.1f); break;
        case Sfx::Dash:
            fx(2, 0.42f, 400, 5200, 0.75f * g, p, 0.25f, 0, 0, 1.6f);
            fx(1, 0.22f, 260, 55, 0.45f * g, p, 0.05f);
            fx(4, 0.3f, 90, 420, 0.13f * g, p, 0.2f);
            break;
        case Sfx::Hyper:
            for (int i = 0; i < 6; i++) fx(4, 1.5f, scaleNote(i * 2), scaleNote(i * 2) * 1.005f, 0.085f * g, (i % 2 ? 0.6f : -0.6f), 0.6f, i * 0.02f);
            fx(1, 0.9f, 110, 30, 0.9f * g, 0, 0.2f);
            fx(5, 1.4f, 4000, 9000, 0.28f * g, 0, 0.6f);
            break;
        case Sfx::HyperEnd: fx(4, 0.9f, 900, 70, 0.17f * g, 0, 0.4f); fx(3, 0.8f, 3000, 100, 0.4f * g, 0, 0.4f); break;
        case Sfx::Boost: fx(4, 0.45f, 160, 1100, 0.15f * g, p, 0.3f); fx(2, 0.5f, 600, 4200, 0.45f * g, p, 0.25f, 0, 0, 1.4f); break;
        case Sfx::Heart: for (int i = 0; i < 4; i++) fx(0, 0.5f, scaleNote(4 + i * 3), scaleNote(4 + i * 3), 0.13f * g, 0, 0.5f, i * 0.06f, 1.0f); break;
        case Sfx::Tier:
            for (int i = 0; i < 5; i++) fx(4, 0.5f, scaleNote(4 + i * 2 + int(c.a)), scaleNote(4 + i * 2 + int(c.a)), 0.06f * g, (i - 2) * 0.3f, 0.5f, i * 0.045f);
            fx(5, 0.5f, 6000, 10000, 0.13f * g, 0, 0.5f);
            break;
        case Sfx::Break: fx(4, 0.5f, 420, 90, 0.13f * g, 0, 0.3f); break;
        case Sfx::Launch: fx(2, 1.0f, 300, 5000, 0.7f * g, 0, 0.35f, 0, 0, 1.3f); fx(4, 0.8f, 110, 880, 0.14f * g, 0, 0.4f); fx(1, 0.35f, 160, 40, 0.6f * g, 0, 0.1f); break;
        case Sfx::Bolt: fx(4, 0.13f, 1900, 500, 0.06f * g, p, 0.2f); break;
        case Sfx::BossIn:
            for (int i = 0; i < 3; i++) fx(6, 1.6f, 55.0f * (1 + i * 0.06f), 41, 0.24f * g, (i - 1) * 0.6f, 0.5f, i * 0.42f);
            fx(1, 1.4f, 80, 26, 0.8f * g, 0, 0.3f);
            break;
        case Sfx::BossHit: fx(1, 0.09f, 420, 130, 0.22f * g, p, 0.05f); fx(5, 0.07f, 5000, 5000, 0.13f * g, p, 0.1f); break;
        case Sfx::BossDie:
            for (int i = 0; i < 6; i++) {
                fx(3, 0.9f, 2600.0f - i * 200, 70, 0.55f * g, noise() * 0.7f, 0.5f, i * 0.13f);
                fx(1, 0.6f, 150, 28, 0.6f * g, noise() * 0.4f, 0.2f, i * 0.13f);
            }
            for (int i = 0; i < 6; i++) fx(0, 2.0f, scaleNote(4 + i * 2), scaleNote(4 + i * 2), 0.09f * g, (i - 2.5f) * 0.3f, 0.7f, 0.8f + i * 0.05f, 1.0f);
            break;
        case Sfx::BossShot: fx(4, 0.4f, 900, 90, 0.16f * g, p, 0.3f); fx(1, 0.25f, 200, 50, 0.4f * g, p, 0.1f); break;
        case Sfx::Warn: for (int i = 0; i < 3; i++) fx(6, 0.1f, 880, 880, 0.085f * g, 0, 0.2f, i * 0.2f); break;
        case Sfx::Beam: fx(6, 0.7f, 110, 82, 0.24f * g, p, 0.3f); fx(2, 0.7f, 3000, 1200, 0.4f * g, p, 0.3f, 0, 0, 1.2f); break;
        case Sfx::Zone:
            for (int i = 0; i < 8; i++) fx(4, 1.8f, scaleNote(i * 2) * 0.5f, scaleNote(i * 2) * 0.5f, 0.055f * g, (i % 2 ? 0.7f : -0.7f), 0.7f, i * 0.03f);
            fx(2, 1.6f, 200, 7000, 0.6f * g, 0, 0.5f, 0, 0, 1.0f);
            fx(1, 1.0f, 100, 28, 0.8f * g, 0, 0.2f);
            break;
        case Sfx::Over: fx(4, 1.8f, 520, 34, 0.22f * g, 0, 0.6f); fx(3, 1.8f, 2500, 60, 0.8f * g, 0, 0.6f); fx(1, 1.3f, 120, 22, 0.9f * g, 0, 0.3f); break;
        case Sfx::Ui: fx(0, 0.07f, 1300, 1300, 0.08f * g, 0, 0.1f, 0, 1.0f); break;
        case Sfx::Ok: fx(0, 0.25f, scaleNote(8), scaleNote(8), 0.13f * g, 0, 0.3f, 0, 1.0f); fx(0, 0.4f, scaleNote(12), scaleNote(12), 0.13f * g, 0, 0.4f, 0.07f, 1.0f); break;
        case Sfx::Tick: fx(0, 0.045f, 1500 + c.a * 1300, 1500 + c.a * 1300, 0.06f * g, 0, 0.05f, 0, 1.0f); break;
        case Sfx::Deny: fx(6, 0.13f, 150, 110, 0.11f * g, 0, 0.1f); break;
    }
}

void Synth::stepMusic() {
    step_++;
    int s16 = int(step_ % 16), bar = int(step_ / 16);
    if (s16 == 0) curZone_ = zone.load() % 5;
    const Prog& pr = kProg[curZone_];
    root_ = pr.root;
    bool bossOn = bos_ > 0.5f;
    const int* ch = bossOn ? kBossCh[bar % 4] : pr.ch[bar % 4];
    for (int i = 0; i < 3; i++) chord_[i] = ch[i];
    auto tone = [&](int i) { return root_ + ch[i % 3] + 12 * (i / 3); };

    bool running = inten_ > 0.12f;
    // davul
    if (running && s16 % 4 == 0) { kickT_ = 0; kickPh_ = 0; }
    if (bossOn && (s16 == 14 || s16 == 7)) { kickT_ = 0; kickPh_ = 0; }
    if (running && (inten_ > 0.3f) && (s16 == 4 || s16 == 12)) clapT_ = 0;
    if (inten_ > 0.2f && s16 % 4 == 2) { hatT_ = 0; hatD_ = 0.09f; hatA_ = 0.2f; }
    else if (inten_ > 0.45f) { hatT_ = 0; hatD_ = 0.022f; hatA_ = s16 % 2 ? 0.07f : 0.11f; }
    if (hyp_ > 0.5f && s16 == 0 && bar % 2 == 0) crashT_ = 0;
    if (running && bar % 8 == 7 && s16 >= 8) snareT_ = 0;  // geçiş rulosu

    // bas: kick'in arasını dolduran 16'lıklar
    if (running) {
        static const int kOct[16] = {0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 12, 0, 12};
        if (s16 % 4 != 0 || bossOn) {
            bassT_ = 0;
            bassHz_ = hz(float(root_ - 12 + ch[0] + (inten_ > 0.4f ? kOct[s16] : 0)));
            bassA_ = s16 % 4 == 2 ? 1.0f : 0.8f;
        }
    }
    // arpej
    bool arpOn = inten_ > 0.25f || s16 % 2 == 0;
    if (arpOn) {
        Arp& a = arp_[arpI_++ % 4];
        a.t = 0;
        a.hz = hz(float(tone(kArp[(curZone_ + bar / 8) % 4][s16]) + 24));
        a.pan = (s16 % 2 ? 0.45f : -0.45f);
        a.amp = s16 % 4 == 0 ? 1.0f : 0.75f;
    }
    // dolgu akoru
    if (s16 == 0) {
        for (int i = 0; i < 3; i++) pad_[i].hz = hz(float(tone(i) + 12));
        pad_[3].hz = hz(float(tone(0)));
    }
    // ezgi
    int l = kLead[step_ % 64];
    if (l >= 0) { leadHz_ = hz(float(tone(l) + 24)); leadT_ = 0; }
    else if (l == -2) leadT_ = 9;
}

void Synth::render(float* out, int frames) {
    const double stepLen = SR * 60.0 / BPM / 4.0;
    uint32_t r = qr_.load(std::memory_order_relaxed), w = qw_.load(std::memory_order_acquire);
    while (r != w) trigger(q_[r++ % QN]);
    qr_.store(r, std::memory_order_release);

    const float tI = intensity.load(), tH = hyper.load(), tB = boss.load(), tM = muffle.load(), tMv = musicVol.load(), tSv = sfxVol.load();
    const int dly = int(stepLen * 3);
    float pk = 0;

    // Blok başına bir kez hesaplanan filtre katsayıları.
    const float padG = cut(500 + 2600 * inten_ + 2500 * hyp_);
    const float mufG = cut(20.0f * std::pow(1000.0f, 1 - 0.62f * muf_));
    const float hatG = cut(8500), clapG = cut(1700), crashG = cut(6000), leadG = cut(3200 + 4500 * hyp_);
    float fxG[NFX];
    for (int i = 0; i < NFX; i++) {
        const Fx& v = fx_[i];
        fxG[i] = v.on ? cut(v.f0 * std::pow(v.f1 / v.f0, std::min(1.0f, v.t / v.dur))) : 0;
    }

    for (int n = 0; n < frames; n++) {
        const float k = 0.0006f;
        inten_ += (tI - inten_) * k; hyp_ += (tH - hyp_) * k * 2; bos_ += (tB - bos_) * k;
        muf_ += (tM - muf_) * k * 1.5f; mvol_ += (tMv - mvol_) * k; svol_ += (tSv - svol_) * k;

        sinceStep_ += 1;
        if (sinceStep_ >= stepLen) {
            sinceStep_ = sinceStep_ > 1e8 ? 0 : sinceStep_ - stepLen;
            stepMusic();
        }

        float mL = 0, mR = 0, send = 0, rev = 0, lp, bp, hp;

        // kick
        kickT_ += ISR;
        float kick = 0;
        if (kickT_ < 0.4f) {
            float f = 46 + 170 * std::exp(-kickT_ * 34);
            kickPh_ += f * ISR;
            kick = std::sin(TAUf * kickPh_) * std::exp(-kickT_ * 9) + noise() * 0.25f * std::exp(-kickT_ * 400);
            kick = std::tanh(kick * 1.7f) * 0.62f;
        }
        sc_ = 1 - 0.78f * std::exp(-kickT_ * 11);

        // bas
        bassT_ += ISR;
        float bass = 0;
        if (bassT_ < 0.35f) {
            float raw = bassO_[0].saw(bassHz_ * ISR) * 0.6f + bassO_[1].sq(bassHz_ * 0.5f * ISR) * 0.5f;
            float c = 150 + (500 + 1700 * inten_ + 1400 * bos_) * std::exp(-bassT_ * 22);
            bassF_.run(raw, c * 3.14159f * ISR, 0.55f, lp, bp, hp);
            bass = std::tanh(lp * 1.5f) * bassA_ * 0.4f * std::exp(-bassT_ * 5) * std::min(1.0f, bassT_ * 700) * sc_;
        }

        // arpej
        float arpV = 0.15f * (0.55f + 0.5f * inten_) * (0.4f + 0.6f * sc_);
        for (Arp& a : arp_) {
            a.t += ISR;
            if (a.t > 0.4f) continue;
            float raw = a.a.saw(a.hz * ISR) + a.b.saw(a.hz * 1.006f * ISR);
            float c = 350 + (1200 + 6000 * inten_ + 3000 * hyp_) * std::exp(-a.t * 16);
            a.f.run(raw * 0.5f, std::min(c * 3.14159f * ISR, 0.9f), 0.4f, lp, bp, hp);
            float v = lp * a.amp * std::exp(-a.t * 11) * std::min(1.0f, a.t * 900) * arpV;
            mL += v * (1 - a.pan);
            mR += v * (1 + a.pan);
            send += v * 0.55f;
            rev += v * 0.35f;
        }

        // dolgu
        float pl = 0, prr = 0;
        for (Pad& p : pad_) {
            p.cur += (p.hz - p.cur) * 0.002f;
            pl += p.o[0].saw(p.cur * 0.996f * ISR) + p.o[1].saw(p.cur * ISR) * 0.6f;
            prr += p.o[2].saw(p.cur * 1.004f * ISR) + (p.o[1].ph * 2 - 1) * 0.6f;
        }
        float a1, a2, l1, r1;
        padL_.run(pl, padG, 1.2f, l1, a1, a2);
        padR_.run(prr, padG, 1.2f, r1, a1, a2);
        float padV = (0.034f + 0.014f * hyp_) * sc_;
        mL += l1 * padV; mR += r1 * padV;
        rev += (l1 + r1) * padV * 0.35f;

        // ezgi (hiper mod ve boss)
        leadT_ += ISR;
        float lg = std::max(hyp_, bos_ * 0.45f);
        leadG_ += ((leadT_ < 1.0f ? 1.0f : 0.0f) - leadG_) * 0.004f;
        if (lg > 0.01f) {
            leadCur_ += (leadHz_ - leadCur_) * 0.0035f;
            float vib = 1 + 0.004f * std::sin(TAUf * 5.5f * leadT_) * std::min(1.0f, leadT_ * 3);
            float s = 0;
            static const float det[5] = {0.989f, 0.995f, 1.0f, 1.006f, 1.012f};
            for (int i = 0; i < 5; i++) s += lead_[i].saw(leadCur_ * det[i] * vib * ISR);
            leadF_.run(s * 0.25f, leadG, 0.8f, lp, bp, hp);
            float v = lp * leadG_ * lg * (0.55f + 0.45f * std::exp(-leadT_ * 5)) * 0.2f * (0.5f + 0.5f * sc_);
            mL += v; mR += v;
            send += v * 0.6f; rev += v * 0.45f;
        }

        // ziller
        hatT_ += ISR; clapT_ += ISR; crashT_ += ISR; snareT_ += ISR;
        float nz = noise();
        if (hatT_ < 0.3f) { hatF_.run(nz, hatG, 1, lp, bp, hp); float v = hp * hatA_ * std::exp(-hatT_ / hatD_); mL += v * 0.8f; mR += v; }
        if (clapT_ < 0.35f || snareT_ < 0.12f) {
            clapF_.run(nz, clapG, 0.9f, lp, bp, hp);
            float e = std::exp(-clapT_ * 17) * (clapT_ < 0.03f ? 0.6f + 0.4f * std::sin(clapT_ * 900) : 1.0f);
            float v = bp * (e * 0.42f + 0.22f * std::exp(-snareT_ * 40));
            mL += v; mR += v * 0.9f; rev += v * 0.4f;
        }
        if (crashT_ < 2.5f) { crashF_.run(nz, crashG, 1, lp, bp, hp); float v = hp * 0.1f * std::exp(-crashT_ * 2.2f); mL += v; mR += v * 0.85f; rev += v * 0.3f; }

        // ping-pong yankı (noktalı sekizlik)
        int di = (dI_ - dly + SR) % SR;
        float dl = dL_[di], dr = dR_[di];
        dL_[dI_] = send + dr * 0.42f;
        dR_[dI_] = dl * 0.75f;
        dI_ = (dI_ + 1) % SR;
        mL += dl * 0.6f; mR += dr * 0.75f;

        mL = (mL + kick + bass) * mvol_;
        mR = (mR + kick + bass) * mvol_;
        rev *= mvol_;

        // müziği boğan filtre
        float ol, orr, t1, t2;
        mufL_.run(mL, mufG, 1.1f, ol, t1, t2);
        mufR_.run(mR, mufG, 1.1f, orr, t1, t2);
        float mw = std::min(1.0f, muf_ * 6);
        mL += (ol - mL) * mw; mR += (orr - mR) * mw;

        // efektler
        float sL = 0, sR = 0;
        for (int i = 0; i < NFX; i++) {
            Fx& v = fx_[i];
            if (!v.on) continue;
            if (v.delay > 0) { v.delay -= ISR; continue; }
            float u = v.t / v.dur;
            if (u >= 1) { v.on = false; continue; }
            float env = (1 - u) * (1 - u) * std::min(1.0f, v.t * 600), s = 0;
            switch (v.type) {
                case 0: {
                    v.ph += v.f0 * ISR; v.ph -= int(v.ph);
                    v.ph2 += v.f0 * v.mod * ISR; v.ph2 -= int(v.ph2);
                    s = std::sin(TAUf * v.ph + 1.9f * env * std::sin(TAUf * v.ph2));
                    env *= 1 - u;
                    break;
                }
                case 1: {
                    float f = v.f1 + (v.f0 - v.f1) * std::exp(-u * 6);
                    v.ph += f * ISR; v.ph -= int(v.ph);
                    s = std::tanh(1.6f * std::sin(TAUf * v.ph));
                    break;
                }
                case 2: v.f.run(noise(), fxG[i], 1 / v.q, lp, bp, hp); s = bp; env = std::sin(3.14159f * std::pow(u, 0.6f)); break;
                case 3: v.f.run(noise(), fxG[i], 1.0f, lp, bp, hp); s = lp * 1.4f; break;
                case 5: v.f.run(noise(), fxG[i], 1.0f, lp, bp, hp); s = hp; env *= 1 - u; break;
                default: {
                    float f = v.f0 * (1 + (v.f1 / v.f0 - 1) * u);
                    float dt = f * ISR;
                    v.ph += dt; if (v.ph >= 1) v.ph -= 1;
                    if (v.type == 4) {
                        v.ph2 += dt * 1.007f; if (v.ph2 >= 1) v.ph2 -= 1;
                        s = (2 * v.ph - 1 - blep(v.ph, dt)) * 0.6f + (2 * v.ph2 - 1 - blep(v.ph2, dt * 1.007f)) * 0.6f;
                    } else {
                        s = std::tanh(3 * std::sin(TAUf * v.ph));
                    }
                }
            }
            s *= env * v.amp;
            v.t += ISR;
            sL += s * (1 - 0.7f * std::max(0.0f, v.pan));
            sR += s * (1 + 0.7f * std::min(0.0f, v.pan));
            rev += s * v.rev * 0.5f * svol_;
        }
        sL *= svol_; sR *= svol_;

        float L = mL + sL + reverb(0, rev), R = mR + sR + reverb(1, rev);
        // DC süzgeci + yumuşak sınırlayıcı
        dcL_ += (L - dcL_) * 0.0008f; dcR_ += (R - dcR_) * 0.0008f;
        L -= dcL_; R -= dcR_;
        float m = std::max(std::fabs(L), std::fabs(R)) * 0.95f;
        float want = m > 0.9f ? 0.9f / m : 1.0f;
        limiter_ += (want - limiter_) * (want < limiter_ ? 0.02f : 0.00008f);
        L = std::tanh(L * limiter_ * 1.05f);
        R = std::tanh(R * limiter_ * 1.05f);
        pk = std::max(pk, std::fabs(L));
        out[n * 2] = L;
        out[n * 2 + 1] = R;
    }
    beat.store(float((double(step_) + sinceStep_ / stepLen) / 4.0));
    peak.store(pk);
}
