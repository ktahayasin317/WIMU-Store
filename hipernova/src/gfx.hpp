// rlgl üstünde ince bir katman: gölgelendirici, HDR hedef, örneklenmiş çizim, şeritler.
#pragma once
#include <string>
#include <unordered_map>
#include <vector>
#include "mathx.hpp"
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"

inline Vector3 rv(V3 a) { return {a.x, a.y, a.z}; }

struct Program {
    unsigned id = 0;
    std::unordered_map<std::string, int> locs;
    bool load(const char* name, const char* vs, const char* fs);
    int loc(const char* n);
    void use() { rlEnableShader(id); }
    void f(const char* n, float v) { rlSetUniform(loc(n), &v, RL_SHADER_UNIFORM_FLOAT, 1); }
    void i(const char* n, int v) { rlSetUniform(loc(n), &v, RL_SHADER_UNIFORM_INT, 1); }
    void v2(const char* n, float x, float y) { float a[2] = {x, y}; rlSetUniform(loc(n), a, RL_SHADER_UNIFORM_VEC2, 1); }
    void v3(const char* n, V3 v) { rlSetUniform(loc(n), &v, RL_SHADER_UNIFORM_VEC3, 1); }
    void v4(const char* n, const float* v, int count) { rlSetUniform(loc(n), v, RL_SHADER_UNIFORM_VEC4, count); }
    void m(const char* n, const Matrix& v) { rlSetUniformMatrix(loc(n), v); }
    void tex(const char* n, int slot, unsigned t) { rlActiveTextureSlot(slot); rlEnableTexture(t); i(n, slot); }
};

struct Target {
    unsigned fbo = 0, tex = 0, depth = 0;
    int w = 0, h = 0;
    bool create(int w, int h, bool hdr, bool withDepth);
    void destroy();
    void bind() const { rlEnableFramebuffer(fbo); rlViewport(0, 0, w, h); }
};

// Köşe: konum, normal, barisentrik (kenar çizgisi), malzeme
struct Vtx { V3 p, n, b; float mat; };

class MeshB {  // ağ kurucu
public:
    std::vector<Vtx> v;
    void tri(V3 a, V3 b, V3 c, float mat = 0, bool ea = true, bool eb = true, bool ec = true);
    void quad(V3 a, V3 b, V3 c, V3 d, float mat = 0);
    void smoothQuad(V3 a, V3 b, V3 c, V3 d, V3 na, V3 nb, V3 nc, V3 nd, float mat);
    void box(V3 c, V3 half, float mat = 0);
    // Kesit halkalarını birbirine bağlar (gövde, motor...).
    void loft(const std::vector<std::vector<V3>>& rings, float mat, bool capA = true, bool capB = true);
};

struct Inst { float a[4], b[4], c[4], col[4], par[4]; };

struct Xf {  // yönelim + konum (konum kamera çapasına göre)
    V3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1}, p;
    Xf scaled(float sx, float sy, float sz) const { return {x * sx, y * sy, z * sz, p}; }
    Xf scaled(float s) const { return scaled(s, s, s); }
    V3 at(V3 l) const { return p + x * l.x + y * l.y + z * l.z; }
    Xf moved(V3 l) const { Xf o = *this; o.p = at(l); return o; }
    Xf yaw(float a) const { float c = std::cos(a), s = std::sin(a); return {x * c - z * s, y, x * s + z * c, p}; }
    Xf pitch(float a) const { float c = std::cos(a), s = std::sin(a); return {x, y * c - z * s, y * s + z * c, p}; }
    Xf roll(float a) const { float c = std::cos(a), s = std::sin(a); return {x * c + y * s, y * c - x * s, z, p}; }
};

inline Inst makeInst(const Xf& m, V3 col, float e, float kind, V3 par = {}) {
    return {{m.x.x, m.x.y, m.x.z, m.p.x}, {m.y.x, m.y.y, m.y.z, m.p.y}, {m.z.x, m.z.y, m.z.z, m.p.z}, {col.x, col.y, col.z, e}, {kind, par.x, par.y, par.z}};
}

class InstBatch {
public:
    void init(const MeshB& m);
    void add(const Inst& i) { list_.push_back(i); }
    void draw();  // çizer ve listeyi boşaltır
    size_t size() const { return list_.size(); }
private:
    unsigned vao_ = 0, vbo_ = 0, ivbo_ = 0;
    int count_ = 0, cap_ = 0;
    std::vector<Inst> list_;
    void grow(int n);
};

struct PartInst { V3 p; float size; V3 v; float stretch; V3 c; float a; };

class PartBatch {
public:
    void init(int cap);
    void draw(const std::vector<PartInst>& l);
private:
    unsigned vao_ = 0, vbo_ = 0, ivbo_ = 0;
    int cap_ = 0;
};

struct RibV { V3 p; float c[4]; float u, v, mode; };

class RibbonBatch {
public:
    void init(int cap);
    void quad(V3 a, V3 b, V3 c, V3 d, V3 col, float al0, float al1, float v0, float v1, float mode);  // a,b başta (u=-1,1), c,d sonda (1,-1)
    void disc(V3 p, V3 r, V3 u, V3 col, float a, float mode);
    void draw();
private:
    unsigned vao_ = 0, vbo_ = 0;
    int cap_ = 0;
    std::vector<RibV> list_;
};

class FullQuad {
public:
    void init();
    void draw();
private:
    unsigned vao_ = 0, vbo_ = 0;
};
