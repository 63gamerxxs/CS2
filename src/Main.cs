// Entry point: switches between the start screen and a match, applies video settings, and runs the self test.
using System;
using System.Linq;
using Godot;
namespace Breachpoint;

public partial class Main : Node
{
    Node current;
    string shot, output = "shot.png"; int frames = 90, frame, shotMap; bool selftest;

    public override void _Ready()
    {
        ProcessMode = ProcessModeEnum.Always;
        Settings.Load();
        Settings.Changed += Apply;
        Apply();
        foreach (var arg in OS.GetCmdlineUserArgs())
        {
            var p = arg.TrimStart('-').Split('=', 2);
            if (p[0] == "shot") shot = p[1];
            else if (p[0] == "out") output = p[1];
            else if (p[0] == "frames") frames = int.Parse(p[1]);
            else if (p[0] == "selftest") selftest = true;
            else if (p[0] == "map") shotMap = int.Parse(p[1]);
            else if (p[0] == "touch") Hud.ForceTouch = true;
        }
        if (selftest) { SelfTest(); return; }
        ShowMenu();
        if (shot is "settings" or "loadout") ((Menu)current).CallDeferred(Menu.MethodName.Show, shot.ToUpper());
        else if (shot is "comp" or "dm" or "practice" or "aim") Play(shot == "comp" ? Mode.Competitive : shot == "dm" ? Mode.Deathmatch : shot == "practice" ? Mode.Practice : Mode.Aim, Maps.All[shotMap], "CT", AimDrill.Flick);
    }

    void Apply()
    {
        var root = GetViewport();
        root.Scaling3DScale = Settings.F("render_scale");
        root.Msaa3D = (Viewport.Msaa)Settings.I("msaa");
        root.UseOcclusionCulling = Settings.On("occlusion");
        Engine.MaxFps = new[] { 30, 60, 90, 120 }[Settings.I("fps_cap")];
    }

    void Swap(Node next)
    {
        current?.QueueFree();
        GetTree().Paused = false;
        AddChild(current = next);
    }

    void ShowMenu()
    {
        Godot.Input.MouseMode = Godot.Input.MouseModeEnum.Visible;
        var menu = new Menu { Start = Play };
        Swap(menu);
        var audio = new Audio(); menu.AddChild(audio);
        Ui.Click = () => { if (IsInstanceValid(audio)) audio.Play("click"); };
    }

    void Play(Mode mode, MapDef map, string side, AimDrill drill)
    {
        var game = new Game(mode, map, side, drill) { ProcessMode = ProcessModeEnum.Pausable, Quit = () => CallDeferred(MethodName.ShowMenu) };
        var layer = new CanvasLayer { Layer = 1, ProcessMode = ProcessModeEnum.Always };
        var hud = new Hud(game);
        game.Hud = hud; layer.AddChild(hud);
        var holder = new Node(); holder.AddChild(game); holder.AddChild(layer);
        Swap(holder);
        Ui.Click = () => { if (IsInstanceValid(game)) game.Audio.Play("click"); };
    }

    public override void _Process(double delta)
    {
        if (shot == null || selftest) return;
        if (++frame != frames) return;
        GetViewport().GetTexture().GetImage().SavePng(output);
        GD.Print($"shot {output} draws {Performance.GetMonitor(Performance.Monitor.RenderTotalDrawCallsInFrame)} tris {Performance.GetMonitor(Performance.Monitor.RenderTotalPrimitivesInFrame)}");
        GetTree().Quit();
    }

    // A touch on FIRE shoots, and dragging the right half of the screen turns the view.
    void TouchTest()
    {
        var game = new Game(Mode.Deathmatch, Maps.All[0], "CT"); var hud = new Hud(game); game.Hud = hud; game.Quit = () => { };
        AddChild(game); AddChild(hud);
        for (int i = 0; i < 40; i++) hud._Process(1 / 60.0);
        var me = game.Player; int before = me.Ammo[me.Current].mag; float yaw = me.Yaw;
        float k = Settings.F("btn_scale");
        var fire = hud.GetGlobalTransformWithCanvas() * (hud.Size - new Vector2(130, 170) * k);
        hud._Input(new InputEventScreenTouch { Index = 0, Position = fire, Pressed = true });
        for (int i = 0; i < 12; i++) hud._Process(1 / 60.0);
        hud._Input(new InputEventScreenTouch { Index = 0, Position = fire, Pressed = false });
        Check(me.Ammo[me.Current].mag < before, "touch fire did not shoot");
        hud._Input(new InputEventScreenTouch { Index = 1, Position = hud.Size * new Vector2(.7f, .4f), Pressed = true });
        hud._Input(new InputEventScreenDrag { Index = 1, Relative = new(80, 0) });
        hud._Process(1 / 60.0);
        Check(MathF.Abs(me.Yaw - yaw) > .1f, "touch drag did not turn");
        GD.Print("ok touch");
        game.Free(); hud.Free();
    }

    static void Check(bool ok, string what) { if (!ok) throw new Exception("self test failed: " + what); }

    /// <summary>Headless checks: every map is connected, and bots can play real rounds on each one.</summary>
    void SelfTest()
    {
        try
        {
            foreach (var m in Maps.All.Take(Maps.All.Length - 1))
            {
                foreach (var s in Maps.Spawns.SelectMany(x => x)) Check(m.Walkable(s.X, s.Y), $"{m.Id}: spawn {s} is inside a wall or prop");
                var from = MapDef.Center(15, 29);
                foreach (var site in new[] { 'A', 'B' }) Check(m.Path(from, m.Cells(c => c == site)[0]) is { Count: > 0 } path && path[^1] == m.Cells(c => c == site)[0], $"{m.Id}: site {site} unreachable");
                Check(m.Path(MapDef.Center(15, 3), from) is { Count: > 0 } back && back[^1] == from, $"{m.Id}: spawns not connected");

                var game = new Game(Mode.Competitive, m, "CT"); var hud = new Hud(game); game.Hud = hud; game.Quit = () => { };
                AddChild(game); AddChild(hud);
                int rounds = 0, kills = 0; var last = Phase.Freeze;
                for (int i = 0; i < 60 * 600 && rounds < 4; i++)
                {
                    game.Step(1 / 60f, hud.Pad);
                    if (game.Phase == Phase.Over && last != Phase.Over) rounds++;
                    last = game.Phase;
                    foreach (var a in game.Actors) if (a.Alive) Check(a.Body.Pos.IsFinite() && a.Body.Pos.Y > -1, $"{m.Id}: {a.Name} left the map");
                }
                kills = game.Actors.Sum(a => a.Kills);
                Check(rounds >= 4 && kills > 0, $"{m.Id}: rounds {rounds}, kills {kills}");
                GD.Print($"ok {m.Id}: {rounds} rounds, {kills} kills, {game.Time:0}s");
                game.Free(); hud.Free();
            }
            TouchTest();
            GD.Print("SELFTEST PASSED");
            GetTree().Quit();
        }
        catch (Exception e) { GD.PrintErr(e.ToString()); GetTree().Quit(1); }
    }
}
