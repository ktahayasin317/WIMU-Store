// Sesi dosyaya yazar ve temel sağlık kontrolleri yapar (kırpma, sessizlik, NaN).
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>
#include "../src/synth.hpp"

int main(int argc, char** argv) {
    auto s = std::make_unique<Synth>();
    int fails = 0;
    std::vector<float> all;
    std::vector<float> buf(512 * 2);
    struct Part { const char* name; float sec, in, hy, bo, mu; int zone; };
    Part parts[] = {{"menu", 6, 0.1f, 0, 0, 0, 0}, {"kosu", 8, 0.45f, 0, 0, 0, 0}, {"kombo", 7, 0.9f, 0, 0, 0, 0}, {"hiper", 14, 1, 1, 0, 0, 0},
                    {"boss", 7, 0.8f, 0, 1, 0, 1}, {"bogulma", 3, 0.6f, 0, 0, 1, 1}, {"bolge3", 7, 0.8f, 0, 0, 0, 2}, {"bolge4", 7, 0.8f, 0, 0, 0, 3}, {"bolge5", 7, 0.8f, 0, 0, 0, 4}};
    double cpu = 0;
    long tot = 0;
    for (auto& p : parts) {
        s->intensity = p.in; s->hyper = p.hy; s->boss = p.bo; s->muffle = p.mu; s->zone = p.zone;
        double e = 0; float pk = 0; long n = 0; int chain = 0;
        for (int b = 0; b < int(p.sec * Synth::SR / 512); b++) {
            if (p.in > 0.3f && b % 11 == 0) s->play(Sfx::Orb, float(chain++ % 24));
            if (p.in > 0.7f && b % 60 == 30) s->play(Sfx::Smash);
            if (p.in > 0.7f && b % 150 == 75) { s->play(Sfx::Dash); s->play(Sfx::Near, 0, 0.5f); }
            auto t0 = std::chrono::steady_clock::now();
            s->render(buf.data(), 512);
            cpu += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            for (float v : buf) { if (!std::isfinite(v)) { fails++; v = 0; } e += v * v; pk = std::max(pk, std::fabs(v)); n++; all.push_back(v); }
        }
        tot += n / 2;
        double rms = 20 * std::log10(std::sqrt(e / n) + 1e-9);
        std::printf("%-8s rms %6.1f dB  tepe %.2f\n", p.name, rms, pk);
        if (rms < -40 || rms > -6 || pk > 1.0f) { fails++; std::puts("  ^ seviye sorunlu"); }
    }
    s->intensity = 0; s->hyper = 0; s->boss = 0; s->muffle = 0; s->musicVol = 0;
    for (int i = 0; i < 90; i++) s->render(buf.data(), 512);
    // Her efekt tek başına duyulmalı ve bitince susmalı.
    for (int id = 0; id <= int(Sfx::Deny); id++) {
        s->play(Sfx(id), 1);
        double e = 0, tail = 0;
        for (int b = 0; b < 350; b++) {
            s->render(buf.data(), 512);
            for (float v : buf) { if (!std::isfinite(v)) fails++; (b < 40 ? e : tail) += (b < 40 || b > 330) ? v * v : 0; }
        }
        if (e < 0.05 || tail > 0.05) { fails++; std::printf("efekt %d: enerji %.4f kuyruk %.4f\n", id, e, tail); }
    }
    std::printf("islemci: %.1f%% (tek cekirdek)\n", 100 * cpu / (double(tot) / Synth::SR));
    if (argc > 1) {
        FILE* f = std::fopen(argv[1], "wb");
        auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
        auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
        uint32_t bytes = uint32_t(all.size() * 2);
        std::fwrite("RIFF", 1, 4, f); u32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f); u32(16); u16(1); u16(2); u32(Synth::SR); u32(Synth::SR * 4); u16(4); u16(16);
        std::fwrite("data", 1, 4, f); u32(bytes);
        for (float v : all) { int16_t x = int16_t(v * 32000); std::fwrite(&x, 2, 1, f); }
        std::fclose(f);
    }
    std::puts(fails ? "SES TESTI BASARISIZ" : "SES TESTI GECTI");
    return fails != 0;
}
