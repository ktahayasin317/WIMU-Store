// Dünyanın çizimi: yol, gemi, engeller, gökyüzü, parçacıklar, kamera ve son işlem.
#pragma once
#include <map>
#include "game.hpp"
#include "gfx.hpp"

struct Palette {
    V3 fog, skyA, skyB, cloudA, cloudB, neonA, neonB, sun;
    int obj;
    float fogK;
};
const Palette& palette(int zone);

struct Skin { const char* name; V3 body, accent, trail; int level; };
extern const Skin kSkins[];
extern const int kSkinCount;

enum class CamMode { Chase, Menu, Dead };

struct View {
    CamMode cam = CamMode::Chase;
    float beat = 0;      // müzik vuruşu (sürekli artan)
    int skin = 0;
    bool hideShip = false;
};

class Renderer {
public:
    bool init();
    void resize(int w, int h, float scale);
    void reset(const Game& g);
    // Olayları parçacık/sarsıntı/parlamaya çevirir ve animasyonları ilerletir.
    void update(const Game& g, float realDt, const View& v);
    void draw(const Game& g, const View& v, unsigned uiTex);  // ekrana (veya hedefe) yazar
    bool project(V3 rel, float& x, float& y) const;           // 0..1 ekran konumu
    V3 rel(const Game& g, double s, float x, float h) const { return g.track.point(s, x, h) - org_; }
    float fov() const { return fov_; }
    float scale() const { return scale_; }
    unsigned outFbo = 0;  // 0 = pencere
    int particleCount() const { return int(parts_.size()); }

private:
    struct Part { V3 p, v; float t, life, size, stretch, drag; V3 c; float a; };
    struct Shard { V3 p, v, ax, col; float ang, spin, t, life, size; };
    struct Ring { V3 p, r, u; float t, life, r0, r1; V3 c; float a; bool ship; };
    struct Chunk { D3 org; unsigned vaoT, vboT, vaoH, vboH; int nT, nH; };

    void events(const Game& g, const View& v);
    void burst(V3 p, V3 vel, int n, float speed, V3 col, float size, float life, float up = 0);
    void shatter(V3 p, V3 vel, V3 col, int n, float size, float spread);
    void ring(V3 p, V3 n, float r0, float r1, float life, V3 col, float a, bool ship = false);
    void shock(V3 p, float strength);
    void part(V3 p, V3 v, float life, float size, V3 c, float a, float stretch = 1, float drag = 1.5f);
    void camera(const Game& g, float dt, const View& v);
    void buildMeshes();
    Chunk buildChunk(const Game& g, int idx);
    void freeChunk(Chunk& c);

    void scene(const Game& g, const View& v);
    void addShip(const Game& g, const View& v);
    void addEntities(const Game& g);
    void addBoss(const Game& g);
    void addScenery(const Game& g, bool open);
    void put(InstBatch& b, const Xf& m, V3 col, float e, float kind, V3 par = {});
    void putRef(const Game& g, double s, InstBatch& b, const Xf& m, V3 col, float e, float kind, V3 par = {});
    Xf frameXf(const Game& g, double s, float x, float h) const;
    void common(Program& p);

    Program obj_, road_, neb_, sky_, part_p_, rib_, down_, up_, comp_, final_;
    InstBatch box_, crystal_, gem_, sphere_, torus_, thin_, shard_, body_, wing_, drone_, heart_, arch_[4], glow_, boxGlow_, torusGlow_, sphereGlow_;
    PartBatch partB_;
    RibbonBatch ribB_;
    FullQuad quad_;
    Target hdr_, nebT_, ldr_, bloom_[6];
    int w_ = 0, h_ = 0;
    float scale_ = 1;

    std::map<int, Chunk> chunks_;
    std::vector<Part> parts_;
    std::vector<PartInst> pinst_;
    std::vector<Shard> shards_;
    std::vector<Ring> rings_;
    std::vector<D3> trail_[2];
    std::vector<std::pair<double, float>> pulses_[1];
    struct Pulse { double s; float x, r, a; } pulse_[4] = {};
    int pulseI_ = 0;
    struct Shock { V3 p; float r, a; } shock_[3] = {};
    int shockI_ = 0;

    D3 org_, camPos_;
    V3 cam_, camVel_;
    Matrix view_, proj_, vp_;
    V3 cR_, cU_, cF_;
    float fov_ = 75, aspect_ = 1.777f;
    float trauma_ = 0, kick_ = 0, flash_ = 0, glitch_ = 0, desat_ = 0, chroma_ = 0, warp_ = 0, camBack_ = 0;
    V3 flashCol_{1, 1, 1};
    V3 sunDir_{0, 0.1f, 1}, sunR_{-1, 0, 0}, sunU_{0, 1, 0};
    Palette cur_;
    int objKind_ = 0;
    float objA_ = 1;
    float t_ = 0, hyp_ = 0, wingSweep_ = 0, bank_ = 0, pitchV_ = 0, yawV_ = 0, menuA_ = 0, intro_ = 0, beatP_ = 0, dust_ = 0, thrust_ = 0;
    float deadA_ = 0, shipFlash_ = 0;
    Rng rng_{77};
};
