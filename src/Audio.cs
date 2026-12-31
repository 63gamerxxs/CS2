// Every sound is synthesised sample by sample at start-up. No audio files. Voices are pooled.
using System;
using System.Collections.Generic;
using Godot;
namespace Breachpoint;

public partial class Audio : Node
{
    const int Rate = 22050;
    delegate float Synth(float t, float noise, float low);
    static Dictionary<string, AudioStreamWav> bank;
    readonly AudioStreamPlayer[] flat = new AudioStreamPlayer[12];
    readonly AudioStreamPlayer3D[] placed = new AudioStreamPlayer3D[20];
    int nextFlat, nextPlaced;

    static float Env(float t, float decay) => MathF.Exp(-t / decay);
    static float Sine(float f, float t) => MathF.Sin(MathF.Tau * f * t);
    static (float, Synth) Shot(float len, float crack, float body, float f, float tail) => (len, (t, n, lp) =>
        n * Env(t, crack) * .8f + lp * Env(t, body) * 2.2f + Sine(f * MathF.Max(.2f, 1 - t * 1.5f), t) * Env(t, body * .7f) * .7f + lp * Env(t, tail) * .35f);
    static (float, Synth) Clicks(float len, params float[] atFreq) => (len, (t, n, lp) =>
    {
        float s = 0;
        for (int i = 0; i < atFreq.Length; i += 2) if (t >= atFreq[i]) s += (n * .5f + Sine(atFreq[i + 1], t - atFreq[i]) * .5f) * Env(t - atFreq[i], .012f);
        return s * .8f;
    });
    static (float, Synth) Chord(float len, float gap, params float[] notes) => (len, (t, n, lp) =>
    {
        float s = 0;
        for (int i = 0; i < notes.Length; i++) if (t > i * gap) s += Sine(notes[i], t) * Env(t - i * gap, .25f) * .22f;
        return s;
    });

    static void Synthesize()
    {
        var sounds = new Dictionary<string, (float len, Synth f)>
        {
            ["pistol"] = Shot(.35f, .012f, .04f, 180, .12f), ["magnum"] = Shot(.6f, .016f, .09f, 95, .22f), ["smg"] = Shot(.25f, .01f, .03f, 210, .08f),
            ["ak"] = Shot(.5f, .016f, .07f, 110, .18f), ["rifle"] = Shot(.45f, .013f, .055f, 145, .16f), ["shotgun"] = Shot(.7f, .03f, .12f, 75, .25f),
            ["sniper"] = Shot(1.3f, .02f, .16f, 60, .5f), ["lmg"] = Shot(.4f, .016f, .07f, 90, .12f), ["silenced"] = (.2f, (t, n, lp) => (n - lp) * Env(t, .018f) * .45f + lp * Env(t, .04f)),
            ["knife"] = (.22f, (t, n, lp) => (n - lp) * MathF.Pow(MathF.Sin(MathF.PI * MathF.Min(1, t / .22f)), 3) * .35f),
            ["dry"] = Clicks(.08f, 0, 2400), ["reload"] = Clicks(1.4f, .15f, 900, .21f, 600, .8f, 700, 1.15f, 1800, 1.24f, 1100), ["draw"] = Clicks(.3f, .02f, 800, .14f, 1500),
            ["step"] = (.14f, (t, n, lp) => lp * Env(t, .025f) * 1.3f), ["land"] = (.25f, (t, n, lp) => lp * Env(t, .05f) * 2 + Sine(80, t) * Env(t, .06f) * .5f),
            ["jump"] = (.12f, (t, n, lp) => lp * Env(t, .04f)),
            ["hit"] = (.07f, (t, n, lp) => (Sine(1500, t) + n * .4f) * Env(t, .012f) * .6f), ["head"] = (.4f, (t, n, lp) => (Sine(2350, t) + Sine(3520, t) * .5f) * Env(t, .08f) * .45f),
            ["hurt"] = (.2f, (t, n, lp) => (lp * 2 + Sine(120, t)) * Env(t, .05f) * .7f), ["beep"] = (.09f, (t, n, lp) => Sine(1850, t) * Env(t, .06f) * .5f),
            ["plant"] = Clicks(.7f, 0, 1300, .15f, 1500, .3f, 1700, .45f, 2100), ["defuse"] = Clicks(.5f, 0, 2600, .12f, 2000, .3f, 2800),
            ["explode"] = (2.4f, (t, n, lp) => MathF.Tanh((lp * 5 + Sine(48, t) * 1.5f + n * Env(t, .08f)) * Env(t, .55f))),
            ["flash"] = (2, (t, n, lp) => n * Env(t, .03f) + Sine(3900, t) * Env(t, .8f) * .25f),
            ["smoke"] = (1.6f, (t, n, lp) => (n - lp) * MathF.Min(1, t * 8) * Env(t, .6f) * .3f),
            ["fire"] = (2.0f, (t, n, lp) => (lp * 1.5f + (n > .96f ? .6f : 0)) * MathF.Min(1, t * 6) * MathF.Min(1, (2 - t) * 3)),
            ["bounce"] = Clicks(.1f, 0, 1700), ["buy"] = Clicks(.2f, 0, 2200, .06f, 3000), ["click"] = Clicks(.05f, 0, 1900),
            ["win"] = Chord(1.1f, .14f, 523, 659, 784, 1046), ["lose"] = Chord(1.1f, .18f, 440, 370, 311, 220),
        };
        bank = new();
        var rand = new Random(1);
        foreach (var (name, s) in sounds)
        {
            int count = (int)(s.len * Rate); var data = new byte[count * 2]; float low = 0;
            for (int i = 0; i < count; i++)
            {
                float n = (float)rand.NextDouble() * 2 - 1; low += (n - low) * .16f;
                float v = Math.Clamp(s.f(i / (float)Rate, n, low), -1, 1) * MathF.Min(1, (count - i) / 100f);
                short q = (short)(v * 32000); data[i * 2] = (byte)q; data[i * 2 + 1] = (byte)(q >> 8);
            }
            bank[name] = new AudioStreamWav { Format = AudioStreamWav.FormatEnum.Format16Bits, MixRate = Rate, Data = data };
        }
    }

    public override void _Ready()
    {
        if (bank == null) Synthesize();
        for (int i = 0; i < flat.Length; i++) AddChild(flat[i] = new AudioStreamPlayer());
        for (int i = 0; i < placed.Length; i++) AddChild(placed[i] = new AudioStreamPlayer3D { UnitSize = 6, MaxDistance = 70 });
    }

    static float Volume(string name) => Settings.F("vol_master") * Settings.F(name is "step" or "land" or "jump" ? "vol_steps" : name is "click" or "buy" or "win" or "lose" ? "vol_ui" : "vol_sfx");

    public void Play(string name, float vol = 1, Vector3? at = null, float pitch = 1)
    {
        float v = vol * Volume(name);
        if (v < .01f) return;
        float p = pitch * (.96f + GD.Randf() * .08f);
        if (at is Vector3 pos)
        {
            var s = placed[nextPlaced++ % placed.Length];
            s.Stream = bank[name]; s.Position = pos; s.VolumeDb = Mathf.LinearToDb(v); s.PitchScale = p; s.Play();
        }
        else
        {
            var s = flat[nextFlat++ % flat.Length];
            s.Stream = bank[name]; s.VolumeDb = Mathf.LinearToDb(v); s.PitchScale = p; s.Play();
        }
    }
}
