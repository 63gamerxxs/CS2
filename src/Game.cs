// Match flow, combat, grenades, bomb, the four game modes and the first-person viewmodel.
using System;
using System.Collections.Generic;
using System.Linq;
using Godot;
namespace Breachpoint;

public enum Mode { Competitive, Deathmatch, Practice, Aim }
public enum AimDrill { Flick, Tracking, Reaction }
public enum Phase { Freeze, Live, Over, Done }

public sealed class Actor
{
    public int Id; public string Name; public bool Bot, Dummy, Alive, Kit; public string Team;
    public readonly Body Body = new();
    public float Yaw, Pitch, PunchP, PunchY, Cool, Reload, Draw, Blind, ShotAnim, Phase, Dead, Using, Burn;
    public int Hp, Armor, Money, Kills, Deaths, Shots, Slot, Scope;
    public string Primary, Secondary = "p9";
    public readonly Dictionary<string, int> Nades = new() { ["he"] = 0, ["flash"] = 0, ["smoke"] = 0, ["fire"] = 0 };
    public readonly Dictionary<string, (int mag, int reserve)> Ammo = new();
    public string Current => Slot == 0 && Primary != null ? Primary : Slot == 2 ? "knife" : Secondary;
    public Vector3 Eye => Body.Pos + Vector3.Up * Body.Height * .9f;
    public Soldier Model;
    // bot brain
    public Actor Target; public float Seen, Think, Stuck, HeardT, Out; public Vector3 Heard, Post, Goal; public List<Vector3> Route = new();
}

public partial class Game : Node3D
{
    public readonly Mode Mode; public readonly MapDef Map; public readonly AimDrill Drill; readonly string side;
    public Hud Hud; public Action Quit;
    public readonly List<Actor> Actors = new();
    public Actor Player => Actors[0];
    public Phase Phase { get; private set; }
    public float Clock, Time, Progress;
    public readonly Dictionary<string, int> Score = new() { ["T"] = 0, ["CT"] = 0 };
    readonly Dictionary<string, int> streak = new() { ["T"] = 0, ["CT"] = 0 };
    int round;
    // bomb
    public Actor Carrier; public Vector3? Dropped, Planted; public float BombT; float beep; string plantedSite, targetSite = "A";
    // aim trainer
    public int Hits, Fired; public float ReactSum; float reactWait, reactShown;
    sealed class Ball { public MeshInstance3D Node; public Vector3 Home; public float Phase; }
    readonly List<Ball> targets = new();
    public float AimScore => Drill == AimDrill.Flick ? Hits * 100 * (Fired > 0 ? (float)Hits / Math.Max(Hits, Fired) : 0)
        : Drill == AimDrill.Tracking ? trackOn * 100 : Hits > 0 ? MathF.Max(0, 1000 - ReactSum / Hits * 1000) * Hits / 10 : 0;
    float trackOn;

    World world; Fx fx; public Audio Audio; Camera3D cam; Godot.Environment env;
    sealed class Nade { public string Type; public Actor Owner; public Vector3 Pos, Vel; public float T; public MeshInstance3D Node; }
    readonly List<Nade> nades = new();
    public readonly List<(Vector3 pos, float t)> Smokes = new();
    readonly List<(Vector3 pos, float t, Actor owner, float tick)> fires = new();
    Node3D bombNode;
    // viewmodel
    SubViewport viewVp; Camera3D viewCam; DirectionalLight3D viewSun; OmniLight3D muzzle;
    readonly Dictionary<string, ViewModel> views = new(); ViewModel view; string viewId;
    float kick, swing, inspect, throwing, bob, stepDist; Vector2 sway;
    readonly Dictionary<string, SubViewport> impostors = new();
    static readonly string[] Names = { "Vega", "Rook", "Mako", "Juno", "Flint", "Sable", "Orin", "Dax", "Nyx" };
    public static string SideName(string t) => t == "T" ? "Attackers" : "Defenders";

    public Game(Mode mode, MapDef map, string side, AimDrill drill = AimDrill.Flick)
    { Mode = mode; Map = mode == Mode.Aim ? Maps.All[^1] : map; this.side = side; Drill = drill; }

    static float AngleDiff(float a, float b) => MathF.Atan2(MathF.Sin(a - b), MathF.Cos(a - b));
    public static Vector3 Dir(float yaw, float pitch) => new(-MathF.Sin(yaw) * MathF.Cos(pitch), MathF.Sin(pitch), -MathF.Cos(yaw) * MathF.Cos(pitch));
    static float Flat(Vector3 a, Vector3 b) => new Vector2(a.X - b.X, a.Z - b.Z).Length();
    static float YawTo(Vector3 from, Vector3 to) => MathF.Atan2(-(to.X - from.X), -(to.Z - from.Z));
    static float Rand() => GD.Randf();
    static T Pick<T>(IReadOnlyList<T> l) => l[(int)(GD.Randi() % (uint)l.Count)];

    public override void _Ready()
    {
        world = new World(); AddChild(world); world.Build(Map);
        env = Skies.Make(Map.Theme); AddChild(new WorldEnvironment { Environment = env });
        var sun = new DirectionalLight3D { LightColor = Map.Theme.Sun.Clamp(), LightEnergy = .9f };
        AddChild(sun); sun.LookAtFromPosition(Map.Theme.SunDir.Normalized() * 10, Vector3.Zero, Vector3.Up);
        fx = new Fx(); AddChild(fx);
        Audio = new Audio(); AddChild(Audio);
        cam = new Camera3D { Near = .05f, Far = 300 }; AddChild(cam); cam.MakeCurrent();
        foreach (var team in new[] { "T", "CT" })
            impostors[team] = Models.Impostor(this, () => Models.MakeSoldier(team, null).Root, 1.6f, 2, 8, 128);
        bombNode = new Builder().Box("tan", .34f, .1f, .24f, 0, 0, 0).Box("black", .16f, .02f, .1f, -.04f, .06f, 0).Ball("red", .025f, new(.1f, .07f, 0)).Build();
        bombNode.Visible = false; AddChild(bombNode);
        BuildViewport();

        int count = Mode == Mode.Aim ? 1 : Mode == Mode.Practice ? 6 : 10;
        for (int i = 0; i < count; i++)
        {
            var a = new Actor { Id = i, Name = i == 0 ? "You" : Mode == Mode.Practice ? $"Dummy {i}" : Names[i - 1], Bot = i > 0 && Mode != Mode.Practice, Dummy = i > 0 && Mode == Mode.Practice };
            a.Team = i < 5 && Mode != Mode.Practice || i == 0 ? side : side == "T" ? "CT" : "T";
            a.Money = Rules.StartMoney;
            Actors.Add(a);
        }
        if (Mode == Mode.Competitive) StartRound(); else StartFree();
    }

    void BuildViewport()
    {
        var layer = new CanvasLayer { Layer = 0 }; AddChild(layer);
        var holder = new SubViewportContainer { Stretch = true, MouseFilter = Control.MouseFilterEnum.Ignore };
        layer.AddChild(holder); holder.SetAnchorsAndOffsetsPreset(Control.LayoutPreset.FullRect);
        viewVp = new SubViewport { OwnWorld3D = true, TransparentBg = true, HandleInputLocally = false }; holder.AddChild(viewVp);
        viewCam = new Camera3D { Near = .02f, Far = 10 }; viewVp.AddChild(viewCam);
        viewSun = new DirectionalLight3D { Rotation = new(-.9f, .5f, 0), LightColor = Map.Theme.Sun.Clamp() }; viewVp.AddChild(viewSun);
        muzzle = new OmniLight3D { Position = new(.15f, -.1f, -1), LightColor = new(1, .7f, .35f), LightEnergy = 0, OmniRange = 2 }; viewVp.AddChild(muzzle);
        viewVp.AddChild(new WorldEnvironment { Environment = new Godot.Environment { BackgroundMode = Godot.Environment.BGMode.ClearColor, AmbientLightSource = Godot.Environment.AmbientSource.Color, AmbientLightColor = new(.62f, .66f, .76f), ReflectedLightSource = Godot.Environment.ReflectionSource.Disabled } });
    }

    // ---- actors ---------------------------------------------------------------
    void Loadout(Actor a)
    {
        a.Primary = null; a.Secondary = "p9"; a.Armor = 0; a.Kit = false;
        foreach (var k in a.Nades.Keys.ToArray()) a.Nades[k] = 0;
        a.Ammo.Clear(); Refill(a, "p9");
    }
    static void Refill(Actor a, string id) { var w = Rules.Weapons[id]; a.Ammo[id] = (w.Mag, w.Reserve); }

    void Spawn(Actor a, Vector3 pos)
    {
        a.Body.Pos = pos; a.Body.Vel = Vector3.Zero; a.Body.Ground = true; a.Body.Height = Movement.Stand;
        a.Hp = 100; a.Alive = true; a.Pitch = 0; a.Yaw = a.Team == "T" ? 0 : MathF.PI;
        a.Cool = a.Reload = a.PunchP = a.PunchY = a.Blind = a.Dead = a.ShotAnim = a.Phase = a.Seen = a.Using = a.Stuck = a.HeardT = a.Burn = 0;
        a.Shots = a.Scope = 0; a.Target = null; a.Route.Clear(); a.Think = Rand() * .2f;
        a.Slot = a.Primary != null ? 0 : 1; a.Draw = .45f;
        if (a.Id == 0) return;
        a.Model?.Root.QueueFree();
        a.Model = Models.MakeSoldier(a.Team, impostors[a.Team].GetTexture());
        a.Model.Blob = new MeshInstance3D { Mesh = new QuadMesh { Size = new(.8f, .8f), Orientation = PlaneMesh.OrientationEnum.Y, Material = new StandardMaterial3D { AlbedoTexture = Textures.Soft(), AlbedoColor = new(0, 0, 0, .45f), Transparency = BaseMaterial3D.TransparencyEnum.Alpha, ShadingMode = BaseMaterial3D.ShadingModeEnum.Unshaded } }, Position = new(0, .02f, 0) };
        a.Model.Root.AddChild(a.Model.Blob); AddChild(a.Model.Root);
    }
    Vector3 SpawnPoint(string team, int k) { var c = Maps.Spawns[team == "T" ? 0 : 1][k % 5]; return MapDef.Center(c.X, c.Y); }

    public void Equip(Actor a, int slot)
    {
        if (slot == 0 && a.Primary == null) return;
        a.Slot = slot; a.Reload = 0; a.Draw = .45f; a.Scope = 0; a.Cool = .45f;
        if (a.Id == 0) { ShowView(); Audio.Play("draw", .5f); }
    }

    void ShowView()
    {
        var key = $"{Player.Current}:{Player.Team}";
        if (!views.TryGetValue(key, out var v)) { views[key] = v = Models.View(Rules.Weapons[Player.Current], Player.Team); viewVp.AddChild(v.Root); }
        if (view != null) view.Root.Visible = false;
        view = v; view.Root.Visible = true; viewId = key; kick = swing = inspect = 0;
    }

    // ---- modes ----------------------------------------------------------------
    void StartRound()
    {
        round++;
        int rounds = Settings.I("rounds");
        if (round == rounds)
        {
            foreach (var a in Actors) { a.Team = a.Team == "T" ? "CT" : "T"; a.Money = Rules.StartMoney; a.Alive = false; }
            (Score["T"], Score["CT"]) = (Score["CT"], Score["T"]); streak["T"] = streak["CT"] = 0;
            Hud.Message("HALF TIME", "Switching sides");
        }
        ClearWorld();
        Phase = Phase.Freeze; Clock = Rules.Freeze;
        targetSite = Rand() < .5f ? "A" : "B";
        var index = new Dictionary<string, int> { ["T"] = 0, ["CT"] = 0 };
        foreach (var a in Actors)
        {
            if (!a.Alive) Loadout(a); // the dead lose their gear
            Spawn(a, SpawnPoint(a.Team, index[a.Team]++));
            foreach (var id in new[] { a.Primary, a.Secondary }) if (id != null) Refill(a, id);
            if (a.Bot) BotBuy(a);
        }
        int n = 0;
        foreach (var a in Actors.Where(a => a.Bot))
        {
            char site = (a.Team == "CT" ? (n++ % 2 == 0 ? "B" : "A") : targetSite)[0];
            a.Post = Pick(Map.Cells(c => c == site));
        }
        ShowView();
        Carrier = Pick(Actors.Where(a => a.Team == "T").ToList()); Dropped = Planted = null; beep = 0;
        Hud.Message($"ROUND {round}", SideName(Player.Team) + (Carrier == Player ? " · you carry the bomb" : ""));
        Hud.OpenBuy();
    }

    void StartFree()
    {
        Phase = Phase.Live;
        Clock = Mode == Mode.Deathmatch ? 300 : Mode == Mode.Aim ? 60 : 0;
        var index = new Dictionary<string, int> { ["T"] = 0, ["CT"] = 0 };
        foreach (var a in Actors)
        {
            Loadout(a);
            if (a.Bot || a.Id == 0)
            {
                var pick = a.Bot ? (a.Team == "T" ? "vk47" : "cr4") : Settings.Loadout("primary", "vk47");
                a.Primary = pick; Refill(a, pick); a.Armor = 100;
                if (a.Id == 0) { a.Secondary = Settings.Loadout("secondary", "p9"); Refill(a, a.Secondary); foreach (var k in a.Nades.Keys.ToArray()) a.Nades[k] = 1; }
            }
            var pos = a.Dummy ? Pick(Map.Cells(c => c is '.' or 'A' or 'B')) : SpawnPoint(a.Team, index[a.Team]++);
            Spawn(a, pos);
        }
        Carrier = Mode == Mode.Practice && Player.Team == "T" ? Player : null;
        if (Mode == Mode.Practice) { Player.Money = Rules.MaxMoney; Hud.Message("PRACTICE", "Just you: unlimited money, ammo and grenades. Open BUY any time."); }
        if (Mode == Mode.Deathmatch) Hud.Message("DEATHMATCH", "Most kills in 5 minutes. Instant respawn.");
        if (Mode == Mode.Aim) StartAim();
        ShowView();
    }

    void StartAim()
    {
        Player.Body.Pos = MapDef.Center(16, 24); Player.Yaw = 0;
        var mesh = new SphereMesh { Radius = .28f, Height = .56f, Material = new StandardMaterial3D { AlbedoColor = new(1, .35f, .1f), ShadingMode = BaseMaterial3D.ShadingModeEnum.Unshaded } };
        for (int i = 0; i < (Drill == AimDrill.Flick ? 3 : 1); i++)
        {
            var b = new Ball { Node = new MeshInstance3D { Mesh = mesh } }; AddChild(b.Node); targets.Add(b); Place(b);
        }
        if (Drill == AimDrill.Reaction) { targets[0].Node.Visible = false; reactWait = 1.5f; }
        Hud.Message(Drill.ToString().ToUpper(), Drill == AimDrill.Flick ? "Shoot the targets. Accuracy counts." : Drill == AimDrill.Tracking ? "Keep the crosshair on the moving target." : "Shoot the target the moment it appears.");
    }
    void Place(Ball b)
    {
        var p = Player.Body.Pos;
        b.Home = new(p.X + (Rand() - .5f) * 12, 1 + Rand() * 2.4f, p.Z - 11 - Rand() * 5); b.Node.Position = b.Home; b.Phase = Rand() * 6;
    }
    // Distance along the ray to a target sphere, or -1.
    static float HitBall(Vector3 o, Vector3 d, Vector3 c) { var h = c - o; float t = h.Dot(d); return t > 0 && h.LengthSquared() - t * t < .08f ? t : -1; }

    void UpdateAim(float dt)
    {
        var o = Player.Eye; var d = Dir(Player.Yaw + Player.PunchY, Player.Pitch + Player.PunchP);
        if (Drill == AimDrill.Tracking)
        {
            var b = targets[0]; b.Phase += dt;
            b.Node.Position = b.Home with { X = Player.Body.Pos.X + MathF.Sin(b.Phase * 1.1f) * 5 + MathF.Sin(b.Phase * 2.7f) * 1.2f, Y = 1.7f + MathF.Sin(b.Phase * 1.7f) * .5f };
            if (HitBall(o, d, b.Node.Position) > 0) trackOn += dt;
        }
        else if (Drill == AimDrill.Reaction)
        {
            if (targets[0].Node.Visible) reactShown += dt;
            else if ((reactWait -= dt) <= 0) { Place(targets[0]); targets[0].Node.Visible = true; reactShown = 0; }
        }
    }
    public float TrackPercent => Time > 0 ? trackOn / Time * 100 : 0;

    // ---- economy --------------------------------------------------------------
    public bool CanBuy => Player.Alive && Mode != Mode.Aim && (Mode != Mode.Competitive || Phase == Phase.Freeze || Phase == Phase.Live && Clock > Rules.Round - 15 && Planted == null);
    public bool FreeBuy => Mode is Mode.Deathmatch or Mode.Practice;

    public bool Buy(Actor a, string id)
    {
        if (a.Id == 0 && !CanBuy) return false;
        bool free = a.Id == 0 && FreeBuy;
        if (Rules.Weapons.TryGetValue(id, out var w))
        {
            if (!free && (w.Price > a.Money || w.Side != null && w.Side != a.Team)) return false;
            if (w.Slot == 1) a.Secondary = id; else a.Primary = id;
            Refill(a, id);
            if (!free) a.Money -= w.Price;
            Equip(a, w.Slot);
        }
        else
        {
            var g = Rules.Gear.First(x => x.Id == id);
            if (!free && (g.Price > a.Money || g.Side != null && g.Side != a.Team)) return false;
            if (id == "armor") { if (a.Armor >= 100) return false; a.Armor = 100; }
            else if (id == "kit") { if (a.Kit) return false; a.Kit = true; }
            else { if (a.Nades[id] >= g.Max) return false; a.Nades[id]++; }
            if (!free) a.Money -= g.Price;
        }
        if (a.Id == 0) Audio.Play("buy");
        return true;
    }
    void BotBuy(Actor a)
    {
        var rifle = a.Team == "T" ? "vk47" : "cr4";
        if (a.Primary == null)
        {
            if (a.Money >= 5750 && Rand() < .2f) Buy(a, "lr50");
            else if (a.Money >= Rules.Weapons[rifle].Price + 650) Buy(a, rifle);
            else if (a.Money >= 2000 && Rand() < .6f) Buy(a, Pick(new[] { "smg", "mac", "shotgun", "ump", "sr7" }.Where(i => Rules.Weapons[i].Price <= a.Money).DefaultIfEmpty("smg").ToList()));
        }
        if (a.Money >= 1000 && a.Armor < 100) Buy(a, "armor");
        if (a.Team == "CT" && a.Money > 1500) Buy(a, "kit");
        if (a.Money > 1200 && Rand() < .4f) Buy(a, Pick(new[] { "he", "flash", "smoke", "fire" }));
        a.Slot = a.Primary != null ? 0 : 1;
    }

    // ---- combat ---------------------------------------------------------------
    bool Smoked(Vector3 a, Vector3 b)
    {
        var v = b - a; float len2 = MathF.Max(.001f, v.LengthSquared());
        return Smokes.Any(s => (a + v * Math.Clamp((s.pos - a).Dot(v) / len2, 0, 1)).DistanceTo(s.pos) < 2.4f);
    }
    public bool CanSee(Actor a, Actor b) => Map.Sight(a.Eye, b.Eye) && !Smoked(a.Eye, b.Eye);

    // Ray against a head sphere, then body and leg cylinders.
    static (float dist, string part)? HitActor(Actor a, Vector3 o, Vector3 d, float max)
    {
        float h = a.Body.Height; var p = a.Body.Pos;
        var head = new Vector3(p.X, p.Y + h * .91f, p.Z) - o; float th = head.Dot(d);
        if (th > 0 && th < max && head.LengthSquared() - th * th < .0256f) return (th, "head");
        float flat = d.X * d.X + d.Z * d.Z;
        if (flat < 1e-6f) return null;
        float t = (head.X * d.X + head.Z * d.Z) / flat;
        if (t <= 0 || t >= max) return null;
        float off = Flat(o + d * t, p), y = o.Y + d.Y * t - p.Y;
        if (y < 0 || y > h * .85f || off > (y > h * .5f ? .32f : .24f)) return null;
        return (t, y > h * .5f ? "body" : "legs");
    }

    public void Hurt(Actor victim, int amount, Actor attacker, string weapon, string part)
    {
        if (!victim.Alive || Phase == Phase.Done) return;
        victim.Hp -= amount;
        if (victim.Id == 0)
        {
            Hud.Damage(AngleDiff(YawTo(victim.Body.Pos, attacker.Body.Pos), victim.Yaw));
            Audio.Play("hurt"); victim.PunchP += .02f;
        }
        else if (victim.Bot && victim.Target == null) { victim.Heard = attacker.Body.Pos; victim.HeardT = 3; }
        if (victim.Hp > 0) return;
        victim.Hp = 0; victim.Alive = false; victim.Dead = 0; victim.Deaths++; victim.Scope = 0; victim.Out = 2.5f;
        var w = Rules.Weapons.GetValueOrDefault(weapon);
        if (attacker.Team != victim.Team)
        {
            attacker.Kills++;
            attacker.Money = Rules.ClampMoney(attacker.Money + (w?.Kill ?? 300));
            if (Mode == Mode.Deathmatch) Score[attacker.Team]++;
        }
        Hud.Feed(attacker.Name, victim.Name, w?.Name ?? "Grenade", part == "head", attacker.Team);
        if (Carrier == victim) { Carrier = null; Dropped = victim.Body.Pos; }
    }

    public void Fire(Actor a)
    {
        var id = a.Current; var w = Rules.Weapons[id]; var (mag, reserve) = a.Ammo.GetValueOrDefault(id);
        bool melee = w.Kind == Kind.Melee, mine = a.Id == 0;
        if (a.Cool > 0 || a.Reload > 0 || !a.Alive || Phase == Phase.Freeze) return;
        if (!melee && mag <= 0) { StartReload(a); if (mine) Audio.Play("dry"); a.Cool = .2f; return; }
        a.Cool = 60 / w.Rpm; a.ShotAnim = 1;
        var from = a.Eye;
        if (melee) { Audio.Play("knife", 1, mine ? null : from); if (mine) swing = 1; }
        else
        {
            a.Ammo[id] = (--mag, reserve);
            var sound = w.Silenced ? "silenced" : w.Model switch { "vk47" => "ak", "cr4" or "bullpup" => "rifle", "lr50" => "sniper", "shotgun" => "shotgun", "lmg" => "lmg", "smg" => "smg", "magnum" => "magnum", "tk9" => "smg", _ => "pistol" };
            Audio.Play(sound, mine ? .8f : 1, mine ? null : from);
            foreach (var o in Actors) if (o.Bot && o.Alive && o.Team != a.Team && o.Target == null && Flat(o.Body.Pos, a.Body.Pos) < (w.Silenced ? 10 : 28)) { o.Heard = a.Body.Pos; o.HeardT = 3; }
        }
        float moving = new Vector2(a.Body.Vel.X, a.Body.Vel.Z).Length() / Movement.Run;
        float spread = w.Kind == Kind.Sniper && a.Scope > 0 ? .001f : w.Spread;
        if (!melee) spread += ((moving > .35f ? moving * .04f : 0) + (a.Body.Ground ? 0 : .09f)) * (w.Pellets > 1 ? .3f : 1);
        bool hitSomeone = false, headshot = false;
        for (int p = 0; p < w.Pellets; p++)
        {
            var dir = Dir(a.Yaw + a.PunchY, a.Pitch + a.PunchP);
            float s = spread * (a.Body.Height < Movement.Stand ? .65f : 1) * MathF.Sqrt(Rand()), ang = Rand() * MathF.Tau;
            var right = dir.Cross(Vector3.Up).Normalized(); var up = right.Cross(dir);
            dir = (dir + right * MathF.Cos(ang) * s + up * MathF.Sin(ang) * s).Normalized();
            float max = melee ? 2 : 120;
            bool wall = Map.Raycast(from, dir, max, out float best, out var normal);
            Actor victim = null; string part = null;
            foreach (var o in Actors)
                if (o.Alive && o != a && o.Team != a.Team && HitActor(o, from, dir, best) is { } h) { best = h.dist; victim = o; part = h.part; }
            var end = from + dir * best;
            if (victim != null)
            {
                fx.Blood(end);
                Hurt(victim, Rules.Damage(w, best, part, victim.Armor > 0), a, id, part);
                if (victim.Armor > 0) victim.Armor = Math.Max(0, victim.Armor - 9);
                hitSomeone = true; headshot |= part == "head";
            }
            else if (wall && !melee) fx.Impact(end, normal);
            if (!melee && (mine ? mag % 2 == 0 : p == 0)) fx.Tracer(from + dir * 1.2f + Vector3.Down * .12f, end);
            if (Mode == Mode.Aim && mine && !melee) AimShot(from, dir);
        }
        if (hitSomeone && mine) { Hud.HitMarker(headshot); Audio.Play(headshot ? "head" : "hit"); }
        if (melee) return;
        int n = a.Shots++;
        // Learnable spray pattern: climbs first, then sweeps side to side.
        a.PunchP = MathF.Min(.22f, a.PunchP + w.Recoil * (n < 9 ? 1 : .25f));
        a.PunchY += w.Recoil * MathF.Sin(n * .45f) * (n < 4 ? .2f : .8f);
        var side3 = new Vector3(MathF.Cos(a.Yaw), 0, -MathF.Sin(a.Yaw));
        var tip = from + Dir(a.Yaw, a.Pitch) * .7f + side3 * .16f + Vector3.Down * .14f;
        if (mine) { kick = MathF.Min(1.6f, kick + 1); muzzle.LightEnergy = w.Silenced ? .5f : 3; if (w.Kind == Kind.Sniper && w.Id != "dsr") a.Scope = 0; inspect = 0; }
        else { if (!w.Silenced) fx.Flash(tip, .5f); }
        fx.Casing(tip, side3);
        if (mine && Mode == Mode.Practice) a.Ammo[id] = (w.Mag, w.Reserve);
    }

    void AimShot(Vector3 o, Vector3 d)
    {
        Fired++;
        foreach (var b in targets)
        {
            if (!b.Node.Visible || HitBall(o, d, b.Node.Position) < 0) continue;
            Hits++; Audio.Play("hit"); Hud.HitMarker(false);
            if (Drill == AimDrill.Flick) Place(b);
            if (Drill == AimDrill.Reaction) { ReactSum += reactShown; b.Node.Visible = false; reactWait = .8f + Rand() * 2; Hud.Message("", $"{reactShown * 1000:0} ms"); }
            break;
        }
    }

    public void StartReload(Actor a)
    {
        var id = a.Current; var w = Rules.Weapons[id]; var (mag, reserve) = a.Ammo.GetValueOrDefault(id);
        if (w.Kind == Kind.Melee || a.Reload > 0 || mag >= w.Mag || reserve <= 0) return;
        a.Reload = w.Reload; a.Scope = 0;
        if (a.Id == 0) Audio.Play("reload", 1, null, 1.4f / w.Reload);
    }

    public void Throw(Actor a, string type)
    {
        if (!a.Alive || a.Nades[type] <= 0 || a.Cool > 0 || Phase == Phase.Freeze) return;
        if (!(a.Id == 0 && Mode == Mode.Practice)) a.Nades[type]--;
        a.Cool = .8f;
        var node = new Builder().Ball(type == "flash" ? "steel" : type == "fire" ? "red" : "green", .07f, Vector3.Zero).Build();
        node.Position = a.Eye; AddChild(node);
        nades.Add(new Nade { Type = type, Owner = a, Pos = a.Eye, Vel = Dir(a.Yaw, a.Pitch + .12f) * 15, T = type == "smoke" ? 2 : 1.6f, Node = node });
        if (a.Id == 0) throwing = 1;
    }

    void UpdateGrenades(float dt)
    {
        foreach (var g in nades.ToList())
        {
            g.T -= dt; g.Vel.Y -= Movement.Gravity * dt;
            float speed = g.Vel.Length();
            var normal = Vector3.Zero;
            if (speed > 0 && Map.Raycast(g.Pos, g.Vel / speed, speed * dt + .08f, out _, out normal))
            {
                g.Vel = g.Vel.Bounce(normal) * .45f;
                if (speed > 2) Audio.Play("bounce", .6f, g.Pos);
                if (g.Type == "fire" && normal.Y > .5f) g.T = 0;
            }
            else g.Pos += g.Vel * dt;
            g.Pos.Y = MathF.Max(.07f, g.Pos.Y);
            g.Node.Position = g.Pos;
            if (g.T > 0) continue;
            g.Node.QueueFree(); nades.Remove(g);
            var at = g.Pos + Vector3.Up * .3f;
            if (g.Type == "smoke") { fx.Smoke(at); Smokes.Add((at with { Y = 1.3f }, 14)); fires.RemoveAll(f => Flat(f.pos, at) < 3); Audio.Play("smoke", 1, at); }
            else if (g.Type == "fire") { fires.Add((at with { Y = .1f }, 7, g.Owner, 0)); Audio.Play("fire", 1, at); }
            else if (g.Type == "he")
            {
                fx.Explosion(at); Audio.Play("explode", 1, at);
                foreach (var o in Actors)
                {
                    float d = (o.Body.Pos + Vector3.Up).DistanceTo(at);
                    if (o.Alive && d < 8 && (o.Team != g.Owner.Team || o == g.Owner) && Map.Sight(at, o.Eye))
                        Hurt(o, (int)MathF.Round(98 * (1 - d / 8) * (o.Armor > 0 ? .6f : 1)), g.Owner, "he", "body");
                }
            }
            else
            {
                fx.Flash(at, 4); Audio.Play("flash", 1, at);
                foreach (var o in Actors)
                {
                    if (!o.Alive || !Map.Sight(at, o.Eye) || Smoked(at, o.Eye)) continue;
                    bool facing = MathF.Abs(AngleDiff(YawTo(o.Body.Pos, at), o.Yaw)) < 1.2f;
                    o.Blind = MathF.Max(o.Blind, MathF.Max(0, 1 - Flat(at, o.Body.Pos) / 30) * (facing ? 3.5f : .9f));
                }
            }
        }
        for (int i = fires.Count - 1; i >= 0; i--)
        {
            var (pos, t, owner, tick) = fires[i];
            t -= dt; tick -= dt;
            if (tick <= 0)
            {
                tick = .25f; fx.Fire(pos);
                foreach (var o in Actors) if (o.Alive && Flat(o.Body.Pos, pos) < 2.2f && o.Body.Pos.Y < 1 && (o.Team != owner.Team || o == owner)) Hurt(o, 8, owner, "fire", "legs");
            }
            if (t <= 0) fires.RemoveAt(i); else fires[i] = (pos, t, owner, tick);
        }
        for (int i = Smokes.Count - 1; i >= 0; i--) { var (pos, t) = Smokes[i]; if (t <= dt) Smokes.RemoveAt(i); else Smokes[i] = (pos, t - dt); }
    }

    void ClearWorld()
    {
        fx.Clear(); Smokes.Clear(); fires.Clear();
        foreach (var g in nades) g.Node.QueueFree();
        nades.Clear();
    }

    // ---- bomb and rounds ------------------------------------------------------
    void EndRound(string winner, string why, bool objective = false)
    {
        if (Phase != Phase.Live) return;
        Phase = Phase.Over; Clock = Rules.Over; Score[winner]++;
        var loser = winner == "T" ? "CT" : "T";
        streak[winner] = 0; streak[loser]++;
        foreach (var a in Actors) a.Money = Rules.ClampMoney(a.Money + (a.Team == winner ? (objective ? 3500 : 3250) : Rules.LossBonus(streak[loser])));
        Hud.Message($"{SideName(winner).ToUpper()} WIN", why);
        Audio.Play(winner == Player.Team ? "win" : "lose");
    }

    public bool CanPlant(Actor a) => Carrier == a && Planted == null && a.Body.Ground && Map.SiteAt(a.Body.Pos) != null;
    public bool CanDefuse(Actor a) => a.Team == "CT" && Planted is Vector3 p && a.Body.Ground && Flat(a.Body.Pos, p) < 1.8f;

    float UseBomb(Actor a, bool held, float dt)
    {
        bool planting = CanPlant(a), defusing = CanDefuse(a);
        if (!held || !planting && !defusing || Phase != Phase.Live) { a.Using = 0; return 0; }
        if (a.Using == 0) Audio.Play(planting ? "plant" : "defuse", 1, a.Body.Pos);
        a.Using += dt; a.Body.Vel.X = a.Body.Vel.Z = 0;
        float need = planting ? Rules.Plant : a.Kit ? Rules.DefuseKit : Rules.Defuse;
        if (a.Using < need) return a.Using / need;
        a.Using = 0; a.Money = Rules.ClampMoney(a.Money + 300);
        if (planting)
        {
            Planted = a.Body.Pos; plantedSite = Map.SiteAt(a.Body.Pos); BombT = Rules.Bomb; Carrier = null;
            if (Mode == Mode.Competitive) Clock = Rules.Bomb;
            Hud.Message("BOMB PLANTED", $"Site {plantedSite}");
            foreach (var o in Actors) o.Route.Clear();
        }
        else if (Mode == Mode.Competitive) EndRound("CT", "The bomb was defused", true);
        else { Planted = null; Hud.Message("", "Bomb defused"); }
        return 0;
    }

    void UpdateBomb(float dt)
    {
        if (Dropped is Vector3 drop)
            foreach (var a in Actors) if (a.Alive && a.Team == "T" && Flat(a.Body.Pos, drop) < 1.2f)
            {
                Carrier = a; Dropped = null;
                if (a.Id == 0) Hud.Message("", "You picked up the bomb");
                break;
            }
        var at = Planted ?? Dropped;
        bombNode.Visible = at != null;
        if (at is Vector3 p) bombNode.Position = p + Vector3.Up * .06f;
        if (Planted is not Vector3 pl || Phase != Phase.Live) return;
        BombT -= dt; beep -= dt;
        if (beep <= 0) { beep = MathF.Max(.12f, BombT / Rules.Bomb); Audio.Play("beep", 1, pl); }
        if (BombT > 0) return;
        fx.Explosion(pl + Vector3.Up); Audio.Play("explode");
        if (Mode == Mode.Competitive) EndRound("T", "The bomb detonated", true); else Planted = null;
        foreach (var o in Actors) if (o.Alive && Flat(o.Body.Pos, pl) < 14) { o.Hp = 0; o.Alive = false; o.Dead = 0; o.Deaths++; o.Out = 2.5f; }
    }

    void CheckRound()
    {
        bool Any(string t) => Actors.Any(a => a.Alive && a.Team == t);
        if (Planted != null) { if (!Any("CT")) EndRound("T", "Enemy team eliminated"); }
        else if (!Any("CT")) EndRound("T", "Enemy team eliminated");
        else if (!Any("T")) EndRound("CT", "Enemy team eliminated");
        else if (Clock <= 0) EndRound("CT", "Time ran out");
    }

    // ---- per frame ------------------------------------------------------------
    void UpdatePlayer(Pad pad, float dt)
    {
        var a = Player; var w = Rules.Weapons[a.Current];
        float sens = Settings.F("sens") * (a.Scope > 0 ? Settings.F("zoom_sens") * cam.Fov / Settings.F("fov") : 1);
        var target = CrosshairTarget();
        if (target && Settings.On("aim_assist")) sens *= .6f;
        var look = pad.Look; pad.Look = Vector2.Zero;
        a.Yaw -= look.X * sens * .0042f;
        a.Pitch = Math.Clamp(a.Pitch - look.Y * sens * .0042f * (Settings.On("invert_y") ? -1 : 1), -1.45f, 1.45f);
        if (Settings.On("gyro")) { var g = Godot.Input.GetGyroscope(); a.Yaw += g.X * dt * sens; a.Pitch = Math.Clamp(a.Pitch - g.Y * dt * sens, -1.45f, 1.45f); }
        sway = sway.Lerp((look / 25).Clamp(new Vector2(-1, -1), new Vector2(1, 1)), MathF.Min(1, dt * 8));

        while (pad.Events.Count > 0)
        {
            var ev = pad.Events.Dequeue();
            if (ev == "reload") StartReload(a);
            else if (ev == "scope" && w.Zoom > 0 && a.Reload <= 0) a.Scope = (a.Scope + 1) % (w.Zoom + 1);
            else if (ev == "switch") { var order = new[] { 0, 1, 2 }.Where(s => s != 0 || a.Primary != null).ToList(); Equip(a, order[(order.IndexOf(a.Slot) + 1) % order.Count]); }
            else if (ev.StartsWith("slot")) Equip(a, ev[4] - '0');
            else if (ev == "inspect") inspect = 2.4f;
            else if (a.Nades.ContainsKey(ev)) Throw(a, ev);
        }

        var fwd = Dir(a.Yaw, 0); var right = new Vector3(MathF.Cos(a.Yaw), 0, -MathF.Sin(a.Yaw));
        float strafe = pad.Move.X, ahead = pad.Move.Y;
        // Easy bunny hop: in the air, turning the view supplies the sideways input air strafing needs.
        if (!a.Body.Ground && pad.Jump && Settings.On("auto_hop") && MathF.Abs(look.X) > .5f && MathF.Abs(strafe) < .3f) { strafe = MathF.Sign(look.X); ahead = 0; }
        var wish = right * strafe + fwd * ahead;
        bool jump = pad.Jump;
        if (Phase == Phase.Freeze || Mode == Mode.Aim) { wish = Vector3.Zero; jump = false; }
        float speed = Movement.Run * Rules.Weapons[a.Current].Speed * (pad.Crouch ? .36f : 1) * (a.Scope > 0 ? .5f : 1);
        var (jumped, landed) = Movement.Move(a.Body, wish, speed, jump, pad.Crouch, Map, dt);
        if (jumped) Audio.Play("jump", .5f);
        if (landed > 3) Audio.Play("land", MathF.Min(1, landed / 8));
        float v = new Vector2(a.Body.Vel.X, a.Body.Vel.Z).Length();
        if (a.Body.Ground && v > 2.5f && (stepDist += v * dt) > 1.9f) { stepDist = 0; Audio.Play("step", .5f); }

        Progress = UseBomb(a, pad.Use, dt);

        w = Rules.Weapons[a.Current];
        bool auto = Settings.On("auto_fire") && target && w.Kind != Kind.Melee;
        bool pressed = pad.FirePressed; pad.FirePressed = false;
        if (Progress == 0 && (pad.Fire || pressed || auto) && (w.Auto || pressed || auto)) { a.Draw = 0; Fire(a); }
    }

    bool CrosshairTarget()
    {
        var p = Player;
        if (!p.Alive || p.Blind > 1) return false;
        var o = p.Eye; var d = Dir(p.Yaw, p.Pitch);
        Map.Raycast(o, d, 80, out float wall, out _);
        return Actors.Any(a => a.Alive && a.Team != p.Team && HitActor(a, o, d, wall) != null && !Smoked(o, a.Eye));
    }

    static void TickActor(Actor a, float dt)
    {
        a.Cool -= dt; a.Draw = MathF.Max(0, a.Draw - dt); a.Blind = MathF.Max(0, a.Blind - dt); a.ShotAnim = MathF.Max(0, a.ShotAnim - dt * 8);
        float settle = MathF.Exp(-dt * (a.Cool > -.05f ? 2 : 9));
        a.PunchP *= settle; a.PunchY *= settle;
        if (a.Cool < -.3f) a.Shots = 0;
        if (a.Reload > 0 && (a.Reload -= dt) <= 0)
        {
            var id = a.Current; var (mag, reserve) = a.Ammo.GetValueOrDefault(id);
            int n = Math.Min(Rules.Weapons[id].Mag - mag, reserve);
            a.Ammo[id] = (mag + n, reserve - n);
        }
    }

    public void Step(float dt, Pad pad)
    {
        if (Phase == Phase.Done) return;
        Time += dt; Clock -= dt;
        if (Mode == Mode.Competitive)
        {
            if (Phase == Phase.Freeze && Clock <= 0) { Phase = Phase.Live; Clock = Rules.Round; Hud.Message("", "GO GO GO"); }
            else if (Phase == Phase.Over && Clock <= 0)
            {
                int rounds = Settings.I("rounds"), mine = Score[Player.Team], theirs = Score[Player.Team == "T" ? "CT" : "T"];
                if (mine >= rounds || theirs >= rounds || round >= rounds * 2 - 2) { Finish(mine == theirs ? "DRAW" : mine > theirs ? "VICTORY" : "DEFEAT", $"{mine} : {theirs}"); return; }
                StartRound();
            }
        }
        else if (Mode == Mode.Deathmatch && Clock <= 0) { var best = Actors.OrderByDescending(a => a.Kills).First(); Finish(best.Id == 0 ? "VICTORY" : $"{best.Name.ToUpper()} WINS", $"Your kills: {Player.Kills}   deaths: {Player.Deaths}"); return; }
        else if (Mode == Mode.Aim && Clock <= 0) { FinishAim(); return; }

        foreach (var a in Actors)
        {
            if (!a.Alive)
            {
                if (Mode is Mode.Deathmatch or Mode.Practice && (a.Out -= dt) <= 0) Respawn(a);
                continue;
            }
            TickActor(a, dt);
            if (a.Id == 0) UpdatePlayer(pad, dt);
            else if (a.Bot) BotStep(a, dt);
        }
        UpdateGrenades(dt); UpdateBomb(dt);
        if (Mode == Mode.Competitive && Phase == Phase.Live) CheckRound();
        if (Mode == Mode.Aim) UpdateAim(dt);
        UpdateCamera(dt);
    }

    void Respawn(Actor a)
    {
        var primary = a.Primary; var secondary = a.Secondary;
        var pos = a.Dummy ? Pick(Map.Cells(c => c is '.' or 'A' or 'B'))
            : Enumerable.Range(0, 5).Select(k => SpawnPoint(a.Team, k)).OrderByDescending(p => Actors.Where(o => o.Alive && o.Team != a.Team).Select(o => Flat(o.Body.Pos, p)).DefaultIfEmpty(99).Min()).First();
        foreach (var id in new[] { primary, secondary }) if (id != null) Refill(a, id);
        if (!a.Dummy) a.Armor = 100;
        Spawn(a, pos);
        if (a.Id == 0) { foreach (var k in a.Nades.Keys.ToArray()) a.Nades[k] = 1; if (Mode == Mode.Practice && a.Team == "T") Carrier = a; ShowView(); }
    }

    void Finish(string title, string sub) { Phase = Phase.Done; Hud.Finish(title, sub); }
    void FinishAim()
    {
        var key = "aim_" + Drill; float score = AimScore, best = Settings.Best(key);
        if (score > best) Settings.SetBest(key, score);
        var detail = Drill == AimDrill.Flick ? $"Hits {Hits} / {Fired} shots" : Drill == AimDrill.Tracking ? $"On target {TrackPercent:0}% of the time" : $"Hits {Hits}, average {(Hits > 0 ? ReactSum / Hits * 1000 : 0):0} ms";
        Finish($"SCORE {score:0}", $"{detail}\nBest {MathF.Max(score, best):0}");
    }

    void UpdateCamera(float dt)
    {
        var p = Player;
        var watch = p.Alive ? p : Actors.FirstOrDefault(a => a.Alive && a.Team == p.Team) ?? p;
        float y = watch == p && !p.Alive ? .35f : watch.Body.Height * .9f;
        cam.Position = watch.Body.Pos + Vector3.Up * y;
        cam.Rotation = new(watch.Pitch + watch.PunchP * .6f, watch.Yaw + watch.PunchY * .6f, 0);
        var w = Rules.Weapons[p.Current];
        cam.Fov = p.Alive && p.Scope > 0 ? (w.Zoom == 1 ? 40 : p.Scope == 1 ? 32 : 14) : Settings.F("fov");
        env.AdjustmentBrightness = Settings.F("brightness");
        foreach (var a in Actors) if (a.Id != 0 && a.Model != null) Pose(a, dt, a == watch);
        Hud.Watching = watch == p ? null : watch.Name;
        if (viewId != $"{p.Current}:{p.Team}") ShowView();
        viewVp.GetParent<Control>().Visible = p.Alive && !(p.Scope > 0 && w.Kind == Kind.Sniper);
        PoseView(dt);
        float shade = world.Shade(watch.Body.Pos);
        viewSun.LightEnergy = Mathf.Lerp(viewSun.LightEnergy, 1.4f * shade, MathF.Min(1, dt * 6));
    }

    void Pose(Actor a, float dt, bool hidden)
    {
        var m = a.Model; float speed = new Vector2(a.Body.Vel.X, a.Body.Vel.Z).Length();
        if (!a.Alive) a.Dead += dt; else a.Phase += speed * dt * 2.3f;
        m.Root.Visible = !hidden && !(Mode != Mode.Competitive && !a.Alive && a.Dead > 1.5f);
        m.Root.Position = a.Body.Pos;
        m.Root.Rotation = new(0, a.Yaw, 0);
        m.Blob.Visible = Settings.On("shadows") && a.Alive;
        Models.Animate(m, Time, a.Phase, a.Alive ? speed : 0, (Movement.Stand - a.Body.Height) / (Movement.Stand - Movement.Crouch), a.Pitch, a.ShotAnim, a.Reload > 0 ? 1 : 0, a.Body.Ground ? 0 : 1, a.Dead);
        if (m.Card != null)
        {
            var to = cam.Position - a.Body.Pos;
            float bearing = MathF.Atan2(to.X, to.Z);
            m.Card.Frame = ((int)MathF.Round(AngleDiff(a.Yaw, bearing) / MathF.Tau * 8) % 8 + 8) % 8;
        }
    }

    void PoseView(float dt)
    {
        var a = Player; var w = Rules.Weapons[a.Current]; float speed = new Vector2(a.Body.Vel.X, a.Body.Vel.Z).Length();
        viewCam.Fov = Settings.F("vm_fov");
        if (a.Body.Ground) bob += speed * dt * 1.9f;
        float amp = (a.Body.Ground ? MathF.Min(1, speed / Movement.Run) : 0) * Settings.F("vm_bob");
        kick *= MathF.Exp(-dt * 14); swing = MathF.Max(0, swing - dt * 3.2f); inspect = MathF.Max(0, inspect - dt); throwing = MathF.Max(0, throwing - dt * 2.5f);
        muzzle.LightEnergy *= MathF.Exp(-dt * 30);
        bool pistol = w.Slot == 1 || w.Kind == Kind.Melee;
        var pos = new Vector3(.15f, pistol ? -.13f : w.Kind == Kind.Sniper ? -.21f : -.165f, pistol ? -.42f : -.38f);
        pos += new Vector3(Settings.F("vm_x"), Settings.F("vm_y"), -Settings.F("vm_z")) * .02f;
        var rot = new Vector3(0, .045f, 0);
        // idle breathing, walk bob and look sway
        pos.X += MathF.Sin(bob) * .012f * amp - sway.X * .018f;
        pos.Y += -MathF.Abs(MathF.Cos(bob)) * .012f * amp + MathF.Sin(Time * 1.6f) * .0022f + sway.Y * .012f - a.Body.Vel.Y * .003f;
        rot.Y += sway.X * .05f; rot.X += sway.Y * .04f;
        // recoil, then draw (rises from below)
        pos.Z += kick * (pistol ? .035f : .045f); rot.X += kick * (pistol ? .11f : .045f); rot.Z += kick * MathF.Sin(Time * 60) * .015f;
        float d = a.Draw / .45f;
        pos.Y -= d * d * .25f; rot.X -= d * d * .9f; rot.Z += d * .3f;
        var bolt = new Vector3(0, 0, w.Model == "shotgun" ? MathF.Sin(Math.Clamp((60 / w.Rpm - a.Cool - .15f) / .45f, 0, 1) * MathF.PI) * .09f : MathF.Min(1, a.ShotAnim) * .035f);
        var mag = Vector3.Zero; var left = view.LeftHome;
        if (a.Reload > 0)
        {
            float t = 1 - a.Reload / w.Reload, tilt = MathF.Sin(MathF.Min(1, t * 1.15f) * MathF.PI);
            rot.Z += tilt * .55f; rot.X += tilt * .16f; pos.Y -= tilt * .03f;
            // magazine out, fresh one in, then charge the bolt
            float o = t < .15f ? 0 : t < .4f ? (t - .15f) / .25f : t < .45f ? 1 : t < .7f ? 1 - (t - .45f) / .25f : 0;
            mag = new(0, -o * .24f, o * .03f);
            if (t > .08f && t < .72f) left = left.Lerp(new(-.02f, -.1f - o * .24f, -.1f), Math.Clamp(MathF.Min((t - .08f) / .1f, (.72f - t) / .1f), 0, 1));
            if (t > .76f && t < .92f) bolt.Z = MathF.Sin((t - .76f) / .16f * MathF.PI) * .07f;
        }
        else if (inspect > 0)
        {
            float t = 1 - inspect / 2.4f, e = MathF.Sin(t * MathF.PI);
            rot.Y += e * .9f; rot.Z += MathF.Sin(t * MathF.Tau) * .7f; pos.X -= e * .07f; pos.Y += e * .03f;
        }
        if (w.Kind == Kind.Melee)
        {
            float s = swing > 0 ? MathF.Sin((1 - swing) * MathF.PI) : 0;
            rot.Y += .25f - s * 1.5f; rot.X -= s * .6f; pos.Z -= s * .12f;
        }
        pos.Y -= throwing * .3f; rot.X -= throwing * .8f;
        view.Gun.Position = pos; view.Gun.Rotation = rot; view.Bolt.Position = bolt; view.Mag.Position = mag;
        if (view.Left != null) view.Left.Position = left;
        view.Root.Scale = new(Settings.On("left_hand") ? -1 : 1, 1, 1);
    }
}
