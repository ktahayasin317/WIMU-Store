// HİPERNOVA — giriş noktası: pencere, girdi, ses, kayıt ve oyun durumları.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>
#include <string>
#include <vector>
#include "fonts_data.hpp"
#include "game.hpp"
#include "hud.hpp"
#include "render.hpp"
#include "synth.hpp"
#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>
#include <emscripten/html5.h>
#endif

enum class State { Menu, Play, Pause, Over };

static std::unique_ptr<Synth> gSynth;
static void audioCb(void* buf, unsigned frames) { gSynth->render(static_cast<float*>(buf), int(frames)); }

// ---------------------------------------------------------------- kayıt

#if defined(PLATFORM_WEB)
EM_JS(char*, lsGet, (), { var s = ""; try { s = localStorage.getItem("hipernova") || ""; } catch (e) {} var n = lengthBytesUTF8(s) + 1, p = _malloc(n); stringToUTF8(s, p, n); return p; });
EM_JS(void, lsSet, (const char* s), { try { localStorage.setItem("hipernova", UTF8ToString(s)); } catch (e) {} });
// Dokunuşlar olay anında sayılır; kare hızı düşük olsa da hiçbiri kaçmaz.
EM_JS(void, touchInit, (), {
    var c = Module.canvas, h = Module.hn = { d: 0, x: 0, tap: 0, up: 0 };
    var sx = 0, sy = 0, st = 0, ry = 0, rx = 0, rt = 0, moved = 0;
    var U = function() { return Math.min(innerWidth, innerHeight); };
    c.addEventListener("pointerdown", function(e) { if (h.d) return; h.d = 1; h.id = e.pointerId; sx = rx = h.x = e.clientX; sy = ry = e.clientY; st = rt = e.timeStamp; moved = 0; try { c.setPointerCapture(e.pointerId); } catch (q) {} });
    c.addEventListener("pointermove", function(e) {
        if (!h.d || e.pointerId != h.id) return;
        h.x = e.clientX;
        moved = Math.max(moved, Math.hypot(e.clientX - sx, e.clientY - sy));
        if (e.timeStamp - rt > 200 || e.clientY > ry) { rt = e.timeStamp; ry = e.clientY; rx = e.clientX; }
        if (ry - e.clientY > U() * 0.075 && ry - e.clientY > Math.abs(e.clientX - rx) * 0.9) { h.up++; moved = 1e9; rt = e.timeStamp + 160; ry = e.clientY; rx = e.clientX; }
    });
    var end = function(e) { if (!h.d || e.pointerId != h.id) return; h.d = 0; if (e.type == "pointerup" && e.timeStamp - st < 260 && moved < U() * 0.045) h.tap++; };
    c.addEventListener("pointerup", end);
    c.addEventListener("pointercancel", end);
});
EM_JS(int, touchTake, (int k), { var h = Module.hn, v = 0; if (!h) return 0; if (k == 0) return h.d; if (k == 1) { v = h.tap; h.tap = 0; } else { v = h.up; h.up = 0; } return v; });
EM_JS(double, touchX, (), { return Module.hn ? Module.hn.x / Math.min(innerWidth, innerHeight) : 0; });
EM_JS(int, isTouch, (), { return (window.matchMedia && matchMedia("(pointer: coarse)").matches) ? 1 : 0; });
#endif

static std::string savePath() {
#if defined(_WIN32)
    const char* b = std::getenv("APPDATA");
    std::string d = std::string(b ? b : ".") + "\\Hipernova";
    MakeDirectory(d.c_str());
    return d + "\\kayit.txt";
#else
    const char* x = std::getenv("XDG_DATA_HOME");
    const char* h = std::getenv("HOME");
    std::string d = x ? std::string(x) : std::string(h ? h : ".") + "/.local/share";
    d += "/hipernova";
    MakeDirectory(d.c_str());
    return d + "/kayit.txt";
#endif
}
static void saveProfile(const Profile& p) {
    char b[256];
    std::snprintf(b, sizeof b, "1 %.0f %.0f %d %d %d %d %d %d\n", p.best, p.xp, p.skin, p.runs, p.music, p.sfx, p.bestZone, int(p.quality * 100));
#if defined(PLATFORM_WEB)
    lsSet(b);
#else
    if (FILE* f = std::fopen(savePath().c_str(), "wb")) { std::fputs(b, f); std::fclose(f); }
#endif
}
static Profile loadProfile() {
    Profile p, q;
    char b[256] = {};
#if defined(PLATFORM_WEB)
    char* s = lsGet();
    std::snprintf(b, sizeof b, "%s", s);
    std::free(s);
#else
    if (FILE* f = std::fopen(savePath().c_str(), "rb")) { size_t n = std::fread(b, 1, sizeof b - 1, f); b[n] = 0; std::fclose(f); }
#endif
    int v = 0, ql = 100;  // kalite bir kez düştüyse sonraki açılışta bir basamak yukarısı yeniden denenir
    if (std::sscanf(b, "%d %lf %lf %d %d %d %d %d %d", &v, &q.best, &q.xp, &q.skin, &q.runs, &q.music, &q.sfx, &q.bestZone, &ql) == 9 && v == 1) {
        // Bozuk/elle değiştirilmiş kayıt oyunu çökertmesin.
        q.best = std::isfinite(q.best) ? std::max(0.0, q.best) : 0;
        q.xp = std::isfinite(q.xp) ? std::max(0.0, q.xp) : 0;
        q.music = std::max(0, std::min(10, q.music));
        q.sfx = std::max(0, std::min(10, q.sfx));
        q.quality = clampf(ql / 100.0f + 0.17f, 0.5f, 1.0f);
        if (q.skin < 0 || q.skin >= kSkinCount || kSkins[q.skin].level > q.level()) q.skin = 0;
        p = q;
    }
    return p;
}

// ---------------------------------------------------------------- uygulama

struct Options {
    bool bot = false, windowed = false, mute = false, touch = false, noSave = false;
    uint64_t seed = 0;
    int w = 0, h = 0, zone = 0, skin = -1, zoneLen = 0;
    std::string state = "", shots, out = ".", film;
    float fps = 60, die = 0;
};

struct App {
    Options opt;
    State st = State::Menu;
    Game g;
    Renderer r;
    Hud hud;
    Profile pr, before;
    RenderTexture2D ui{};
    AudioStream stream{};
    bool audio = false, record = false, quit = false, showFps = false;
    float stT = 0, jumpBuf = 0, slowFrames = 0;
    int W = 0, H = 0, frames = 0;
    uint64_t seedN = 1;
    bool tOn = false;
    float tX = 0;

    void sfx(Sfx id, float a = 0, float pan = 0, float gain = 1) { gSynth->play(id, a, pan, gain); }

    void newGame(bool attract) {
        g.reset(opt.seed ? opt.seed : seedN++ * 2654435761ULL + uint64_t(time(nullptr)));
        r.reset(g);
        hud.reset();
        jumpBuf = 0;
        if (attract) {
            for (int i = 0; i < 60 * 3; i++) { g.step(g.bot(), 1 / 60.0f); g.events.clear(); }
            r.reset(g);
        }
        for (int i = 0; i < opt.zone; i++) { g.zone++; g.zones.push_back({-1e8 + i, g.zone}); }
        if (opt.zoneLen > 0) g.zoneLen = opt.zoneLen;
        if (opt.zone) r.reset(g);
    }
    void to(State s) {
        st = s;
        stT = 0;
        if (s == State::Menu) newGame(true);
        if (s == State::Play) newGame(false);
    }

    bool init() {
        pr = opt.noSave ? Profile{} : loadProfile();
        if (opt.skin >= 0) pr.skin = std::min(opt.skin, kSkinCount - 1);
        if (!r.init()) return false;
        hud.init(kFontBold, int(kFontBoldLen), kFontTitle, int(kFontTitleLen));
        gSynth->musicVol = pr.music / 10.0f;
        gSynth->sfxVol = pr.sfx / 10.0f;
        relayout();
        to(opt.state == "play" ? State::Play : State::Menu);
        return true;
    }
    void relayout() {
        W = std::max(2, GetRenderWidth());
        H = std::max(2, GetRenderHeight());
        r.resize(W, H, pr.quality);
        hud.resize(W, H);
        if (ui.id) UnloadRenderTexture(ui);
        ui = LoadRenderTexture(W, H);
        SetTextureFilter(ui.texture, TEXTURE_FILTER_BILINEAR);
    }

    // --- girdi ---
    bool pressStart() {
        bool k = IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
#if defined(PLATFORM_WEB)
        if (opt.touch) return k || tap;
#endif
        return k || IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    }
    Input readInput(float dt) {
        Input in;
        if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A)) in.steer -= 1;
        if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) in.steer += 1;
        in.jump = IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W);
        in.jumpHeld = IsKeyDown(KEY_SPACE) || IsKeyDown(KEY_UP) || IsKeyDown(KEY_W);
        in.dash = IsKeyPressed(KEY_LEFT_SHIFT) || IsKeyPressed(KEY_RIGHT_SHIFT) || IsKeyPressed(KEY_X) || IsKeyPressed(KEY_J) || (!opt.touch && IsMouseButtonPressed(MOUSE_BUTTON_LEFT));
        if (IsGamepadAvailable(0)) {
            float x = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X);
            if (std::fabs(x) > 0.15f) in.steer += x;
            if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_LEFT)) in.steer -= 1;
            if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) in.steer += 1;
            in.jump |= IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
            in.jumpHeld |= IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
            in.dash |= IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_LEFT) || IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT) || IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_TRIGGER_2);
        }
        if (opt.touch) touchInput(in, dt);
        in.steer = clampf(in.steer, -1, 1);
        // Tuş biraz erken basılsa da zıplama yutulmasın.
        if (in.jump) jumpBuf = 0.13f;
        jumpBuf -= dt;
        bool can = g.p.grounded || g.p.jumps < 1 + g.up[UP_JUMP];
        in.jump = jumpBuf > 0 && can;
        if (in.jump) jumpBuf = 0;
        return in;
    }
    // Tek parmak: yatay sürükleme yönlendirir, yukarı kaydırma zıplatır, kısa dokunuş atılır.
    bool tap = false, swipe = false;
    void pollTouch() {
#if defined(PLATFORM_WEB)
        tap = touchTake(1) > 0;
        swipe = touchTake(2) > 0;
#endif
    }
    void touchInput(Input& in, float dt) {
#if defined(PLATFORM_WEB)
        in.jump |= swipe;
        in.dash |= tap;
        in.jumpHeld = true;
        float x = float(touchX());
        if (!touchTake(0)) { tOn = false; return; }
        if (!tOn) { tOn = true; tX = x; }
        in.steer += clampf((x - tX) * 11, -1, 1);
        tX += (x - tX) * (1 - std::exp(-7 * dt));  // çapa parmağı izler: yön değiştirmek anında olur
#else
        (void)in; (void)dt;
#endif
    }

    // --- olay -> ses ---
    void sounds() {
        int bh = 0;
        for (const GEvent& e : g.events) {
            float pan = clampf(e.x / 10, -1, 1) * 0.7f;
            switch (e.type) {
                case Ev::Orb: sfx(Sfx::Orb, float(e.i % 24), pan); break;
                case Ev::Smash: sfx(Sfx::Smash, 0, pan); break;
                case Ev::WallSmash: sfx(Sfx::WallSmash, 0, pan, 0.8f); break;
                case Ev::DroneKill: sfx(Sfx::Drone, 0, pan); break;
                case Ev::NearMiss: sfx(Sfx::Near, 0, e.i * 0.8f); break;
                case Ev::Hit: sfx(Sfx::Hit); break;
                case Ev::Jump: sfx(Sfx::Jump, 0, pan); break;
                case Ev::Land: sfx(Sfx::Land, sat(e.v / 28), pan); break;
                case Ev::Dash: sfx(Sfx::Dash, 0, pan); break;
                case Ev::HyperStart: sfx(Sfx::Hyper); break;
                case Ev::HyperEnd: sfx(Sfx::HyperEnd); break;
                case Ev::Boost: sfx(Sfx::Boost, 0, pan); break;
                case Ev::Ring: sfx(Sfx::Ring, float(e.i), pan); break;
                case Ev::Heart: sfx(Sfx::Heart); break;
                case Ev::Tier: sfx(Sfx::Tier, float(e.i)); break;
                case Ev::ComboBreak: sfx(Sfx::Break); break;
                case Ev::Launch: sfx(Sfx::Launch); break;
                case Ev::Bolt: sfx(Sfx::Bolt, 0, pan); break;
                case Ev::BossIn: sfx(Sfx::BossIn); break;
                case Ev::BossShot: sfx(Sfx::BossShot, 0, pan); break;
                case Ev::BeamWarn: sfx(Sfx::Warn); break;
                case Ev::BeamFire: sfx(Sfx::Beam, 0, pan); break;
                case Ev::BossHit: if (bh++ < 2) sfx(Sfx::BossHit, 0, pan); break;
                case Ev::BossDie: sfx(Sfx::BossDie); break;
                case Ev::Zone: sfx(Sfx::Zone); break;
                case Ev::GameOver: sfx(Sfx::Over); break;
                case Ev::NoEnergy: sfx(Sfx::Deny); break;
                case Ev::Fall: break;
            }
        }
    }
    void music() {
        Synth& s = *gSynth;
        float in = 0;
        if (st == State::Menu) in = 0.1f;
        else if (st == State::Over) in = 0.08f;
        else in = 0.42f + sat(g.combo / 70.0f) * 0.38f + (g.hyper() ? 0.2f : 0);
        s.intensity = in;
        s.hyper = st == State::Play && g.hyper() ? 1.0f : 0.0f;
        s.boss = st == State::Play && g.boss.active && !g.boss.dying ? 1.0f : 0.0f;
        s.zone = g.zone;
        s.muffle = st == State::Pause ? 1.0f : st == State::Over ? sat(1.0f - stT * 0.3f) : sat((1 - g.timeScale) * 1.1f);
    }

    void finishRun() {
        before = pr;
        record = g.score > pr.best && pr.runs > 0;
        pr.best = std::max(pr.best, g.score);
        pr.xp += g.score;
        pr.runs++;
        pr.bestZone = std::max(pr.bestZone, g.zone);
        if (!opt.noSave) saveProfile(pr);
    }
    void cycleSkin(int d) {
        int n = pr.skin;
        do n = (n + d + kSkinCount) % kSkinCount; while (kSkins[n].level > pr.level());
        if (n != pr.skin) { pr.skin = n; if (!opt.noSave) saveProfile(pr); }
        sfx(Sfx::Ui);
    }

    // Bir kare: mantık + çizim. capture=true ise girdi yerine otomatik pilot kullanılır.
    void frame(float dt, bool capture = false) {
        if (!capture && (GetRenderWidth() != W || GetRenderHeight() != H)) relayout();
        stT += dt;
        frames++;
        if (!capture) {
            pollTouch();
#if !defined(PLATFORM_WEB)
            if (IsKeyPressed(KEY_F11) || (IsKeyDown(KEY_LEFT_ALT) && IsKeyPressed(KEY_ENTER))) ToggleBorderlessWindowed();
#endif
            if (IsKeyPressed(KEY_F3)) showFps = !showFps;
            if (IsKeyPressed(KEY_M)) { pr.music = pr.music ? 0 : 8; gSynth->musicVol = pr.music / 10.0f; if (!opt.noSave) saveProfile(pr); }
        }
        switch (st) {
            case State::Menu:
                if (!capture) {
                    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) cycleSkin(-1);
                    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) cycleSkin(1);
                    if (IsKeyPressed(KEY_ESCAPE)) quit = true;
                    if (stT > 0.25f && pressStart()) { sfx(Sfx::Ok); sfx(Sfx::Launch); to(State::Play); }
                }
                if (st == State::Menu) {
                    g.p.shields = 3;
                    g.step(g.bot(), dt);
                    if (g.boss.active || g.over) newGame(true);
                }
                break;
            case State::Play: {
                if (!capture && (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P) || (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_RIGHT)) || (!IsWindowFocused() && !opt.touch && frames > 60))) { st = State::Pause; sfx(Sfx::Ui); break; }
                Input in = opt.bot || capture ? g.bot() : readInput(dt);
                if (capture && opt.die > 0 && stT > opt.die) { g.p.shields = 1; g.p.invuln = 0; g.p.hyperT = 0; in = Input{}; }
                g.step(in, dt);
                if (g.over) { finishRun(); st = State::Over; stT = 0; }
                break;
            }
            case State::Pause: {
                bool ch = false;
                if (IsKeyPressed(KEY_UP)) { pr.music = std::min(10, pr.music + 1); ch = true; }
                if (IsKeyPressed(KEY_DOWN)) { pr.music = std::max(0, pr.music - 1); ch = true; }
                if (IsKeyPressed(KEY_RIGHT)) { pr.sfx = std::min(10, pr.sfx + 1); ch = true; }
                if (IsKeyPressed(KEY_LEFT)) { pr.sfx = std::max(0, pr.sfx - 1); ch = true; }
                if (ch) { gSynth->musicVol = pr.music / 10.0f; gSynth->sfxVol = pr.sfx / 10.0f; sfx(Sfx::Ok); if (!opt.noSave) saveProfile(pr); }
                if (IsKeyPressed(KEY_R)) { to(State::Play); }
                else if (IsKeyPressed(KEY_Q)) to(State::Menu);
                else if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P) || pressStart()) st = State::Play;
                break;
            }
            case State::Over: {
                g.step({}, dt);
                float c0 = hud.countT;
                if (stT > 1.1f && c0 < 1 && frames % 3 == 0) sfx(Sfx::Tick, c0);
                if (!capture && stT > 0.7f && (pressStart() || IsKeyPressed(KEY_R))) { sfx(Sfx::Ok); to(State::Play); }
                else if (!capture && stT > 0.7f && (IsKeyPressed(KEY_Q) || IsKeyPressed(KEY_ESCAPE))) to(State::Menu);
                break;
            }
        }
        if (st == State::Play || st == State::Over) sounds();
        music();

        View v;
        v.beat = gSynth->beat.load();
        v.skin = pr.skin;
        v.cam = st == State::Menu ? CamMode::Menu : g.over ? CamMode::Dead : CamMode::Chase;
        if (st != State::Pause) r.update(g, dt, v);
        if (st != State::Menu) hud.onEvents(g, r);
        g.events.clear();
        hud.update(dt);
        if (!wantDraw) return;

        // arayüz, ışıma alabilmesi için ayrı dokuya çizilir
        BeginDrawing();
        BeginTextureMode(ui);
        ClearBackground(BLANK);
        rlSetBlendFactorsSeparate(0x0302, 0x0303, 1, 0x0303, 0x8006, 0x8006);  // önçarpımlı alfa
        BeginBlendMode(BLEND_CUSTOM_SEPARATE);
        if (st == State::Menu) hud.menu(pr, stT, opt.touch);
        else hud.play(g, r, pr.runs < 3 && st == State::Play, opt.touch);
        if (st == State::Pause) hud.pause(pr);
        if (st == State::Over) hud.over(g, before, pr, stT, record, opt.touch);
        if (showFps) DrawText(TextFormat("%d fps  %.1f ms  olcek %.2f  parca %d", GetFPS(), GetFrameTime() * 1000, r.scale(), r.particleCount()), 12, H - 28, 20, WHITE);
        EndBlendMode();
        EndTextureMode();
        r.draw(g, v, ui.texture.id);
        EndDrawing();
        if (!capture) adapt(dt);
    }
    bool wantDraw = true;

    // Zayıf ekran kartında çözünürlüğü kendiliğinden düşürür: akıcılık önce gelir.
    void adapt(float dt) {
        if (st == State::Pause || frames < 40) return;
        slowFrames = damp(slowFrames, dt > 1 / 47.0f ? 1.0f : 0.0f, dt > 1 / 25.0f ? 2.2f : 0.9f, dt);
        if (slowFrames > 0.62f && pr.quality > 0.51f) {
            pr.quality = std::max(0.5f, pr.quality - 0.17f);
            slowFrames = 0;
            r.resize(W, H, pr.quality);
            if (!opt.noSave) saveProfile(pr);
        }
    }
};

static App* gApp = nullptr;
static Options parse(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (a == "--bot") o.bot = true;
        else if (a == "--windowed") o.windowed = true;
        else if (a == "--mute") o.mute = true;
        else if (a == "--nosave") o.noSave = true;
        else if (a == "--seed") o.seed = std::strtoull(next().c_str(), nullptr, 10);
        else if (a == "--zone") o.zone = std::atoi(next().c_str());
        else if (a == "--zonelen") o.zoneLen = std::atoi(next().c_str());  // bölge uzunluğu (m): boss'u erken görmek için
        else if (a == "--skin") o.skin = std::atoi(next().c_str());
        else if (a == "--size") { std::string s = next(); std::sscanf(s.c_str(), "%dx%d", &o.w, &o.h); }
        else if (a == "--state") o.state = next();
        else if (a == "--shots") o.shots = next();      // "3,10.5,20": o saniyelerde ekran görüntüsü
        else if (a == "--die") o.die = float(std::atof(next().c_str()));  // o saniyede oyunu bitir
        else if (a == "--film") o.film = next();        // "5,25": aralığı kare kare yaz
        else if (a == "--fps") o.fps = float(std::atof(next().c_str()));
        else if (a == "--out") o.out = next();
    }
    return o;
}

// Belirli anların görüntüsünü ya da kare kare filmini + eşzamanlı sesini üretir (test ve tanıtım).
static int captureMain(App& app) {
    const Options& o = app.opt;
    std::vector<float> times;
    float from = 1e9f, to = 0;
    if (!o.film.empty()) std::sscanf(o.film.c_str(), "%f,%f", &from, &to);
    for (size_t i = 0; i < o.shots.size();) {
        times.push_back(float(std::atof(o.shots.c_str() + i)));
        i = o.shots.find(',', i);
        if (i == std::string::npos) break;
        i++;
    }
    for (float t : times) to = std::max(to, t);
    float dt = 1 / o.fps;
    size_t ti = 0;
    std::vector<float> pcm;
    FILE* vid = o.film.empty() ? nullptr : std::fopen((o.out + "/film.rgba").c_str(), "wb");
    FILE* aud = o.film.empty() ? nullptr : std::fopen((o.out + "/film.f32").c_str(), "wb");
    double audioT = 0;
    for (int f = 0;; f++) {
        float t = f * dt;
        if (t > to + dt) break;
        bool shot = ti < times.size() && t >= times[ti];
        bool film = t >= from && t < to;
        app.wantDraw = shot || film;
        app.frame(dt, true);
        audioT += Synth::SR * double(dt);
        int n = int(audioT);
        audioT -= n;
        pcm.assign(size_t(n) * 2, 0);
        gSynth->render(pcm.data(), n);
        if (film && aud) std::fwrite(pcm.data(), 4, pcm.size(), aud);
        if (shot || film) {
            Image im = LoadImageFromScreen();
            if (shot) { ExportImage(im, TextFormat("%s/kare_%05.1f.png", o.out.c_str(), times[ti])); ti++; }
            if (film && vid) std::fwrite(im.data, 1, size_t(im.width) * im.height * 4, vid);
            UnloadImage(im);
        }
    }
    if (vid) std::fclose(vid);
    if (aud) std::fclose(aud);
    return 0;
}

static int run(int argc, char** argv) {
    Options opt = parse(argc, argv);
    bool capture = !opt.shots.empty() || !opt.film.empty();
    SetTraceLogLevel(LOG_WARNING);
    unsigned flags = FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE;
#if defined(PLATFORM_WEB)
    flags = 0;
    opt.touch = isTouch();
    if (opt.touch) touchInit();
    EM_ASM({ Module.canvas.focus(); });
    opt.w = EM_ASM_INT({ return Math.round(innerWidth * Math.min(devicePixelRatio || 1, 1.5)); });
    opt.h = EM_ASM_INT({ return Math.round(innerHeight * Math.min(devicePixelRatio || 1, 1.5)); });
#else
    if (capture) { flags = 0; opt.noSave = true; }
#endif
    SetConfigFlags(flags);
    InitWindow(opt.w ? opt.w : 1280, opt.h ? opt.h : 720, "HİPERNOVA");
    if (!IsWindowReady()) return 1;
    SetExitKey(KEY_NULL);
#if !defined(PLATFORM_WEB)
    Image icon = LoadImageFromMemory(".png", kIcon, int(kIconLen));
    ImageFormat(&icon, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    SetWindowIcon(icon);
    UnloadImage(icon);
#endif
#if defined(PLATFORM_WEB)
    {
        EMSCRIPTEN_WEBGL_CONTEXT_HANDLE c = emscripten_webgl_get_current_context();
        emscripten_webgl_enable_extension(c, "EXT_color_buffer_float");
        emscripten_webgl_enable_extension(c, "EXT_color_buffer_half_float");
        emscripten_webgl_enable_extension(c, "OES_texture_float_linear");
    }
#else
    if (!capture && !opt.windowed && !opt.w) ToggleBorderlessWindowed();
#endif
    gSynth = std::make_unique<Synth>();
    static App app;
    gApp = &app;
    app.opt = opt;
    if (!app.init()) {
        TraceLog(LOG_ERROR, "Ekran karti OpenGL 3.3 desteklemiyor ya da surucu eski.");
        CloseWindow();
        return 2;
    }
    if (capture) {
        int rc = captureMain(app);
        CloseWindow();
        return rc;
    }
    if (!opt.mute) {
        InitAudioDevice();
        if (IsAudioDeviceReady()) {
            SetAudioStreamBufferSizeDefault(1024);
            app.stream = LoadAudioStream(Synth::SR, 32, 2);
            SetAudioStreamCallback(app.stream, audioCb);
            PlayAudioStream(app.stream);
            app.audio = true;
        }
    }
    HideCursor();
#if defined(PLATFORM_WEB)
    emscripten_set_main_loop([]() {
        int w = EM_ASM_INT({ return Math.round(innerWidth * Math.min(devicePixelRatio || 1, 1.5)); });
        int h = EM_ASM_INT({ return Math.round(innerHeight * Math.min(devicePixelRatio || 1, 1.5)); });
        if (w != GetScreenWidth() || h != GetScreenHeight()) SetWindowSize(w, h);
        gApp->frame(clampf(GetFrameTime(), 0.001f, 0.05f));
        gApp->quit = false;
    }, 0, 0);
#else
    std::vector<float> dump(735 * 2);
    while (!WindowShouldClose() && !app.quit) {
        app.frame(clampf(GetFrameTime(), 0.0005f, 0.05f));
        if (!app.audio) gSynth->render(dump.data(), 735);  // ses aygıtı yoksa vuruş sayacı yine ilerlesin
    }
    if (app.audio) { StopAudioStream(app.stream); UnloadAudioStream(app.stream); CloseAudioDevice(); }
    CloseWindow();
#endif
    return 0;
}

#if defined(PLATFORM_WEB)
extern "C" EMSCRIPTEN_KEEPALIVE void hipernova_start() { run(0, nullptr); }
#else
int main(int argc, char** argv) { return run(argc, argv); }
#endif
