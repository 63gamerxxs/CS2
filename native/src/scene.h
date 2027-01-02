// Draws a frame: static sun shadows for the map, a moving shadow map for soldiers, sky, world, effects and the held weapon.
#pragma once
#include <memory>
#include "gfx.h"

namespace gfx {
struct ViewState { float bob = 0, swayX = 0, swayY = 0, shade = 1, lastYaw = 0, lastPitch = 0, inspect = 0; };

struct Renderer {
    GLuint smoke = 0, noise = 0, skin = 0, skinDepth = 0, normals = 0, lit = 0, depth = 0, sky = 0, fx = 0, tex = 0, fxVao = 0, fxVbo = 0, fbo = 0, color = 0, zbuf = 0; int fw = 0, fh = 0, drawn = 0;
    std::unique_ptr<World> world; const Map* loaded = nullptr;
    Soldier soldiers[2];
    struct Held { Mesh body, mag, bolt, right, left; GunInfo info; bool hasLeft; };
    std::map<int, std::unique_ptr<Held>> held;
    ShadowMap still, moving;
    Mesh bomb, ball;
    ViewState view;
    bool particles = true;
    int aniso = 0;   // 0: the driver has no anisotropic filtering; -1: not applied yet

    void init() {   // also called again when Android hands us a fresh GL context
        lit = program(LIT_VS, LIT_FS); depth = program(DEPTH_VS, DEPTH_FS); sky = program(SKY_VS, SKY_FS); fx = program(FX_VS, FX_FS); smoke = program(FX_VS, SMOKE_FS);
        skin = program(SKIN_VS, LIT_FS, "#define SKIN\n"); skinDepth = program(SKIN_VS, DEPTH_FS);
        { std::vector<uint8_t> n(32 * 32 * 32); uint32_t s = 2463534242u; for (auto& x : n) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; x = (uint8_t)s; }
          glGenTextures(1, &noise); glBindTexture(GL_TEXTURE_3D, noise); glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glTexImage3D(GL_TEXTURE_3D, 0, GL_R8, 32, 32, 32, 0, GL_RED, GL_UNSIGNED_BYTE, n.data());
          for (GLenum k : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_3D, k, GL_LINEAR);
          for (GLenum k : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_TEXTURE_WRAP_R}) glTexParameteri(GL_TEXTURE_3D, k, GL_REPEAT); }
        tex = surfaces("color.jpg", "smooth.jpg"); normals = surfaces("normal.jpg", "height.jpg");
        glGenVertexArrays(1, &fxVao); glGenBuffers(1, &fxVbo); glBindVertexArray(fxVao); glBindBuffer(GL_ARRAY_BUFFER, fxVbo);
        for (int i = 0; i < 3; i++) glEnableVertexAttribArray(i);
        glVertexAttribPointer(0, 3, GL_FLOAT, 0, 36, (void*)0); glVertexAttribPointer(1, 2, GL_FLOAT, 0, 36, (void*)12); glVertexAttribPointer(2, 4, GL_FLOAT, 0, 36, (void*)20);
        glBindVertexArray(0);
        for (int t = 0; t < 2; t++) { soldiers[t] = {}; soldiers[t].load(t + 1); }
        bomb = {}; ball = {};
        aniso = strstr((const char*)glGetString(GL_EXTENSIONS), "texture_filter_anisotropic") ? -1 : 0;
        held.clear(); world.reset(); loaded = nullptr; still = {}; moving = {}; fbo = color = zbuf = 0; fw = fh = 0;
    }
    void load(const Map& m, int quality) {
        if (loaded != &m) { if (world) for (auto* set : {world->chunk, world->near}) for (int c = 0; c < World::CH * World::CH; c++) { glDeleteVertexArrays(1, &set[c].vao); glDeleteBuffers(1, &set[c].vbo); }
            world = std::make_unique<World>(); world->build(m); loaded = &m; still.size = 0; }
        int want = quality >= 2 ? 2048 : 1024;
        if (still.size != want) { still.init(want); moving.init(want / 2); bakeShadow(m); }
    }
    void bakeShadow(const Map& m) {
        still.aim({Map::N * Map::CELL / 2, 2, Map::N * Map::CELL / 2}, 46, m.th.sunDir);
        glBindFramebuffer(GL_FRAMEBUFFER, still.fbo); glViewport(0, 0, still.size, still.size); glDepthMask(1); glEnable(GL_DEPTH_TEST); glClear(GL_DEPTH_BUFFER_BIT);
        glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(2, 4);
        glUseProgram(depth); M4 id; glUniformMatrix4fv(U(depth, "uVP"), 1, 0, still.vp.m); glUniformMatrix4fv(U(depth, "uModel"), 1, 0, id.m);
        for (auto& c : world->chunk) c.draw();
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
    Held& weapon(int wi, int team) {
        auto& h = held[wi * 4 + team];
        if (!h) {
            h = std::make_unique<Held>(); Builder body, mag, bolt, r, l;
            h->info = gun(weapons()[wi], body, mag, bolt); h->hasLeft = h->info.left.x != 0 || h->info.left.y != 0;
            arm(r, team, 1, {0, h->info.grip.y, -h->info.grip.x});
            if (h->hasLeft) arm(l, team, -1, {-.004f, h->info.left.y - .004f, -h->info.left.x});
            h->body.upload(body.v); h->right.upload(r.v); h->left.upload(l.v); h->mag.upload(mag.v); h->bolt.upload(bolt.v);
        }
        return *h;
    }

    static bool visible(const M4& vp, const Mesh& m) {   // frustum culling of a chunk's bounding box
        int out[6] = {0};
        for (int i = 0; i < 8; i++) {
            V3 p{i & 1 ? m.mx.x : m.mn.x, i & 2 ? m.mx.y : m.mn.y, i & 4 ? m.mx.z : m.mn.z}; const float* e = vp.m; float c[4];
            for (int k = 0; k < 4; k++) c[k] = e[k] * p.x + e[4 + k] * p.y + e[8 + k] * p.z + e[12 + k];
            for (int k = 0; k < 3; k++) { out[k * 2] += c[k] < -c[3]; out[k * 2 + 1] += c[k] > c[3]; }
        }
        for (int v : out) if (v == 8) return false;
        return true;
    }
    static void put(GLuint prog, const Mesh& mesh, const M4& model) { glUniformMatrix4fv(U(prog, "uModel"), 1, 0, model.m); mesh.draw(); }

    // Poses the skeleton from the actor's movement, then draws body, gear and the gun in its hands.
    void soldierDraw(bool shadow, const Actor& a) {
        Soldier& s = soldiers[a.team - 1]; const V3* J = s.joint;
        float crouch = clampf((Move::STAND - a.body.height) / (Move::STAND - Move::DUCK), 0, 1);
        float speed = std::min(1.f, std::hypot(a.body.vel.x, a.body.vel.z) / Move::RUN), swing = std::sin(a.phase * 1.2f) * speed * (.7f - crouch * .3f), air = a.body.ground ? 0 : .5f;
        float th[2], sh[2]; for (int i = 0; i < 2; i++) { float w = i ? -swing : swing; th[i] = crouch * 1.25f + air + w; sh[i] = -crouch * 2.1f - air - speed * std::max(0.f, -w) * .9f - speed * .1f; }
        if (!a.alive) for (int i = 0; i < 2; i++) { th[i] = i ? .15f : .4f; sh[i] = -.4f; }
        float upperLeg = len(s.end[THIGH_R] - J[THIGH_R]), lowerLeg = len(s.end[SHIN_R] - J[SHIN_R]), ankle = s.end[SHIN_R].y, drop = J[HIPS].y - J[THIGH_R].y;
        float reach = upperLeg * std::cos(th[0]) + lowerLeg * std::cos(th[0] + sh[0]); reach = std::max(reach, upperLeg * std::cos(th[1]) + lowerLeg * std::cos(th[1] + sh[1]));
        V3 hips{J[HIPS].x, a.alive ? ankle + reach + drop : J[HIPS].y, J[HIPS].z};
        M4 B[BONES];
        B[HIPS] = M4::move(hips - J[HIPS]);
        B[CHEST] = about(J[CHEST], B[HIPS].point(J[CHEST]), M4::rotY(swing * .04f) * M4::rotX(-(.07f + crouch * .25f + speed * .08f)));
        float pitch = a.alive ? clampf(a.pitch, -.9f, .9f) : -.6f;
        B[HEAD] = about(J[HEAD], B[CHEST].point(J[HEAD]), M4::rotX(pitch * .6f));
        // both hands on the weapon: two-bone reach from each shoulder
        V3 shoulders = (J[UPPER_R] + J[UPPER_L]) * .5f, centre = B[CHEST].point(shoulders);
        M4 aim = M4::move(centre) * M4::rotX(pitch);
        int wi = a.weapon(); const Weapon& wp = weapons()[wi]; Held& gunMesh = weapon(wi, a.team);
        bool small = wp.slot() != 0;
        V3 grip{small ? .02f : .085f, small ? -.08f : -.16f, small ? -.42f : -.2f - a.shotAnim * .02f};
        V3 fore{small ? -.03f : -.02f, small ? -.1f : -.14f, small ? -.4f : -.47f};
        V3 hands[2] = {aim.point(grip), aim.point(fore)};
        for (int i = 0; i < 2; i++) {
            int up = i ? UPPER_L : UPPER_R;
            s.reach(B, up, B[CHEST].point(J[up]), hands[i], {i ? -.35f : .3f, -1, .1f});
            int thigh = i ? THIGH_L : THIGH_R, shin = thigh + 1;
            V3 leg = s.end[shin] - J[thigh]; M4 in = M4::rotZ(-std::atan2(leg.x, -leg.y) * .7f);   // the model's rest pose stands too wide
            B[thigh] = about(J[thigh], B[HIPS].point(J[thigh]), in * M4::rotX(th[i]));
            B[shin] = about(J[shin], B[thigh].point(J[shin]), in * M4::rotX(th[i] + sh[i]));
        }
        float fall = a.alive ? 0 : std::min(1.f, a.dead * a.dead * 5);
        M4 lie = a.id % 3 == 0 ? M4::rotX(fall * PI / 2) : a.id % 3 == 1 ? M4::rotX(-fall * PI / 2) : M4::rotZ(fall * PI / 2);   // back, forward or sideways
        M4 root = M4::move(a.body.pos + V3{0, fall * .14f, 0}) * M4::rotY(a.yaw) * lie;
        M4 world[BONES]; for (int b = 0; b < BONES; b++) world[b] = root * B[b];
        GLuint body = shadow ? skinDepth : skin, prop = shadow ? depth : lit;
        glUseProgram(body); glUniformMatrix4fv(U(body, "uBones"), BONES, 0, world[0].m);
        if (!shadow) { glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, s.tex); glActiveTexture(GL_TEXTURE0); }
        s.draw();
        glUseProgram(prop); if (!shadow) glUniform1f(U(lit, "uScale"), 5.f);
        static const V3 kit[5] = {{0, 0, 0}, {.6f, .3f, 0}, {-.4f, -.4f, -.4f}, {-.1f, .45f, .05f}, {.15f, .2f, .6f}};
        if (!shadow) glUniform3fv(U(lit, "uTint"), 1, &kit[a.id % 5].x);
        put(prop, s.vest, world[CHEST]); put(prop, s.hat, world[HEAD]);
        if (!shadow) glUniform3f(U(lit, "uTint"), 0, 0, 0);
        V3 at{grip.x, grip.y - gunMesh.info.grip.y, grip.z + gunMesh.info.grip.x};
        M4 g = root * aim * M4::move(at);
        put(prop, gunMesh.body, g); put(prop, gunMesh.mag, g); put(prop, gunMesh.bolt, g);
    }

    void target(int w, int h) {
        if (w == fw && h == fh && fbo) return;
        if (fbo) { glDeleteFramebuffers(1, &fbo); glDeleteRenderbuffers(1, &color); glDeleteRenderbuffers(1, &zbuf); }
        fw = w; fh = h; glGenFramebuffers(1, &fbo); glGenRenderbuffers(1, &color); glGenRenderbuffers(1, &zbuf);
        glBindRenderbuffer(GL_RENDERBUFFER, color); glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, w, h);
        glBindRenderbuffer(GL_RENDERBUFFER, zbuf); glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, zbuf);
    }

    // `orbit` >= 0 draws the slow fly-over used behind the menus.
    void draw(Game& g, const Settings& set, int sw, int sh, GLuint screen, float dt, float orbit = -1) {
        const Map& map = g.map; particles = set("particles") > 0;
        if (aniso > 0 && aniso != (int)set("filtering")) { for (GLuint t : {tex, normals}) { glBindTexture(GL_TEXTURE_2D_ARRAY, t); glTexParameterf(GL_TEXTURE_2D_ARRAY, 0x84FE /* max anisotropy */, set("filtering") < 1 ? 1.f : set("filtering") < 2 ? 4.f : 16.f); } aniso = (int)set("filtering"); }
        int quality = (int)set("shadows"); load(map, quality);
        float scale = set("render_scale"); target(std::max(64, (int)(sw * scale)), std::max(64, (int)(sh * scale)));
        Actor& me = g.me(); const Actor* watch = &me;
        if (!me.alive) for (auto& a : g.actors) if (a.alive && a.team == me.team) { watch = &a; break; }

        // camera
        int shape = (int)set("aspect"); float aspect = shape == 1 ? 4 / 3.f : shape == 2 ? 16 / 10.f : sw / (float)sh, hfov = set("fov") * PI / 180;
        if (watch->scope) { const Weapon& w = weapons()[watch->weapon()]; hfov = (w.zoom == 1 ? 45 : watch->scope == 1 ? 40 : 15) * PI / 180.f; }
        V3 eye = watch->eyePos(); V2 k = watch->kick();
        float yaw = watch->yaw + k.x * .5f, pitch = watch->pitch + k.y * .5f;
        if (watch != &me) {   // spectating: over the shoulder, pulled in when a wall is behind
            V3 back = dirFrom(yaw, pitch) * -1.f + V3{0, .2f, 0}; float hit; map.ray(eye, norm(back), 2.4f, &hit); eye += norm(back) * std::max(0.f, std::min(hit, 2.4f) - .2f);
        }
        bool intro = g.mode == COMPETITIVE && g.intro > 0 && orbit < 0, own = watch == &me;
        if (intro) {   // pan across the whole team before the round begins
            V3 mid; int n = 0; for (auto& a : g.actors) if (a.team == me.team) { mid += a.body.pos; n++; }
            mid = mid * (1.f / n); float t = 1 - g.intro / 3.5f, e = t * t * (3 - 2 * t);
            V3 f = dirFrom(me.team == 1 ? 0 : PI, 0), r{-f.z, 0, f.x};
            eye = mid + f * (6.2f - e * 1.2f) + r * (e * 6 - 3) + V3{0, 1.55f, 0};
            V3 to = mid + r * (e * 2.4f - 1.2f) + V3{0, 1, 0} - eye;
            yaw = std::atan2(-to.x, -to.z); pitch = std::atan2(to.y, std::hypot(to.x, to.z)); hfov = 66 * PI / 180; own = false;
        }
        if (orbit >= 0) {
            V3 mid{32, 0, 40}; float a = orbit * .05f; eye = mid + V3{std::sin(a) * 5, 2.4f, 12 + std::cos(a) * 3};
            yaw = std::sin(a * .7f) * .35f; pitch = -.04f; hfov = 74 * PI / 180; own = false;
        }
        float vfov = 2 * std::atan(std::tan(hfov / 2) * .75f);
        M4 viewM = M4::look(eye, eye + dirFrom(yaw, pitch)), vp = M4::perspective(vfov, aspect, .06f, 200) * viewM;

        // soldiers cast into their own shadow map every frame
        moving.aim(eye + dirFrom(yaw, 0) * 12, 20, map.th.sunDir);
        glBindFramebuffer(GL_FRAMEBUFFER, moving.fbo); glViewport(0, 0, moving.size, moving.size); glEnable(GL_DEPTH_TEST); glDepthMask(1); glClear(GL_DEPTH_BUFFER_BIT); glDisable(GL_CULL_FACE);
        glUseProgram(depth); glUniformMatrix4fv(U(depth, "uVP"), 1, 0, moving.vp.m);
        auto shown = [&](const Actor& a) { return orbit < 0 && (&a != watch || !own) && (a.alive || a.dead < 2.5f || g.mode == COMPETITIVE) && (g.mode != AIM || a.id != 0); };
        glUseProgram(skinDepth); glUniformMatrix4fv(U(skinDepth, "uVP"), 1, 0, moving.vp.m);
        if (quality > 0) for (auto& a : g.actors) if (shown(a)) soldierDraw(true, a);

        glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, fw, fh); glClear(GL_DEPTH_BUFFER_BIT);
        const Theme& th = map.th;
        glEnable(GL_DEPTH_TEST); glEnable(GL_CULL_FACE);

        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, still.tex);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, moving.tex);
        glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D_ARRAY, normals);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D_ARRAY, tex);
        for (GLuint p : {skin, lit}) {
            glUseProgram(p);
            glUniform1i(U(p, "uTex"), 0); glUniform1i(U(p, "uStatic"), 1); glUniform1i(U(p, "uMoving"), 2); glUniform1i(U(p, "uSkin"), 3); glUniform1i(U(p, "uNorm"), 4);
            auto v3 = [&](const char* n, V3 v) { glUniform3f(U(p, n), v.x, v.y, v.z); };
            v3("uSunDir", th.sunDir); v3("uSunCol", th.sun); v3("uAmb", th.amb); v3("uBounce", th.ground * .34f); v3("uFog", th.fog); v3("uCam", eye);
            glUniform1f(U(p, "uQuality"), (float)quality); glUniform1f(U(p, "uShade"), -1); glUniform1f(U(p, "uBright"), set("brightness")); glUniform1f(U(p, "uScale"), .5f); glUniform1f(U(p, "uRelief"), set("relief")); glUniform1f(U(p, "uAO"), set("ao"));
            glUniformMatrix4fv(U(p, "uVP"), 1, 0, vp.m); glUniformMatrix4fv(U(p, "uSun"), 1, 0, still.vp.m); glUniformMatrix4fv(U(p, "uDyn"), 1, 0, moving.vp.m);
        }
        M4 id; drawn = 0;
        for (auto& c : world->chunk) if (visible(vp, c)) { put(lit, c, id); drawn++; }
        if (set("relief") > 0) for (auto& c : world->near) {   // bricks only within a few strides
            V3 d{std::max({c.mn.x - eye.x, 0.f, eye.x - c.mx.x}), 0, std::max({c.mn.z - eye.z, 0.f, eye.z - c.mx.z})};
            if (c.count && len(d) < (quality >= 2 ? 18.f : 9.f) && visible(vp, c)) put(lit, c, id);
        }
        glDisable(GL_CULL_FACE);
        glUniform1f(U(lit, "uScale"), 2.5f);
        for (auto& a : g.actors) if (shown(a) && (flat(a.body.pos, eye) < 3 || dot(a.body.pos - eye, dirFrom(yaw, 0)) > -1)) soldierDraw(false, a);
        if (g.mode == COMPETITIVE && (g.planted || g.dropped) && orbit < 0) {
            Builder b; b.box(paint("green"), {.3f, .1f, .22f}, {0, .05f, 0}).box(paint("black"), {.14f, .03f, .1f}, {0, .11f, 0}).box({{1, .25f, .2f}, GLOW}, {.025f, .02f, .025f}, {.1f, .11f, .06f});
            if (!bomb.count) bomb.upload(b.v);
            put(lit, bomb, M4::move(g.bombPos));
        }
        if (g.mode == AIM && orbit < 0) {
            if (!ball.count) { Builder b; b.ball({{1, .55f, .12f}, GLOW}, .28f, {}, 14); ball.upload(b.v); }
            for (auto& p : g.balls) put(lit, ball, M4::move(p));
        }
        // sky, last of the solid things
        glDepthMask(0); glDepthFunc(GL_LEQUAL); glUseProgram(sky);
        { const Theme& th = map.th; float t = std::tan(vfov / 2); V3 f = dirFrom(yaw, pitch), r = norm(cross(f, {0, 1, 0})), u = cross(r, f);
          auto v3 = [&](const char* n, V3 v) { glUniform3f(U(sky, n), v.x, v.y, v.z); };
          v3("uTop", th.skyTop); v3("uLow", th.skyLow); v3("uSunDir", th.sunDir); v3("uFwd", f); v3("uRight", r * (t * aspect)); v3("uUp", u * t);
          glUniform1f(U(sky, "uBright"), set("brightness")); glUniform1f(U(sky, "uTime"), std::fmod(g.time + std::max(0.f, orbit), 3600.f)); glUniform1i(U(sky, "uSteps"), set("clouds") > 0 ? (quality >= 2 ? 14 : quality == 1 ? 9 : 5) : 0);
          glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_3D, noise); glUniform1i(U(sky, "uNoise"), 0); glBindVertexArray(0); glDrawArrays(GL_TRIANGLES, 0, 3); }
        glDepthMask(1); glDepthFunc(GL_LESS); glUseProgram(lit);
        effects(g, vp, viewM, orbit >= 0);
        smokeDraw(g, vp, viewM, eye, quality);

        // held weapon, drawn over the world with its own field of view
        const Actor& a = *watch;
        if (own && a.alive && !(a.scope && weapons()[a.weapon()].kind == SNIPER)) {
            glClear(GL_DEPTH_BUFFER_BIT); glUseProgram(lit);
            float lightNow = map.ray(a.eyePos(), th.sunDir, 40) ? .08f : 1; view.shade += (lightNow - view.shade) * std::min(1.f, dt * 8);
            glUniform1f(U(lit, "uShade"), view.shade); glUniform1f(U(lit, "uScale"), 7.f);
            M4 vvp = M4::perspective(set("vm_fov") * PI / 180 * .96f, aspect, .02f, 10) * viewM;
            glUniformMatrix4fv(U(lit, "uVP"), 1, 0, vvp.m);
            drawHeld(a, set, M4::move(eye) * M4::rotY(yaw) * M4::rotX(pitch), dt);
        }
        glBindVertexArray(0); glDisable(GL_DEPTH_TEST);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, screen);
        glBlitFramebuffer(0, 0, fw, fh, 0, 0, sw, sh, GL_COLOR_BUFFER_BIT, GL_LINEAR);
        glBindFramebuffer(GL_FRAMEBUFFER, screen); glViewport(0, 0, sw, sh);
    }

    void drawHeld(const Actor& a, const Settings& set, const M4& camera, float dt) {
        const Weapon& w = weapons()[a.weapon()]; Held& h = weapon(a.weapon(), a.team);
        float speed = std::hypot(a.body.vel.x, a.body.vel.z);
        if (a.body.ground) view.bob += speed * dt * 1.9f;
        float amp = (a.body.ground ? std::min(1.f, speed / Move::RUN) : 0) * set("vm_bob"), s = std::min(1.f, dt * 9);
        view.swayX += (clampf(angdiff(a.yaw, view.lastYaw) * 6, -1, 1) - view.swayX) * s; view.swayY += (clampf((a.pitch - view.lastPitch) * 6, -1, 1) - view.swayY) * s;
        view.lastYaw = a.yaw; view.lastPitch = a.pitch; view.inspect = std::max(0.f, view.inspect - dt);
        bool small = w.slot() != 0;
        V3 pos{.14f, small ? -.075f : w.kind == SNIPER ? -.14f : -.1f, small ? -.5f : -.47f};
        pos += V3{set("vm_x"), set("vm_y"), -set("vm_z")} * .02f;
        V3 rot{0, .045f, 0};
        pos.x += std::sin(view.bob) * .012f * amp + view.swayX * .016f;
        pos.y += -std::fabs(std::cos(view.bob)) * .012f * amp - view.swayY * .012f - a.body.vel.y * .003f + a.body.dip * .15f;
        rot.y -= view.swayX * .05f;
        float kick = a.shotAnim * a.shotAnim;
        pos.z += kick * (small ? .035f : .045f); rot.x += kick * (small ? .11f : .045f);
        float d = a.draw / .45f; pos.y -= d * d * .25f; rot.x -= d * d * .9f; rot.z += d * .3f;
        V3 bolt{0, 0, std::string(w.model) == "shotgun" ? std::sin(clampf((60 / w.rpm - a.cool - .15f) / .45f, 0, 1) * PI) * .09f : std::min(1.f, a.shotAnim) * .035f}, mag, left;
        if (a.reload > 0) {   // tilt, magazine out, fresh one in, charge
            float t = 1 - a.reload / w.reload, tilt = std::sin(std::min(1.f, t * 1.15f) * PI);
            rot.z += tilt * .55f; rot.x += tilt * .16f; pos.y -= tilt * .03f;
            float o = t < .15f ? 0 : t < .4f ? (t - .15f) / .25f : t < .45f ? 1 : t < .7f ? 1 - (t - .45f) / .25f : 0;
            mag = {0, -o * .24f, o * .03f};
            if (t > .08f && t < .72f) { float m = clampf(std::min((t - .08f) / .1f, (.72f - t) / .1f), 0, 1); left = (V3{0, -.06f - o * .22f, 0}) * m; }
            if (t > .76f && t < .92f) bolt.z = std::sin((t - .76f) / .16f * PI) * .07f;
        } else if (view.inspect > 0) { float t = 1 - view.inspect / 2.4f, e = std::sin(t * PI); rot.y += e * .9f; rot.z += std::sin(t * TAU) * .7f; pos.x -= e * .07f; }
        if (w.kind == MELEE) { float sw = a.shotAnim > 0 ? std::sin((1 - a.shotAnim) * PI) : 0; rot.y += .25f - sw * 1.5f; rot.x -= sw * .6f; pos.z -= sw * .12f; }
        M4 m = camera * M4::scale({set("left_hand") > 0 ? -1.f : 1.f, 1, 1}) * M4::move(pos) * M4::rotY(rot.y) * M4::rotX(rot.x) * M4::rotZ(rot.z);
        static const V3 finish[6] = {{0, 0, 0}, {2.2f, 1.3f, .2f}, {0, 1.3f, -.3f}, {3, -.5f, -.5f}, {4, 4.2f, 4.6f}, {7, 4, -.3f}};
        glUniform3fv(U(lit, "uTint"), 1, &finish[(int)set("skin")].x);
        put(lit, h.body, m); put(lit, h.mag, m * M4::move(mag)); put(lit, h.bolt, m * M4::move(bolt));
        glUniform3f(U(lit, "uTint"), 0, 0, 0);
        put(lit, h.right, m);
        if (h.hasLeft) put(lit, h.left, m * M4::move(left));
        if (a.shotAnim > .65f && w.kind != MELEE && !w.silenced) flash(camera * M4::scale({set("left_hand") > 0 ? -1.f : 1.f, 1, 1}) * M4::move(pos) * M4::rotY(rot.y) * M4::rotX(rot.x), {0, .02f, -h.info.muzzle - .04f});
    }

    // Soft, noise-eroded puffs, lit from above, drawn far to near.
    void smokeDraw(const Game& g, const M4& vp, const M4& viewM, V3 eye, int quality) {
        if (g.smokes.empty()) return;
        struct Puff { V3 p; float size, alpha, seed, d; }; std::vector<Puff> puffs;
        int n = quality >= 2 ? 44 : 24;
        for (auto& s : g.smokes) {
            float r = smokeRadius(s.t), fade = clampf((17 - s.t) / 3, 0, 1);
            if (r > 0 && len(eye - s.p - V3{0, 1, 0}) < r - 1.3f && fade > .9f) continue;   // fully inside: the screen is covered anyway
            if (r <= 0) { puffs.push_back({s.p, .09f, 1, .3f, len(s.p - eye)}); continue; }   // the canister in flight
            for (int i = 0; i < n; i++) {
                float k = (i + .5f) / n, h = 1 - 2 * k, q = std::sqrt(std::max(0.f, 1 - h * h)), a = i * 2.39996f + s.t * .07f * (i % 2 ? 1 : -1), depth = .35f + .65f * std::fmod(i * .618f, 1.f);
                V3 p = s.p + V3{std::cos(a) * q * r * depth, 1.05f + h * r * .42f * depth, std::sin(a) * q * r * depth};
                puffs.push_back({p, r * (quality >= 2 ? .42f : .52f), .8f * fade, std::fmod(i * .137f, 1.f), len(p - eye)});
            }
        }
        std::sort(puffs.begin(), puffs.end(), [](const Puff& a, const Puff& b) { return a.d > b.d; });
        V3 r{viewM.m[0], viewM.m[4], viewM.m[8]}, u{viewM.m[1], viewM.m[5], viewM.m[9]};
        for (auto& p : puffs) sprite(p.p, r * p.size, u * p.size, {p.seed, clampf((p.p.y - .2f) / 3.4f, 0, 1), g.time * .02f}, p.alpha);
        glUseProgram(smoke); glUniformMatrix4fv(U(smoke, "uVP"), 1, 0, vp.m);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_3D, noise); glUniform1i(U(smoke, "uNoise"), 0);
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(0);
        glBindVertexArray(fxVao); glBindBuffer(GL_ARRAY_BUFFER, fxVbo); glBufferData(GL_ARRAY_BUFFER, fxv.size() * 4, fxv.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, (int)fxv.size() / 9);
        glDisable(GL_BLEND); glDepthMask(1); fxv.clear(); glBindTexture(GL_TEXTURE_2D_ARRAY, tex); glUseProgram(lit);
    }

    std::vector<float> fxv;
    void fxVert(V3 p, float u, float v, V3 c, float a) { fxv.insert(fxv.end(), {p.x, p.y, p.z, u, v, c.x, c.y, c.z, a}); }
    void sprite(V3 p, V3 right, V3 up, V3 c, float a) {
        V3 q[4] = {p - right - up, p + right - up, p + right + up, p - right + up}; static const float uv[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
        for (int i : {0, 1, 2, 0, 2, 3}) fxVert(q[i], uv[i][0], uv[i][1], c, a);
    }
    void flush(const M4& vp, bool additive) {
        if (fxv.empty()) return;
        GLint prog; glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
        glUseProgram(fx); glUniformMatrix4fv(U(fx, "uVP"), 1, 0, vp.m);
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, additive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA); glDepthMask(0);
        glBindVertexArray(fxVao); glBindBuffer(GL_ARRAY_BUFFER, fxVbo); glBufferData(GL_ARRAY_BUFFER, fxv.size() * 4, fxv.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, (int)fxv.size() / 9);
        glDisable(GL_BLEND); glDepthMask(1); glUseProgram(prog); fxv.clear();
    }
    M4 muzzleVp;
    void flash(const M4& gunM, V3 tip) {
        GLint loc = U(lit, "uVP"); M4 vvp; glGetUniformfv(lit, loc, vvp.m);
        V3 p = gunM.point(tip), r = norm(gunM.dir({1, 0, 0})), u = norm(gunM.dir({0, 1, 0}));
        float s = .05f + frand() * .03f;
        sprite(p, r * s, u * s, {1, .72f, .25f}, .95f); sprite(p, r * (s * 2), u * (s * .35f), {1, .6f, .2f}, .7f); sprite(p, r * (s * .4f), u * (s * .4f), {1, 1, .85f}, 1);
        flush(vvp, true);
    }
    void effects(Game& g, const M4& vp, const M4& viewM, bool menu) {
        if (menu) return;
        V3 r{viewM.m[0], viewM.m[4], viewM.m[8]}, u{viewM.m[1], viewM.m[5], viewM.m[9]};
        for (auto& d : g.decals) {
            V3 a = norm(cross(d.n, std::fabs(d.n.y) > .9f ? V3{1, 0, 0} : V3{0, 1, 0})), b = cross(d.n, a), p = d.p + d.n * .012f;
            sprite(p, a * .06f, b * .06f, {.05f, .04f, .03f}, .85f);
        }
        if (particles) for (auto& p : g.particles) sprite(p.p, r * p.size, u * p.size, {p.r, p.g, p.b}, clampf(p.t / p.max * 1.4f, 0, 1));
        flush(vp, false);
        V3 fwd{-viewM.m[2], -viewM.m[6], -viewM.m[10]};
        for (auto& t : g.tracers) { V3 side = norm(cross(t.b - t.a, fwd)) * .012f; V3 q[4] = {t.a - side, t.a + side, t.b + side, t.b - side}; static const float v[4] = {-.6f, .6f, .6f, -.6f};
            for (int i : {0, 1, 2, 0, 2, 3}) fxVert(q[i], 0, v[i], {1, .85f, .5f}, .9f); }
        flush(vp, true);
    }
};
}
