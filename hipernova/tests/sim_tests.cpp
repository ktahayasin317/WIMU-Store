// Ekransız testler: yol geometrisi, adalet (her engel geçilebilir mi) ve
// otomatik pilotla uzun oynanışlar.
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include "../src/game.hpp"

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; std::printf("HATA %s:%d ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static void trackGeometry() {
    for (int seed = 1; seed <= 20; seed++) {
        Track t;
        t.reset(seed);
        t.extendTo(12000);
        Frame prev = t.at(0);
        for (double s = 1; s < 11900; s += 1) {
            Frame f = t.at(s);
            CHECK(std::fabs(length(f.f) - 1) < 1e-3f && std::fabs(length(f.u) - 1) < 1e-3f, "birim degil s=%f", s);
            CHECK(std::fabs(dot(f.f, f.u)) < 1e-2f && std::fabs(dot(f.r, f.u)) < 1e-2f, "dik degil s=%f", s);
            CHECK(dot(cross(f.f, f.u), f.r) > 0.99f, "sag el s=%f", s);
            CHECK(length(f.p - prev.p) < 1.25f, "kopukluk s=%f d=%f", s, length(f.p - prev.p));
            CHECK(dot(f.f, prev.f) > 0.99f && dot(f.u, prev.u) > 0.98f, "sert donus s=%f", s);
            if (fails > 5) return;
            prev = f;
        }
    }
    std::puts("yol geometrisi tamam");
}

// Güvenli koridora sert engel girmemeli.
static void fairness() {
    int n = 0;
    for (int seed = 1; seed <= 40; seed++) {
        Game g;
        g.reset(seed);
        std::map<uint32_t, bool> seen;
        for (int i = 0; i < 60 * 150; i++) {
            g.p.shields = 3;
            g.p.invuln = 1;
            g.step(g.bot(false), 1 / 60.0f);
            for (auto& e : g.ents) {
                if (e.dead || seen[e.id] || e.s < g.p.s + 60) continue;
                seen[e.id] = true;
                if (e.type != Ent::Wall && e.type != Ent::Mover && e.type != Ent::Crystal && e.type != Ent::Drone) continue;
                n++;
                float gap = std::fabs(e.x0 - g.safeX(e.s)) - e.amp - e.hw;
                CHECK(gap > 0.85f, "koridor kapali tohum=%d tur=%d s=%.0f x=%.1f guvenli=%.1f bosluk=%.2f", seed, int(e.type), e.s, e.x, g.safeX(e.s), gap);
                if (fails > 8) return;
            }
            g.events.clear();
        }
    }
    std::printf("adalet tamam: %d engel denetlendi\n", n);
}

static void longRuns(bool greedy) {
    double tot = 0, sc = 0;
    int bosses = 0, hits = 0, falls = 0, hyper = 0, near = 0, N = 60;
    float minT = 1e9;
    std::map<int, int> fightCount;
    for (int seed = 1; seed <= N; seed++) {
        Game g;
        g.reset(seed * 7919);
        float bossStart = 0;
        while (!g.over && g.time < 420) {
            g.step(g.bot(greedy), 1 / 60.0f);
            CHECK(std::isfinite(g.p.x) && std::isfinite(g.p.h) && std::isfinite(g.score), "NaN tohum=%d", seed);
            CHECK(std::fabs(g.p.x) <= 9.01f, "yoldan cikti");
            CHECK(g.ents.size() < 3000, "varlik sizintisi %zu", g.ents.size());
            for (auto& e : g.events) {
                if (e.type == Ev::Hit) hits++;
                if (e.type == Ev::Fall) falls++;
                if (e.type == Ev::HyperStart) hyper++;
                if (e.type == Ev::NearMiss) near++;
                if (e.type == Ev::BossIn) bossStart = g.time;
                if (e.type == Ev::BossDie && seed <= 3) std::printf("  tohum %d boss %d: %.1f sn'de yenildi (t=%.0f)\n", seed, g.bosses, g.time - bossStart, g.time);
            }
            g.events.clear();
            if (fails > 8) return;
        }
        tot += g.time;
        sc += g.score;
        bosses += g.bosses;
        minT = std::min(minT, g.time);
    }
    std::printf("bot(%s): ort %.0f sn, en kisa %.0f sn, ort puan %.0f, boss/oyun %.1f, darbe/dk %.2f, dusme %d, hiper/dk %.2f, kil payi/dk %.1f\n",
                greedy ? "acgozlu" : "sakin", tot / N, minT, sc / N, double(bosses) / N, hits / (tot / 60), falls, hyper / (tot / 60), near / (tot / 60));
    CHECK(falls == 0, "rampaya ragmen dusme");
    CHECK(tot / N > (greedy ? 60 : 120), "bot cok kisa yasiyor");
}

// Kötü oyuncu: hiçbir tuşa basmayan ve rastgele basan. Çökmemeli, oyun bitmeli.
static void badPlayers() {
    double idle = 0, rnd = 0;
    for (int seed = 1; seed <= 40; seed++) {
        Game g;
        g.reset(seed);
        while (!g.over && g.time < 300) { g.step({}, 1 / 60.0f); g.events.clear(); }
        CHECK(g.over, "bos oyuncu olmuyor");
        idle += g.time;
        g.reset(seed);
        Rng r(seed);
        while (!g.over && g.time < 600) {
            Input in;
            in.steer = r.sym(1.5f);
            in.jump = r.chance(0.03f);
            in.dash = r.chance(0.03f);
            g.step(in, r.range(0.004f, 0.06f));
            g.events.clear();
        }
        CHECK(g.over, "rastgele oyuncu olmuyor");
        rnd += g.time;
    }
    std::printf("bos oyuncu ort %.0f sn, rastgele oyuncu ort %.0f sn\n", idle / 40, rnd / 40);
}

// Kare hızı oyunu değiştirmemeli (30 fps ile 144 fps benzer mesafe).
static void frameRate() {
    double d[3];
    int fps[3] = {30, 60, 144}, k = 0;
    for (int f : fps) {
        Game g;
        g.reset(5);
        for (int i = 0; i < f * 25; i++) { g.p.invuln = 1; g.step(g.bot(false), 1.0f / f); g.events.clear(); }
        d[k++] = g.p.s;
    }
    std::printf("25 sn mesafe: 30fps %.0f, 60fps %.0f, 144fps %.0f\n", d[0], d[1], d[2]);
    CHECK(std::fabs(d[0] - d[2]) / d[1] < 0.08, "kare hizi oyunu degistiriyor");
}

int main(int argc, char** argv) {
    std::string only = argc > 1 ? argv[1] : "";
    if (only.empty() || only == "yol") trackGeometry();
    if (only.empty() || only == "adalet") fairness();
    if (only.empty() || only == "bot") { longRuns(false); longRuns(true); }
    if (only.empty() || only == "kotu") { badPlayers(); frameRate(); }
    std::puts(fails ? "BASARISIZ" : "TUM TESTLER GECTI");
    return fails != 0;
}
