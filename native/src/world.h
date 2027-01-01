// Map grids (carved from solid rock), collision boxes, ray casts, A* paths and Source-style movement.
#pragma once
#include <vector>
#include <string>
#include <queue>
#include <cstring>
#include <cstdio>
#include "math.h"

struct Box { V3 mn, mx; };
struct Theme { V3 skyTop, skyLow, fog, sun, amb, sunDir, ground, floor, wall, brick, base, wood, metal, trim; };

struct Map {
    static const int N = 32; static constexpr float CELL = 2, WALL = 5, ROOF = 3.4f;
    const char* name; Theme th; char g[N][N];
    std::vector<Box> boxes, hash[N * N];
    char at(int i, int j) const { return i < 0 || j < 0 || i >= N || j >= N ? '#' : g[i][j]; }
    bool walkable(int i, int j) const { return at(i, j) && strchr(".rABLP", at(i, j)); }
    static V3 center(int i, int j) { return {(i + .5f) * CELL, 0, (j + .5f) * CELL}; }
    char cellChar(V3 p) const { return at((int)std::floor(p.x / CELL), (int)std::floor(p.z / CELL)); }
    char siteAt(V3 p) const { char c = cellChar(p); return c == 'A' || c == 'B' ? c : c == 'P' ? (p.x > N * CELL / 2 ? 'A' : 'B') : 0; }
    V3 randomCell(const char* set) const {
        std::vector<V3> l; for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) if (walkable(i, j) && strchr(set, g[i][j])) l.push_back(center(i, j));
        return l.empty() ? center(15, 15) : l[rand() % l.size()];
    }
    static float propHeight(char c) { switch (c) { case 'c': case 'b': return 1.15f; case 'C': return 2.4f; case 'k': return 2.6f; case 's': return .95f; case 'm': return 1; case 'F': return .9f; case 'P': return .3f; } return 0; }

    void build() {
        boxes.clear(); for (auto& h : hash) h.clear();
        for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
            char c = g[i][j]; float x = i * CELL, z = j * CELL, h = propHeight(c);
            auto add = [&](float ix, float y0, float iz, float y1) { boxes.push_back({{x + ix, y0, z + iz}, {x + CELL - ix, y1, z + CELL - iz}}); };
            if (c == '#') add(0, 0, 0, WALL); else if (c == 'r') add(0, ROOF, 0, ROOF + .3f); else if (c == 'c' || c == 'C') add(.35f, 0, .35f, h);
            else if (c == 'k' || c == 'F' || c == 'P') add(0, 0, 0, h); else if (c == 'b') add(.25f, 0, .25f, h); else if (c == 'm') add(.1f, 0, .5f, h); else if (c == 's') add(0, 0, .6f, h); else if (c == 'L') add(.9f, 0, .9f, 3);
        }
        for (auto& b : boxes)
            for (int j = (int)(b.mn.z / CELL); j <= std::min(N - 1, (int)((b.mx.z - .001f) / CELL)); j++)
                for (int i = (int)(b.mn.x / CELL); i <= std::min(N - 1, (int)((b.mx.x - .001f) / CELL)); i++) hash[j * N + i].push_back(b);
    }

    // Nearest hit of a unit ray against the boxes and the ground.
    bool ray(V3 o, V3 d, float mx, float* dist = nullptr, V3* normal = nullptr) const {
        for (int k = 0; k < 3; k++) if (std::fabs(d[k]) < 1e-9f) d[k] = 1e-9f;
        V3 inv{1 / d.x, 1 / d.y, 1 / d.z}; float best = mx; int axis = -1;
        if (d.y < 0 && -o.y * inv.y < best && o.y >= 0) { best = -o.y * inv.y; axis = 1; }
        int i = (int)std::floor(o.x / CELL), j = (int)std::floor(o.z / CELL), si = d.x > 0 ? 1 : -1, sj = d.z > 0 ? 1 : -1;
        float tx = ((i + (d.x > 0)) * CELL - o.x) * inv.x, tz = ((j + (d.z > 0)) * CELL - o.z) * inv.z, dx = std::fabs(CELL * inv.x), dz = std::fabs(CELL * inv.z), entry = 0;
        while (entry <= best) {
            if (i >= 0 && j >= 0 && i < N && j < N) for (const Box& b : hash[j * N + i]) {
                float t0 = -1e30f, t1 = 1e30f; int ax = 0;
                for (int k = 0; k < 3; k++) { float a = (b.mn[k] - o[k]) * inv[k], c = (b.mx[k] - o[k]) * inv[k], lo = std::min(a, c); if (lo > t0) { t0 = lo; ax = k; } t1 = std::min(t1, std::max(a, c)); }
                float t = std::max(t0, 0.f);
                if (t1 >= t && t < best) { best = t; axis = ax; }
            }
            if (tx < tz) { entry = tx; tx += dx; i += si; } else { entry = tz; tz += dz; j += sj; }
        }
        if (dist) *dist = best;
        if (normal) { *normal = {}; if (axis >= 0) (*normal)[axis] = d[axis] > 0 ? -1.f : 1.f; }
        return axis >= 0;
    }
    bool sight(V3 a, V3 b) const { V3 v = b - a; float l = len(v); return l < .01f || !ray(a, v * (1 / l), l - .05f); }
    const Box* overlap(V3 p, float h, float r) const {
        for (int j = std::max(0, (int)std::floor((p.z - r) / CELL)); j <= std::min(N - 1, (int)std::floor((p.z + r) / CELL)); j++)
            for (int i = std::max(0, (int)std::floor((p.x - r) / CELL)); i <= std::min(N - 1, (int)std::floor((p.x + r) / CELL)); i++)
                for (const Box& b : hash[j * N + i])
                    if (p.x + r > b.mn.x && p.x - r < b.mx.x && p.z + r > b.mn.z && p.z - r < b.mx.z && p.y + h > b.mn.y && p.y < b.mx.y) return &b;
        return nullptr;
    }

    std::vector<V3> path(V3 from, V3 to) const {
        auto cell = [](V3 p) { return (int)std::floor(p.z / CELL) * N + (int)std::floor(p.x / CELL); };
        int a = cell(from), b = cell(to); std::vector<V3> out;
        if (a < 0 || b < 0 || a >= N * N || b >= N * N) return out;
        float cost[N * N]; int prev[N * N]; for (int k = 0; k < N * N; k++) { cost[k] = 1e9f; prev[k] = -1; }
        std::priority_queue<std::pair<float, int>> q; q.push({0, a}); cost[a] = 0;
        while (!q.empty()) {
            int c = q.top().second; q.pop(); if (c == b) break;
            int ci = c % N, cj = c / N;
            for (int dj = -1; dj <= 1; dj++) for (int di = -1; di <= 1; di++) {
                int i = ci + di, j = cj + dj;
                if ((!di && !dj) || !walkable(i, j) || (di && dj && (!walkable(ci + di, cj) || !walkable(ci, cj + dj)))) continue;
                int n = j * N + i; float g2 = cost[c] + (di && dj ? 1.414f : 1);
                if (g2 < cost[n]) { cost[n] = g2; prev[n] = c; q.push({-(g2 + std::hypot((float)(i - b % N), (float)(j - b / N))), n}); }
            }
        }
        if (prev[b] < 0) return out;
        for (int c = b; c != a; c = prev[c]) out.push_back(center(c % N, c / N));
        std::reverse(out.begin(), out.end());
        return out;
    }
};

struct Body { V3 pos, vel; bool ground = true; float height = 1.8f, eye = 1.62f, dip = 0; };
namespace Move {
static const float RUN = 4.8f, ACCEL = 5.5f, FRICTION = 5.2f, STOP = 1.5f, AIRACCEL = 14, AIRCAP = .6f, GRAVITY = 15.2f, JUMP = 5.6f, STEP = .35f, R = .35f, STAND = 1.8f, DUCK = 1.25f, MAXHOP = 9.5f;
// Returns fall speed on the tick the body lands.
inline float step(Body& b, V3 wish, float maxSpeed, bool jump, bool crouch, const Map& m, float dt, bool* jumped = nullptr) {
    float l = std::hypot(wish.x, wish.z); wish = l > 0 ? V3{wish.x / l, 0, wish.z / l} : V3{};
    float speed = maxSpeed * std::min(1.f, l), target = crouch ? DUCK : STAND;
    // the hull height eases toward the target so crouching is a smooth motion, and standing waits for headroom
    float h = b.height + clampf(target - b.height, -4.2f * dt, 3.4f * dt);
    if (h < b.height || !m.overlap(b.pos, h, R)) b.height = h;
    auto accelerate = [&](float s, float a, float frame) { float add = s - (b.vel.x * wish.x + b.vel.z * wish.z); if (add > 0) b.vel += wish * std::min(add, a * frame * dt); };
    bool did = false;
    if (b.ground && jump) { b.vel.y = JUMP; b.ground = false; did = true; }   // jumping on the landing tick skips friction
    if (b.ground) {
        float v = std::hypot(b.vel.x, b.vel.z);
        if (v > 0) { float s = std::max(0.f, v - std::max(v, STOP) * FRICTION * dt) / v; b.vel.x *= s; b.vel.z *= s; }
        accelerate(speed, ACCEL, std::max(speed, STOP));
    } else accelerate(std::min(speed, AIRCAP), AIRACCEL, speed);
    float f = std::hypot(b.vel.x, b.vel.z); if (f > MAXHOP) { b.vel.x *= MAXHOP / f; b.vel.z *= MAXHOP / f; }
    b.vel.y -= GRAVITY * dt;
    bool was = b.ground; b.ground = false;
    for (int axis = 0; axis < 3; axis += 2) {
        float d = b.vel[axis] * dt; if (d == 0) continue;
        b.pos[axis] += d;
        const Box* hit = m.overlap(b.pos, b.height, R); if (!hit) continue;
        float up = hit->mx.y - b.pos.y;
        if (was && !did && up > 0 && up <= STEP && !m.overlap({b.pos.x, hit->mx.y + .001f, b.pos.z}, b.height, R)) { b.pos.y = hit->mx.y + .001f; b.dip += up; }
        else { b.pos[axis] -= d; b.vel[axis] = 0; }
    }
    b.pos.y += b.vel.y * dt;
    const Box* under = m.overlap(b.pos, b.height, R); float landed = 0;
    if (under || b.pos.y <= 0) {
        if (b.vel.y <= 0) { landed = -b.vel.y; b.pos.y = under ? under->mx.y + .001f : 0; b.ground = true; } else b.pos.y = under->mn.y - b.height - .001f;
        b.vel.y = 0;
    }
    if (!was && b.ground && landed > 3) b.dip -= std::min(.14f, landed * .018f);   // knees give on landing
    b.dip *= std::exp(-dt * 10);
    b.eye = b.height * .9f + (b.dip < 0 ? b.dip : -b.dip);
    if (jumped) *jumped = did;
    return was ? 0 : landed;
}
}

static const int NMAPS = 4;   // playable maps; the training yard follows them
inline Map* maps() {
    static Map all[NMAPS + 1];
    static bool done = false; if (done) return all; done = true;
    auto C = [](int h) { return V3{(h >> 16) / 255.f, ((h >> 8) & 255) / 255.f, (h & 255) / 255.f}; };
    auto make = [&](int n, const char* name, Theme th, const char* open, const char* roof, const char* props) {
        Map& m = all[n]; m.name = name; m.th = th; memset(m.g, '#', sizeof m.g);
        auto fill = [&](char ch, const char* spec) {
            int x, z, w, h, used;
            while (*spec) {
                w = h = 1;
                if (sscanf(spec, " %d,%d%n", &x, &z, &used) < 2) break;
                spec += used; if (sscanf(spec, ",%d%n", &w, &used) == 1) { spec += used; if (sscanf(spec, ",%d%n", &h, &used) == 1) spec += used; }
                for (int j = z; j < z + h; j++) for (int i = x; i < x + w; i++) m.g[i][j] = ch;
            }
        };
        if (n < NMAPS) { fill('.', "11,26,10,5 12,2,8,5 2,2,8,8 22,2,8,8 9,3,3,3 20,3,3,3"); }
        fill('.', open); fill('r', roof); if (n < NMAPS) { fill('A', "23,3,5,5"); fill('B', "4,3,5,5"); }
        // props: a letter followed by rectangles
        for (const char* p = props; *p;) { char ch = *p++; const char* end = strchr(p, ';'); std::string spec(p, end); fill(ch, spec.c_str()); p = end + 1; }
        m.build();
    };
    make(0, "SAFFRON COURT", {C(0x4a86c8), C(0xeadfc6), C(0xe0d2b4), {1.35f, 1.18f, .9f}, {.46f, .52f, .68f}, norm({-.42f, .72f, .55f}), C(0xc9ad7c), C(0xb09a7a), C(0xd9bd8e), C(0xbd8a5c), C(0xa08a6c), C(0x9c6a36), C(0x3e7c78), C(0xa4502f)},
        "2,24,9,5 21,25,9,4 2,17,3,8 2,15,10,3 5,10,4,6 27,19,3,7 20,19,10,3 20,9,3,11 23,9,4,3 11,13,8,8 14,21,3,6 14,7,3,6 8,9,6,3 18,15,3,3", "5,11,4,4 20,13,3,4 14,8,3,4 9,3,3,3",
        "F14,16,2,2;m11,13 18,20 2,26 29,27 22,2 9,2;c24,6 6,4 12,19 21,21 3,19 28,22;C26,4 4,6 11,17 25,10;P23,3,5,2 4,3,5,1;b29,2 2,2 18,13 8,15 21,9;s25,8 5,8 15,9;L29,9 2,9 13,27 19,2 11,20 18,16;#14,6,3,1;");
    make(1, "SANDGATE", {C(0x4a8acb), C(0xdfe8ee), C(0xd8d0bc), {1.3f, 1.18f, .96f}, {.5f, .56f, .68f}, norm({.45f, .8f, .3f}), C(0xcbb083), C(0xb0a28a), C(0xd8c49c), C(0xb58260), C(0x968b78), C(0xa9793f), C(0x6f7f7a), C(0x8a5a38)},
        "2,25,9,4 2,10,4,16 21,25,9,4 26,10,4,16 14,9,4,17 14,7,4,3 6,17,8,3 18,13,8,3 9,11,5,3 8,9,3,3", "2,15,4,4 18,13,5,3 9,3,3,3",
        "c24,5 25,5 27,7 5,5 7,3 15,17 28,18 3,22 12,28 19,27;C25,4 4,6 16,13 22,8,2,1 8,7;P22,2,8,2 2,2,8,1;b29,2 2,2 17,22 6,25 21,5;s23,8 28,4 6,8 14,11 12,6;L29,9 2,9 14,25 19,2;#14,6,4,1;");
    make(2, "DEPOT 9", {C(0x232c52), C(0xd98460), C(0x77607a), {1.25f, .82f, .6f}, {.46f, .48f, .72f}, norm({-.65f, .5f, .35f}), C(0x767570), C(0x85868a), C(0x979ca2), C(0x965c48), C(0x5b5f64), C(0x8d6b45), C(0x3f6276), C(0xc49a2c)},
        "2,22,9,7 2,10,6,13 21,22,9,7 24,10,6,13 13,18,6,9 11,11,10,8 14,7,4,4 8,13,3,3 21,13,3,3 8,24,5,2 19,24,3,2", "11,11,10,8 2,14,6,5 9,3,3,3",
        "k24,6,3,1 5,3,1,3 3,25,3,1 26,24,1,3 27,14,1,3;c23,4 7,7 13,13 18,16 16,21 5,12;C15,14,2,2 28,8 2,7 12,17 19,12;P22,2,8,1 2,2,8,1;b29,2 2,2 13,26 29,28 7,18 20,18;s25,8 4,8 15,23 15,5;L13,2 18,2 22,9 9,9 13,20 18,20 13,12 18,17 4,20 27,20 3,15 6,17;#14,6,4,1;");
    make(3, "FROSTLINE", {C(0x8aa6c4), C(0xe6edf3), C(0xccd8e4), {1.05f, 1.08f, 1.16f}, {.6f, .68f, .82f}, norm({.3f, .65f, -.55f}), C(0xdde3ea), C(0x969da6), C(0xc4cad0), C(0x7c685c), C(0x6a757f), C(0x7a5c40), C(0xa2462f), C(0x33465a)},
        "2,24,9,5 2,10,3,14 4,16,6,3 21,24,9,5 27,10,3,14 22,16,6,3 9,14,14,6 14,19,4,7 15,7,3,7 9,7,3,8 20,7,3,8", "9,7,3,7 20,7,3,7 14,21,4,4",
        "k15,16,2,2;c24,7 7,4 10,18 21,15 28,20 3,13;C26,4,1,2 5,4,1,2 12,14 19,19 16,10;P22,2,8,1 2,2,8,1;b2,2 29,2 9,19 22,14 12,2;s25,7 6,7 15,25 16,4 13,17 18,16;L9,26 22,26 13,15 19,15 2,9 29,9;#17,4,1,1;");
    make(4, "TRAINING YARD", {C(0x3a6cae), C(0xd4e2ee), C(0xc8d4de), {1.15f, 1.12f, 1.05f}, {.58f, .62f, .72f}, norm({.3f, .8f, .45f}), C(0x8d9297), C(0x969ba0), C(0xa6afb9), C(0x8b6a5a), C(0x5f666e), C(0x9a7348), C(0xd0722c), C(0xe0a030)},
        "6,6,20,25", "", "b7,29 24,29;c7,7 24,7;");
    return all;
}
static const int SPAWN[2][5][2] = {{{15, 29}, {13, 28}, {17, 28}, {14, 30}, {18, 30}}, {{15, 3}, {13, 4}, {17, 4}, {14, 2}, {18, 2}}};
