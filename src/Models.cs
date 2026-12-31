// All models are built in code: weapons, gloved arms, soldiers, trees and impostors.
using System;
using System.Collections.Generic;
using System.Linq;
using Godot;
namespace Breachpoint;

/// <summary>Collects geometry per material so each part is one mesh with few draw calls.</summary>
public sealed class Builder
{
    sealed class Surf { public readonly List<Vector3> P = new(), N = new(); public readonly List<Color> C = new(); }
    readonly Dictionary<string, Surf> surfaces = new();

    Surf For(string mat) { if (!surfaces.TryGetValue(mat, out var s)) surfaces[mat] = s = new Surf(); return s; }

    void Tri(Surf s, Vector3 a, Vector3 b, Vector3 c, Vector3 na, Vector3 nb, Vector3 nc, Color col)
    {
        if ((b - a).Cross(c - a).Dot(na + nb + nc) > 0) { (b, c) = (c, b); (nb, nc) = (nc, nb); } // Godot front faces wind clockwise
        s.P.Add(a); s.P.Add(b); s.P.Add(c); s.N.Add(na); s.N.Add(nb); s.N.Add(nc); s.C.Add(col); s.C.Add(col); s.C.Add(col);
    }

    public Builder Add(string mat, PrimitiveMesh mesh, Vector3 pos, Vector3 rot = default, Vector3? scale = null, Color? color = null)
    {
        var a = mesh.GetMeshArrays();
        var v = a[(int)Mesh.ArrayType.Vertex].AsVector3Array(); var n = a[(int)Mesh.ArrayType.Normal].AsVector3Array(); var idx = a[(int)Mesh.ArrayType.Index].AsInt32Array();
        var t = new Transform3D(Basis.FromEuler(rot) * Basis.FromScale(scale ?? Vector3.One), pos);
        var nb = t.Basis.Inverse().Transposed();
        var s = For(mat); var col = color ?? Colors.White;
        for (int i = 0; i < idx.Length; i += 3)
            Tri(s, t * v[idx[i]], t * v[idx[i + 1]], t * v[idx[i + 2]], (nb * n[idx[i]]).Normalized(), (nb * n[idx[i + 1]]).Normalized(), (nb * n[idx[i + 2]]).Normalized(), col);
        return this;
    }

    public Builder Box(string m, float w, float h, float d, float x, float y, float z, Color? c = null) => Add(m, new BoxMesh { Size = new Vector3(w, h, d) }, new Vector3(x, y, z), color: c);
    /// <summary>Cylinder lying along the barrel axis; f is the distance forward.</summary>
    public Builder Tube(string m, float r, float len, float x, float y, float f, int seg = 16, Color? c = null) =>
        Add(m, new CylinderMesh { TopRadius = r, BottomRadius = r, Height = len, RadialSegments = seg, Rings = 0 }, new Vector3(x, y, -f), new Vector3(MathF.PI / 2, 0, 0), color: c);
    public Builder Capsule(string m, float r, Vector3 a, Vector3 b, int seg = 10, Color? c = null)
    {
        var d = b - a; float len = d.Length();
        var basis = new Basis(new Quaternion(Vector3.Up, d / len));
        return Add(m, new CapsuleMesh { Radius = r, Height = len + r * 2, RadialSegments = seg, Rings = 2 }, (a + b) / 2, basis.GetEuler(), color: c);
    }
    public Builder Ball(string m, float r, Vector3 p, int seg = 14, Vector3? scale = null, Color? c = null) => Add(m, new SphereMesh { Radius = r, Height = r * 2, RadialSegments = seg, Rings = seg / 2 }, p, scale: scale, color: c);
    public Builder Cyl(string m, float top, float bottom, float h, Vector3 p, Vector3 rot = default, int seg = 12, Color? c = null) =>
        Add(m, new CylinderMesh { TopRadius = top, BottomRadius = bottom, Height = h, RadialSegments = seg, Rings = 0 }, p, rot, color: c);

    /// <summary>Side profile given as (forward, up) pairs, extruded to a width with chamfered edges.</summary>
    public Builder Profile(string m, float width, float bevel, params float[] pts)
    {
        var poly = new Vector2[pts.Length / 2];
        for (int i = 0; i < poly.Length; i++) poly[i] = new Vector2(pts[i * 2], pts[i * 2 + 1]);
        int n = poly.Length;
        float area = 0;
        for (int i = 0; i < n; i++) area += poly[i].Cross(poly[(i + 1) % n]);
        float sign = area > 0 ? 1 : -1;
        var inset = new Vector2[n];
        for (int i = 0; i < n; i++)
        {
            Vector2 e1 = (poly[i] - poly[(i + n - 1) % n]).Normalized(), e2 = (poly[(i + 1) % n] - poly[i]).Normalized();
            Vector2 n1 = new Vector2(e1.Y, -e1.X) * sign, n2 = new Vector2(e2.Y, -e2.X) * sign; // outward
            var bis = (n1 + n2).Normalized();
            inset[i] = poly[i] - bis * bevel / Math.Max(.5f, bis.Dot(n1));
        }
        var s = For(m);
        float outer = width / 2, inner = width / 2 - bevel;
        Vector3 P(Vector2 q, float x) => new(x, q.Y, -q.X);
        var caps = Geometry2D.TriangulatePolygon(inset);
        foreach (var side in new[] { -1f, 1f })
            for (int i = 0; i < caps.Length; i += 3)
            { var nr = new Vector3(side, 0, 0); Tri(s, P(inset[caps[i]], side * outer), P(inset[caps[i + 1]], side * outer), P(inset[caps[i + 2]], side * outer), nr, nr, nr, Colors.White); }
        for (int i = 0; i < n; i++)
        {
            int k = (i + 1) % n;
            var e = (poly[k] - poly[i]).Normalized(); var o = new Vector2(e.Y, -e.X) * sign;
            var side = new Vector3(0, o.Y, -o.X);
            Tri(s, P(poly[i], -inner), P(poly[k], -inner), P(poly[k], inner), side, side, side, Colors.White);
            Tri(s, P(poly[i], -inner), P(poly[k], inner), P(poly[i], inner), side, side, side, Colors.White);
            foreach (var sx in new[] { -1f, 1f })
            {
                var ch = (side + new Vector3(sx, 0, 0)).Normalized();
                Tri(s, P(poly[i], sx * inner), P(poly[k], sx * inner), P(inset[k], sx * outer), ch, ch, ch, Colors.White);
                Tri(s, P(poly[i], sx * inner), P(inset[k], sx * outer), P(inset[i], sx * outer), ch, ch, ch, Colors.White);
            }
        }
        return this;
    }

    public MeshInstance3D Build()
    {
        var mesh = new ArrayMesh();
        foreach (var (name, s) in surfaces)
        {
            var a = new Godot.Collections.Array(); a.Resize((int)Mesh.ArrayType.Max);
            a[(int)Mesh.ArrayType.Vertex] = s.P.ToArray(); a[(int)Mesh.ArrayType.Normal] = s.N.ToArray(); a[(int)Mesh.ArrayType.Color] = s.C.ToArray();
            mesh.AddSurfaceFromArrays(Mesh.PrimitiveType.Triangles, a);
            mesh.SurfaceSetMaterial(mesh.GetSurfaceCount() - 1, Models.Mat(name));
        }
        return new MeshInstance3D { Mesh = mesh };
    }
}

public sealed class ViewModel { public Node3D Root, Gun, Mag, Bolt, Left; public Vector3 LeftHome; public float Muzzle; }

public sealed class Soldier
{
    public Node3D Root, Rig, Hips, Torso, Aim; public Node3D[] Hip = new Node3D[2], Knee = new Node3D[2];
    public MeshInstance3D Low; public Sprite3D Card; public readonly List<GeometryInstance3D> Parts = new(); public Node3D Blob;
}

public static class Models
{
    static readonly Dictionary<string, StandardMaterial3D> mats = new();

    static ImageTexture Grain(int seed, float amount, bool streaks = false)
    {
        var r = new Random(seed); var img = Image.CreateEmpty(128, 128, true, Image.Format.Rgb8);
        for (int y = 0; y < 128; y++)
        {
            float line = streaks ? (float)r.NextDouble() * .35f : 0;
            for (int x = 0; x < 128; x++) { float v = 1 - line - (float)r.NextDouble() * amount; img.SetPixel(x, y, new Color(v, v, v)); }
        }
        img.GenerateMipmaps();
        return ImageTexture.CreateFromImage(img);
    }

    public static StandardMaterial3D Mat(string name)
    {
        if (mats.TryGetValue(name, out var m)) return m;
        var (color, metal, rough) = name switch
        {
            "steel" => ("6a6d74", .8f, .34f), "black" => ("1d1e22", .3f, .5f), "wood" => ("8a4a1e", .05f, .45f), "tan" => ("8b7752", .15f, .6f),
            "green" => ("46533a", .2f, .55f), "brass" => ("c9a24a", .9f, .3f), "glass" => ("1d4a66", .8f, .1f), "glove" => ("26282b", 0f, .85f),
            "skin" => ("b98263", 0f, .7f), "sleeveT" => ("8a7448", 0f, .9f), "sleeveCT" => ("27374f", 0f, .9f), "red" => ("c03028", .1f, .5f),
            _ => ("ffffff", 0f, .9f), // "paint": colour comes from vertices
        };
        m = new StandardMaterial3D
        {
            AlbedoColor = Color.FromHtml(color), Metallic = metal, Roughness = rough, VertexColorUseAsAlbedo = true, VertexColorIsSrgb = true,
            AlbedoTexture = Grain(name.Length * 7, name == "wood" ? .1f : .22f, name == "wood"), Uv1Triplanar = true, Uv1Scale = Vector3.One * (name == "paint" ? 3 : 7),
        };
        return mats[name] = m;
    }

    // ---- weapons ----------------------------------------------------------------
    static void Trigger(Builder b, float f, float y = 0) =>
        b.Profile("black", .008f, .001f, f - .035f, y - .012f, f - .03f, y - .058f, f + .03f, y - .058f, f + .036f, y - .012f, f + .028f, y - .012f, f + .024f, y - .05f, f - .024f, y - .05f, f - .027f, y - .012f)
         .Profile("steel", .006f, .001f, f, y - .008f, f + .008f, y - .008f, f - .006f, y - .046f, f - .012f, y - .044f);

    static void Rail(Builder b, float f0, float f1, float y) { for (float f = f0; f < f1; f += .022f) b.Box("black", .026f, .008f, .012f, 0, y, -f); }
    static void Screws(Builder b, float half, params float[] pts)
    {
        for (int i = 0; i < pts.Length; i += 2) foreach (var s in new[] { -1f, 1f }) b.Cyl("black", .006f, .006f, .004f, new Vector3(s * half, pts[i + 1], -pts[i]), new Vector3(0, 0, MathF.PI / 2), 8);
    }

    sealed record Parts(Builder Body, Builder Mag, Builder Bolt, float Muzzle, float Sight, Vector2? Left, Vector2 Grip);

    static Parts Gun(Weapon w)
    {
        Builder body = new(), mag = new(), bolt = new();
        string id = w.Id;
        switch (w.Model)
        {
            case "vk47":
                body.Profile("steel", .044f, .004f, -.06f, -.01f, .26f, -.01f, .26f, .05f, .2f, .062f, -.03f, .062f, -.06f, .04f)
                    .Profile("steel", .036f, .012f, -.05f, .055f, .16f, .055f, .15f, .082f, -.035f, .08f)
                    .Profile("wood", .034f, .009f, -.06f, .045f, -.33f, .012f, -.34f, -.095f, -.3f, -.1f, -.17f, -.035f, -.06f, -.012f)
                    .Profile("black", .036f, .004f, -.34f, .015f, -.355f, .012f, -.356f, -.096f, -.34f, -.098f)
                    .Profile("wood", .05f, .012f, .262f, -.008f, .45f, -.004f, .45f, .035f, .262f, .04f)
                    .Profile("wood", .036f, .012f, .27f, .048f, .43f, .045f, .43f, .072f, .27f, .076f)
                    .Profile("black", .03f, .008f, -.01f, -.008f, .038f, -.008f, .008f, -.118f, -.042f, -.108f)
                    .Tube("steel", .011f, .24f, 0, .022f, .56f).Tube("steel", .008f, .22f, 0, .056f, .54f).Tube("black", .016f, .05f, 0, .022f, .69f)
                    .Box("black", .014f, .075f, .018f, 0, .065f, -.64f).Box("black", .028f, .022f, .02f, 0, .092f, -.22f).Box("steel", .003f, .03f, .09f, .024f, .025f, -.11f);
                Trigger(body, .075f); Screws(body, .023f, 0, .01f, .11f, .012f, .22f, .02f);
                mag.Profile("steel", .028f, .006f, .105f, -.01f, .175f, -.01f, .19f, -.09f, .228f, -.165f, .268f, -.215f, .21f, -.245f, .168f, -.19f, .128f, -.105f)
                   .Profile("black", .032f, .001f, .13f, -.02f, .14f, -.02f, .205f, -.2f, .195f, -.205f);
                bolt.Box("steel", .028f, .012f, .012f, .034f, .045f, -.09f).Box("steel", .006f, .018f, .07f, .025f, .045f, -.08f);
                return new(body, mag, bolt, .72f, .094f, new(.34f, -.02f), new(-.01f, -.055f));
            case "cr4":
            {
                var furniture = id == "lynx" ? "green" : "tan";
                body.Profile("black", .042f, .004f, -.05f, -.02f, .09f, -.02f, .1f, .012f, .23f, .012f, .23f, .06f, -.05f, .06f)
                    .Profile("black", .038f, .004f, .1f, -.06f, .175f, -.06f, .17f, .012f, .095f, .012f)
                    .Tube("black", .019f, .16f, 0, .028f, -.13f)
                    .Profile("black", .036f, .007f, -.14f, .05f, -.3f, .048f, -.305f, -.085f, -.27f, -.09f, -.2f, -.01f, -.14f, .006f)
                    .Profile(furniture, .052f, .013f, .23f, -.012f, .47f, -.006f, .47f, .058f, .23f, .064f)
                    .Profile("black", .028f, .008f, -.008f, -.018f, .04f, -.018f, .006f, -.125f, -.042f, -.113f)
                    .Tube("steel", .01f, .2f, 0, .025f, .56f).Box("black", .012f, .06f, .016f, 0, .078f, -.43f).Box("black", .032f, .03f, .02f, 0, .082f, .01f)
                    .Tube("black", .022f, .07f, 0, .108f, .09f, 20).Box("black", .02f, .026f, .05f, 0, .078f, -.09f).Tube("glass", .018f, .004f, 0, .108f, .127f, 20).Tube("glass", .018f, .004f, 0, .108f, .053f, 20);
                for (int i = 0; i < 4; i++) foreach (var s in new[] { -1f, 1f }) body.Box("black", .004f, .016f, .032f, s * .027f, .024f, -(.27f + i * .05f));
                if (!w.Silenced) body.Tube("black", .022f, .13f, 0, .025f, .7f, 20);
                Rail(body, -.04f, .46f, .066f); Trigger(body, .065f); Screws(body, .022f, -.02f, .02f, .08f, .03f, .2f, .03f);
                mag.Profile("steel", .026f, .005f, .105f, -.055f, .17f, -.055f, .185f, -.15f, .205f, -.215f, .142f, -.228f, .12f, -.155f);
                bolt.Box("steel", .05f, .012f, .016f, 0, .055f, .045f).Box("steel", .004f, .02f, .06f, .023f, .032f, -.12f);
                return new(body, mag, bolt, w.Silenced ? .66f : .77f, .108f, new(.34f, -.02f), new(-.01f, -.065f));
            }
            case "bullpup":
            {
                var skin = id == "p50" ? "black" : id == "ax3" ? "green" : "tan";
                body.Profile(skin, .058f, .012f, -.34f, .06f, .2f, .065f, .3f, .03f, .3f, -.02f, .06f, -.025f, .05f, -.06f, -.08f, -.06f, -.34f, -.09f)
                    .Profile("black", .03f, .008f, -.01f, -.02f, .04f, -.02f, .012f, -.12f, -.036f, -.11f)
                    .Profile("black", .05f, .006f, -.355f, .065f, -.34f, .065f, -.34f, -.095f, -.355f, -.095f)
                    .Tube("steel", .01f, .2f, 0, .02f, .38f).Tube("black", .016f, .06f, 0, .02f, .47f)
                    .Box("black", .03f, .03f, .2f, 0, .085f, -.03f).Box("black", .02f, .03f, .03f, 0, .068f, .03f).Box("black", .02f, .03f, .03f, 0, .068f, -.1f);
                if (id == "ax3") body.Tube("black", .026f, .18f, 0, .12f, .03f, 20).Tube("glass", .024f, .004f, 0, .12f, .122f, 20);
                Trigger(body, .075f); Screws(body, .03f, -.2f, .01f, .12f, .02f, .22f, .02f);
                if (id == "p50") mag.Box("glass", .03f, .02f, .3f, 0, .075f, -.02f);
                else mag.Profile("steel", .026f, .005f, -.2f, -.06f, -.13f, -.06f, -.12f, -.19f, -.19f, -.2f);
                bolt.Box("steel", .02f, .012f, .03f, -.035f, .05f, -.1f);
                return new(body, mag, bolt, .5f, .1f, new(.2f, -.03f), new(-.005f, -.06f));
            }
            case "lr50":
            {
                var stock = id == "sr7" ? "black" : id == "dsr" ? "tan" : "green";
                body.Profile(stock, .05f, .012f, -.34f, .04f, -.34f, -.1f, -.27f, -.11f, -.13f, -.05f, -.06f, -.055f, -.075f, -.12f, -.02f, -.125f, .045f, -.03f, .42f, -.022f, .44f, .028f, .16f, .03f, .05f, .05f, -.18f, .032f, -.2f, .055f, -.3f, .055f)
                    .Tube("steel", .022f, .28f, 0, .042f, .09f).Tube("steel", id == "sr7" ? .01f : .014f, .5f, 0, .042f, .66f).Tube("black", .022f, .08f, 0, .042f, .93f)
                    .Tube("black", .022f, .24f, 0, .12f, .06f, 20).Tube("black", .034f, .09f, 0, .12f, .22f, 20).Tube("black", .028f, .06f, 0, .12f, -.08f, 20)
                    .Tube("glass", .029f, .004f, 0, .12f, .266f, 20).Box("black", .02f, .05f, .02f, 0, .085f, -.01f).Box("black", .02f, .05f, .02f, 0, .085f, -.14f)
                    .Cyl("black", .012f, .012f, .03f, new Vector3(0, .15f, -.07f)).Tube("black", .007f, .2f, -.028f, -.02f, .52f).Tube("black", .007f, .2f, .028f, -.02f, .52f);
                Trigger(body, .04f); Screws(body, .027f, 0, -.01f, .2f, 0, .36f, 0);
                mag.Profile("black", .032f, .004f, .06f, -.02f, .14f, -.02f, .14f, id == "dsr" ? -.17f : -.095f, .07f, id == "dsr" ? -.17f : -.095f);
                bolt.Tube("steel", .007f, .06f, .03f, .045f, 0).Cyl("steel", .007f, .007f, .06f, new Vector3(.05f, .025f, 0), new Vector3(0, 0, -1)).Ball("steel", .017f, new Vector3(.078f, .008f, 0));
                return new(body, mag, bolt, .98f, .12f, new(.3f, -.035f), new(-.04f, -.07f));
            }
            case "smg":
            {
                var skin = id == "ump" ? "tan" : "black";
                body.Profile(skin, .048f, .01f, -.07f, -.012f, .24f, -.012f, .25f, .055f, -.05f, .06f, -.07f, .04f)
                    .Profile("black", .03f, .008f, -.01f, -.01f, .04f, -.01f, .012f, -.12f, -.038f, -.11f)
                    .Profile("steel", .024f, .003f, -.07f, .045f, -.24f, .045f, -.25f, -.07f, -.23f, -.07f, -.22f, .022f, -.07f, .018f)
                    .Tube("black", .017f, .1f, 0, .025f, .29f).Tube("steel", .008f, .06f, 0, .025f, .36f)
                    .Profile("black", .028f, .004f, .19f, -.012f, .235f, -.012f, .225f, -.085f, .195f, -.08f)
                    .Box("black", .028f, .03f, .03f, 0, .082f, .02f).Box("black", .012f, .035f, .012f, 0, .08f, -.21f);
                Rail(body, -.04f, .2f, .064f); Trigger(body, .06f); Screws(body, .025f, 0, .02f, .18f, .02f);
                mag.Profile(id == "ump" ? "black" : "steel", id == "ump" ? .032f : .026f, .004f, .085f, -.012f, .135f, -.012f, .148f, -.2f, .102f, -.205f);
                bolt.Box("steel", .028f, .014f, .014f, -.032f, .042f, -.15f);
                return new(body, mag, bolt, .39f, .095f, new(.2f, -.055f), new(-.01f, -.06f));
            }
            case "shotgun":
                body.Profile("steel", .046f, .009f, -.07f, -.02f, .17f, -.02f, .17f, .055f, -.02f, .06f, -.07f, .035f)
                    .Profile(id == "auto12" ? "tan" : "black", .038f, .01f, -.07f, .035f, -.34f, 0, -.35f, -.11f, -.3f, -.115f, -.15f, -.05f, -.07f, -.022f)
                    .Tube("steel", .016f, .48f, 0, .038f, .41f).Tube("steel", .014f, .42f, 0, .002f, .38f).Box("black", .05f, .06f, .02f, 0, .02f, -.56f).Ball("brass", .006f, new Vector3(0, .062f, -.63f));
                Trigger(body, .04f); Screws(body, .024f, 0, .01f, .11f, .01f);
                if (id == "auto12") mag.Profile("black", .036f, .006f, .09f, -.02f, .17f, -.02f, .18f, -.15f, .1f, -.16f);
                else mag.Tube("brass", .011f, .05f, .03f, -.005f, .05f);
                bolt.Profile("black", .052f, .014f, .25f, -.028f, .41f, -.028f, .41f, .02f, .25f, .02f);
                for (int i = 0; i < 5; i++) bolt.Box("steel", .055f, .03f, .006f, 0, -.004f, -(.27f + i * .03f));
                return new(body, mag, bolt, .66f, .065f, new(.33f, -.02f), new(-.05f, -.055f));
            case "lmg":
                body.Profile("black", .075f, .012f, -.12f, -.03f, .24f, -.03f, .24f, .07f, -.1f, .075f, -.12f, .05f)
                    .Profile("black", .045f, .012f, -.12f, .05f, -.38f, .03f, -.39f, -.1f, -.35f, -.105f, -.2f, -.035f, -.12f, -.02f)
                    .Profile("black", .03f, .008f, -.04f, -.028f, .01f, -.028f, -.02f, -.135f, -.07f, -.125f)
                    .Profile("green", .065f, .016f, .24f, -.02f, .46f, -.014f, .46f, .045f, .24f, .055f)
                    .Tube("steel", .016f, .34f, 0, .02f, .62f).Tube("black", .022f, .08f, 0, .02f, .82f).Box("black", .014f, .06f, .016f, 0, .07f, -.7f)
                    .Box("black", .02f, .05f, .14f, 0, .11f, -.1f).Tube("black", .008f, .24f, -.04f, -.04f, .55f).Tube("black", .008f, .24f, .04f, -.04f, .55f);
                Rail(body, -.08f, .22f, .082f); Trigger(body, .04f, -.02f); Screws(body, .039f, -.08f, .02f, .1f, .03f, .2f, .02f);
                mag.Box("green", .09f, .12f, .11f, -.01f, -.1f, -.13f).Box("brass", .02f, .012f, .09f, -.04f, -.035f, -.13f);
                bolt.Box("steel", .03f, .014f, .03f, .05f, .03f, -.02f);
                return new(body, mag, bolt, .87f, .14f, new(.36f, -.03f), new(-.04f, -.08f));
            case "tk9":
                body.Profile("black", .036f, .007f, -.07f, -.01f, .17f, -.01f, .17f, .042f, -.07f, .046f)
                    .Profile("black", .03f, .008f, -.015f, -.008f, .032f, -.008f, .005f, -.11f, -.045f, -.1f)
                    .Tube("steel", .009f, .09f, 0, .02f, .21f).Box("black", .006f, .016f, .012f, 0, .054f, -.15f).Box("black", .02f, .016f, .016f, 0, .054f, .05f);
                Trigger(body, .065f); Screws(body, .019f, -.04f, .02f, .12f, .02f);
                mag.Profile("steel", .024f, .004f, .1f, -.01f, .14f, -.01f, .16f, id == "mac" ? -.2f : -.14f, .118f, id == "mac" ? -.205f : -.145f);
                bolt.Box("steel", .026f, .012f, .03f, -.025f, .038f, -.02f);
                return new(body, mag, bolt, .26f, .06f, new(.09f, -.05f), new(-.01f, -.055f));
            case "p9":
            case "magnum":
            {
                var twoHand = new Vector2(-.02f, -.085f);
                if (w.Model == "magnum")
                {
                    body.Profile("black", .034f, .009f, -.03f, .02f, .05f, .01f, .05f, -.03f, .015f, -.035f, -.02f, -.14f, -.08f, -.128f, -.05f, -.02f)
                        .Profile("steel", .032f, .004f, -.05f, .02f, .09f, .02f, .09f, .072f, -.02f, .075f)
                        .Tube("steel", .028f, .075f, 0, .036f, .035f, 6).Profile("steel", .024f, .006f, .09f, .03f, .28f, .03f, .28f, .068f, .09f, .072f).Box("black", .006f, .016f, .02f, 0, .08f, -.27f);
                    Trigger(body, .045f);
                    mag.Tube("brass", .008f, .02f, .022f, .045f, -.008f);
                    bolt.Box("steel", .01f, .03f, .02f, 0, .08f, .045f);
                    return new(body, mag, bolt, .29f, .082f, twoHand, new(-.045f, -.075f));
                }
                body.Profile("black", .03f, .007f, -.04f, .012f, .135f, .012f, .135f, -.01f, .05f, -.012f, .035f, -.03f, .012f, -.03f, -.018f, -.125f, -.068f, -.115f, -.04f, -.012f);
                Trigger(body, .035f, .012f); Screws(body, .016f, -.02f, -.03f);
                mag.Profile("steel", .032f, .003f, -.018f, -.118f, -.066f, -.108f, -.07f, id == "twin" ? -.19f : -.128f, -.022f, id == "twin" ? -.2f : -.138f);
                bolt.Profile("steel", .032f, .006f, -.045f, .012f, .145f, .012f, .145f, .05f, .13f, .058f, -.045f, .058f).Box("black", .022f, .012f, .012f, 0, .064f, .035f).Box("black", .006f, .012f, .01f, 0, .064f, -.135f);
                for (int i = 0; i < 4; i++) bolt.Box("black", .034f, .03f, .004f, 0, .034f, .03f - i * .009f);
                return new(body, mag, bolt, .16f, .068f, twoHand, new(-.035f, -.065f));
            }
            case "knife":
                body.Profile("steel", .006f, .0025f, .03f, -.012f, .19f, -.01f, .235f, .03f, .17f, .024f, .03f, .026f)
                    .Profile("black", .024f, .004f, .015f, -.028f, .032f, -.028f, .032f, .04f, .015f, .04f)
                    .Profile("black", .024f, .009f, -.1f, -.014f, .015f, -.016f, .015f, .026f, -.1f, .022f);
                Screws(body, .012f, -.07f, .004f, -.02f, .005f);
                return new(body, mag, bolt, .2f, .03f, null, new(-.045f, 0));
            default: // grenades
                body.Ball(id == "flash" ? "steel" : id == "fire" ? "red" : "green", .042f, Vector3.Zero, 18, new Vector3(1, 1.2f, 1))
                    .Cyl("steel", .018f, .022f, .03f, new Vector3(0, .062f, 0)).Box("steel", .012f, .07f, .006f, 0, .045f, -.04f);
                bolt.Add("brass", new TorusMesh { InnerRadius = .013f, OuterRadius = .019f }, new Vector3(.026f, .07f, 0), new Vector3(MathF.PI / 2, 0, 0));
                return new(body, mag, bolt, 0, 0, new(.02f, .02f), new(-.02f, -.02f));
        }
    }

    static MeshInstance3D Arm(string team, int side)
    {
        var b = new Builder().Box("glove", .055f, .075f, .085f, side * .018f, -.005f, .005f);
        for (int i = 0; i < 4; i++) b.Capsule("glove", .0105f, new Vector3(side * .02f, .024f - i * .022f, -.04f), new Vector3(-side * .026f, .024f - i * .022f, -.04f), 8);
        b.Capsule("glove", .012f, new Vector3(-side * .022f, .02f, .01f), new Vector3(-side * .022f, .04f, -.026f), 8)
         .Cyl("black", .037f, .037f, .035f, new Vector3(side * .024f, -.012f, .062f), new Vector3(MathF.PI / 2, 0, 0));
        Vector3 from = new(side * .028f, -.02f, .08f), to = new(side * .17f, -.2f, .42f);
        var dir = to - from; float len = dir.Length(); var rot = new Basis(new Quaternion(Vector3.Up, dir / len)).GetEuler();
        void Limb(string m, float r0, float r1, float a, float c) => b.Cyl(m, r1, r0, len * (c - a), from + dir * ((a + c) / 2), rot, 14);
        Limb("skin", .033f, .04f, 0, .18f); Limb("sleeve" + team, .046f, .062f, .15f, 1); Limb("black", .05f, .051f, .15f, .2f);
        return b.Build();
    }

    /// <summary>Weapon alone, as used by the loadout screen.</summary>
    public static Node3D Weapon(Weapon w)
    {
        var p = Gun(w); var root = new Node3D();
        if (w.Silenced) p.Body.Tube("black", .022f, .2f, 0, w.Kind == Kind.Pistol ? .032f : .025f, p.Muzzle + .08f, 20);
        root.AddChild(p.Body.Build()); root.AddChild(p.Mag.Build()); root.AddChild(p.Bolt.Build());
        return root;
    }

    /// <summary>First-person weapon with arms. Parts are separate nodes so they can be animated.</summary>
    public static ViewModel View(Weapon w, string team)
    {
        var p = Gun(w);
        if (w.Silenced) p.Body.Tube("black", .022f, .2f, 0, w.Kind == Kind.Pistol ? .032f : .025f, p.Muzzle + .08f, 20);
        var v = new ViewModel { Root = new Node3D(), Gun = new Node3D(), Mag = p.Mag.Build(), Bolt = p.Bolt.Build(), Muzzle = p.Muzzle };
        v.Gun.AddChild(p.Body.Build()); v.Gun.AddChild(v.Mag); v.Gun.AddChild(v.Bolt);
        Vector3 At(Vector2 q) => new(0, q.Y, -q.X);
        var right = Arm(team, 1); right.Position = At(p.Grip); v.Gun.AddChild(right);
        if (p.Left is Vector2 l) { v.Left = Arm(team, -1); v.Left.Position = v.LeftHome = At(l) + new Vector3(-.015f, -.015f, 0); v.Gun.AddChild(v.Left); }
        v.Root.AddChild(v.Gun);
        return v;
    }

    // ---- soldiers ---------------------------------------------------------------
    static readonly Dictionary<string, string[]> Kit = new()
    {
        ["T"] = new[] { "a8905c", "5d4a2c", "77684a", "3a2c1e", "2e2a24", "b23a28" },
        ["CT"] = new[] { "38507a", "1d2636", "2c3a55", "15171c", "1c2432", "4aa3ff" },
    };

    static void Thigh(Builder b, Color[] k, int seg, Vector3 o) =>
        b.Capsule("paint", .09f, o + new Vector3(0, -.08f, 0), o + new Vector3(0, -.36f, 0), seg, k[2]).Box("paint", .1f, .14f, .06f, o.X, o.Y - .2f, o.Z - .08f, k[1]);
    static void Shin(Builder b, Color[] k, int seg, Vector3 o) =>
        b.Capsule("paint", .072f, o + new Vector3(0, -.04f, 0), o + new Vector3(0, -.34f, 0), seg, k[2]).Box("paint", .13f, .09f, .07f, o.X, o.Y - .02f, o.Z - .05f, k[1]).Box("paint", .15f, .13f, .27f, o.X, o.Y - .41f, o.Z - .04f, k[3]);

    static void Torso(Builder b, Color[] k, string team, int seg, Vector3 o)
    {
        Color suit = k[0], vest = k[1], pants = k[2], head = k[4], accent = k[5], skin = Color.FromHtml("b98263"), gun = Color.FromHtml("222427"), black = Color.FromHtml("101010");
        void Box(Color c, float w, float h, float d, float x, float y, float z) => b.Box("paint", w, h, d, o.X + x, o.Y + y, o.Z + z, c);
        b.Add("paint", new CapsuleMesh { Radius = .19f, Height = .66f, RadialSegments = seg, Rings = 2 }, o + new Vector3(0, .3f, 0), scale: new Vector3(1.08f, 1, .72f), color: suit);
        Box(pants, .36f, .14f, .22f, 0, .05f, 0); Box(gun, .38f, .05f, .24f, 0, .12f, 0); Box(vest, .38f, .32f, .3f, 0, .34f, 0);
        foreach (var x in new[] { -.11f, 0, .11f }) Box(vest, .09f, .12f, .06f, x, .24f, -.17f);
        Box(vest, .28f, .34f, .12f, 0, .33f, .19f); Box(accent, .07f, .05f, .01f, -.12f, .46f, -.155f);
        b.Cyl("paint", .055f, .065f, .09f, o + new Vector3(0, .57f, 0), default, seg, skin);
        b.Ball("paint", .12f, o + new Vector3(0, .7f, 0), seg + 4, null, team == "T" ? head : skin);
        if (team == "T")
        {
            Box(skin, .16f, .04f, .03f, 0, .715f, -.11f); Box(black, .035f, .018f, .01f, -.04f, .716f, -.128f); Box(black, .035f, .018f, .01f, .04f, .716f, -.128f);
            b.Add("paint", new TorusMesh { InnerRadius = .055f, OuterRadius = .12f, Rings = seg + 4, RingSegments = 6 }, o + new Vector3(0, .59f, 0), color: accent);
            Box(suit, .12f, .2f, .05f, .04f, .5f, .26f);
        }
        else
        {
            b.Add("paint", new SphereMesh { Radius = .142f, Height = .142f, IsHemisphere = true, RadialSegments = seg + 4, Rings = seg / 2 }, o + new Vector3(0, .72f, .005f), color: vest);
            Box(Color.FromHtml("0c1c2c"), .19f, .055f, .03f, 0, .71f, -.118f); Box(head, .15f, .08f, .03f, 0, .64f, -.105f);
            Box(gun, .04f, .1f, .08f, -.135f, .69f, 0); Box(gun, .04f, .1f, .08f, .135f, .69f, 0);
            foreach (var x in new[] { -.25f, .25f }) b.Capsule("paint", .075f, o + new Vector3(x, .44f, 0), o + new Vector3(x, .5f, 0), seg, vest);
        }
    }

    static void Arms(Builder b, Color[] k, string team, int seg, Vector3 o)
    {
        Color suit = k[0], glove = Color.FromHtml("1c1c1e"), gun = Color.FromHtml("222427"), wood = Color.FromHtml(team == "T" ? "7a3f1c" : "7d6c4a");
        void Limb(float r, Vector3 a, Vector3 c) => b.Capsule("paint", r, o + a, o + c, seg, suit);
        void Box(Color col, float w, float h, float d, float x, float y, float z) => b.Box("paint", w, h, d, o.X + x, o.Y + y, o.Z + z, col);
        Limb(.062f, new(.24f, 0, 0), new(.25f, -.22f, -.02f)); Limb(.052f, new(.25f, -.22f, -.02f), new(.09f, -.14f, -.2f));
        Limb(.062f, new(-.24f, 0, 0), new(-.21f, -.2f, -.18f)); Limb(.052f, new(-.21f, -.2f, -.18f), new(0, -.09f, -.42f));
        Box(glove, .07f, .075f, .08f, .08f, -.14f, -.22f); Box(glove, .08f, .07f, .08f, 0, -.1f, -.44f);
        Box(gun, .055f, .09f, .36f, .05f, -.06f, -.3f); Box(wood, .04f, .085f, .2f, .05f, -.085f, -.04f); Box(wood, .06f, .065f, .18f, .05f, -.05f, -.55f);
        b.Tube("paint", .012f, .22f, o.X + .05f, o.Y - .045f, .74f - o.Z, 8, gun);
        Box(gun, .035f, .17f, .07f, .05f, -.17f, -.36f);
    }

    static Color[] Colours(string team) => Kit[team].Select(h => Color.FromHtml(h)).ToArray();

    static MeshInstance3D LowPoly(string team)
    {
        var k = Colours(team); var b = new Builder();
        Torso(b, k, team, 5, new(0, .95f, 0)); Arms(b, k, team, 5, new(0, 1.41f, 0));
        foreach (var x in new[] { -.11f, .11f }) { Thigh(b, k, 5, new(x, .95f, 0)); Shin(b, k, 5, new(x, .5f, 0)); }
        return b.Build();
    }

    /// <summary>Rigged soldier: full detail up close, merged low poly further out, a billboard impostor far away.</summary>
    public static Soldier MakeSoldier(string team, Texture2D impostor)
    {
        var k = Colours(team); var s = new Soldier { Root = new Node3D(), Rig = new Node3D(), Hips = new Node3D(), Torso = new Node3D(), Aim = new Node3D() };
        s.Hips.Position = new(0, .95f, 0); s.Aim.Position = new(0, .46f, 0);
        void Attach(Node3D parent, Action<Builder> make)
        {
            var b = new Builder(); make(b); var m = b.Build(); m.VisibilityRangeEnd = 18; parent.AddChild(m); s.Parts.Add(m);
        }
        Attach(s.Torso, b => Torso(b, k, team, 10, default));
        Attach(s.Aim, b => Arms(b, k, team, 10, default));
        for (int i = 0; i < 2; i++)
        {
            s.Hip[i] = new Node3D { Position = new(i == 0 ? -.11f : .11f, 0, 0) }; s.Knee[i] = new Node3D { Position = new(0, -.45f, 0) };
            Attach(s.Hip[i], b => Thigh(b, k, 10, default)); Attach(s.Knee[i], b => Shin(b, k, 10, default));
            s.Hip[i].AddChild(s.Knee[i]); s.Hips.AddChild(s.Hip[i]);
        }
        s.Torso.AddChild(s.Aim); s.Hips.AddChild(s.Torso); s.Rig.AddChild(s.Hips); s.Root.AddChild(s.Rig);
        s.Low = LowPoly(team); s.Low.VisibilityRangeBegin = 18; s.Low.VisibilityRangeEnd = impostor != null ? 36 : 0; s.Root.AddChild(s.Low); s.Parts.Add(s.Low);
        if (impostor != null)
        {
            s.Card = new Sprite3D { Texture = impostor, Hframes = 8, PixelSize = 2f / 160, Offset = new Vector2(0, 80), Billboard = BaseMaterial3D.BillboardModeEnum.FixedY, AlphaCut = SpriteBase3D.AlphaCutMode.Discard, VisibilityRangeBegin = 36, Shaded = false };
            s.Root.AddChild(s.Card); s.Parts.Add(s.Card);
        }
        return s;
    }

    public static void Animate(Soldier s, float time, float phase, float speed, float crouch, float pitch, float shot, float reload, float air, float dead)
    {
        float move = MathF.Min(1, speed / 3.5f);
        s.Hips.Position = new(0, .95f - crouch * .34f + MathF.Abs(MathF.Sin(phase)) * .045f * move + MathF.Sin(time * 1.7f) * .004f, 0);
        for (int i = 0; i < 2; i++)
        {
            float t = phase + i * MathF.PI;
            s.Hip[i].Rotation = new(MathF.Sin(t) * .75f * move + crouch * (i == 1 ? .7f : 1.25f) + air * (i == 1 ? .5f : .9f), 0, 0);
            s.Knee[i].Rotation = new(-(MathF.Max(0, MathF.Cos(t)) * 1.1f * move + crouch * (i == 1 ? 1.7f : 1.3f) + air * 1.1f), 0, 0);
        }
        s.Torso.Rotation = new(-.07f * move - crouch * .18f, MathF.Sin(phase) * .08f * move, 0);
        s.Aim.Rotation = new(pitch * .8f + shot * .09f - reload * .7f - s.Torso.Rotation.X, 0, reload * .25f * MathF.Sin(time * 9));
        s.Aim.Position = new(0, .46f, shot * .03f);
        float f = MathF.Min(1, dead / .6f); // death: fall backwards
        s.Rig.Rotation = s.Low.Rotation = new(f * f * 1.5f, 0, 0);
        s.Rig.Position = s.Low.Position = new(0, f * .12f, 0);
    }

    // ---- scenery and impostors --------------------------------------------------
    public static MeshInstance3D Tree(bool pine)
    {
        var b = new Builder(); Color C(string h) => Color.FromHtml(h);
        if (!pine)
        {
            for (int i = 0; i < 9; i++) b.Cyl("paint", .19f - i * .008f, .22f - i * .008f, .82f, new(MathF.Sin(i * .25f) * .35f, .4f + i * .8f, 0), default, 9, C(i % 2 == 1 ? "8a6a44" : "76593a"));
            float tx = MathF.Sin(2) * .35f;
            for (int f = 0; f < 11; f++) for (int s = 0; s < 6; s++)
            {
                float a = f / 11f * MathF.Tau, d = .3f + s * .42f, droop = .55f - s * s * .09f;
                b.Add("paint", new BoxMesh { Size = new(.55f, .05f, .72f - s * .09f) }, new(tx + MathF.Cos(a) * d, 7.4f + droop, MathF.Sin(a) * d), new(0, -a, .35f - s * .22f), color: C(s % 2 == 1 ? "4f7a2a" : "5f8c30"));
            }
        }
        else
        {
            b.Cyl("paint", .18f, .28f, 2.2f, new(0, 1.1f, 0), default, 8, C("5a4030"));
            for (int i = 0; i < 6; i++) b.Cyl("paint", .05f, 1.9f - i * .25f, 1.5f, new(0, 2 + i * .95f, 0), default, 11, C(i % 2 == 1 ? "2f4f3a" : "284433"));
        }
        return b.Build();
    }

    /// <summary>Renders an object from several yaw angles into a horizontal atlas (a billboard impostor).</summary>
    public static SubViewport Impostor(Node parent, Func<Node3D> make, float width, float height, int views, int res)
    {
        var vp = new SubViewport { Size = new Vector2I(res * views, (int)(res * height / width)), TransparentBg = true, OwnWorld3D = true, RenderTargetUpdateMode = SubViewport.UpdateMode.Once };
        for (int v = 0; v < views; v++)
        {
            var o = make(); o.Position = new((v - (views - 1) / 2f) * width, 0, 0); o.Rotation = new(0, v / (float)views * MathF.Tau, 0); vp.AddChild(o);
        }
        var cam = new Camera3D { Projection = Camera3D.ProjectionType.Orthogonal, Size = height, Position = new(0, height / 2, 20), Far = 60 };
        var sun = new DirectionalLight3D { Rotation = new(-.9f, .6f, 0), LightEnergy = 1.1f };
        var env = new WorldEnvironment { Environment = new Godot.Environment { AmbientLightSource = Godot.Environment.AmbientSource.Color, AmbientLightColor = new(.7f, .72f, .8f), BackgroundMode = Godot.Environment.BGMode.ClearColor } };
        vp.AddChild(cam); vp.AddChild(sun); vp.AddChild(env);
        parent.AddChild(vp);
        return vp;
    }
}
