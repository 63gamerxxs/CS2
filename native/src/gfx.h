// OpenGL ES 3 renderer: procedural textures, mesh building, baked ambient occlusion, sun shadow maps, models and effects.
#pragma once
#include <GLES3/gl3.h>
#include <string>
#include "game.h"

namespace gfx {

struct Vert { V3 p, n; uint8_t r, g, b, ao, mat, pad[3]; };
enum { SAND, PAVE, PLASTER, BRICK, STONE, WOOD, METAL, PAINT, CLOTH, MATTE, LEAF, GUNMETAL, GLOW, LAYERS };

inline GLuint program(const char* vs, const char* fs) {
    GLuint p = glCreateProgram();
    for (auto [type, src] : {std::pair<GLenum, const char*>{GL_VERTEX_SHADER, vs}, {GL_FRAGMENT_SHADER, fs}}) {
        GLuint s = glCreateShader(type); const char* full[2] = {"#version 300 es\nprecision highp float; precision highp sampler2DShadow; precision highp sampler2DArray;\n", src};
        glShaderSource(s, 2, full, 0); glCompileShader(s); GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) { char log[2000]; glGetShaderInfoLog(s, 2000, 0, log); fprintf(stderr, "shader: %s\n", log); abort(); }
        glAttachShader(p, s);
    }
    glLinkProgram(p); GLint ok; glGetProgramiv(p, GL_LINK_STATUS, &ok); if (!ok) abort();
    return p;
}
inline GLint U(GLuint p, const char* n) { return glGetUniformLocation(p, n); }

struct Mesh {
    GLuint vao = 0, vbo = 0; int count = 0; V3 mn{1e9f, 1e9f, 1e9f}, mx{-1e9f, -1e9f, -1e9f};
    void upload(const std::vector<Vert>& v) {
        if (!vao) { glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo); }
        count = (int)v.size(); for (auto& q : v) for (int k = 0; k < 3; k++) { mn[k] = std::min(mn[k], q.p[k]); mx[k] = std::max(mx[k], q.p[k]); }
        glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo); glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Vert), v.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, 0, sizeof(Vert), (void*)0);
        glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, 0, sizeof(Vert), (void*)12);
        glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, 1, sizeof(Vert), (void*)24);
        glEnableVertexAttribArray(3); glVertexAttribPointer(3, 1, GL_UNSIGNED_BYTE, 0, sizeof(Vert), (void*)28);
        glBindVertexArray(0);
    }
    void draw() const { if (count) { glBindVertexArray(vao); glDrawArrays(GL_TRIANGLES, 0, count); } }
};

struct Paint { V3 col; int mat; };
inline Paint paint(const std::string& n) {
    auto C = [](int h, int m) { return Paint{{(h >> 16) / 255.f, ((h >> 8) & 255) / 255.f, (h & 255) / 255.f}, m}; };
    if (n == "steel") return C(0x6e727a, GUNMETAL); if (n == "black") return C(0x23252a, GUNMETAL); if (n == "wood") return C(0x96521f, WOOD);
    if (n == "tan") return C(0x917d58, MATTE); if (n == "green") return C(0x4c593e, MATTE); if (n == "brass") return C(0xcaa450, GUNMETAL);
    if (n == "glass") return C(0x1d4a66, GUNMETAL); if (n == "glove") return C(0x2a2c2f, CLOTH); if (n == "skin") return C(0xba8566, MATTE);
    if (n == "sleeveT") return C(0x8c774b, CLOTH); if (n == "sleeveCT") return C(0x2a3b54, CLOTH);
    return C(0xffffff, MATTE);
}

// Triangle soup builder shared by the map, the guns and the soldiers.
struct Builder {
    std::vector<Vert> v;
    static uint8_t u8(float x) { return (uint8_t)clampf(x * 255, 0, 255); }
    void vert(V3 p, V3 n, V3 c, int mat, float ao = 1) { v.push_back({p, norm(n), u8(c.x), u8(c.y), u8(c.z), u8(ao), (uint8_t)mat, {0, 0, 0}}); }
    void tri(V3 a, V3 b, V3 c, V3 na, V3 nb, V3 nc, Paint q) { if (dot(cross(b - a, c - a), na + nb + nc) < 0) { std::swap(b, c); std::swap(nb, nc); } vert(a, na, q.col, q.mat); vert(b, nb, q.col, q.mat); vert(c, nc, q.col, q.mat); }
    void quad(V3 a, V3 b, V3 c, V3 d, V3 n, Paint q) { tri(a, b, c, n, n, n, q); tri(a, c, d, n, n, n, q); }
    // surface of revolution between two rings, around an arbitrary frame
    void ring(V3 c0, V3 c1, V3 ux, V3 uz, V3 up, float r0, float r1, float ny0, float ny1, int seg, Paint q) {
        for (int i = 0; i < seg; i++) {
            float a = TAU * i / seg, b = TAU * (i + 1) / seg;
            V3 da = ux * std::cos(a) + uz * std::sin(a), db = ux * std::cos(b) + uz * std::sin(b);
            V3 p0 = c0 + da * r0, p1 = c0 + db * r0, p2 = c1 + db * r1, p3 = c1 + da * r1;
            V3 n0 = da * std::sqrt(std::max(0.f, 1 - ny0 * ny0)) + up * ny0, n1 = db * std::sqrt(std::max(0.f, 1 - ny0 * ny0)) + up * ny0, n2 = db * std::sqrt(std::max(0.f, 1 - ny1 * ny1)) + up * ny1, n3 = da * std::sqrt(std::max(0.f, 1 - ny1 * ny1)) + up * ny1;
            if (r0 > 1e-5f) tri(p0, p1, p2, n0, n1, n2, q);
            if (r1 > 1e-5f) tri(p0, p2, p3, n0, n2, n3, q);
        }
    }
    Builder& box(Paint q, V3 s, V3 c, float yaw = 0, float tilt = 0) {
        M4 m = M4::move(c) * M4::rotY(yaw) * M4::rotZ(tilt); V3 h = s * .5f;
        for (int axis = 0; axis < 3; axis++) for (int side = -1; side <= 1; side += 2) {
            int u = (axis + 1) % 3, w = (axis + 2) % 3; V3 p[4], n; n[axis] = (float)side;
            static const int k[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
            for (int i = 0; i < 4; i++) { V3 l; l[axis] = h[axis] * side; l[u] = h[u] * k[i][0]; l[w] = h[w] * k[i][1]; p[i] = m.point(l); }
            quad(p[0], p[1], p[2], p[3], m.dir(n), q);
        }
        return *this;
    }
    Builder& cyl(Paint q, float top, float bottom, float h, V3 c, V3 rot = {}, int seg = 12) {
        M4 m = M4::move(c) * M4::rotY(rot.y) * M4::rotX(rot.x) * M4::rotZ(rot.z);
        V3 ux = m.dir({1, 0, 0}), uy = m.dir({0, 1, 0}), uz = m.dir({0, 0, 1}), a = c - uy * (h / 2), b = c + uy * (h / 2);
        ring(a, b, ux, uz, uy, bottom, top, 0, 0, seg, q);
        for (int e = 0; e < 2; e++) { float r = e ? top : bottom; V3 o = e ? b : a, n = e ? uy : uy * -1;
            for (int i = 0; i < seg; i++) { float x = TAU * i / seg, y = TAU * (i + 1) / seg; tri(o, o + (ux * std::cos(x) + uz * std::sin(x)) * r, o + (ux * std::cos(y) + uz * std::sin(y)) * r, n, n, n, q); } }
        return *this;
    }
    Builder& ball(Paint q, float r, V3 c, int seg = 12, V3 s = {1, 1, 1}) {
        int rings = std::max(4, seg / 2);
        for (int k = 0; k < rings; k++) {
            float a = -PI / 2 + PI * k / rings, b = -PI / 2 + PI * (k + 1) / rings;
            for (int i = 0; i < seg; i++) {
                auto at = [&](float lat, int j) { float t = TAU * j / seg; return V3{std::cos(lat) * std::cos(t), std::sin(lat), std::cos(lat) * std::sin(t)}; };
                V3 n[4] = {at(a, i), at(a, i + 1), at(b, i + 1), at(b, i)}, p[4]; for (int j = 0; j < 4; j++) p[j] = c + n[j] * r * s;
                tri(p[0], p[1], p[2], n[0], n[1], n[2], q); tri(p[0], p[2], p[3], n[0], n[2], n[3], q);
            }
        }
        return *this;
    }
    Builder& capsule(Paint q, float r, V3 a, V3 b, int seg = 10) {
        V3 d = norm(b - a), ux = norm(cross(d, std::fabs(d.y) > .9f ? V3{1, 0, 0} : V3{0, 1, 0})), uz = cross(ux, d);
        ring(a, b, ux, uz, d, r, r, 0, 0, seg, q);
        for (int e = 0; e < 2; e++) { V3 o = e ? b : a, out = e ? d : d * -1; float pr = r, po = 0; float pn = 0;
            for (int k = 1; k <= 3; k++) { float t = PI / 2 * k / 3, nr = r * std::cos(t), no = r * std::sin(t); ring(o + out * po, o + out * no, ux, uz, out, pr, k == 3 ? 0 : nr, pn, std::sin(t), seg, q); pr = nr; po = no; pn = std::sin(t); } }
        return *this;
    }
    // the gun helpers used by guns.inc
    Builder& Box(const std::string& m, float w, float h, float d, float x, float y, float z) { return box(paint(m), {w, h, d}, {x, y, z}); }
    Builder& Tube(const std::string& m, float r, float len, float x, float y, float f, int seg = 14) { return cyl(paint(m), r, r, len, {x, y, -f}, {PI / 2, 0, 0}, seg); }
    Builder& Cyl(const std::string& m, float t, float b, float h, V3 p, V3 rot = {}, int seg = 12) { return cyl(paint(m), t, b, h, p, rot, seg); }
    Builder& Ball(const std::string& m, float r, V3 p, int seg = 12, V3 s = {1, 1, 1}) { return ball(paint(m), r, p, seg, s); }
    // side profile given as (forward, up) pairs, extruded to a width with chamfered edges
    template <class... F> Builder& Profile(const std::string& m, float width, float bevel, F... f) { float a[] = {(float)f...}; return profile(paint(m), width, bevel, a, (int)sizeof...(F) / 2); }
    Builder& profile(Paint q, float width, float bevel, const float* pts, int n) {
        std::vector<V2> poly(n), in(n); float area = 0;
        for (int i = 0; i < n; i++) poly[i] = {pts[i * 2], pts[i * 2 + 1]};
        for (int i = 0; i < n; i++) { V2 a = poly[i], b = poly[(i + 1) % n]; area += a.x * b.y - a.y * b.x; }
        float sign = area > 0 ? 1.f : -1.f;
        auto unit = [](float x, float y) { float l = std::hypot(x, y); return l > 0 ? V2{x / l, y / l} : V2{}; };
        for (int i = 0; i < n; i++) {
            V2 p = poly[i], o = poly[(i + n - 1) % n], q2 = poly[(i + 1) % n], e1 = unit(p.x - o.x, p.y - o.y), e2 = unit(q2.x - p.x, q2.y - p.y);
            V2 n1{e1.y * sign, -e1.x * sign}, n2{e2.y * sign, -e2.x * sign}, bis = unit(n1.x + n2.x, n1.y + n2.y);
            float k = bevel / std::max(.5f, bis.x * n1.x + bis.y * n1.y);
            in[i] = {p.x - bis.x * k, p.y - bis.y * k};
        }
        float outer = width / 2, inner = width / 2 - bevel;
        auto P = [](V2 c, float x) { return V3{x, c.y, -c.x}; };
        // ear clipping for the two side caps
        std::vector<int> idx; for (int i = 0; i < n; i++) idx.push_back(i);
        auto cr = [&](V2 a, V2 b, V2 c) { return ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x)) * sign; };
        for (int guard = 0; idx.size() >= 3 && guard < 200; guard++) {
            bool cut = false;
            for (size_t i = 0; i < idx.size() && !cut; i++) {
                int a = idx[(i + idx.size() - 1) % idx.size()], b = idx[i], c = idx[(i + 1) % idx.size()];
                if (cr(in[a], in[b], in[c]) <= 0) continue;
                bool inside = false; for (int j : idx) if (j != a && j != b && j != c && cr(in[a], in[b], in[j]) > 0 && cr(in[b], in[c], in[j]) > 0 && cr(in[c], in[a], in[j]) > 0) inside = true;
                if (inside) continue;
                for (float s : {-1.f, 1.f}) { V3 nr{s, 0, 0}; tri(P(in[a], s * outer), P(in[b], s * outer), P(in[c], s * outer), nr, nr, nr, q); }
                idx.erase(idx.begin() + i); cut = true;
            }
            if (!cut) break;
        }
        for (int i = 0; i < n; i++) {
            int k = (i + 1) % n; V2 e = unit(poly[k].x - poly[i].x, poly[k].y - poly[i].y); V3 side{0, -e.x * sign, -e.y * sign};
            quad(P(poly[i], -inner), P(poly[k], -inner), P(poly[k], inner), P(poly[i], inner), side, q);
            for (float s : {-1.f, 1.f}) quad(P(poly[i], s * inner), P(poly[k], s * inner), P(in[k], s * outer), P(in[i], s * outer), norm(side + V3{s, 0, 0}), q);
        }
        return *this;
    }
};

// ---- guns -------------------------------------------------------------------
struct GunInfo { float muzzle, sight; V2 left, grip; };
inline void Trigger(Builder& b, float f, float y = 0) {
    b.Profile("black", .008f, .001f, f - .035f, y - .012f, f - .03f, y - .058f, f + .03f, y - .058f, f + .036f, y - .012f, f + .028f, y - .012f, f + .024f, y - .05f, f - .024f, y - .05f, f - .027f, y - .012f)
     .Profile("steel", .006f, .001f, f, y - .008f, f + .008f, y - .008f, f - .006f, y - .046f, f - .012f, y - .044f);
}
inline void Rail(Builder& b, float f0, float f1, float y) { for (float f = f0; f < f1; f += .022f) b.Box("black", .026f, .008f, .012f, 0, y, -f); }
template <class... F> void Screws(Builder& b, float half, F... f) { float p[] = {(float)f...}; for (size_t i = 0; i < sizeof...(F); i += 2) for (float s : {-1.f, 1.f}) b.Cyl("black", .006f, .006f, .004f, {s * half, p[i + 1], -p[i]}, {0, 0, PI / 2}, 8); }
inline GunInfo gun(const Weapon& w, Builder& body, Builder& mag, Builder& bolt) {
    std::string m = w.model, id = w.id;
#include "guns.inc"
    return {};
}
inline void arm(Builder& b, int team, int side, V3 at) {
    const char* sleeve = team == 1 ? "sleeveT" : "sleeveCT"; float s = (float)side;
    b.box(paint("glove"), {.055f, .075f, .085f}, at + V3{s * .018f, -.005f, .005f});
    for (int i = 0; i < 4; i++) b.capsule(paint("glove"), .0105f, at + V3{s * .02f, .024f - i * .022f, -.04f}, at + V3{-s * .026f, .024f - i * .022f, -.04f}, 8);
    b.capsule(paint("glove"), .012f, at + V3{-s * .022f, .02f, .01f}, at + V3{-s * .022f, .04f, -.026f}, 8);
    V3 from = at + V3{s * .028f, -.02f, .07f}, to = at + V3{s * .17f, -.2f, .42f}, d = to - from;
    b.capsule(paint("skin"), .036f, from, from + d * .16f, 12).capsule(paint("black"), .05f, from + d * .17f, from + d * .21f, 12).capsule(paint(sleeve), .052f, from + d * .22f, to, 12);
}

// ---- soldiers ---------------------------------------------------------------
struct SoldierMesh { Mesh torso, arms, thigh, shin; };
inline void soldier(int team, SoldierMesh& s) {
    auto C = [](int h, int m = CLOTH) { return Paint{{(h >> 16) / 255.f, ((h >> 8) & 255) / 255.f, (h & 255) / 255.f}, m}; };
    bool t = team == 1;
    Paint suit = C(t ? 0xa8905c : 0x3c5480), vest = C(t ? 0x5d4a2c : 0x222c3e), pants = C(t ? 0x77684a : 0x2c3a55), boot = C(t ? 0x3a2c1e : 0x17191f, MATTE), hood = C(t ? 0x2e2a24 : 0x1c2432), acc = C(t ? 0xb23a28 : 0x4aa3ff, MATTE), skin = C(0xb98263, MATTE), black = C(0x121212, MATTE), glove = C(0x1c1c1e), gm = C(0x26282c, GUNMETAL), wood = C(t ? 0x7a3f1c : 0x6c5c40, WOOD);
    Builder b;
    b.capsule(suit, .175f, {0, .14f, 0}, {0, .44f, 0}, 12);
    b.box(pants, {.34f, .14f, .22f}, {0, .05f, 0}).box(gm, {.37f, .05f, .25f}, {0, .13f, 0}).box(vest, {.38f, .32f, .3f}, {0, .34f, 0}).box(vest, {.28f, .34f, .12f}, {0, .33f, .19f}).box(acc, {.07f, .05f, .012f}, {-.12f, .46f, -.155f});
    for (float x : {-.11f, 0.f, .11f}) b.box(vest, {.09f, .12f, .06f}, {x, .23f, -.17f});
    b.cyl(skin, .055f, .065f, .09f, {0, .57f, 0});
    b.ball(t ? hood : skin, .118f, {0, .7f, 0}, 16);
    if (t) b.box(skin, {.16f, .04f, .03f}, {0, .715f, -.105f}).box(black, {.035f, .018f, .01f}, {-.04f, .716f, -.123f}).box(black, {.035f, .018f, .01f}, {.04f, .716f, -.123f}).capsule(acc, .045f, {-.07f, .6f, -.02f}, {.07f, .6f, -.02f}, 10);
    else b.ball(vest, .14f, {0, .745f, .01f}, 16, {1, .72f, 1.05f}).box(C(0x0c1c2c, GUNMETAL), {.19f, .055f, .03f}, {0, .705f, -.115f}).box(gm, {.04f, .1f, .08f}, {-.135f, .69f, 0}).box(gm, {.04f, .1f, .08f}, {.135f, .69f, 0}).capsule(vest, .075f, {-.25f, .44f, 0}, {-.25f, .5f, 0}).capsule(vest, .075f, {.25f, .44f, 0}, {.25f, .5f, 0});
    s.torso.upload(b.v); b.v.clear();
    b.capsule(suit, .062f, {.24f, 0, 0}, {.25f, -.22f, -.02f}).capsule(suit, .052f, {.25f, -.22f, -.02f}, {.09f, -.14f, -.2f}).capsule(suit, .062f, {-.24f, 0, 0}, {-.21f, -.2f, -.18f}).capsule(suit, .052f, {-.21f, -.2f, -.18f}, {0, -.09f, -.42f});
    b.box(glove, {.07f, .075f, .08f}, {.08f, -.14f, -.22f}).box(glove, {.08f, .07f, .08f}, {0, -.1f, -.44f}).box(gm, {.055f, .09f, .36f}, {.05f, -.06f, -.3f}).box(wood, {.04f, .085f, .2f}, {.05f, -.085f, -.04f}).box(wood, {.06f, .065f, .18f}, {.05f, -.05f, -.55f}).cyl(gm, .012f, .012f, .22f, {.05f, -.045f, -.74f}, {PI / 2, 0, 0}, 8).box(gm, {.035f, .17f, .07f}, {.05f, -.17f, -.36f});
    s.arms.upload(b.v); b.v.clear();
    b.capsule(pants, .09f, {0, -.06f, 0}, {0, -.38f, 0}).box(vest, {.1f, .14f, .06f}, {0, -.2f, -.08f});
    s.thigh.upload(b.v); b.v.clear();
    b.capsule(pants, .072f, {0, -.03f, 0}, {0, -.36f, 0}).box(vest, {.13f, .09f, .07f}, {0, -.02f, -.05f}).box(boot, {.15f, .13f, .27f}, {0, -.41f, -.04f});
    s.shin.upload(b.v);
}

// ---- textures ---------------------------------------------------------------
inline float hashf(int x, int y, int s) { unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)s * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 0xffffff) / 16777216.f; }
inline float noise(float x, float y, int period, int seed) {   // tileable value noise
    int xi = (int)std::floor(x), yi = (int)std::floor(y); float fx = x - xi, fy = y - yi; fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    auto h = [&](int a, int b) { return hashf(((a % period) + period) % period, ((b % period) + period) % period, seed); };
    return lerpf(lerpf(h(xi, yi), h(xi + 1, yi), fx), lerpf(h(xi, yi + 1), h(xi + 1, yi + 1), fx), fy);
}
inline float fbm(float u, float v, int base, int seed) { float s = 0, a = .5f; for (int o = 0; o < 5; o++, base *= 2, a *= .5f) s += noise(u * base, v * base, base, seed + o) * a; return s; }
// Greyscale detail (0.5 = unchanged tint) in RGB and a height value for bumps in A.
inline GLuint textures() {
    const int S = 256; GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D_ARRAY, t);
    glTexStorage3D(GL_TEXTURE_2D_ARRAY, 9, GL_RGBA8, S, S, LAYERS);
    std::vector<uint8_t> px(S * S * 4);
    for (int l = 0; l < LAYERS; l++) {
        for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
            float u = x / (float)S, v = y / (float)S, n = fbm(u, v, 4, l * 11), fine = fbm(u, v, 32, l * 7 + 3), c = 1, h = .5f, grain = hashf(x, y, l);
            auto bricks = [&](int cols, int rows, float joint, float vary) {
                float row = v * rows; int r = (int)row; float col = u * cols + (r % 2) * .5f; int k = (int)col % cols;
                float ex = std::min(col - (int)col, 1 - (col - (int)col)) / cols, ey = std::min(row - r, 1 - (row - r)) / rows;
                float e = std::min(ex, ey), bev = clampf((e - joint) / .012f, 0, 1);
                c = (1 - vary / 2 + hashf(k, r, l) * vary) * (.85f + n * .3f); h = bev * (.7f + fine * .3f); if (e < joint) c = .68f + fine * .2f;
            };
            if (l == SAND) { c = .82f + n * .3f + (grain - .5f) * .16f; h = fine * .6f + n * .4f; if (hashf(x / 3, y / 3, 9) > .985f) { c *= .74f; h = .9f; } }
            else if (l == PAVE) bricks(4, 4, .006f, .28f);
            else if (l == PLASTER) { c = .86f + n * .26f + (grain - .5f) * .05f; h = fine * .5f + n * .5f; float crack = std::fabs(fbm(u, v, 3, 77) - .5f); if (crack < .006f) { c *= .68f; h = .05f; } if (fbm(u, v, 5, 91) > .68f) { c *= .86f; h -= .25f; } }
            else if (l == BRICK) bricks(4, 12, .005f, .4f);
            else if (l == STONE) bricks(3, 5, .008f, .34f);
            else if (l == WOOD) { int plank = (int)(u * 5); float g = fbm(u * 1 + hashf(plank, 0, 5), v, 2, 31); float ring = std::sin((u * 5 - plank) * 9 + g * 22 + fine * 3); c = (.82f + hashf(plank, 1, 5) * .3f) * (.9f + ring * .09f + (fine - .5f) * .25f); h = .6f + ring * .15f; if (std::fabs(u * 5 - std::round(u * 5)) < .025f) { c *= .5f; h = 0; } }
            else if (l == METAL) { float r = std::sin(u * TAU * 12); c = .92f + r * .06f + (n - .5f) * .2f; h = .5f + r * .5f; if (fbm(u, v, 6, 55) > .66f) c *= .82f; }
            else if (l == PAINT) { c = .9f + n * .2f; h = .5f + fine * .2f; if (fbm(u, v, 8, 61) > .7f) { c *= .78f; h -= .2f; } }
            else if (l == CLOTH) { c = .88f + ((x / 2 + y / 2) % 2 ? .08f : -.08f) + (n - .5f) * .3f; h = (x / 2 + y / 2) % 2 ? .6f : .4f; }
            else if (l == MATTE) { c = .93f + (n - .5f) * .16f + (grain - .5f) * .05f; }
            else if (l == LEAF) { c = .8f + n * .45f + std::sin((u * 3 + v) * TAU * 6) * .08f; h = fine; }
            else if (l == GUNMETAL) { c = .94f + (noise(u * 128, v * 4, 128, 3) - .5f) * .14f + (n - .5f) * .1f; }
            uint8_t g = Builder::u8(c * .5f); uint8_t* p = &px[(y * S + x) * 4]; p[0] = p[1] = p[2] = g; p[3] = Builder::u8(h);
        }
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, l, S, S, 1, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    }
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
    return t;
}

// ---- the map ----------------------------------------------------------------
struct World {
    static const int CH = 4;
    Mesh chunk[CH * CH];
    void build(const Map& m) {
        const Theme& t = m.th; Builder b[CH * CH];
        const float C = Map::CELL;
        auto rot = [&](V3 p, V3 n) {   // ambient occlusion: how much of the sky and surroundings a point can see
            static const V3 d[7] = {{0, 1, 0}, {.8f, .6f, 0}, {-.8f, .6f, 0}, {0, .6f, .8f}, {0, .6f, -.8f}, {.7f, .1f, .7f}, {-.7f, .1f, -.7f}};
            float open = 0; int cnt = 0; V3 o = p + n * .06f;
            for (auto& q : d) { V3 r = dot(q, n) < -.05f ? q - n * (2 * dot(q, n)) : q; float dist; m.ray(o, norm(r), 3.f, &dist); open += dist / 3; cnt++; }
            return .3f + .7f * open / cnt;
        };
        // a subdivided face with occlusion baked into each vertex
        auto face = [&](Builder& bb, V3 o, V3 du, V3 dv, V3 col, int mat, float step = 1.f) {
            V3 n = norm(cross(dv, du)); int nu = std::max(1, (int)std::ceil(len(du) / step)), nv = std::max(1, (int)std::ceil(len(dv) / step));
            std::vector<float> ao((nu + 1) * (nv + 1));
            for (int j = 0; j <= nv; j++) for (int i = 0; i <= nu; i++) ao[j * (nu + 1) + i] = rot(o + du * clampf(i / (float)nu, .04f, .96f) + dv * clampf(j / (float)nv, .04f, .96f), n);
            for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) {
                auto put = [&](int a, int c) { bb.vert(o + du * (a / (float)nu) + dv * (c / (float)nv), n, col, mat, ao[c * (nu + 1) + a]); };
                put(i, j); put(i + 1, j + 1); put(i + 1, j); put(i, j); put(i, j + 1); put(i + 1, j + 1);
            }
        };
        auto block = [&](Builder& bb, V3 a, V3 c, V3 col, int mat) {
            float w = c.x - a.x, h = c.y - a.y, d = c.z - a.z;
            face(bb, {a.x, c.y, c.z}, {w, 0, 0}, {0, -h, 0}, col, mat); face(bb, {c.x, c.y, a.z}, {-w, 0, 0}, {0, -h, 0}, col, mat);
            face(bb, {c.x, c.y, c.z}, {0, 0, -d}, {0, -h, 0}, col, mat); face(bb, {a.x, c.y, a.z}, {0, 0, d}, {0, -h, 0}, col, mat);
            face(bb, {a.x, c.y, a.z}, {w, 0, 0}, {0, 0, d}, col, mat);
        };
        auto tint = [](V3 c, float k) { return c * k; };
        V3 doorCol = t.wood * .8f, shutter = t.metal;
        for (int j = 0; j < Map::N; j++) for (int i = 0; i < Map::N; i++) {
            Builder& bb = b[(j * CH / Map::N) * CH + i * CH / Map::N];
            char ch = m.g[i][j]; float x = i * C, z = j * C; int h = i * 7 + j * 13;
            if (ch != '#') {
                bool paved = ch == 'A' || ch == 'B' || ch == 'r' || ch == 'F' || ch == 'P';
                face(bb, {x, 0, z}, {C, 0, 0}, {0, 0, C}, paved ? t.floor : t.ground, paved ? PAVE : SAND, .667f);
                // walls: each side that touches solid rock
                static const int dir[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (auto& d : dir) {
                    if (m.at(i + d[0], j + d[1]) != '#') continue;
                    V3 o, du; if (d[0] == 1) { o = {x + C, 0, z}; du = {0, 0, C}; } else if (d[0] == -1) { o = {x, 0, z + C}; du = {0, 0, -C}; } else if (d[1] == 1) { o = {x + C, 0, z + C}; du = {-C, 0, 0}; } else { o = {x, 0, z}; du = {C, 0, 0}; }
                    V3 in = {(float)-d[0], 0, (float)-d[1]};
                    int style = (h / 5) % 3; V3 wc = style == 1 ? t.brick : style == 2 ? tint(t.wall, .9f) : t.wall; int wm = style == 1 ? BRICK : PLASTER;
                    face(bb, o + V3{0, .9f, 0}, du, {0, -.9f, 0}, t.base, STONE);
                    face(bb, o + V3{0, Map::WALL, 0}, du, {0, -(Map::WALL - .9f), 0}, wc, wm);
                    V3 mid = o + du * .5f, along = norm(du);
                    float yaw = std::fabs(along.x) > .5f ? 0 : PI / 2;
                    auto deco = [&](V3 size, float y, float outw, V3 col, int mat, float off = 0) { bb.box({col, mat}, size, mid + in * outw + along * off + V3{0, y, 0}, yaw); };
                    deco({C, .14f, .2f}, Map::WALL + .02f, .06f, t.trim, PAINT);              // cornice
                    deco({C, .09f, .12f}, .92f, .04f, tint(t.base, 1.15f), STONE);           // plinth lip
                    if (ch == 'r') continue;
                    int k = (h + d[0] * 3 + d[1] * 5 + 64) % 9;
                    if (k == 1 || k == 5) {   // shuttered window with frame, sill and a lintel
                        float y = k == 1 ? 2.4f : 3.5f;
                        deco({.9f, 1.1f, .03f}, y, .015f, {.07f, .08f, .1f}, GUNMETAL); deco({1.06f, .1f, .16f}, y - .6f, .07f, t.base, STONE); deco({1.06f, .12f, .1f}, y + .6f, .045f, t.wood, WOOD);
                        for (float s : {-1.f, 1.f}) { deco({.08f, 1.1f, .08f}, y, .04f, t.wood, WOOD, s * .49f); deco({.34f, 1.06f, .04f}, y, .07f, shutter, METAL, s * .68f); }
                        deco({.05f, 1.1f, .04f}, y, .04f, t.wood, WOOD);
                    } else if (k == 3) {   // arched doorway
                        deco({1.1f, 2.1f, .05f}, 1.05f, .025f, doorCol, WOOD);
                        for (float s : {-1.f, 1.f}) deco({.2f, 2.15f, .14f}, 1.07f, .07f, t.base, STONE, s * .64f);
                        for (int a = 0; a < 7; a++) { float an = PI * (a + .5f) / 7; bb.box({t.base, STONE}, {.32f, .18f, .14f}, mid + in * .07f + along * (std::cos(an) * .64f) + V3{0, 2.15f + std::sin(an) * .34f, 0}, yaw, (yaw == 0 ? along.x : -along.z) * (an - PI / 2)); }
                        deco({.06f, .06f, .08f}, 1.05f, .08f, {.75f, .6f, .25f}, GUNMETAL, .35f);
                    } else if (k == 7) { bb.cyl({tint(t.metal, .8f), METAL}, .06f, .06f, Map::WALL, mid + in * .09f + along * .8f + V3{0, Map::WALL / 2, 0}, {}, 8); deco({.5f, .36f, .22f}, 2.9f, .12f, {.62f, .62f, .6f}, METAL, -.3f); }
                }
                // roof parapet and rooftop trees behind the walls give the skyline its depth
            } else if ((h % 4) == 0) {
                bool edge = m.walkable(i + 1, j) || m.walkable(i - 1, j) || m.walkable(i, j + 1) || m.walkable(i, j - 1);
                if (!edge) block(bb, {x + .1f, Map::WALL - .1f, z + .1f}, {x + C - .1f, Map::WALL + 1 + (h % 3) * .8f, z + C - .1f}, h % 2 ? t.wall : t.brick, h % 2 ? PLASTER : BRICK);
            }
            if (ch == '#') face(bb, {x, Map::WALL, z}, {C, 0, 0}, {0, 0, C}, tint(t.base, .9f), STONE, C);
            if (ch == 'r') { block(bb, {x, Map::ROOF, z}, {x + C, Map::ROOF + .3f, z + C}, t.wall, PLASTER); face(bb, {x, Map::ROOF, z + C}, {C, 0, 0}, {0, 0, -C}, tint(t.wood, .9f), WOOD);
                bb.box({t.wood * .6f, WOOD}, {C, .16f, .18f}, {x + C / 2, Map::ROOF - .06f, z + C / 2});
                if (h % 11 == 0) bb.ball({{1.f, .82f, .5f}, GLOW}, .09f, {x + 1, Map::ROOF - .25f, z + 1}, 10); }
            if (ch == 'c' || ch == 'C') {
                for (int k = 0; k < (ch == 'C' ? 2 : 1); k++) {
                    float in = .35f + k * .04f, y0 = k * 1.2f, y1 = k ? 2.4f : 1.15f;
                    block(bb, {x + in, y0, z + in}, {x + C - in, y1, z + C - in}, tint(t.wood, k ? 1.08f : .98f), WOOD);
                    for (float yy : {y0 + .07f, y1 - .06f}) bb.box({t.wood * .62f, WOOD}, {C - in * 2 + .05f, .11f, C - in * 2 + .05f}, {x + 1, yy, z + 1});
                    for (float sx : {in, C - in}) for (float sz : {in, C - in}) bb.box({{.18f, .19f, .2f}, GUNMETAL}, {.09f, y1 - y0, .09f}, {x + sx, (y0 + y1) / 2, z + sz});
                }
            } else if (ch == 'k') {
                V3 col = h % 2 ? t.metal : t.trim; block(bb, {x + .02f, 0, z + .02f}, {x + C - .02f, 2.6f, z + C - .02f}, col, METAL);
                for (float sx : {0.f, C}) for (float sz : {0.f, C}) bb.box({col * .5f, GUNMETAL}, {.12f, 2.64f, .12f}, {x + sx, 1.31f, z + sz});
            } else if (ch == 'b') {
                for (int k = 0; k < 3; k++) { V3 p{x + (k == 2 ? 1.f : .62f + k * .76f), .55f, z + (k == 2 ? 1.34f : .72f)}; V3 col = k == 1 ? t.trim : t.metal; bb.cyl({col, PAINT}, .34f, .34f, 1.1f, p, {}, 14); for (float yy : {.06f, .38f, .74f, 1.07f}) bb.cyl({col * .55f, GUNMETAL}, .36f, .36f, .05f, {p.x, yy, p.z}, {}, 14); }
            } else if (ch == 's') {
                for (int row = 0; row < 4; row++) for (int k = 0; k < 3 - row % 2; k++) bb.ball({{.62f, .55f, .38f}, CLOTH}, .36f, {x + .36f + k * .64f + (row % 2) * .32f, .13f + row * .23f, z + 1}, 10, {1.05f, .42f, 1});
            } else if (ch == 'm') {
                block(bb, {x + .1f, 0, z + .5f}, {x + C - .1f, .9f, z + C - .5f}, t.wood, WOOD);
                for (float px : {.15f, C - .15f}) for (float pz : {.5f, C - .5f}) bb.cyl({t.wood * .7f, WOOD}, .035f, .035f, 2.4f, {x + px, 1.2f, z + pz}, {}, 6);
                for (int k = 0; k < 6; k++) bb.box({k % 2 ? V3{.92f, .86f, .72f} : V3{.78f, .27f, .18f}, CLOTH}, {.34f, .04f, 1.45f}, {x + .15f + k * .34f, 2.4f, z + 1});
                static const V3 fruit[3] = {{.95f, .5f, .1f}, {.75f, .12f, .08f}, {.45f, .68f, .18f}};
                for (int k = 0; k < 14; k++) bb.ball({fruit[(i + (k >> 2)) % 3], MATTE}, .09f, {x + .3f + k % 7 * .23f, .98f, z + .75f + k / 7 * .3f}, 8);
            } else if (ch == 'F') {
                block(bb, {x, 0, z}, {x + C, .5f, z + C}, t.base, STONE); block(bb, {x + .1f, .5f, z + .1f}, {x + C - .1f, .9f, z + C - .1f}, t.wall, STONE);
                if (m.at(i - 1, j) != 'F' && m.at(i, j - 1) != 'F') { bb.cyl({t.wall, STONE}, .18f, .28f, 1.4f, {x + C, 1.5f, z + C}, {}, 12).cyl({t.base, STONE}, .65f, .3f, .22f, {x + C, 2.25f, z + C}, {}, 16).ball({t.metal, PAINT}, .2f, {x + C, 2.5f, z + C}); }
            } else if (ch == 'L') {
                bb.cyl({{.12f, .13f, .15f}, GUNMETAL}, .05f, .09f, 3, {x + 1, 1.5f, z + 1}, {}, 8); bb.box({{1.f, .85f, .55f}, GLOW}, {.24f, .3f, .24f}, {x + 1, 3.1f, z + 1}); bb.cyl({{.12f, .13f, .15f}, GUNMETAL}, 0, .28f, .18f, {x + 1, 3.34f, z + 1}, {}, 8);
            }
            // palms or pines planted on top of the walls
            if (ch == '#' && h % 23 == 5) {
                bool pine = !strcmp(m.name, "DEPOT 9") || !strcmp(m.name, "FROSTLINE");
                float tx = x + 1, tz = z + 1, y = Map::WALL;
                if (pine) { bb.cyl({{.35f, .25f, .18f}, WOOD}, .14f, .2f, 1.2f, {tx, y + .6f, tz}); for (int k = 0; k < 4; k++) bb.cyl({{.17f, .31f, .22f}, LEAF}, .02f, 1.3f - k * .25f, 1.1f, {tx, y + 1.5f + k * .7f, tz}, {}, 10); }
                else { for (int k = 0; k < 6; k++) bb.cyl({{.52f, .4f, .26f}, WOOD}, .13f - k * .006f, .16f - k * .006f, .55f, {tx + std::sin(k * .3f) * .2f, y + .27f + k * .52f, tz}, {}, 8);
                    for (int f = 0; f < 9; f++) for (int s = 0; s < 6; s++) { float a = f / 9.f * TAU, d = .22f + s * .3f; bb.box({{.33f, .52f, .18f}, LEAF}, {.4f, .03f, .42f - s * .055f}, {tx + .2f + std::cos(a) * d, y + 3.2f + .35f - s * s * .055f, tz + std::sin(a) * d}, -a, .3f - s * .2f); } }
            }
        }
        for (int c = 0; c < CH * CH; c++) { chunk[c].mn = {1e9f, 1e9f, 1e9f}; chunk[c].mx = {-1e9f, -1e9f, -1e9f}; chunk[c].upload(b[c].v); }
    }
};

// ---- shaders ----------------------------------------------------------------
static const char* LIT_VS = R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aN; layout(location=2) in vec4 aCol; layout(location=3) in float aMat;
uniform mat4 uVP, uModel, uSun, uDyn;
out vec3 vW, vN, vL, vLN; out vec4 vCol, vS, vD; flat out float vMat;
void main(){ vec4 w = uModel*vec4(aPos,1.0); vW=w.xyz; vN=mat3(uModel)*aN; vL=aPos; vLN=aN; vCol=aCol; vMat=aMat;
 vS=uSun*vec4(w.xyz+normalize(vN)*0.07,1.0); vD=uDyn*vec4(w.xyz+normalize(vN)*0.05,1.0); gl_Position=uVP*w; })";
static const char* LIT_FS = R"(
in vec3 vW, vN, vL, vLN; in vec4 vCol, vS, vD; flat in float vMat;
uniform sampler2DArray uTex; uniform sampler2DShadow uStatic, uMoving;
uniform vec3 uSunDir, uSunCol, uAmb, uBounce, uFog, uCam; uniform float uQuality, uShade, uScale, uBright;
out vec4 o;
float pcf(sampler2DShadow s, vec4 p, float texel){ vec3 c=p.xyz/p.w*0.5+0.5; if(c.x<0.0||c.x>1.0||c.y<0.0||c.y>1.0||c.z>1.0) return 1.0; c.z-=0.0012;
 if(uQuality<1.5) return texture(s,c);
 float a=0.0; for(int x=-1;x<=1;x++) for(int y=-1;y<=1;y++) a+=texture(s,c+vec3(vec2(x,y)*texel,0.0)); return a/9.0; }
void main(){
 vec3 N=normalize(vN), ln=abs(normalize(vLN)), w=pow(ln,vec3(6.0)); w/=w.x+w.y+w.z;
 vec3 p=vL*uScale; int layer=int(vMat+0.5);
 vec4 tx=texture(uTex,vec3(p.zy,layer)), ty=texture(uTex,vec3(p.xz,layer)), tz=texture(uTex,vec3(p.xy,layer));
 vec4 t=tx*w.x+ty*w.y+tz*w.z;
 vec3 albedo=pow(vCol.rgb,vec3(2.2))*pow(t.r*2.0,2.0);
 // bumps: perturb the normal by the screen-space slope of the height channel
 vec3 dp1=dFdx(vW), dp2=dFdy(vW); float h1=dFdx(t.a), h2=dFdy(t.a);
 vec3 r1=cross(dp2,N), r2=cross(N,dp1); float det=dot(dp1,r1);
 float bump = (layer==11||layer==9) ? 0.0015 : 0.018;
 N=normalize(abs(det)*N - sign(det)*bump*(h1*r1+h2*r2));
 if(layer==12){ o=vec4(vCol.rgb*1.15,1.0); return; }
 float ndl=max(dot(N,uSunDir),0.0), sh=1.0;
 if(uShade<0.0){ if(uQuality>0.5){ sh=min(pcf(uStatic,vS,1.0/2048.0), pcf(uMoving,vD,1.0/1024.0)); } } else sh=uShade;
 float ao=vCol.a; ao*=ao*0.5+0.5;
 vec3 hemi=mix(uBounce,uAmb,N.y*0.5+0.5);
 vec3 V=normalize(uCam-vW), H=normalize(V+uSunDir);
 float gloss = layer==11 ? 48.0 : layer==6 ? 28.0 : layer==1 ? 18.0 : 8.0;
 float spec = layer==11 ? 0.55 : layer==6 ? 0.22 : layer==1 ? 0.06 : 0.015;
 float fres=pow(1.0-max(dot(N,V),0.0),5.0);
 vec3 c=albedo*(uSunCol*ndl*sh*1.65 + hemi*ao*1.25) + uSunCol*pow(max(dot(N,H),0.0),gloss)*spec*sh*ndl*4.0 + uAmb*fres*spec*ao;
 float d=length(uCam-vW), f=clamp((d-18.0)/110.0,0.0,0.65);
 c=mix(c,pow(uFog,vec3(2.2)),f);
 c*=uBright;
 c=(c*(2.51*c+0.03))/(c*(2.43*c+0.59)+0.14);   // filmic tone curve
 o=vec4(pow(c,vec3(1.0/2.2)),1.0);
})";
static const char* DEPTH_VS = "layout(location=0) in vec3 aPos; uniform mat4 uVP, uModel; void main(){ gl_Position=uVP*uModel*vec4(aPos,1.0); }";
static const char* DEPTH_FS = "void main(){}";
static const char* SKY_VS = R"(out vec2 v; void main(){ vec2 p=vec2(gl_VertexID==1?3.0:-1.0, gl_VertexID==2?3.0:-1.0); v=p; gl_Position=vec4(p,0.9999,1.0); })";
static const char* SKY_FS = R"(in vec2 v; uniform vec3 uTop,uLow,uSunDir,uRight,uUp,uFwd; uniform float uBright; out vec4 o;
float h(vec2 p){ return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453); }
float n(vec2 p){ vec2 i=floor(p),f=fract(p); f=f*f*(3.0-2.0*f); return mix(mix(h(i),h(i+vec2(1,0)),f.x),mix(h(i+vec2(0,1)),h(i+vec2(1,1)),f.x),f.y); }
void main(){ vec3 d=normalize(uFwd+uRight*v.x+uUp*v.y); vec3 c=mix(uLow,uTop,pow(clamp(d.y,0.0,1.0),0.55));
 if(d.y>0.02){ vec2 p=d.xz/(d.y+0.12)*1.6; float f=n(p)*0.5+n(p*2.1)*0.3+n(p*4.3)*0.15+n(p*8.7)*0.07; c=mix(c,vec3(1.0,0.97,0.93),smoothstep(0.52,0.82,f)*smoothstep(0.02,0.2,d.y)*0.85); }
 float s=max(dot(d,uSunDir),0.0); c+=vec3(1.0,0.86,0.6)*(pow(s,900.0)*1.4+pow(s,24.0)*0.22);
 o=vec4(c*uBright,1.0); })";
static const char* FX_VS = R"(layout(location=0) in vec3 aPos; layout(location=1) in vec2 aUv; layout(location=2) in vec4 aCol; uniform mat4 uVP; out vec2 vUv; out vec4 vCol; void main(){ vUv=aUv; vCol=aCol; gl_Position=uVP*vec4(aPos,1.0); })";
static const char* FX_FS = R"(in vec2 vUv; in vec4 vCol; out vec4 o; void main(){ float d=dot(vUv,vUv); o=vec4(vCol.rgb, vCol.a*clamp(1.0-d,0.0,1.0)); })";

struct ShadowMap {
    GLuint tex = 0, fbo = 0; int size = 0; M4 vp;
    void init(int s) {
        if (size == s) return; if (tex) { glDeleteTextures(1, &tex); glDeleteFramebuffers(1, &fbo); } size = s;
        glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex); glTexStorage2D(GL_TEXTURE_2D, 1, GL_DEPTH_COMPONENT24, s, s);
        for (auto [k, val] : {std::pair<GLenum, GLint>{GL_TEXTURE_MIN_FILTER, GL_LINEAR}, {GL_TEXTURE_MAG_FILTER, GL_LINEAR}, {GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE}, {GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE}, {GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE}}) glTexParameteri(GL_TEXTURE_2D, k, val);
        glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, tex, 0);
        GLenum none = GL_NONE; glDrawBuffers(1, &none); glReadBuffer(GL_NONE);
    }
    void aim(V3 centre, float half, V3 sunDir) { vp = M4::ortho(-half, half, -half, half, 1, 140) * M4::look(centre + sunDir * 70, centre); }
};
}
