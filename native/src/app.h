// Screens (start, settings, armory, pause, buy, results), the in-match HUD and the movable touch controls.
#pragma once
#include "scene.h"
#include "ui.h"

enum Screen { HOME, PLAY, SETTINGS, ARMORY, MATCH, PAUSE, BUY, SCORES, LAYOUT };
struct Control { const char* id; const char* label; float x, y, r; };   // x,y: fraction of the screen; r: fraction of its height
inline std::vector<Control> defaultControls() {
    return {{"move", "", .14f, .70f, .17f}, {"fire", "FIRE", .86f, .64f, .095f}, {"fire2", "FIRE", .07f, .45f, .055f}, {"jump", "JUMP", .93f, .47f, .062f}, {"crouch", "DUCK", .93f, .84f, .062f},
            {"aim", "AIM", .79f, .44f, .055f}, {"reload", "RELOAD", .75f, .80f, .055f}, {"switch", "SWAP", .69f, .66f, .048f}, {"use", "USE", .77f, .28f, .055f}, {"buy", "BUY", .045f, .565f, .042f}, {"look", "INSPECT", .66f, .86f, .042f}, {"smoke", "SMOKE", .84f, .27f, .045f}, {"pause", "II", .255f, .07f, .035f}};
}

struct App {
    Settings set; Audio audio; gfx::Renderer render; UI ui; std::unique_ptr<Game> game; std::unique_ptr<Game> backdrop;
    Screen screen = HOME, before = HOME; std::string tab = "Video"; int side = 2, mapIndex = 0; Mode mode = COMPETITIVE; int picked = 0; bool quit = false;
    float time = 0, fps = 60; Pad pad; std::vector<Control> controls = defaultControls();
    struct Finger { int id = -1; std::string role; float x = 0, y = 0, ox = 0, oy = 0; } fingers[10];

    void init(const std::string& dir) { set.dir = dir; set.load(); audio.init(); loadControls(); }
    void graphics() { render.init(); ui.init(); }   // after every new GL context

    void loadControls() {
        controls = defaultControls();
        if (FILE* f = fopen((set.dir + "/controls.txt").c_str(), "r")) { char id[32]; float x, y, r; while (fscanf(f, "%31s %f %f %f", id, &x, &y, &r) == 4) for (auto& c : controls) if (!strcmp(c.id, id)) { c.x = clampf(x, 0, 1); c.y = clampf(y, 0, 1); c.r = clampf(r, .03f, .25f); } fclose(f); }
    }
    void saveControls() { if (FILE* f = fopen((set.dir + "/controls.txt").c_str(), "w")) { for (auto& c : controls) fprintf(f, "%s %g %g %g\n", c.id, c.x, c.y, c.r); fclose(f); } }

    void go(Screen s) { screen = s; release(); audio.play("click", .6f); }
    void release() { for (auto& f : fingers) f = Finger(); pad = Pad(); }
    void start(Mode m) { mode = m; game = std::make_unique<Game>(set, audio, maps()[m == AIM ? NMAPS : mapIndex], m, side); go(MATCH); }
    void leave() { game.reset(); go(HOME); }
    void back() {
        if (screen == MATCH) go(PAUSE);
        else if (screen == PAUSE || screen == BUY || screen == SCORES) go(MATCH);
        else if (screen == LAYOUT) { saveControls(); go(before); }
        else if (screen == SETTINGS) { set.save(); go(before); }
        else if (screen != HOME) go(HOME);
        else quit = true;
    }
    void pauseIfPlaying() { set.save(); if (screen == MATCH) { screen = PAUSE; } release(); }

    // ---- touch ----------------------------------------------------------------
    enum { DOWN, MOVE, UP };
    void touch(int id, int action, float x, float y) {
        Finger* f = nullptr; for (auto& q : fingers) if (q.id == id) f = &q;
        if (action == DOWN) {
            if (screen != MATCH && screen != LAYOUT) { ui.tap(x, y); return; }
            if (!f) for (auto& q : fingers) if (q.id < 0) { f = &q; break; }
            if (!f) return;
            *f = {id, "", x, y, x, y};
            if (screen == LAYOUT) {
                if (ui.tap(x, y)) { f->id = -1; return; }
                for (size_t i = 0; i < controls.size(); i++) if (std::hypot(x - controls[i].x * ui.W, y - controls[i].y * ui.H) < controls[i].r * ui.H) { picked = (int)i; f->role = "drag"; }
                return;
            }
            const Control* best = nullptr; float bd = 1;
            for (auto& c : controls) { if (!enabled(c)) continue; float d = std::hypot(x - c.x * ui.W, y - c.y * ui.H) / (c.r * ui.H * 1.12f); if (d < bd) { bd = d; best = &c; } }
            if (best) {
                f->role = best->id; press(f->role);
                if (f->role == "move") { f->ox = best->x * ui.W; f->oy = best->y * ui.H; }
            } else if (!ui.tap(x, y)) f->role = x < ui.W * .35f ? "move" : "drag";
            else f->id = -1;
            if (screen != MATCH) release();
        } else if (f) {
            float dx = x - f->x, dy = y - f->y; f->x = x; f->y = y;
            if (action == UP) { if (f->role == "use") pad.use = false; *f = Finger(); }
            else if (screen == LAYOUT) { if (f->role == "drag") { Control& c = controls[picked]; c.x = clampf(c.x + dx / ui.W, .02f, .98f); c.y = clampf(c.y + dy / ui.H, .03f, .97f); } }
            // look with empty space, and keep aiming while holding fire
            else if (f->role == "drag" || f->role == "fire" || f->role == "aim") { float k = 720 / ui.H; pad.look.x += dx * k; pad.look.y += dy * k; }
        }
    }
    bool enabled(const Control& c) const {
        if (!game || (game->phase == DONE && screen == MATCH)) return false;
        std::string id = c.id; Game& g = *game;
        if (id == "use") return g.mode == COMPETITIVE && (g.canPlant(g.me()) || g.canDefuse(g.me()));
        if (id == "buy") return g.canBuy();
        if (id == "smoke") return g.mode != AIM && (g.mode == PRACTICE || g.smokesLeft > 0);
        if (id == "aim") return weapons()[g.me().weapon()].zoom > 0;
        return true;
    }
    void press(const std::string& r) {
        if (r == "fire" || r == "fire2") pad.pressed = true;
        else if (r == "reload") pad.events.push_back("reload");
        else if (r == "aim") pad.events.push_back("scope");
        else if (r == "switch") pad.events.push_back("switch");
        else if (r == "crouch") pad.crouch = !pad.crouch;
        else if (r == "use") pad.use = true;
        else if (r == "buy") screen = BUY;
        else if (r == "pause") screen = PAUSE;
        else if (r == "look") render.view.inspect = 2.4f;
        else if (r == "smoke") pad.events.push_back("smoke");
    }
    void held() {
        pad.fire = pad.jump = false; pad.move = {};
        for (auto& f : fingers) {
            if (f.id < 0) continue;
            if (f.role == "fire" || f.role == "fire2") pad.fire = true;
            if (f.role == "jump") pad.jump = true;
            if (f.role == "move") { float r = .13f * ui.H, x = (f.x - f.ox) / r, y = (f.oy - f.y) / r, l = std::hypot(x, y); if (l > 1) { x /= l; y /= l; } pad.move = {x, y}; }
        }
    }

    // ---- frame ------------------------------------------------------------------
    void frame(float dt, int w, int h, GLuint target = 0) {
        dt = std::min(dt, .05f); time += dt; if (dt > 0) fps += (1 / dt - fps) * .05f;
        ui.W = (float)w; ui.H = (float)h; ui.u = h / 720.f; ui.hits.clear();
        audio.master = set("vol_master"); audio.sfx = set("vol_sfx"); audio.steps = set("vol_steps"); audio.ui = set("vol_ui"); audio.stereo = set("stereo");
        audio.music = screen == MATCH || screen == BUY || screen == SCORES || screen == PAUSE ? 0 : set("vol_music") * set("vol_master");
        if (game && (screen == MATCH || screen == BUY || screen == SCORES)) { held(); game->step(dt, pad); }
        if (game) render.draw(*game, set, w, h, target, dt);
        else {
            if (!backdrop || &backdrop->map != &maps()[mapIndex]) { backdrop = std::make_unique<Game>(set, audio, maps()[mapIndex], PRACTICE, side); backdrop->title.clear(); }
            render.draw(*backdrop, set, w, h, target, dt, time);
        }
        switch (screen) {
            case HOME: home(); break; case PLAY: play(); break; case SETTINGS: settings(); break; case ARMORY: armory(); break;
            case MATCH: hud(); break; case PAUSE: pause(); break; case BUY: buyMenu(); break; case SCORES: scores(); break; case LAYOUT: layout(); break;
        }
        if (set("show_fps") > 0) ui.text(std::to_string((int)(fps + .5f)) + " fps", ui.W - 10 * ui.u, ui.H - 22 * ui.u, 16 * ui.u, GREEN, 2);
        ui.flush();
    }

    // ---- menus ------------------------------------------------------------------
    void topBar() {
        float u = ui.u; ui.rect(0, 0, ui.W, 64 * u, {.03f, .04f, .055f, .85f});
        ui.text("BREACHPOINT", 24 * u, 16 * u, 28 * u, ACCENT);
        struct Nav { const char* label; Screen s; } nav[] = {{"HOME", HOME}, {"PLAY", PLAY}, {"ARMORY", ARMORY}, {"SETTINGS", SETTINGS}};
        float x = ui.W / 2 - 300 * u;
        for (auto& n : nav) {
            bool on = screen == n.s; ui.text(n.label, x + 75 * u, 20 * u, 22 * u, on ? WHITE : DIM, 1);
            if (on) ui.rect(x + 20 * u, 58 * u, 110 * u, 4 * u, ACCENT);
            Screen s = n.s; ui.hit(x, 0, 150 * u, 64 * u, [this, s] { if (s == SETTINGS) before = HOME; set.save(); go(s); });
            x += 150 * u;
        }
        ui.button(ui.W - 100 * u, 14 * u, 80 * u, 36 * u, "QUIT", [this] { quit = true; });
    }
    void home() {
        float u = ui.u; topBar();
        ui.button(40 * u, 130 * u, 300 * u, 70 * u, "PLAY", [this] { go(PLAY); }, true, 30 * u);
        const char* labels[3] = {"DEATHMATCH", "AIM TRAINER", "SOLO PRACTICE"}; Mode modes[3] = {DEATHMATCH, AIM, PRACTICE};
        for (int i = 0; i < 3; i++) { Mode m = modes[i]; ui.button(40 * u, (216 + i * 64) * u, 300 * u, 52 * u, labels[i], [this, m] { start(m); }); }
        ui.rect(ui.W - 340 * u, 130 * u, 300 * u, 132 * u, PANEL);
        ui.text(maps()[mapIndex].name, ui.W - 320 * u, 146 * u, 26 * u);
        ui.text(side == 1 ? "Playing as attackers" : "Playing as defenders", ui.W - 320 * u, 184 * u, 18 * u, side == 1 ? TEAM_T : TEAM_CT);
        ui.button(ui.W - 320 * u, 216 * u, 260 * u, 34 * u, "CHANGE", [this] { go(PLAY); });
    }
    void play() {
        float u = ui.u; topBar();
        ui.text("MAP", 60 * u, 96 * u, 20 * u, DIM);
        float w = (ui.W - 120 * u - 36 * u) / 4;
        for (int i = 0; i < NMAPS; i++) ui.button(60 * u + i * (w + 12 * u), 128 * u, w, 100 * u, maps()[i].name, [this, i] { mapIndex = i; audio.play("click"); }, mapIndex == i, 22 * u);
        ui.text("SIDE", 60 * u, 256 * u, 20 * u, DIM);
        ui.button(60 * u, 288 * u, 220 * u, 52 * u, "ATTACKERS", [this] { side = 1; }, side == 1);
        ui.button(292 * u, 288 * u, 220 * u, 52 * u, "DEFENDERS", [this] { side = 2; }, side == 2);
        ui.text("MODE", 60 * u, 368 * u, 20 * u, DIM);
        const char* names[4] = {"BOMB MATCH 5v5", "DEATHMATCH", "SOLO PRACTICE", "AIM TRAINER"}; Mode modes[4] = {COMPETITIVE, DEATHMATCH, PRACTICE, AIM};
        for (int i = 0; i < 4; i++) { Mode m = modes[i]; ui.button(60 * u + i * (w + 12 * u), 400 * u, w, 60 * u, names[i], [this, m] { mode = m; }, mode == m, 20 * u); }
        ui.button(ui.W - 320 * u, ui.H - 110 * u, 260 * u, 70 * u, "GO", [this] { start(mode); }, true, 34 * u);
    }
    void settings() {
        float u = ui.u; ui.rect(0, 0, ui.W, ui.H, {.02f, .03f, .045f, .82f});
        ui.text("SETTINGS", 40 * u, 24 * u, 30 * u);
        const char* tabs[] = {"Game", "Controls", "Audio", "Video", "Graphics", "Crosshair", "Viewmodel"};
        for (int i = 0; i < 7; i++) { std::string t = tabs[i]; ui.button(40 * u + i * 158 * u, 72 * u, 150 * u, 42 * u, t, [this, t] { tab = t; audio.play("click"); }, tab == t); }
        std::vector<const Settings::Def*> list; for (auto& d : Settings::defs()) if (tab == d.tab) list.push_back(&d);
        int rows = (int)(list.size() + 1) / 2; float colW = (ui.W - 100 * u) / 2, rowH = std::min(72 * u, (ui.H - 240 * u) / std::max(1, rows));
        for (size_t i = 0; i < list.size(); i++) {
            const Settings::Def& d = *list[i]; float x = 40 * u + (i / rows) * (colW + 20 * u), y = 134 * u + (i % rows) * rowH, bh = rowH - 10 * u;
            ui.rect(x, y, colW, bh, PANEL); ui.text(d.label, x + 14 * u, y + bh / 2 - 11 * u, 19 * u);
            float v = set(d.key); std::string shown;
            if (d.opts) { std::string o = d.opts; size_t from = 0; for (int k = 0; k < (int)(v - d.mn + .5f); k++) from = o.find('|', from) + 1; shown = o.substr(from, o.find('|', from) - from); }
            else { char buf[16]; snprintf(buf, 16, d.step < 1 ? "%.2f" : "%.0f", v); shown = buf; }
            auto nudge = [this, &d](int dir) { float n = set.v[d.key] + dir * d.step; if (d.opts && n > d.mx + .01f) n = d.mn; if (d.opts && n < d.mn - .01f) n = d.mx; set.v[d.key] = clampf(std::round(n / d.step) * d.step, d.mn, d.mx); audio.play("click", .4f); };
            ui.button(x + colW - 210 * u, y + 3 * u, 52 * u, bh - 6 * u, "<", [nudge] { nudge(-1); });
            ui.text(shown, x + colW - 106 * u, y + bh / 2 - 11 * u, 19 * u, ACCENT, 1);
            ui.button(x + colW - 54 * u, y + 3 * u, 52 * u, bh - 6 * u, ">", [nudge] { nudge(1); });
        }
        ui.button(40 * u, ui.H - 76 * u, 200 * u, 52 * u, "BACK", [this] { back(); }, true);
        ui.button(260 * u, ui.H - 76 * u, 240 * u, 52 * u, "RESET ALL", [this] { set.reset(); });
        if (tab == "Controls") ui.button(520 * u, ui.H - 76 * u, 300 * u, 52 * u, "EDIT BUTTON LAYOUT", [this] { set.save(); go(LAYOUT); });
        if (tab == "Crosshair") crosshair(ui.W - 110 * u, ui.H - 60 * u, 0);
    }
    void armory() {
        float u = ui.u; topBar();
        int n = (int)weapons().size() - 1, cols = 4, rows = (n + cols - 1) / cols; float w = (ui.W - 80 * u) / cols, h = (ui.H - 100 * u) / rows;
        for (int i = 0; i < n; i++) {
            const Weapon& x = weapons()[i + 1]; float px = 40 * u + (i % cols) * w, py = 80 * u + (i / cols) * h;
            ui.rect(px + 4 * u, py + 3 * u, w - 8 * u, h - 6 * u, PANEL);
            ui.text(x.name, px + 14 * u, py + 10 * u, 19 * u, x.side == 1 ? TEAM_T : x.side == 2 ? TEAM_CT : WHITE);
            ui.text("$" + std::to_string(x.price), px + w - 16 * u, py + 10 * u, 17 * u, GREEN, 2);
            gunIcon(i + 1, px + w / 2, py + h / 2 + 2 * u, w * .6f, h - 66 * u, WHITE);
            ui.text("DMG " + std::to_string((int)x.damage) + "   RPM " + std::to_string((int)x.rpm) + "   MAG " + std::to_string(x.mag), px + 14 * u, py + h - 28 * u, 14 * u, DIM);
        }
    }

    // ---- icons ------------------------------------------------------------------
    std::map<int, std::vector<V2>> art;   // each gun's side view, cut once from its own 3D model
    void gunIcon(int wi, float cx, float cy, float w, float h, Col c) {
        auto& t = art[wi];
        if (t.empty()) {
            gfx::Builder body, mag, bolt; gfx::gun(weapons()[wi], body, mag, bolt);
            V2 lo{1e9f, 1e9f}, hi{-1e9f, -1e9f};
            for (auto* b : {&body, &mag, &bolt}) for (size_t i = 0; i + 2 < b->v.size(); i += 3) {
                V2 p[3]; for (int k = 0; k < 3; k++) p[k] = {-b->v[i + k].p.z, -b->v[i + k].p.y};
                if (std::fabs((p[1].x - p[0].x) * (p[2].y - p[0].y) - (p[1].y - p[0].y) * (p[2].x - p[0].x)) < 4e-5f) continue;   // too thin to show
                for (V2 q : p) { t.push_back(q); lo = {std::min(lo.x, q.x), std::min(lo.y, q.y)}; hi = {std::max(hi.x, q.x), std::max(hi.y, q.y)}; }
            }
            V2 size{hi.x - lo.x, hi.y - lo.y};
            for (V2& q : t) q = {q.x - lo.x - size.x / 2, q.y - lo.y - size.y / 2};
            t.push_back(size);
        }
        V2 size = t.back(); float k = std::min(w / size.x, h / size.y);
        for (size_t i = 0; i + 3 < t.size(); i += 3) ui.tri({cx + t[i].x * k, cy + t[i].y * k}, {cx + t[i + 1].x * k, cy + t[i + 1].y * k}, {cx + t[i + 2].x * k, cy + t[i + 2].y * k}, c);
    }
    // drawn from shapes inside a box of half-size s
    void icon(const std::string& id, float x, float y, float s, Col c) {
        auto P = [&](float a, float b) { return V2{x + a * s, y + b * s}; };
        auto L = [&](float a, float b, float d, float e) { ui.line(x + a * s, y + b * s, x + d * s, y + e * s, s * .2f, c); };
        auto R = [&](float a, float b, float w, float h) { ui.rect(x + a * s, y + b * s, w * s, h * s, c); };
        auto arc = [&](float ox, float oy, float r, float from, float to) { for (int i = 0; i < 12; i++) { float a = from + (to - from) * i / 12, b = from + (to - from) * (i + 1) / 12; L(ox + std::cos(a) * r, oy + std::sin(a) * r, ox + std::cos(b) * r, oy + std::sin(b) * r); } };
        if (id == "fire") for (float a : {-.6f, 0.f, .6f}) { R(a - .2f, -.25f, .4f, 1.05f); ui.tri(P(a - .2f, -.25f), P(a, -.85f), P(a + .2f, -.25f), c); }
        else if (id == "jump" || id == "crouch") { float f = id == "jump" ? 1 : -1; for (float o : {-.45f, .25f}) { L(-.7f, (o + .35f) * f, 0, (o - .25f) * f); L(0, (o - .25f) * f, .7f, (o + .35f) * f); } }
        else if (id == "aim") { arc(0, 0, .65f, 0, TAU); L(0, -1, 0, -.35f); L(0, .35f, 0, 1); L(-1, 0, -.35f, 0); L(.35f, 0, 1, 0); }
        else if (id == "reload") { arc(0, 0, .7f, .2f, TAU - .7f); ui.tri(P(.25f, -.75f), P(.95f, -.5f), P(.4f, -.05f), c); }
        else if (id == "switch") { L(-.8f, -.35f, .5f, -.35f); ui.tri(P(.4f, -.7f), P(.95f, -.35f), P(.4f, 0), c); L(-.5f, .45f, .8f, .45f); ui.tri(P(-.4f, .1f), P(-.95f, .45f), P(-.4f, .8f), c); }
        else if (id == "use") { for (int i = 0; i < 4; i++) R(-.55f + i * .3f, i == 0 || i == 3 ? -.55f : -.85f, .22f, 1.1f); R(-.55f, .1f, 1.12f, .7f); L(-.5f, .55f, -.95f, 0); }
        else if (id == "buy") { L(-.95f, -.65f, -.6f, -.65f); L(-.6f, -.65f, -.3f, .35f); L(-.3f, .35f, .65f, .35f); L(.65f, .35f, .9f, -.35f); L(-.5f, -.35f, .9f, -.35f); ui.disc(x - .2f * s, y + .72f * s, s * .18f, c); ui.disc(x + .52f * s, y + .72f * s, s * .18f, c); }
        else if (id == "smoke") { R(-.38f, -.4f, .76f, 1.3f); R(-.22f, -.65f, .44f, .25f); L(0, -.75f, .6f, -.75f); L(.6f, -.75f, .6f, -.2f); }
        else if (id == "look") { arc(0, .55f, 1.05f, PI * 1.18f, PI * 1.82f); arc(0, -.55f, 1.05f, PI * .18f, PI * .82f); ui.disc(x, y, s * .32f, c); }
        else if (id == "health") { R(-.3f, -1, .6f, 2); R(-1, -.3f, .7f, .6f); R(.3f, -.3f, .7f, .6f); }
        else if (id == "armor") { ui.tri(P(-.85f, -.9f), P(.85f, -.9f), P(.85f, 0), c); ui.tri(P(-.85f, -.9f), P(.85f, 0), P(-.85f, 0), c); ui.tri(P(-.85f, 0), P(.85f, 0), P(0, 1), c); }
        else if (id == "head") { ui.disc(x, y - .15f * s, s * .75f, c); R(-.4f, .35f, .8f, .55f); ui.disc(x, y - .15f * s, s * .25f, {0, 0, 0, c.a}); }
    }

    // ---- match ------------------------------------------------------------------
    void crosshair(float cx, float cy, float spread) {
        static const Col cols[6] = {{.3f, 1, .35f}, {1, .95f, .2f}, {.25f, .95f, 1}, {1, .25f, .2f}, {1, 1, 1}, {1, .4f, .85f}};
        float u = ui.u, len = set("ch_size") * u, t = set("ch_thick") * u, gap = set("ch_gap") * u + (set("ch_dynamic") > 0 ? spread : 0);
        int pick = (int)set("ch_color"); Col c = (pick < 6 ? cols[pick] : Col{set("ch_r") / 255, set("ch_g") / 255, set("ch_b") / 255}).alpha(set("ch_alpha"));
        auto bar = [&](float x, float y, float w, float h) { if (set("ch_outline") > 0) ui.rect(x - u, y - u, w + 2 * u, h + 2 * u, {0, 0, 0, c.a * .8f}); ui.rect(x, y, w, h, c); };
        bar(cx - gap - len, cy - t / 2, len, t); bar(cx + gap, cy - t / 2, len, t); bar(cx - t / 2, cy - gap - len, t, len); bar(cx - t / 2, cy + gap, t, len);
        if (set("ch_dot") > 0) bar(cx - t / 2, cy - t / 2, t, t);
    }
    void radar(float x, float y, float r) {
        Game& g = *game; const Map& m = g.map; Actor& me = g.me(); float scale = r / 22 * set("radar_zoom"), a = set("radar_rotate") > 0 ? me.yaw : 0, ca = std::cos(a), sa = std::sin(a);
        auto to = [&](V3 p) { float dx = p.x - me.body.pos.x, dz = p.z - me.body.pos.z; return V2{x + (dx * ca - dz * sa) * scale, y + (dx * sa + dz * ca) * scale}; };
        ui.disc(x, y, r, {.03f, .05f, .06f, .72f});
        // walkable ground sampled between cell centres, so corners come out rounded instead of stair-stepped
        auto open = [&](float wx, float wz) {
            float gx = wx / Map::CELL - .5f, gz = wz / Map::CELL - .5f; int i = (int)std::floor(gx), j = (int)std::floor(gz); float fx = gx - i, fz = gz - j;
            return (m.walkable(i, j) * (1 - fx) + m.walkable(i + 1, j) * fx) * (1 - fz) + (m.walkable(i, j + 1) * (1 - fx) + m.walkable(i + 1, j + 1) * fx) * fz;
        };
        const float grain = Map::CELL / 3;
        for (float wz = 0; wz < Map::N * Map::CELL; wz += grain) for (float wx = 0; wx < Map::N * Map::CELL; wx += grain) {
            V2 mid = to({wx + grain / 2, 0, wz + grain / 2}); if (std::hypot(mid.x - x, mid.y - y) > r - grain * scale) continue;
            const V2 c[4] = {{wx, wz}, {wx + grain, wz}, {wx + grain, wz + grain}, {wx, wz + grain}}; float f[4]; for (int i = 0; i < 4; i++) f[i] = open(c[i].x, c[i].y) - .5f;
            V2 poly[8], edge[4]; int n = 0, e = 0;
            for (int i = 0; i < 4; i++) { int k = (i + 1) % 4; if (f[i] >= 0) poly[n++] = to({c[i].x, 0, c[i].y});
                if ((f[i] >= 0) != (f[k] >= 0)) { float t = f[i] / (f[i] - f[k]); V2 cut = to({c[i].x + (c[k].x - c[i].x) * t, 0, c[i].y + (c[k].y - c[i].y) * t}); poly[n++] = cut; edge[e++] = cut; } }
            char site = m.cellChar({wx + grain / 2, 0, wz + grain / 2});
            Col fill = site == 'A' || site == 'B' ? Col{.75f, .48f, .27f, .85f} : Col{.52f, .58f, .62f, .75f};
            for (int i = 1; i + 1 < n; i++) ui.tri(poly[0], poly[i], poly[i + 1], fill);
            for (int i = 0; i + 1 < e; i += 2) ui.line(edge[i].x, edge[i].y, edge[i + 1].x, edge[i + 1].y, 1.6f * ui.u, {.88f, .91f, .93f, .9f});
        }
        auto inside = [&](V2 p) { float dx = p.x - x, dy = p.y - y, l = std::hypot(dx, dy), k = l > r * .92f ? r * .92f / l : 1; return V2{x + dx * k, y + dy * k}; };
        for (auto& o : g.actors) {
            if (!o.alive || o.id == 0) continue;
            bool friendly = o.team == me.team; if (!friendly && !(me.alive && Game::inView(me, o.body.pos) && g.canSee(me, o))) continue;
            V2 p = inside(to(o.body.pos)); ui.disc(p.x, p.y, 4.5f * ui.u, friendly ? (o.team == 1 ? TEAM_T : TEAM_CT) : RED);
        }
        if (g.planted || (g.dropped && me.team == 1)) { V2 p = inside(to(g.bombPos)); ui.disc(p.x, p.y, 5 * ui.u, g.time - std::floor(g.time) < .5f ? RED : ACCENT); }
        for (char s : {'A', 'B'}) { V3 c; int n = 0; for (int j = 0; j < Map::N; j++) for (int i = 0; i < Map::N; i++) if (m.g[i][j] == s) { c += Map::center(i, j); n++; } if (n && g.mode == COMPETITIVE) { V2 p = inside(to(c * (1.f / n))); ui.text(std::string(1, s), p.x, p.y - 9 * ui.u, 17 * ui.u, WHITE, 1); } }
        float h = me.yaw - a; V2 f{-std::sin(h), -std::cos(h)};
        V2 q[4] = {{x + f.x * 9 * ui.u, y + f.y * 9 * ui.u}, {x - f.y * 5 * ui.u - f.x * 4 * ui.u, y + f.x * 5 * ui.u - f.y * 4 * ui.u}, {x - f.x * 2 * ui.u, y - f.y * 2 * ui.u}, {x + f.y * 5 * ui.u - f.x * 4 * ui.u, y - f.x * 5 * ui.u - f.y * 4 * ui.u}};
        ui.quad(q, WHITE); ui.disc(x, y, r + 2 * ui.u, {1, 1, 1, .2f}, r);
    }
    static std::string clockText(float s) { int t = std::max(0, (int)std::ceil(s)); char b[12]; snprintf(b, 12, "%d:%02d", t / 60, t % 60); return b; }

    void hud() {
        Game& g = *game; Actor& me = g.me(); const Weapon& w = weapons()[me.weapon()]; float u = ui.u * set("hud_scale"), W = ui.W, H = ui.H, cx = W / 2, cy = H / 2;
        if (g.intro > 0 && g.mode == COMPETITIVE) {   // cinematic bars while the camera shows the team
            ui.rect(0, 0, W, H * .1f, {0, 0, 0, 1}); ui.rect(0, H * .9f, W, H * .1f, {0, 0, 0, 1});
            ui.text(g.title, cx, H * .14f, 40 * u, WHITE, 1); ui.text(g.sub, cx, H * .14f + 48 * u, 20 * u, me.team == 1 ? TEAM_T : TEAM_CT, 1);
            return;
        }
        for (auto& s : g.smokes) {   // standing inside a cloud: nothing but grey
            V3 d = me.eyePos() - s.p - V3{0, 1, 0}; float r = smokeRadius(s.t), in = r > 0 ? clampf((r - len(d)) / 1.2f, 0, 1) * clampf((17 - s.t) / 2, 0, 1) : 0;
            if (in > 0) ui.rect(0, 0, W, H, {.55f, .56f, .57f, in * .93f});
        }
        if (me.scope && w.kind == SNIPER && me.alive) {
            float r = H * .46f; ui.disc(cx, cy, W, {0, 0, 0, 1}, r);
            float t = set("sniper_width") * u;
            ui.disc(cx, cy, r, {.25f, .55f, .8f, .07f}); for (int i = 0; i < 6; i++) ui.disc(cx, cy, r - i * 7 * u, {0, 0, 0, .34f - i * .055f}, r - (i + 1) * 7 * u);   // lens tint and dark rim
            for (int i = 1; i <= 4; i++) for (float s : {-1.f, 1.f}) { ui.disc(cx + s * i * 44 * u, cy, 4 * u, {0, 0, 0, .9f}); ui.disc(cx, cy + s * i * 44 * u, 4 * u, {0, 0, 0, .9f}); }
            ui.rect(cx - r, cy - t, r * 2, t * 2, {0, 0, 0, .9f}); ui.rect(cx - t, cy - r, t * 2, r * 2, {0, 0, 0, .9f});
        } else if (me.alive) crosshair(cx, cy, (std::hypot(me.body.vel.x, me.body.vel.z) * 2.5f + (me.body.ground ? 0 : 22) + me.shotAnim * 9) * u);
        if (g.hitT > 0) for (float sx : {-1.f, 1.f}) for (float sy : {-1.f, 1.f}) ui.line(cx + sx * 8 * u, cy + sy * 8 * u, cx + sx * 18 * u, cy + sy * 18 * u, 3 * u, g.hitHead ? RED : WHITE);
        if (g.hurtT > 0) { float a = -g.hurtAngle - PI / 2; for (int i = -4; i <= 4; i++) { float p = a + i * .07f, q = p + .07f; ui.line(cx + std::cos(p) * 150 * u, cy + std::sin(p) * 150 * u, cx + std::cos(q) * 150 * u, cy + std::sin(q) * 150 * u, 12 * u, RED.alpha(g.hurtT)); } ui.rect(0, 0, W, H, {.6f, 0, 0, g.hurtT * .16f}); }

        float rs = 96 * u * set("radar_size"); radar(rs + 16 * u, rs + 16 * u, rs);
        static const Col tints[5] = {WHITE, {.5f, 1, .55f}, {.55f, .75f, 1}, {1, .92f, .4f}, {1, .6f, .85f}}; const Col hud = tints[(int)set("hud_color")];
        // round clock with both teams' players either side
        if (g.mode != PRACTICE) {
            if (g.mode != AIM) { ui.rect(cx - 70 * u, 50 * u, 68 * u, 26 * u, PANEL); ui.rect(cx + 2 * u, 50 * u, 68 * u, 26 * u, PANEL); ui.text(std::to_string(g.score[2]), cx - 36 * u, 52 * u, 20 * u, TEAM_CT, 1); ui.text(std::to_string(g.score[1]), cx + 36 * u, 52 * u, 20 * u, TEAM_T, 1); }
            ui.rect(cx - 70 * u, 8 * u, 140 * u, 40 * u, PANEL);
            ui.text(clockText(g.clock), cx, 14 * u, 26 * u, g.planted ? RED : WHITE, 1);
        }
        int n[3] = {0, 0, 0};
        if (set("team_bar") > 0 && (g.mode == COMPETITIVE || g.mode == DEATHMATCH)) for (auto& a : g.actors) {
            float x = a.team == 2 ? cx - 110 * u - n[2]++ * 40 * u : cx + 74 * u + n[1]++ * 40 * u;
            ui.rect(x, 8 * u, 36 * u, 36 * u, (a.team == 1 ? TEAM_T : TEAM_CT).alpha(a.alive ? .85f : .18f));
            ui.text(a.name.substr(0, 1), x + 18 * u, 14 * u, 20 * u, a.alive ? Col{.08f, .08f, .08f} : DIM, 1, false);
            if (a.alive && a.team == me.team) ui.rect(x, 45 * u, 36 * u * a.hp / 100, 4 * u, GREEN);
        }
        ui.hit(cx - 150 * u, 0, 300 * u, 80 * u, [this] { screen = SCORES; release(); });
        float fy = 14 * u;
        for (auto& f : g.feed) {
            float size = 16 * u, kw = UI::width(f.killer, size), vw = UI::width(f.victim, size), iw = 58 * u, hw = f.head ? 22 * u : 0, wd = kw + iw + hw + vw + 36 * u, x = W - wd - 12 * u;
            ui.rect(x, fy, wd, 26 * u, PANEL);
            ui.text(f.killer, x + 8 * u, fy + 4 * u, size, f.team == 1 ? TEAM_T : TEAM_CT);
            if (f.weapon >= 0) gunIcon(f.weapon, x + kw + 16 * u + iw / 2, fy + 13 * u, iw, 20 * u, WHITE);
            else ui.disc(x + kw + 16 * u + iw / 2, fy + 13 * u, 8 * u, RED);
            if (f.head) icon("head", x + kw + iw + 20 * u + hw / 2, fy + 13 * u, 9 * u, RED);
            ui.text(f.victim, x + wd - 8 * u, fy + 4 * u, size, f.team == 1 ? TEAM_CT : TEAM_T, 2); fy += 30 * u;
        }

        // money, health and armour, ammunition
        if (g.mode != AIM) ui.text("$" + std::to_string(me.money), 20 * u, rs * 2 + 36 * u, 24 * u, GREEN);
        ui.rect(cx - 270 * u, H - 54 * u, 210 * u, 44 * u, PANEL);
        icon("health", cx - 248 * u, H - 32 * u, 10 * u, me.hp <= 25 ? RED : hud); icon("armor", cx - 126 * u, H - 32 * u, 10 * u, DIM);
        ui.text(std::to_string(me.hp), cx - 230 * u, H - 48 * u, 28 * u, me.hp <= 25 ? RED : hud);
        ui.text(std::to_string(me.armor), cx - 72 * u, H - 42 * u, 19 * u, DIM, 2);
        ui.rect(cx - 258 * u, H - 16 * u, 186 * u * me.hp / 100, 3 * u, me.hp <= 25 ? RED : WHITE);
        if (me.alive) ui.rect(cx + 60 * u, H - 54 * u, 210 * u, 44 * u, PANEL);
        if (!me.alive) {} else if (w.kind != MELEE) {
            int s = me.ammoSlot(); ui.text(std::to_string(me.mag[s]), cx + 150 * u, H - 50 * u, 32 * u, me.mag[s] <= w.mag / 5 ? RED : hud, 2);
            ui.text("/ " + std::to_string(me.reserve[s]), cx + 160 * u, H - 40 * u, 19 * u, DIM);
        } else ui.text(w.name, cx + 165 * u, H - 42 * u, 19 * u, WHITE, 1);
        if (me.alive && me.reload > 0) { ui.text("RELOADING", cx, cy + 60 * u, 18 * u, WHITE, 1); ui.rect(cx - 70 * u, cy + 84 * u, 140 * u * (1 - me.reload / w.reload), 4 * u, ACCENT); }
        if (g.progress > 0) { ui.rect(cx - 120 * u, cy + 100 * u, 240 * u, 12 * u, PANEL); ui.rect(cx - 120 * u, cy + 100 * u, 240 * u * g.progress, 12 * u, ACCENT); }

        // weapon list on the right edge: tap to equip
        const int carried[3] = {me.primary, me.secondary, 0}; int row = 0;
        for (int s = 0; s < 3; s++) {
            if (carried[s] < 0 || !me.alive) continue;
            float y = std::max(H * .17f, fy + 6 * u) + row++ * 52 * u; bool on = me.slot == s;
            ui.rect(W - 192 * u, y, 184 * u, 48 * u, on ? Col{.1f, .12f, .15f, .85f} : PANEL.alpha(.6f));
            if (on) ui.rect(W - 11 * u, y, 3 * u, 48 * u, ACCENT);
            gunIcon(carried[s], W - 100 * u, y + 18 * u, 140 * u, 26 * u, on ? WHITE : DIM);
            ui.text(weapons()[carried[s]].name, W - 20 * u, y + 31 * u, 13 * u, on ? WHITE : DIM, 2);
            ui.hit(W - 192 * u, y, 184 * u, 48 * u, [this, s] { pad.events.push_back("slot" + std::to_string(s)); });
        }
        if (g.titleT > 0) { float a = std::min(1.f, g.titleT); if (!g.title.empty()) ui.text(g.title, cx, H * .2f, 34 * u, WHITE.alpha(a), 1); ui.text(g.sub, cx, H * .2f + 42 * u, 18 * u, ACCENT.alpha(a), 1); }
        if (g.mode == AIM) ui.text("Hits " + std::to_string(g.hits) + " / " + std::to_string(g.fired), cx, 58 * u, 22 * u, ACCENT, 1);
        if (!me.alive && g.phase != DONE) ui.text("SPECTATING", cx, H - 110 * u, 22 * u, DIM, 1);   // own ammo is hidden while dead

        float alpha = set("btn_alpha");
        for (auto& c : controls) if (enabled(c)) drawControl(c, alpha);
        if (g.phase == DONE) {
            ui.hits.clear(); ui.rect(0, 0, W, H, {0, 0, 0, .65f});
            ui.text(g.title, cx, H * .28f, 54 * u, ACCENT, 1); ui.text(g.sub, cx, H * .28f + 70 * u, 24 * u, WHITE, 1);
            ui.button(cx - 250 * u, H * .65f, 240 * u, 60 * u, "PLAY AGAIN", [this] { start(mode); }, true);
            ui.button(cx + 10 * u, H * .65f, 240 * u, 60 * u, "MAIN MENU", [this] { leave(); });
            for (auto& f : fingers) f.role.clear();
        }
    }
    void drawControl(const Control& c, float alpha) {
        float x = c.x * ui.W, y = c.y * ui.H, r = c.r * ui.H; std::string id = c.id;
        bool down = id == "crouch" && pad.crouch; for (auto& f : fingers) if (f.id >= 0 && f.role == id) down = true;
        ui.disc(x, y, r, (down ? ACCENT : Col{.05f, .07f, .09f}).alpha(alpha * (id == "move" ? .5f : .75f)));
        ui.disc(x, y, r, {1, 1, 1, alpha * .6f}, r - 2.5f * ui.u);
        if (id == "move") { float k = .13f * ui.H; ui.disc(x + pad.move.x * k * .6f, y - pad.move.y * k * .6f, r * .38f, {1, 1, 1, alpha * .7f}); }
        else if (id != "pause") icon(id == "fire2" ? "fire" : id, x, y, r * .55f, WHITE.alpha(std::min(1.f, alpha + .3f)));
        else { float size = std::min(r * .42f, r * 1.5f / std::max(1.f, UI::width(c.label, 1))); ui.text(c.label, x, y - size * .55f, size, WHITE.alpha(std::min(1.f, alpha + .3f)), 1); }
    }
    void pause() {
        float u = ui.u, cx = ui.W / 2; ui.rect(0, 0, ui.W, ui.H, {0, 0, 0, .6f});
        ui.text("PAUSED", cx, 120 * u, 40 * u, WHITE, 1);
        ui.button(cx - 160 * u, 200 * u, 320 * u, 60 * u, "RESUME", [this] { go(MATCH); }, true);
        ui.button(cx - 160 * u, 272 * u, 320 * u, 60 * u, "SETTINGS", [this] { before = PAUSE; go(SETTINGS); });
        ui.button(cx - 160 * u, 344 * u, 320 * u, 60 * u, "EDIT BUTTONS", [this] { before = PAUSE; go(LAYOUT); });
        ui.button(cx - 160 * u, 416 * u, 320 * u, 60 * u, "MAIN MENU", [this] { leave(); });
    }
    void buyMenu() {
        Game& g = *game; Actor& me = g.me(); float u = ui.u; ui.rect(0, 0, ui.W, ui.H, {.02f, .03f, .045f, .85f});
        if (!g.canBuy()) { screen = MATCH; return; }
        ui.text("BUY MENU", 30 * u, 20 * u, 30 * u); ui.text(g.freeBuy() ? "Everything free" : "$" + std::to_string(me.money), ui.W - 30 * u, 20 * u, 28 * u, GREEN, 2);
        const char* heads[5] = {"PISTOLS", "SMG", "HEAVY", "RIFLES", "SNIPERS"}; Kind kinds[5] = {PISTOL, SMG, HEAVY, RIFLE, SNIPER};
        float w = (ui.W - 60 * u) / 5;
        for (int c = 0; c < 5; c++) {
            float x = 30 * u + c * w, y = 104 * u; ui.text(heads[c], x + w / 2, 72 * u, 20 * u, DIM, 1);
            for (size_t i = 1; i < weapons().size(); i++) {
                const Weapon& k = weapons()[i]; if (k.kind != kinds[c] || (!g.freeBuy() && k.side && k.side != me.team)) continue;
                bool can = g.freeBuy() || k.price <= me.money;
                ui.button(x + 4 * u, y, w - 8 * u, 66 * u, "", [this, i] { if (game->buy(game->me(), (int)i)) go(MATCH); }, me.primary == (int)i || me.secondary == (int)i);
                gunIcon((int)i, x + w / 2, y + 22 * u, w - 40 * u, 30 * u, can ? WHITE : Col{.34f, .36f, .38f}); ui.text(k.name, x + 14 * u, y + 44 * u, 14 * u, can ? WHITE : DIM.alpha(.45f)); ui.text("$" + std::to_string(k.price), x + w - 14 * u, y + 44 * u, 14 * u, can ? GREEN : RED.alpha(.6f), 2);
                y += 72 * u;
            }
        }
        ui.button(30 * u, ui.H - 74 * u, 240 * u, 54 * u, "ARMOUR $1000", [this] { game->buyArmor(game->me()); });
        ui.button(ui.W - 270 * u, ui.H - 74 * u, 240 * u, 54 * u, "CLOSE", [this] { go(MATCH); }, true);
    }
    void scores() {
        Game& g = *game; float u = ui.u, cx = ui.W / 2; ui.rect(0, 0, ui.W, ui.H, {0, 0, 0, .55f});
        float y = 70 * u;
        for (int team : {2, 1}) {
            ui.text(std::string(Game::sideName(team)) + "  " + std::to_string(g.score[team]), cx - 360 * u, y, 24 * u, team == 1 ? TEAM_T : TEAM_CT); ui.text("K", cx + 180 * u, y + 4 * u, 18 * u, DIM, 2); ui.text("D", cx + 260 * u, y + 4 * u, 18 * u, DIM, 2); ui.text("$", cx + 360 * u, y + 4 * u, 18 * u, DIM, 2); y += 34 * u;
            for (auto& a : g.actors) if (a.team == team) {
                ui.rect(cx - 370 * u, y, 740 * u, 30 * u, PANEL);
                ui.text(a.name, cx - 360 * u, y + 5 * u, 18 * u, a.alive ? WHITE : DIM);
                ui.text(std::to_string(a.kills), cx + 180 * u, y + 5 * u, 18 * u, WHITE, 2); ui.text(std::to_string(a.deaths), cx + 260 * u, y + 5 * u, 18 * u, WHITE, 2);
                if (team == g.me().team) ui.text(std::to_string(a.money), cx + 360 * u, y + 5 * u, 18 * u, GREEN, 2);
                y += 33 * u;
            }
            y += 24 * u;
        }
        ui.hit(0, 0, ui.W, ui.H, [this] { go(MATCH); });
    }
    void layout() {
        float u = ui.u; ui.rect(0, 0, ui.W, ui.H, {0, 0, 0, .45f});
        for (auto& c : controls) drawControl(c, .85f);
        const Control& p = controls[picked]; ui.disc(p.x * ui.W, p.y * ui.H, p.r * ui.H + 6 * u, ACCENT, p.r * ui.H + 2 * u);
        ui.text("Drag a button to move it", ui.W / 2, 22 * u, 24 * u, WHITE, 1);
        float x = ui.W / 2 - 290 * u;
        ui.button(x, 60 * u, 130 * u, 52 * u, "SMALLER", [this] { controls[picked].r = std::max(.03f, controls[picked].r - .007f); });
        ui.button(x + 140 * u, 60 * u, 130 * u, 52 * u, "BIGGER", [this] { controls[picked].r = std::min(.25f, controls[picked].r + .007f); });
        ui.button(x + 300 * u, 60 * u, 130 * u, 52 * u, "RESET", [this] { controls = defaultControls(); });
        ui.button(x + 450 * u, 60 * u, 130 * u, 52 * u, "SAVE", [this] { back(); }, true);
    }
};
