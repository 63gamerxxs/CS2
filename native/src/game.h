// Weapons with their own recoil patterns, actors, combat, bots, bomb, rounds and settings.
#pragma once
#include <vector>
#include <string>
#include <map>
#include <deque>
#include "world.h"
#include "audio.h"

enum Kind { MELEE, PISTOL, SMG, HEAVY, RIFLE, SNIPER };
struct Weapon {
    const char* id; const char* name; Kind kind; int price; float damage, rpm; int mag, reserve; float reload, spread, recoil, pen; int kill; float speed;
    bool autom; int pellets; int side; int zoom; bool silenced; const char* model;   // side: 0 both, 1 attackers, 2 defenders
    float climb, sway, period;                                                      // recoil pattern shape
    int slot() const { return kind == MELEE ? 2 : kind == PISTOL ? 1 : 0; }
};
inline const std::vector<Weapon>& weapons() {
    static const std::vector<Weapon> w = {
        {"knife","Combat Knife",MELEE,0,55,100,1,0,0,0,0,1,1500,1.08f,false,1,0,0,false,"knife",0,0,1},
        {"p9","P-9",PISTOL,200,28,400,17,85,2.2f,.012f,.014f,.5f,300,1,false,1,0,0,false,"p9",6,.3f,3},
        {"s45","S-45 Suppressed",PISTOL,200,35,350,12,48,2.2f,.008f,.016f,.55f,300,1,false,1,0,0,true,"p9",5,.25f,3},
        {"twin","Twin Nines",PISTOL,300,27,500,30,90,3.2f,.022f,.016f,.57f,300,1,false,1,0,0,false,"p9",8,.5f,2.5f},
        {"tk9","TK-9",PISTOL,500,33,500,18,90,2.5f,.018f,.022f,.9f,300,1,false,1,0,0,false,"tk9",7,.6f,3},
        {"magnum","Hawk .50",PISTOL,700,63,260,7,35,2.2f,.011f,.06f,.93f,300,.98f,false,1,0,0,false,"magnum",4,.35f,2},
        {"mac","Viper-10",SMG,1050,29,800,30,100,2.6f,.026f,.014f,.58f,600,1,true,1,0,0,false,"tk9",11,1.0f,4},
        {"smg","MX-9",SMG,1250,26,857,30,120,2.1f,.020f,.011f,.6f,600,.99f,true,1,0,0,false,"smg",12,.7f,5},
        {"ump","Courier .45",SMG,1200,35,666,25,100,3.5f,.018f,.016f,.65f,600,.96f,true,1,0,0,false,"smg",10,.55f,4.5f},
        {"p50","Hornet 50",SMG,2350,26,857,50,100,3.3f,.018f,.010f,.69f,300,.96f,true,1,0,0,false,"bullpup",14,1.1f,7},
        {"shotgun","Breacher 12",HEAVY,1050,26,68,8,32,3,.07f,.08f,.5f,900,.92f,false,9,0,0,false,"shotgun",2,.2f,2},
        {"auto12","XS Auto-12",HEAVY,2000,20,240,7,32,3.4f,.065f,.05f,.8f,900,.9f,true,6,0,0,false,"shotgun",4,.4f,2},
        {"lmg","Anvil LMG",HEAVY,5200,32,750,100,200,5.7f,.016f,.016f,.8f,300,.78f,true,1,0,0,false,"lmg",13,1.4f,8},
        {"lynx","Lynx AR",RIFLE,1800,30,666,35,90,3,.009f,.018f,.775f,300,.87f,true,1,1,0,false,"cr4",9,.75f,5},
        {"bastion","Bastion F1",RIFLE,2050,30,800,25,90,3.3f,.008f,.016f,.7f,300,.9f,true,1,2,0,false,"bullpup",8,.65f,4},
        {"vk47","VK-47",RIFLE,2700,36,600,30,90,2.4f,.006f,.022f,.775f,300,.86f,true,1,1,0,false,"vk47",9,1.15f,6},
        {"cr4","CR-4",RIFLE,3100,33,666,30,90,3.1f,.005f,.018f,.7f,300,.9f,true,1,2,0,false,"cr4",9,-.8f,5.5f},
        {"cr4s","CR-4 Suppressed",RIFLE,2900,33,600,20,80,3.1f,.004f,.015f,.7f,300,.9f,true,1,2,0,true,"cr4",8,-.55f,5},
        {"ax3","AX-3 Scoped",RIFLE,3300,30,600,30,90,3.8f,.004f,.016f,.9f,300,.85f,true,1,0,1,false,"bullpup",8,.5f,6},
        {"sr7","SR-7 Scout",SNIPER,1700,88,48,10,90,3.7f,.05f,.04f,.85f,300,.96f,false,1,0,2,false,"lr50",3,.1f,2},
        {"lr50","LR-50",SNIPER,4750,115,41,5,30,3.7f,.08f,.09f,.975f,100,.8f,false,1,0,2,false,"lr50",2,.1f,2},
        {"dsr","DSR Auto",SNIPER,5000,80,240,20,90,4.3f,.06f,.045f,.825f,300,.86f,true,1,0,2,false,"lr50",5,.4f,3},
    };
    return w;
}
inline int weaponIndex(const std::string& id) { auto& w = weapons(); for (size_t i = 0; i < w.size(); i++) if (id == w[i].id) return (int)i; return 1; }

// Where the gun has climbed after n shots: straight up first, then sideways sweeps. Same every time, so it can be learned.
inline V2 recoilAt(const Weapon& w, int n) {
    float c = std::max(1.f, w.climb), up = w.recoil * (std::min<float>(n, c) + std::max(0.f, n - c) * .12f) * .75f;
    float s = std::max(0.f, n - c * .45f), side = w.recoil * w.sway * 3.2f * std::sin(s / w.period * 1.9f) * std::min(1.f, s / 3);
    return {side, std::min(up, .24f)};
}

struct Settings {
    // key, tab, label, min, max, step; options ('|' separated) make it a choice
    struct Def { const char* key; const char* tab; const char* label; float def, mn, mx, step; const char* opts; };
    static const std::vector<Def>& defs() {
        static const std::vector<Def> d = {
            {"aspect","Video","Aspect ratio",0,0,2,1,"Native|4:3 stretched|16:10 stretched"}, {"filtering","Graphics","Texture filtering",1,0,2,1,"Bilinear|Aniso 4x|Aniso 16x"}, {"relief","Graphics","Brick and stone depth",1,0,1,1,"Off|On"}, {"ao","Graphics","Ambient occlusion",1,0,1,1,"Off|On"}, {"particles","Graphics","Particles",1,0,1,1,"Off|On"}, {"clouds","Graphics","Volumetric clouds",1,0,1,1,"Off|On"},
            {"brightness","Video","Brightness",1,.7f,1.5f,.05f,0}, {"render_scale","Video","Resolution scale",.85f,.4f,1,.05f,0}, {"shadows","Graphics","Shadow quality",2,0,2,1,"Off|Low|High"}, {"fps_cap","Video","Max frame rate",1,0,3,1,"30|60|90|120"}, {"fov","Video","Field of view",74,60,95,1,0}, {"show_fps","Video","Show FPS",0,0,1,1,"Off|On"},
            {"vol_master","Audio","Master volume",.8f,0,1,.05f,0}, {"vol_sfx","Audio","Game effects",1,0,1,.05f,0}, {"vol_steps","Audio","Footsteps",1,0,1,.05f,0}, {"stereo","Audio","Left/right separation",.8f,0,1,.1f,0}, {"vol_ui","Audio","Menu and round sounds",.7f,0,1,.05f,0}, {"vol_music","Audio","Menu music",.5f,0,1,.05f,0}, {"reverb","Audio","Echo",1,0,1,.1f,0},
            {"bots","Game","Bot difficulty",1,0,3,1,"Easy|Normal|Hard|Expert"}, {"skin","Game","Weapon finish",0,0,5,1,"Standard|Desert|Jungle|Crimson|Arctic|Gold"}, {"rounds","Game","Rounds to win",8,3,13,1,0}, {"radar_zoom","Game","Radar zoom",1,.7f,2,.1f,0}, {"radar_size","Game","Radar size",1,.8f,1.4f,.1f,0}, {"hud_color","Game","HUD colour",0,0,4,1,"White|Green|Blue|Yellow|Pink"}, {"team_bar","Game","Team overview",1,0,1,1,"Off|On"}, {"radar_rotate","Game","Radar rotates",1,0,1,1,"Off|On"}, {"hud_scale","Game","HUD scale",1,.8f,1.3f,.05f,0},
            {"vm_fov","Viewmodel","Viewmodel FOV",60,48,72,1,0}, {"vm_x","Viewmodel","Viewmodel offset X",0,-2.5f,2.5f,.1f,0}, {"vm_y","Viewmodel","Viewmodel offset Y",0,-2.5f,2.5f,.1f,0}, {"vm_z","Viewmodel","Viewmodel offset Z",0,-2.5f,2.5f,.1f,0}, {"left_hand","Viewmodel","Weapon hand",0,0,1,1,"Right|Left"}, {"vm_bob","Viewmodel","Weapon bob",1,0,2,.1f,0},
            {"ch_size","Crosshair","Length",7,1,20,1,0}, {"ch_gap","Crosshair","Gap",4,-2,14,1,0}, {"ch_thick","Crosshair","Thickness",2,1,6,1,0}, {"ch_r","Crosshair","Custom red",255,0,255,15,0}, {"ch_g","Crosshair","Custom green",255,0,255,15,0}, {"ch_b","Crosshair","Custom blue",255,0,255,15,0}, {"sniper_width","Crosshair","Scope line width",1,1,5,1,0}, {"ch_color","Crosshair","Colour",0,0,6,1,"Green|Yellow|Cyan|Red|White|Pink|Custom"}, {"ch_alpha","Crosshair","Opacity",1,.2f,1,.05f,0}, {"ch_dot","Crosshair","Centre dot",0,0,1,1,"Off|On"}, {"ch_outline","Crosshair","Outline",1,0,1,1,"Off|On"}, {"ch_dynamic","Crosshair","Dynamic",1,0,1,1,"Off|On"},
            {"sens","Controls","Look sensitivity",1.2f,.2f,3,.05f,0}, {"zoom_sens","Controls","Zoom sensitivity",1,.2f,2,.05f,0}, {"invert_y","Controls","Invert look",0,0,1,1,"Off|On"}, {"aim_assist","Controls","Aim assist",1,0,1,1,"Off|On"}, {"auto_fire","Controls","Auto fire on target",0,0,1,1,"Off|On"}, {"auto_hop","Controls","Easy bunny hop",1,0,1,1,"Off|On"}, {"btn_alpha","Controls","Button opacity",.55f,.2f,1,.05f,0},
        };
        return d;
    }
    std::map<std::string, float> v;
    std::string dir;
    Settings() { for (auto& d : defs()) v[d.key] = d.def; }
    float operator()(const char* k) const { return v.at(k); }
    void load() { if (FILE* f = fopen((dir + "/settings.txt").c_str(), "r")) { char k[64]; float x; while (fscanf(f, "%63s %f", k, &x) == 2) v[k] = x; fclose(f); }
        for (auto& d : defs()) v[d.key] = clampf(v[d.key], d.mn, d.mx); }
    void save() const { if (FILE* f = fopen((dir + "/settings.txt").c_str(), "w")) { for (auto& [k, x] : v) fprintf(f, "%s %g\n", k.c_str(), x); fclose(f); } }
    void reset() { for (auto& d : defs()) v[d.key] = d.def; save(); }
};

struct Pad { V2 move, look; bool fire = false, pressed = false, jump = false, crouch = false, use = false; std::deque<std::string> events; };

struct Actor {
    int id = 0, team = 2, hp = 100, armor = 0, money = 800, kills = 0, deaths = 0, shots = 0, slot = 1, scope = 0;
    std::string name;
    bool bot = false, dummy = false, alive = false, kit = false;
    Body body;
    float yaw = 0, pitch = 0, cool = 0, reload = 0, draw = 0, shotAnim = 0, phase = 0, dead = 0, use = 0, recoil = 0, out = 0;
    int primary = -1, secondary = 1, mag[3] = {0, 0, 1}, reserve[3] = {0, 0, 0};
    // bot brain
    int target = -1; float seen = 0, think = 0, stuck = 0, heardT = 0, duck = 0, strafe = 0, stride = 0; bool flank = false, lane = false; V3 heard, post, goal, via; std::vector<V3> route;
    int weapon() const { return slot == 0 && primary >= 0 ? primary : slot == 2 ? 0 : secondary; }
    int ammoSlot() const { return slot == 0 && primary >= 0 ? 0 : slot == 2 ? 2 : 1; }
    V3 eyePos() const { return body.pos + V3{0, body.eye, 0}; }
    V2 kick() const { const Weapon& w = weapons()[weapon()]; return recoilAt(w, (int)recoil); }
};

enum Mode { COMPETITIVE, DEATHMATCH, PRACTICE, AIM };
enum Phase { FREEZE, LIVE, OVER, DONE };
struct Tracer { V3 a, b; float t; };
struct Smoke { V3 p, v; float t; };   // t counts up; it bursts at 1.4 s and lasts until 17 s
inline float smokeRadius(float t) { return t < 1.4f ? 0 : 3.4f * std::min(1.f, (t - 1.4f) * .9f); }
struct Particle { V3 p, v; float r, g, b, size, t, max, grow, gravity; };
struct Decal { V3 p, n; };
struct Feed { std::string killer, victim; int team; float t; int weapon; bool head; };

struct Game {
    Settings& set; Audio& audio; Map& map; Mode mode; int side;
    std::vector<Actor> actors; Phase phase = FREEZE; float clock = 0, time = 0, progress = 0;
    int score[3] = {0, 0, 0}, streak[3] = {0, 0, 0}, round = 0;
    int carrier = -1; bool planted = false, dropped = false; V3 bombPos; float bombT = 0, beep = 0; char targetSite = 'A';
    std::vector<Smoke> smokes; int smokesLeft = 1; std::vector<Tracer> tracers; std::vector<Particle> particles; std::deque<Decal> decals; std::vector<Feed> feed;
    std::string title, sub; float titleT = 0, hitT = 0, hurtT = 0, hurtAngle = 0, intro = 0; bool hitHead = false;
    int hits = 0, fired = 0; V3 balls[3];

    Actor& me() { return actors[0]; }
    void message(const std::string& t, const std::string& s) { title = t; sub = s; titleT = 3; }
    static const char* sideName(int t) { return t == 1 ? "ATTACKERS" : "DEFENDERS"; }
    static int other(int t) { return 3 - t; }

    Game(Settings& s, Audio& a, Map& m, Mode md, int sd) : set(s), audio(a), map(m), mode(md), side(sd) {
        static const char* names[] = {"Vega", "Rook", "Mako", "Juno", "Flint", "Sable", "Orin", "Dax", "Nyx"};
        audio.blocked = [this](V3 p) { return !map.sight(audio.ear, p + V3{0, .2f, 0}); };
        int count = mode == AIM ? 1 : mode == PRACTICE ? 6 : 10;
        for (int i = 0; i < count; i++) {
            Actor a2; a2.id = i; a2.name = i == 0 ? "You" : names[i - 1]; a2.bot = i > 0 && mode != PRACTICE; a2.dummy = i > 0 && mode == PRACTICE;
            a2.team = i == 0 || (i < 5 && mode != PRACTICE) ? side : other(side);
            actors.push_back(a2);
        }
        if (mode == COMPETITIVE) startRound(); else startFree();
    }

    void give(Actor& a, int w) { int s = weapons()[w].slot(); if (s == 0) a.primary = w; else if (s == 1) a.secondary = w; if (s < 2) { a.mag[s] = weapons()[w].mag; a.reserve[s] = weapons()[w].reserve; } }
    void loadout(Actor& a) { a.primary = -1; a.armor = 0; a.kit = false; give(a, 1); }
    void spawn(Actor& a, V3 p) {
        a.body = Body(); a.body.pos = p; a.hp = 100; a.alive = true; a.pitch = 0; a.yaw = a.team == 1 ? 0 : PI;
        a.cool = a.reload = a.dead = a.shotAnim = a.phase = a.seen = a.use = a.stuck = a.heardT = a.recoil = 0; a.scope = 0; a.target = -1; a.route.clear();
        a.slot = a.primary >= 0 ? 0 : 1; a.draw = .45f;
    }
    V3 spawnPoint(int team, int k) { return Map::center(SPAWN[team - 1][k % 5][0], SPAWN[team - 1][k % 5][1]); }

    void equip(Actor& a, int slot) {
        if ((slot == 0 && a.primary < 0) || slot == a.slot) return;
        a.slot = slot; a.reload = 0; a.draw = .45f; a.scope = 0; a.cool = .45f; a.recoil = 0;
        if (a.id == 0) audio.play("draw", .5f);
    }

    void startRound() {
        round++;
        int R = (int)set("rounds");
        if (round == R) { for (auto& a : actors) { a.team = other(a.team); a.money = 800; a.alive = false; } std::swap(score[1], score[2]); streak[1] = streak[2] = 0; }
        particles.clear(); decals.clear(); tracers.clear(); smokes.clear(); smokesLeft = 1;
        phase = FREEZE; clock = 8; intro = 3.5f; targetSite = frand() < .5f ? 'A' : 'B';
        int n[3] = {0, 0, 0}, post = 0;
        for (auto& a : actors) {
            if (!a.alive) loadout(a);
            spawn(a, spawnPoint(a.team, n[a.team]++));
            for (int s = 0; s < 2; s++) { int w = s == 0 ? a.primary : a.secondary; if (w >= 0) { a.mag[s] = weapons()[w].mag; a.reserve[s] = weapons()[w].reserve; } }
            if (a.bot) { botBuy(a); char site[2] = {a.team == 2 ? (post++ % 2 ? 'A' : 'B') : targetSite, 0}; a.post = map.randomCell(site);
                a.lane = false; if (a.team == 1) for (int k = 0; k < 40 && !a.lane; k++) { int i = 2 + (a.id % 3) * 10 + rand() % 8, j = 12 + rand() % 8; if (map.walkable(i, j)) { a.via = Map::center(i, j); a.lane = true; } } }
        }
        std::vector<int> t; for (auto& a : actors) if (a.team == 1) t.push_back(a.id);
        carrier = t[rand() % t.size()]; planted = dropped = false;
        message("ROUND " + std::to_string(round), std::string(sideName(me().team)) + (carrier == 0 ? " - you carry the bomb" : ""));
    }
    void startFree() {
        phase = LIVE; clock = mode == DEATHMATCH ? 300 : mode == AIM ? 60 : 0;
        int n[3] = {0, 0, 0};
        for (auto& a : actors) {
            loadout(a); a.armor = 100;
            if (a.id == 0) { give(a, weaponIndex("p9")); give(a, weaponIndex(side == 1 ? "vk47" : "cr4")); }
            else if (a.bot) give(a, weaponIndex(a.team == 1 ? "vk47" : "cr4"));
            spawn(a, a.dummy ? map.randomCell(".AB") : spawnPoint(a.team, n[a.team]++));
        }
        me().money = 16000;
        if (mode == PRACTICE) message("PRACTICE", "Just you: free weapons and unlimited ammo");
        if (mode == DEATHMATCH) message("DEATHMATCH", "Most kills in 5 minutes");
        if (mode == AIM) { me().body.pos = Map::center(16, 24); me().yaw = 0; for (auto& b : balls) placeBall(b); message("AIM TRAINER", "Shoot the targets"); }
    }
    void placeBall(V3& b) { V3 p = me().body.pos; b = {p.x + (frand() - .5f) * 12, 1 + frand() * 2.4f, p.z - 11 - frand() * 5}; }

    bool canBuy() { return me().alive && mode != AIM && (mode != COMPETITIVE || phase == FREEZE || (phase == LIVE && clock > 100 && !planted)); }
    bool freeBuy() const { return mode == DEATHMATCH || mode == PRACTICE; }
    bool buy(Actor& a, int w) {
        const Weapon& x = weapons()[w]; bool free = a.id == 0 && freeBuy();
        if (a.id == 0 && !canBuy()) return false;
        if (!free && (x.price > a.money || (x.side && x.side != a.team))) return false;
        give(a, w); if (!free) a.money -= x.price; a.slot = -1; equip(a, x.slot()); if (a.id == 0) audio.play("buy");
        return true;
    }
    bool buyArmor(Actor& a) { bool free = a.id == 0 && freeBuy(); if (a.armor >= 100 || (!free && a.money < 1000)) return false; a.armor = 100; if (!free) a.money -= 1000; if (a.id == 0) audio.play("buy"); return true; }
    void botBuy(Actor& a) {
        int rifle = weaponIndex(a.team == 1 ? "vk47" : "cr4");
        if (a.primary < 0) {
            if (a.money >= 5750 && frand() < .2f) buy(a, weaponIndex("lr50"));
            else if (a.money >= weapons()[rifle].price + 650) buy(a, rifle);
            else if (a.money >= 2000 && frand() < .6f) { static const char* c[] = {"smg", "mac", "shotgun", "ump"}; buy(a, weaponIndex(c[rand() % 4])); }
        }
        if (a.money >= 1000) buyArmor(a);
        a.slot = a.primary >= 0 ? 0 : 1;
    }

    void puff(V3 p, V3 v, float r, float g, float b, float size, float t, float grow = 0, float gravity = 0) { if (particles.size() < 400) particles.push_back({p, v, r, g, b, size, t, t, grow, gravity}); }
    static V3 jitter(float s) { return {(frand() - .5f) * s, (frand() - .5f) * s, (frand() - .5f) * s}; }

    bool smoked(V3 a, V3 b) const {   // does the line pass through any smoke cloud
        V3 d = b - a; float l2 = std::max(1e-4f, dot(d, d));
        for (auto& s : smokes) { float r = smokeRadius(s.t) * .85f; V3 c = a + d * clampf(dot(s.p + V3{0, 1, 0} - a, d) / l2, 0, 1) - s.p - V3{0, 1, 0}; if (r > 0 && dot(c, c) < r * r) return true; }
        return false;
    }
    bool canSee(const Actor& a, const Actor& b) const { return map.sight(a.eyePos(), b.eyePos()) && !smoked(a.eyePos(), b.eyePos()); }
    void throwSmoke(Actor& a) {
        if (!a.alive || phase == FREEZE || mode == AIM || (smokesLeft <= 0 && mode != PRACTICE)) return;
        smokesLeft--; smokes.push_back({a.eyePos(), dirFrom(a.yaw, a.pitch + .12f) * 14 + a.body.vel, 0}); audio.play("draw", .7f);
    }
    // Ray against a head sphere, then body and leg cylinders: 0 none, 1 head, 2 body, 3 legs.
    static int hitActor(const Actor& a, V3 o, V3 d, float& best) {
        float h = a.body.height; V3 p = a.body.pos, head = V3{p.x, p.y + h * .91f, p.z} - o;
        float th = dot(head, d);
        if (th > 0 && th < best && dot(head, head) - th * th < .0256f) { best = th; return 1; }
        float f = d.x * d.x + d.z * d.z; if (f < 1e-6f) return 0;
        float t = (head.x * d.x + head.z * d.z) / f; if (t <= 0 || t >= best) return 0;
        float off = flat(o + d * t, p), y = o.y + d.y * t - p.y;
        if (y < 0 || y > h * .85f || off > (y > h * .5f ? .32f : .24f)) return 0;
        best = t; return y > h * .5f ? 2 : 3;
    }

    const char* surface(const Actor& a) const { char c = map.cellChar(a.body.pos); return a.body.pos.y > .4f ? "step_wood" : c == 'r' || c == 'P' ? "step_hard" : "step"; }
    // Nearest spot within a few metres that `threat` cannot see; false when there is none.
    bool cover(const Actor& a, V3 threat, V3& out) const {
        float best = 1e9f; int x = (int)std::floor(a.body.pos.x / Map::CELL), z = (int)std::floor(a.body.pos.z / Map::CELL);
        for (int j = z - 3; j <= z + 3; j++) for (int i = x - 3; i <= x + 3; i++) {
            if (!map.walkable(i, j)) continue;
            V3 c = Map::center(i, j); float d = flat(a.body.pos, c);
            if (d < best && !map.overlap(c, Move::STAND, Move::R) && !map.sight(c + V3{0, 1.6f, 0}, threat)) { best = d; out = c; }
        }
        return best < 1e9f;
    }
    void hear(Actor& a, V3 p) { float e = flat(a.body.pos, p) * .2f; a.heard = p + V3{(frand() - .5f) * e, 0, (frand() - .5f) * e}; a.heardT = 5;
        // every other soldier swings wide instead of walking straight at the noise
        V3 d = a.heard - a.body.pos, side = norm(V3{d.z, 0, -d.x}) * (a.id % 4 < 2 ? 8.f : -8.f); a.via = a.body.pos + d * .5f + side;
        a.flank = a.id % 2 && flat(a.body.pos, a.heard) > 12 && map.walkable((int)std::floor(a.via.x / Map::CELL), (int)std::floor(a.via.z / Map::CELL));
    }
    static bool inView(const Actor& a, V3 p) { return std::fabs(angdiff(std::atan2(-(p.x - a.body.pos.x), -(p.z - a.body.pos.z)), a.yaw)) < 1.05f; }

    void hurt(Actor& v, int amount, Actor& by, int weapon, bool head) {
        if (!v.alive || phase == DONE) return;
        v.hp -= amount;
        if (v.id == 0) { hurtT = 1; hurtAngle = angdiff(std::atan2(-(by.body.pos.x - v.body.pos.x), -(by.body.pos.z - v.body.pos.z)), v.yaw); audio.play("hurt"); }
        else if (v.bot && v.target < 0) hear(v, by.body.pos);
        if (v.hp > 0) return;
        v.hp = 0; v.alive = false; v.dead = 0; v.deaths++; v.scope = 0; v.out = 2.5f;
        if (by.team != v.team) { by.kills++; by.money = std::min(16000, by.money + (weapon >= 0 ? weapons()[weapon].kill : 300)); if (mode == DEATHMATCH) score[by.team]++; }
        feed.push_back({by.name, v.name, by.team, 5, weapon, head});
        if (feed.size() > 5) feed.erase(feed.begin());
        if (carrier == v.id) { carrier = -1; dropped = true; bombPos = v.body.pos; }
    }

    void startReload(Actor& a) {
        int s = a.ammoSlot(); const Weapon& w = weapons()[a.weapon()];
        if (s == 2 || a.reload > 0 || a.mag[s] >= w.mag || a.reserve[s] <= 0) return;
        a.reload = w.reload; a.scope = 0; if (a.id == 0) audio.play("reload", 1, nullptr, 1.4f / w.reload);
    }

    void fire(Actor& a) {
        int wi = a.weapon(), s = a.ammoSlot(); const Weapon& w = weapons()[wi];
        bool melee = w.kind == MELEE, mine = a.id == 0;
        if (a.cool > 0 || a.reload > 0 || !a.alive || phase == FREEZE) return;
        if (!melee && a.mag[s] <= 0) { startReload(a); if (mine) audio.play("dry"); a.cool = .2f; return; }
        a.cool = 60 / w.rpm; a.shotAnim = 1; if (mine) a.draw = 0;
        V3 from = a.eyePos();
        if (melee) audio.play("knife", 1, mine ? nullptr : &from);
        else {
            a.mag[s]--;
            std::string m = w.model;
            const char* snd = w.silenced ? "silenced" : m == "vk47" ? "ak" : m == "cr4" || m == "bullpup" ? "rifle" : m == "lr50" ? "sniper" : m == "shotgun" ? "shotgun" : m == "lmg" ? "lmg" : m == "smg" || m == "tk9" ? "smg" : m == "magnum" ? "magnum" : "pistol";
            audio.play(snd, mine ? .85f : 1, mine ? nullptr : &from);
            for (auto& o : actors) if (o.bot && o.alive && o.team != a.team && o.target < 0 && flat(o.body.pos, a.body.pos) < (w.silenced ? 10 : 30)) hear(o, a.body.pos);
        }
        float moving = std::hypot(a.body.vel.x, a.body.vel.z) / Move::RUN;
        float spread = w.kind == SNIPER && a.scope ? .001f : w.spread;
        if (!melee) spread += ((moving > .35f ? moving * .045f : 0) + (a.body.ground ? 0 : .09f)) * (w.pellets > 1 ? .3f : 1);
        if (a.body.height < 1.5f) spread *= .65f;   // crouching steadies the gun
        V2 k = a.kick(); bool anyHit = false, anyHead = false;
        for (int p = 0; p < w.pellets; p++) {
            V3 d = dirFrom(a.yaw + k.x, a.pitch + k.y), right = norm(cross(d, {0, 1, 0})), up = cross(right, d);
            float r = spread * std::sqrt(frand()), ang = frand() * TAU;
            d = norm(d + right * (std::cos(ang) * r) + up * (std::sin(ang) * r));
            float best; V3 n; bool wall = map.ray(from, d, melee ? 2.f : 120.f, &best, &n);
            Actor* victim = nullptr; int part = 0;
            for (auto& o : actors) if (o.alive && &o != &a && o.team != a.team) { int h = hitActor(o, from, d, best); if (h) { victim = &o; part = h; } }
            V3 end = from + d * best;
            if (victim) {
                if (part == 1 && !mine && set("bots") < 2) part = 2;   // Easy and Normal bots do not get headshots
                for (int i = 0; i < 6; i++) puff(end, jitter(2.2f), .5f, .02f, .02f, .09f, .3f, 1, 5);
                float dmg = w.damage * std::pow(w.pellets > 1 ? .9f : .985f, best / (w.pellets > 1 ? 2 : 10));
                if (part == 1) dmg *= melee ? 1.5f : 4; else if (part == 3) dmg *= .75f;
                if (victim->armor > 0 && part != 3 && !melee) { dmg *= w.pen; victim->armor = std::max(0, victim->armor - 9); }
                hurt(*victim, (int)std::lround(dmg), a, wi, part == 1); anyHit = true; anyHead |= part == 1;
            } else if (wall && !melee) {
                decals.push_back({end, n}); if (decals.size() > 120) decals.pop_front();
                for (int i = 0; i < 3; i++) puff(end, n * 1.5f + jitter(2), 1, .8f, .4f, .035f, .18f, 0, 6);
                puff(end, n * .5f, .72f, .66f, .54f, .16f, .6f, 1.4f);
            }
            if (!melee && (p == 0) && (!mine || a.mag[s] % 2 == 0)) tracers.push_back({from + d * 1.4f + V3{0, -.12f, 0}, end, .05f});
            if (mode == AIM && mine && !melee) { fired++; for (auto& b : balls) { V3 h = b - from; float t = dot(h, d); if (t > 0 && dot(h, h) - t * t < .08f) { hits++; audio.play("hit"); hitT = .18f; hitHead = false; placeBall(b); break; } } }
        }
        if (anyHit && mine) { hitT = .18f; hitHead = anyHead; audio.play(anyHead ? "head" : "hit"); }
        if (melee) return;
        a.recoil += 1; if (w.kind == SNIPER && !w.autom) a.scope = 0;
        if (!mine && !w.silenced) { V3 tip = from + dirFrom(a.yaw, a.pitch) * .8f + V3{0, -.15f, 0}; puff(tip, {}, 1, .75f, .3f, .45f, .05f); }
        if (mine && mode == PRACTICE) a.mag[s] = w.mag;
    }

    void endRound(int winner, const char* why) {
        if (phase != LIVE) return;
        phase = OVER; clock = 5; score[winner]++; int loser = other(winner); streak[winner] = 0; streak[loser]++;
        for (auto& a : actors) a.money = std::min(16000, a.money + (a.team == winner ? 3250 : 1400 + 500 * std::min(4, streak[loser] - 1)));
        message(std::string(sideName(winner)) + " WIN", why); audio.play(winner == me().team ? "win" : "lose");
    }
    bool canPlant(const Actor& a) const { return carrier == a.id && !planted && a.body.ground && map.siteAt(a.body.pos); }
    bool canDefuse(const Actor& a) const { return a.team == 2 && planted && a.body.ground && flat(a.body.pos, bombPos) < 1.8f; }
    float useBomb(Actor& a, bool held, float dt) {
        bool p = canPlant(a), d = canDefuse(a);
        if (!held || (!p && !d) || phase != LIVE) { a.use = 0; return 0; }
        if (a.use == 0) { V3 at = a.body.pos; audio.play("plant", 1, &at); }
        a.use += dt; a.body.vel.x = a.body.vel.z = 0;
        float need = p ? 3.2f : a.kit ? 5 : 10;
        if (a.use < need) return a.use / need;
        a.use = 0; a.money = std::min(16000, a.money + 300);
        if (p) { planted = true; bombPos = a.body.pos; bombT = 40; carrier = -1; if (mode == COMPETITIVE) clock = 40; message("BOMB PLANTED", std::string("Site ") + map.siteAt(a.body.pos)); for (auto& o : actors) o.route.clear(); }
        else if (mode == COMPETITIVE) endRound(2, "The bomb was defused"); else { planted = false; message("", "Bomb defused"); }
        return 0;
    }
    void updateBomb(float dt) {
        if (dropped) for (auto& a : actors) if (a.alive && a.team == 1 && flat(a.body.pos, bombPos) < 1.2f) { carrier = a.id; dropped = false; break; }
        if (!planted || phase != LIVE) return;
        bombT -= dt; beep -= dt;
        if (beep <= 0) { beep = std::max(.12f, bombT / 40); audio.play("beep", 1, &bombPos); }
        if (bombT > 0) return;
        for (int i = 0; i < 60; i++) puff(bombPos + V3{0, 1, 0}, jitter(10), 1, .45f + frand() * .3f, .1f, .8f, .5f, 2);
        audio.play("explode");
        if (mode == COMPETITIVE) endRound(1, "The bomb detonated"); else planted = false;
        for (auto& o : actors) if (o.alive && flat(o.body.pos, bombPos) < 14) { o.alive = false; o.hp = 0; o.dead = 0; o.deaths++; o.out = 2.5f; }
    }

    void bot(Actor& a, float dt) {
        static const float skill[4][4] = {{1.2f, .11f, 3, 2}, {.8f, .075f, 4.5f, 3}, {.45f, .045f, 7, 4}, {.28f, .025f, 10, 6}};   // reaction s, aim error, turn rate, burst
        int level = (int)set("bots"); const float* S = skill[level];
        a.think -= dt; a.heardT -= dt; a.duck -= dt;
        if (a.think <= 0) {
            a.think = .15f; int best = -1; float bd = 55;
            for (auto& o : actors) {
                if (!o.alive || o.team == a.team) continue;
                float d = flat(a.body.pos, o.body.pos);
                if (d < bd && (inView(a, o.body.pos) || d < 2 || a.target == o.id) && canSee(a, o)) { best = o.id; bd = d; }
                else if (a.target < 0 && a.heardT <= 0 && d < 12 && std::hypot(o.body.vel.x, o.body.vel.z) > 3.5f) hear(a, o.body.pos);   // running footsteps
            }
            if (best != a.target) {
                if (best < 0 && actors[a.target].alive) { a.heard = actors[a.target].body.pos; a.heardT = 5; }   // lost sight: go and check
                a.target = best; a.seen = 0;
                if (best >= 0) for (auto& o : actors) if (o.bot && o.alive && o.team == a.team && &o != &a && o.target < 0 && o.heardT <= 0 && flat(o.body.pos, a.body.pos) < 16) hear(o, actors[best].body.pos);
            }
        }
        V3 wish; bool jump = false, crouch = a.duck > 0; float wantYaw = a.yaw, wantPitch = 0;
        Actor* t = a.target >= 0 && actors[a.target].alive ? &actors[a.target] : nullptr;
        if (t) {
            a.seen += dt;
            float err = S[1] * std::max(.5f, 1.6f - a.seen * .5f), aimY = t->body.pos.y + t->body.height * (level >= 2 && a.seen > 1 ? .9f : .62f);
            wantYaw = std::atan2(-(t->body.pos.x - a.body.pos.x), -(t->body.pos.z - a.body.pos.z)) + std::sin(time * 5.3f + a.id * 7) * err;
            wantPitch = std::atan2(aimY - a.eyePos().y, flat(a.body.pos, t->body.pos)) + std::cos(time * 4.1f + a.id * 3) * err * .6f;
            if (a.seen > S[0] + (a.id % 5) * .04f && std::fabs(angdiff(wantYaw, a.yaw)) < .12f) {
                // short bursts with a counter-strafe pause, as a person would
                if (!weapons()[a.weapon()].autom || a.recoil < S[3]) fire(a);
            }
            if (level > 0) {
                // strafe between bursts, stop to shoot, sometimes drop into a crouch
                a.strafe -= dt;
                if (a.strafe <= 0) { a.strafe = .35f + frand() * .6f; if (frand() < .3f) a.duck = .4f + frand() * .7f; }
                if (a.recoil >= S[3] || a.cool < -.05f) { V3 r{std::cos(a.yaw), 0, -std::sin(a.yaw)}; wish = r * (std::sin(time * 2.6f + a.id) > 0 ? 1.f : -1.f); }
            }
        } else {
            V3 goal = a.post;
            if (a.heardT > 0 && !planted && carrier != a.id) { a.flank = a.flank && flat(a.body.pos, a.via) > 2; goal = a.flank ? a.via : a.heard; }
            else if (mode == DEATHMATCH) { if (a.route.empty()) a.post = map.randomCell(".ABr"); goal = a.post; }
            else if (a.team == 1 && a.lane && !planted && !dropped) { a.lane = flat(a.body.pos, a.via) > 3; goal = a.lane ? a.via : a.post; }
            else if (a.team == 1) goal = planted ? bombPos + V3{((a.id % 3) - 1) * 4.f, 0, (a.id % 2) * 8.f - 4} : dropped ? bombPos : a.post;
            else if (planted) goal = bombPos;
            if (a.route.empty() || flat(a.goal, goal) > 3) { a.goal = goal; a.route = map.path(a.body.pos, goal); }
            while (!a.route.empty() && flat(a.body.pos, a.route.front()) < .7f) a.route.erase(a.route.begin());
            if (!a.route.empty() && flat(a.body.pos, goal) > 1.3f) {
                wish = a.route.front() - a.body.pos; wish.y = 0; wantYaw = std::atan2(-wish.x, -wish.z);
                a.stuck = std::hypot(a.body.vel.x, a.body.vel.z) < 1 ? a.stuck + dt : 0;
                if (a.stuck > .4f) { jump = true; wish += V3{std::sin(time * 3 + a.id), 0, std::cos(time * 3 + a.id)} * 2; }
                if (a.stuck > 1.5f) { a.route.clear(); a.stuck = 0; }
            } else if (a.team == 2 && !planted) { wantYaw = PI + std::sin(time * .5f + a.id) * 1.3f; crouch = a.id % 3 == 0; }   // some hold an angle crouched
            else wantYaw += dt * .8f;
            const Weapon& w = weapons()[a.weapon()]; int s = a.ammoSlot();
            if (a.mag[s] < w.mag * .4f) startReload(a);
            if (s < 2 && a.mag[s] == 0 && a.reserve[s] == 0) a.slot = s == 0 ? 1 : 2;
        }
        V3 spot;
        if (t && level > 0 && (a.hp < 45 || a.reload > 0) && cover(a, t->eyePos(), spot)) {   // back off behind something, still facing the threat
            auto way = map.path(a.body.pos, spot); while (!way.empty() && flat(a.body.pos, way.front()) < .7f) way.erase(way.begin());
            wish = (way.empty() ? spot : way.front()) - a.body.pos; wish.y = 0; crouch = false;
        }
        float turn = std::min(1.f, S[2] * dt);
        a.yaw += angdiff(wantYaw, a.yaw) * turn; a.pitch += (wantPitch - a.pitch) * turn;
        bool busy = useBomb(a, (canPlant(a) && (!t || a.seen > 3)) || (canDefuse(a) && !t), dt) > 0;
        if (phase == FREEZE || busy) { wish = {}; jump = false; a.stuck = 0; }
        Move::step(a.body, wish, Move::RUN * weapons()[a.weapon()].speed * (.55f + level * .08f + (t || a.heardT > 0 || planted ? .08f : 0)), jump, crouch || busy, map, dt);
    }

    bool onTarget() {
        Actor& p = me(); V3 o = p.eyePos(), d = dirFrom(p.yaw, p.pitch); float best; map.ray(o, d, 80, &best);
        for (auto& a : actors) if (a.alive && a.team != p.team && hitActor(a, o, d, best)) return true;
        return false;
    }

    void player(Pad& pad, float dt) {
        Actor& a = me(); const Weapon& w = weapons()[a.weapon()];
        float sens = set("sens") * (a.scope ? set("zoom_sens") * (a.scope == 1 ? .45f : .2f) : 1);
        bool target = onTarget(); if (target && set("aim_assist") > 0) sens *= .6f;
        V2 look = pad.look; pad.look = {};
        a.yaw -= look.x * sens * .0042f; a.pitch = clampf(a.pitch - look.y * sens * .0042f * (set("invert_y") > 0 ? -1 : 1), -1.45f, 1.45f);
        while (!pad.events.empty()) {
            std::string e = pad.events.front(); pad.events.pop_front();
            if (e == "reload") startReload(a);
            else if (e == "scope" && w.zoom && a.reload <= 0) a.scope = (a.scope + 1) % (w.zoom + 1);
            else if (e == "switch") { int n = a.slot; do n = (n + 1) % 3; while (n == 0 && a.primary < 0); equip(a, n); }
            else if (e.rfind("slot", 0) == 0) equip(a, e[4] - '0');
            else if (e == "smoke") throwSmoke(a);
        }
        if (set("aim_assist") > 0 && (pad.fire || look.x || look.y)) for (auto& o : actors) {
            if (!o.alive || o.team == a.team || !canSee(a, o)) continue;
            V3 d = o.body.pos + V3{0, o.body.height * .68f, 0} - a.eyePos();
            float dy = angdiff(std::atan2(-d.x, -d.z), a.yaw), dp = std::atan2(d.y, std::hypot(d.x, d.z)) - a.pitch, k = std::min(1.f, dt * 5);
            if (std::hypot(dy, dp) < .14f) { a.yaw += dy * k; a.pitch += dp * k; break; }
        }
        V3 fwd = dirFrom(a.yaw, 0), right{std::cos(a.yaw), 0, -std::sin(a.yaw)};
        float strafe = pad.move.x, ahead = pad.move.y;
        if (!a.body.ground && pad.jump && set("auto_hop") > 0 && std::fabs(look.x) > .5f && std::fabs(strafe) < .3f) { strafe = look.x > 0 ? 1.f : -1.f; ahead = 0; }
        V3 wish = right * strafe + fwd * ahead; bool jump = pad.jump;
        if (phase == FREEZE || mode == AIM) { wish = {}; jump = false; }
        float speed = Move::RUN * weapons()[a.weapon()].speed * (pad.crouch ? .36f : 1) * (a.scope ? .5f : 1);
        bool jumped; float landed = Move::step(a.body, wish, speed, jump, pad.crouch, map, dt, &jumped);
        if (jumped) audio.play(surface(a), .8f, nullptr, 1.3f);
        if (landed > 3) audio.play("land", std::min(1.f, landed / 8));
        float v = std::hypot(a.body.vel.x, a.body.vel.z);
        progress = useBomb(a, pad.use, dt);
        const Weapon& now = weapons()[a.weapon()];
        bool autof = set("auto_fire") > 0 && target && now.kind != MELEE, pressed = pad.pressed; pad.pressed = false;
        if (progress == 0 && (pad.fire || pressed || autof) && (now.autom || pressed || autof)) fire(a);
    }

    void respawn(Actor& a) {
        V3 p = a.dummy ? map.randomCell(".AB") : spawnPoint(a.team, 0);
        float far = -1;
        if (!a.dummy) for (int k = 0; k < 5; k++) { float near = 99; for (auto& o : actors) if (o.alive && o.team != a.team) near = std::min(near, flat(o.body.pos, spawnPoint(a.team, k))); if (near > far) { far = near; p = spawnPoint(a.team, k); } }
        for (int s = 0; s < 2; s++) { int w = s == 0 ? a.primary : a.secondary; if (w >= 0) { a.mag[s] = weapons()[w].mag; a.reserve[s] = weapons()[w].reserve; } }
        spawn(a, p); if (!a.dummy) a.armor = 100;
    }

    void separate() {   // bodies are solid: overlapping soldiers slide apart, never into a wall
        for (auto& a : actors) for (auto& b : actors) {
            if (a.id >= b.id || !a.alive || !b.alive || std::fabs(a.body.pos.y - b.body.pos.y) > 1) continue;
            float d = flat(a.body.pos, b.body.pos); if (d >= 2 * Move::R) continue;
            V3 n = d > 1e-3f ? (b.body.pos - a.body.pos) * (1 / d) : V3{1, 0, 0}; n.y = 0;
            float push = (2 * Move::R - d) / 2;
            for (auto [who, s] : {std::pair<Actor*, float>{&a, -push}, {&b, push}}) {
                V3 p = who->body.pos + n * s; if (!map.overlap(p, who->body.height, Move::R)) who->body.pos = p;
            }
        }
    }

    void step(float dt, Pad& pad) {
        time += dt; titleT -= dt; hitT -= dt; hurtT -= dt;
        for (auto& f : feed) f.t -= dt;
        while (!feed.empty() && feed.front().t <= 0) feed.erase(feed.begin());
        for (auto& p : particles) { p.t -= dt; p.v.y -= p.gravity * dt; p.p += p.v * dt; p.size *= 1 + p.grow * dt; }
        particles.erase(std::remove_if(particles.begin(), particles.end(), [](const Particle& p) { return p.t <= 0; }), particles.end());
        for (auto& t : tracers) t.t -= dt;
        for (auto& s : smokes) {
            s.t += dt;
            if (s.t >= 1.4f) { if (s.t - dt < 1.4f) audio.play("step", 1, &s.p, .35f); continue; }   // burst: stays where it is
            s.v.y -= 14 * dt; float l = len(s.v) * dt, hit; V3 n;
            if (l > 1e-4f && map.ray(s.p, norm(s.v), l + .1f, &hit, &n)) { s.v = (s.v - n * (2 * dot(s.v, n))) * .35f; } else s.p += s.v * dt;
        }
        smokes.erase(std::remove_if(smokes.begin(), smokes.end(), [](const Smoke& s) { return s.t > 17; }), smokes.end());
        tracers.erase(std::remove_if(tracers.begin(), tracers.end(), [](const Tracer& t) { return t.t <= 0; }), tracers.end());
        if (phase == DONE) return;
        clock -= dt; intro -= dt;
        if (mode == COMPETITIVE) {
            if (phase == FREEZE && clock <= 0) { phase = LIVE; clock = 115; audio.play("go"); message("", "GO GO GO"); }
            else if (phase == OVER && clock <= 0) {
                int R = (int)set("rounds"), a = score[me().team], b = score[other(me().team)];
                if (a >= R || b >= R || round >= R * 2 - 2) { phase = DONE; message(a == b ? "DRAW" : a > b ? "VICTORY" : "DEFEAT", std::to_string(a) + " : " + std::to_string(b)); return; }
                startRound();
            }
        } else if (mode != PRACTICE && clock <= 0) {
            phase = DONE;
            message(mode == AIM ? "SCORE " + std::to_string(fired ? hits * 100 * hits / std::max(hits, fired) : 0) : "TIME", mode == AIM ? std::to_string(hits) + " hits from " + std::to_string(fired) + " shots" : "Kills " + std::to_string(me().kills) + "  Deaths " + std::to_string(me().deaths));
            return;
        }
        for (auto& a : actors) {
            if (!a.alive) { a.dead += dt; if ((mode == DEATHMATCH || mode == PRACTICE) && (a.out -= dt) <= 0) respawn(a); continue; }
            const Weapon& w = weapons()[a.weapon()];
            a.cool -= dt; a.draw = std::max(0.f, a.draw - dt); a.shotAnim = std::max(0.f, a.shotAnim - dt * 8);
            if (a.cool < -.06f) a.recoil = std::max(0.f, a.recoil - dt * (10 + a.recoil * 5));   // the aim settles back after firing stops
            if (a.reload > 0 && (a.reload -= dt) <= 0) { int s = a.ammoSlot(); if (s < 2) { int n = std::min(w.mag - a.mag[s], a.reserve[s]); a.mag[s] += n; a.reserve[s] -= n; } }
            a.phase += std::hypot(a.body.vel.x, a.body.vel.z) * dt * 2.3f;
            if (a.id == 0) player(pad, dt); else if (a.bot) bot(a, dt);
            float v = std::hypot(a.body.vel.x, a.body.vel.z);   // walking or crouching is silent for everyone
            if (a.body.ground && v > 2.5f && (a.stride += v * dt) > 1.9f) { a.stride = 0; audio.play(surface(a), a.id == 0 ? .55f : .8f, a.id == 0 ? nullptr : &a.body.pos); }
        }
        separate();
        updateBomb(dt);
        if (mode == COMPETITIVE && phase == LIVE) {
            bool t = false, ct = false; for (auto& a : actors) if (a.alive) (a.team == 1 ? t : ct) = true;
            if (!ct) endRound(1, "Enemy team eliminated"); else if (planted) {} else if (!t) endRound(2, "Enemy team eliminated"); else if (clock <= 0) endRound(2, "Time ran out");
        }
        const V3 e = me().eyePos(); audio.ear = e; audio.earYaw = me().yaw;
        // echo: more under a roof or between close walls, less in the open
        float open = 0; for (int k = 0; k < 8; k++) { float d; map.ray(e, {std::cos(k * TAU / 8), 0, std::sin(k * TAU / 8)}, 30, &d); open += d / 30 / 8; }
        bool roof = map.ray(e, {0, 1, 0}, 6);
        audio.wet += ((roof ? .75f : clampf(.5f - open * .6f, .08f, .5f)) * set("reverb") - audio.wet) * std::min(1.f, dt * 4);
    }
};
