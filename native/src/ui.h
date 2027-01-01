// 2D batch: rectangles, discs, lines and baked-font text, plus the buttons hit by touches.
#pragma once
#include <functional>
#include "gfx.h"
#include "font.h"

struct Col { float r, g, b, a = 1; Col alpha(float x) const { return {r, g, b, a * x}; } };
static const Col WHITE{.96f, .96f, .94f}, DIM{.72f, .75f, .78f}, PANEL{.05f, .065f, .085f, .72f}, ACCENT{.98f, .66f, .18f}, RED{.9f, .25f, .2f}, GREEN{.45f, .85f, .4f}, TEAM_T{.9f, .7f, .35f}, TEAM_CT{.45f, .68f, .95f};

struct UI {
    GLuint prog = 0, tex = 0, vao = 0, vbo = 0; std::vector<float> v;
    struct Hit { float x, y, w, h; std::function<void()> act; };
    std::vector<Hit> hits;
    float W = 1280, H = 720, u = 1;   // u = one design pixel at 720p

    void init() {
        prog = gfx::program("layout(location=0) in vec2 p; layout(location=1) in vec2 t; layout(location=2) in vec4 c; uniform vec2 uSize; out vec2 vt; out vec4 vc; void main(){ vt=t; vc=c; gl_Position=vec4(p.x/uSize.x*2.0-1.0, 1.0-p.y/uSize.y*2.0, 0.0, 1.0); }",
                            "in vec2 vt; in vec4 vc; uniform sampler2D uFont; out vec4 o; void main(){ o=vec4(vc.rgb, vc.a*texture(uFont,vt).r); }");
        std::vector<uint8_t> img; img.reserve(FONT_W * FONT_H);
        for (size_t i = 0; i + 1 < sizeof(FONT_RLE); i += 2) img.insert(img.end(), FONT_RLE[i], FONT_RLE[i + 1]);
        glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, FONT_W, FONT_H, 0, GL_RED, GL_UNSIGNED_BYTE, img.data()); glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo); glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo);
        for (int i = 0; i < 3; i++) glEnableVertexAttribArray(i);
        glVertexAttribPointer(0, 2, GL_FLOAT, 0, 32, (void*)0); glVertexAttribPointer(1, 2, GL_FLOAT, 0, 32, (void*)8); glVertexAttribPointer(2, 4, GL_FLOAT, 0, 32, (void*)16);
        glBindVertexArray(0);
    }
    void vert(float x, float y, float s, float t, Col c) { v.insert(v.end(), {x, y, s, t, c.r, c.g, c.b, c.a}); }
    void quad(const V2 p[4], Col c) { float s = 508.f / FONT_W, t = 412.f / FONT_H; for (int i : {0, 1, 2, 0, 2, 3}) vert(p[i].x, p[i].y, s, t, c); }
    void tri(V2 a, V2 b, V2 c, Col col) { float s = 508.f / FONT_W, t = 412.f / FONT_H; for (V2 p : {a, b, c}) vert(p.x, p.y, s, t, col); }
    void rect(float x, float y, float w, float h, Col c) { V2 p[4] = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}; quad(p, c); }
    void frame(float x, float y, float w, float h, float t, Col c) { rect(x, y, w, t, c); rect(x, y + h - t, w, t, c); rect(x, y, t, h, c); rect(x + w - t, y, t, h, c); }
    void line(float x0, float y0, float x1, float y1, float t, Col c) { float dx = x1 - x0, dy = y1 - y0, l = std::max(.001f, std::hypot(dx, dy)), nx = -dy / l * t / 2, ny = dx / l * t / 2; V2 p[4] = {{x0 + nx, y0 + ny}, {x1 + nx, y1 + ny}, {x1 - nx, y1 - ny}, {x0 - nx, y0 - ny}}; quad(p, c); }
    void disc(float x, float y, float r, Col c, float inner = 0) {
        for (int i = 0; i < 32; i++) { float a = TAU * i / 32, b = TAU * (i + 1) / 32; V2 p[4] = {{x + std::cos(a) * inner, y + std::sin(a) * inner}, {x + std::cos(a) * r, y + std::sin(a) * r}, {x + std::cos(b) * r, y + std::sin(b) * r}, {x + std::cos(b) * inner, y + std::sin(b) * inner}}; quad(p, c); }
    }
    static float width(const std::string& s, float size) { float w = 0; for (unsigned char ch : s) if (ch >= 32 && ch < 127) w += FONT_ADV[ch - 32]; return w * size / 40; }
    // align: 0 left, 1 centre, 2 right. y is the top of the line.
    void text(const std::string& s, float x, float y, float size, Col c = WHITE, int align = 0, bool shadow = true) {
        if (shadow) text(s, x + size * .06f, y + size * .06f, size, {0, 0, 0, c.a * .6f}, align, false);
        float k = size / 40; x -= width(s, size) * align * .5f;
        for (unsigned char ch : s) {
            if (ch < 32 || ch >= 127) continue;
            int g = ch - 32; float gw = std::min(41.f, FONT_ADV[g] + 3.f), sx = (g % 12) * 42 + 1.f, sy = (g / 12) * 50.f;
            V2 p[4] = {{x, y}, {x + gw * k, y}, {x + gw * k, y + 49 * k}, {x, y + 49 * k}};
            float s0 = sx / FONT_W, s1 = (sx + gw) / FONT_W, t0 = sy / FONT_H, t1 = (sy + 49) / FONT_H;
            vert(p[0].x, p[0].y, s0, t0, c); vert(p[1].x, p[1].y, s1, t0, c); vert(p[2].x, p[2].y, s1, t1, c);
            vert(p[0].x, p[0].y, s0, t0, c); vert(p[2].x, p[2].y, s1, t1, c); vert(p[3].x, p[3].y, s0, t1, c);
            x += FONT_ADV[g] * k;
        }
    }
    void hit(float x, float y, float w, float h, std::function<void()> act) { hits.push_back({x, y, w, h, std::move(act)}); }
    void button(float x, float y, float w, float h, const std::string& label, std::function<void()> act, bool on = false, float size = 0) {
        if (size == 0) size = h * .42f;
        rect(x, y, w, h, on ? ACCENT.alpha(.92f) : PANEL);
        frame(x, y, w, h, std::max(1.f, u), on ? ACCENT : Col{1, 1, 1, .14f});
        float fit = std::min(size, size * (w - 10 * u) / std::max(1.f, width(label, size)));
        text(label, x + w / 2, y + (h - fit * 1.05f) / 2, fit, on ? Col{.08f, .06f, .03f} : WHITE, 1, !on);
        hit(x, y, w, h, std::move(act));
    }
    bool tap(float x, float y) {
        for (int i = (int)hits.size() - 1; i >= 0; i--) { Hit& h = hits[i]; if (x >= h.x && x < h.x + h.w && y >= h.y && y < h.y + h.h) { auto act = h.act; if (act) act(); return true; } }
        return false;
    }
    void flush() {
        glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(prog); glUniform2f(gfx::U(prog, "uSize"), W, H); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex); glUniform1i(gfx::U(prog, "uFont"), 0);
        glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo); glBufferData(GL_ARRAY_BUFFER, v.size() * 4, v.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, (int)v.size() / 8);
        glBindVertexArray(0); glDisable(GL_BLEND); v.clear();
    }
};
