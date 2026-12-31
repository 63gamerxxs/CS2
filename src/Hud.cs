// In-match interface: crosshair, radar, status, touch / keyboard / mouse input, buy menu, pause and results.
using System;
using System.Collections.Generic;
using System.Linq;
using Godot;
namespace Breachpoint;

/// <summary>What the player is asking for this frame, from touch, keyboard or mouse.</summary>
public sealed class Pad
{
    public Vector2 Move, Look; public bool Fire, FirePressed, Jump, Crouch, Use;
    public readonly Queue<string> Events = new();
}

public partial class Hud : Control
{
    readonly Game game;
    public readonly Pad Pad = new();
    public string Watching;
    string title = "", sub = ""; float titleT, hitT, flashDamage; bool hitHead, scoreboard;
    readonly List<(string text, Color color, float t)> feed = new();
    readonly List<(float angle, float t)> hurts = new();
    Control overlay;
    // touch state
    sealed class Btn { public string Id, Label; public Vector2 At; public float R; public bool Show = true; }
    readonly List<Btn> buttons = new();
    readonly Dictionary<int, string> fingers = new();
    public static bool ForceTouch;
    Vector2 stickFrom, stick; bool touch, keyFire, touchFire, touchCrouch;
    static readonly Color[] CrossColors = { new(.2f, 1, .3f), new(1, .95f, .2f), new(.2f, .95f, 1), new(1, .25f, .2f), Colors.White, new(1, .4f, .8f) };

    public Hud(Game g) { game = g; MouseFilter = MouseFilterEnum.Ignore; touch = ForceTouch || DisplayServer.IsTouchscreenAvailable(); }
    public override void _Ready() => SetAnchorsAndOffsetsPreset(LayoutPreset.FullRect);

    public void Message(string t, string s) { title = t; sub = s; titleT = 3; }
    public void Feed(string a, string v, string w, bool head, string team)
    {
        feed.Add(($"{a}  [{w}{(head ? " · headshot" : "")}]  {v}", team == "T" ? new Color(.95f, .75f, .35f) : new Color(.45f, .7f, 1), 6));
        if (feed.Count > 5) feed.RemoveAt(0);
    }
    public void HitMarker(bool head) { hitT = .18f; hitHead = head; }
    public void Damage(float angle) { hurts.Add((angle, 1)); flashDamage = .3f; }

    // ---- overlays ---------------------------------------------------------------
    void Close() { overlay?.QueueFree(); overlay = null; if (!touch) Godot.Input.MouseMode = Godot.Input.MouseModeEnum.Captured; }
    VBoxContainer Open(string heading)
    {
        Close(); Godot.Input.MouseMode = Godot.Input.MouseModeEnum.Visible;
        ReleaseAll();
        var (root, box) = Ui.Window(heading);
        overlay = root; AddChild(root);
        return box;
    }
    public void OpenBuy()
    {
        if (!game.CanBuy) return;
        var box = Open("");
        var me = game.Player;
        box.AddChild(Ui.Label(game.FreeBuy ? "BUY  ·  everything is free in this mode" : $"BUY  ·  ${me.Money}", 22));
        var grid = new GridContainer { Columns = 4 };
        var groups = new (string, IEnumerable<(string id, string name, int price, string side)>)[]
        {
            ("PISTOLS", Rules.List.Where(w => w.Kind == Kind.Pistol).Select(w => (w.Id, w.Name, w.Price, w.Side))),
            ("SMG / HEAVY", Rules.List.Where(w => w.Kind is Kind.Smg or Kind.Heavy).Select(w => (w.Id, w.Name, w.Price, w.Side))),
            ("RIFLES", Rules.List.Where(w => w.Kind is Kind.Rifle or Kind.Sniper).Select(w => (w.Id, w.Name, w.Price, w.Side))),
            ("GEAR", Rules.Gear.Select(g => (g.Id, g.Name, g.Price, g.Side))),
        };
        foreach (var (name, items) in groups)
        {
            var column = new VBoxContainer(); column.AddChild(Ui.Label(name, 14, Ui.Accent));
            foreach (var it in items.Where(x => game.FreeBuy || x.side == null || x.side == me.Team))
            {
                var b = Ui.Button($"{it.name}{(game.FreeBuy ? "" : $"  ${it.price}")}", () => { if (game.Buy(me, it.id)) { if (!game.FreeBuy) OpenBuy(); } }, 13);
                b.Disabled = !game.FreeBuy && it.price > me.Money;
                column.AddChild(b);
            }
            grid.AddChild(column);
        }
        var scroll = new ScrollContainer { CustomMinimumSize = new(860, 390) }; scroll.AddChild(grid); box.AddChild(scroll);
        box.AddChild(Ui.Button("CLOSE", Close, 18));
    }
    public void Pause()
    {
        var box = Open("PAUSED");
        box.AddChild(Ui.Button("RESUME", () => { Close(); game.GetTree().Paused = false; }, 20));
        box.AddChild(Ui.Button("SETTINGS", () =>
        {
            var s = Open("SETTINGS"); s.AddChild(Ui.SettingsPanel(new Vector2(820, 360)));
            s.AddChild(Ui.Button("BACK", Pause, 18));
        }, 20));
        box.AddChild(Ui.Button("QUIT TO MENU", game.Quit, 20));
        game.GetTree().Paused = true;
    }
    public void Finish(string heading, string text)
    {
        var box = Open(heading);
        box.AddChild(Ui.Label(text, 20));
        box.AddChild(Ui.Button("BACK TO MENU", game.Quit, 22));
    }

    // ---- input ------------------------------------------------------------------
    void ReleaseAll() { fingers.Clear(); stick = Vector2.Zero; keyFire = touchFire = touchCrouch = false; Pad.Fire = Pad.Jump = Pad.Use = Pad.FirePressed = false; }

    void Layout()
    {
        float k = Settings.F("btn_scale"); var s = Size;
        buttons.Clear();
        void B(string id, string label, float x, float y, float r, bool show = true) => buttons.Add(new Btn { Id = id, Label = label, At = new(x, y), R = r * k, Show = show });
        var me = game.Player; var w = Rules.Weapons[me.Current];
        B("fire", "FIRE", s.X - 130 * k, s.Y - 170 * k, 58);
        B("fire2", "FIRE", 75 * k, s.Y - 270 * k, 40, Settings.On("left_fire"));
        B("jump", "JUMP", s.X - 62 * k, s.Y - 70 * k, 44);
        B("crouch", "DUCK", s.X - 170 * k, s.Y - 55 * k, 36);
        B("reload", "R", s.X - 250 * k, s.Y - 110 * k, 32);
        B("scope", "ZOOM", s.X - 55 * k, s.Y - 210 * k, 32, w.Zoom > 0);
        B("use", "USE", s.X - 250 * k, s.Y - 200 * k, 34, game.CanPlant(me) || game.CanDefuse(me));
        B("switch", "SWAP", s.X / 2 + 150 * k, s.Y - 40 * k, 30);
        B("inspect", "LOOK", s.X / 2 + 220 * k, s.Y - 40 * k, 26);
        float x = s.X / 2 - 210 * k;
        foreach (var (id, label) in new[] { ("he", "HE"), ("flash", "FL"), ("smoke", "SM"), ("fire_n", "INC") })
        {
            var key = id == "fire_n" ? "fire" : id;
            B("nade:" + key, label, x, s.Y - 40 * k, 25, me.Nades[key] > 0); x += 58 * k;
        }
        B("buy", "BUY", 40 * k, 215 * k, 28, game.CanBuy);
        B("score", "TAB", 105 * k, 215 * k, 28, game.Mode != Mode.Aim);
        B("pause", "II", s.X / 2 + 130, 30, 24);
    }

    void Press(string id)
    {
        switch (id)
        {
            case "fire" or "fire2": touchFire = true; Pad.FirePressed = true; break;
            case "jump": Pad.Jump = true; break;
            case "crouch": touchCrouch = !touchCrouch; break;
            case "use": Pad.Use = true; break;
            case "buy": OpenBuy(); break;
            case "score": scoreboard = !scoreboard; break;
            case "pause": Pause(); break;
            default: Pad.Events.Enqueue(id.StartsWith("nade:") ? id[5..] : id); break;
        }
    }
    void Release(string id)
    {
        if (id is "fire" or "fire2") touchFire = false;
        else if (id == "jump") Pad.Jump = false;
        else if (id == "use") Pad.Use = false;
    }

    public override void _Input(InputEvent e)
    {
        if (overlay != null || game.Phase == Phase.Done) return;
        if (e is InputEventScreenTouch t)
        {
            touch = true;
            var p = MakeCanvasPositionLocal(t.Position);
            if (t.Pressed)
            {
                var hit = buttons.FirstOrDefault(b => b.Show && b.At.DistanceTo(p) <= b.R * 1.15f);
                if (hit != null) { fingers[t.Index] = hit.Id; Press(hit.Id); }
                else if (p.X < Size.X * .42f && !fingers.ContainsValue("stick")) { fingers[t.Index] = "stick"; stickFrom = p; stick = Vector2.Zero; }
                else fingers[t.Index] = "look";
            }
            else if (fingers.Remove(t.Index, out var id)) { if (id == "stick") stick = Vector2.Zero; else Release(id); }
        }
        else if (e is InputEventScreenDrag d && fingers.TryGetValue(d.Index, out var id))
        {
            if (id == "stick") stick = ((MakeCanvasPositionLocal(d.Position) - stickFrom) / 60).LimitLength(1);
            else if (id is "look" or "fire" or "fire2") Pad.Look += d.Relative; // the fire button also aims
        }
        else if (e is InputEventMouseMotion m && m.Device != -1 && Godot.Input.MouseMode == Godot.Input.MouseModeEnum.Captured) Pad.Look += m.Relative * .6f;
        else if (e is InputEventMouseButton mb && mb.Device != -1)
        {
            if (mb.ButtonIndex == MouseButton.Left) { if (mb.Pressed && Godot.Input.MouseMode != Godot.Input.MouseModeEnum.Captured && !touch) Godot.Input.MouseMode = Godot.Input.MouseModeEnum.Captured; keyFire = mb.Pressed; if (mb.Pressed) Pad.FirePressed = true; }
            else if (mb.ButtonIndex == MouseButton.Right && mb.Pressed) Pad.Events.Enqueue("scope");
        }
        else if (e is InputEventKey k && !k.Echo)
        {
            if (k.Keycode == Key.Space) Pad.Jump = k.Pressed;
            else if (k.Keycode == Key.E) Pad.Use = k.Pressed;
            else if (k.Keycode == Key.Tab) scoreboard = k.Pressed;
            else if (k.Pressed)
            {
                var ev = k.Keycode switch { Key.R => "reload", Key.F => "inspect", Key.Q => "switch", Key.Key1 => "slot0", Key.Key2 => "slot1", Key.Key3 => "slot2", Key.Key4 => "he", Key.Key5 => "flash", Key.Key6 => "smoke", Key.Key7 => "fire", _ => null };
                if (ev != null) Pad.Events.Enqueue(ev);
                if (k.Keycode == Key.B) OpenBuy();
                if (k.Keycode == Key.Escape) Pause();
            }
        }
    }
    public override void _Notification(int what) { if (what == NotificationWMGoBackRequest && overlay == null && game.Phase != Phase.Done) Pause(); }

    public override void _Process(double delta)
    {
        float dt = (float)delta;
        if (overlay != null && overlay.IsInsideTree() && game.Phase == Phase.Live && game.Mode == Mode.Competitive && !game.CanBuy && !game.GetTree().Paused) Close();
        titleT -= dt; hitT -= dt; flashDamage -= dt;
        for (int i = feed.Count - 1; i >= 0; i--) { feed[i] = feed[i] with { t = feed[i].t - dt }; if (feed[i].t <= 0) feed.RemoveAt(i); }
        for (int i = hurts.Count - 1; i >= 0; i--) { hurts[i] = (hurts[i].angle, hurts[i].t - dt); if (hurts[i].t <= 0) hurts.RemoveAt(i); }
        float K(Key k) => Godot.Input.IsKeyPressed(k) ? 1 : 0;
        var keys = new Vector2(K(Key.D) - K(Key.A), K(Key.W) - K(Key.S));
        Pad.Move = keys != Vector2.Zero ? keys : new Vector2(stick.X, -stick.Y);
        Pad.Fire = keyFire || touchFire;
        Pad.Crouch = touchCrouch || Godot.Input.IsKeyPressed(Key.Ctrl) || Godot.Input.IsKeyPressed(Key.C);
        if (!game.GetTree().Paused) game.Step(MathF.Min(dt, .05f), Pad);
        Layout();
        QueueRedraw();
    }

    // ---- drawing ----------------------------------------------------------------
    void Text(string s, Vector2 at, int size, Color? color = null, int align = -1)
    {
        var font = ThemeDB.FallbackFont; size = (int)(size * Settings.F("hud_scale"));
        var w = font.GetStringSize(s, HorizontalAlignment.Left, -1, size).X;
        if (align == 0) at.X -= w / 2; else if (align == 1) at.X -= w;
        DrawStringOutline(font, at, s, HorizontalAlignment.Left, -1, size, 4, new Color(0, 0, 0, .7f));
        DrawString(font, at, s, HorizontalAlignment.Left, -1, size, color ?? Colors.White);
    }

    public override void _Draw()
    {
        var me = game.Player; var w = Rules.Weapons[me.Current]; var s = Size; var c = s / 2;
        bool scoped = me.Alive && me.Scope > 0;
        if (scoped && w.Kind == Kind.Sniper)
        {
            float r = s.Y * .46f;
            DrawArc(c, r + s.X / 2, 0, MathF.Tau, 96, Colors.Black, s.X);
            DrawLine(new(c.X - r, c.Y), new(c.X + r, c.Y), Colors.Black, 1.5f); DrawLine(new(c.X, c.Y - r), new(c.X, c.Y + r), Colors.Black, 1.5f);
        }
        else if (me.Alive && (w.Kind != Kind.Sniper || game.Mode == Mode.Aim)) Crosshair(c, me, w);
        if (hitT > 0)
            foreach (var d in new[] { new Vector2(1, 1), new(-1, 1), new(1, -1), new(-1, -1) }) DrawLine(c + d * 8, c + d * 16, hitHead ? new Color(1, .25f, .2f) : Colors.White, 2);
        foreach (var (angle, t) in hurts) DrawArc(c, 90, -MathF.PI / 2 - angle - .35f, -MathF.PI / 2 - angle + .35f, 16, new Color(1, .1f, .1f, t), 9);
        if (flashDamage > 0) DrawRect(new(Vector2.Zero, s), new Color(.8f, 0, 0, flashDamage * .5f));
        if (me.Blind > 0) DrawRect(new(Vector2.Zero, s), new Color(1, 1, 1, MathF.Min(1, me.Blind / 1.5f)));
        foreach (var (pos, _) in game.Smokes) if (me.Eye.DistanceTo(pos) < 1.8f) { DrawRect(new(Vector2.Zero, s), new Color(.72f, .74f, .76f, .93f)); break; }

        TopBar(s);
        if (game.Mode != Mode.Aim) Radar();
        float y = 70;
        foreach (var (text, color, t) in feed) { Text(text, new(s.X - 16, y), 15, color with { A = MathF.Min(1, t) }, 1); y += 24; }
        if (titleT > 0) { Text(title, new(c.X, s.Y * .24f), 36, null, 0); Text(sub, new(c.X, s.Y * .24f + 30), 17, null, 0); }

        if (me.Alive)
        {
            float x = touch ? c.X - 330 : 20, by = touch ? s.Y - 90 : s.Y - 20;
            Text($"+ {me.Hp}", new(x, by), 30, me.Hp <= 25 ? new Color(1, .35f, .3f) : null);
            Text($"ARMOR {me.Armor}", new(x + 110, by), 18);
            if (game.Mode == Mode.Competitive) Text($"${me.Money}", new(x, by - 34), 20, new Color(.6f, 1, .5f));
            var (mag, reserve) = me.Ammo.GetValueOrDefault(me.Current);
            float rx = touch ? c.X + 330 : s.X - 20;
            Text(w.Kind == Kind.Melee ? "" : me.Reload > 0 ? "RELOADING" : $"{mag} / {reserve}", new(rx, by), 30, null, 1);
            Text(w.Name, new(rx, by - 34), 17, null, 1);
        }
        else Text(Watching == null ? "You are down" : $"Spectating {Watching}", new(c.X, s.Y - 100), 22, null, 0);

        if (game.Progress > 0) { DrawRect(new(c.X - 110, c.Y + 60, 220, 12), new Color(0, 0, 0, .6f)); DrawRect(new(c.X - 110, c.Y + 60, 220 * game.Progress, 12), Ui.Accent); }
        else if (game.CanPlant(me)) Text("Hold USE to plant", new(c.X, c.Y + 80), 17, null, 0);
        else if (game.CanDefuse(me)) Text("Hold USE to defuse", new(c.X, c.Y + 80), 17, null, 0);
        if (Settings.On("show_fps")) Text($"{Engine.GetFramesPerSecond()} fps", new(16, s.Y - 8), 13);

        if (touch && overlay == null)
        {
            float a = Settings.F("btn_alpha");
            foreach (var b in buttons)
            {
                if (!b.Show) continue;
                bool down = fingers.ContainsValue(b.Id) || b.Id == "crouch" && touchCrouch;
                DrawCircle(b.At, b.R, new Color(down ? .9f : .08f, down ? .6f : .09f, down ? .2f : .12f, a));
                DrawArc(b.At, b.R, 0, MathF.Tau, 32, new Color(1, 1, 1, a), 2);
                Text(b.Label, b.At + new Vector2(0, 5), (int)MathF.Max(15, b.R * .44f), new Color(1, 1, 1, MathF.Min(1, a + .3f)), 0);
            }
            if (fingers.ContainsValue("stick")) { DrawArc(stickFrom, 62, 0, MathF.Tau, 32, new Color(1, 1, 1, a), 2); DrawCircle(stickFrom + stick * 60, 24, new Color(1, 1, 1, a)); }
        }
        if (scoreboard) Scoreboard(c);
    }

    void Crosshair(Vector2 c, Actor me, Weapon w)
    {
        var color = CrossColors[Settings.I("ch_color")] with { A = Settings.F("ch_alpha") };
        float len = Settings.F("ch_size"), gap = Settings.F("ch_gap"), th = Settings.F("ch_thick");
        if (Settings.On("ch_dynamic")) gap += (w.Spread + new Vector2(me.Body.Vel.X, me.Body.Vel.Z).Length() * .004f + me.PunchP * .2f) * 160;
        void Bar(Rect2 r) { if (Settings.On("ch_outline")) DrawRect(r.Grow(1), new Color(0, 0, 0, color.A)); DrawRect(r, color); }
        Bar(new(c.X - gap - len, c.Y - th / 2, len, th)); Bar(new(c.X + gap, c.Y - th / 2, len, th));
        Bar(new(c.X - th / 2, c.Y - gap - len, th, len)); Bar(new(c.X - th / 2, c.Y + gap, th, len));
        if (Settings.On("ch_dot")) Bar(new(c.X - th / 2, c.Y - th / 2, th, th));
    }

    void TopBar(Vector2 s)
    {
        float c = s.X / 2; int t = (int)MathF.Ceiling(MathF.Max(0, game.Clock));
        var time = $"{t / 60}:{t % 60:00}";
        if (game.Mode == Mode.Aim)
        {
            Text(time, new(c, 30), 26, null, 0);
            var line = game.Drill == AimDrill.Tracking ? $"On target {game.TrackPercent:0}%   score {game.AimScore:0}"
                : $"Hits {game.Hits}   accuracy {(game.Fired > 0 ? Math.Min(100, game.Hits * 100 / game.Fired) : 0)}%   score {game.AimScore:0}";
            Text(line + $"   best {Settings.Best("aim_" + game.Drill):0}", new(c, 58), 16, null, 0);
        }
        else if (game.Mode == Mode.Practice) Text("PRACTICE", new(c, 30), 22, null, 0);
        else
        {
            Text(game.Planted != null ? "BOMB" : time, new(c, 30), 26, game.Planted != null ? new Color(1, .3f, .25f) : null, 0);
            Text($"{game.Score["CT"]}", new(c - 70, 30), 24, new Color(.45f, .7f, 1), 0);
            Text($"{game.Score["T"]}", new(c + 70, 30), 24, new Color(.95f, .75f, .35f), 0);
        }
    }

    void Radar()
    {
        var me = game.Player; float size = 150 * Settings.F("hud_scale"), px = size / (MapDef.Size * MapDef.Cell) * Settings.F("radar_zoom");
        var origin = new Vector2(12, 10); var mid = origin + new Vector2(size, size) / 2;
        float rot = Settings.On("radar_rotate") ? me.Yaw : 0;
        var here = new Vector2(me.Body.Pos.X, me.Body.Pos.Z);
        Vector2 P(Vector3 p) => mid + (new Vector2(p.X, p.Z) - here).Rotated(rot) * px;
        bool In(Vector2 p) => MathF.Abs(p.X - mid.X) < size / 2 - 4 && MathF.Abs(p.Y - mid.Y) < size / 2 - 4;
        DrawRect(new(origin, new(size, size)), new Color(0, 0, 0, .5f));
        for (int j = 0; j < MapDef.Size; j++) for (int i = 0; i < MapDef.Size; i++)
        {
            if (!game.Map.Walkable(i, j)) continue;
            var q = P(MapDef.Center(i, j));
            if (!In(q)) continue;
            var ch = game.Map.At(i, j);
            DrawSetTransform(q, rot);
            DrawRect(new(new Vector2(-px, -px), new(px * 2.1f, px * 2.1f)), ch is 'A' or 'B' or 'P' ? new Color(.75f, .5f, .2f, .65f) : new Color(.6f, .62f, .66f, .5f));
            DrawSetTransform(Vector2.Zero);
        }
        foreach (var a in game.Actors)
        {
            if (!a.Alive || a == me || a.Team != me.Team && !game.CanSee(me, a)) continue;
            var q = P(a.Body.Pos); if (In(q)) DrawCircle(q, 3.5f, a.Team == me.Team ? new Color(.35f, .9f, .5f) : new Color(1, .25f, .2f));
        }
        if ((game.Planted ?? (me.Team == "T" ? game.Dropped : null)) is Vector3 bomb && In(P(bomb))) DrawCircle(P(bomb), 4, new Color(1, .8f, .1f));
        var f = Vector2.Up.Rotated(rot - me.Yaw);
        DrawColoredPolygon(new[] { mid + f * 8, mid + f.Rotated(2.5f) * 6, mid + f.Rotated(-2.5f) * 6 }, Colors.White);
    }

    void Scoreboard(Vector2 c)
    {
        var box = new Rect2(c.X - 280, 80, 560, 70 + game.Actors.Count * 26);
        DrawRect(box, new Color(0, 0, 0, .8f));
        Text("PLAYER", new(c.X - 250, 110), 14); Text("K", new(c.X + 80, 110), 14); Text("D", new(c.X + 140, 110), 14); Text("$", new(c.X + 200, 110), 14);
        float y = 140;
        foreach (var a in game.Actors.OrderBy(a => a.Team).ThenByDescending(a => a.Kills))
        {
            var color = (a.Team == "T" ? new Color(.95f, .75f, .35f) : new Color(.45f, .7f, 1)) with { A = a.Alive ? 1 : .45f };
            Text(a.Name, new(c.X - 250, y), 16, color); Text($"{a.Kills}", new(c.X + 80, y), 16, color); Text($"{a.Deaths}", new(c.X + 140, y), 16, color);
            if (a.Team == game.Player.Team) Text($"{a.Money}", new(c.X + 200, y), 16, color);
            y += 26;
        }
    }
}
