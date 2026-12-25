#include "gfx.hpp"
#include "shaders.hpp"

bool Program::load(const char* name, const char* vs, const char* fs) {
    std::string v = std::string(GLSL_HEAD) + glsl::COMMON + vs, f = std::string(GLSL_HEAD) + glsl::COMMON + fs;
    id = rlLoadShaderCode(v.c_str(), f.c_str());
    if (id == 0 || id == rlGetShaderIdDefault()) {
        TraceLog(LOG_ERROR, "HIPERNOVA: golgelendirici derlenemedi: %s", name);
        return false;
    }
    return true;
}
int Program::loc(const char* n) {
    auto it = locs.find(n);
    if (it != locs.end()) return it->second;
    int l = rlGetLocationUniform(id, n);
    locs[n] = l;
    return l;
}

bool Target::create(int W, int H, bool hdr, bool withDepth) {
    destroy();
    w = std::max(1, W);
    h = std::max(1, H);
    fbo = rlLoadFramebuffer();
    rlEnableFramebuffer(fbo);
    tex = rlLoadTexture(nullptr, w, h, hdr ? RL_PIXELFORMAT_UNCOMPRESSED_R16G16B16A16 : RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1);
    rlTextureParameters(tex, RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_LINEAR);
    rlTextureParameters(tex, RL_TEXTURE_MAG_FILTER, RL_TEXTURE_FILTER_LINEAR);
    rlTextureParameters(tex, RL_TEXTURE_WRAP_S, RL_TEXTURE_WRAP_CLAMP);
    rlTextureParameters(tex, RL_TEXTURE_WRAP_T, RL_TEXTURE_WRAP_CLAMP);
    rlFramebufferAttach(fbo, tex, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
    if (withDepth) {
        depth = rlLoadTextureDepth(w, h, true);
        rlFramebufferAttach(fbo, depth, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_RENDERBUFFER, 0);
    }
    bool ok = rlFramebufferComplete(fbo);
    rlDisableFramebuffer();
    return ok;
}
void Target::destroy() {
    if (tex) rlUnloadTexture(tex);
    if (fbo) rlUnloadFramebuffer(fbo);  // derinlik eki de burada silinir
    fbo = tex = depth = 0;
}

void MeshB::tri(V3 a, V3 b, V3 c, float mat, bool ea, bool eb, bool ec) {
    // ea: a'nın karşısındaki kenar çizilsin mi?
    V3 n = normalize(cross(b - a, c - a));
    float x = ea ? 0.0f : 1.0f, y = eb ? 0.0f : 1.0f, z = ec ? 0.0f : 1.0f;
    v.push_back({a, n, {1, y, z}, mat});
    v.push_back({b, n, {x, 1, z}, mat});
    v.push_back({c, n, {x, y, 1}, mat});
}
void MeshB::quad(V3 a, V3 b, V3 c, V3 d, float mat) {
    tri(a, b, c, mat, true, false, true);
    tri(a, c, d, mat, true, true, false);
}
void MeshB::smoothQuad(V3 a, V3 b, V3 c, V3 d, V3 na, V3 nb, V3 nc, V3 nd, float mat) {
    V3 o{1, 1, 1};
    v.push_back({a, na, o, mat}); v.push_back({b, nb, o, mat}); v.push_back({c, nc, o, mat});
    v.push_back({a, na, o, mat}); v.push_back({c, nc, o, mat}); v.push_back({d, nd, o, mat});
}
void MeshB::box(V3 c, V3 h, float mat) {
    auto P = [&](float x, float y, float z) { return V3{c.x + h.x * x, c.y + h.y * y, c.z + h.z * z}; };
    quad(P(-1, -1, 1), P(1, -1, 1), P(1, 1, 1), P(-1, 1, 1), mat);
    quad(P(1, -1, -1), P(-1, -1, -1), P(-1, 1, -1), P(1, 1, -1), mat);
    quad(P(-1, 1, 1), P(1, 1, 1), P(1, 1, -1), P(-1, 1, -1), mat);
    quad(P(-1, -1, -1), P(1, -1, -1), P(1, -1, 1), P(-1, -1, 1), mat);
    quad(P(1, -1, 1), P(1, -1, -1), P(1, 1, -1), P(1, 1, 1), mat);
    quad(P(-1, -1, -1), P(-1, -1, 1), P(-1, 1, 1), P(-1, 1, -1), mat);
}
void MeshB::loft(const std::vector<std::vector<V3>>& rings, float mat, bool capA, bool capB) {
    size_t n = rings[0].size();
    for (size_t i = 0; i + 1 < rings.size(); i++)
        for (size_t j = 0; j < n; j++) {
            size_t k = (j + 1) % n;
            quad(rings[i][j], rings[i][k], rings[i + 1][k], rings[i + 1][j], mat);
        }
    auto cap = [&](const std::vector<V3>& r) {
        V3 m;
        for (auto& p : r) m += p * (1.0f / n);
        for (size_t j = 0; j < n; j++) tri(m, r[j], r[(j + 1) % n], mat, true, false, false);
    };
    if (capA) cap(rings.front());
    if (capB) cap(rings.back());
}

void InstBatch::grow(int n) {
    cap_ = std::max(64, n + n / 2);
    if (ivbo_) rlUnloadVertexBuffer(ivbo_);
    rlEnableVertexArray(vao_);
    ivbo_ = rlLoadVertexBuffer(nullptr, cap_ * int(sizeof(Inst)), true);
    for (int i = 0; i < 5; i++) {
        rlSetVertexAttribute(4 + i, 4, RL_FLOAT, false, sizeof(Inst), i * 16);
        rlEnableVertexAttribute(4 + i);
        rlSetVertexAttributeDivisor(4 + i, 1);
    }
    rlDisableVertexArray();
}
void InstBatch::init(const MeshB& m) {
    count_ = int(m.v.size());
    vao_ = rlLoadVertexArray();
    rlEnableVertexArray(vao_);
    vbo_ = rlLoadVertexBuffer(m.v.data(), count_ * int(sizeof(Vtx)), false);
    rlSetVertexAttribute(0, 3, RL_FLOAT, false, sizeof(Vtx), 0);
    rlSetVertexAttribute(1, 3, RL_FLOAT, false, sizeof(Vtx), 12);
    rlSetVertexAttribute(2, 3, RL_FLOAT, false, sizeof(Vtx), 24);
    rlSetVertexAttribute(3, 1, RL_FLOAT, false, sizeof(Vtx), 36);
    for (int i = 0; i < 4; i++) rlEnableVertexAttribute(i);
    rlDisableVertexArray();
    grow(64);
}
void InstBatch::draw() {
    int n = int(list_.size());
    if (!n) return;
    if (n > cap_) grow(n);
    rlUpdateVertexBuffer(ivbo_, list_.data(), n * int(sizeof(Inst)), 0);
    rlEnableVertexArray(vao_);
    rlDrawVertexArrayInstanced(0, count_, n);
    rlDisableVertexArray();
    list_.clear();
}

static const float kQuad[12] = {-1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1};

void PartBatch::init(int cap) {
    cap_ = cap;
    vao_ = rlLoadVertexArray();
    rlEnableVertexArray(vao_);
    vbo_ = rlLoadVertexBuffer(kQuad, sizeof(kQuad), false);
    rlSetVertexAttribute(0, 2, RL_FLOAT, false, 8, 0);
    rlEnableVertexAttribute(0);
    ivbo_ = rlLoadVertexBuffer(nullptr, cap * int(sizeof(PartInst)), true);
    for (int i = 0; i < 3; i++) {
        rlSetVertexAttribute(4 + i, 4, RL_FLOAT, false, sizeof(PartInst), i * 16);
        rlEnableVertexAttribute(4 + i);
        rlSetVertexAttributeDivisor(4 + i, 1);
    }
    rlDisableVertexArray();
}
void PartBatch::draw(const std::vector<PartInst>& l) {
    int n = std::min(int(l.size()), cap_);
    if (!n) return;
    rlUpdateVertexBuffer(ivbo_, l.data(), n * int(sizeof(PartInst)), 0);
    rlEnableVertexArray(vao_);
    rlDrawVertexArrayInstanced(0, 6, n);
    rlDisableVertexArray();
}

void RibbonBatch::init(int cap) {
    cap_ = cap;
    vao_ = rlLoadVertexArray();
    rlEnableVertexArray(vao_);
    vbo_ = rlLoadVertexBuffer(nullptr, cap * int(sizeof(RibV)), true);
    rlSetVertexAttribute(0, 3, RL_FLOAT, false, sizeof(RibV), 0);
    rlSetVertexAttribute(1, 4, RL_FLOAT, false, sizeof(RibV), 12);
    rlSetVertexAttribute(2, 2, RL_FLOAT, false, sizeof(RibV), 28);
    rlSetVertexAttribute(3, 1, RL_FLOAT, false, sizeof(RibV), 36);
    for (int i = 0; i < 4; i++) rlEnableVertexAttribute(i);
    rlDisableVertexArray();
}
void RibbonBatch::quad(V3 a, V3 b, V3 c, V3 d, V3 k, float a0, float a1, float v0, float v1, float m) {
    if (int(list_.size()) + 6 > cap_) return;
    RibV A{a, {k.x, k.y, k.z, a0}, -1, v0, m}, B{b, {k.x, k.y, k.z, a0}, 1, v0, m}, C{c, {k.x, k.y, k.z, a1}, 1, v1, m}, D{d, {k.x, k.y, k.z, a1}, -1, v1, m};
    list_.insert(list_.end(), {A, B, C, A, C, D});
}
void RibbonBatch::disc(V3 p, V3 r, V3 u, V3 k, float a, float m) {
    quad(p - r - u, p + r - u, p + r + u, p - r + u, k, a, a, -1, 1, m);
}
void RibbonBatch::draw() {
    if (list_.empty()) return;
    rlUpdateVertexBuffer(vbo_, list_.data(), int(list_.size() * sizeof(RibV)), 0);
    rlEnableVertexArray(vao_);
    rlDrawVertexArray(0, int(list_.size()));
    rlDisableVertexArray();
    list_.clear();
}

void FullQuad::init() {
    vao_ = rlLoadVertexArray();
    rlEnableVertexArray(vao_);
    vbo_ = rlLoadVertexBuffer(kQuad, sizeof(kQuad), false);
    rlSetVertexAttribute(0, 2, RL_FLOAT, false, 8, 0);
    rlEnableVertexAttribute(0);
    rlDisableVertexArray();
}
void FullQuad::draw() {
    rlEnableVertexArray(vao_);
    rlDrawVertexArray(0, 6);
    rlDisableVertexArray();
}
