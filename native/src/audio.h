// Synthesised sound, positional mixer and a reverb whose wetness follows the space around the listener.
#pragma once
#include <vector>
#include <map>
#include <string>
#include <mutex>
#include <functional>
#include "math.h"

struct Audio {
    static const int RATE = 22050;
    std::map<std::string, std::vector<float>> bank;
    struct Voice { const std::vector<float>* s = nullptr; float pos = 0, step = 1, l = 0, r = 0, lp = 1, z = 0, send = 0; } voices[32];
    struct Comb { std::vector<float> b; int i = 0; float fb = .8f, damp = 0; float run(float x) { float y = b[i]; damp = y * .6f + damp * .4f; b[i] = x + damp * fb; i = (i + 1) % b.size(); return y; } } comb[2][4];
    struct Pass { std::vector<float> b; int i = 0; float run(float x) { float y = b[i], out = y - x; b[i] = x + y * .5f; i = (i + 1) % b.size(); return out; } } pass[2][2];
    std::mutex lock;
    float wet = .2f, master = .8f, sfx = 1, steps = 1, ui = .7f, stereo = .8f, music = 0;   // music: menu loop volume
    std::function<bool(V3)> blocked; size_t beat = 0;
    V3 ear; float earYaw = 0; int next = 0;

    void init() {
        static const int cl[4] = {557, 593, 641, 677}, pl[2] = {278, 220};
        for (int c = 0; c < 2; c++) { for (int k = 0; k < 4; k++) comb[c][k].b.assign(cl[k] + c * 23, 0); for (int k = 0; k < 2; k++) pass[c][k].b.assign(pl[k] + c * 11, 0); }
        auto E = [](float t, float d) { return std::exp(-t / d); };
        auto S = [](float f, float t) { return std::sin(TAU * f * t); };
        auto add = [&](const char* name, float secs, std::function<float(float, float, float)> f) {
            auto& v = bank[name]; v.resize((int)(secs * RATE)); float low = 0;
            for (size_t i = 0; i < v.size(); i++) { float n = frand() * 2 - 1; low += (n - low) * .16f; v[i] = clampf(f(i / (float)RATE, n, low), -1, 1) * std::min(1.f, (v.size() - i) / 100.f); }
        };
        // a gunshot is a sharp crack, a noisy body, a low thump and a short mechanical clack
        auto shot = [&](const char* name, float secs, float crack, float body, float f, float tail) {
            add(name, secs, [=](float t, float n, float lp) { return std::tanh(2.2f * (n * E(t, crack) * .8f + lp * E(t, body) * 2.4f + S(f * std::max(.25f, 1 - t * 2.2f), t) * E(t, body) * .9f + lp * E(t, tail) * .3f + (t > .045f ? n * E(t - .045f, .006f) * .25f : 0))) * .85f; });
        };
        shot("pistol", .4f, .011f, .035f, 190, .1f); shot("magnum", .7f, .018f, .09f, 90, .22f); shot("smg", .3f, .01f, .028f, 220, .07f);
        shot("ak", .6f, .018f, .075f, 100, .17f); shot("rifle", .5f, .013f, .055f, 145, .15f); shot("shotgun", .8f, .032f, .12f, 70, .26f); shot("sniper", 1.4f, .02f, .17f, 55, .5f); shot("lmg", .5f, .016f, .07f, 85, .12f);
        add("silenced", .22f, [=](float t, float n, float lp) { return (n - lp) * E(t, .016f) * .5f + lp * E(t, .045f) + S(140, t) * E(t, .02f) * .3f; });
        add("knife", .22f, [=](float t, float n, float lp) { return (n - lp) * std::pow(std::sin(PI * std::min(1.f, t / .22f)), 3.f) * .35f; });
        auto clicks = [&](const char* name, float secs, std::vector<std::pair<float, float>> at) {
            add(name, secs, [=](float t, float n, float) { float s = 0; for (auto& [a, f] : at) if (t >= a) s += (n * .5f + S(f, t - a) * .5f) * E(t - a, .012f); return s * .8f; });
        };
        clicks("dry", .08f, {{0, 2400}}); clicks("reload", 1.4f, {{.15f, 900}, {.21f, 600}, {.8f, 700}, {1.15f, 1800}, {1.24f, 1100}}); clicks("draw", .3f, {{.02f, 800}, {.14f, 1500}});
        clicks("plant", .7f, {{0, 1300}, {.15f, 1500}, {.3f, 1700}, {.45f, 2100}}); clicks("buy", .2f, {{0, 2200}, {.06f, 3000}}); clicks("click", .05f, {{0, 1900}});
        add("step", .16f, [=](float t, float n, float lp) { return lp * E(t, .022f) * 1.4f + (n - lp) * E(t, .006f) * .12f + (t > .045f ? (n - lp) * E(t - .045f, .012f) * .1f : 0); });
        add("land", .25f, [=](float t, float, float lp) { return lp * E(t, .05f) * 2 + S(80, t) * E(t, .06f) * .5f; });
        add("hit", .07f, [=](float t, float n, float) { return (S(1500, t) + n * .4f) * E(t, .012f) * .6f; });
        add("head", .4f, [=](float t, float, float) { return (S(2350, t) + S(3520, t) * .5f) * E(t, .08f) * .45f; });
        add("hurt", .2f, [=](float t, float, float lp) { return (lp * 2 + S(120, t)) * E(t, .05f) * .7f; });
        add("beep", .09f, [=](float t, float, float) { return S(1850, t) * E(t, .06f) * .5f; });
        add("explode", 2.4f, [=](float t, float n, float lp) { return std::tanh((lp * 5 + S(48, t) * 1.5f + n * E(t, .08f)) * E(t, .55f)); });
        add("step_hard", .14f, [=](float t, float n, float lp) { return (n - lp) * E(t, .008f) * .5f + S(210, t) * E(t, .016f) * .4f + lp * E(t, .014f); });
        add("step_wood", .18f, [=](float t, float, float lp) { return (S(150, t) * .7f + S(340, t) * .25f) * E(t, .03f) + lp * E(t, .02f) * .9f; });
        // menu loop: four slow minor chords under a soft pulse, 8 s
        add("music", 8, [=](float t, float, float lp) { static const float root[4] = {110, 87.3f, 98, 82.4f}; float f = root[(int)(t / 2) % 4], u = std::fmod(t, 2.f), pad = std::min(1.f, u * 2) * std::min(1.f, (2 - u) * 2);
            return (S(f, t) * .22f + S(f * 1.5f, t) * .1f + S(f * 2.4f, t) * .07f) * pad + (S(55, t) * .25f + lp * .2f) * E(std::fmod(t, .5f), .07f); });
        auto chord = [&](const char* name, std::vector<float> notes, float gap) {
            add(name, 1.1f, [=](float t, float, float) { float s = 0; for (size_t i = 0; i < notes.size(); i++) if (t > i * gap) s += S(notes[i], t) * E(t - i * gap, .25f) * .22f; return s; });
        };
        chord("win", {523, 659, 784, 1046}, .14f); chord("lose", {440, 370, 311, 220}, .18f); chord("go", {660, 880}, .09f);
    }

    void play(const char* name, float vol = 1, const V3* at = nullptr, float rate = 1) {
        std::string n = name;
        vol *= master * (n.rfind("step", 0) == 0 || n == "land" ? steps : n == "click" || n == "buy" || n == "win" || n == "lose" || n == "go" ? ui : sfx);
        float pan = 0, lp = 1;
        if (at) {
            V3 d = *at - ear; float dist = std::hypot(d.x, d.z);
            vol /= 1 + dist * .11f; lp = clampf(1.15f - dist / 45, .18f, 1);   // distant sounds lose their highs
            if (blocked && blocked(*at)) { vol *= .5f; lp *= .3f; }   // behind a wall
            if (dist > .5f) pan = clampf((d.x * std::cos(earYaw) - d.z * std::sin(earYaw)) / dist, -1, 1) * stereo;
        }
        auto it = bank.find(n); if (vol < .01f || it == bank.end()) return;
        std::lock_guard<std::mutex> g(lock);
        voices[next++ % 32] = {&it->second, 0, rate * (.96f + frand() * .08f), vol * std::sqrt((1 - pan) / 2), vol * std::sqrt((1 + pan) / 2), lp, 0, n == "click" || n == "buy" || n == "hit" ? 0.f : 1.f};
    }

    // Fill interleaved stereo floats.
    void mix(float* out, int frames) {
        std::lock_guard<std::mutex> g(lock);
        const std::vector<float>& tune = bank["music"];
        for (int f = 0; f < frames; f++) {
            float l = 0, r = 0, send = 0;
            if (music > 0 && !tune.empty()) l = r = tune[beat++ % tune.size()] * music;
            for (auto& v : voices) {
                if (!v.s) continue;
                int i = (int)v.pos; if (i >= (int)v.s->size()) { v.s = nullptr; continue; }
                v.z += ((*v.s)[i] - v.z) * v.lp; v.pos += v.step;
                l += v.z * v.l; r += v.z * v.r; send += v.z * (v.l + v.r) * .5f * v.send;
            }
            for (int c = 0; c < 2; c++) {
                float y = 0; for (auto& k : comb[c]) { k.fb = .7f + wet * .25f; y += k.run(send * .25f); }
                for (auto& p : pass[c]) y = p.run(y);
                out[f * 2 + c] = std::tanh((c ? r : l) + y * wet * .9f);
            }
        }
    }
};
