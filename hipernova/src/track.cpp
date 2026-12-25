#include "track.hpp"

void Track::reset(uint64_t seed) {
    frames_.clear();
    gaps_.clear();
    rng_ = Rng(seed ^ 0xABCDEF);
    last_ = -1;
    count_ = 0;
    base_ = -60;
    Frame f;
    f.p = {0, 0, -120};
    f.f = {0, 0, 1};
    f.r = {-1, 0, 0};  // sağ = ileri x yukarı
    f.u = {0, 1, 0};
    frames_.push_back(f);
    push({400, 0, 0, 0, 0});
}

void Track::push(const Seg& g) {
    int n = std::max(1, int(g.len / DS));
    Frame f = frames_.back();
    for (int i = 0; i < n; i++) {
        // Dönüş hızı uçlarda sıfır: parçalar birbirine kırılmadan bağlanır.
        float t = (i + 0.5f) / n;
        float w = (1 - std::cos(TAU * t)) / n;
        float yaw = g.yaw * w, pitch = g.pitch * w, roll = g.roll * w;
        f.f = rotate(f.f, f.u, yaw);
        f.f = rotate(f.f, f.r, pitch);
        f.f = normalize(f.f);
        f.u = rotate(f.u, f.r, pitch);
        f.u = rotate(f.u, f.f, roll);
        f.r = normalize(cross(f.f, f.u));
        f.u = normalize(cross(f.r, f.f));
        f.p = f.p + f.f * float(DS) + f.r * (g.slide * w);
        frames_.push_back(f);
    }
}

Track::Seg Track::pick() {
    count_++;
    int k;
    do { k = rng_.i(0, 8); } while (k == last_ || (count_ < 3 && (k == 4 || k == 5)));
    last_ = k;
    float s = rng_.sign();
    switch (k) {
        case 0: return {rng_.range(140, 220), 0, 0, 0, 0};
        case 1: return {rng_.range(300, 420), s * rng_.range(0.9f, 1.5f), 0, -s * rng_.range(0.4f, 0.9f), 0};
        case 2: return {rng_.range(260, 360), s * rng_.range(0.3f, 0.7f), rng_.range(0.5f, 0.9f), 0, 0};
        case 3: return {rng_.range(320, 420), s * rng_.range(0.2f, 0.5f), -rng_.range(0.4f, 0.65f), 0, 0};
        case 4: return {rng_.range(560, 640), 0, TAU, 0, s * 46};               // takla
        case 5: return {rng_.range(320, 440), s * 0.4f, 0, s * TAU, 0};         // burgu
        case 6: return {rng_.range(300, 400), s * 1.2f, 0.5f, -s * PIf * 0.6f, 0};
        case 7: return {rng_.range(260, 340), -s * 0.8f, 0.2f, s * PIf * 0.5f, 0};
        default: return {rng_.range(200, 300), 0, 0.35f, s * PIf, 0};           // yarım burgu
    }
}

void Track::extendTo(double s) {
    while (end() < s) push(pick());
}

void Track::trimBefore(double s) {
    while (frames_.size() > 8 && (base_ + 4) * DS < s) {
        frames_.pop_front();
        base_ += 1;
    }
    while (!gaps_.empty() && gaps_.front().b < s) gaps_.erase(gaps_.begin());
}

Frame Track::at(double s) const {
    double q = s / DS - base_;
    q = std::max(0.0, std::min(q, double(frames_.size()) - 1.001));
    size_t i = size_t(q);
    float t = float(q - double(i));
    const Frame &a = frames_[i], &b = frames_[i + 1];
    Frame o;
    o.p = {a.p.x + (b.p.x - a.p.x) * t, a.p.y + (b.p.y - a.p.y) * t, a.p.z + (b.p.z - a.p.z) * t};
    o.f = normalize(lerp(a.f, b.f, t));
    o.u = normalize(lerp(a.u, b.u, t));
    o.r = normalize(cross(o.f, o.u));
    o.u = cross(o.r, o.f);
    return o;
}

bool Track::solid(double s) const {
    for (const Gap& g : gaps_)
        if (s > g.a && s < g.b) return false;
    return true;
}

double Track::clearOfGaps(double s, double before, double after) const {
    for (const Gap& g : gaps_)
        if (g.b + before > s && g.a - after < s) s = g.b + before;
    return s;
}
