// Static level: procedural geometry on one trim sheet, baked lighting, batched per chunk, with LOD and occluders.
using System;
using System.Collections.Generic;
using Godot;
namespace Breachpoint;

public partial class World : Node3D
{
    const int Chunk = 8, Chunks = MapDef.Size / Chunk;
    const float Cell = MapDef.Cell, LodDistance = 30, Res = .5f;

    sealed class Batch
    {
        public readonly List<Vector3> P = new(); public readonly List<Vector2> U = new(); public readonly List<Color> C = new(); public readonly List<int> I = new();
        public ArrayMesh Mesh(Material m)
        {
            if (I.Count == 0) return null;
            var a = new Godot.Collections.Array(); a.Resize((int)Godot.Mesh.ArrayType.Max);
            a[(int)Godot.Mesh.ArrayType.Vertex] = P.ToArray(); a[(int)Godot.Mesh.ArrayType.TexUV] = U.ToArray();
            a[(int)Godot.Mesh.ArrayType.Color] = C.ToArray(); a[(int)Godot.Mesh.ArrayType.Index] = I.ToArray();
            var mesh = new ArrayMesh();
            // Mesh quantization: 16-bit positions and UVs, 8-bit colours.
            mesh.AddSurfaceFromArrays(Godot.Mesh.PrimitiveType.Triangles, a, null, null, Godot.Mesh.ArrayFormat.FlagCompressAttributes);
            mesh.SurfaceSetMaterial(0, m);
            return mesh;
        }
    }

    MapDef map; Random rnd; Vector3 sunDir;
    readonly List<Vector3> lamps = new();
    readonly Batch[] solid = new Batch[Chunks * Chunks], hi = new Batch[Chunks * Chunks], lo = new Batch[Chunks * Chunks];
    public ShaderMaterial Material;
    public int Vertices;

    const string Shader = @"shader_type spatial;
render_mode unshaded, cull_disabled;
uniform sampler2D tex : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
void fragment() { ALBEDO = texture(tex, UV).rgb * COLOR.rgb * 2.0; }";

    static readonly Vector3[] AoDirs = { new(0, 1, 0), new(.7f, .7f, 0), new(-.7f, .7f, 0), new(0, .7f, .7f), new(0, .7f, -.7f), new(.9f, .1f, .4f), new(-.4f, .1f, -.9f) };

    Color Light(Vector3 p, Vector3 n)
    {
        float open = 0, total = 0;
        foreach (var dir in AoDirs)
        {
            var d = dir; float k = d.Dot(n);
            if (k < 0) { d = -d; k = -k; }
            if (k < .05f) continue;
            total += k;
            open += map.Raycast(p, d.Normalized(), 2.4f, out var h, out _) ? k * (h / 2.4f) * .8f : k;
        }
        float ao = .35f + .65f * (total > 0 ? open / total : 1);
        float ndl = n.Dot(sunDir);
        float sun = ndl > 0 && !map.Raycast(p, sunDir, 90, out _, out _) ? ndl : 0;
        var cell = MapDef.CellOf(p);
        float amb = ao * (p.Y < MapDef.RoofH && map.At(cell.X, cell.Y) == 'r' ? .75f : 1);
        var t = map.Theme;
        var c = t.Sun * sun + t.Amb * amb;
        foreach (var l in lamps)
        {
            var v = l - p; float d2 = v.LengthSquared();
            if (d2 > 64) continue;
            float d = MathF.Sqrt(d2), k = v.Dot(n) / d;
            if (k <= 0 || map.Raycast(p, v / d, d - .35f, out _, out _)) continue;
            c += t.Lamp * (k * MathF.Pow(1 - d / 8, 2) * 2 / (1 + d2 * .12f));
        }
        return c;
    }

    // Rectangle on a trim strip: o origin, du along the strip, dv from strip top to bottom. Light is baked per vertex.
    void Quad(Batch b, Vector3 o, Vector3 du, Vector3 dv, int strip, float u0 = 0, float vFrac = 1, float tint = 1)
    {
        var n = dv.Cross(du).Normalized();
        float lu = du.Length(), lv = dv.Length();
        int nu = Math.Max(1, (int)MathF.Ceiling(lu / Res)), nv = Math.Max(1, (int)MathF.Ceiling(lv / Res));
        int start = b.P.Count;
        for (int y = 0; y <= nv; y++) for (int x = 0; x <= nu; x++)
        {
            float a = x / (float)nu, c = y / (float)nv;
            var p = o + du * a + dv * c;
            // edge samples are nudged inward so rays do not start inside a neighbouring wall
            var s = o + du * Math.Clamp(a, .06f / lu, Math.Max(.06f / lu, 1 - .06f / lu)) + dv * Math.Clamp(c, .06f / lv, Math.Max(.06f / lv, 1 - .06f / lv)) + n * .03f;
            var light = Light(s, n) * (.5f * tint); light.A = 1;
            b.P.Add(p);
            b.U.Add(new Vector2(u0 + lu / Textures.StripLen * a, (strip + .02f + .96f * vFrac * c) / Textures.Strips));
            b.C.Add(light.Clamp());
        }
        for (int y = 0; y < nv; y++) for (int x = 0; x < nu; x++)
        {
            int i = start + y * (nu + 1) + x;
            b.I.Add(i); b.I.Add(i + 1); b.I.Add(i + nu + 2); b.I.Add(i); b.I.Add(i + nu + 2); b.I.Add(i + nu + 1);
        }
    }

    // Vertical face sliced into 1 m trim rows from the top down.
    void Wall(Batch b, float x0, float z0, float x1, float z1, float y0, float y1, Func<float, bool, int> strip, float tint = 1)
    {
        var du = new Vector3(x1 - x0, 0, z1 - z0);
        for (float top = y1; top > y0 + .001f; top -= 1)
        {
            float h = MathF.Min(1, top - y0);
            Quad(b, new Vector3(x0, top, z0), du, new Vector3(0, -h, 0), strip(top - h - y0, top >= y1 - .001f), ((x0 + z0) / Textures.StripLen) % 1, h, tint);
        }
    }

    void Block(Batch b, float x0, float y0, float z0, float x1, float y1, float z1, int strip, int top = -1, float tint = 1)
    {
        int S(float a, bool c) => strip;
        Wall(b, x0, z1, x1, z1, y0, y1, S, tint); Wall(b, x1, z0, x0, z0, y0, y1, S, tint);
        Wall(b, x1, z1, x1, z0, y0, y1, S, tint); Wall(b, x0, z0, x0, z1, y0, y1, S, tint);
        Quad(b, new Vector3(x0, y1, z0), new Vector3(x1 - x0, 0, 0), new Vector3(0, 0, z1 - z0), top < 0 ? strip : top, tint: tint);
    }

    // Free-form prop: a primitive mesh mapped onto one strip and lit per vertex.
    void Shape(Batch b, PrimitiveMesh mesh, Vector3 pos, int strip, Vector3 rot = default, Color? tint = null, bool glow = false, Vector3? scale = null, float lit = .05f)
    {
        var a = mesh.GetMeshArrays();
        var verts = a[(int)Mesh.ArrayType.Vertex].AsVector3Array();
        var normals = a[(int)Mesh.ArrayType.Normal].AsVector3Array();
        var uvs = a[(int)Mesh.ArrayType.TexUV].AsVector2Array();
        var basis = Basis.FromEuler(rot) * Basis.FromScale(scale ?? Vector3.One);
        var col = tint ?? Colors.White;
        int start = b.P.Count;
        for (int i = 0; i < verts.Length; i++)
        {
            var p = basis * verts[i] + pos; var n = (basis * normals[i]).Normalized();
            var light = glow ? new Color(1, 1, 1) : Light(new Vector3(p.X + n.X * .08f, MathF.Max(lit, p.Y + n.Y * .08f), p.Z + n.Z * .08f), n) * .5f;
            b.P.Add(p);
            b.U.Add(new Vector2(uvs[i].X * .25f, (strip + .05f + .9f * Math.Clamp(uvs[i].Y, 0, 1)) / Textures.Strips));
            b.C.Add(new Color(light.R * col.R, light.G * col.G, light.B * col.B).Clamp());
        }
        foreach (var i in a[(int)Mesh.ArrayType.Index].AsInt32Array()) b.I.Add(start + i);
    }

    static BoxMesh Bx(float x, float y, float z) => new() { Size = new Vector3(x, y, z) };
    static CylinderMesh Cyl(float top, float bottom, float h, int seg = 12) => new() { TopRadius = top, BottomRadius = bottom, Height = h, RadialSegments = seg, Rings = 1 };
    static SphereMesh Ball(float r, int seg = 10) => new() { Radius = r, Height = r * 2, RadialSegments = seg, Rings = seg / 2 };
    static TorusMesh Ring(float r, float tube, int seg = 16) => new() { InnerRadius = r - tube, OuterRadius = r + tube, Rings = seg, RingSegments = 6 };

    static int ChunkOf(float x, float z) => Math.Clamp((int)(z / (Chunk * Cell)), 0, Chunks - 1) * Chunks + Math.Clamp((int)(x / (Chunk * Cell)), 0, Chunks - 1);

    public void Build(MapDef def)
    {
        map = def; rnd = new Random(def.Seed); sunDir = def.Theme.SunDir.Normalized();
        for (int i = 0; i < solid.Length; i++) { solid[i] = new Batch(); hi[i] = new Batch(); lo[i] = new Batch(); }
        const int N = MapDef.Size;
        for (int j = 0; j < N; j++) for (int i = 0; i < N; i++)
        {
            if (map.Grid[i, j] == 'L') lamps.Add(new Vector3(i * Cell + 1, 3.1f, j * Cell + 1));
            if (map.Grid[i, j] == 'r' && i % 2 == 0 && j % 2 == 0) lamps.Add(new Vector3(i * Cell + 1, MapDef.RoofH - .2f, j * Cell + 1));
        }
        for (int j = 0; j < N; j++) for (int i = 0; i < N; i++)
        {
            int c = ChunkOf(i * Cell + 1, j * Cell + 1);
            if (map.Grid[i, j] == '#') Rock(solid[c], i, j); else Open(c, i, j);
        }

        Material = new ShaderMaterial { Shader = new Shader { Code = Shader } };
        Material.SetShaderParameter("tex", Textures.TrimSheet(map.Theme));
        for (int c = 0; c < solid.Length; c++)
        {
            Add(solid[c], 0, 0);
            Add(hi[c], 0, LodDistance);
            Add(lo[c], LodDistance, 0);
            Vertices += solid[c].P.Count + hi[c].P.Count;
        }
        AddOccluder();
        SiteLetters();
    }

    void Add(Batch b, float begin, float end)
    {
        var mesh = b.Mesh(Material);
        if (mesh != null) AddChild(new MeshInstance3D { Mesh = mesh, VisibilityRangeBegin = begin, VisibilityRangeEnd = end });
    }

    // Solid cells: roof caps, and taller buildings with windows set back from the streets.
    void Rock(Batch b, int i, int j)
    {
        float x = i * Cell, z = j * Cell, h = MapDef.WallH;
        bool edge = false;
        for (int a = -1; a <= 1; a++) for (int c = -1; c <= 1; c++) if (map.At(i + a, j + c) != '#') edge = true;
        if (edge) { Quad(b, new Vector3(x, h, z), new Vector3(Cell, 0, 0), new Vector3(0, 0, Cell), Textures.Base); return; }
        int block = (i / 3) * 7 + (j / 3) * 13 + map.Seed;
        float extra = block % 4;
        if (extra > 0)
        {
            int face = block % 2 == 0 ? Textures.Wall : Textures.Brick;
            Block(b, x, h, z, x + Cell, h + extra, z + Cell, face, Textures.Base);
            if (extra >= 2 && (i + j) % 2 == 0)
                foreach (var (dx, dz) in new[] { (0f, 1.02f), (0f, -1.02f), (1.02f, 0f), (-1.02f, 0f) })
                    Shape(b, Bx(dz != 0 ? .8f : .06f, 1, dz != 0 ? .06f : .8f), new Vector3(x + 1 + dx, h + 1, z + 1 + dz), Textures.Metal, tint: new Color(.3f, .38f, .5f));
        }
        else Quad(b, new Vector3(x, h, z), new Vector3(Cell, 0, 0), new Vector3(0, 0, Cell), Textures.Base);
    }

    static readonly (int di, int dj, int x0, int z0, int x1, int z1)[] Faces = { (0, -1, 0, 0, 1, 0), (1, 0, 1, 0, 1, 1), (0, 1, 1, 1, 0, 1), (-1, 0, 0, 1, 0, 0) };

    void Open(int c, int i, int j)
    {
        Batch b = solid[c], d = hi[c], l = lo[c];
        char ch = map.Grid[i, j]; float x = i * Cell, z = j * Cell;
        bool roofed = ch == 'r', paved = roofed || ch is 'A' or 'B' or 'P' || map.Id is "depot" or "range";
        if (ch != 'P')
            for (int k = 0; k < 2; k++) Quad(b, new Vector3(x, 0, z + k), new Vector3(Cell, 0, 0), new Vector3(0, 0, 1), paved ? Textures.Floor : Textures.Ground, (float)rnd.NextDouble());

        foreach (var f in Faces)
        {
            if (map.At(i + f.di, j + f.dj) != '#') continue;
            float x0 = x + f.x0 * Cell, z0 = z + f.z0 * Cell, x1 = x + f.x1 * Cell, z1 = z + f.z1 * Cell;
            int zone = (((i + f.di) >> 2) + ((j + f.dj) >> 2) * 3) % 3;
            int mid = zone == 1 ? Textures.Brick : Textures.Wall;
            float h = roofed ? MapDef.RoofH : MapDef.WallH;
            Wall(b, x0, z0, x1, z1, 0, h, (from, top) => from < .2f ? Textures.Base : top && !roofed ? Textures.Trim : zone == 2 && from < 1.5f ? Textures.Metal : mid);
            Dress(d, l, -f.di, -f.dj, (x0 + x1) / 2, (z0 + z1) / 2, h, roofed);
        }

        if (roofed)
        {
            Quad(b, new Vector3(x, MapDef.RoofH, z + Cell), new Vector3(Cell, 0, 0), new Vector3(0, 0, -Cell), Textures.Wood);
            Quad(b, new Vector3(x, MapDef.RoofH + .3f, z), new Vector3(Cell, 0, 0), new Vector3(0, 0, Cell), Textures.Base);
            foreach (var f in Faces)
            {
                char o = map.At(i + f.di, j + f.dj);
                if (o is 'r' or '#') continue;
                float x0 = x + f.x0 * Cell, z0 = z + f.z0 * Cell, x1 = x + f.x1 * Cell, z1 = z + f.z1 * Cell;
                Wall(b, x1, z1, x0, z0, MapDef.RoofH, MapDef.RoofH + .3f, (_, _) => Textures.Trim);
                // doorway header with posts, so openings read as framed archways
                var mid = new Vector3((x0 + x1) / 2, MapDef.RoofH - .15f, (z0 + z1) / 2);
                Shape(b, Bx(f.dj != 0 ? Cell : .3f, .3f, f.di != 0 ? Cell : .3f), mid, Textures.Brick);
                foreach (var (px, pz) in new[] { (x0, z0), (x1, z1) })
                    if (Corner(px, pz)) Shape(b, Bx(.22f, MapDef.RoofH, .22f), new Vector3(px, MapDef.RoofH / 2, pz), Textures.Brick);
            }
            Shape(d, Bx(Cell, .16f, .16f), new Vector3(x + 1, MapDef.RoofH - .08f, z + .1f), Textures.Wood);
            if (i % 2 == 0 && j % 2 == 0) foreach (var t in new[] { d, l }) Shape(t, Bx(.5f, .06f, .5f), new Vector3(x + 1, MapDef.RoofH - .04f, z + 1), Textures.Ground, glow: true);
        }
        else if (ch is 'c' or 'C')
        {
            float h = MapDef.PropHeight(ch), s = .35f; int levels = ch == 'C' ? 2 : 1;
            for (int k = 0; k < levels; k++) Block(b, x + s, k * h / levels, z + s, x + Cell - s, (k + 1) * h / levels, z + Cell - s, Textures.Wood, tint: k > 0 ? .9f : 1);
        }
        else if (ch == 'k')
        {
            Block(b, x, 0, z, x + Cell, 2.6f, z + Cell, Textures.Metal, tint: (i >> 2) % 2 == 0 ? .8f : 1);
            foreach (var (px, pz) in new[] { (0f, 0f), (Cell, 0f), (0f, Cell), (Cell, Cell) }) Shape(d, Bx(.12f, 2.62f, .12f), new Vector3(x + px, 1.3f, z + pz), Textures.Base);
        }
        else if (ch == 'P')
        {
            Block(b, x, 0, z, x + Cell, .3f, z + Cell, Textures.Base, Textures.Floor);
        }
        else if (ch == 'b')
        {
            var tint = rnd.Next(2) == 0 ? new Color(1, .55f, .45f) : new Color(.7f, .9f, 1);
            foreach (var (dx, dz) in new[] { (.66f, .66f), (1.36f, .75f), (.92f, 1.36f) })
            {
                Shape(d, Cyl(.33f, .33f, 1.1f, 16), new Vector3(x + dx, .55f, z + dz), Textures.Metal, tint: tint);
                foreach (var y in new[] { .04f, .38f, .72f, 1.1f }) Shape(d, Ring(.33f, .022f, 18), new Vector3(x + dx, y, z + dz), Textures.Base);
                Shape(l, Cyl(.34f, .34f, 1.1f, 7), new Vector3(x + dx, .55f, z + dz), Textures.Metal, tint: tint);
            }
        }
        else if (ch == 's')
        {
            for (int row = 0; row < 4; row++) for (int k = 0; k < 3 - row % 2; k++)
                Shape(d, Ball(.36f), new Vector3(x + .36f + k * .64f + (row % 2) * .32f, .13f + row * .23f, z + 1), Textures.Ground, tint: new Color(.9f, .85f, .72f), scale: new Vector3(1.05f, .42f, 1), lit: .97f);
            Shape(l, Bx(Cell, .95f, .75f), new Vector3(x + 1, .47f, z + 1), Textures.Ground, tint: new Color(.85f, .8f, .68f), lit: .97f);
        }
        else if (ch == 'm')
        {
            Block(b, x + .1f, 0, z + .5f, x + Cell - .1f, .9f, z + Cell - .5f, Textures.Wood);
            foreach (var px in new[] { .15f, Cell - .15f }) foreach (var pz in new[] { .5f, Cell - .5f }) Shape(d, Cyl(.035f, .035f, 2.4f, 6), new Vector3(x + px, 1.2f, z + pz), Textures.Wood);
            for (int k = 0; k < 6; k++) foreach (var t in new[] { d, l })
                Shape(t, Bx(.34f, .03f, 1.45f), new Vector3(x + .15f + k * .34f, 2.4f, z + 1), Textures.Ground, new Vector3(.16f, 0, 0), k % 2 == 1 ? new Color(1, .95f, .85f) : new Color(.95f, .35f, .22f));
            Color[] fruit = { new(1, .5f, .1f), new(.8f, .15f, .1f), new(.5f, .75f, .2f) };
            for (int k = 0; k < 14; k++) Shape(d, Ball(.09f, 8), new Vector3(x + .3f + k % 7 * .23f, .98f, z + .75f + k / 7 * .3f), Textures.Ground, tint: fruit[(i + (k >> 2)) % 3]);
        }
        else if (ch == 'F')
        {
            Block(b, x, 0, z, x + Cell, .55f, z + Cell, Textures.Base, Textures.Floor);
            Shape(b, Bx(1.7f, .02f, 1.7f), new Vector3(x + 1, .57f, z + 1), Textures.Metal, tint: new Color(.5f, .9f, 1));
            if (i % 2 == 0 && j % 2 == 0) foreach (var t in new[] { d, l })
            {
                Shape(t, Cyl(.22f, .34f, 1.3f), new Vector3(x + Cell, 1.2f, z + Cell), Textures.Wall);
                Shape(t, Cyl(.62f, .25f, .28f), new Vector3(x + Cell, 1.95f, z + Cell), Textures.Base);
                Shape(t, Ball(.2f), new Vector3(x + Cell, 2.3f, z + Cell), Textures.Trim);
            }
        }
        else if (ch == 'L')
        {
            foreach (var t in new[] { d, l })
            {
                Shape(t, Cyl(.06f, .1f, 3, 7), new Vector3(x + 1, 1.5f, z + 1), Textures.Base);
                Shape(t, Bx(.34f, .26f, .34f), new Vector3(x + 1, 3.1f, z + 1), Textures.Ground, tint: new Color(1, .9f, .65f), glow: true);
                Shape(t, Bx(.46f, .06f, .46f), new Vector3(x + 1, 3.26f, z + 1), Textures.Base);
            }
        }
        if (ch is 'A' or 'B')
        {
            var yellow = new Color(1, .85f, .2f);
            foreach (var f in Faces)
                if (map.At(i + f.di, j + f.dj) is not ('A' or 'B'))
                    Shape(b, Bx(f.dj != 0 ? Cell : .14f, .012f, f.di != 0 ? Cell : .14f), new Vector3(x + 1 + f.di * .93f, .007f, z + 1 + f.dj * .93f), Textures.Trim, tint: yellow);
        }
    }

    // A doorway post only where it meets a wall, so none stands in the middle of an opening.
    bool Corner(float px, float pz)
    {
        int i = (int)(px / Cell), j = (int)(pz / Cell);
        return map.At(i, j) == '#' || map.At(i - 1, j) == '#' || map.At(i, j - 1) == '#' || map.At(i - 1, j - 1) == '#';
    }

    // Procedural wall dressing: ledges, shuttered windows, pipes, awnings, vents and rubble.
    void Dress(Batch d, Batch l, int nx, int nz, float cx, float cz, float h, bool roofed)
    {
        float yaw = MathF.Atan2(nx, nz);
        Vector3 At(float outward, float y, float along = 0) => new(cx + nx * outward + MathF.Cos(yaw) * along, y, cz + nz * outward - MathF.Sin(yaw) * along);
        var turn = new Vector3(0, yaw, 0);
        float ledge = roofed ? 2.9f : 4.1f;
        Shape(d, Bx(2, .12f, .18f), At(.09f, ledge), Textures.Trim, turn);
        Shape(l, Bx(2, .12f, .18f), At(.09f, ledge), Textures.Trim, turn);
        double pick = rnd.NextDouble();
        if (pick < .14 && !roofed)
        {
            Shape(d, Bx(.95f, 1.15f, .06f), At(.035f, 2.7f), Textures.Metal, turn, new Color(.25f, .32f, .42f));
            foreach (var s in new[] { -.6f, .6f }) Shape(d, Bx(.3f, 1.15f, .07f), At(.06f, 2.7f, s), Textures.Wood, turn);
            Shape(d, Bx(1.2f, .1f, .22f), At(.11f, 2.07f), Textures.Base, turn);
            Shape(d, Bx(1.2f, .12f, .16f), At(.08f, 3.34f), Textures.Base, turn);
            Shape(d, Bx(.06f, 1.15f, .04f), At(.08f, 2.7f), Textures.Base, turn);
        }
        else if (pick < .2)
        {
            Shape(d, Cyl(.07f, .07f, h, 8), At(.12f, h / 2, .7f), Textures.Metal);
            foreach (var y in new[] { .6f, 1.8f, 3f }) Shape(d, Ring(.08f, .025f, 8), At(.12f, y, .7f), Textures.Base);
        }
        else if (pick < .25 && !roofed)
        {
            Shape(d, Bx(1.8f, .06f, .9f), At(.46f, 3.05f), Textures.Trim, new Vector3(.3f, yaw, 0), new Color(1, .75f, .6f));
            foreach (var s in new[] { -.82f, .82f }) Shape(d, Cyl(.025f, .025f, .9f, 5), At(.42f, 2.82f, s), Textures.Metal, new Vector3(-1, yaw, 0));
        }
        else if (pick < .3)
        {
            Shape(d, Bx(.6f, .45f, .25f), At(.13f, 2.4f), Textures.Metal, turn);
            for (float s = -.15f; s <= .16f; s += .1f) Shape(d, Bx(.5f, .03f, .03f), At(.27f, 2.4f + s), Textures.Base, turn);
        }
        if (rnd.NextDouble() < .3)
            for (int k = 0; k < 4; k++)
                Shape(d, Ball(.05f + (float)rnd.NextDouble() * .09f, 5), At(.12f + (float)rnd.NextDouble() * .2f, .04f, ((float)rnd.NextDouble() - .5f) * 1.8f), Textures.Base);
    }

    // Occlusion culling: every wall face bordering a street hides what is behind it.
    void AddOccluder()
    {
        var verts = new List<Vector3>(); var idx = new List<int>();
        for (int j = 0; j < MapDef.Size; j++) for (int i = 0; i < MapDef.Size; i++)
        {
            if (map.Grid[i, j] == '#') continue;
            foreach (var f in Faces)
            {
                if (map.At(i + f.di, j + f.dj) != '#') continue;
                var a = new Vector3((i + f.x0) * Cell, 0, (j + f.z0) * Cell); var b = new Vector3((i + f.x1) * Cell, 0, (j + f.z1) * Cell);
                var up = new Vector3(0, map.Grid[i, j] == 'r' ? MapDef.RoofH : MapDef.WallH, 0);
                int s = verts.Count;
                verts.Add(a); verts.Add(b); verts.Add(b + up); verts.Add(a + up);
                foreach (var k in new[] { 0, 1, 2, 0, 2, 3 }) idx.Add(s + k);
            }
        }
        var occ = new ArrayOccluder3D();
        occ.SetArrays(verts.ToArray(), idx.ToArray());
        AddChild(new OccluderInstance3D { Occluder = occ });
    }

    void SiteLetters()
    {
        if (map.Id == "range") return;
        foreach (var (letter, cx) in new[] { ("A", 25.5f), ("B", 6.5f) })
            AddChild(new Label3D { Text = letter, FontSize = 256, PixelSize = .008f, Modulate = new Color(1, .8f, .2f), OutlineSize = 24, Position = new Vector3(cx * Cell, 3.4f, 2 * Cell + .08f), Shaded = false });
    }

    /// <summary>Sun exposure at a point, used to darken the viewmodel in shade.</summary>
    public float Shade(Vector3 p) => map.Raycast(new Vector3(p.X, 1.2f, p.Z), sunDir, 90, out _, out _) ? .45f : 1;
}

/// <summary>Sky, fog and grading.</summary>
public static class Skies
{
    const string Code = @"shader_type sky;
uniform vec3 top : source_color; uniform vec3 low : source_color; uniform vec3 sun_dir;
float h(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float n(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
  return mix(mix(h(i), h(i + vec2(1, 0)), f.x), mix(h(i + vec2(0, 1)), h(i + vec2(1, 1)), f.x), f.y); }
void sky() {
  vec3 v = EYEDIR;
  vec3 c = mix(low, top, pow(clamp(v.y, 0.0, 1.0), 0.6));
  vec2 p = v.xz / (abs(v.y) + 0.25) * 2.2;
  float cl = n(p) * 0.55 + n(p * 2.3) * 0.3 + n(p * 5.1) * 0.15;
  c = mix(c, vec3(1.0, 0.97, 0.93), smoothstep(0.52, 0.8, cl) * clamp(v.y * 5.0, 0.0, 1.0) * 0.8);
  float s = max(dot(v, sun_dir), 0.0);
  c += vec3(1.0, 0.82, 0.55) * (pow(s, 900.0) * 3.0 + pow(s, 8.0) * 0.18);
  COLOR = c;
}";

    public static Godot.Environment Make(Theme t)
    {
        var m = new ShaderMaterial { Shader = new Shader { Code = Code } };
        m.SetShaderParameter("top", t.SkyTop); m.SetShaderParameter("low", t.SkyLow); m.SetShaderParameter("sun_dir", t.SunDir.Normalized());
        return new Godot.Environment
        {
            BackgroundMode = Godot.Environment.BGMode.Sky, Sky = new Sky { SkyMaterial = m, RadianceSize = Sky.RadianceSizeEnum.Size64 },
            AmbientLightSource = Godot.Environment.AmbientSource.Color, AmbientLightColor = t.Amb, AmbientLightEnergy = 1.1f,
            ReflectedLightSource = Godot.Environment.ReflectionSource.Sky,
            FogEnabled = true, FogMode = Godot.Environment.FogModeEnum.Depth, FogLightColor = t.Fog, FogDepthBegin = 35, FogDepthEnd = 160, FogSkyAffect = 0,
            AdjustmentEnabled = true,
        };
    }
}
