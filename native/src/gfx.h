// OpenGL ES 3 renderer: procedural textures, mesh building, baked ambient occlusion, sun shadow maps, models and effects.
#pragma once
#include <GLES3/gl3.h>
#include <string>
#include <functional>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#include "../third_party/stb_image.h"
#include "game.h"

namespace gfx {

struct Vert { V3 p, n; uint8_t r, g, b, ao, mat, pad[3]; };
enum { SAND, PAVE, PLASTER, BRICK, STONE, WOOD, METAL, PAINT, CLOTH, MATTE, LEAF, GUNMETAL, GLOW, LAYERS, GLASS };

inline GLuint program(const char* vs, const char* fs, const char* defines = "") {
    GLuint p = glCreateProgram();
    for (auto [type, src] : {std::pair<GLenum, const char*>{GL_VERTEX_SHADER, vs}, {GL_FRAGMENT_SHADER, fs}}) {
        GLuint s = glCreateShader(type); const char* full[3] = {"#version 300 es\nprecision highp float; precision highp sampler2DShadow; precision highp sampler2DArray;\n", defines, src};
        glShaderSource(s, 3, full, 0); glCompileShader(s); GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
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
    if (n == "steel") return C(0x464a52, GUNMETAL); if (n == "black") return C(0x23252a, GUNMETAL); if (n == "wood") return C(0x96521f, WOOD);
    if (n == "tan") return C(0x917d58, MATTE); if (n == "green") return C(0x4c593e, MATTE); if (n == "brass") return C(0xcaa450, GUNMETAL);
    if (n == "glass") return C(0x1d4a66, GLASS); if (n == "glove") return C(0x2a2c2f, CLOTH); if (n == "skin") return C(0xba8566, MATTE);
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
    Builder& Box(const std::string& m, float w, float h, float d, float x, float y, float z) {   // gun parts have chamfered edges
        float c = std::min({w, h, d}) * .22f; if (c < .0015f) return box(paint(m), {w, h, d}, {x, y, z});
        float f = -z, pts[16] = {f - d / 2 + c, y - h / 2, f + d / 2 - c, y - h / 2, f + d / 2, y - h / 2 + c, f + d / 2, y + h / 2 - c, f + d / 2 - c, y + h / 2, f - d / 2 + c, y + h / 2, f - d / 2, y + h / 2 - c, f - d / 2, y - h / 2 + c};
        size_t from = v.size(); profile(paint(m), w, c, pts, 8); for (size_t i = from; i < v.size(); i++) v[i].p.x += x; return *this;
    }
    Builder& Tube(const std::string& m, float r, float len, float x, float y, float f, int seg = 24) { return cyl(paint(m), r, r, len, {x, y, -f}, {PI / 2, 0, 0}, seg); }
    Builder& Cyl(const std::string& m, float t, float b, float h, V3 p, V3 rot = {}, int seg = 12) { return cyl(paint(m), t, b, h, p, rot, seg); }
    Builder& Ball(const std::string& m, float r, V3 p, int seg = 12, V3 s = {1, 1, 1}) { return ball(paint(m), r, p, seg, s); }
    // side profile given as (forward, up) pairs, extruded to a width with chamfered edges
    template <class... F> Builder& Profile(const std::string& m, float width, float bevel, F... f) { float a[] = {(float)f...}; return profile(paint(m), width, std::min(bevel * 1.6f, width * .38f), a, (int)sizeof...(F) / 2); }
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
// A gloved hand closed on the weapon at `at`. side +1: trigger hand; -1: support hand under the front.
inline void arm(Builder& b, int team, int side, V3 at) {
    Paint glove = paint("glove"), pad = paint("black"), sleeve = paint(team == 1 ? "sleeveT" : "sleeveCT");
    float s = (float)side;
    auto P = [&](float x, float y, float z) { return at + V3{s * x, y, z}; };
    auto bone = [&](Paint q, float r, V3 from, V3 to) { b.capsule(q, r, from, to, 8); };
    for (int f = 0; f < 4; f++) {   // four fingers, three joints each, wrapped round the front
        float y = .012f - f * .021f, r = f == 3 ? .0088f : .0102f;
        V3 k0 = P(.03f, y, .008f), k1 = P(.027f, y - .002f, -.03f), k2 = P(-.008f, y - .004f, -.042f), k3 = P(-.028f, y - .005f, -.018f);
        bone(glove, r, k0, k1); bone(glove, r * .95f, k1, k2); bone(glove, r * .88f, k2, k3);
        b.box(pad, {.012f, .013f, .016f}, P(.035f, y, -.012f));   // knuckle guard
    }
    for (float y : {.01f, -.012f, -.034f, -.052f}) bone(glove, .0135f, P(.03f, y, .008f), P(.018f, y - .004f, .045f));   // palm and back of the hand
    bone(glove, .016f, P(-.004f, .012f, .038f), P(-.03f, .02f, .008f)); bone(glove, .0115f, P(-.03f, .02f, .008f), P(-.03f, .026f, -.03f));   // thumb
    V3 wrist = P(.026f, -.035f, .065f), elbow = P(.15f, -.2f, .36f), d = elbow - wrist;
    bone(glove, .031f, P(.02f, -.022f, .032f), wrist);
    bone(pad, .036f, wrist + d * .03f, wrist + d * .12f);   // cuff strap
    bone(glove, .034f, wrist + d * .12f, wrist + d * .2f);
    bone(sleeve, .045f, wrist + d * .23f, wrist + d * .55f); bone(sleeve, .055f, wrist + d * .55f, elbow);
    bone(sleeve, .051f, wrist + d * .24f, wrist + d * .27f);   // sleeve hem
}

// ---- assets -----------------------------------------------------------------
// Each platform says how to read a file from native/assets (APK assets on Android).
inline std::function<std::vector<uint8_t>(const char*)> asset;
struct Image { int w = 0, h = 0; uint8_t* px = nullptr; Image(const char* name) { auto d = asset(name); int n; px = stbi_load_from_memory(d.data(), (int)d.size(), &w, &h, &n, 4); if (!px) { fprintf(stderr, "missing asset %s\n", name); abort(); } } ~Image() { stbi_image_free(px); } };
inline void filtering(GLenum target, GLint wrap) { glGenerateMipmap(target); glTexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(target, GL_TEXTURE_WRAP_S, wrap); glTexParameteri(target, GL_TEXTURE_WRAP_T, wrap); }
// A vertical strip of square photo textures, one per layer.
inline GLuint surfaces(const char* name, const char* alpha = nullptr) {
    Image im(name); if (alpha) { Image a(alpha); for (int i = 0; i < im.w * im.h; i++) im.px[i * 4 + 3] = a.px[i * 4]; } GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D_ARRAY, t);
    glTexStorage3D(GL_TEXTURE_2D_ARRAY, 10, GL_RGBA8, im.w, im.w, LAYERS);
    glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0, im.w, im.w, LAYERS, GL_RGBA, GL_UNSIGNED_BYTE, im.px);
    filtering(GL_TEXTURE_2D_ARRAY, GL_REPEAT); return t;
}

// Shortest rotation taking direction a onto direction b.
inline M4 turn(V3 a, V3 b) {
    a = norm(a); b = norm(b); V3 v = cross(a, b); float c = dot(a, b), k = 1 / std::max(1e-4f, 1 + c); M4 r;
    float m[9] = {v.x * v.x * k + c, v.x * v.y * k + v.z, v.x * v.z * k - v.y, v.x * v.y * k - v.z, v.y * v.y * k + c, v.y * v.z * k + v.x, v.x * v.z * k + v.y, v.y * v.z * k - v.x, v.z * v.z * k + c};
    for (int col = 0; col < 3; col++) for (int row = 0; row < 3; row++) r.m[col * 4 + row] = m[col * 3 + row];
    return r;
}
inline M4 about(V3 rest, V3 now, const M4& rot) { return M4::move(now) * rot * M4::move(rest * -1); }

// ---- soldiers: a skinned human with eleven bones -----------------------------
enum { HIPS, CHEST, HEAD, UPPER_R, FORE_R, THIGH_R, SHIN_R, UPPER_L, FORE_L, THIGH_L, SHIN_L, BONES };
struct Soldier {
    GLuint vao = 0, vbo = 0, tex = 0; int count = 0; V3 joint[BONES], end[BONES]; Mesh vest, hat;
    void load(int team) {
        auto d = asset(team == 1 ? "soldier1.bin" : "soldier2.bin"); uint32_t n; memcpy(&n, d.data(), 4); count = (int)n;
        for (int b = 0; b < BONES; b++) { memcpy(&joint[b], d.data() + 4 + b * 24, 12); memcpy(&end[b], d.data() + 16 + b * 24, 12); }
        const uint8_t* verts = d.data() + 4 + BONES * 24;
        glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo); glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo);  glBufferData(GL_ARRAY_BUFFER, n * 40u, verts, GL_STATIC_DRAW);
        for (int i = 0; i < 6; i++) glEnableVertexAttribArray(i);
        glVertexAttribPointer(0, 3, GL_FLOAT, 0, 40, (void*)0); glVertexAttribPointer(1, 3, GL_FLOAT, 0, 40, (void*)12); glVertexAttribPointer(2, 2, GL_FLOAT, 0, 40, (void*)24);
        glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, 1, 40, (void*)32); glVertexAttribPointer(4, 2, GL_UNSIGNED_BYTE, 0, 40, (void*)36); glVertexAttribPointer(5, 2, GL_UNSIGNED_BYTE, 1, 40, (void*)38);
        glBindVertexArray(0);
        Image im(team == 1 ? "soldier1.jpg" : "soldier2.jpg"); glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, im.w, im.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, im.px); filtering(GL_TEXTURE_2D, GL_CLAMP_TO_EDGE);
        gear(team);
    }
    // plate carrier, pouches and headgear, modelled around the skeleton's rest pose
    void gear(int team) {
        bool t = team == 1; auto C = [](int h, int m) { return Paint{{(h >> 16) / 255.f, ((h >> 8) & 255) / 255.f, (h & 255) / 255.f}, m}; };
        Paint cloth = C(t ? 0x574a30 : 0x1d2636, CLOTH), strap = C(t ? 0x3c3322 : 0x11161f, CLOTH), metal = C(0x24272b, GUNMETAL);
        float y = joint[CHEST].y, top = joint[HEAD].y - .07f, z = joint[CHEST].z; Builder b;
        b.profile(cloth, .29f, .025f, std::vector<float>{.105f - z, y - .04f, .155f - z, y + .05f, .165f - z, top - .13f, .12f - z, top - .04f, .06f - z, top - .04f, .07f - z, y - .04f}.data(), 6);
        b.profile(cloth, .29f, .025f, std::vector<float>{-.08f - z, y - .04f, -.07f - z, top - .03f, -.13f - z, top - .03f, -.17f - z, top - .14f, -.15f - z, y - .02f}.data(), 5);
        for (float x : {-.095f, 0.f, .095f}) b.box(strap, {.075f, .11f, .05f}, {x, y + .02f, z - .17f});
        for (float x : {-.1f, .1f}) b.box(strap, {.045f, .025f, .22f}, {x, top - .025f, z - .02f});
        b.box(strap, {.33f, .045f, .22f}, {0, joint[HIPS].y + .04f, joint[HIPS].z}).box(strap, {.08f, .13f, .07f}, {.2f, joint[HIPS].y - .05f, joint[HIPS].z});
        vest.upload(b.v); b.v.clear();
        V3 h{0, joint[HEAD].y + .165f, joint[HEAD].z - .01f};
        if (!t) {
            b.ball(cloth, .128f, h + V3{0, .022f, .006f}, 18, {1, .78f, 1.08f}).box(strap, {.2f, .022f, .06f}, h + V3{0, .03f, -.118f}).box(metal, {.035f, .07f, .08f}, h + V3{-.122f, -.04f, 0}).box(metal, {.035f, .07f, .08f}, h + V3{.122f, -.04f, 0}).box(C(0x16242e, GUNMETAL), {.15f, .038f, .02f}, h + V3{0, .062f, -.128f});
        } else b.ball(C(0x5c5236, CLOTH), .128f, h + V3{0, .03f, .008f}, 18, {1, .74f, 1.08f}).box(strap, {.23f, .018f, .23f}, h + V3{0, .006f, .004f}).box(metal, {.05f, .03f, .02f}, h + V3{0, .07f, -.125f})
            .capsule(C(0x8c2f22, CLOTH), .03f, {-.05f, joint[HEAD].y - .01f, joint[HEAD].z - .06f}, {.05f, joint[HEAD].y - .01f, joint[HEAD].z - .06f}, 12);
        hat.upload(b.v);
    }
    void draw() const { glBindVertexArray(vao); glDrawArrays(GL_TRIANGLES, 0, count); }
    // two-bone reach: poses one arm so its hand lands on `hand`
    void reach(M4* B, int up, V3 from, V3 hand, V3 pole) const {
        int low = up + 1; V3 to = hand - from; float l1 = len(end[up] - joint[up]), l2 = len(end[low] - joint[low]) + .06f, d = clampf(len(to), .05f, l1 + l2 - .005f);
        V3 dir = norm(to), side = norm(pole - dir * dot(pole, dir));
        float ca = clampf((l1 * l1 + d * d - l2 * l2) / (2 * l1 * d), -1, 1);
        V3 elbow = from + dir * (l1 * ca) + side * (l1 * std::sqrt(1 - ca * ca));
        B[up] = about(joint[up], from, turn(end[up] - joint[up], elbow - from));
        B[low] = about(joint[low], elbow, turn(end[low] - joint[low], hand - elbow));
    }
};

// ---- the map ----------------------------------------------------------------
struct World {
    static const int CH = 4;
    Mesh chunk[CH * CH], near[CH * CH];   // near: individual bricks
    void build(const Map& m) {
        const Theme& t = m.th; Builder b[CH * CH], fine[CH * CH];
        // a course of separate bricks standing proud of the wall face: front and four sides each
        auto lay = [&](Builder& bb, V3 o, V3 du, V3 in, float y0, float y1, V3 col, int mat, float bw, float bh, int seed) {
            V3 along = norm(du); float wide = len(du);
            int row = 0;
            for (float y = y0; y + bh * .6f < y1; y += bh, row++)
                for (float a = row % 2 ? -bw / 2 : 0; a < wide - .02f; a += bw) {
                    float a0 = std::max(a, 0.f) + .008f, a1 = std::min(a + bw, wide) - .008f, top = std::min(y + bh, y1) - .016f; if (a1 - a0 < .05f) continue;
                    unsigned r = (unsigned)(seed * 31 + row * 101 + (int)((a + 1) * 53)); r ^= r << 13; r ^= r >> 17;
                    if (r % 29 == 0) continue;   // a brick that has fallen out
                    float out = (r % 13 == 1 ? .003f : .008f + (r % 5) * .0022f); V3 c = col * (.82f + (r >> 3) % 11 * .034f);
                    auto P = [&](float u, float v, float d) { return o + along * u + V3{0, v, 0} + in * d; };
                    // four front corners, each knocked about a little; some have a piece broken off
                    V2 k[4] = {{a0, y}, {a1, y}, {a1, top}, {a0, top}}; float dx[4] = {1, -1, -1, 1}, dy[4] = {1, 1, -1, -1}; V2 f[4];
                    for (int i = 0; i < 4; i++) { unsigned q = (r >> (i * 5)) & 31; float e = .005f + (q % 7) * .0018f, chip = (r % 6 == 2 && i == (int)((r >> 8) % 4)) ? .04f + (r >> 11) % 5 * .012f : 0;
                        f[i] = {k[i].x + dx[i] * (e + chip), k[i].y + dy[i] * (e + chip * .7f)}; }
                    Paint q{c, mat}; float d[4]; for (int i = 0; i < 4; i++) d[i] = out + (((r >> (i * 3)) % 5) - 2.f) * .0012f;
                    bb.quad(P(f[0].x, f[0].y, d[0]), P(f[1].x, f[1].y, d[1]), P(f[2].x, f[2].y, d[2]), P(f[3].x, f[3].y, d[3]), in, q);
                    const V3 side[4] = {V3{0, -1, 0}, along, V3{0, 1, 0}, along * -1};
                    for (int i = 0; i < 4; i++) { int n = (i + 1) % 4; bb.quad(P(k[i].x, k[i].y, 0), P(k[n].x, k[n].y, 0), P(f[n].x, f[n].y, d[n]), P(f[i].x, f[i].y, d[i]), side[i] + in, q); }
                }
        };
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
                    Builder& nb = fine[(j * CH / Map::N) * CH + i * CH / Map::N];
                    lay(nb, o, du, in, 0, .88f, t.base, STONE, .5f, .22f, h);
                    if (wm == BRICK) lay(nb, o, du, in, .98f, Map::WALL - .06f, wc, STONE, .4f, .19f, h + 3);
                    else if ((h + d[0] + d[1] * 2 + 8) % 4 == 0) for (int step = 0; step < 4; step++)   // plaster fallen away to the bricks behind
                        lay(nb, o + du * (.06f + .02f * ((step * 7 + h) % 3)), du * (.34f - step * .06f), in, .98f + step * .19f, 1.17f + step * .19f, t.brick, STONE, .22f, .19f, h + step);
                    if ((h + d[0] * 5 + d[1] + 16) % 3 == 0) for (int n = 0; n < 7; n++) {   // broken bricks lying along the wall
                        unsigned r = (unsigned)(h * 97 + n * 61 + d[0] * 13); V3 at = o + du * ((r % 90) / 100.f + .05f) + in * (.1f + (r >> 7) % 20 / 60.f);
                        float sz = .6f + (r >> 3) % 6 * .1f;
                        nb.box({t.brick * (.8f + (r >> 5) % 5 * .08f), STONE}, {.17f * sz, .07f * sz, .1f * sz}, at + V3{0, .03f * sz, 0}, (r % 31) * .2f, ((r >> 9) % 7) * .06f); }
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
                for (int s = 0; s < 4; s++) {   // posts against the walls hold the roof up
                    int di = s == 0 ? -1 : s == 1 ? 1 : 0, dj = s == 2 ? -1 : s == 3 ? 1 : 0;
                    if (m.at(i + di, j + dj) == '#') bb.box({t.wood * .6f, WOOD}, {.16f, Map::ROOF, .16f}, {x + 1 + di * .92f, Map::ROOF / 2, z + 1 + dj * .92f});
                }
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
        for (int c = 0; c < CH * CH; c++) { chunk[c].mn = {1e9f, 1e9f, 1e9f}; chunk[c].mx = {-1e9f, -1e9f, -1e9f}; chunk[c].upload(b[c].v); near[c].mn = {1e9f, 1e9f, 1e9f}; near[c].mx = {-1e9f, -1e9f, -1e9f}; near[c].upload(fine[c].v); }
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
uniform sampler2DArray uTex, uNorm; uniform sampler2DShadow uStatic, uMoving;
#ifdef SKIN
uniform sampler2D uSkin; in vec2 vUv;
#else
uniform mat4 uModel;
#endif
uniform vec3 uSunDir, uSunCol, uAmb, uBounce, uFog, uCam; uniform float uQuality, uShade, uScale, uBright, uRelief, uAO; uniform vec3 uTint;
out vec4 o;
float pcf(sampler2DShadow s, vec4 p, float texel){ vec3 c=p.xyz/p.w*0.5+0.5; if(c.x<0.0||c.x>1.0||c.y<0.0||c.y>1.0||c.z>1.0) return 1.0; c.z-=0.0012;
 if(uQuality<1.5) return texture(s,c);
 float a=0.0; for(int x=-1;x<=1;x++) for(int y=-1;y<=1;y++) a+=texture(s,c+vec3(vec2(x,y)*texel,0.0)); return a/9.0; }
void main(){
 vec3 N=normalize(vN);
#ifdef SKIN
 vec3 albedo=pow(texture(uSkin,vUv).rgb*vCol.rgb,vec3(2.2)); int layer=8;
 // woven cloth grain and wrinkle bumps, pinned to the body's rest pose so they move with it
 vec3 sw=pow(abs(normalize(vLN)),vec3(4.0)); sw/=sw.x+sw.y+sw.z; vec3 sp=vL*5.0;
 vec4 weave=texture(uTex,vec3(sp.zy,8))*sw.x+texture(uTex,vec3(sp.xz,8))*sw.y+texture(uTex,vec3(sp.xy,8))*sw.z;
 albedo*=clamp(pow(weave.g*2.0,1.6),0.55,1.5); float smoothness=weave.a*0.6;
 vec2 bump=(texture(uNorm,vec3(sp.xy,8)).xy+texture(uNorm,vec3(sp.zy*0.4,7)).xy)-1.0; N=normalize(N+vec3(bump.x,bump.y,bump.x*0.5)*0.7);
#else
 vec3 nl=normalize(vLN), w=pow(abs(nl),vec3(6.0)); w/=w.x+w.y+w.z;
 vec3 p=vL*uScale; int layer=int(vMat+0.5);
 if(layer==12){ o=vec4(vCol.rgb*1.15,1.0); return; }
 if(layer==14){ vec3 n=normalize(vN), V=normalize(uCam-vW), R=reflect(-V,n); float f=pow(1.0-abs(dot(n,V)),3.0);
  vec3 c=mix(vec3(0.015,0.03,0.05), mix(uBounce,uAmb*1.4,smoothstep(-0.25,0.35,R.y)), 0.35+0.65*f);
  c+=mix(vec3(0.35,0.08,0.45),vec3(0.05,0.4,0.3),clamp(R.x*2.0+R.y+0.4,0.0,1.0))*0.22;   // coating
  c+=uSunCol*pow(max(dot(R,uSunDir),0.0),60.0)*0.9;
  o=vec4(pow(c,vec3(1.0/2.2)),1.0); return; }
 vec2 ux=p.zy, uy=p.xz, uz=p.xy; float cavity=1.0;
 // parallax: recessed joints shift with the view, so bricks and paving stand out
 if(uRelief>0.5 && (layer==1||layer==3||layer==4)){ vec3 e=normalize(uCam-vW);
  float hx=texture(uNorm,vec3(ux,layer)).a, hy=texture(uNorm,vec3(uy,layer)).a, hz=texture(uNorm,vec3(uz,layer)).a;
  ux-=e.zy/max(abs(e.x),0.35)*(1.0-hx)*0.06; uy-=e.xz/max(abs(e.y),0.35)*(1.0-hy)*0.06; uz-=e.xy/max(abs(e.z),0.35)*(1.0-hz)*0.06;
  float h=hx*w.x+hy*w.y+hz*w.z; cavity=mix(0.35,1.0,smoothstep(0.45,0.95,h)); }
 vec4 t4=texture(uTex,vec3(ux,layer))*w.x+texture(uTex,vec3(uy,layer))*w.y+texture(uTex,vec3(uz,layer))*w.z;
 vec3 t=t4.rgb; float smoothness=t4.a;
 vec3 albedo=pow(vCol.rgb,vec3(2.2))*pow(t*2.0,vec3(2.0))*cavity;
 if(layer==11){   // worn gunmetal: scratches show brighter, shinier steel
  float scratch=smoothstep(0.56,0.72,texture(uTex,vec3(p.zy*0.6,6)).g*w.x+texture(uTex,vec3(p.xz*0.6,6)).g*w.y+texture(uTex,vec3(p.xy*0.6,6)).g*w.z);
  albedo=mix(albedo,vec3(0.22,0.21,0.19),scratch*0.6); smoothness=mix(smoothness,0.85,scratch); }
 // triplanar normal maps
 vec2 nx=texture(uNorm,vec3(ux,layer)).xy*2.0-1.0, ny=texture(uNorm,vec3(uy,layer)).xy*2.0-1.0, nz=texture(uNorm,vec3(uz,layer)).xy*2.0-1.0;
 vec3 bend=w.x*vec3(0.0,-nx.y,nx.x)+w.y*vec3(ny.x,0.0,-ny.y)+w.z*vec3(nz.x,-nz.y,0.0);
 N=normalize(mat3(uModel)*(nl+bend*1.35));
#endif
 albedo*=max(1.0+uTint,0.0);
 float ndl=max(dot(N,uSunDir),0.0), sh=1.0;
 if(uShade<0.0){ if(uQuality>0.5){ sh=min(pcf(uStatic,vS,1.0/2048.0), pcf(uMoving,vD,1.0/1024.0)); } } else sh=uShade;
 float ao=uAO>0.5?vCol.a:1.0; ao*=ao*0.5+0.5;
 vec3 hemi=mix(uBounce,uAmb,N.y*0.5+0.5);
 vec3 V=normalize(uCam-vW), H=normalize(V+uSunDir);
 float metal = layer==11 ? 1.0 : layer==6 ? 0.6 : 0.0;
 float gloss = mix(4.0, 70.0, smoothness*smoothness) + metal*14.0;
 float spec = 0.012 + smoothness*smoothness*0.3 + metal*0.22;
 float fres=pow(1.0-max(dot(N,V),0.0),5.0);
 vec3 c=albedo*(uSunCol*ndl*sh*1.65 + hemi*ao*1.25) + uSunCol*pow(max(dot(N,H),0.0),gloss)*spec*sh*ndl*4.0 + uAmb*fres*spec*ao;
 float d=length(uCam-vW), f=clamp((d-18.0)/110.0,0.0,0.65);
 c=mix(c,pow(uFog,vec3(2.2)),f);
 if(layer==11){ vec3 R=reflect(-V,N); c+=mix(uBounce,uAmb,smoothstep(-0.2,0.4,R.y))*(0.08+fres*0.5)*ao; }
 c*=uBright*0.72;
 c=(c*(2.51*c+0.03))/(c*(2.43*c+0.59)+0.14);   // filmic tone curve
 o=vec4(pow(c,vec3(1.0/2.2)),1.0);
})";
static const char* SKIN_VS = R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aN; layout(location=2) in vec2 aUv; layout(location=3) in vec4 aCol; layout(location=4) in vec2 aBone; layout(location=5) in vec2 aW;
uniform mat4 uVP, uSun, uDyn, uBones[11];
out vec3 vW, vN, vL, vLN; out vec4 vCol, vS, vD; out vec2 vUv; flat out float vMat;
void main(){ mat4 m=uBones[int(aBone.x)]*aW.x+uBones[int(aBone.y)]*aW.y; vec4 w=m*vec4(aPos,1.0); vW=w.xyz; vN=mat3(m)*aN; vL=aPos; vLN=aN; vCol=aCol; vUv=aUv; vMat=8.0;
 vS=uSun*vec4(w.xyz+normalize(vN)*0.03,1.0); vD=uDyn*vec4(w.xyz+normalize(vN)*0.03,1.0); gl_Position=uVP*w; })";
static const char* DEPTH_VS = "layout(location=0) in vec3 aPos; uniform mat4 uVP, uModel; void main(){ gl_Position=uVP*uModel*vec4(aPos,1.0); }";
static const char* DEPTH_FS = "void main(){}";
static const char* SKY_VS = R"(out vec2 v; void main(){ vec2 p=vec2(gl_VertexID==1?3.0:-1.0, gl_VertexID==2?3.0:-1.0); v=p; gl_Position=vec4(p,0.9999,1.0); })";
static const char* SKY_FS = R"(precision mediump sampler3D; in vec2 v; uniform vec3 uTop,uLow,uSunDir,uRight,uUp,uFwd; uniform float uBright,uTime; uniform int uSteps; uniform sampler3D uNoise; out vec4 o;
float density(vec3 p, float h){ vec3 q=p*0.045+vec3(uTime*0.0016,0.0,uTime*0.0007); float f=texture(uNoise,q).r*0.66+texture(uNoise,q*2.7).r*0.27+texture(uNoise,q*6.1).r*0.07; return smoothstep(0.53,0.74,f-abs(h-0.35)*0.16); }
void main(){ vec3 d=normalize(uFwd+uRight*v.x+uUp*v.y); vec3 c=mix(uLow,uTop,pow(clamp(d.y,0.0,1.0),0.55));
 float s=max(dot(d,uSunDir),0.0); c+=vec3(1.0,0.86,0.6)*(pow(s,900.0)*1.4+pow(s,24.0)*0.22);
 if(d.y>0.01 && uSteps>0){ // ray march through a cloud layer; one extra sample towards the sun shades each step
  float t0=4.0/(d.y+0.12), dt=t0*0.6/float(uSteps), seen=1.0; vec3 lit=vec3(0.0), shade=mix(uTop,vec3(0.62,0.64,0.70),0.6);
  float jitter=0.5+0.5*fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(0.06711056,0.00583715))));
  for(int i=0;i<uSteps && seen>0.03;i++){ float h=(float(i)+jitter)/float(uSteps); vec3 p=d*(t0+h*t0*0.6); float a=density(p,h); if(a<=0.0) continue;
   float sun=exp(-2.4*density(p+uSunDir*0.7,h+0.2)); vec3 k=mix(shade,vec3(1.08,1.02,0.94),sun*(0.55+0.45*h)); k+=vec3(1.0,0.85,0.6)*pow(s,8.0)*sun*0.35;
   float step_=1.0-exp(-a*dt*2.6); lit+=seen*step_*k; seen*=1.0-step_; }
  float fade=smoothstep(0.01,0.18,d.y); c=mix(c,c*seen+lit,fade); }
 o=vec4(c*uBright,1.0); })";
static const char* FX_VS = R"(layout(location=0) in vec3 aPos; layout(location=1) in vec2 aUv; layout(location=2) in vec4 aCol; uniform mat4 uVP; out vec2 vUv; out vec4 vCol; void main(){ vUv=aUv; vCol=aCol; gl_Position=uVP*vec4(aPos,1.0); })";
static const char* FX_FS = R"(in vec2 vUv; in vec4 vCol; out vec4 o; void main(){ float d=dot(vUv,vUv); o=vec4(vCol.rgb, vCol.a*clamp(1.0-d,0.0,1.0)); })";

static const char* SMOKE_FS = R"(precision mediump sampler3D; in vec2 vUv; in vec4 vCol; uniform sampler3D uNoise; out vec4 o;
void main(){ float d=dot(vUv,vUv); if(d>1.0) discard; vec3 q=vec3(vUv*0.11+vCol.r*3.1, vCol.b+vCol.r);
 float n=texture(uNoise,q).r*0.65+texture(uNoise,q*2.6).r*0.35; float a=vCol.a*smoothstep(1.0,0.15,d+(0.5-n)*1.3);
 float light=clamp(0.42+vCol.g*0.34+vUv.y*0.12+(n-0.5)*0.5,0.0,1.0); o=vec4(mix(vec3(0.30,0.32,0.35),vec3(0.86,0.86,0.84),light),a); })";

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
