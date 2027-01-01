#pragma once
#include <cmath>
#include <algorithm>
#include <cstdlib>
#include <cstdint>
static const float PI = 3.14159265f, TAU = 6.2831853f;
struct V2 { float x = 0, y = 0; };
struct V3 {
    float x = 0, y = 0, z = 0;
    V3() = default; V3(float a, float b, float c) : x(a), y(b), z(c) {}
    float& operator[](int i) { return (&x)[i]; } float operator[](int i) const { return (&x)[i]; }
    V3 operator+(V3 o) const { return {x + o.x, y + o.y, z + o.z}; }
    V3 operator-(V3 o) const { return {x - o.x, y - o.y, z - o.z}; }
    V3 operator*(float s) const { return {x * s, y * s, z * s}; }
    V3 operator*(V3 o) const { return {x * o.x, y * o.y, z * o.z}; }
    V3& operator+=(V3 o) { x += o.x; y += o.y; z += o.z; return *this; }
};
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 norm(V3 a) { float l = len(a); return l > 0 ? a * (1 / l) : a; }
inline float flat(V3 a, V3 b) { return std::hypot(a.x - b.x, a.z - b.z); }
inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float angdiff(float a, float b) { return std::atan2(std::sin(a - b), std::cos(a - b)); }
inline float frand() { return rand() / (RAND_MAX + 1.f); }
inline V3 dirFrom(float yaw, float pitch) { return {-std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)}; }

struct M4 {
    float m[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};   // column major
    M4 operator*(const M4& o) const { M4 r; for (int c = 0; c < 4; c++) for (int i = 0; i < 4; i++) r.m[c*4+i] = m[i]*o.m[c*4] + m[4+i]*o.m[c*4+1] + m[8+i]*o.m[c*4+2] + m[12+i]*o.m[c*4+3]; return r; }
    static M4 move(V3 t) { M4 r; r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z; return r; }
    static M4 scale(V3 s) { M4 r; r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z; return r; }
    static M4 rotX(float a) { M4 r; r.m[5] = r.m[10] = std::cos(a); r.m[6] = std::sin(a); r.m[9] = -std::sin(a); return r; }
    static M4 rotY(float a) { M4 r; r.m[0] = r.m[10] = std::cos(a); r.m[8] = std::sin(a); r.m[2] = -std::sin(a); return r; }
    static M4 rotZ(float a) { M4 r; r.m[0] = r.m[5] = std::cos(a); r.m[1] = std::sin(a); r.m[4] = -std::sin(a); return r; }
    V3 point(V3 p) const { return {m[0]*p.x + m[4]*p.y + m[8]*p.z + m[12], m[1]*p.x + m[5]*p.y + m[9]*p.z + m[13], m[2]*p.x + m[6]*p.y + m[10]*p.z + m[14]}; }
    V3 dir(V3 p) const { return point(p) - V3{m[12], m[13], m[14]}; }
    static M4 perspective(float fovy, float aspect, float n, float f) { M4 r; float t = 1 / std::tan(fovy / 2); r.m[0] = t / aspect; r.m[5] = t; r.m[10] = (f + n) / (n - f); r.m[11] = -1; r.m[14] = 2 * f * n / (n - f); r.m[15] = 0; return r; }
    static M4 ortho(float l, float r_, float b, float t, float n, float f) { M4 r; r.m[0] = 2 / (r_ - l); r.m[5] = 2 / (t - b); r.m[10] = -2 / (f - n); r.m[12] = -(r_ + l) / (r_ - l); r.m[13] = -(t + b) / (t - b); r.m[14] = -(f + n) / (f - n); return r; }
    static M4 look(V3 eye, V3 to) { V3 f = norm(to - eye), s = norm(cross(f, std::fabs(f.y) > .99f ? V3{0,0,1} : V3{0,1,0})), u = cross(s, f); M4 r; r.m[0] = s.x; r.m[4] = s.y; r.m[8] = s.z; r.m[1] = u.x; r.m[5] = u.y; r.m[9] = u.z; r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z; r.m[12] = -dot(s, eye); r.m[13] = -dot(u, eye); r.m[14] = dot(f, eye); return r; }
};
