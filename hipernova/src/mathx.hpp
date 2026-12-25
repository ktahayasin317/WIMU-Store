// Küçük matematik kütüphanesi: vektörler, rastgele sayı, yumuşatma.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

constexpr float PIf = 3.14159265358979f;
constexpr float TAU = 6.28318530717959f;

struct V3 {
    float x = 0, y = 0, z = 0;
};
struct D3 {
    double x = 0, y = 0, z = 0;
};

inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator-(V3 a) { return {-a.x, -a.y, -a.z}; }
inline V3 operator*(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline V3 operator*(V3 a, V3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
inline V3& operator+=(V3& a, V3 b) { a = a + b; return a; }
inline D3 operator+(D3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(D3 a, D3 b) { return {float(a.x - b.x), float(a.y - b.y), float(a.z - b.z)}; }

inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 normalize(V3 a) { float l = length(a); return l > 1e-8f ? a * (1.0f / l) : V3{0, 0, 1}; }

inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline V3 lerp(V3 a, V3 b, float t) { return a + (b - a) * t; }
inline float clampf(float v, float a, float b) { return std::max(a, std::min(b, v)); }
inline float sat(float v) { return clampf(v, 0.0f, 1.0f); }
inline float smooth(float t) { t = sat(t); return t * t * (3 - 2 * t); }
inline float smoothstep(float a, float b, float v) { return smooth((v - a) / (b - a)); }
// Kare hızından bağımsız yumuşatma.
inline float damp(float a, float b, float k, float dt) { return lerp(b, a, std::exp(-k * dt)); }
inline V3 damp(V3 a, V3 b, float k, float dt) { return lerp(b, a, std::exp(-k * dt)); }
inline float easeOutBack(float t) { t = sat(t) - 1; return 1 + 2.70158f * t * t * t + 1.70158f * t * t; }
inline float easeOutCubic(float t) { t = 1 - sat(t); return 1 - t * t * t; }

// v vektörünü birim k ekseni etrafında a radyan döndürür.
inline V3 rotate(V3 v, V3 k, float a) {
    float c = std::cos(a), s = std::sin(a);
    return v * c + cross(k, v) * s + k * (dot(k, v) * (1 - c));
}

inline uint32_t hash32(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352dU;
    x ^= x >> 15; x *= 0x846ca68bU;
    return x ^ (x >> 16);
}
inline float hashf(uint32_t x) { return float(hash32(x) >> 8) / 16777216.0f; }

struct Rng {
    uint64_t s = 1;
    explicit Rng(uint64_t seed = 1) : s(seed * 0x9E3779B97F4A7C15ULL + 0x1234567ULL) { next(); next(); }
    uint32_t next() {
        s = s * 6364136223846793005ULL + 1442695040888963407ULL;
        uint32_t x = uint32_t(((s >> 18u) ^ s) >> 27u), r = uint32_t(s >> 59u);
        return (x >> r) | (x << ((32 - r) & 31));
    }
    float f() { return float(next() >> 8) / 16777216.0f; }
    float range(float a, float b) { return a + (b - a) * f(); }
    float sym(float a) { return range(-a, a); }
    int i(int a, int b) { return a + int(next() % uint32_t(b - a + 1)); }  // iki uç dahil
    bool chance(float p) { return f() < p; }
    float sign() { return chance(0.5f) ? 1.0f : -1.0f; }
};
