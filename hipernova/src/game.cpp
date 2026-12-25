#include "game.hpp"

static constexpr float W = Track::HALF_W;
static constexpr float GRAV = 44.0f;
static constexpr float SHIP_HW = 0.8f, SHIP_HL = 1.5f;

void Game::reset(uint64_t seed) {
    p = Player{};
    boss = Boss{};
    ents.clear();
    bolts.clear();
    events.clear();
    pending_.clear();
    safe_.clear();
    zones.clear();
    tunnels.clear();
    score = 0;
    orbs = combo = bestCombo = smashes = nearMisses = bosses = 0;
    comboT = orbChainT = 0;
    orbChain = 0;
    std::fill(up, up + UP_COUNT, 0);
    zone = 0;
    time = 0;
    timeScale = 1;
    slowT = stopT = 0;
    slowAmt = 1;
    over = false;
    overT = 0;
    wingT_ = grindT_ = 0;
    portalsOut_ = false;
    lastPat_ = -1;
    patN_ = 0;
    nextId_ = 1;
    lastSafe_ = 0;
    rng_ = Rng(seed);
    track.reset(seed);
    p.s = 0;
    p.speed = 40;
    zoneStart = 0;
    zoneLen = 62 * 42;
    zones.push_back({-1e9, 0});
    node(-100, 0);
    node(90, 0);
    cursor_ = 130;
    spawnAhead();
}

float Game::cruise() const {
    return std::min(62.0f + 8.0f * zone + 9.0f * zoneProgress(), 132.0f);
}
float Game::rowDist() const { return cruise() * lerp(1.0f, 0.62f, diff()); }

float Game::safeX(double s) const {
    if (safe_.empty()) return 0;
    if (s <= safe_.front().first) return safe_.front().second;
    for (size_t i = safe_.size() - 1; i > 0; i--) {
        if (s >= safe_[i].first) return safe_[i].second;
        if (s >= safe_[i - 1].first) {
            const auto &a = safe_[i - 1], &b = safe_[i];
            return lerp(a.second, b.second, smooth(float((s - a.first) / (b.first - a.first))));
        }
    }
    return safe_.front().second;
}

int Game::zoneAt(double s) const {
    int z = 0;
    for (const auto& q : zones)
        if (s >= q.first) z = q.second;
    return z;
}

Entity& Game::add(Ent t, double s, float x, float h, float hw, float hh, float hl) {
    Entity e;
    e.type = t;
    e.s = s;
    e.x = e.x0 = x;
    e.h = h;
    e.hw = hw;
    e.hh = hh;
    e.hl = hl;
    e.id = nextId_++;
    pending_.push_back(e);
    return pending_.back();
}

// ---------------------------------------------------------------- puan/kombo

static const int kTiers[] = {10, 25, 50, 80, 120, 170, 240};

void Game::addCombo(int n, float x, float h) {
    int before = combo;
    combo += n;
    comboT = COMBO_TIME;
    bestCombo = std::max(bestCombo, combo);
    for (int i = 0; i < 7; i++)
        if (before < kTiers[i] && combo >= kTiers[i]) emit(Ev::Tier, p.s, x, h, float(kTiers[i]), i);
}

void Game::addHyper(float v) {
    if (hyper() || over) return;
    p.hyper += v;
    if (p.hyper >= 100) {
        p.hyper = 100;
        p.hyperT = 7.0f + 2.0f * up[UP_HYPER];
        emit(Ev::HyperStart, p.s, p.x, p.h);
        slow(0.25f, 0.45f);
    }
}

void Game::fireBolts(int n, uint32_t target, float dmg) {
    for (int i = 0; i < n; i++) {
        float a = rng_.range(0.1f, PIf - 0.1f);
        bolts.push_back({p.s + 1, p.x, p.h + 0.8f, std::cos(a) * 22, std::sin(a) * 18, 0, target, dmg});
    }
    emit(Ev::Bolt, p.s, p.x, p.h, float(n));
}

void Game::smash(Entity& e, bool byDash) {
    if (e.dead) return;
    e.dead = true;
    smashes++;
    bool wall = e.type == Ent::Wall || e.type == Ent::Mover || e.type == Ent::LowBar;
    addCombo(2, e.x, e.h);
    addScore(e.type == Ent::Drone ? 250 : wall ? 180 : 120);
    if (byDash) p.energy = std::min(100.0f, p.energy + 11);
    addHyper(e.type == Ent::Drone ? 5.0f : 3.5f);
    emit(e.type == Ent::Drone ? Ev::DroneKill : wall ? Ev::WallSmash : Ev::Smash, e.s, e.x, e.h, float(mult()), e.kind);
    if (!hyper() && byDash) stopT = std::max(stopT, 0.035f);
    if (boss.active && !boss.dying) fireBolts(3, 0, 1.5f);
    if (up[UP_CHAIN] && e.type != Ent::Wall) {
        // Zincir: yakındaki kristaller de patlar.
        float r = 6.0f + 5.0f * up[UP_CHAIN];
        Ent t = e.type;
        double s = e.s;
        float x = e.x;
        for (auto& o : ents)
            if (!o.dead && (o.type == Ent::Crystal || o.type == Ent::Drone) && (t == Ent::Crystal || t == Ent::Drone) &&
                std::hypot(float(o.s - s), o.x - x) < r)
                smash(o, false);
    }
}

void Game::hurt(const char*) {
    if (p.invuln > 0 || hyper() || over) return;
    p.shields--;
    p.invuln = 1.8f;
    if (combo >= 5) emit(Ev::ComboBreak, p.s, p.x, p.h, 0, combo);
    combo = combo / 3;
    orbChain = 0;
    p.speed *= 0.62f;
    stopT = 0.09f;
    slow(0.35f, 0.5f);
    emit(Ev::Hit, p.s, p.x, p.h, 0, p.shields);
    if (p.shields <= 0) {
        over = true;
        slow(0.18f, 1.6f);
        emit(Ev::GameOver, p.s, p.x, p.h);
    }
}

// ---------------------------------------------------------------- adım

void Game::step(const Input& in, float realDt) {
    realDt = std::min(realDt, 0.05f);
    float target = 1;
    if (slowT > 0) {
        slowT -= realDt;
        target = slowAmt;
    } else {
        slowAmt = 1;
    }
    timeScale = target < timeScale ? damp(timeScale, target, 30, realDt) : damp(timeScale, target, 6, realDt);
    float ts = timeScale;
    if (stopT > 0) {
        stopT -= realDt;
        ts = 0.04f;
    }
    if (over) overT += realDt;
    float dt = realDt * ts;
    int n = std::max(1, int(std::ceil(dt / (1.0f / 120.0f))));
    for (int i = 0; i < n; i++) sub(dt / n, in, in.jump && i == 0, in.dash && i == 0);
}

void Game::sub(float dt, const Input& in, bool jump, bool dash) {
    if (dt <= 0) return;
    double prevS = p.s;
    if (!over) {
        time += dt;
        movePlayer(dt, in, jump, dash);
        if (comboT > 0) {
            comboT -= hyper() ? 0 : dt;
            if (comboT <= 0) {
                if (combo >= 10) emit(Ev::ComboBreak, p.s, p.x, p.h, 1, combo);
                combo = 0;
            }
        }
        if (orbChainT > 0 && (orbChainT -= dt) <= 0) orbChain = 0;
        score += (p.s - prevS) * mult() * 0.5;
    } else {
        p.speed = damp(p.speed, 0, 1.6f, dt);
        p.s += p.speed * dt;
        p.h += p.vh * dt;
        p.vh -= 8 * dt;
    }
    updateEntities(dt, prevS);
    updateBolts(dt);
    updateBoss(dt);
    spawnAhead();
    track.trimBefore(p.s - 90);
}

void Game::movePlayer(float dt, const Input& in, bool jump, bool dash) {
    // --- hız ---
    float target = cruise();
    if (hyper()) target *= 1.45f;
    if (p.boostT > 0) target += 26;
    if (p.dashT > 0) target += 46;
    p.speed = damp(p.speed, target, p.speed < target ? (p.dashT > 0 ? 16.0f : 2.6f) : 2.2f, dt);
    p.boostT = std::max(0.0f, p.boostT - dt);
    p.dashT = std::max(0.0f, p.dashT - dt);
    p.invuln = std::max(0.0f, p.invuln - dt);
    p.energy = std::min(100.0f, p.energy + (hyper() ? 30.0f : 6.5f) * dt);
    if (p.hyperT > 0) {
        p.hyperT -= dt;
        p.hyper = 100 * sat(p.hyperT / (7.0f + 2.0f * up[UP_HYPER]));
        if (p.hyperT <= 0) {
            p.hyperT = 0;
            p.hyper = 0;
            p.invuln = 1.6f;
            // Hiper biterken önü şok dalgasıyla temizle: haksız çarpışma olmasın.
            for (auto& e : ents)
                if (!e.dead && e.s > p.s && e.s < p.s + 75 &&
                    (e.type == Ent::Wall || e.type == Ent::Mover || e.type == Ent::Crystal || e.type == Ent::Drone || e.type == Ent::LowBar || e.type == Ent::Plasma))
                    smash(e, false);
            p.hyper = 0;
            emit(Ev::HyperEnd, p.s, p.x, p.h);
        }
    }

    // --- atılma ---
    if (dash && p.dashT <= 0.08f) {
        if (p.energy >= dashCost() || hyper()) {
            if (!hyper()) p.energy -= dashCost();
            p.dashT = DASH_TIME;
            emit(Ev::Dash, p.s, p.x, p.h);
        } else {
            emit(Ev::NoEnergy, p.s, p.x, p.h);
        }
    }

    // --- yanal hareket ---
    float latMax = 28.0f + p.speed * 0.07f;
    float steer = clampf(in.steer, -1, 1);
    p.vx = damp(p.vx, steer * latMax, p.grounded ? 15.0f : 9.0f, dt);
    p.x += p.vx * dt;
    float lim = W - 1.0f;
    p.grinding = false;
    if (std::fabs(p.x) > lim) {
        p.x = clampf(p.x, -lim, lim);
        if (p.vx * p.x > 0) p.vx = 0;
        if (p.grounded && steer * p.x > 0) p.grinding = true;
    }
    if (p.grinding) {
        grindT_ += dt;
        score += 90 * dt * mult();
        if (grindT_ > 0.35f) {
            grindT_ = 0;
            addCombo(1, p.x, p.h);
            addHyper(1.2f);
        }
    }

    // --- zıplama / yerçekimi ---
    bool overGap = !track.solid(p.s);
    if (jump) {
        if (p.grounded || p.jumps < 1 + up[UP_JUMP]) {
            bool air = !p.grounded;
            p.vh = 18.0f;
            p.grounded = false;
            p.jumps++;
            if (air) p.flipV = TAU / 0.5f;
            else if (std::fabs(p.vx) > 9) p.spinV = (p.vx > 0 ? 1.0f : -1.0f) * TAU / 0.6f;
            emit(Ev::Jump, p.s, p.x, p.h, 0, p.jumps);
        }
    }
    if (!p.grounded) {
        float g = p.launched ? 30.0f : (p.vh > 0 && !in.jumpHeld ? GRAV * 1.35f : GRAV);
        p.vh -= g * dt;
        p.h += p.vh * dt;
        if (p.launched && overGap && p.h < 0.6f) {  // fırlatma rampası boşluğu her zaman geçirir
            p.h = 0.6f;
            p.vh = std::max(p.vh, 0.0f);
        }
        if (p.h <= 0 && !overGap && p.h > -2.5f) {
            float impact = -p.vh;
            p.h = 0;
            p.vh = 0;
            p.grounded = true;
            p.launched = false;
            p.jumps = 0;
            emit(Ev::Land, p.s, p.x, 0, impact);
        } else if (p.h < -4) {
            emit(Ev::Fall, p.s, p.x, p.h);
            p.invuln = 0;
            hurt("bosluk");
            p.h = 0.6f;
            p.vh = 16;
            p.launched = true;
            p.jumps = 1;
        }
    } else if (overGap) {
        p.grounded = false;
        p.vh = 0;
        p.jumps = 1;
    }

    // Gösteri dönüşleri: tam tura oturunca durur.
    auto turn = [&](float& a, float& v) {
        if (v == 0) return;
        a += v * dt;
        if (std::fabs(a) >= TAU) { a = 0; v = 0; }
    };
    turn(p.spin, p.spinV);
    turn(p.flip, p.flipV);

    p.s += p.speed * dt;

    // --- kanat dronu ---
    if (up[UP_WING] && !over) {
        wingT_ -= dt;
        if (wingT_ <= 0) {
            wingT_ = 1.3f / up[UP_WING];
            if (boss.active && !boss.dying) {
                fireBolts(2, 0, 1.5f);
            } else {
                const Entity* best = nullptr;
                for (const auto& e : ents)
                    if (!e.dead && (e.type == Ent::Crystal || e.type == Ent::Drone) && e.s > p.s + 25 && e.s < p.s + 160 && (!best || e.s < best->s))
                        best = &e;
                if (best) fireBolts(1, best->id, 1);
            }
        }
    }
}

// ---------------------------------------------------------------- varlıklar

void Game::updateEntities(float dt, double prevS) {
    const float magnet = (hyper() ? 11.0f : 3.0f) + 3.0f * up[UP_MAGNET];
    for (size_t i = 0; i < ents.size(); i++) {
        Entity& e = ents[i];
        if (e.dead) continue;
        e.t += dt;
        if (e.sv != 0) e.s += e.sv * dt;
        if (e.amp != 0) e.x = e.x0 + e.amp * std::sin(e.t * e.freq + e.phase);
        if (over) continue;

        float ds = float(e.s - p.s);
        float dx = e.x - p.x, dh = e.h - (p.h + 0.7f);

        // Işın: yol boyunca uzanan şerit, önce uyarır sonra ateşler.
        if (e.type == Ent::Beam) {
            const float warn = 1.0f, fire = 0.75f;
            e.s = p.s;
            if (e.t >= warn && !e.passed) { e.passed = true; emit(Ev::BeamFire, p.s + 20, e.x, 1); }
            if (e.t >= warn && e.t < warn + fire && std::fabs(dx) < e.hw + SHIP_HW * 0.6f) hurt("isin");
            if (e.t > warn + fire + 0.25f) e.dead = true;
            continue;
        }
        if (ds > 40 && e.pull <= 0) continue;

        if (e.type == Ent::Orb || e.type == Ent::Heart) {
            float d = std::sqrt(dx * dx + dh * dh);
            if (e.pull <= 0 && ds < 5 + p.speed * 0.1f && ds > -4 && d < magnet) e.pull = 0.001f;
            if (e.pull > 0) {
                e.pull += dt;
                float k = 1 - std::exp(-(10 + e.pull * 60) * dt);
                e.s += (p.s + 0.5 - e.s) * k;
                e.x += (p.x - e.x) * k;
                e.x0 = e.x;
                e.h += (p.h + 0.7f - e.h) * k;
                ds = float(e.s - p.s);
                dx = e.x - p.x;
                dh = e.h - (p.h + 0.7f);
            }
            if (std::fabs(ds) < 2.4f && std::fabs(dx) < 1.5f && std::fabs(dh) < 1.5f) {
                e.dead = true;
                if (e.type == Ent::Heart) {
                    p.shields = std::min(p.maxShields, p.shields + 1);
                    addScore(500);
                    addCombo(3, e.x, e.h);
                    emit(Ev::Heart, e.s, e.x, e.h);
                } else {
                    orbs++;
                    orbChain++;
                    orbChainT = 1.3f;
                    addCombo(1, e.x, e.h);
                    addScore(10 * (1 + 0.5 * up[UP_GOLD]));
                    p.energy = std::min(100.0f, p.energy + 3.0f);
                    addHyper(0.7f);
                    emit(Ev::Orb, e.s, e.x, e.h, 0, orbChain);
                    if (boss.active && !boss.dying && boss.dist < 150) fireBolts(1, 0, 1);
                }
            }
            continue;
        }

        // Kesişim: bu alt adımda taranan aralık.
        bool sOver = e.s - e.hl < p.s + SHIP_HL && e.s + e.hl > prevS - SHIP_HL;
        float gx = std::fabs(dx) - e.hw - SHIP_HW;
        float gh = std::fabs(dh) - e.hh - 0.45f;

        switch (e.type) {
            case Ent::Ring:
                if (!e.passed && ds < 0.5f) {
                    e.passed = true;
                    if (std::fabs(dx) < e.hw && std::fabs(dh) < e.hh + 0.6f) {
                        e.dead = true;
                        addCombo(2, e.x, e.h);
                        addScore(80);
                        addHyper(2);
                        p.energy = std::min(100.0f, p.energy + 5);
                        emit(Ev::Ring, e.s, e.x, e.h, 0, e.kind);
                    }
                }
                break;
            case Ent::Boost:
                if (!e.passed && sOver && gx < 0.4f && p.h < 1.2f) {
                    e.passed = true;
                    p.boostT = 1.1f;
                    p.speed += 14;
                    addScore(50);
                    addCombo(1, e.x, e.h);
                    p.energy = std::min(100.0f, p.energy + 8);
                    emit(Ev::Boost, e.s, e.x, e.h);
                }
                break;
            case Ent::JumpPad:
                if (!e.passed && ds < 1) {
                    e.passed = true;
                    // Uçuş süresi boşluğu ve iniş payını kapsayacak şekilde seçilir.
                    float T = clampf(e.amp == 0 ? e.freq / p.speed : 1, 1.0f, 2.3f);
                    p.vh = 30.0f * T * 0.5f;
                    p.grounded = false;
                    p.launched = true;
                    p.jumps = 1;
                    p.flipV = TAU / (T * 0.8f);
                    addScore(100);
                    addCombo(1, p.x, p.h);
                    emit(Ev::Launch, e.s, p.x, p.h, T);
                }
                break;
            case Ent::Portal:
                if (!e.passed && ds < 0.5f) {
                    // En yakın kapı seçilir, diğerleri söner.
                    int best = -1;
                    float bd = 1e9f;
                    for (size_t j = 0; j < ents.size(); j++)
                        if (ents[j].type == Ent::Portal && !ents[j].dead && std::fabs(ents[j].x - p.x) < bd) {
                            bd = std::fabs(ents[j].x - p.x);
                            best = int(j);
                        }
                    int k = ents[best].kind;
                    up[k]++;
                    if (k == UP_SHIELD) {
                        p.maxShields = std::min(6, p.maxShields + 1);
                        p.shields = std::min(p.maxShields, p.shields + 2);
                    }
                    for (auto& o : ents)
                        if (o.type == Ent::Portal) { o.passed = true; o.dead = true; }
                    zone++;
                    zoneStart = p.s;
                    zoneLen = cruise() * 42;
                    portalsOut_ = false;
                    p.boostT = 1.5f;
                    addCombo(5, p.x, p.h);
                    addScore(1000);
                    emit(Ev::Zone, p.s, p.x, p.h, 0, k);
                    slow(0.3f, 0.35f);
                }
                break;
            default: {
                // Engeller
                bool breakable = e.type == Ent::Crystal || e.type == Ent::Drone || e.type == Ent::Plasma;
                if (hyper()) {
                    // Hiper modda geminin çevresi her şeyi kırar.
                    if (sOver && gx < 1.4f && gh < 1.4f) { smash(e, false); break; }
                } else if (breakable && dashing()) {
                    if (sOver && gx < 0.9f && gh < 1.0f) { smash(e, true); break; }
                } else if (sOver && gx < 0 && gh < 0) {
                    bool can = p.invuln <= 0;
                    hurt("engel");
                    if (can && breakable) { e.dead = true; emit(Ev::Smash, e.s, e.x, e.h, 0, e.kind); }
                    e.passed = true;
                    break;
                }
                if (!e.passed && ds < -e.hl - SHIP_HL) {
                    e.passed = true;
                    bool side = gx > 0 && gx < 1.5f && gh < 0;
                    bool overTop = gh > 0 && gh < 0.8f && gx < 0;
                    if ((side || overTop) && p.invuln <= 0 && !hyper()) {
                        nearMisses++;
                        addCombo(3, e.x, e.h);
                        addScore(150);
                        p.energy = std::min(100.0f, p.energy + 14);
                        addHyper(6);
                        emit(Ev::NearMiss, p.s, p.x + (dx > 0 ? 0.9f : -0.9f), p.h + 0.7f, float(mult()), dx > 0 ? 1 : -1);
                        slow(0.5f, 0.12f);
                    }
                }
            }
        }
    }
    for (auto& e : pending_) ents.push_back(e);
    pending_.clear();
    double cut = p.s - 25;
    ents.erase(std::remove_if(ents.begin(), ents.end(), [&](const Entity& e) { return e.dead || e.s < cut; }), ents.end());
    while (safe_.size() > 4 && safe_[2].first < p.s - 50) safe_.erase(safe_.begin());
    while (!tunnels.empty() && tunnels.front().second < p.s - 60) tunnels.erase(tunnels.begin());
    while (zones.size() > 3 && zones[1].first < p.s - 200) zones.erase(zones.begin());
}

void Game::updateBolts(float dt) {
    for (auto& b : bolts) {
        b.t += dt;
        double ts;
        float tx, th;
        if (b.target == 0) {
            if (!boss.active) { b.t = 99; continue; }
            ts = boss.s; tx = boss.x; th = boss.h;
        } else {
            const Entity* e = nullptr;
            for (const auto& q : ents) if (q.id == b.target && !q.dead) { e = &q; break; }
            if (!e) { b.t = 99; continue; }
            ts = e->s; tx = e->x; th = e->h;
        }
        float remain = float(ts - b.s);
        float v = p.speed + 90 + b.t * 260;
        float eta = std::max(0.02f, remain / std::max(30.0f, v - (b.target == 0 ? p.speed : 0.0f)));
        float k = 1 - std::exp(-dt / std::max(0.03f, eta * 0.5f));
        b.vx = lerp(b.vx, (tx - b.x) / eta, k);
        b.vh = lerp(b.vh, (th - b.h) / eta, k);
        b.x += b.vx * dt;
        b.h += b.vh * dt;
        b.s += v * dt;
        if (b.s >= ts - 1) {
            b.t = 99;
            if (b.target == 0) {
                if (!boss.dying) {
                    boss.hp -= b.dmg;
                    boss.flash = 1;
                    addScore(25);
                    emit(Ev::BossHit, boss.s - 3, tx + (hashf(uint32_t(b.s * 91)) - 0.5f) * 5, th + (hashf(uint32_t(b.s * 57)) - 0.5f) * 4, boss.hp / boss.maxHp);
                }
            } else {
                for (auto& q : ents) if (q.id == b.target && !q.dead) { smash(q, false); break; }
            }
        }
    }
    bolts.erase(std::remove_if(bolts.begin(), bolts.end(), [](const Bolt& b) { return b.t > 4; }), bolts.end());
}

// ---------------------------------------------------------------- boss

void Game::updateBoss(float dt) {
    if (!boss.active) {
        if (!over && !portalsOut_ && p.s >= zoneStart + zoneLen) {
            boss = Boss{};
            boss.active = true;
            boss.kind = zone % 5;
            boss.maxHp = boss.hp = 125.0f + 48.0f * zone;
            boss.attackT = 3.0f;
            // Boss alanı temiz başlasın: uzaktaki engelleri kaldır, üretimi yakına çek.
            double keep = p.s + 230;
            for (auto& e : ents) if (e.s > keep && e.type != Ent::JumpPad) e.dead = true;  // rampa kalmalı: uçurumu o geçirir
            while (safe_.size() > 2 && safe_.back().first > keep) safe_.pop_back();
            node(keep + 5, safe_.back().second);
            lastSafe_ = safe_.back().second;
            cursor_ = keep + 60;
            emit(Ev::BossIn, p.s + 60, 0, 6, 0, boss.kind);
        }
        return;
    }
    boss.t += dt;
    boss.flash = std::max(0.0f, boss.flash - dt * 7);
    boss.dist = damp(boss.dist, 50, 1.5f, dt);
    boss.s = p.s + boss.dist;
    if (!boss.dying) {
        boss.x = std::sin(boss.t * 0.9f) * 5.5f;
        boss.h = 7.6f + std::sin(boss.t * 1.7f) * 1.2f;
        if (boss.hp <= 0) {
            boss.dying = true;
            boss.dieT = 0;
            bosses++;
            slow(0.22f, 1.5f);
            addScore(5000);
            addCombo(15, boss.x, boss.h);
            for (auto& e : ents) {
                if (e.dead || e.s < p.s) continue;
                if (e.type == Ent::Beam || e.type == Ent::Plasma) e.dead = true;
                else if (e.type != Ent::Orb && e.type != Ent::Heart && e.type != Ent::JumpPad && e.type != Ent::Boost && e.type != Ent::Ring) {
                    e.dead = true;
                    add(Ent::Orb, e.s, e.x, 1.1f, 0.4f, 0.4f, 0.4f);
                }
            }
            emit(Ev::BossDie, boss.s, boss.x, boss.h, 0, boss.kind);
            spawnPortals();
            return;
        }
        if (over) return;
        boss.attackT -= dt;
        if (boss.attackT <= 0) {
            boss.attackN++;
            float quick = lerp(1.0f, 0.65f, diff());
            int mode = (boss.attackN + boss.kind) % 3;
            if (mode == 0) {
                // Işın: güvenli şeridin dışında kalan bantları tarar.
                float sx = safeX(p.s + p.speed * 1.3);
                int n = 0;
                for (float bx = -8; bx <= 8.1f; bx += 4)
                    if (std::fabs(bx - sx) > 4.2f && n < 3 && rng_.chance(0.8f)) {
                        Entity& e = add(Ent::Beam, p.s, bx, 1, 1.5f, 4, 1);
                        (void)e;
                        n++;
                    }
                if (n) emit(Ev::BeamWarn, p.s, 0, 1);
                boss.attackT = 2.6f * quick;
            } else {
                // Plazma: gemiye doğru süzülen toplar. Atılınca kırılır.
                int n = mode == 1 ? 3 : 5;
                for (int i = 0; i < n; i++) {
                    float tx = clampf((i - (n - 1) * 0.5f) * (18.0f / n) + rng_.sym(1.0f), -8.5f, 8.5f);
                    Entity& e = add(Ent::Plasma, boss.s - 4, tx, 1.3f, 0.95f, 0.95f, 0.95f);
                    e.sv = p.speed * 0.45f;
                    e.kind = i;
                }
                emit(Ev::BossShot, boss.s, boss.x, boss.h);
                boss.attackT = 2.3f * quick;
            }
        }
    } else {
        boss.dieT += dt;
        if (boss.dieT > 1.4f) boss.active = false;
    }
}

void Game::spawnPortals() {
    portalsOut_ = true;
    double s = std::max(cursor_, p.s + 200) + cruise() * 2.2;
    s = track.clearOfGaps(s, 160, 160) + 40;
    int ids[3];
    for (int i = 0; i < 3; i++) {
        bool ok;
        do {
            ids[i] = rng_.i(0, UP_COUNT - 1);
            ok = true;
            for (int j = 0; j < i; j++) ok &= ids[j] != ids[i];
            if (ids[i] == UP_JUMP && up[UP_JUMP] >= 2) ok = false;
            if (ids[i] == UP_DASH && up[UP_DASH] >= 4) ok = false;
        } while (!ok);
    }
    for (int i = 0; i < 3; i++) add(Ent::Portal, s, (i - 1) * 6.6f, 2.8f, 3.0f, 3.0f, 0.5f).kind = ids[i];
    node(cursor_ + 1, lastSafe_);
    node(s - 60, 0);
    node(s + 60, 0);
    orbLine(cursor_ + 10, s - 50, 9);
    zones.push_back({s, zone + 1});
    lastSafe_ = 0;
    cursor_ = s + cruise() * 1.8;
}

// ---------------------------------------------------------------- üretici

float Game::nextSafe(float reach) {
    float x;
    int guard = 0;
    do {
        x = lastSafe_ + rng_.sym(reach);
    } while ((std::fabs(x) > W - 2.6f || std::fabs(x - lastSafe_) < 1.5f) && ++guard < 30);
    x = clampf(x, -(W - 2.6f), W - 2.6f);
    lastSafe_ = x;
    return x;
}

void Game::orbLine(double a, double b, float step, float h) {
    for (double s = a; s < b; s += step) add(Ent::Orb, s, safeX(s), h, 0.4f, 0.4f, 0.4f);
}

void Game::spawnAhead() {
    track.extendTo(p.s + VIEW + 200);
    if (over) return;
    bool bossOn = boss.active && !boss.dying;
    double horizon = p.s + (bossOn ? 300 : VIEW + 40);
    int guard = 0;
    while (cursor_ < horizon && guard++ < 40) {
        // Bölge sonuna yaklaşınca yeni desen üretme: boss gelecek.
        if (bossOn) bossPattern();
        else pattern();
    }
    track.extendTo(cursor_ + 60);
}

void Game::bossPattern() {
    float row = std::max(rowDist(), 48.0f);
    int k = rng_.i(0, 3);
    // Daha önce açılmış bir uçurum varsa rampa + iniş alanını boş bırak.
    double free = track.clearOfGaps(cursor_, 70, row * 1.5 + 110);
    if (free > cursor_) {
        node(cursor_, lastSafe_);
        node(free, lastSafe_);
        cursor_ = free + row * 0.5;
        return;
    }
    double c = cursor_;
    float x = nextSafe(9);
    node(c, x);
    if (k == 1) {
        add(Ent::LowBar, c + row * 0.5, 0, 0.75f, W, 0.4f, 0.4f);
    } else if (k == 2) {
        for (float bx = -8; bx <= 8.1f; bx += 4)
            if (std::fabs(bx - x) > CLEAR + 1.4f) add(Ent::Crystal, c, bx, 1.4f, 1.1f, 1.4f, 0.9f).kind = rng_.i(0, 2);
    }
    cursor_ = c + row * (k == 1 ? 1.4 : 1.0);
    node(cursor_ - row * 0.25, x);
    orbLine(c - row * 0.3, cursor_ - row * 0.3, 7.5f);
}

void Game::pattern() {
    const float d = diff();
    const float row = rowDist();
    const float reach = lerp(6.5f, 10.0f, d);
    int k;
    int guard = 0;
    do {
        k = rng_.i(0, 11);
        if (patN_ < 3) k = patN_ == 0 ? 0 : patN_ == 1 ? 4 : 2;  // öğretici sıra
    } while (guard++ < 20 && (k == lastPat_ || (patN_ < 8 && (k == 6 || k == 9))));
    if (k == 8 && cursor_ < p.s + VIEW + 12) k = 3;  // boşluk, ancak yol çizilmeden önce açılabilir
    lastPat_ = k;
    patN_++;
    double c = cursor_;
    const double c0 = c;

    auto crystal = [&](double s, float x, bool big) {
        Entity& e = add(Ent::Crystal, s, x, big ? 1.6f : 1.0f, big ? 1.35f : 1.0f, big ? 1.6f : 1.0f, 0.9f);
        e.kind = rng_.i(0, 2);
    };
    auto wall = [&](double s, float a, float b, float hh = 2.6f) {
        if (b - a < 0.8f) return;
        add(Ent::Wall, s, (a + b) * 0.5f, hh, (b - a) * 0.5f, hh, 0.8f);
    };

    switch (k) {
        case 0: {  // orb slalomu: nefes ve akış
            int n = 4;
            for (int i = 0; i < n; i++) node(c + i * row * 0.85, nextSafe(reach + 2));
            c += n * row * 0.85;
            node(c, lastSafe_);
            orbLine(c0, c, 6.0f);
            break;
        }
        case 1: {  // duvar slalomu
            int n = 3 + int(d * 3);
            for (int i = 0; i < n; i++, c += row) {
                float x = nextSafe(reach);
                node(c - row * 0.15, x);
                node(c + row * 0.15, x);
                bool left = x > 0;
                if (left) wall(c, std::max(-W, x - CLEAR - rng_.range(5, 12)), x - CLEAR - 0.15f);
                else wall(c, x + CLEAR + 0.15f, std::min(W, x + CLEAR + rng_.range(5, 12)));
                if (rng_.chance(0.35f + d * 0.4f)) {
                    float px = left ? x + CLEAR + rng_.range(1.2f, 3) : x - CLEAR - rng_.range(1.2f, 3);
                    if (std::fabs(px) < W - 1) wall(c, px - 0.8f, px + 0.8f, 3.2f);
                }
            }
            orbLine(c0 - row * 0.2, c - row * 0.6, 8);
            break;
        }
        case 2: {  // kristal tarlası
            int n = 3 + int(d * 2);
            for (int i = 0; i < n; i++, c += row * 0.8) {
                float x = nextSafe(reach);
                node(c - row * 0.12, x);
                node(c + row * 0.12, x);
                float off = rng_.sym(1.0f);
                for (float bx = -8.4f; bx <= 8.5f; bx += 2.8f)
                    if (std::fabs(bx + off - x) > CLEAR + 1.4f) crystal(c + rng_.sym(3), clampf(bx + off, -8.8f, 8.8f), rng_.chance(0.4f));
            }
            orbLine(c0 - row * 0.2, c - row * 0.6, 8);
            break;
        }
        case 3: {  // kristal zinciri: güvenli yolun yanında, açgözlüler için
            float x = nextSafe(reach);
            float cx = x > 0 ? x - rng_.range(5.5f, 7.5f) : x + rng_.range(5.5f, 7.5f);
            int n = 5 + int(d * 3);
            node(c - row * 0.2, x);
            for (int i = 0; i < n; i++) crystal(c + i * cruise() * 0.2, cx, i % 2 == 0);
            double e = c + n * cruise() * 0.2;
            for (double s = c; s < e; s += 7) add(Ent::Orb, s + 3, x, 1.1f, 0.4f, 0.4f, 0.4f);
            node(e, x);
            c = e + row * 0.6;
            break;
        }
        case 4: {  // alçak lazerler: zıpla
            int n = 2 + int(d * 2);
            float x = nextSafe(reach);
            node(c - row * 0.3, x);
            float gap = std::max(row, cruise() * 1.05f);
            for (int i = 0; i < n; i++, c += gap) {
                add(Ent::LowBar, c, 0, 0.75f, W, 0.4f, 0.4f);
                for (int j = -2; j <= 2; j++) {
                    float t = j / 2.5f;
                    add(Ent::Orb, c + j * cruise() * 0.12, x, 1.1f + 3.0f * (1 - t * t), 0.4f, 0.4f, 0.4f);
                }
            }
            node(c - gap * 0.4, x);
            break;
        }
        case 5: {  // kapı: duvardaki delikten geç
            int n = 2 + int(d * 2);
            for (int i = 0; i < n; i++, c += row * 1.15) {
                float x = nextSafe(reach);
                node(c - row * 0.2, x);
                node(c + row * 0.12, x);
                wall(c, -W, x - CLEAR - 0.1f, 3.2f);
                wall(c, x + CLEAR + 0.1f, W, 3.2f);
            }
            orbLine(c0 - row * 0.2, c - row * 0.7, 8);
            break;
        }
        case 6: {  // kayan duvarlar
            int n = 3;
            for (int i = 0; i < n; i++, c += row * 1.1) {
                float x = nextSafe(reach);
                node(c - row * 0.2, x);
                node(c + row * 0.15, x);
                bool left = x > 0;
                float a = left ? -W + 1.5f : x + CLEAR + 1.6f, b = left ? x - CLEAR - 1.6f : W - 1.5f;
                if (b - a > 1.0f) {
                    Entity& e = add(Ent::Mover, c, (a + b) * 0.5f, 2.4f, 1.45f, 2.4f, 1.45f);
                    e.amp = (b - a) * 0.5f;
                    e.freq = rng_.range(1.8f, 3.0f);
                    e.phase = rng_.range(0, TAU);
                }
            }
            orbLine(c0 - row * 0.2, c - row * 0.6, 8);
            break;
        }
        case 7: {  // halkalar: ritimle geç
            int n = 6;
            float x0 = lastSafe_, x1 = nextSafe(reach + 3);
            for (int i = 0; i < n; i++) {
                float t = float(i) / (n - 1);
                float x = lerp(x0, x1, smooth(t)) + std::sin(t * TAU) * 1.5f;
                x = clampf(x, -7, 7);
                node(c, x);
                add(Ent::Ring, c, x, 1.9f, 2.5f, 2.5f, 0.3f).kind = i;
                lastSafe_ = x;
                c += cruise() * 0.4;
            }
            c += row * 0.3;
            break;
        }
        case 8: {  // uçurum: fırlatma rampası + havada orb yayı
            float v = cruise();
            float T = 1.55f;
            double pad = c, a = pad + v * 0.28, b = pad + v * 1.15;
            float x = nextSafe(5);
            node(pad - 20, x);
            Entity& e = add(Ent::JumpPad, pad, 0, 0.1f, W, 0.2f, 2.5f);
            e.freq = v * T;  // hedef uçuş mesafesi
            track.addGap(a, b);
            float x2 = nextSafe(6);
            node(b, x2);
            for (int i = 0; i < 16; i++) {
                float t = (i + 1) / 17.0f;
                double s = pad + v * T * t;
                float h = 30.0f * T * T * 0.5f * t * (1 - t);
                add(Ent::Orb, s, safeX(s), h + 0.7f, 0.4f, 0.4f, 0.4f);
            }
            c = pad + v * (T + 0.75f);
            node(c - 10, x2);
            break;
        }
        case 9: {  // dron filosu
            float x = nextSafe(reach);
            node(c - row * 0.3, x);
            int n = 3 + int(d * 3);
            for (int i = 0; i < n; i++) {
                float side = i % 2 ? 1.0f : -1.0f;
                float ox = x + side * (CLEAR + 2.6f + (i / 2) * 2.4f);
                if (std::fabs(ox) > W - 1) continue;
                Entity& e = add(Ent::Drone, c + (i / 2) * 8.0, ox, 1.5f, 1.0f, 0.9f, 0.9f);
                e.amp = 0.9f;
                e.freq = 3.0f;
                e.phase = i * 0.8f;
                e.kind = i;
            }
            node(c + 24, x);
            orbLine(c - row * 0.4, c + 24, 8);
            c += 24 + row * 0.7;
            break;
        }
        case 10: {  // hız tüneli
            float v = cruise();
            tunnels.push_back({c, c + v * 3.0});
            for (int i = 0; i < 4; i++) {
                float x = nextSafe(5.5f);
                node(c, x);
                node(c + v * 0.15, x);
                add(Ent::Boost, c + v * 0.08, x, 0.05f, 1.7f, 0.2f, 3.2f);
                c += v * 0.75;
            }
            orbLine(c0 + 6, c, 6);
            break;
        }
        default: {  // karışık: kristal + alçak lazer + duvar
            int n = 3 + int(d * 3);
            for (int i = 0; i < n; i++) {
                float x = nextSafe(reach);
                node(c - row * 0.15, x);
                node(c + row * 0.1, x);
                if (i % 3 == 1) {
                    add(Ent::LowBar, c, 0, 0.75f, W, 0.4f, 0.4f);
                    c += std::max(row, cruise() * 0.95f);
                } else {
                    for (float bx = -8.4f; bx <= 8.5f; bx += 3.4f)
                        if (std::fabs(bx - x) > CLEAR + 1.5f) {
                            if (rng_.chance(0.5f)) crystal(c, bx, true);
                            else if (rng_.chance(0.6f)) wall(c, bx - 0.9f, bx + 0.9f, 2.8f);
                        }
                    c += row;
                }
            }
            orbLine(c0 - row * 0.2, c - row * 0.6, 9);
            break;
        }
    }
    // Ara sıra kalp (kalkan) ödülü.
    if (p.shields < p.maxShields && patN_ % 6 == 0) add(Ent::Heart, c - row * 0.2, clampf(-lastSafe_, -7.0f, 7.0f), 1.3f, 0.6f, 0.6f, 0.6f);
    node(c, lastSafe_);
    cursor_ = c + row * 0.35;
}

// ---------------------------------------------------------------- otomatik pilot

Input Game::bot(bool greedy) const {
    Input in;
    float tx = safeX(p.s + p.speed * 0.2f);
    for (const auto& e : ents)
        if (e.type == Ent::Portal && !e.dead && e.s - p.s < 220) {
            uint32_t h = hash32(uint32_t(zone * 77 + int(score) % 3));
            tx = (int(h % 3) - 1) * 6.6f;
            break;
        }
    const Entity* prey = nullptr;
    for (const auto& e : ents) {
        if (e.dead || e.passed) continue;
        float ds = float(e.s - p.s);
        if (ds < -2) continue;
        if (e.type == Ent::LowBar && ds > 0 && ds < p.speed * 0.2f && p.grounded) in.jump = true;
        if (greedy && (e.type == Ent::Crystal || e.type == Ent::Drone) && ds > 4 && ds < p.speed * 0.55f && p.energy > 45 && (!prey || ds < float(prey->s - p.s)))
            prey = &e;
        if ((e.type == Ent::Plasma || e.type == Ent::Crystal || e.type == Ent::Drone) && ds > 0 && ds < p.speed * 0.16f && std::fabs(e.x - p.x) < e.hw + 1.4f && e.h - e.hh < p.h + 1.2f)
            in.dash = true;
    }
    if (prey) {
        // Yol üstünde duvar yoksa kristalin peşine düş.
        bool blocked = false;
        for (const auto& e : ents)
            if (!e.dead && (e.type == Ent::Wall || e.type == Ent::Mover) && e.s > p.s && e.s < prey->s + p.speed * 0.5 &&
                std::fabs(e.x - prey->x) < e.hw + e.amp + 1.5f)
                blocked = true;
        if (!blocked) tx = prey->x;
    }
    for (const auto& e : ents)
        if (e.type == Ent::Beam && !e.dead && e.t < 1.8f && std::fabs(e.x - tx) < e.hw + 1.6f) tx = e.x + (p.x > e.x ? 1.0f : -1.0f) * (e.hw + 1.9f);
    tx = clampf(tx, -8.6f, 8.6f);
    in.steer = clampf((tx - p.x - p.vx * 0.045f) / 1.1f, -1, 1);
    in.jumpHeld = true;
    if (p.dashT > 0.1f) in.dash = false;
    return in;
}
