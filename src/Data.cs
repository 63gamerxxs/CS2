// Weapons, rules and saved settings.
using System;
using System.Collections.Generic;
using System.Linq;
using Godot;
namespace Breachpoint;

public enum Kind { Melee, Pistol, Smg, Heavy, Rifle, Sniper }

public sealed record Weapon(string Id, string Name, Kind Kind, int Price, float Damage, float Rpm, int Mag, int Reserve,
    float Reload, float Spread, float Recoil, float ArmorPen, int Kill, float Speed)
{
    public bool Auto { get; init; }
    public int Pellets { get; init; } = 1;
    public string Side { get; init; }          // null = both teams
    public int Zoom { get; init; }             // number of zoom levels
    public bool Silenced { get; init; }
    public string Model { get; init; }         // model family used by Models.cs
    public int Slot => Kind == Kind.Melee ? 2 : Kind == Kind.Pistol ? 1 : 0;
}

public static class Rules
{
    public static readonly Weapon[] List =
    {
        new("knife", "Combat Knife", Kind.Melee, 0, 55, 100, 1, 0, 0, 0, 0, 1, 1500, 1.08f) { Model = "knife" },

        new("p9", "P-9", Kind.Pistol, 200, 28, 400, 17, 85, 2.2f, .012f, .014f, .5f, 300, 1) { Model = "p9" },
        new("s45", "S-45 Suppressed", Kind.Pistol, 200, 35, 350, 12, 48, 2.2f, .008f, .016f, .55f, 300, 1) { Model = "p9", Silenced = true },
        new("twin", "Twin Nines", Kind.Pistol, 300, 27, 500, 30, 90, 3.2f, .022f, .016f, .57f, 300, 1) { Model = "p9" },
        new("tk9", "TK-9", Kind.Pistol, 500, 33, 500, 18, 90, 2.5f, .018f, .022f, .9f, 300, 1) { Model = "tk9" },
        new("magnum", "Hawk .50", Kind.Pistol, 700, 63, 260, 7, 35, 2.2f, .011f, .06f, .93f, 300, .98f) { Model = "magnum" },

        new("mac", "Viper-10", Kind.Smg, 1050, 29, 800, 30, 100, 2.6f, .026f, .014f, .58f, 600, 1) { Model = "tk9", Auto = true },
        new("smg", "MX-9", Kind.Smg, 1250, 26, 857, 30, 120, 2.1f, .020f, .011f, .6f, 600, .99f) { Model = "smg", Auto = true },
        new("ump", "Courier .45", Kind.Smg, 1200, 35, 666, 25, 100, 3.5f, .018f, .016f, .65f, 600, .96f) { Model = "smg", Auto = true },
        new("p50", "Hornet 50", Kind.Smg, 2350, 26, 857, 50, 100, 3.3f, .018f, .010f, .69f, 300, .96f) { Model = "bullpup", Auto = true },

        new("shotgun", "Breacher 12", Kind.Heavy, 1050, 26, 68, 8, 32, 3, .07f, .08f, .5f, 900, .92f) { Model = "shotgun", Pellets = 9 },
        new("auto12", "XS Auto-12", Kind.Heavy, 2000, 20, 240, 7, 32, 3.4f, .065f, .05f, .8f, 900, .9f) { Model = "shotgun", Pellets = 6, Auto = true },
        new("lmg", "Anvil LMG", Kind.Heavy, 5200, 32, 750, 100, 200, 5.7f, .016f, .016f, .8f, 300, .78f) { Model = "lmg", Auto = true },

        new("lynx", "Lynx AR", Kind.Rifle, 1800, 30, 666, 35, 90, 3, .009f, .018f, .775f, 300, .87f) { Model = "cr4", Auto = true, Side = "T" },
        new("bastion", "Bastion F1", Kind.Rifle, 2050, 30, 800, 25, 90, 3.3f, .008f, .016f, .7f, 300, .9f) { Model = "bullpup", Auto = true, Side = "CT" },
        new("vk47", "VK-47", Kind.Rifle, 2700, 36, 600, 30, 90, 2.4f, .006f, .022f, .775f, 300, .86f) { Model = "vk47", Auto = true, Side = "T" },
        new("cr4", "CR-4", Kind.Rifle, 3100, 33, 666, 30, 90, 3.1f, .005f, .018f, .7f, 300, .9f) { Model = "cr4", Auto = true, Side = "CT" },
        new("cr4s", "CR-4 Suppressed", Kind.Rifle, 2900, 33, 600, 20, 80, 3.1f, .004f, .015f, .7f, 300, .9f) { Model = "cr4", Auto = true, Side = "CT", Silenced = true },
        new("ax3", "AX-3 Scoped", Kind.Rifle, 3300, 30, 600, 30, 90, 3.8f, .004f, .016f, .9f, 300, .85f) { Model = "bullpup", Auto = true, Zoom = 1 },

        new("sr7", "SR-7 Scout", Kind.Sniper, 1700, 88, 48, 10, 90, 3.7f, .05f, .04f, .85f, 300, .96f) { Model = "lr50", Zoom = 2 },
        new("lr50", "LR-50", Kind.Sniper, 4750, 115, 41, 5, 30, 3.7f, .08f, .09f, .975f, 100, .8f) { Model = "lr50", Zoom = 2 },
        new("dsr", "DSR Auto", Kind.Sniper, 5000, 80, 240, 20, 90, 4.3f, .06f, .045f, .825f, 300, .86f) { Model = "lr50", Zoom = 2 },
    };
    public static readonly Dictionary<string, Weapon> Weapons = List.ToDictionary(w => w.Id);

    public static readonly (string Id, string Name, int Price, string Side, int Max)[] Gear =
    {
        ("armor", "Kevlar + Helmet", 1000, null, 1), ("kit", "Defuse Kit", 400, "CT", 1),
        ("he", "HE Grenade", 300, null, 1), ("flash", "Flashbang", 200, null, 2), ("smoke", "Smoke", 300, null, 1),
        ("fire", "Incendiary", 500, null, 1),
    };

    public const float Freeze = 10, Round = 115, Bomb = 40, Plant = 3.2f, Defuse = 10, DefuseKit = 5, Over = 5;
    public const int MaxMoney = 16000, StartMoney = 800;

    public static int Damage(Weapon w, float dist, string part, bool armored)
    {
        float d = w.Damage * MathF.Pow(w.Kind == Kind.Heavy && w.Pellets > 1 ? .9f : .985f, dist / (w.Pellets > 1 ? 2 : 10));
        if (part == "head") d *= w.Kind == Kind.Melee ? 1.5f : 4;
        else if (part == "legs") d *= .75f;
        if (armored && part != "legs" && w.Kind != Kind.Melee) d *= w.ArmorPen;
        return (int)MathF.Round(d);
    }
    public static int ClampMoney(int m) => Math.Clamp(m, 0, MaxMoney);
    public static int LossBonus(int streak) => 1400 + 500 * Math.Clamp(streak - 1, 0, 4);
}

public sealed class Setting
{
    public string Tab, Key, Label; public float Min, Max, Step, Default; public string[] Options;
}

public static class Settings
{
    static Setting S(string tab, string key, string label, float def, float min, float max, float step) => new() { Tab = tab, Key = key, Label = label, Default = def, Min = min, Max = max, Step = step };
    static Setting B(string tab, string key, string label, bool def) => new() { Tab = tab, Key = key, Label = label, Default = def ? 1 : 0, Options = new[] { "Off", "On" } };
    static Setting O(string tab, string key, string label, int def, params string[] options) => new() { Tab = tab, Key = key, Label = label, Default = def, Options = options };

    public static readonly Setting[] All =
    {
        S("Game", "fov", "Field of view", 75, 60, 95, 1), S("Game", "hud_scale", "HUD scale", 1, .8f, 1.3f, .05f),
        S("Game", "radar_zoom", "Radar zoom", 1, 1, 2.5f, .1f), B("Game", "radar_rotate", "Radar rotates with you", false),
        B("Game", "show_fps", "Show FPS", false), B("Game", "auto_hop", "Easy bunny hop (turn to air strafe)", true),
        S("Game", "rounds", "Rounds to win", 9, 3, 13, 1), O("Game", "bots", "Bot difficulty", 1, "Easy", "Normal", "Hard", "Expert"),

        S("Crosshair", "ch_size", "Length", 7, 1, 20, 1), S("Crosshair", "ch_gap", "Gap", 4, -2, 14, 1), S("Crosshair", "ch_thick", "Thickness", 2, 1, 6, 1),
        O("Crosshair", "ch_color", "Colour", 0, "Green", "Yellow", "Cyan", "Red", "White", "Pink"), S("Crosshair", "ch_alpha", "Opacity", 1, .2f, 1, .05f),
        B("Crosshair", "ch_dot", "Centre dot", false), B("Crosshair", "ch_outline", "Outline", true), B("Crosshair", "ch_dynamic", "Dynamic (spreads when moving)", true),

        S("Viewmodel", "vm_fov", "Viewmodel FOV", 58, 45, 72, 1), S("Viewmodel", "vm_x", "Offset X", 0, -2.5f, 2.5f, .1f), S("Viewmodel", "vm_y", "Offset Y", 0, -2.5f, 2.5f, .1f),
        S("Viewmodel", "vm_z", "Offset Z", 0, -2.5f, 2.5f, .1f), B("Viewmodel", "left_hand", "Left handed", false), S("Viewmodel", "vm_bob", "Weapon bob", 1, 0, 2, .1f),

        S("Audio", "vol_master", "Master volume", .8f, 0, 1, .05f), S("Audio", "vol_sfx", "Game effects", 1, 0, 1, .05f),
        S("Audio", "vol_steps", "Footsteps", 1, 0, 1, .05f), S("Audio", "vol_ui", "Menu and radio", .7f, 0, 1, .05f),

        S("Video", "render_scale", "Render resolution", 1, .5f, 1, .05f), O("Video", "msaa", "Anti-aliasing", 1, "Off", "2x", "4x"),
        O("Video", "fps_cap", "Frame rate limit", 1, "30", "60", "90", "120"), S("Video", "brightness", "Brightness", 1, .7f, 1.5f, .05f),
        B("Video", "shadows", "Character shadows", true), B("Video", "occlusion", "Occlusion culling", true),

        S("Controls", "sens", "Look sensitivity", 1.2f, .2f, 3, .05f), S("Controls", "zoom_sens", "Zoom sensitivity", 1, .2f, 2, .05f),
        B("Controls", "invert_y", "Invert look up/down", false), B("Controls", "aim_assist", "Aim assist", true), B("Controls", "auto_fire", "Auto fire on target", false),
        S("Controls", "btn_scale", "Button size", 1, .7f, 1.4f, .05f), S("Controls", "btn_alpha", "Button opacity", .55f, .2f, 1, .05f),
        B("Controls", "left_fire", "Left-side fire button", true), B("Controls", "gyro", "Gyroscope aiming", false),
    };

    static readonly Dictionary<string, float> values = All.ToDictionary(s => s.Key, s => s.Default);
    static readonly ConfigFile file = new();
    public static event Action Changed;

    public static void Load()
    {
        if (file.Load("user://settings.cfg") != Error.Ok) return;
        foreach (var s in All) values[s.Key] = Math.Clamp((float)file.GetValue("s", s.Key, s.Default), s.Options != null ? 0 : s.Min, s.Options != null ? s.Options.Length - 1 : s.Max);
    }
    public static float F(string key) => values[key];
    public static int I(string key) => (int)values[key];
    public static bool On(string key) => values[key] > .5f;
    public static void Set(string key, float v)
    {
        values[key] = v; file.SetValue("s", key, v); file.Save("user://settings.cfg"); Changed?.Invoke();
    }
    public static void Reset() { foreach (var s in All) Set(s.Key, s.Default); }
    public static string Loadout(string slot, string fallback) => (string)file.GetValue("loadout", slot, fallback);
    public static void SetLoadout(string slot, string id) { file.SetValue("loadout", slot, id); file.Save("user://settings.cfg"); }
    public static float Best(string mode) => (float)file.GetValue("best", mode, 0f);
    public static void SetBest(string mode, float v) { file.SetValue("best", mode, v); file.Save("user://settings.cfg"); }
}
