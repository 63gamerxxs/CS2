// Pooled effects: tracers, bullet holes, sprite particles (sparks, blood, smoke, fire, flashes) and casings.
using System;
using Godot;
namespace Breachpoint;

public partial class Fx : Node3D
{
    sealed class P { public Sprite3D S; public Vector3 Vel; public float Life, Max, Grow, Gravity, Alpha; }
    sealed class M { public MeshInstance3D Node; public Vector3 Vel; public float Life; }
    readonly P[] sprites = new P[260];
    readonly M[] tracers = new M[24], casings = new M[30];
    readonly MeshInstance3D[] decals = new MeshInstance3D[80];
    int iSprite, iTracer, iCasing, iDecal;

    static StandardMaterial3D Flat(Color c, bool blend = false) => new() { AlbedoColor = c, ShadingMode = BaseMaterial3D.ShadingModeEnum.Unshaded, Transparency = blend ? BaseMaterial3D.TransparencyEnum.Alpha : BaseMaterial3D.TransparencyEnum.Disabled };

    public override void _Ready()
    {
        var soft = Textures.Soft();
        for (int i = 0; i < sprites.Length; i++)
        {
            var s = new Sprite3D { Texture = soft, Billboard = BaseMaterial3D.BillboardModeEnum.Enabled, Shaded = false, Visible = false, Transparent = true };
            AddChild(s); sprites[i] = new P { S = s };
        }
        var tracer = new BoxMesh { Size = new(.012f, .012f, 1), Material = Flat(new Color(1, .85f, .45f, .75f), true) };
        var casing = new BoxMesh { Size = new(.012f, .012f, .035f), Material = Flat(new Color(.8f, .62f, .25f)) };
        for (int i = 0; i < tracers.Length; i++) { AddChild((tracers[i] = new M { Node = new MeshInstance3D { Mesh = tracer, Visible = false } }).Node); }
        for (int i = 0; i < casings.Length; i++) { AddChild((casings[i] = new M { Node = new MeshInstance3D { Mesh = casing, Visible = false } }).Node); }
        var hole = new QuadMesh { Size = new(.08f, .08f), Material = new StandardMaterial3D { AlbedoTexture = soft, AlbedoColor = new Color(.02f, .02f, .02f, .9f), Transparency = BaseMaterial3D.TransparencyEnum.Alpha, ShadingMode = BaseMaterial3D.ShadingModeEnum.Unshaded } };
        for (int i = 0; i < decals.Length; i++) AddChild(decals[i] = new MeshInstance3D { Mesh = hole, Visible = false });
    }

    void Puff(Vector3 at, Vector3 vel, Color c, float size, float life, float grow = 0, float gravity = 0)
    {
        var p = sprites[iSprite++ % sprites.Length];
        p.S.Position = at; p.S.Modulate = c; p.S.PixelSize = size / Textures.SoftSize; p.S.Visible = true;
        p.Vel = vel; p.Life = p.Max = life; p.Grow = grow; p.Gravity = gravity; p.Alpha = c.A;
    }
    static Vector3 Jitter(float s) => new((GD.Randf() - .5f) * s, (GD.Randf() - .5f) * s, (GD.Randf() - .5f) * s);

    public void Tracer(Vector3 a, Vector3 b)
    {
        float len = a.DistanceTo(b); if (len < .5f) return;
        var t = tracers[iTracer++ % tracers.Length];
        t.Node.Transform = new Transform3D(Basis.LookingAt((b - a) / len, MathF.Abs((b - a).Y / len) > .99f ? Vector3.Right : Vector3.Up).Scaled(Vector3.One), (a + b) / 2);
        t.Node.Basis = t.Node.Basis * Basis.FromScale(new(1, 1, len));
        t.Node.Visible = true; t.Life = .05f;
    }
    public void Impact(Vector3 at, Vector3 n)
    {
        var d = decals[iDecal++ % decals.Length];
        d.Position = at + n * .008f;
        d.Basis = Basis.LookingAt(-n, MathF.Abs(n.Y) > .9f ? Vector3.Right : Vector3.Up);
        d.Visible = true;
        for (int i = 0; i < 4; i++) Puff(at, n * 1.5f + Jitter(2), new Color(1, .8f, .4f), .04f, .2f, 0, 6);
        Puff(at, n * .4f, new Color(.7f, .65f, .55f, .5f), .18f, .5f, .6f);
    }
    public void Blood(Vector3 at) { for (int i = 0; i < 6; i++) Puff(at, Jitter(2.2f), new Color(.55f, .02f, .02f, .9f), .1f, .3f, .2f, 5); }
    public void Flash(Vector3 at, float size) { Puff(at, Vector3.Zero, new Color(1, .75f, .3f), size, .05f); Puff(at, Vector3.Zero, new Color(1, .95f, .7f), size * .45f, .05f); }
    public void Smoke(Vector3 at) { for (int i = 0; i < 46; i++) Puff(at + Jitter(3.2f) with { Y = GD.Randf() * 1.6f - .2f }, Jitter(.12f), new Color(.72f, .74f, .76f, .93f), 2.1f, 13 + GD.Randf() * 2, .03f); }
    public void Fire(Vector3 at) { for (int i = 0; i < 5; i++) Puff(at + Jitter(3) with { Y = .1f }, new Vector3(0, .7f + GD.Randf(), 0), new Color(1, .35f + GD.Randf() * .35f, .05f, .9f), .55f, .45f, -.6f); }
    public void Explosion(Vector3 at)
    {
        Flash(at, 5);
        for (int i = 0; i < 24; i++) Puff(at, Jitter(9), new Color(1, .5f + GD.Randf() * .3f, .1f), .5f, .35f, 1.2f);
        for (int i = 0; i < 14; i++) Puff(at + Jitter(1.5f), Jitter(1.5f) + Vector3.Up, new Color(.18f, .16f, .14f, .8f), 1.3f, 2, 1);
    }
    public void Casing(Vector3 at, Vector3 right)
    {
        var c = casings[iCasing++ % casings.Length];
        c.Node.Position = at; c.Node.Visible = true; c.Vel = right * (1.5f + GD.Randf()) + Vector3.Up * 1.5f; c.Life = .8f;
    }

    public void Clear()
    {
        foreach (var p in sprites) { p.Life = 0; p.S.Visible = false; }
        foreach (var d in decals) d.Visible = false;
    }

    public override void _Process(double delta)
    {
        float dt = (float)delta;
        foreach (var p in sprites)
        {
            if (p.Life <= 0) continue;
            p.Life -= dt;
            if (p.Life <= 0) { p.S.Visible = false; continue; }
            p.Vel.Y -= p.Gravity * dt; p.S.Position += p.Vel * dt; p.S.PixelSize *= 1 + p.Grow * dt;
            p.S.Modulate = p.S.Modulate with { A = p.Alpha * Math.Min(1, p.Life / MathF.Min(p.Max, 1.5f) * 1.5f) };
        }
        foreach (var t in tracers) if (t.Life > 0 && (t.Life -= dt) <= 0) t.Node.Visible = false;
        foreach (var c in casings)
        {
            if (c.Life <= 0) continue;
            c.Life -= dt; c.Vel.Y -= 12 * dt; c.Node.Position += c.Vel * dt; c.Node.RotateX(dt * 20);
            if (c.Life <= 0 || c.Node.Position.Y < 0) { c.Life = 0; c.Node.Visible = false; }
        }
    }
}
