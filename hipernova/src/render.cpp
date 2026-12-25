#include "render.hpp"
#include "shaders.hpp"

static constexpr float W = Track::HALF_W;

static const Palette kPal[5] = {
    // sis, gökA, gökB, bulutA, bulutB, neonA, neonB, güneş
    {{0.050f, 0.012f, 0.110f}, {0.020f, 0.006f, 0.060f}, {0.090f, 0.012f, 0.130f}, {0.50f, 0.05f, 0.42f}, {0.05f, 0.16f, 0.55f}, {0.05f, 0.85f, 1.00f}, {1.00f, 0.10f, 0.65f}, {1.00f, 0.42f, 0.55f}, 0, 0.0026f},
    {{0.008f, 0.028f, 0.046f}, {0.003f, 0.014f, 0.026f}, {0.020f, 0.014f, 0.070f}, {0.01f, 0.22f, 0.20f}, {0.22f, 0.05f, 0.44f}, {0.10f, 1.00f, 0.62f}, {0.62f, 0.22f, 1.00f}, {0.55f, 0.85f, 1.00f}, 1, 0.0028f},
    {{0.120f, 0.030f, 0.010f}, {0.050f, 0.010f, 0.012f}, {0.150f, 0.040f, 0.010f}, {0.75f, 0.20f, 0.04f}, {0.42f, 0.03f, 0.12f}, {1.00f, 0.58f, 0.10f}, {0.15f, 0.75f, 1.00f}, {1.00f, 0.60f, 0.25f}, 2, 0.0025f},
    {{0.020f, 0.055f, 0.120f}, {0.008f, 0.024f, 0.070f}, {0.030f, 0.090f, 0.170f}, {0.08f, 0.36f, 0.62f}, {0.10f, 0.12f, 0.50f}, {0.50f, 0.90f, 1.00f}, {0.35f, 0.45f, 1.00f}, {0.70f, 0.88f, 1.00f}, 3, 0.0027f},
    {{0.018f, 0.008f, 0.016f}, {0.006f, 0.003f, 0.008f}, {0.030f, 0.010f, 0.020f}, {0.28f, 0.07f, 0.05f}, {0.10f, 0.03f, 0.18f}, {1.00f, 0.86f, 0.72f}, {1.00f, 0.32f, 0.10f}, {1.00f, 0.62f, 0.36f}, 4, 0.0023f},
};
const Palette& palette(int z) { return kPal[((z % 5) + 5) % 5]; }

const Skin kSkins[] = {
    {"KIVILCIM", {0.85f, 0.10f, 0.30f}, {0.10f, 0.85f, 1.00f}, {0.15f, 0.75f, 1.00f}, 1},
    {"ZEHİR", {0.10f, 0.45f, 0.16f}, {0.55f, 1.00f, 0.10f}, {0.45f, 1.00f, 0.15f}, 2},
    {"GECE", {0.10f, 0.08f, 0.24f}, {0.70f, 0.25f, 1.00f}, {0.65f, 0.25f, 1.00f}, 4},
    {"LAV", {0.16f, 0.05f, 0.04f}, {1.00f, 0.35f, 0.05f}, {1.00f, 0.38f, 0.08f}, 6},
    {"BUZUL", {0.70f, 0.85f, 1.00f}, {0.40f, 0.80f, 1.00f}, {0.50f, 0.85f, 1.00f}, 9},
    {"ALTIN", {1.00f, 0.66f, 0.16f}, {1.00f, 0.85f, 0.30f}, {1.00f, 0.75f, 0.25f}, 12},
    {"HAYALET", {0.03f, 0.03f, 0.04f}, {1.00f, 1.00f, 1.00f}, {0.90f, 0.95f, 1.00f}, 16},
};
const int kSkinCount = int(sizeof(kSkins) / sizeof(kSkins[0]));

static const V3 kDanger{1.0f, 0.10f, 0.07f};
static const V3 kGold{1.0f, 0.70f, 0.16f};
static const V3 kCrystal[3] = {{0.18f, 0.85f, 1.0f}, {0.95f, 0.30f, 1.0f}, {0.30f, 1.0f, 0.62f}};
static V3 hue(float h) {
    h = (h - std::floor(h)) * 6;
    auto c = [&](float k) { return sat(std::fabs(std::fmod(h + k, 6.0f) - 3) - 1); };
    return {c(0), c(4), c(2)};
}
static const V3 kUpCol[UP_COUNT] = {{0.2f, 0.7f, 1}, {0.4f, 1, 0.4f}, {1, 0.3f, 0.45f}, {1, 0.55f, 0.1f}, {0.8f, 0.3f, 1}, {1, 0.8f, 0.2f}, {0.2f, 1, 0.9f}, {0.9f, 0.9f, 1}};

// ---------------------------------------------------------------- ağlar

static std::vector<V3> ngon(int n, float rx, float ry, float z, float rot = 0, V3 c = {}) {
    std::vector<V3> o;
    for (int i = 0; i < n; i++) {
        float a = TAU * i / n + rot;
        o.push_back({c.x + std::cos(a) * rx, c.y + std::sin(a) * ry, z});
    }
    return o;
}

static MeshB archMesh(int n, float rot) {  // yarıçapı 1 olan çokgen kapı
    MeshB m;
    const float in = 0.955f, d = 0.045f;
    for (int i = 0; i < n; i++) {
        float a0 = TAU * i / n + rot, a1 = TAU * (i + 1) / n + rot;
        V3 p0{std::cos(a0), std::sin(a0), 0}, p1{std::cos(a1), std::sin(a1), 0};
        V3 z{0, 0, d};
        m.quad(p0 + z, p1 + z, p1 * in + z, p0 * in + z);
        m.quad(p0 - z, p0 * in - z, p1 * in - z, p1 - z);
        m.quad(p0 * in + z, p1 * in + z, p1 * in - z, p0 * in - z);
        m.quad(p0 + z, p0 - z, p1 - z, p1 + z);
    }
    return m;
}

static MeshB torusMesh(int n, int k, float R, float r) {
    MeshB m;
    auto P = [&](int i, int j, V3& no) {
        float a = TAU * i / n, b = TAU * j / k;
        no = {std::cos(a) * std::cos(b), std::sin(a) * std::cos(b), std::sin(b)};
        return V3{std::cos(a) * (R + r * std::cos(b)), std::sin(a) * (R + r * std::cos(b)), r * std::sin(b)};
    };
    for (int i = 0; i < n; i++)
        for (int j = 0; j < k; j++) {
            V3 a, b, c, d;
            V3 A = P(i, j, a), B = P(i + 1, j, b), C = P(i + 1, j + 1, c), D = P(i, j + 1, d);
            m.smoothQuad(A, B, C, D, a, b, c, d, 3);
        }
    return m;
}

static MeshB sphereMesh(int n) {
    MeshB m;
    auto P = [&](int i, int j) {
        float a = TAU * i / (n * 2), b = PIf * j / n;
        return V3{std::cos(a) * std::sin(b), std::cos(b), std::sin(a) * std::sin(b)};
    };
    for (int i = 0; i < n * 2; i++)
        for (int j = 0; j < n; j++) {
            V3 A = P(i, j), B = P(i + 1, j), C = P(i + 1, j + 1), D = P(i, j + 1);
            m.smoothQuad(A, B, C, D, A, B, C, D, 0);
        }
    return m;
}

void Renderer::buildMeshes() {
    MeshB m;
    m.box({}, {0.5f, 0.5f, 0.5f});
    box_.init(m);
    boxGlow_.init(m);
    thin_.init(m);

    // kristal: altıgen gövde, sivri uçlar (yükseklik -1..1)
    m = {};
    {
        auto a = ngon(6, 0.62f, 0.62f, 0), b = ngon(6, 0.78f, 0.78f, 0, 0.3f);
        std::vector<V3> lo, hi;
        for (int i = 0; i < 6; i++) { lo.push_back({a[i].x, -0.55f, a[i].y}); hi.push_back({b[i].x, 0.35f, b[i].y}); }
        for (int i = 0; i < 6; i++) {
            int j = (i + 1) % 6;
            m.tri(lo[i], lo[j], hi[i]);
            m.tri(lo[j], hi[j], hi[i]);
            m.tri(hi[i], hi[j], {0.08f, 1.0f, 0.05f});
            m.tri(lo[j], lo[i], {0, -1.0f, 0});
        }
    }
    crystal_.init(m);

    // orb: sekizyüzlü
    m = {};
    for (int i = 0; i < 4; i++) {
        float a = TAU * i / 4, b = TAU * (i + 1) / 4;
        V3 p{std::cos(a) * 0.72f, 0, std::sin(a) * 0.72f}, q{std::cos(b) * 0.72f, 0, std::sin(b) * 0.72f};
        m.tri(p, q, {0, 1, 0});
        m.tri(q, p, {0, -1, 0});
    }
    gem_.init(m);
    glow_.init(m);

    sphere_.init(sphereMesh(14));
    sphereGlow_.init(sphereMesh(10));
    torus_.init(torusMesh(40, 8, 1, 0.075f));
    torusGlow_.init(torusMesh(40, 6, 1, 0.05f));

    m = {};
    {
        V3 a{0, 1, 0}, b{-0.8f, -0.5f, 0.3f}, c{0.7f, -0.6f, 0.4f}, d{0.1f, -0.3f, -0.9f};
        m.tri(a, b, c); m.tri(a, c, d); m.tri(a, d, b); m.tri(b, d, c);
    }
    shard_.init(m);

    // ---- gemi gövdesi (x sağ, y yukarı, z ileri) ----
    m = {};
    {
        auto sec = [](float z, float w, float top, float bot, float sh) {
            return std::vector<V3>{{0, top, z}, {w * 0.55f, top * 0.72f, z}, {w, sh, z}, {w * 0.7f, -bot * 0.7f, z}, {0, -bot, z}, {-w * 0.7f, -bot * 0.7f, z}, {-w, sh, z}, {-w * 0.55f, top * 0.72f, z}};
        };
        m.loft({sec(2.35f, 0.03f, 0.02f, 0.03f, 0), sec(1.55f, 0.20f, 0.12f, 0.10f, 0), sec(0.6f, 0.40f, 0.26f, 0.17f, 0.02f), sec(-0.4f, 0.52f, 0.32f, 0.22f, 0.04f), sec(-1.2f, 0.44f, 0.26f, 0.2f, 0.03f), sec(-1.5f, 0.3f, 0.17f, 0.14f, 0.02f)}, 0);
        // kokpit camı
        auto cn = [](float z, float w, float y, float h) { return std::vector<V3>{{-w, y, z}, {-w * 0.55f, y + h * 0.8f, z}, {0, y + h, z}, {w * 0.55f, y + h * 0.8f, z}, {w, y, z}}; };
        m.loft({cn(1.25f, 0.04f, 0.13f, 0.03f), cn(0.75f, 0.17f, 0.2f, 0.14f), cn(0.15f, 0.21f, 0.25f, 0.2f), cn(-0.45f, 0.13f, 0.29f, 0.1f)}, 4);
        // omurga çizgisi + burun şeritleri
        m.box({0, 0.36f, -0.95f}, {0.05f, 0.09f, 0.5f}, 2);
        m.box({0, 0.46f, -1.0f}, {0.022f, 0.02f, 0.42f}, 3);
        for (float s : {-1.0f, 1.0f}) {
            m.box({s * 0.33f, 0.07f, 1.05f}, {0.018f, 0.018f, 0.5f}, 3);
            // motorlar
            V3 c{s * 0.42f, 0.02f, 0};
            m.loft({ngon(10, 0.15f, 0.15f, -0.35f, 0, c), ngon(10, 0.22f, 0.22f, -0.7f, 0, c), ngon(10, 0.23f, 0.23f, -1.45f, 0, c), ngon(10, 0.18f, 0.18f, -1.75f, 0, c)}, 1, true, false);
            m.loft({ngon(10, 0.235f, 0.235f, -1.18f, 0, c), ngon(10, 0.235f, 0.235f, -1.26f, 0, c)}, 3, false, false);
            m.loft({ngon(10, 0.17f, 0.17f, -1.70f, 0, c), ngon(10, 0.05f, 0.05f, -1.68f, 0, c)}, 3, false, true);
            // kuyruk yüzgeci
            V3 a{s * 0.42f, 0.2f, -0.85f}, b{s * 0.42f, 0.2f, -1.55f}, e{s * 0.78f, 0.85f, -1.75f}, f{s * 0.74f, 0.82f, -1.45f};
            V3 th{0.035f, 0, 0};
            m.quad(a - th, b - th, e - th * 0.4f, f - th * 0.4f, 1);
            m.quad(a + th, f + th * 0.4f, e + th * 0.4f, b + th, 1);
            m.quad(f - th, e - th, e + th, f + th, 3);
        }
    }
    body_.init(m);

    // kanat (menteşe orijinde, +x'e doğru)
    m = {};
    {
        V3 rf{0, 0.05f, 0.62f}, rb{0, 0.05f, -0.62f}, tf{1.55f, -0.10f, -0.55f}, tb{1.55f, -0.10f, -0.98f};
        V3 u{0, 0.055f, 0}, v{0, 0.018f, 0};
        m.quad(rf + u, tf + v, tb + v, rb + u, 0);
        m.quad(rf - u, rb - u, tb - v, tf - v, 1);
        m.quad(rf - u, tf - v, tf + v, rf + u, 3);
        m.quad(rb + u, tb + v, tb - v, rb - u, 3);
        m.quad(rb + u + V3{0.15f, 0.012f, 0.02f}, rb + u + V3{0.15f, 0.012f, 0.09f}, tb + v + V3{-0.1f, 0.012f, 0.09f}, tb + v + V3{-0.1f, 0.012f, 0.02f}, 3);
        // uç kanatçık
        m.quad(tf + V3{0, 0.3f, -0.35f}, tb + V3{0, 0.3f, -0.12f}, tb + V3{0.03f, -0.2f, 0}, tf + V3{0.03f, -0.2f, 0}, 0);
        m.box({1.57f, 0.02f, -0.98f}, {0.03f, 0.27f, 0.035f}, 3);
        m.quad(V3{0.35f, 0.095f, 0.02f}, V3{1.2f, 0.0f, -0.56f}, V3{1.2f, 0.0f, -0.66f}, V3{0.35f, 0.095f, -0.14f}, 3);
    }
    wing_.init(m);

    // dron
    m = {};
    {
        std::vector<V3> k = {{0, 0, 1.1f}, {0.75f, 0.1f, 0}, {0, 0.55f, -0.2f}, {-0.75f, 0.1f, 0}, {0, -0.45f, 0}, {0, 0, -0.9f}};
        for (int i = 0; i < 4; i++) {
            int a = 1 + i, b = 1 + (i + 1) % 4;
            m.tri(k[0], k[a], k[b]);
            m.tri(k[5], k[b], k[a]);
        }
    }
    drone_.init(m);

    // kalp
    m = {};
    {
        std::vector<V3> o;
        for (int i = 0; i < 24; i++) {
            float t = TAU * i / 24;
            o.push_back({0.062f * 16 * std::pow(std::sin(t), 3.0f), 0.062f * (13 * std::cos(t) - 5 * std::cos(2 * t) - 2 * std::cos(3 * t) - std::cos(4 * t)), 0});
        }
        for (int i = 0; i < 24; i++) {
            V3 a = o[i], b = o[(i + 1) % 24];
            m.tri({0, 0.05f, 0.42f}, b, a, 0, true, false, false);
            m.tri({0, 0.05f, -0.42f}, a, b, 0, true, false, false);
        }
    }
    heart_.init(m);

    arch_[0].init(archMesh(4, PIf / 4));
    arch_[1].init(archMesh(6, 0));
    arch_[2].init(archMesh(32, 0));
    arch_[3].init(archMesh(3, PIf / 2));
}

// ---------------------------------------------------------------- yol parçaları

struct RoadV { V3 p, n; float u, s, solid; };
static constexpr int CH = 32;  // parça başına örnek

static unsigned roadVao(const std::vector<RoadV>& v, unsigned& vbo) {
    unsigned vao = rlLoadVertexArray();
    rlEnableVertexArray(vao);
    vbo = rlLoadVertexBuffer(v.data(), int(v.size() * sizeof(RoadV)), false);
    rlSetVertexAttribute(0, 3, RL_FLOAT, false, sizeof(RoadV), 0);
    rlSetVertexAttribute(1, 3, RL_FLOAT, false, sizeof(RoadV), 12);
    rlSetVertexAttribute(2, 2, RL_FLOAT, false, sizeof(RoadV), 24);
    rlSetVertexAttribute(3, 1, RL_FLOAT, false, sizeof(RoadV), 32);
    for (int i = 0; i < 4; i++) rlEnableVertexAttribute(i);
    rlDisableVertexArray();
    return vao;
}

Renderer::Chunk Renderer::buildChunk(const Game& g, int idx) {
    Chunk c{};
    double s0 = idx * CH * Track::DS;
    c.org = g.track.at(s0).p;
    std::vector<RoadV> top, hull;
    // Kesit: {x, h, normal x, normal h, u}. u<50: ışıklı ray, u>90: alt yüzey
    struct P { float x, h, nx, nh, u; };
    auto strip = [&](std::vector<RoadV>& out, P a, P b, int i) {
        double sa = s0 + i * Track::DS, sb = sa + Track::DS;
        Frame A = g.track.at(sa), B = g.track.at(sb);
        // Boşluk kenarı örnek aralığından bağımsız keskin olsun: işaretli mesafe yerine 0/1 ara değer.
        float ga = g.track.solid(sa) ? 1.0f : 0.0f, gb = g.track.solid(sb) ? 1.0f : 0.0f;
        auto V = [&](const Frame& f, P p, double s, float sol) {
            D3 q = f.p + f.r * p.x + f.u * p.h;
            return RoadV{q - c.org, f.r * p.nx + f.u * p.nh, p.u, float(s), sol};
        };
        RoadV v0 = V(A, a, sa, ga), v1 = V(A, b, sa, ga), v2 = V(B, b, sb, gb), v3 = V(B, a, sb, gb);
        for (const RoadV& v : {v0, v1, v2, v0, v2, v3}) out.push_back(v);
    };
    for (int i = 0; i < CH; i++) {
        strip(top, {-W, 0, 0, 1, -W}, {0, 0, 0, 1, 0}, i);
        strip(top, {0, 0, 0, 1, 0}, {W, 0, 0, 1, W}, i);
        for (float k : {-1.0f, 1.0f}) {
            strip(hull, {k * W, 0, -k, 0, 1}, {k * W, 0.42f, -k, 0, 1}, i);
            strip(hull, {k * W, 0.42f, 0, 1, 1}, {k * (W + 0.35f), 0.42f, 0, 1, 1}, i);
            strip(hull, {k * (W + 0.35f), 0.42f, k, 0, 60}, {k * (W + 0.7f), -0.55f, k, 0, 60}, i);
        }
        strip(hull, {-(W + 0.7f), -0.55f, 0, -1, 100}, {W + 0.7f, -0.55f, 0, -1, 100}, i);
    }
    c.vaoT = roadVao(top, c.vboT);
    c.vaoH = roadVao(hull, c.vboH);
    c.nT = int(top.size());
    c.nH = int(hull.size());
    return c;
}
void Renderer::freeChunk(Chunk& c) {
    rlUnloadVertexArray(c.vaoT);
    rlUnloadVertexArray(c.vaoH);
    rlUnloadVertexBuffer(c.vboT);
    rlUnloadVertexBuffer(c.vboH);
}

// ---------------------------------------------------------------- kurulum

bool Renderer::init() {
    using namespace glsl;
    bool ok = obj_.load("nesne", OBJ_VS, OBJ_FS) & road_.load("yol", ROAD_VS, ROAD_FS) & neb_.load("bulutsu", QUAD_VS, NEB_FS) &
              sky_.load("gok", QUAD_VS, SKY_FS) & part_p_.load("parcacik", PART_VS, PART_FS) & rib_.load("serit", RIB_VS, RIB_FS) &
              down_.load("kucult", QUAD_VS, DOWN_FS) & up_.load("buyut", QUAD_VS, UP_FS) & comp_.load("birlestir", QUAD_VS, COMP_FS) & final_.load("son", QUAD_VS, FINAL_FS);
    if (!ok) return false;
    buildMeshes();
    partB_.init(9000);
    ribB_.init(30000);
    quad_.init();
    cur_ = kPal[0];
    parts_.reserve(9000);
    return true;
}

void Renderer::resize(int w, int h, float scale) {
    w_ = w;
    h_ = h;
    scale_ = scale;
    aspect_ = float(w) / std::max(1, h);
    int sw = std::max(2, int(w * scale)), sh = std::max(2, int(h * scale));
    bool ok = hdr_.create(sw, sh, true, true);
    if (!ok) hdr_.create(sw, sh, false, true);  // yarım kayan nokta yoksa 8 bit
    nebT_.create(std::max(64, sw / 5), std::max(36, sh / 5), ok, false);
    ldr_.create(sw, sh, false, false);
    int bw = sw / 2, bh = sh / 2;
    for (auto& b : bloom_) {
        b.create(std::max(2, bw), std::max(2, bh), ok, false);
        bw /= 2;
        bh /= 2;
    }
}

void Renderer::reset(const Game& g) {
    for (auto& c : chunks_) freeChunk(c.second);
    chunks_.clear();
    parts_.clear();
    shards_.clear();
    rings_.clear();
    trail_[0].clear();
    trail_[1].clear();
    for (auto& p : pulse_) p.a = 0;
    for (auto& s : shock_) s.a = 0;
    trauma_ = kick_ = flash_ = glitch_ = desat_ = 0;
    org_ = g.track.point(g.p.s, 0, 0);
    camPos_ = org_;
    cur_ = kPal[g.zone % 5];
    objKind_ = cur_.obj;
    objA_ = 1;
    intro_ = 1;
    deadA_ = 0;
    shipFlash_ = 0;
    Frame f = g.track.at(g.p.s + 200);
    sunDir_ = normalize(f.f + f.u * 0.13f);
}

// ---------------------------------------------------------------- efekt üretimi

void Renderer::part(V3 p, V3 v, float life, float size, V3 c, float a, float stretch, float drag) {
    if (parts_.size() >= 8900) return;
    parts_.push_back({p, v, 0, life, size, stretch, drag, c, a});
}
static V3 randDir(Rng& r) {
    float z = r.sym(1), a = r.range(0, TAU), k = std::sqrt(std::max(0.0f, 1 - z * z));
    return {std::cos(a) * k, std::sin(a) * k, z};
}
void Renderer::burst(V3 p, V3 vel, int n, float sp, V3 c, float size, float life, float) {
    for (int i = 0; i < n; i++) {
        V3 d = randDir(rng_);
        float k = 0.25f + rng_.f() * rng_.f() * 1.2f;
        part(p + d * 0.3f, vel + d * (sp * k), life * rng_.range(0.4f, 1.1f), size * rng_.range(0.5f, 1.3f), lerp(c, {1, 1, 1}, rng_.f() * 0.4f), 1.0f, 1, 2.2f);
    }
}
void Renderer::shatter(V3 p, V3 vel, V3 c, int n, float size, float spread) {
    for (int i = 0; i < n && shards_.size() < 700; i++) {
        V3 d = randDir(rng_);
        shards_.push_back({p + d * (size * 2), vel * rng_.range(0.75f, 1.12f) + d * (spread * rng_.range(0.3f, 1.2f)), randDir(rng_), c, rng_.range(0, TAU), rng_.sym(14), 0, rng_.range(0.7f, 1.7f), size * rng_.range(0.35f, 1.25f)});
    }
}
void Renderer::ring(V3 p, V3 n, float r0, float r1, float life, V3 c, float a, bool ship) {
    V3 t = std::fabs(n.y) < 0.9f ? V3{0, 1, 0} : V3{1, 0, 0};
    V3 r = normalize(cross(n, t));
    rings_.push_back({p, r, cross(n, r), 0, life, r0, r1, c, a, ship});
}
void Renderer::shock(V3 p, float a) {
    shock_[shockI_++ % 3] = {p, 0.02f, a};
}

void Renderer::events(const Game& g, const View& v) {
    Frame f = g.track.at(g.p.s);
    V3 vel = f.f * g.p.speed;
    const Skin& sk = kSkins[v.skin];
    for (const GEvent& e : g.events) {
        V3 p = rel(g, e.s, e.x, e.h);
        auto pulse = [&](float a) { pulse_[pulseI_++ % 4] = {e.s, e.x, 0, a}; };
        switch (e.type) {
            case Ev::Orb:
                burst(p, vel * 0.96f, 7, 9, kGold, 0.13f, 0.4f);
                ring(p, f.f, 0.3f, 1.25f, 0.24f, kGold, 0.5f, true);
                break;
            case Ev::Ring:
                ring(p, f.f, 2.4f, 6.5f, 0.5f, cur_.neonA, 1.4f, true);
                burst(p, vel * 0.9f, 40, 16, cur_.neonA, 0.16f, 0.6f);
                kick_ += 2.5f;
                break;
            case Ev::Smash: {
                V3 c = kCrystal[e.i % 3];
                shatter(p, vel * 0.86f, c, 26, 0.42f, 15);
                burst(p, vel * 0.8f, 70, 26, c, 0.2f, 0.8f);
                ring(p, f.f, 0.5f, 6, 0.4f, c, 1.6f);
                shock(p, 0.8f);
                pulse(0.8f);
                trauma_ += 0.22f;
                kick_ += 4;
                flash_ = std::max(flash_, 0.10f);
                flashCol_ = lerp(c, {1, 1, 1}, 0.5f);
                break;
            }
            case Ev::WallSmash:
                shatter(p, vel * 0.86f, kDanger, 30, 0.6f, 18);
                burst(p, vel * 0.8f, 80, 30, {1, 0.4f, 0.1f}, 0.24f, 0.9f);
                ring(p, f.f, 0.5f, 8, 0.45f, {1, 0.5f, 0.2f}, 1.6f);
                shock(p, 0.9f);
                trauma_ += 0.28f;
                break;
            case Ev::DroneKill:
                shatter(p, vel * 0.9f, {1, 0.5f, 0.15f}, 20, 0.35f, 20);
                burst(p, vel * 0.9f, 110, 30, {1, 0.5f, 0.12f}, 0.28f, 0.9f);
                burst(p, vel * 0.95f, 14, 6, {1, 0.75f, 0.35f}, 1.5f, 0.35f);
                ring(p, f.f, 0.5f, 8, 0.45f, {1, 0.6f, 0.2f}, 2);
                shock(p, 1.0f);
                trauma_ += 0.32f;
                kick_ += 4;
                break;
            case Ev::NearMiss:
                burst(p, vel * 0.75f, 34, 14, {1, 1, 1}, 0.11f, 0.45f);
                chroma_ = 1;
                kick_ += 3;
                break;
            case Ev::Hit:
                burst(p, vel * 0.7f, 140, 28, {1, 0.3f, 0.12f}, 0.24f, 1.0f);
                shatter(p, vel * 0.8f, {1, 0.2f, 0.15f}, 14, 0.25f, 14);
                shock(p, 1.8f);
                trauma_ += 0.85f;
                glitch_ = 1;
                flash_ = 0.45f;
                flashCol_ = {1, 0.12f, 0.1f};
                shipFlash_ = 1;
                break;
            case Ev::Jump:
                burst(p, vel * 0.8f, 26, 9, sk.trail, 0.14f, 0.4f);
                ring(p, f.u, 0.5f, 3.6f, 0.35f, sk.trail, 1.0f);
                break;
            case Ev::Land:
                if (e.v > 8) {
                    float k = sat(e.v / 28);
                    burst(p, vel * 0.85f, int(60 * k), 16 * k, cur_.neonA, 0.16f, 0.5f);
                    ring(p + f.u * 0.1f, f.u, 0.5f, 5 + 5 * k, 0.45f, cur_.neonA, 1.3f * k);
                    pulse(1.2f * k);
                    trauma_ += 0.28f * k;
                }
                break;
            case Ev::Dash:
                kick_ += 13;
                camBack_ += 2.6f;
                shock(p, 1.0f);
                ring(p - f.f, f.f, 0.6f, 4.8f, 0.4f, sk.trail, 1.8f);
                burst(p - f.f * 2, vel * 0.55f, 60, 14, sk.trail, 0.2f, 0.5f);
                trauma_ += 0.14f;
                break;
            case Ev::HyperStart:
                flash_ = 0.85f;
                flashCol_ = {1, 1, 1};
                shock(p, 2.4f);
                for (int i = 0; i < 4; i++) ring(p, f.f, 0.5f, 10 + i * 6.0f, 0.7f + i * 0.15f, hue(i * 0.25f), 2.4f, true);
                for (int i = 0; i < 160; i++) part(p, vel + randDir(rng_) * rng_.range(8, 45), rng_.range(0.5f, 1.4f), rng_.range(0.12f, 0.35f), hue(rng_.f()), 1.2f);
                pulse(3);
                trauma_ += 0.6f;
                kick_ += 18;
                break;
            case Ev::HyperEnd:
                ring(p, f.f, 1, 22, 0.8f, {1, 1, 1}, 1.6f);
                shock(p, 1.6f);
                pulse(2);
                break;
            case Ev::Boost:
                kick_ += 9;
                camBack_ += 1.6f;
                burst(p + f.u, vel * 0.6f, 40, 16, cur_.neonB, 0.18f, 0.5f);
                pulse(1.2f);
                break;
            case Ev::Launch:
                kick_ += 12;
                burst(p, vel * 0.7f, 110, 26, cur_.neonB, 0.22f, 0.9f);
                ring(p, f.u, 1, 12, 0.6f, cur_.neonB, 2);
                shock(p, 1.2f);
                trauma_ += 0.3f;
                break;
            case Ev::Heart:
                burst(p, vel, 60, 12, {1, 0.25f, 0.45f}, 0.2f, 0.8f);
                ring(p, f.f, 0.5f, 5, 0.5f, {1, 0.3f, 0.5f}, 2, true);
                break;
            case Ev::Tier:
                kick_ += 5;
                for (int i = 0; i < 50; i++) part(p, vel + randDir(rng_) * rng_.range(6, 24), rng_.range(0.4f, 0.9f), 0.16f, hue(e.i * 0.13f + rng_.f() * 0.12f), 1.2f);
                break;
            case Ev::BossHit:
                burst(p, vel, 10, 16, {1, 0.85f, 0.5f}, 0.3f, 0.35f);
                break;
            case Ev::BossShot: burst(p, vel, 40, 14, {1, 0.3f, 0.8f}, 0.35f, 0.4f); break;
            case Ev::BossIn: trauma_ += 0.7f; glitch_ = 0.6f; break;
            case Ev::BeamFire: trauma_ += 0.35f; break;
            case Ev::BossDie:
                flash_ = 0.95f;
                flashCol_ = {1, 0.95f, 0.9f};
                trauma_ += 1.2f;
                shock(p, 3.5f);
                shatter(p, vel * 0.97f, {1, 0.5f, 0.3f}, 130, 1.1f, 34);
                for (int i = 0; i < 700; i++) part(p + randDir(rng_) * 2, vel * 0.97f + randDir(rng_) * rng_.range(6, 75), rng_.range(0.7f, 2.6f), rng_.range(0.2f, 0.7f), hue(0.02f + rng_.f() * 0.14f), 1.4f);
                for (int i = 0; i < 6; i++) ring(p, i < 3 ? f.f : randDir(rng_), 1, 13 + i * 4.0f, 0.9f + i * 0.15f, hue(i * 0.17f), 1.5f, true);
                break;
            case Ev::Zone:
                flash_ = 1;
                flashCol_ = lerp(kUpCol[e.i], {1, 1, 1}, 0.6f);
                warp_ = 1;
                kick_ += 22;
                trauma_ += 0.5f;
                for (int i = 0; i < 200; i++) part(p, vel + randDir(rng_) * rng_.range(8, 50), rng_.range(0.5f, 1.6f), rng_.range(0.12f, 0.3f), kUpCol[e.i], 1.2f);
                break;
            case Ev::GameOver:
                shatter(p, vel * 0.5f, sk.body, 60, 0.35f, 24);
                shatter(p, vel * 0.5f, {0.8f, 0.85f, 1}, 30, 0.3f, 20);
                for (int i = 0; i < 420; i++) part(p, vel * 0.45f + randDir(rng_) * rng_.range(3, 50), rng_.range(0.6f, 2.4f), rng_.range(0.15f, 0.6f), lerp({1, 0.25f, 0.06f}, {1, 0.8f, 0.3f}, rng_.f()), 1.3f);
                for (int i = 0; i < 3; i++) ring(p, randDir(rng_), 1, 13, 1.1f, {1, 0.5f, 0.2f}, 1.6f);
                shock(p, 3);
                flash_ = 0.9f;
                flashCol_ = {1, 0.9f, 0.8f};
                trauma_ += 1.2f;
                break;
            default: break;
        }
    }
}

void Renderer::update(const Game& g, float realDt, const View& v) {
    realDt = std::min(realDt, 0.05f);
    float dt = realDt * g.timeScale * (g.stopT > 0 ? 0.05f : 1.0f);
    t_ += dt;
    // Dünya çapası gemiyi izler; parçacıklar yeni çapaya taşınır (uzun oyunda hassasiyet kaybolmaz).
    D3 no = g.track.point(g.p.s, 0, 0);
    V3 sh = org_ - no;
    org_ = no;
    for (auto& p : parts_) p.p += sh;
    for (auto& p : shards_) p.p += sh;
    for (auto& r : rings_) r.p += sh;
    for (auto& s : shock_) s.p += sh;

    beatP_ = std::exp(-(v.beat - std::floor(v.beat)) * 4.0f);
    hyp_ = damp(hyp_, g.hyper() ? 1.0f : 0.0f, 7, realDt);

    events(g, v);

    Frame f = g.track.at(g.p.s);
    V3 vel = f.f * g.p.speed;
    const Skin& sk = kSkins[v.skin];

    // --- palet geçişi ---
    const Palette& T = kPal[g.zone % 5];
    float k = 1 - std::exp(-2.2f * realDt);
    for (auto m : {&Palette::fog, &Palette::skyA, &Palette::skyB, &Palette::cloudA, &Palette::cloudB, &Palette::neonA, &Palette::neonB, &Palette::sun})
        cur_.*m = lerp(cur_.*m, T.*m, k);
    cur_.fogK = lerp(cur_.fogK, T.fogK, k);
    if (objKind_ != T.obj) {
        objA_ -= realDt * 2.5f;
        if (objA_ <= 0) { objA_ = 0; objKind_ = T.obj; }
    } else {
        objA_ = std::min(1.0f, objA_ + realDt * 1.2f);
    }

    // --- gemi animasyonu ---
    wingSweep_ = damp(wingSweep_, g.dashing() ? 1.0f : g.p.launched ? -0.45f : g.hyper() ? 0.55f : g.p.boostT > 0 ? 0.6f : 0.0f, g.dashing() ? 22 : 7, dt);
    bank_ = damp(bank_, g.p.vx * 0.024f, 13, dt);
    yawV_ = damp(yawV_, g.p.vx * 0.0085f, 13, dt);
    pitchV_ = damp(pitchV_, clampf(g.p.vh * 0.018f, -0.45f, 0.45f), 12, dt);
    thrust_ = damp(thrust_, g.over ? 0 : (g.dashing() ? 2.6f : g.hyper() ? 2.0f : g.p.boostT > 0 ? 1.7f : 1.0f), 12, dt);
    shipFlash_ = std::max(0.0f, shipFlash_ - realDt * 4);

    if (!g.over && !v.hideShip) {
        V3 c = rel(g, g.p.s, g.p.x, g.p.h + 0.62f);
        // motor izi
        for (int i = 0; i < 2; i++) {
            float sd = i ? 1.0f : -1.0f;
            Frame q = g.track.at(g.p.s - 1.5);
            float r = bank_ + g.p.spin;
            D3 w = q.p + q.r * (g.p.x + sd * 1.5f * std::cos(r)) + q.u * (g.p.h + 0.55f - sd * 1.5f * std::sin(r));
            if (dt > 0) trail_[i].push_back(w);
            while (trail_[i].size() > 46) trail_[i].erase(trail_[i].begin());
        }
        int n = g.dashing() || g.hyper() ? 5 : 2;
        for (int i = 0; i < n; i++) {
            V3 col = g.hyper() ? hue(t_ * 0.9f + i * 0.1f) : sk.trail;
            part(c - f.f * 1.9f + f.r * ((i & 1 ? 0.42f : -0.42f)) + randDir(rng_) * 0.12f, vel - f.f * rng_.range(18, 40) + randDir(rng_) * 2.5f, rng_.range(0.15f, 0.4f), rng_.range(0.07f, 0.16f), col, 0.8f);
        }
        if (g.p.grinding) {
            float sd = g.p.x > 0 ? 1.0f : -1.0f;
            for (int i = 0; i < 7; i++)
                part(rel(g, g.p.s - rng_.f() * 1.5, sd * (W - 0.1f), 0.4f), vel * rng_.range(0.4f, 0.8f) + f.u * rng_.range(3, 16) - f.r * (sd * rng_.range(2, 14)), rng_.range(0.2f, 0.6f), rng_.range(0.06f, 0.13f), {1, 0.75f, 0.3f}, 1.3f);
            trauma_ = std::max(trauma_, 0.22f);
        }
        // orblar mıknatısla çekilirken iz bırakır
        for (const auto& e : g.ents) {
            if (e.type == Ent::Orb && e.pull > 0) part(rel(g, e.s, e.x, e.h), vel * 0.9f, 0.25f, 0.16f, kGold, 0.7f);
            if (e.type == Ent::Plasma && rng_.chance(0.6f)) part(rel(g, e.s, e.x, e.h) + randDir(rng_) * 0.5f, vel * 0.5f + randDir(rng_) * 3, 0.4f, 0.35f, {1, 0.2f, 0.7f}, 0.7f);
        }
    } else {
        for (auto& t : trail_) if (!t.empty()) t.erase(t.begin());
    }
    for (const auto& b : g.bolts)
        if (b.t < 4) part(rel(g, b.s, b.x, b.h), vel * 0.75f, 0.22f, 0.2f, {1, 0.85f, 0.45f}, 0.9f);
    if (g.boss.active && g.boss.dying)
        for (int i = 0; i < 6; i++) burst(rel(g, g.boss.s, g.boss.x + rng_.sym(4), g.boss.h + rng_.sym(4)), vel, 12, 22, {1, 0.6f, 0.25f}, 0.5f, 0.6f);

    // --- ortam tozu: hız hissini veren çizgiler ---
    dust_ += g.p.speed * dt * 1.1f;
    while (dust_ > 1) {
        dust_ -= 1;
        float a = rng_.range(0, TAU), r = rng_.range(7, 34);
        double s = g.p.s + rng_.range(120, 210);
        float x = std::cos(a) * r, h = 4 + std::sin(a) * r;
        if (std::fabs(x) < W && h < 0.5f) h = rng_.range(5, 14);
        V3 col = rng_.chance(0.3f) ? lerp(cur_.neonB, {1, 1, 1}, 0.3f) : lerp(cur_.neonA, {1, 1, 1}, 0.6f);
        if (hyp_ > 0.5f) col = hue(rng_.f());
        part(rel(g, s, x, h), {}, 210 / std::max(20.0f, g.p.speed) + 0.4f, rng_.range(0.035f, 0.075f), col, rng_.range(0.4f, 1.0f), 1, 0);
    }

    for (size_t i = 0; i < parts_.size();) {
        Part& p = parts_[i];
        p.t += dt;
        if (p.t >= p.life) { p = parts_.back(); parts_.pop_back(); continue; }
        if (p.drag > 0) {
            // Sürtünme hareketli havaya göre: patlamalar oyuncuyla birlikte akar.
            V3 air = vel * 0.55f;
            p.v = air + (p.v - air) * std::exp(-p.drag * dt);
        }
        p.p += p.v * dt;
        i++;
    }
    for (size_t i = 0; i < shards_.size();) {
        Shard& s = shards_[i];
        s.t += dt;
        if (s.t >= s.life) { s = shards_.back(); shards_.pop_back(); continue; }
        s.v += f.u * (-26.0f * dt);
        s.p += s.v * dt;
        // yola çarpan parçalar seker
        float h = dot(s.p - rel(g, g.p.s + dot(s.p, f.f), 0, 0), f.u);
        float x = dot(s.p, f.r);
        if (h < 0.15f && h > -1.5f && std::fabs(x) < W) {
            float vn = dot(s.v, f.u);
            if (vn < 0) s.v += f.u * (-1.55f * vn);
        }
        s.ang += s.spin * dt;
        i++;
    }
    for (size_t i = 0; i < rings_.size();) {
        Ring& r = rings_[i];
        r.t += dt;
        if (r.ship) r.p += vel * dt;
        if (r.t >= r.life) { r = rings_.back(); rings_.pop_back(); continue; }
        i++;
    }
    for (auto& p : pulse_) { p.r += dt * 70; p.a *= std::exp(-3.2f * dt); if (p.a < 0.02f) p.a = 0; }
    for (auto& s : shock_) { s.r += realDt * 1.25f * (0.35f + 0.65f * g.timeScale); s.a *= std::exp(-3.4f * realDt); s.p += vel * dt * 0.9f; if (s.a < 0.02f) s.a = 0; }

    trauma_ = std::max(0.0f, std::min(trauma_, 1.3f) - realDt * 1.7f);
    kick_ = damp(kick_, 0, 3.6f, realDt);
    camBack_ = damp(camBack_, 0, 3.0f, realDt);
    flash_ = damp(flash_, 0, 6.5f, realDt);
    glitch_ = std::max(0.0f, glitch_ - realDt * 2.4f);
    chroma_ = damp(chroma_, 0, 4, realDt);
    warp_ = damp(warp_, 0, 1.0f, realDt);
    desat_ = damp(desat_, g.over ? 0.40f : 0.0f, 2.5f, realDt);
    intro_ = std::max(0.0f, intro_ - realDt * 0.75f);
    if (g.over) deadA_ += realDt; 
    menuA_ += realDt;

    camera(g, realDt, v);

    // --- gök cismi: yolun genel yönünü yavaşça izler, hep görünür kalır ---
    Frame far = g.track.at(g.p.s + 170);
    V3 want = normalize(f.f * 0.5f + far.f * 0.6f + f.u * 0.20f);
    if (v.cam == CamMode::Menu) want = normalize(cF_ + cU_ * 0.16f + cR_ * 0.30f);
    sunDir_ = normalize(lerp(sunDir_, want, 1 - std::exp(-(v.cam == CamMode::Menu ? 3.0f : 1.5f) * realDt)));
    sunR_ = normalize(cross(sunDir_, cU_));
    sunU_ = cross(sunR_, sunDir_);

    // --- yol parçaları ---
    double span = CH * Track::DS;
    int a = int(std::floor((g.p.s - 60) / span)), b = int(std::floor((g.p.s + Game::VIEW - span) / span));
    for (auto it = chunks_.begin(); it != chunks_.end();) {
        if (it->first < a || it->first > b + 2) { freeChunk(it->second); it = chunks_.erase(it); }
        else ++it;
    }
    int built = 0;
    for (int i = a; i <= b && built < 3 + int(chunks_.empty()) * 99; i++)
        if (!chunks_.count(i)) { chunks_[i] = buildChunk(g, i); if (chunks_.size() > 8) built++; }
}

// ---------------------------------------------------------------- kamera

void Renderer::camera(const Game& g, float dt, const View& v) {
    const Player& p = g.p;
    Frame f = g.track.at(p.s);
    V3 pos, look, up;
    float fov;
    float speedK = sat((p.speed - 60) / 130);
    if (v.cam == CamMode::Menu) {
        float a = menuA_ * 0.32f + 2.4f;
        V3 c = rel(g, p.s, p.x, p.h + 0.7f);
        float r = (6.6f + 0.9f * std::sin(menuA_ * 0.23f)) * (aspect_ < 1 ? 1.5f : 1.0f);
        pos = c + f.r * (std::cos(a) * r) + f.f * (std::sin(a) * r) + f.u * (1.6f + 0.8f * std::sin(menuA_ * 0.4f));
        // gemi ekranın sağında dursun, sol taraf başlığa kalsın
        V3 fw = normalize(c - pos), ri = normalize(cross(fw, f.u));
        look = c - ri * (aspect_ > 1.2f ? 1.75f : 0.0f) + f.u * (aspect_ > 1.2f ? 0.1f : -1.4f);
        up = f.u;
        fov = 52;
        fov_ = damp(fov_, fov, 5, dt);
    } else {
        float back = 8.4f + camBack_ + speedK * 1.4f + (p.launched ? 2.8f * sat(p.h / 5) : 0);
        Frame q = g.track.at(p.s - back);
        float cx = p.x * 0.74f, ch = 3.55f + p.h * 0.62f;
        pos = (q.p + q.r * cx + q.u * ch) - org_;
        look = rel(g, p.s + 15 + speedK * 8, p.x * 0.86f, 1.15f + p.h * 0.55f);
        up = normalize(lerp(q.u, f.u, 0.6f));
        fov = 74 + speedK * 22 + hyp_ * 7 + kick_ + warp_ * 14 + beatP_ * 0.7f;
        if (v.cam == CamMode::Dead) {
            float k = smooth(deadA_ / 2.5f);
            V3 c = rel(g, p.s, p.x, 1.5f);
            float a = 1.57f + deadA_ * 0.35f;
            V3 orb = c + f.r * (std::cos(a) * 13 * -1) - f.f * (std::sin(a) * 13) + f.u * 5.5f;
            pos = lerp(pos, orb, k);
            look = lerp(look, c, k);
            fov = lerp(fov, 66, k);
        }
        if (intro_ > 0 && v.cam == CamMode::Chase) {  // başlangıç süzülüşü
            float k = smooth(intro_);
            V3 c = rel(g, p.s, p.x, 0.9f);
            float a = -1.4f * k;
            V3 orb = c - f.f * (std::cos(a * 2) * 8) + f.r * (std::sin(a * 2) * 8) + f.u * (1.2f + 2.4f * (1 - k));
            pos = lerp(pos, orb, k);
            look = lerp(look, c, k);
        }
        fov_ = damp(fov_, std::min(fov, 128.0f), 11, dt);
        if (aspect_ < 1) fov = fov_ = std::min(fov_ * 1.0f, 118.0f);
    }
    V3 fw = normalize(look - pos);
    float tr = trauma_ * trauma_;
    auto ns = [&](float sd) { float t = t_ * 21 + sd; int i = int(std::floor(t)); return lerp(hashf(uint32_t(i + sd * 91)), hashf(uint32_t(i + 1 + sd * 91)), smooth(t - i)) * 2 - 1; };
    // t_ ağır çekimde yavaşladığı için sarsıntı gerçek zamanda ilerlesin
    float roll = v.cam == CamMode::Menu ? 0 : (p.vx * 0.0032f + ns(3) * tr * 0.10f);
    up = rotate(up, fw, roll);
    V3 r = normalize(cross(fw, up));
    V3 u = cross(r, fw);
    pos += r * (ns(1) * tr * 0.9f) + u * (ns(2) * tr * 0.9f);
    fw = normalize(fw + r * (ns(5) * tr * 0.045f) + u * (ns(6) * tr * 0.045f));
    r = normalize(cross(fw, up));
    u = cross(r, fw);
    cam_ = pos;
    cR_ = r; cU_ = u; cF_ = fw;
    camVel_ = f.f * (p.speed * (g.stopT > 0 ? 0.3f : 1.0f));
    view_ = MatrixLookAt(rv(pos), rv(pos + fw), rv(u));
    // Dikey ekranda yatay görüş açısını koru.
    float vf = fov_ * DEG2RAD * 0.5f;
    float hv = std::tan(vf);
    if (aspect_ > 1) hv = std::tan(std::atan(std::tan(vf * 1.18f) / 1.7778f));
    proj_ = MatrixPerspective(2 * std::atan(aspect_ > 1 ? hv * 1.0f : std::tan(vf)), aspect_, 0.25, 1500.0);
    vp_ = MatrixMultiply(view_, proj_);
}

bool Renderer::project(V3 p, float& x, float& y) const {
    V3 d = p - cam_;
    float z = dot(d, cF_);
    if (z < 0.5f) return false;
    x = 0.5f + 0.5f * dot(d, cR_) / z * proj_.m0;
    y = 0.5f - 0.5f * dot(d, cU_) / z * proj_.m5;
    return true;
}

// ---------------------------------------------------------------- sahne

Xf Renderer::frameXf(const Game& g, double s, float x, float h) const {
    Frame f = g.track.at(s);
    return {f.r, f.u, f.f, (f.p + f.r * x + f.u * h) - org_};
}
void Renderer::put(InstBatch& b, const Xf& m, V3 c, float e, float k, V3 par) { b.add(makeInst(m, c, e, k, par)); }

// Nesneyi ve parlak yoldaki yansımasını ekler.
void Renderer::putRef(const Game& g, double s, InstBatch& b, const Xf& m, V3 c, float e, float k, V3 par) {
    b.add(makeInst(m, c, e, k, par));
    double d = s - g.p.s;
    if (d < -12 || d > 150 || !g.track.solid(s)) return;
    Frame f = g.track.at(s);
    V3 o = f.p - org_;
    auto mir = [&](V3 a) { return a - f.u * (2 * dot(a, f.u)); };
    Xf q{mir(m.x), mir(m.y), mir(m.z), o + mir(m.p - o)};
    b.add(makeInst(q, c, e, k, par));
}

void Renderer::addShip(const Game& g, const View& v) {
    if (g.over || v.hideShip) return;
    const Player& p = g.p;
    if (p.invuln > 0 && !g.hyper() && std::fmod(p.invuln, 0.16f) < 0.06f) return;  // hasar sonrası yanıp sönme
    const Skin& sk = kSkins[v.skin];
    float bob = std::sin(t_ * 5.1f) * 0.05f;
    Xf m = frameXf(g, p.s, p.x, p.h + 0.66f + bob);
    m = m.yaw(yawV_).pitch(-pitchV_ - p.flip).roll(bank_ + p.spin);
    V3 acc = sk.accent;
    putRef(g, p.s, body_, m, sk.body, shipFlash_, 5, acc);
    float flap = std::sin(t_ * 7) * 0.02f;
    for (float sd : {1.0f, -1.0f}) {
        Xf w = m.moved({sd * 0.42f, 0, -0.35f});
        w.x = w.x * sd;
        // Atılınca kanatlar geriye katlanır, uçuşta açılır.
        w = w.yaw(-wingSweep_ * 0.62f).roll(-0.05f + flap - pitchV_ * 0.25f + sd * bank_ * 0.12f);
        putRef(g, p.s, wing_, w, sk.body, shipFlash_, 5, acc);
        // alev
        V3 col = g.hyper() ? hue(t_ * 1.2f) : sk.trail;
        float len = thrust_ * (1.3f + 0.35f * hashf(uint32_t(t_ * 60) + (sd > 0)));
        V3 a = m.at({sd * 0.42f, 0.02f, -1.7f}), b = m.at({sd * 0.42f, 0.02f, -1.7f - len * 1.5f});
        for (V3 r : {m.x, m.y}) {
            ribB_.quad(a - r * 0.24f, a + r * 0.24f, b + r * 0.05f, b - r * 0.05f, lerp(col, {1, 1, 1}, 0.25f), 1.8f, 0, 0, 1, 0);
        }
        ribB_.disc(a, cR_ * (0.75f * thrust_), cU_ * (0.75f * thrust_), col, 0.55f, 7);
    }
    // hiper kalkan
    if (hyp_ > 0.05f) {
        ribB_.disc(m.p, cR_ * 3.1f, cU_ * 3.1f, hue(t_ * 0.8f), 0.42f * hyp_, 4);
        ribB_.disc(m.p, cR_ * 4.4f, cU_ * 4.4f, hue(t_ * 0.8f + 0.3f), 0.10f * hyp_, 7);
    }
    if (g.dashing()) {  // atılma konisi
        float k = p.dashT / Game::DASH_TIME;
        for (int i = 0; i < 3; i++) {
            Xf q = m.moved({0, 0, 1.6f - i * 1.5f});
            float r = 0.7f + i * 0.85f;
            ribB_.disc(q.p, m.x * r, m.y * r, lerp(sk.trail, {1, 1, 1}, 0.4f), 1.1f * k, 4);
        }
    }
    // yer ışığı
    if (g.track.solid(p.s)) {
        Frame f = g.track.at(p.s);
        V3 q = rel(g, p.s, p.x, 0.04f);
        ribB_.disc(q, f.r * 3.0f, f.f * 4.0f, g.hyper() ? hue(t_) : sk.trail, 0.55f / (1 + p.h * 0.5f), 7);
    }
    // kanat dronu
    for (int i = 0; i < g.up[UP_WING]; i++) {
        float a = t_ * 1.6f + i * TAU / g.up[UP_WING];
        Xf d = frameXf(g, p.s - 0.6, p.x + std::cos(a) * 2.6f, p.h + 1.5f + std::sin(a) * 0.7f).scaled(0.42f);
        putRef(g, p.s, drone_, d, {0.5f, 0.9f, 1}, 3, 0);
    }
}

void Renderer::addEntities(const Game& g) {
    for (const Entity& e : g.ents) {
        if (e.dead) continue;
        float d = float(e.s - g.p.s);
        if (d > 430) continue;
        float in = easeOutBack(smoothstep(400, 300, d));  // uzaktan "patlayarak" belirme
        if (in < 0.02f) continue;
        Xf m = frameXf(g, e.s, e.x, e.h);
        float ph = hashf(e.id) * TAU;
        switch (e.type) {
            case Ent::Wall: {
                Xf q = frameXf(g, e.s, e.x, e.hh * in);
                putRef(g, e.s, box_, q.scaled(e.hw * 2, e.hh * 2 * in, e.hl * 2), kDanger, 2.6f, 3);
                break;
            }
            case Ent::Mover: {
                Xf q = frameXf(g, e.s, e.x, e.hh * in);
                putRef(g, e.s, box_, q.yaw(t_ * 1.5f + ph).scaled(e.hw * 1.7f, e.hh * 2 * in, e.hw * 1.7f), {1, 0.32f, 0.05f}, 3.0f, 3);
                ribB_.disc(rel(g, e.s, e.x, 0.05f), m.x * 3, m.z * 3, {1, 0.3f, 0.05f}, 0.5f, 7);
                break;
            }
            case Ent::Crystal: {
                V3 c = kCrystal[e.kind % 3];
                float sw = 1 + 0.05f * beatP_;
                putRef(g, e.s, crystal_, frameXf(g, e.s, e.x, e.hh * in * 0.95f).yaw(ph + t_ * 0.35f).scaled(e.hw * 1.0f * sw, e.hh * 1.12f * in, e.hw * 1.0f * sw), c, 1.1f, 1, {ph, 0, 0});
                for (int i = 0; i < 2; i++) {
                    float a = ph + i * 2.6f;
                    Xf q = frameXf(g, e.s + std::sin(a) * e.hw * 0.7, e.x + std::cos(a) * e.hw * 0.75f, e.hh * 0.5f * in);
                    putRef(g, e.s, crystal_, q.roll(-std::cos(a) * 0.45f).yaw(a).scaled(e.hw * 0.42f, e.hh * 0.62f * in, e.hw * 0.42f), c, 1.1f, 1, {ph + i, 0, 0});
                }
                if (d < 200) ribB_.disc(rel(g, e.s, e.x, 0.05f), m.x * (e.hw * 2.6f), m.z * (e.hw * 2.6f), c, 0.38f, 7);
                break;
            }
            case Ent::LowBar: {
                float fl = 0.85f + 0.15f * std::sin(t_ * 40 + ph);
                for (int k = 0; k < 2; k++) {
                    Xf q = frameXf(g, e.s, 0, 0.42f + k * 0.62f);
                    putRef(g, e.s, boxGlow_, q.scaled(W * 2 * in, 0.09f, 0.09f), lerp(kDanger, {1, 0.6f, 0.3f}, 0.25f), 7 * fl, 4);
                }
                V3 a = rel(g, e.s, -W * in, 0.72f), b = rel(g, e.s, W * in, 0.72f);
                ribB_.quad(a + m.y * 0.95f, a - m.y * 0.95f, b - m.y * 0.95f, b + m.y * 0.95f, kDanger, 0.55f * fl, 0.55f * fl, 0, 20, 1);
                a = rel(g, e.s, -W * in, 0.05f); b = rel(g, e.s, W * in, 0.05f);
                ribB_.quad(a + m.z * 2, a - m.z * 2, b - m.z * 2, b + m.z * 2, kDanger, 0.5f, 0.5f, 0, 20, 0);
                for (float sd : {-1.0f, 1.0f}) putRef(g, e.s, box_, frameXf(g, e.s, sd * (W - 0.15f), 0.9f * in).scaled(0.5f, 1.9f * in, 0.9f), kDanger, 3, 0);
                break;
            }
            case Ent::Orb: {
                if (d < -6) break;
                float sz = 0.44f * in * (1 + 0.14f * beatP_);
                float hb = e.pull > 0 ? 0 : std::sin(t_ * 3 + float(e.s) * 0.13f) * 0.12f;
                Xf q = m.moved({0, hb, 0});
                putRef(g, e.s, gem_, q.yaw(t_ * 3.2f + float(e.s) * 0.1f).scaled(sz * 0.8f, sz * 1.15f, sz * 0.8f), kGold, 2.3f, 4);
                if (d < 260) ribB_.disc(q.p, cR_ * (sz * 2.9f), cU_ * (sz * 2.9f), kGold, 0.42f, 7);
                break;
            }
            case Ent::Heart: {
                float sz = 0.8f * in * (1 + 0.15f * beatP_);
                putRef(g, e.s, heart_, m.moved({0, 0.4f, 0}).yaw(t_ * 2.4f).scaled(sz), {1, 0.16f, 0.32f}, 2.6f, 1, {ph, 0, 0});
                ribB_.disc(m.at({0, 0.4f, 0}), cR_ * 2.6f, cU_ * 2.6f, {1, 0.2f, 0.4f}, 0.6f, 7);
                break;
            }
            case Ent::Ring: {
                V3 c = lerp(cur_.neonA, cur_.neonB, float(e.kind) / 5);
                float r = e.hw * in * (1 + 0.05f * beatP_);
                putRef(g, e.s, torusGlow_, m.roll(t_ * 1.3f).scaled(r, r, r * 1.4f), c, 3.6f, 4);
                putRef(g, e.s, torus_, m.roll(-t_ * 2 + e.kind).scaled(r * 1.16f, r * 1.16f, r * 0.7f), c, 1.1f, 0);
                ribB_.disc(m.p, m.x * r, m.y * r, c, 0.13f, 3);
                break;
            }
            case Ent::Boost: {
                V3 a = rel(g, e.s - e.hl, e.x, 0.06f), b = rel(g, e.s + e.hl, e.x, 0.06f);
                ribB_.quad(a - m.x * e.hw, a + m.x * e.hw, b + m.x * e.hw, b - m.x * e.hw, cur_.neonB, 2.4f, 2.4f, 0, 7.5f, 2);
                for (float sd : {-1.0f, 1.0f}) putRef(g, e.s, boxGlow_, frameXf(g, e.s, e.x + sd * e.hw, 0.12f).scaled(0.1f, 0.16f, e.hl * 2), cur_.neonB, 4, 4);
                break;
            }
            case Ent::JumpPad: {
                for (int i = 0; i < 6; i++) {
                    V3 a = rel(g, e.s - 9 + i * 3, 0, 0.06f), b = rel(g, e.s - 6 + i * 3, 0, 0.06f);
                    ribB_.quad(a - m.x * W, a + m.x * W, b + m.x * W, b - m.x * W, {0.3f, 1, 0.5f}, 1.9f, 1.9f, i * 3.0f, i * 3.0f + 3, 2);
                }
                V3 a = rel(g, e.s, -W, 0), b = rel(g, e.s, W, 0);
                float hh = 5 + 2 * beatP_;
                RibbonBatch& R = ribB_;
                R.quad(a, b, b + m.y * hh, a + m.y * hh, {0.2f, 1, 0.45f}, 0.55f, 0.55f, 0, 1, 6);
                break;
            }
            case Ent::Drone: {
                Xf q = m.moved({0, std::sin(t_ * 4 + ph) * 0.2f, 0}).roll(std::cos(e.t * e.freq + e.phase) * 0.5f).scaled(in * 1.05f);
                q.z = -q.z;
                putRef(g, e.s, drone_, q, {1, 0.45f, 0.08f}, 2.6f, 0);
                putRef(g, e.s, torusGlow_, m.pitch(1.57f + 0.3f * std::sin(t_ * 3 + ph)).roll(t_ * 5).scaled(1.25f * in), {1, 0.5f, 0.1f}, 2.6f, 4);
                ribB_.disc(q.p, cR_ * 2.2f, cU_ * 2.2f, {1, 0.4f, 0.1f}, 0.55f, 7);
                break;
            }
            case Ent::Plasma: {
                float r = 0.85f * (1 + 0.12f * std::sin(t_ * 25 + ph));
                putRef(g, e.s, sphereGlow_, m.scaled(r), {1, 0.12f, 0.6f}, 3.2f, 4);
                ribB_.disc(m.p, cR_ * 2.8f, cU_ * 2.8f, {1, 0.15f, 0.65f}, 0.9f, 7);
                break;
            }
            case Ent::Beam: {
                float warn = sat(e.t / 1.0f), fire = smoothstep(1.0f, 1.06f, e.t) * smoothstep(2.0f, 1.72f, e.t);
                for (int i = 0; i < 26; i++) {
                    double s0 = g.p.s - 10 + i * 4, s1 = s0 + 4;
                    if (!g.track.solid(s0)) continue;
                    V3 a0 = rel(g, s0, e.x - e.hw, 0.07f), a1 = rel(g, s0, e.x + e.hw, 0.07f), b0 = rel(g, s1, e.x - e.hw, 0.07f), b1 = rel(g, s1, e.x + e.hw, 0.07f);
                    if (fire < 0.05f && e.t < 1.1f) ribB_.quad(a0, a1, b1, b0, kDanger, 0.35f + 0.75f * warn, 0.35f + 0.75f * warn, float(i * 4), float(i * 4 + 4), 5);
                    if (fire > 0.05f) {
                        float r = e.hw * (0.9f + 0.2f * std::sin(t_ * 60 + i));
                        V3 col{1, 0.22f, 0.12f};
                        Frame f0 = g.track.at(s0), f1 = g.track.at(s1);
                        V3 c0 = rel(g, s0, e.x, 1.2f), c1 = rel(g, s1, e.x, 1.2f);
                        float A = 2.0f * fire;
                        ribB_.quad(c0 - f0.r * r, c0 + f0.r * r, c1 + f1.r * r, c1 - f1.r * r, col, A, A, float(i * 4), float(i * 4 + 4), 1);
                        ribB_.quad(c0 - f0.u * r, c0 + f0.u * r, c1 + f1.u * r, c1 - f1.u * r, col, A, A, float(i * 4), float(i * 4 + 4), 1);
                        ribB_.quad(a0, a1, b1, b0, col, A, A, float(i * 4), float(i * 4 + 4), 0);
                    }
                }
                break;
            }
            case Ent::Portal: {
                V3 c = kUpCol[e.kind];
                float r = e.hw * 0.98f * in;
                Xf q = m.moved({0, 0.4f, 0});
                putRef(g, e.s, torusGlow_, q.roll(t_ * 2).scaled(r, r, r * 1.6f), c, 1.9f, 4);
                ribB_.disc(q.p, m.x * r, m.y * r, c, 0.62f, 3);
                ribB_.disc(q.p, m.x * r * 1.7f, m.y * r * 1.7f, c, 0.22f, 7);
                break;
            }
        }
    }
    for (const Bolt& b : g.bolts) {
        V3 p = rel(g, b.s, b.x, b.h);
        ribB_.disc(p, cR_ * 1.0f, cU_ * 1.0f, {1, 0.8f, 0.4f}, 1.6f, 7);
    }
}

void Renderer::addBoss(const Game& g) {
    const Boss& b = g.boss;
    if (!b.active) return;
    float die = b.dying ? b.dieT : 0;
    if (b.dying && die > 0.9f) return;
    float sc = 3.7f * easeOutBack(sat(b.t / 1.2f)) * (1 + die * 0.5f);
    float hp = sat(b.hp / b.maxHp);
    static const V3 kCol[5] = {{1, 0.12f, 0.45f}, {0.65f, 0.2f, 1}, {1, 0.5f, 0.08f}, {0.25f, 0.65f, 1}, {1, 0.25f, 0.1f}};
    V3 col = lerp({1, 0.08f, 0.04f}, kCol[b.kind], 0.35f + 0.65f * hp);
    float fl = b.flash * 0.75f, anger = 1 + (1 - hp) * 1.6f;
    Xf m = frameXf(g, b.s, b.x, b.h);
    m.z = -m.z;  // oyuncuya bakar
    m = m.roll(std::sin(b.t * 1.3f) * 0.15f).yaw(-b.x * 0.05f);
    // çekirdek göz
    float pul = 1 + 0.10f * beatP_ + 0.05f * std::sin(b.t * 9);
    put(sphereGlow_, m.moved({0, 0, 0.32f * sc}).scaled(sc * 0.46f * pul), lerp(col, {1, 1, 1}, 0.15f + fl * 0.6f), 2.4f, 4);
    put(sphere_, m.moved({0, 0, -0.1f * sc}).scaled(sc * 0.78f, sc * 0.78f, sc * 0.55f), col, 1.0f, 6, {fl, 0, 0});
    ribB_.disc(m.p, cR_ * (sc * 2.6f), cU_ * (sc * 2.6f), col, 0.75f + b.flash * 0.35f, 7);
    ribB_.disc(m.p, m.x * (sc * 2.2f), m.y * (sc * 2.2f), col, 0.5f, 4);
    ribB_.disc(m.at({0, 0, sc * 0.75f}), m.x * sc * 0.42f, m.y * sc * 0.42f, lerp(col, {1, 1, 1}, 0.5f), 1.3f, 3);
    // dönen halkalar
    for (int i = 0; i < 3; i++) {
        float a = b.t * (0.8f + i * 0.45f) * anger * (i & 1 ? -1.0f : 1.0f);
        float r = sc * (1.3f + i * 0.33f) * (1 + die * 1.6f);
        put(torus_, m.pitch(0.35f * i + a * 0.35f).yaw(a * 0.5f).roll(a).scaled(r, r, r * 1.9f), col, 3.4f, 6, {fl, 0, 0});
    }
    // zırh plakaları: can azaldıkça kopar
    int n = 10, alive = std::max(2, int(std::ceil(n * hp)));
    for (int i = 0; i < alive; i++) {
        float a = TAU * i / n + b.t * 0.55f * anger;
        float r = sc * (1.22f + 0.10f * std::sin(b.t * 3 + i)) * (1 + die * 2);
        Xf q = m.roll(a).moved({r, 0, 0.25f * sc}).yaw(0.45f);
        if (b.kind % 2 == 0) put(box_, q.scaled(sc * 0.18f, sc * 0.62f, sc * 0.62f), col, 3.6f, 6, {fl, 0, 0});
        else put(crystal_, q.roll(1.57f).scaled(sc * 0.24f, sc * 0.52f, sc * 0.24f), col, 1.6f, 1, {float(i), 0, 0});
    }
    // kollar
    for (int i = 0; i < 4; i++) {
        float a = TAU * (i + 0.5f) / 4 + std::sin(b.t * 0.7f) * 0.3f;
        Xf q = m.roll(a);
        for (int j = 0; j < 5; j++) {
            float w = std::sin(b.t * 2.6f - j * 0.7f + i) * 0.32f * j;
            float r = sc * (1.75f + j * 0.42f) * (1 + die * 2);
            Xf t = q.moved({r, w, -0.18f * j * sc}).roll(w * 0.4f + b.t);
            float z = sc * (0.26f - j * 0.035f);
            put(j == 4 ? crystal_ : box_, t.scaled(z, z, z), col, j == 4 ? 2.2f : 1.9f, j == 4 ? 1.0f : 6.0f, {fl, 0, 0});
        }
    }
}

void Renderer::addScenery(const Game& g, bool open) {
    // Manzara konumdan üretilir, saklanmaz: aynı yer her zaman aynı görünür.
    double a = g.p.s - 50, b = g.p.s + 520;
    auto fade = [&](double s) { return smooth(float((g.p.s + 520 - s) / 90)); };
    const float step = 15;
    for (int i = int(std::floor(a / step)); i * step < b; i++) {
        double s = i * step;
        int z = g.zoneAt(s) % 5;
        float in = fade(s);
        for (int k = 0; k < 6; k++) {
            uint32_t h = hash32((uint32_t(i) * 73856093u) ^ (uint32_t(k) * 19349663u) ^ (uint32_t(z) * 83492791u));
            auto r = [&](int n) { return hashf(h + n * 7919); };
            float sd = k & 1 ? 1.0f : -1.0f;
            int row = k / 2;
            if (open && row < 2) continue;  // menüde ufuk açık kalsın
            if (z == 0) {  // neon şehir
                float x = sd * (25 + row * 21 + r(1) * 12), w = 7 + r(2) * 8, H = (16 + r(3) * 55 + row * 18) * in;
                float base = -34 - r(4) * 16;
                if (r(5) < 0.12f) continue;
                put(box_, frameXf(g, s + r(6) * 9, x, base + H * 0.5f).scaled(w, H, w), r(7) < 0.5f ? cur_.neonA : cur_.neonB, 1.5f, 2, {r(8), 0, 0});
            } else if (z == 1) {  // kristal mağara
                if (r(1) < 0.25f) continue;
                float L = (6 + r(4) * r(4) * 20) * in, an = r(2) * TAU, R = 21 + L + r(3) * 26 + row * 7;
                Xf q = frameXf(g, s + r(5) * 10, std::cos(an) * R, 3 + std::sin(an) * R);
                q = q.roll(-(an + 1.5708f)).pitch((r(6) - 0.5f) * 0.9f);
                put(crystal_, q.scaled(L * 0.26f, L, L * 0.26f), r(7) < 0.5f ? cur_.neonA : cur_.neonB, 0.42f, 1, {r(8), 0, 0});
            } else if (z == 2) {  // güneş dişlileri
                if (k > 2 || r(1) < 0.45f) continue;
                float an = r(2) * TAU, R = 34 + r(3) * 46;
                Xf q = frameXf(g, s, std::cos(an) * R, std::sin(an) * R + 4);
                float S = (4 + r(4) * 11) * in;
                if (k == 0) put(sphere_, q.scaled(S * 0.6f), cur_.neonA, 1.2f, 6);
                put(torus_, q.yaw(r(5) * 6 + t_ * (r(6) - 0.5f)).pitch(r(7) * 6 + t_ * 0.4f).scaled(S, S, S * 1.6f), r(8) < 0.6f ? cur_.neonA : cur_.neonB, 1.2f, 6);
            } else if (z == 3) {  // buz sütunları
                if (r(1) < 0.3f) continue;
                float x = sd * (22 + row * 18 + r(2) * 14), H = (20 + r(3) * 46) * in;
                Xf q = frameXf(g, s + r(4) * 10, x, -20 + H * 0.4f).roll((r(5) - 0.5f) * 0.7f).pitch((r(6) - 0.5f) * 0.5f).yaw(r(7) * 6);
                put(crystal_, q.scaled(2.5f + r(8) * 4, H * 0.62f, 2.5f + r(8) * 4), lerp({0.55f, 0.85f, 1}, cur_.neonB, r(9) * 0.5f), 0.55f, 1, {r(8), 0, 0});
            } else {  // kara delik enkazı
                if (r(1) < 0.35f) continue;
                float an = r(2) * TAU + t_ * 0.05f, R = 24 + r(3) * 60, S = (1.5f + r(4) * r(4) * 12) * in;
                Xf q = frameXf(g, s, std::cos(an) * R, 4 + std::sin(an) * R).yaw(t_ * (r(5) - 0.5f) + r(6) * 6).pitch(t_ * (r(7) - 0.5f) + r(8) * 6);
                put(box_, q.scaled(S), r(9) < 0.75f ? cur_.neonA : cur_.neonB, 1.3f, 0);
            }
        }
    }
    // üstten geçen kapılar: tempo hissi
    const float gap = 12;
    for (int i = int(std::floor(a / gap)); i * gap < b; i++) {
        double s = i * gap;
        bool tun = false;
        for (auto& t : g.tunnels) tun |= s > t.first && s < t.second;
        int z = g.zoneAt(s) % 5;
        if (!tun && i % 9 != 0) continue;
        static const int kShape[5] = {0, 1, 2, 3, 0};
        float R = (z == 0 || z == 4 ? 21.0f : z == 3 ? 27.0f : 18.0f) * lerp(1.6f, 1.0f, fade(s));
        float rot = tun ? i * 0.13f + t_ * 0.6f : z == 4 ? i * 0.35f : 0;
        float lit = std::pow(std::max(0.0f, 1 - std::fabs(float(std::fmod(double(i) * 0.12 - t_ * 1.4 + 1000, 1.0)) - 0.5f) * 3), 2.0f);
        V3 c = hyp_ > 0.5f ? hue(i * 0.07f + t_) : (i % 2 ? cur_.neonA : cur_.neonB);
        put(arch_[kShape[z]], frameXf(g, s, 0, z == 3 ? 6.5f : 4).roll(rot).scaled(R, R, R), c, tun ? 1.6f + 4 * lit : 2.6f + 1.6f * beatP_, 0);
    }
}

void Renderer::common(Program& p) {
    p.m("uVP", vp_);
    p.v3("uCam", cam_);
    p.f("uTime", std::fmod(t_, 1000.0f));
    p.f("uBeat", beatP_);
    p.f("uHyper", hyp_);
    p.v3("uFog", cur_.fog);
    p.f("uFogK", cur_.fogK);
    p.v3("uSkyA", cur_.skyA);
    p.v3("uSkyB", cur_.skyB);
    p.v3("uNeonA", cur_.neonA);
    p.v3("uNeonB", cur_.neonB);
    p.v3("uSunDir", sunDir_);
    p.v3("uSunCol", cur_.sun);
}

void Renderer::scene(const Game& g, const View& v) {
    float tx = 1.0f / proj_.m0, ty = 1.0f / proj_.m5;
    // bulutsu (düşük çözünürlük)
    rlDisableDepthTest();
    rlDisableDepthMask();
    rlDisableColorBlend();
    rlDisableBackfaceCulling();
    nebT_.bind();
    neb_.use();
    common(neb_);
    neb_.v3("uR", cR_); neb_.v3("uU", cU_); neb_.v3("uF", cF_);
    neb_.v2("uTan", tx, ty);
    neb_.v3("uCloudA", cur_.cloudA); neb_.v3("uCloudB", cur_.cloudB);
    neb_.f("uDrift", t_);
    quad_.draw();

    hdr_.bind();
    rlEnableDepthMask();
    rlClearColor(0, 0, 0, 255);
    rlClearScreenBuffers();
    rlDisableDepthMask();
    sky_.use();
    common(sky_);
    sky_.tex("uNeb", 0, nebT_.tex);
    sky_.v3("uR", cR_); sky_.v3("uU", cU_); sky_.v3("uF", cF_);
    sky_.v2("uTan", tx, ty);
    sky_.v3("uSR", sunR_); sky_.v3("uSU", sunU_);
    sky_.i("uObj", objKind_);
    sky_.f("uObjA", objA_);
    sky_.f("uWarp", warp_);
    quad_.draw();

    // katı nesneler
    addScenery(g, v.cam == CamMode::Menu);
    addEntities(g);
    addBoss(g);
    addShip(g, v);
    for (const Shard& s : shards_) {
        Xf m;
        m.x = rotate({1, 0, 0}, s.ax, s.ang); m.y = rotate({0, 1, 0}, s.ax, s.ang); m.z = rotate({0, 0, 1}, s.ax, s.ang);
        m.p = s.p;
        put(shard_, m.scaled(s.size * (1 - smoothstep(0.6f, 1, s.t / s.life))), s.col, 1.9f, 1, {s.spin, 0, 0});
    }
    rlEnableDepthTest();
    rlEnableDepthMask();
    obj_.use();
    common(obj_);
    for (InstBatch* b : {&body_, &wing_, &box_, &crystal_, &gem_, &sphere_, &torus_, &drone_, &heart_, &shard_, &arch_[0], &arch_[1], &arch_[2], &arch_[3], &boxGlow_, &torusGlow_, &sphereGlow_}) b->draw();

    // yol
    road_.use();
    common(road_);
    road_.f("uPS", float(g.p.s));
    road_.f("uDanger", g.p.shields == 1 && !g.over ? 0.35f + 0.35f * std::sin(t_ * 6) : 0.0f);
    float pv[16];
    for (int i = 0; i < 4; i++) { pv[i * 4] = float(pulse_[i].s - g.p.s); pv[i * 4 + 1] = pulse_[i].x; pv[i * 4 + 2] = pulse_[i].r; pv[i * 4 + 3] = pulse_[i].a; }
    road_.v4("uPulse", pv, 4);
    for (int pass = 0; pass < 2; pass++) {
        if (pass) { rlEnableColorBlend(); rlSetBlendMode(RL_BLEND_ALPHA); road_.use(); }
        road_.f("uTop", float(pass));
        // uzaktan yakına: saydam yüzeyler doğru sırada karışsın
        for (auto it = chunks_.rbegin(); it != chunks_.rend(); ++it) {
            Chunk& c = it->second;
            road_.v3("uOff", c.org - org_);
            rlEnableVertexArray(pass ? c.vaoT : c.vaoH);
            rlDrawVertexArray(0, pass ? c.nT : c.nH);
        }
        rlDisableVertexArray();
    }

    // ışıklı/toplamalı katman
    rlDisableDepthMask();
    rlEnableColorBlend();
    rlSetBlendMode(RL_BLEND_ADDITIVE);
    const Skin& sk = kSkins[v.skin];
    for (auto& t : trail_) {
        for (size_t i = 1; i < t.size(); i++) {
            V3 a = t[i - 1] - org_, b = t[i] - org_;
            V3 d = normalize(b - a), sd = normalize(cross(d, normalize(cam_ - b)));
            float k0 = float(i - 1) / t.size(), k1 = float(i) / t.size();
            V3 c = hyp_ > 0.3f ? hue(k1 * 0.8f - t_) : sk.trail;
            float wd = 0.11f + 0.12f * hyp_;
            ribB_.quad(a - sd * (wd * k0), a + sd * (wd * k0), b + sd * (wd * k1), b - sd * (wd * k1), c, k0 * k0 * 1.3f, k1 * k1 * 1.3f, k0, k1, 0);
        }
    }
    for (const Ring& r : rings_) {
        float k = r.t / r.life, R = lerp(r.r0, r.r1, easeOutCubic(k));
        ribB_.disc(r.p, r.r * R, r.u * R, r.c, r.a * (1 - k) * (1 - k), 4);
    }
    rib_.use();
    common(rib_);
    ribB_.draw();

    pinst_.clear();
    for (const Part& p : parts_) {
        float k = p.t / p.life;
        pinst_.push_back({p.p, p.size * (1 - 0.6f * k), p.v, p.stretch * 0.0135f, p.c * 2.2f, p.a * (1 - k * k)});
    }
    part_p_.use();
    common(part_p_);
    part_p_.m("uV", view_);
    part_p_.m("uP", proj_);
    part_p_.v3("uCamVel", camVel_);
    partB_.draw(pinst_);

    rlSetBlendMode(RL_BLEND_ALPHA);
    rlEnableDepthMask();
    rlDisableDepthTest();
}

void Renderer::draw(const Game& g, const View& v, unsigned uiTex) {
    rlDrawRenderBatchActive();
    scene(g, v);

    rlDisableColorBlend();
    rlDisableDepthMask();
    // ışıma piramidi
    down_.use();
    for (int i = 0; i < 6; i++) {
        const Target& s = i ? bloom_[i - 1] : hdr_;
        bloom_[i].bind();
        down_.tex("uT", 0, s.tex);
        down_.tex("uUI", 1, uiTex);
        down_.v2("uPx", 1.0f / s.w, 1.0f / s.h);
        down_.f("uFirst", i == 0);
        quad_.draw();
    }
    // Sıra önemli: rlSetBlendMode aktif gölgelendiriciyi sıfırlar, use() ondan sonra gelmeli.
    rlEnableColorBlend();
    rlSetBlendMode(RL_BLEND_ADDITIVE);
    up_.use();
    for (int i = 5; i > 0; i--) {
        bloom_[i - 1].bind();
        up_.tex("uT", 0, bloom_[i].tex);
        up_.v2("uPx", 1.0f / bloom_[i].w, 1.0f / bloom_[i].h);
        up_.f("uK", 0.72f);
        quad_.draw();
    }
    rlDisableColorBlend();

    ldr_.bind();
    comp_.use();
    common(comp_);
    comp_.tex("uT", 0, hdr_.tex);
    comp_.tex("uB", 1, bloom_[0].tex);
    float cx = 0.5f, cy = 0.5f;
    if (v.cam == CamMode::Chase) project(rel(g, g.p.s + 90, g.p.x * 0.4f, 1), cx, cy);
    comp_.v2("uCtr", clampf(cx, 0.2f, 0.8f), 1 - clampf(cy, 0.2f, 0.8f));
    float sp = v.cam == CamMode::Chase ? sat((g.p.speed - 85) / 130) : 0;
    comp_.f("uRadial", sp * 0.20f + sat(kick_ / 16) * 0.13f + warp_ * 0.35f);
    comp_.f("uChroma", 0.006f + chroma_ * 0.035f + glitch_ * 0.05f + hyp_ * 0.012f + sp * 0.008f);
    comp_.f("uGlitch", glitch_);
    comp_.f("uFlash", sat(flash_));
    comp_.v3("uFlashCol", flashCol_);
    comp_.f("uDesat", desat_);
    comp_.f("uAspect", aspect_);
    comp_.f("uExpo", 1.0f + hyp_ * 0.12f);
    comp_.v3("uTint", {1, 1, 1});
    float sv[12];
    for (int i = 0; i < 3; i++) {
        float x = 0.5f, y = 0.5f;
        bool ok = shock_[i].a > 0 && project(shock_[i].p, x, y);
        sv[i * 4] = x; sv[i * 4 + 1] = 1 - y; sv[i * 4 + 2] = shock_[i].r; sv[i * 4 + 3] = ok ? shock_[i].a : 0;
    }
    comp_.v4("uShock", sv, 3);
    quad_.draw();

    if (outFbo) rlEnableFramebuffer(outFbo);
    else rlDisableFramebuffer();
    rlViewport(0, 0, w_, h_);
    final_.use();
    final_.tex("uT", 0, ldr_.tex);
    final_.tex("uUI", 1, uiTex);
    final_.v2("uPx", 1.0f / ldr_.w, 1.0f / ldr_.h);
    quad_.draw();

    rlDisableFramebuffer();
    rlActiveTextureSlot(1);
    rlDisableTexture();
    rlActiveTextureSlot(0);
    rlDisableTexture();
    rlDisableShader();
    rlEnableColorBlend();
    rlSetBlendMode(RL_BLEND_ALPHA);
    rlEnableDepthMask();
}
