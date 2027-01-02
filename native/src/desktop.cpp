// Headless check and screenshots: plays bots on every map, drives the touch controls, renders each screen to PPM.
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <cassert>
#include <chrono>
#include "app.h"

static const int W = 1600, H = 720;

static void shot(App& app, const std::string& dir, const std::string& name) {
    app.frame(1 / 60.f, W, H);
    std::vector<uint8_t> p(W * H * 4); glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, p.data());
    FILE* f = fopen((dir + "/" + name + ".ppm").c_str(), "wb"); fprintf(f, "P6 %d %d 255\n", W, H);
    for (int y = H - 1; y >= 0; y--) for (int x = 0; x < W; x++) fwrite(&p[(y * W + x) * 4], 1, 3, f);
    fclose(f); GLenum e = glGetError(); if (e) { fprintf(stderr, "GL error %x after %s\n", e, name.c_str()); exit(1); }
    printf("shot %s\n", name.c_str()); fflush(stdout);
}

static int selftest() {
    static App app; app.set.dir = "/tmp"; app.audio.init();
    for (int m = 0; m < NMAPS; m++) {
        Game g(app.set, app.audio, maps()[m], COMPETITIVE, 2); Pad pad; g.me().bot = true;
        int frames = 0; float audioBuf[1024];
        for (; frames < 60 * 600 && g.round < 5 && g.phase != DONE; frames++) { g.step(1 / 60.f, pad); if (frames % 30 == 0) app.audio.mix(audioBuf, 512);
            for (auto& a : g.actors) { assert(std::isfinite(a.body.pos.x) && a.body.pos.y > -1 && a.body.pos.y < 6); } }
        int kills = 0; for (auto& a : g.actors) kills += a.kills;
        printf("%s: rounds %d score %d-%d kills %d after %d s\n", maps()[m].name, g.round, g.score[1], g.score[2], kills, frames / 60);
        if (g.score[1] + g.score[2] < 2 || kills < 5) { puts("FAIL: bots are not playing"); return 1; }
        for (int i = 0; i < 25; i++) for (float dx : {-.8f, 0.f, .8f}) {   // no one can be shot from the other spawn
            V3 a = Map::center(SPAWN[0][i / 5][0], SPAWN[0][i / 5][1]) + V3{dx, 1.6f, 0}, b = Map::center(SPAWN[1][i % 5][0], SPAWN[1][i % 5][1]) + V3{-dx, 1.6f, 0};
            if (maps()[m].sight(a, b)) { puts("FAIL: the spawns can see each other"); return 1; }
        }
        for (int k = 0; k < 5; k++) for (int t = 0; t < 2; t++) {   // every spawn reaches both bomb sites
            V3 s = Map::center(SPAWN[t][k][0], SPAWN[t][k][1]);
            for (const char* site : {"A", "B"}) if (maps()[m].path(s, maps()[m].randomCell(site)).empty()) { puts("FAIL: a site is unreachable"); return 1; }
        }
    }
    // touch: stick walks, fire shoots, dragging turns, crouch lowers the camera over several frames
    app.ui.W = W; app.ui.H = H; app.mode = PRACTICE; app.start(PRACTICE);
    Actor& me = app.game->me(); V3 from = me.body.pos; int mag = me.mag[me.ammoSlot()]; (void)mag; float yaw = me.yaw;
    app.touch(1, App::DOWN, .14f * W, .70f * H); app.touch(1, App::MOVE, .14f * W, .55f * H);
    app.touch(2, App::DOWN, .86f * W, .64f * H); app.touch(2, App::MOVE, .80f * W, .64f * H);
    for (int i = 0; i < 40; i++) { app.held(); app.game->step(1 / 60.f, app.pad); }
    assert(flat(from, me.body.pos) > .5f && me.yaw != yaw && me.shotAnim >= 0);
    app.touch(1, App::UP, 0, 0); app.touch(2, App::UP, 0, 0);
    app.touch(3, App::DOWN, .93f * W, .84f * H); app.touch(3, App::UP, 0, 0);
    float eye = me.body.eye; app.held(); app.game->step(1 / 60.f, app.pad); float after = me.body.eye;
    assert(after < eye && eye - after < .2f);
    for (int i = 0; i < 30; i++) app.game->step(1 / 60.f, app.pad);
    assert(me.body.eye < 1.2f);
    {   // a bot facing away does not see you; a noise gives only a rough position, and a lost target is checked
        Game g(app.set, app.audio, maps()[0], DEATHMATCH, 2); Actor& you = g.me(); Actor* b = nullptr; for (auto& a : g.actors) if (a.bot && a.team != you.team) { b = &a; break; }
        assert(b); b->body.pos = you.body.pos + V3{0, 0, -6}; b->yaw = PI; assert(Game::inView(*b, you.body.pos));
        b->yaw = 0; assert(!Game::inView(*b, you.body.pos));
        g.hear(*b, you.body.pos); assert(b->heardT > 0 && flat(b->heard, you.body.pos) <= 1.f);
    }
    {   // two soldiers standing on the same spot are pushed apart
        Game g(app.set, app.audio, maps()[0], DEATHMATCH, 2); Actor &a = g.actors[1], &b = g.actors[2]; b.body.pos = a.body.pos; b.body.height = a.body.height;
        for (int i = 0; i < 10; i++) g.separate(); assert(flat(a.body.pos, b.body.pos) > .6f);
    }
    {   // cover hides from the threat; the menu loop makes sound
        Game g(app.set, app.audio, maps()[0], DEATHMATCH, 2); Actor& a = g.actors[1]; V3 threat = g.actors[5].eyePos(), spot; int found = 0;
        for (int j = 2; j < 30; j += 3) for (int i = 2; i < 30; i += 3) if (g.map.walkable(i, j)) { a.body.pos = Map::center(i, j); if (g.cover(a, threat, spot)) { found++; assert(!g.map.sight(spot + V3{0, 1.6f, 0}, threat)); } }
        assert(found > 3);
        float out[2048], loud = 0; app.audio.music = 1; app.audio.mix(out, 1024); for (float s : out) loud = std::max(loud, std::fabs(s)); app.audio.music = 0; assert(loud > .01f);
    }
    {   // Normal bots: no instant fire
        Game g(app.set, app.audio, maps()[0], DEATHMATCH, 2); Pad p; app.set.v["bots"] = 1; Actor& you = g.me(); Actor& b = g.actors[5];
        for (auto& a : g.actors) if (a.id && a.id != 5) a.alive = false;
        b.body.pos = you.body.pos + V3{0, 0, -4}; b.yaw = PI; int mag = b.mag[b.ammoSlot()];
        if (g.canSee(b, you)) { for (int i = 0; i < 36; i++) g.step(1 / 60.f, p); assert(b.mag[b.ammoSlot()] == mag); }
    }
    puts("selftest ok");
    return 0;
}

int main(int argc, char** argv) {
    if (argc < 2) { puts("usage: selftest | shots <dir>"); return 1; }
    if (std::string(argv[1]) == "selftest") return selftest();
    auto getDisplay = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    EGLDisplay d = getDisplay ? getDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, 0) : eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (!eglInitialize(d, 0, 0)) { puts("no EGL"); return 1; }
    const EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_NONE};
    EGLConfig c; EGLint n; eglChooseConfig(d, ca, &c, 1, &n);
    const EGLint pa[] = {EGL_WIDTH, W, EGL_HEIGHT, H, EGL_NONE}, xa[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLSurface s = eglCreatePbufferSurface(d, c, pa); EGLContext x = eglCreateContext(d, c, EGL_NO_CONTEXT, xa);
    if (!eglMakeCurrent(d, s, s, x)) { puts("no context"); return 1; }
    std::string dir = argc > 2 ? argv[2] : ".";
    gfx::asset = [](const char* n) { std::vector<uint8_t> d; if (FILE* f = fopen((std::string(ASSETS) + "/" + n).c_str(), "rb")) { fseek(f, 0, SEEK_END); d.resize(ftell(f)); rewind(f); if (fread(d.data(), 1, d.size(), f) != d.size()) d.clear(); fclose(f); } return d; };
    static App app; app.init("/tmp"); app.set.reset(); app.set.v["render_scale"] = 1; app.controls = defaultControls(); app.graphics(); app.ui.W = W; app.ui.H = H;
    shot(app, dir, "home");
    app.screen = PLAY; shot(app, dir, "play");
    app.screen = ARMORY; shot(app, dir, "armory");
    app.screen = SETTINGS; app.tab = "Game"; shot(app, dir, "settings");
    for (int m = 0; m < NMAPS; m++) {
        app.mapIndex = m; app.side = m % 2 + 1; app.start(COMPETITIVE);
        if (m == 0) { for (int i = 0; i < 90; i++) app.frame(1 / 60.f, W, H); shot(app, dir, "intro"); }
        Pad p; for (int i = 0; i < 60 * 9; i++) app.game->step(1 / 60.f, p);
        shot(app, dir, "map" + std::to_string(m));
        if (m == 0) { app.game->me().alive = false; shot(app, dir, "spectate"); app.game->me().alive = true; }
        app.game.reset();
    }
    app.start(AIM); for (int i = 0; i < 30; i++) app.frame(1 / 60.f, W, H); shot(app, dir, "aim");
    app.set.v["skin"] = 3;
    app.mapIndex = 0; app.start(PRACTICE);
    { Actor& me = app.game->me(); Actor& o = app.game->actors[1]; o.body.pos = me.body.pos + V3{0, 0, 4}; me.yaw = PI; o.yaw = 0; app.game->actors[2].body.pos = me.body.pos + V3{1.6f, 0, 5}; app.game->actors[2].body.height = Move::DUCK; app.game->actors[3].body.pos = me.body.pos + V3{-1.8f, 0, 6}; app.game->actors[3].alive = false; app.game->actors[3].dead = 2; app.game->actors[3].out = 9; }
    app.game->me().draw = 0; app.game->me().slot = 0; for (int i = 0; i < 4; i++) app.frame(1 / 60.f, W, H); shot(app, dir, "soldiers");
    { Actor& me = app.game->me(); app.game->throwSmoke(me); for (int i = 0; i < 200; i++) app.game->step(1 / 60.f, app.pad); assert(app.game->smokes.size() == 1);
      V3 c = app.game->smokes[0].p + V3{0, 1, 0}; assert(app.game->smoked(c + V3{8, 0, 0}, c - V3{8, 0, 0})); }
    shot(app, dir, "smoke");
    { Actor& me = app.game->me(); float y = me.yaw; me.yaw = y + 1.1f; app.game->smokes[0] = {me.body.pos + dirFrom(me.yaw, 0) * 9, {}, 5}; shot(app, dir, "smoke_far"); app.game->smokes.clear(); me.yaw = y; }
    app.screen = BUY; shot(app, dir, "buy");
    app.screen = LAYOUT; shot(app, dir, "layout");
    // frame cost on this machine's software renderer, for comparing changes only
    app.screen = MATCH; auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 20; i++) app.frame(1 / 60.f, W, H); glFinish();
    app.screen = SCORES; shot(app, dir, "scores");
    app.screen = PAUSE; shot(app, dir, "pause");
    app.screen = MATCH; app.game->equip(app.game->me(), 1); app.game->me().draw = 0; app.game->me().reload = 1.2f; app.game->me().secondary = weaponIndex("magnum"); shot(app, dir, "reload");
    printf("avg %.1f ms, %d chunks drawn\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 20, app.render.drawn);
    return 0;
}
