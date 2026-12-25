#include "hud.hpp"
#include <cstdio>

static const char* const kZone[5] = {"NEON ŞEHİR", "KRİSTAL MAĞARA", "GÜNEŞ DİŞLİLERİ", "BUZ UÇURUMU", "KARA DELİK"};
static const char* const kBoss[5] = {"MUHAFIZ", "DOKUMACI", "GÜNEŞ YUTAN", "KIŞ GÖZÜ", "HİÇLİK"};
static const char* const kTier[7] = {"GÜZEL!", "HARİKA!", "MUHTEŞEM!", "ÇILDIRDIN!", "DURDURULAMAZ!", "EFSANE!", "İNSAN DEĞİLSİN!"};
const char* const kUpName[UP_COUNT] = {"MIKNATIS", "ÇİFT ZIPLAMA", "KALKAN", "ZİNCİR PATLAMA", "UZUN HİPER", "ALTIN YAĞMUR", "UCUZ ATILMA", "KANAT DRONU"};
const char* const kUpDesc[UP_COUNT] = {"Orblar sana uçar", "Havada bir daha zıpla", "+1 can ve onarım", "Kristaller zincirleme patlar", "Hiper mod +2 saniye", "Orblar daha değerli", "Atılma daha az enerji yer", "Yanında ateş eden dron"};

static V3 hue(float h) {
    h = (h - std::floor(h)) * 6;
    auto c = [&](float k) { return sat(std::fabs(std::fmod(h + k, 6.0f) - 3) - 1); };
    return {c(0), c(4), c(2)};
}
static Color col(V3 c, float a) { return {(unsigned char)(sat(c.x) * 255), (unsigned char)(sat(c.y) * 255), (unsigned char)(sat(c.z) * 255), (unsigned char)(sat(a) * 255)}; }

std::string dots(double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.0f", std::floor(std::max(0.0, v)));
    std::string s = b;
    for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(size_t(i), ".");
    return s;
}

double Profile::need(int l) { return l <= 1 ? 0 : 25000.0 * std::pow(double(l - 1), 1.7); }
int Profile::level() const {
    int l = 1;
    while (l < 99 && xp >= need(l + 1)) l++;
    return l;
}
float Profile::levelProgress() const {
    int l = level();
    return sat(float((xp - need(l)) / (need(l + 1) - need(l))));
}

void Hud::init(const unsigned char* b, int bn, const unsigned char* t, int tn) {
    std::vector<int> cp;
    for (int i = 32; i < 127; i++) cp.push_back(i);
    for (int c : {0xE7, 0x11F, 0x131, 0xF6, 0x15F, 0xFC, 0xC7, 0x11E, 0x130, 0xD6, 0x15E, 0xDC, 0xE2, 0x2022, 0xD7, 0x2013, 0x2014, 0x2026}) cp.push_back(c);
    bold_ = LoadFontFromMemory(".ttf", b, bn, 72, cp.data(), int(cp.size()));
    title_ = LoadFontFromMemory(".ttf", t, tn, 128, cp.data(), int(cp.size()));
    for (Font* f : {&bold_, &title_}) {
        GenTextureMipmaps(&f->texture);
        SetTextureFilter(f->texture, TEXTURE_FILTER_TRILINEAR);
    }
}
void Hud::resize(int w, int h) {
    W_ = float(w);
    H_ = float(h);
    k_ = std::min(H_ / 1080.0f, W_ / 1250.0f);
    if (W_ < H_) k_ = std::min(H_ / 1500.0f, W_ / 780.0f);
}
void Hud::reset() {
    pops_.clear();
    comboBump_ = scoreBump_ = shownScore_ = hitT_ = hyperT_ = denyT_ = 0;
    zoneT_ = bossT_ = 9;
    countT = 0;
}

float Hud::width(const std::string& s, float size, bool title, float sp) { return MeasureTextEx(title ? title_ : bold_, s.c_str(), size * k_, sp * k_).x; }
void Hud::text(const std::string& s, float x, float y, float size, V3 c, float a, float al, bool title, float rot, float sp) {
    const Font& f = title ? title_ : bold_;
    float z = size * k_;
    if (z < 1 || a <= 0.01f) return;
    Vector2 m = MeasureTextEx(f, s.c_str(), z, sp * k_);
    Vector2 o{m.x * al, m.y * 0.5f};
    float d = std::max(1.0f, z * 0.045f);
    DrawTextPro(f, s.c_str(), {x + d, y + d}, o, rot, z, sp * k_, col({0, 0, 0}, a * 0.55f));
    DrawTextPro(f, s.c_str(), {x, y}, o, rot, z, sp * k_, col(c, a));
}
void Hud::slab(float x, float y, float w, float h, float sk, V3 c, float a) {
    if (w < 0.5f) return;
    Vector2 p0{x + sk, y}, p1{x, y + h}, p2{x + w, y + h}, p3{x + w + sk, y};
    DrawTriangle(p0, p1, p2, col(c, a));
    DrawTriangle(p0, p2, p3, col(c, a));
}
void Hud::bar(float x, float y, float w, float h, float v, V3 c, float a) {
    float s = h * 0.5f;
    slab(x, y, w, h, s, {0.02f, 0.02f, 0.05f}, 0.55f * a);
    slab(x, y, w * sat(v), h, s, c, a);
    slab(x, y, w * sat(v), h * 0.35f, s, lerp(c, {1, 1, 1}, 0.5f), a * 0.7f);
}
void Hud::heart(float x, float y, float s, V3 c, float a) {
    Color k = col(c, a);
    float r = s * 0.29f;
    DrawCircleV({x - r * 0.92f, y - r * 0.4f}, r, k);
    DrawCircleV({x + r * 0.92f, y - r * 0.4f}, r, k);
    DrawTriangle({x - r * 1.80f, y + r * 0.02f}, {x, y + s * 0.55f}, {x + r * 1.80f, y + r * 0.02f}, k);
}
void Hud::pop(const std::string& s, float x, float y, float size, V3 c, float life, bool big) {
    if (pops_.size() > 26) pops_.erase(pops_.begin());
    pops_.push_back({s, x, y, 0, big ? -26.0f : -70.0f, 0, life, size, c, big});
}

void Hud::onEvents(const Game& g, const Renderer& r) {
    for (const GEvent& e : g.events) {
        float x = 0.5f, y = 0.5f;
        bool vis = r.project(r.rel(g, e.s, e.x, e.h + 1.2f), x, y);
        x = clampf(x, 0.12f, 0.88f) * W_;
        y = clampf(y, 0.15f, 0.8f) * H_;
        switch (e.type) {
            case Ev::Orb: scoreBump_ = std::max(scoreBump_, 0.25f); comboBump_ = std::max(comboBump_, 0.35f); break;
            case Ev::Smash: if (vis && e.v > 0) pop("+" + dots(120 * e.v * (g.hyper() ? 2 : 1)), x, y, 40, {0.7f, 0.95f, 1}); scoreBump_ = comboBump_ = 1; break;
            case Ev::WallSmash: if (vis) pop("+" + dots(180 * e.v * 2), x, y, 46, {1, 0.6f, 0.3f}); scoreBump_ = comboBump_ = 1; break;
            case Ev::DroneKill: if (vis) pop("+" + dots(250 * e.v * (g.hyper() ? 2 : 1)), x, y, 48, {1, 0.8f, 0.3f}); scoreBump_ = comboBump_ = 1; break;
            case Ev::NearMiss: pop("KIL PAYI!", W_ * 0.5f + e.i * W_ * 0.17f, H_ * 0.56f, 54, {1, 1, 1}, 0.75f); scoreBump_ = comboBump_ = 1; break;
            case Ev::Ring: comboBump_ = 1; if (e.i >= 5) pop("KUSURSUZ!", W_ * 0.5f, H_ * 0.40f, 64, {0.6f, 1, 0.9f}, 0.8f); break;
            case Ev::Heart: pop("KALKAN +1", W_ * 0.5f, H_ * 0.42f, 58, {1, 0.4f, 0.55f}, 1.0f); break;
            case Ev::Hit: hitT_ = 1; break;
            case Ev::Tier: {
                bool busy = false;
                for (const Pop& q : pops_) busy |= q.big && q.life > 2;
                if (busy) break;
                tierHue_ = 0.52f + e.i * 0.13f; pop(kTier[e.i], W_ * 0.5f, H_ * 0.27f, 96 + e.i * 9.0f, lerp(hue(tierHue_), {1, 1, 1}, 0.25f), 1.25f, true); break;
            }
            case Ev::ComboBreak: if (e.i >= 10) pop("KOMBO BİTTİ", W_ * 0.5f, H_ * 0.33f, 46, {0.75f, 0.75f, 0.85f}, 0.9f); break;
            case Ev::HyperStart: hyperT_ = 1.6f; break;
            case Ev::NoEnergy: denyT_ = 0.45f; break;
            case Ev::Boost: pop("TURBO!", W_ * 0.5f, H_ * 0.62f, 50, {1, 0.5f, 0.9f}, 0.6f); break;
            case Ev::BossIn: bossT_ = 0; zoneMsg_ = kBoss[e.i % 5]; break;
            case Ev::BossDie: pop("YOK ETTİN!", W_ * 0.5f, H_ * 0.30f, 130, {1, 0.85f, 0.4f}, 2.2f, true); break;
            case Ev::Zone:
                zoneT_ = 0;
                zoneMsg_ = kZone[g.zone % 5];
                zoneSub_ = std::string(kUpName[e.i]) + " KAZANDIN";
                zoneCol_ = lerp(palette(g.zone).neonA, {1, 1, 1}, 0.25f);
                break;
            default: break;
        }
    }
}

void Hud::update(float dt) {
    t_ += dt;
    comboBump_ = damp(comboBump_, 0, 9, dt);
    scoreBump_ = damp(scoreBump_, 0, 9, dt);
    hitT_ = std::max(0.0f, hitT_ - dt * 1.6f);
    hyperT_ = std::max(0.0f, hyperT_ - dt);
    denyT_ = std::max(0.0f, denyT_ - dt);
    zoneT_ += dt;
    bossT_ += dt;
    for (size_t i = 0; i < pops_.size();) {
        Pop& p = pops_[i];
        p.t += dt;
        p.y += p.vy * k_ * dt;
        if (p.t > p.life) pops_.erase(pops_.begin() + long(i));
        else i++;
    }
}

void Hud::play(const Game& g, const Renderer& r, bool hints, bool touch) {
    const float m = 46 * k_;
    const Palette& pal = palette(g.zone);
    V3 A = lerp(pal.neonA, {1, 1, 1}, 0.15f), B = pal.neonB;
    shownScore_ = std::fabs(g.score - shownScore_) < 3 ? float(g.score) : lerp(shownScore_, float(g.score), 0.22f);
    float show = g.over ? sat(1 - g.overT * 1.5f) : 1;

    // --- skor (sol üst) ---
    text("SKOR", m, m + 6 * k_, 26, {0.7f, 0.75f, 0.9f}, show, 0, false, 0, 3);
    text(dots(shownScore_), m, m + 56 * k_, 66 + 10 * scoreBump_, {1, 1, 1}, show, 0, true);

    // --- kombo (sağ) ---
    if (g.combo > 1 && show > 0) {
        float cy = H_ * 0.37f, cx = W_ - m;
        int mu = g.mult();
        V3 c = g.hyper() ? hue(t_ * 0.8f) : hue(0.52f + mu * 0.045f);
        c = lerp(c, {1, 1, 1}, 0.2f + 0.5f * comboBump_);
        float jit = std::min(mu, 14) * 0.25f * k_;
        float jx = std::sin(t_ * 53) * jit, jy = std::cos(t_ * 47) * jit;
        text("×" + std::to_string(mu * (g.hyper() ? 2 : 1)), cx + jx, cy + jy, 112 + mu * 2.0f + 34 * comboBump_, c, show, 1, true, -4);
        text(std::to_string(g.combo) + " KOMBO", cx, cy + 76 * k_, 32, {1, 1, 1}, show * 0.95f, 1, false, 0, 1);
        float w = 190 * k_;
        bar(cx - w, cy + 100 * k_, w, 8 * k_, g.comboT / Game::COMBO_TIME, c, show);
    }

    // --- kalkanlar (sağ üst) ---
    for (int i = 0; i < g.p.maxShields; i++) {
        bool on = i < g.p.shields;
        float s = 40 * k_ * (on && g.p.shields == 1 ? 1 + 0.18f * std::sin(t_ * 9) : 1);
        heart(W_ - m - 16 * k_ - i * 50 * k_, m + 20 * k_, s, on ? V3{1, 0.18f, 0.36f} : V3{0.25f, 0.25f, 0.33f}, show * (on ? 1 : 0.7f));
    }
    text(std::to_string(g.orbs) + " ORB", W_ - m, m + 72 * k_, 28, {1, 0.82f, 0.35f}, show, 1);

    // --- bölge / boss (üst orta) ---
    float bw = std::min(560 * k_, W_ * 0.34f), bx = (W_ - bw) * 0.5f;
    if (g.boss.active && !g.boss.dying) {
        V3 c = lerp({1, 0.15f, 0.12f}, {1, 1, 1}, g.boss.flash * 0.7f);
        text(kBoss[g.boss.kind], W_ * 0.5f, m + 2 * k_, 34, c, show, 0.5f, true, 0, 4);
        bar(bx, m + 28 * k_, bw, 18 * k_, g.boss.hp / g.boss.maxHp, c, show);
    } else {
        text("BÖLGE " + std::to_string(g.zone + 1) + "  •  " + kZone[g.zone % 5], W_ * 0.5f, m + 2 * k_, 24, {0.8f, 0.85f, 0.95f}, show, 0.5f, false, 0, 2);
        bar(bx, m + 24 * k_, bw, 8 * k_, g.zoneProgress(), A, show);
    }

    // --- enerji + hiper (alt orta) ---
    float ew = std::min(620 * k_, W_ * 0.62f), ex = (W_ - ew) * 0.5f, ey = H_ - 74 * k_;
    if (touch) ey -= 30 * k_;
    int seg = std::max(1, int(100 / g.dashCost() + 0.01f));
    float gapx = 8 * k_, sw = (ew - gapx * (seg - 1)) / seg;
    float shake = denyT_ > 0 ? std::sin(t_ * 80) * 7 * k_ : 0;
    for (int i = 0; i < seg; i++) {
        float v = sat((g.p.energy - i * g.dashCost()) / g.dashCost());
        V3 c = denyT_ > 0 ? V3{1, 0.2f, 0.15f} : v >= 1 ? A : lerp(A, {0.3f, 0.3f, 0.4f}, 0.6f);
        bar(ex + shake + i * (sw + gapx), ey, sw, 15 * k_, v, c, show);
    }
    V3 hc = g.hyper() ? hue(t_ * 0.9f) : lerp(B, {1, 1, 1}, g.p.hyper > 80 ? 0.35f + 0.35f * std::sin(t_ * 14) : 0.1f);
    bar(ex, ey + 25 * k_, ew, 11 * k_, g.p.hyper / 100, hc, show);
    text("ATILMA", ex - 14 * k_, ey + 8 * k_, 21, A, show * 0.9f, 1);
    text("HİPER", ex - 14 * k_, ey + 31 * k_, 21, hc, show * 0.9f, 1);

    // --- hız ---
    text(dots(g.p.speed * 10.8f), W_ - m, H_ - 74 * k_, 58, {1, 1, 1}, show * (W_ < H_ ? 0 : 1), 1, true);
    text("km/sa", W_ - m, H_ - 36 * k_, 22, {0.7f, 0.75f, 0.9f}, show * (W_ < H_ ? 0 : 1), 1);

    // --- geliştirmeler ---
    if (W_ > H_) {
        int row = 0;
        for (int i = 0; i < UP_COUNT; i++)
            if (g.up[i]) text(std::string(kUpName[i]) + (g.up[i] > 1 ? " ×" + std::to_string(g.up[i]) : ""), m, H_ - 44 * k_ - 28 * k_ * row++, 21, {0.75f, 0.85f, 1}, show * 0.85f, 0);
    }

    // --- kapı etiketleri ---
    for (const Entity& e : g.ents)
        if (e.type == Ent::Portal && !e.dead) {
            float x, y, d = float(e.s - g.p.s);
            if (d > 210 || d < 8 || !r.project(r.rel(g, e.s, e.x, 8.0f), x, y)) continue;
            float sz = clampf(2700 / (d + 34), 17, 40), a = smoothstep(210, 160, d);
            bool aim = std::fabs(e.x - g.p.x) < 3.3f;
            float lift = std::fabs(e.x) < 1 ? sz * 1.25f * k_ : 0;  // ortadaki yazı yukarıda: üst üste binmesin
            text(kUpName[e.kind], x * W_, y * H_ - lift, sz * (aim ? 1.12f : 0.95f), aim ? V3{1, 0.92f, 0.45f} : V3{1, 1, 1}, a * (aim ? 1.0f : 0.75f), 0.5f, true);
            if (aim) text(std::string(kUpName[e.kind]) + ":  " + kUpDesc[e.kind], W_ * 0.5f, H_ * 0.70f, 34, {1, 1, 1}, a);
        }

    // --- uçan yazılar ---
    for (const Pop& p : pops_) {
        float u = p.t / p.life, s = easeOutBack(sat(p.t / 0.18f)) * (p.big ? 1 + 0.08f * u : 1), a = smoothstep(1, 0.65f, u);
        text(p.s, p.x, p.y, p.size * s, p.c, a, 0.5f, true, p.big ? -3.0f : 0);
    }

    // --- büyük duyurular ---
    if (hyperT_ > 0) {
        float u = 1.6f - hyperT_, s = easeOutBack(sat(u / 0.22f)), a = sat(hyperT_ / 0.4f);
        for (int i = 3; i >= 0; i--) text("HİPER MOD!", W_ * 0.5f, H_ * 0.33f, (150 + i * 14 * (1 + u)) * s, hue(t_ * 0.9f + i * 0.12f), a * (i ? 0.18f : 1), 0.5f, true, -3);
    }
    if (zoneT_ < 2.8f) {
        float s = easeOutBack(sat(zoneT_ / 0.3f)), a = smoothstep(2.8f, 2.2f, zoneT_);
        text(zoneMsg_, W_ * 0.5f, H_ * 0.36f, 120 * s, zoneCol_, a, 0.5f, true, 0, 4);
        text(zoneSub_, W_ * 0.5f, H_ * 0.36f + 82 * k_, 36, {1, 1, 1}, a * smoothstep(0.25f, 0.5f, zoneT_), 0.5f, false, 0, 2);
    }
    if (bossT_ < 2.4f && g.boss.active) {
        float a = smoothstep(2.4f, 1.9f, bossT_) * (std::fmod(bossT_, 0.4f) < 0.28f || bossT_ > 1.2f ? 1 : 0.25f);
        text("!  DİKKAT  !", W_ * 0.5f, H_ * 0.28f, 44, {1, 0.25f, 0.2f}, a, 0.5f, true, 0, 8);
        text(zoneMsg_, W_ * 0.5f, H_ * 0.37f, 124 * easeOutBack(sat(bossT_ / 0.3f)), {1, 0.9f, 0.85f}, a, 0.5f, true, 0, 6);
        text("Orb topla: her biri ona ateş eder", W_ * 0.5f, H_ * 0.37f + 84 * k_, 32, {1, 0.85f, 0.5f}, a);
    }

    // --- ilk oyunlarda ipuçları: ilgili engel yaklaşınca çıkar ---
    if (hints && !g.over && g.time < 60) {
        std::string h;
        if (g.time < 3.2f) h = touch ? "PARMAĞINI KAYDIR: YÖNLEN" : "OK TUŞLARI  veya  A - D : YÖNLEN";
        for (const Entity& e : g.ents) {
            float d = float(e.s - g.p.s);
            if (e.dead || d < 0 || d > g.p.speed * 1.9f || !h.empty()) continue;
            if (e.type == Ent::LowBar) h = touch ? "YUKARI KAYDIR: ZIPLA" : "SPACE : ZIPLA";
            else if (e.type == Ent::Crystal) h = touch ? "DOKUN: ATIL VE KRİSTALİ PARÇALA" : "SHIFT : ATIL VE KRİSTALİ PARÇALA";
            else if (e.type == Ent::Wall) h = "KIRMIZI DUVARLARDAN KAÇ";
            else if (e.type == Ent::Portal) h = "BİR KAPI SEÇ: ÜSTÜNE SÜR";
        }
        if (!h.empty()) {
            float w = width(h, 38, false, 1) + 60 * k_;
            slab((W_ - w) * 0.5f - 10 * k_, H_ * 0.765f - 32 * k_, w, 64 * k_, 20 * k_, {0.02f, 0.02f, 0.06f}, 0.62f);
            text(h, W_ * 0.5f, H_ * 0.765f, 38, {1, 1, 1}, 0.85f + 0.15f * std::sin(t_ * 8), 0.5f, false, 0, 1);
        }
    }

    // --- hasar çerçevesi ---
    float dmg = std::max(hitT_, g.p.shields == 1 && !g.over ? 0.30f + 0.12f * std::sin(t_ * 6) : 0.0f);
    if (dmg > 0) {
        Color c0 = col({1, 0.05f, 0.05f}, 0.55f * dmg), c1 = col({1, 0.05f, 0.05f}, 0);
        int e = int(H_ * 0.17f);
        DrawRectangleGradientV(0, 0, int(W_), e, c0, c1);
        DrawRectangleGradientV(0, int(H_) - e, int(W_), e, c1, c0);
        DrawRectangleGradientH(0, 0, e, int(H_), c0, c1);
        DrawRectangleGradientH(int(W_) - e, 0, e, int(H_), c1, c0);
    }
}

void Hud::menu(const Profile& pr, float t, bool touch) {
    bool tall = W_ < H_;
    float x = tall ? W_ * 0.5f : 96 * k_, al = tall ? 0.5f : 0.0f;
    float in = easeOutCubic(t / 0.8f);
    float off = (1 - in) * -140 * k_;
    float y = H_ * (tall ? 0.13f : 0.27f);
    const char* T = "HİPERNOVA";
    float sz = tall ? 118 : 158;
    V3 c1{0.35f, 0.92f, 1};
    text(T, x + off + 7 * k_, y, sz, {1, 0.1f, 0.6f}, 0.75f * in, al, true, 0, 4);
    text(T, x + off - 4 * k_, y, sz, c1, 0.55f * in, al, true, 0, 4);
    text(T, x + off, y, sz, {1, 1, 1}, in, al, true, 0, 4);
    text("Işık hızında bir yol. Her şeyi parçala.", x + off, y + 104 * k_, 34, {0.80f, 0.86f, 1}, in, al);

    y += (tall ? 960 : 226) * k_;
    float bl = 0.72f + 0.28f * std::sin(t_ * 5);
    std::string go = touch ? "BAŞLAMAK İÇİN DOKUN" : "SPACE  —  BAŞLA";
    float bw = width(go, 46, true, 2) + 90 * k_;
    float bx = tall ? (W_ - bw) * 0.5f : x;
    slab(bx, y - 44 * k_, bw, 88 * k_, 24 * k_, {1, 0.12f, 0.55f}, (0.70f + 0.25f * bl) * in);
    text(go, bx + bw * 0.5f + 12 * k_, y, 46, {1, 1, 1}, in, 0.5f, true, 0, 2);

    y += 108 * k_;
    int lv = pr.level();
    text("SEVİYE " + std::to_string(lv), x, y, 32, {1, 0.85f, 0.4f}, in, al, true);
    if (!tall) bar(x + 210 * k_, y - 7 * k_, 300 * k_, 13 * k_, pr.levelProgress(), {1, 0.75f, 0.25f}, in);
    if (pr.best > 0) text("REKOR  " + dots(pr.best), x, y + 46 * k_, 32, {1, 1, 1}, in, al, true);

    y += 112 * k_;
    const Skin& s = kSkins[pr.skin];
    text(std::string("<   ") + s.name + "   >", x, y, 38, lerp(s.accent, {1, 1, 1}, 0.25f), in, al, true);
    int next = -1;
    for (int i = 0; i < kSkinCount; i++) if (kSkins[i].level > lv) { next = i; break; }
    text(next >= 0 ? std::string("Sıradaki gemi: ") + kSkins[next].name + ", seviye " + std::to_string(kSkins[next].level) : "Tüm gemiler açık", x, y + 42 * k_, 25, {0.72f, 0.78f, 0.92f}, in, al);

    if (!tall) {
        const char* L[2] = {"OKLAR / A-D  yönlen     SPACE  zıpla     SHIFT  atıl ve parçala", 
#if defined(PLATFORM_WEB)
            "M  müzik     ESC  duraklat"
#else
            "M  müzik     F11  tam ekran     ESC  çıkış"
#endif
        };
        for (int i = 0; i < 2; i++) text(L[i], x, H_ - (86 - i * 36) * k_, 25, {0.72f, 0.78f, 0.92f}, in * 0.95f, 0);
    } else {
        text("kaydır: yönlen   yukarı: zıpla   dokun: atıl", W_ * 0.5f, H_ - 60 * k_, 26, {0.72f, 0.78f, 0.92f}, in, 0.5f);
    }
}

void Hud::pause(const Profile& pr) {
    DrawRectangle(0, 0, int(W_), int(H_), col({0.01f, 0.01f, 0.04f}, 0.62f));
    text("DURAKLATILDI", W_ * 0.5f, H_ * 0.34f, 110, {1, 1, 1}, 1, 0.5f, true, 0, 4);
    text("SPACE  devam et", W_ * 0.5f, H_ * 0.50f, 38, {0.6f, 0.95f, 1});
    text("R  yeniden başla        Q  menüye dön", W_ * 0.5f, H_ * 0.56f, 32, {0.85f, 0.9f, 1});
    text("Müzik  (yukarı / aşağı)", W_ * 0.5f - 24 * k_, H_ * 0.67f, 30, {0.85f, 0.9f, 1}, 1, 1);
    bar(W_ * 0.5f, H_ * 0.67f - 8 * k_, 260 * k_, 15 * k_, pr.music / 10.0f, {1, 0.25f, 0.65f});
    text("Efektler  (sol / sağ)", W_ * 0.5f - 24 * k_, H_ * 0.72f, 30, {0.85f, 0.9f, 1}, 1, 1);
    bar(W_ * 0.5f, H_ * 0.72f - 8 * k_, 260 * k_, 15 * k_, pr.sfx / 10.0f, {0.25f, 0.85f, 1});
}

void Hud::over(const Game& g, const Profile& before, const Profile& after, float t, bool record, bool touch) {
    if (t < 0.9f) return;
    t -= 0.9f;
    float a = smoothstep(0, 0.35f, t);
    bool tall = W_ < H_;
    DrawRectangle(0, 0, int(W_), int(H_), col({0.01f, 0.01f, 0.04f}, 0.50f * a));
    float cx = W_ * 0.5f, y = H_ * 0.20f;
    text(record ? "YENİ REKOR!" : "PATLADIN", cx, y, 92 * easeOutBack(sat(t / 0.3f)), record ? hue(t_ * 0.5f) : V3{1, 0.35f, 0.3f}, a, 0.5f, true, 0, 4);
    countT = easeOutCubic(sat((t - 0.2f) / 1.1f));
    text(dots(g.score * countT), cx, y + 130 * k_, 150 + (countT >= 1 ? 8 * std::sin(std::min(1.0f, (t - 1.3f) * 4) * PIf) : 0), {1, 1, 1}, a, 0.5f, true);
    if (!record && before.best > 0) {
        double left = before.best - g.score;
        text("Rekora " + dots(left) + " kaldı", cx, y + 222 * k_, 32, {0.85f, 0.88f, 1}, a);
    }

    struct S { std::string v; const char* n; };
    S st[4] = {{dots(g.p.s) + " m", "MESAFE"}, {std::to_string(g.bestCombo), "EN UZUN KOMBO"}, {std::to_string(g.smashes), "PARÇALANAN"}, {std::to_string(g.nearMisses), "KIL PAYI"}};
    float yy = y + 330 * k_, step = tall ? W_ * 0.44f : 290 * k_;
    for (int i = 0; i < 4; i++) {
        float q = easeOutBack(sat((t - 0.5f - i * 0.12f) / 0.25f));
        float px = tall ? cx + ((i % 2) - 0.5f) * step : cx + (i - 1.5f) * step, py = yy + (tall ? (i / 2) * 120 * k_ : 0);
        text(st[i].v, px, py, 58 * q, {0.55f, 0.95f, 1}, a, 0.5f, true);
        text(st[i].n, px, py + 46 * k_, 24, {0.75f, 0.8f, 0.92f}, a * sat(q), 0.5f, false, 0, 1);
    }

    // seviye çubuğu dolar, seviye atlanınca patlar
    float u = easeOutCubic(sat((t - 1.0f) / 1.3f));
    Profile now = before;
    now.xp = before.xp + (after.xp - before.xp) * u;
    float by = yy + (tall ? 270 : 140) * k_, bw = 640 * k_;
    text("SEVİYE " + std::to_string(now.level()), cx - bw * 0.5f, by, 32, {1, 0.85f, 0.4f}, a, 0, true);
    bar(cx - bw * 0.5f, by + 26 * k_, bw, 20 * k_, now.levelProgress(), {1, 0.75f, 0.25f}, a);
    if (now.level() > before.level()) {
        std::string s = "SEVİYE ATLADIN!";
        for (int i = 0; i < kSkinCount; i++)
            if (kSkins[i].level > before.level() && kSkins[i].level <= now.level()) s = std::string("YENİ GEMİ: ") + kSkins[i].name;
        text(s, cx + bw * 0.5f, by, 32, hue(t_ * 0.7f), a, 1, true);
    }
    float bl = 0.75f + 0.25f * std::sin(t_ * 6);
    std::string go = touch ? "DOKUN  —  BİR DAHA" : "SPACE  —  BİR DAHA";
    float w = width(go, 46, true, 2) + 90 * k_;
    slab(cx - w * 0.5f - 12 * k_, by + 82 * k_, w, 88 * k_, 24 * k_, {1, 0.12f, 0.55f}, 0.92f * a * bl);
    text(go, cx, by + 126 * k_, 46, {1, 1, 1}, a, 0.5f, true, 0, 2);
    if (!touch) text("Q  menü", cx, by + 200 * k_, 27, {0.75f, 0.8f, 0.92f}, a);
}
