// Sonsuz, bükülen yol. Oyun mantığı düz "yol uzayında" (s, x, h) çalışır;
// bu sınıf o koordinatları uzaydaki gerçek konuma çevirir.
#pragma once
#include <deque>
#include <vector>
#include "mathx.hpp"

struct Frame {
    D3 p;
    V3 f, r, u;  // ileri, sağ, yukarı
};

class Track {
public:
    static constexpr double DS = 2.0;      // örnekler arası mesafe (m)
    static constexpr float HALF_W = 10.0f; // yolun yarı genişliği

    struct Gap { double a, b; };

    void reset(uint64_t seed);
    void extendTo(double s);
    void trimBefore(double s);

    Frame at(double s) const;
    D3 point(double s, float x, float h) const {
        Frame fr = at(s);
        return fr.p + fr.r * x + fr.u * h;
    }

    void addGap(double a, double b) { gaps_.push_back({a, b}); }
    bool solid(double s) const;
    // [s - once, s + sonra] aralığı bir boşluğa değiyorsa, boşluğu aşan ilk uygun konum.
    double clearOfGaps(double s, double before, double after) const;
    double end() const { return (base_ + double(frames_.size()) - 1) * DS; }
    double begin() const { return base_ * DS; }

private:
    struct Seg { float len, yaw, pitch, roll, slide; };
    void push(const Seg& g);
    Seg pick();

    std::deque<Frame> frames_;
    double base_ = 0;
    std::vector<Gap> gaps_;
    Rng rng_;
    int last_ = -1;
    int count_ = 0;
};
