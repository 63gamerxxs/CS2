// Start screen: PLAY, LOADOUT, SETTINGS over a live 3D backdrop. Ui holds the shared widgets.
using System;
using System.Linq;
using Godot;
namespace Breachpoint;

public static class Ui
{
    public static readonly Color Accent = new(.96f, .66f, .14f);
    public static Action Click = () => { };

    static StyleBoxFlat Style(Color bg, Color border, int width = 0)
    {
        var s = new StyleBoxFlat { BgColor = bg, BorderColor = border, BorderWidthBottom = width };
        s.SetContentMarginAll(8);
        return s;
    }
    public static Button Button(string text, Action press, int size = 16, bool selected = false)
    {
        var b = new Button { Text = text, FocusMode = Control.FocusModeEnum.None };
        b.AddThemeFontSizeOverride("font_size", size);
        b.AddThemeStyleboxOverride("normal", Style(selected ? new(.3f, .22f, .08f, .95f) : new(.1f, .12f, .15f, .88f), Accent, selected ? 3 : 0));
        b.AddThemeStyleboxOverride("hover", Style(new(.18f, .2f, .25f, .95f), Accent, 3));
        b.AddThemeStyleboxOverride("pressed", Style(new(.35f, .26f, .1f, .95f), Accent, 3));
        b.AddThemeStyleboxOverride("disabled", Style(new(.08f, .08f, .09f, .7f), Accent));
        b.Pressed += () => { Click(); press(); };
        return b;
    }
    public static Label Label(string text, int size, Color? color = null)
    {
        var l = new Label { Text = text };
        l.AddThemeFontSizeOverride("font_size", size);
        if (color is Color c) l.AddThemeColorOverride("font_color", c);
        return l;
    }
    public static (Control, VBoxContainer) Window(string heading)
    {
        var root = new ColorRect { Color = new(0, 0, 0, .55f) };
        root.SetAnchorsAndOffsetsPreset(Control.LayoutPreset.FullRect);
        var centre = new CenterContainer(); root.AddChild(centre); centre.SetAnchorsAndOffsetsPreset(Control.LayoutPreset.FullRect);
        var panel = new PanelContainer(); panel.AddThemeStyleboxOverride("panel", Style(new(.06f, .07f, .09f, .96f), Accent, 3)); centre.AddChild(panel);
        var box = new VBoxContainer { CustomMinimumSize = new(360, 0) }; panel.AddChild(box);
        if (heading != "") box.AddChild(Label(heading, 28, Accent));
        return (root, box);
    }

    /// <summary>Tabbed list of every entry in Settings.All.</summary>
    public static Control SettingsPanel(Vector2 size)
    {
        var tabs = new TabContainer { CustomMinimumSize = size };
        foreach (var group in Settings.All.GroupBy(s => s.Tab))
        {
            var scroll = new ScrollContainer { Name = group.Key };
            var grid = new GridContainer { Columns = 3, SizeFlagsHorizontal = Control.SizeFlags.ExpandFill }; scroll.AddChild(grid);
            foreach (var s in group)
            {
                var name = Label(s.Label, 16); name.SizeFlagsHorizontal = Control.SizeFlags.ExpandFill; grid.AddChild(name);
                if (s.Options != null)
                {
                    Button b = null;
                    b = Button(s.Options[Settings.I(s.Key)], () => { Settings.Set(s.Key, (Settings.I(s.Key) + 1) % s.Options.Length); b.Text = s.Options[Settings.I(s.Key)]; });
                    b.CustomMinimumSize = new(300, 36); grid.AddChild(b); grid.AddChild(new Control());
                }
                else
                {
                    var value = Label($"{Settings.F(s.Key):0.##}", 16, Accent); value.CustomMinimumSize = new(50, 0);
                    var slider = new HSlider { MinValue = s.Min, MaxValue = s.Max, Step = s.Step, Value = Settings.F(s.Key), CustomMinimumSize = new(300, 36), Scrollable = false };
                    slider.ValueChanged += v => { Settings.Set(s.Key, (float)v); value.Text = $"{v:0.##}"; };
                    grid.AddChild(slider); grid.AddChild(value);
                }
            }
            tabs.AddChild(scroll);
        }
        return tabs;
    }
}

public partial class Menu : Control
{
    public Action<Mode, MapDef, string, AimDrill> Start;
    string tab = "PLAY", side = "CT", loadSlot = "primary"; int map; AimDrill drill;
    Control page; Node3D stage, gun; SubViewport preview; float time; Soldier soldier; Camera3D cam; Vector3 focus;

    public override void _Ready()
    {
        SetAnchorsAndOffsetsPreset(LayoutPreset.FullRect);
        // backdrop: the selected map with a soldier standing in it
        stage = new Node3D(); AddChild(stage);
        Backdrop();
        Show("PLAY");
    }

    void Backdrop()
    {
        foreach (var c in stage.GetChildren()) c.QueueFree();
        var def = Maps.All[map];
        var world = new World(); stage.AddChild(world); world.Build(def);
        stage.AddChild(new WorldEnvironment { Environment = Skies.Make(def.Theme) });
        var sun = new DirectionalLight3D { LightColor = def.Theme.Sun.Clamp() }; stage.AddChild(sun); sun.LookAtFromPosition(def.Theme.SunDir.Normalized() * 10, Vector3.Zero, Vector3.Up);
        soldier = Models.MakeSoldier(side, null);
        var at = MapDef.Center(15, 27); soldier.Root.Position = at; soldier.Root.Rotation = new(0, MathF.PI + .35f, 0); stage.AddChild(soldier.Root);
        cam = new Camera3D { Fov = 55 }; stage.AddChild(cam); focus = at; Aim(); cam.MakeCurrent();
    }

    // The soldier stands left of the Play column.
    void Aim() => cam.LookAtFromPosition(focus + new Vector3(1.3f, 1.5f, 3.1f), focus + new Vector3(1.3f, 1.05f, 0), Vector3.Up);

    public void Show(string next)
    {
        tab = next;
        page?.QueueFree(); page = new Control(); AddChild(page); page.SetAnchorsAndOffsetsPreset(LayoutPreset.FullRect); page.MouseFilter = MouseFilterEnum.Ignore;
        gun = null; preview = null;
        var shade = new ColorRect { Color = new(.02f, .03f, .05f, tab == "PLAY" ? .25f : .72f), MouseFilter = MouseFilterEnum.Ignore }; page.AddChild(shade); shade.SetAnchorsAndOffsetsPreset(LayoutPreset.FullRect);
        if (tab == "PLAY") page.AddChild(new ColorRect { Color = new(.02f, .03f, .05f, .7f), Position = new(Size.X - 640, 72), Size = new(630, Size.Y - 80), MouseFilter = MouseFilterEnum.Ignore });
        var bar = new HBoxContainer { Position = new(20, 14) }; page.AddChild(bar);
        var logo = Ui.Label("BREACHPOINT   ", 30, Ui.Accent); bar.AddChild(logo);
        foreach (var t in new[] { "PLAY", "LOADOUT", "SETTINGS" }) bar.AddChild(Ui.Button($"  {t}  ", () => Show(t), 20, t == tab));
        bar.AddChild(Ui.Button("  QUIT  ", () => GetTree().Quit(), 20));
        if (tab == "PLAY") Play(); else if (tab == "LOADOUT") LoadoutPage(); else SettingsPage();
    }

    VBoxContainer Column(float x, float width)
    {
        var scroll = new ScrollContainer { Position = new(x, 80), Size = new(width, Size.Y - 90), HorizontalScrollMode = ScrollContainer.ScrollMode.Disabled }; page.AddChild(scroll);
        var box = new VBoxContainer { SizeFlagsHorizontal = SizeFlags.ExpandFill }; scroll.AddChild(box);
        return box;
    }
    HBoxContainer Row(VBoxContainer parent) { var r = new HBoxContainer(); parent.AddChild(r); return r; }

    void Play()
    {
        var box = Column(Size.X - 620, 600);
        box.AddChild(Ui.Label("MAP", 16, Ui.Accent));
        var maps = Row(box);
        for (int i = 0; i < Maps.All.Length - 1; i++) { int k = i; maps.AddChild(Ui.Button(Maps.All[i].Name, () => { map = k; Backdrop(); Show("PLAY"); }, 16, i == map)); }
        box.AddChild(Ui.Label(Maps.All[map].Blurb, 14));
        var sides = Row(box); sides.AddChild(Ui.Label("SIDE  ", 16, Ui.Accent));
        foreach (var t in new[] { "CT", "T" }) sides.AddChild(Ui.Button(Game.SideName(t), () => { side = t; Backdrop(); Show("PLAY"); }, 16, t == side));
        var diff = Settings.All.First(s => s.Key == "bots").Options;
        var bots = Row(box); bots.AddChild(Ui.Label("BOTS  ", 16, Ui.Accent));
        for (int i = 0; i < diff.Length; i++) { int k = i; bots.AddChild(Ui.Button(diff[i], () => { Settings.Set("bots", k); Show("PLAY"); }, 16, i == Settings.I("bots"))); }
        box.AddChild(Ui.Button("COMPETITIVE  ·  5v5 bomb defusal with bots", () => Start(Mode.Competitive, Maps.All[map], side, drill), 20));
        box.AddChild(Ui.Button("DEATHMATCH  ·  instant respawn with bots", () => Start(Mode.Deathmatch, Maps.All[map], side, drill), 20));
        box.AddChild(Ui.Button("PRACTICE ALONE  ·  no bots, free weapons, target dummies", () => Start(Mode.Practice, Maps.All[map], side, drill), 20));
        box.AddChild(Ui.Label("AIM TRAINER", 16, Ui.Accent));
        var aim = Row(box);
        foreach (var d in Enum.GetValues<AimDrill>()) aim.AddChild(Ui.Button($"{d}  ·  best {Settings.Best("aim_" + d):0}", () => Start(Mode.Aim, Maps.All[^1], side, d), 18));
    }

    void LoadoutPage()
    {
        var box = Column(20, 330);
        box.AddChild(Ui.Label("Used in Deathmatch and Practice", 14));
        var slots = Row(box);
        foreach (var s in new[] { "primary", "secondary" }) slots.AddChild(Ui.Button(s.ToUpper(), () => { loadSlot = s; Show("LOADOUT"); }, 16, s == loadSlot));
        var chosen = Rules.Weapons[Settings.Loadout(loadSlot, loadSlot == "primary" ? "vk47" : "p9")];
        foreach (var w in Rules.List.Where(w => w.Kind != Kind.Melee && (w.Slot == 1) == (loadSlot == "secondary")))
            box.AddChild(Ui.Button(w.Name, () => { Settings.SetLoadout(loadSlot, w.Id); Show("LOADOUT"); }, 16, w == chosen));

        var holder = new SubViewportContainer { Position = new(370, 90), Size = new(Size.X - 390, Size.Y - 230), Stretch = true }; page.AddChild(holder);
        preview = new SubViewport { OwnWorld3D = true, TransparentBg = true }; holder.AddChild(preview);
        gun = new Node3D(); preview.AddChild(gun);
        var model = Models.Weapon(chosen); gun.AddChild(model); model.Position = new(0, 0, chosen.Slot == 1 ? .05f : .2f);
        var cam = new Camera3D { Projection = Camera3D.ProjectionType.Orthogonal, Size = chosen.Slot == 1 ? .42f : .8f, Position = new(3, .02f, 0), Rotation = new(0, MathF.PI / 2, 0) }; preview.AddChild(cam);
        preview.AddChild(new DirectionalLight3D { Rotation = new(-.8f, 1.2f, 0), LightEnergy = 1.3f });
        preview.AddChild(new WorldEnvironment { Environment = new Godot.Environment { BackgroundMode = Godot.Environment.BGMode.ClearColor, AmbientLightSource = Godot.Environment.AmbientSource.Color, AmbientLightColor = new(.6f, .65f, .75f) } });
        var stats = Ui.Label($"{chosen.Name}    ${chosen.Price}\nDamage {chosen.Damage}{(chosen.Pellets > 1 ? $" x {chosen.Pellets}" : "")}    Fire rate {chosen.Rpm} rpm\nMagazine {chosen.Mag} / {chosen.Reserve}    Reload {chosen.Reload}s", 18);
        stats.Position = new(390, Size.Y - 130); page.AddChild(stats);
    }

    void SettingsPage()
    {
        var box = new VBoxContainer { Position = new(20, 76) }; page.AddChild(box);
        box.AddChild(Ui.SettingsPanel(new Vector2(Size.X - 40, Size.Y - 150)));
        box.AddChild(Ui.Button("RESET TO DEFAULTS", () => { Settings.Reset(); Show("SETTINGS"); }, 16));
    }

    public override void _Process(double delta)
    {
        time += (float)delta;
        if (soldier != null && IsInstanceValid(soldier.Root)) Models.Animate(soldier, time, 0, 0, 0, MathF.Sin(time * .6f) * .05f, 0, 0, 0, 0);
        if (gun != null) gun.Rotation = new(0, MathF.Sin(time * .7f) * .6f, 0);
    }
}
