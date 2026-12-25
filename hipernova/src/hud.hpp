// Ekran üstü arayüz: skor, kombo, göstergeler, uçan yazılar, menü ve oyun sonu.
#pragma once
#include <string>
#include <vector>
#include "game.hpp"
#include "render.hpp"

struct Profile {  // kalıcı kayıt
    double best = 0, xp = 0;
    int skin = 0, runs = 0, music = 8, sfx = 9, bestZone = 0;
    float quality = 1.0f;
    int level() const;
    float levelProgress() const;
    static double need(int level);  // bu seviyeye ulaşmak için toplam xp
};

class Hud {
public:
    void init(const unsigned char* bold, int boldN, const unsigned char* title, int titleN);
    void resize(int w, int h);
    void reset();
    void onEvents(const Game& g, const Renderer& r);
    void update(float dt);

    void play(const Game& g, const Renderer& r, bool showHints, bool touch);
    void menu(const Profile& pr, float t, bool touch);
    void pause(const Profile& pr);
    void over(const Game& g, const Profile& before, const Profile& after, float t, bool record, bool touch);
    float countT = 0;  // oyun sonu sayacı ilerlemesi (ses tıkırtısı için)

private:
    struct Pop { std::string s; float x, y, vx, vy, t, life, size; V3 c; bool big; };
    void text(const std::string& s, float x, float y, float size, V3 c, float a = 1, float align = 0.5f, bool title = false, float rot = 0, float spacing = 0);
    float width(const std::string& s, float size, bool title, float spacing = 0);
    void bar(float x, float y, float w, float h, float v, V3 c, float a = 1);
    void slab(float x, float y, float w, float h, float skew, V3 c, float a);
    void heart(float x, float y, float s, V3 c, float a);
    void pop(const std::string& s, float x, float y, float size, V3 c, float life = 0.8f, bool big = false);

    Font bold_{}, title_{};
    float W_ = 1920, H_ = 1080, k_ = 1;
    std::vector<Pop> pops_;
    float t_ = 0, comboBump_ = 0, scoreBump_ = 0, shownScore_ = 0, hitT_ = 0, hyperT_ = 0, zoneT_ = 9, bossT_ = 9, denyT_ = 0, tierHue_ = 0;
    std::string zoneMsg_, zoneSub_;
    V3 zoneCol_{1, 1, 1};
};

std::string dots(double v);  // 1234567 -> 1.234.567
extern const char* const kUpName[UP_COUNT];
extern const char* const kUpDesc[UP_COUNT];
