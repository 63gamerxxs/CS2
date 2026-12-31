// Map layouts (carved from solid rock), collision boxes, ray casting, navigation and movement.
using System;
using System.Collections.Generic;
using Godot;
namespace Breachpoint;

public readonly record struct Box(Vector3 Min, Vector3 Max);

public sealed class Theme
{
    public Color SkyTop, SkyLow, Fog, Sun, Amb, Lamp, Ground, Floor, Wall, Brick, Base, Metal, Wood, Trim; public Vector3 SunDir; public bool Pine;
}

public sealed class MapDef
{
    public const int Size = 32; public const float Cell = 2, WallH = 5, RoofH = 3.4f;
    public string Id, Name, Blurb; public int Seed; public Theme Theme;
    public readonly char[,] Grid = new char[Size, Size];
    public readonly List<Box> Boxes = new();
    readonly List<Box>[] hash = new List<Box>[Size * Size];
    AStarGrid2D astar;

    public static float PropHeight(char c) => c switch { 'c' => 1.15f, 'C' => 2.4f, 'k' => 2.6f, 'b' => 1.15f, 's' => .95f, 'm' => 1, 'F' => .9f, 'P' => .3f, _ => 0 };
    public char At(int i, int j) => i < 0 || j < 0 || i >= Size || j >= Size ? '#' : Grid[i, j];
    public bool Walkable(int i, int j) => ".rABLP".IndexOf(At(i, j)) >= 0;
    public static Vector3 Center(int i, int j) => new((i + .5f) * Cell, 0, (j + .5f) * Cell);
    public static Vector2I CellOf(Vector3 p) => new((int)MathF.Floor(p.X / Cell), (int)MathF.Floor(p.Z / Cell));
    public string SiteAt(Vector3 p)
    {
        var c = CellOf(p); var ch = At(c.X, c.Y);
        if (ch == 'A') return "A"; if (ch == 'B') return "B";
        if (ch == 'P') return c.X > Size / 2 ? "A" : "B";
        return null;
    }
    public List<Vector3> Cells(Func<char, bool> test)
    {
        var list = new List<Vector3>();
        for (int j = 0; j < Size; j++) for (int i = 0; i < Size; i++) if (Walkable(i, j) && test(Grid[i, j])) list.Add(Center(i, j));
        return list;
    }

    public void Build()
    {
        Boxes.Clear();
        for (int i = 0; i < hash.Length; i++) hash[i] = new List<Box>();
        void Add(float x0, float y0, float z0, float x1, float y1, float z1) => Boxes.Add(new Box(new(x0, y0, z0), new(x1, y1, z1)));
        for (int j = 0; j < Size; j++) for (int i = 0; i < Size; i++)
        {
            char ch = Grid[i, j]; float x = i * Cell, z = j * Cell, h = PropHeight(ch);
            if (ch == '#') Add(x, 0, z, x + Cell, WallH, z + Cell);
            else if (ch == 'r') Add(x, RoofH, z, x + Cell, RoofH + .3f, z + Cell);
            else if (ch is 'c' or 'C') Add(x + .35f, 0, z + .35f, x + Cell - .35f, h, z + Cell - .35f);
            else if (ch is 'k' or 'F' or 'P') Add(x, 0, z, x + Cell, h, z + Cell);
            else if (ch == 'b') Add(x + .25f, 0, z + .25f, x + Cell - .25f, h, z + Cell - .25f);
            else if (ch == 'm') Add(x + .1f, 0, z + .5f, x + Cell - .1f, h, z + Cell - .5f);
            else if (ch == 's') Add(x, 0, z + .6f, x + Cell, h, z + Cell - .6f);
            else if (ch == 'L') Add(x + .9f, 0, z + .9f, x + 1.1f, 3, z + 1.1f);
        }
        foreach (var b in Boxes)
            for (int j = (int)(b.Min.Z / Cell); j <= Math.Min(Size - 1, (int)((b.Max.Z - .001f) / Cell)); j++)
                for (int i = (int)(b.Min.X / Cell); i <= Math.Min(Size - 1, (int)((b.Max.X - .001f) / Cell)); i++)
                    hash[j * Size + i].Add(b);

        astar = new AStarGrid2D { Region = new Rect2I(0, 0, Size, Size), CellSize = new Vector2(Cell, Cell), DiagonalMode = AStarGrid2D.DiagonalModeEnum.OnlyIfNoObstacles };
        astar.Update();
        for (int j = 0; j < Size; j++) for (int i = 0; i < Size; i++) astar.SetPointSolid(new Vector2I(i, j), !Walkable(i, j));
    }

    public List<Vector3> Path(Vector3 from, Vector3 to)
    {
        var list = new List<Vector3>();
        Vector2I a = CellOf(from), b = CellOf(to);
        if (!astar.IsInBoundsv(a) || !astar.IsInBoundsv(b)) return list;
        foreach (var id in astar.GetIdPath(a, b, true)) if (id != a) list.Add(Center(id.X, id.Y));
        return list;
    }

    /// <summary>Nearest hit of a unit ray against boxes and the ground.</summary>
    public bool Raycast(Vector3 o, Vector3 d, float max, out float dist, out Vector3 normal)
    {
        float Safe(float v) => MathF.Abs(v) < 1e-9f ? 1e-9f : v;
        d = new Vector3(Safe(d.X), Safe(d.Y), Safe(d.Z));
        var inv = new Vector3(1 / d.X, 1 / d.Y, 1 / d.Z);
        float best = max; int axis = -1;
        if (d.Y < 0 && -o.Y * inv.Y < best) { best = -o.Y * inv.Y; axis = 1; }
        int i = (int)MathF.Floor(o.X / Cell), j = (int)MathF.Floor(o.Z / Cell), si = d.X > 0 ? 1 : -1, sj = d.Z > 0 ? 1 : -1;
        float tx = ((i + (d.X > 0 ? 1 : 0)) * Cell - o.X) * inv.X, tz = ((j + (d.Z > 0 ? 1 : 0)) * Cell - o.Z) * inv.Z;
        float dx = MathF.Abs(Cell * inv.X), dz = MathF.Abs(Cell * inv.Z), entry = 0;
        while (entry <= best)
        {
            if (i >= 0 && j >= 0 && i < Size && j < Size)
                foreach (var b in hash[j * Size + i])
                {
                    float tmin = float.NegativeInfinity, tmax = float.PositiveInfinity; int ax = 0;
                    for (int k = 0; k < 3; k++)
                    {
                        float a = (b.Min[k] - o[k]) * inv[k], c = (b.Max[k] - o[k]) * inv[k];
                        float lo = MathF.Min(a, c);
                        if (lo > tmin) { tmin = lo; ax = k; }
                        tmax = MathF.Min(tmax, MathF.Max(a, c));
                    }
                    if (tmax >= MathF.Max(tmin, 0) && MathF.Max(tmin, 0) < best) { best = MathF.Max(tmin, 0); axis = ax; }
                }
            if (tx < tz) { entry = tx; tx += dx; i += si; } else { entry = tz; tz += dz; j += sj; }
        }
        dist = best; normal = Vector3.Zero;
        if (axis < 0) return false;
        normal[axis] = -MathF.Sign(d[axis]);
        return true;
    }

    public bool Sight(Vector3 a, Vector3 b)
    {
        var v = b - a; float len = v.Length();
        return len < .01f || !Raycast(a, v / len, len - .05f, out _, out _);
    }

    public Box? Overlap(Vector3 p, float height, float r)
    {
        int i0 = Math.Max(0, (int)MathF.Floor((p.X - r) / Cell)), i1 = Math.Min(Size - 1, (int)MathF.Floor((p.X + r) / Cell));
        int j0 = Math.Max(0, (int)MathF.Floor((p.Z - r) / Cell)), j1 = Math.Min(Size - 1, (int)MathF.Floor((p.Z + r) / Cell));
        for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++)
            foreach (var b in hash[j * Size + i])
                if (p.X + r > b.Min.X && p.X - r < b.Max.X && p.Z + r > b.Min.Z && p.Z - r < b.Max.Z && p.Y + height > b.Min.Y && p.Y < b.Max.Y) return b;
        return null;
    }
}

public sealed class Body { public Vector3 Pos, Vel; public bool Ground = true; public float Height = Movement.Stand; }

/// <summary>Source-style movement: friction, air strafing and bunny hopping.</summary>
public static class Movement
{
    public const float Run = 4.8f, Accel = 5.5f, Friction = 5.2f, Stop = 1.5f, AirAccel = 14, AirCap = .6f,
        Gravity = 15.2f, Jump = 6.1f, Step = .35f, Radius = .35f, Stand = 1.8f, Crouch = 1.3f, MaxHop = 9.5f;

    static void Accelerate(ref Vector3 v, Vector3 wish, float speed, float accel, float frameSpeed, float dt)
    {
        float add = speed - (v.X * wish.X + v.Z * wish.Z);
        if (add <= 0) return;
        v += wish * MathF.Min(add, accel * frameSpeed * dt);
    }

    public static (bool jumped, float landed) Move(Body b, Vector3 wish, float maxSpeed, bool jump, bool crouch, MapDef map, float dt)
    {
        float len = new Vector2(wish.X, wish.Z).Length();
        wish = len > 0 ? new Vector3(wish.X / len, 0, wish.Z / len) : Vector3.Zero;
        float speed = maxSpeed * MathF.Min(1, len), target = crouch ? Crouch : Stand;
        if (target < b.Height || map.Overlap(b.Pos, target, Radius) == null) b.Height = target;

        bool jumped = false;
        if (b.Ground && jump) { b.Vel.Y = Jump; b.Ground = false; jumped = true; } // jumping on the landing tick skips friction
        if (b.Ground)
        {
            float v = new Vector2(b.Vel.X, b.Vel.Z).Length();
            if (v > 0) { float s = MathF.Max(0, v - MathF.Max(v, Stop) * Friction * dt) / v; b.Vel.X *= s; b.Vel.Z *= s; }
            Accelerate(ref b.Vel, wish, speed, Accel, MathF.Max(speed, Stop), dt);
        }
        else Accelerate(ref b.Vel, wish, MathF.Min(speed, AirCap), AirAccel, speed, dt);
        float flat = new Vector2(b.Vel.X, b.Vel.Z).Length();
        if (flat > MaxHop) { b.Vel.X *= MaxHop / flat; b.Vel.Z *= MaxHop / flat; }

        b.Vel.Y -= Gravity * dt;
        bool wasGround = b.Ground;
        b.Ground = false;
        for (int axis = 0; axis < 3; axis += 2)
        {
            float d = b.Vel[axis] * dt;
            if (d == 0) continue;
            b.Pos[axis] += d;
            if (map.Overlap(b.Pos, b.Height, Radius) is not Box hit) continue;
            float up = hit.Max.Y - b.Pos.Y;
            if (wasGround && !jumped && up > 0 && up <= Step && map.Overlap(new Vector3(b.Pos.X, hit.Max.Y + .001f, b.Pos.Z), b.Height, Radius) == null)
                b.Pos.Y = hit.Max.Y + .001f;
            else { b.Pos[axis] -= d; b.Vel[axis] = 0; }
        }
        b.Pos.Y += b.Vel.Y * dt;
        var under = map.Overlap(b.Pos, b.Height, Radius);
        float landed = 0;
        if (under != null || b.Pos.Y <= 0)
        {
            if (b.Vel.Y <= 0) { landed = -b.Vel.Y; b.Pos.Y = under is Box u ? u.Max.Y + .001f : 0; b.Ground = true; }
            else b.Pos.Y = under.Value.Min.Y - b.Height - .001f;
            b.Vel.Y = 0;
        }
        return (jumped, wasGround ? 0 : landed);
    }
}

public static class Maps
{
    static Color C(string hex) => Color.FromHtml(hex);
    static readonly string[] Common = { "11,26,10,5", "12,2,8,5", "2,2,8,8", "22,2,8,8", "9,3,3,3", "20,3,3,3" };

    // Rectangles are "x,z,w,h" in cells. Legend: c crate, C stacked, k container, b barrels, s sandbags,
    // L lamp, m market stall, F fountain, P raised platform.
    static MapDef Make(string id, string name, string blurb, int seed, Theme theme, string open, string roof, params (char, string)[] props)
    {
        var m = new MapDef { Id = id, Name = name, Blurb = blurb, Seed = seed, Theme = theme };
        for (int i = 0; i < MapDef.Size; i++) for (int j = 0; j < MapDef.Size; j++) m.Grid[i, j] = '#';
        void Fill(char ch, string spec)
        {
            foreach (var r in spec.Split(' ', StringSplitOptions.RemoveEmptyEntries))
            {
                var p = Array.ConvertAll(r.Split(','), int.Parse);
                for (int j = p[1]; j < p[1] + (p.Length > 3 ? p[3] : 1); j++) for (int i = p[0]; i < p[0] + (p.Length > 2 ? p[2] : 1); i++) m.Grid[i, j] = ch;
            }
        }
        foreach (var r in Common) Fill('.', r);
        Fill('.', open); Fill('r', roof); Fill('A', "23,3,5,5"); Fill('B', "4,3,5,5");
        foreach (var (ch, spec) in props) Fill(ch, spec);
        m.Build();
        return m;
    }

    public static readonly MapDef[] All =
    {
        Make("saffron", "Saffron Court", "Old-town souk in the afternoon sun", 5,
            new Theme { SkyTop = C("3d7ec9"), SkyLow = C("f0dfc0"), Fog = C("e2cfa8"), Sun = new(1.2f, 1.0f, .72f), SunDir = new(-.42f, .72f, .55f), Amb = new(.4f, .45f, .6f), Lamp = new(1.6f, .95f, .42f),
                Ground = C("b79c70"), Floor = C("a48f72"), Wall = C("d4b78a"), Brick = C("b9744c"), Base = C("9a8466"), Metal = C("3e7c78"), Wood = C("9c6a36"), Trim = C("a4502f") },
            "2,24,9,5 21,25,9,4 2,17,3,8 2,15,10,3 5,10,4,6 27,19,3,7 20,19,10,3 20,9,3,11 23,9,4,3 11,13,8,8 14,21,3,6 14,7,3,6 8,9,6,3 18,15,3,3",
            "5,11,4,4 20,13,3,4 14,8,3,4 9,3,3,3",
            ('F', "14,16,2,2"), ('m', "11,13 18,20 2,26 29,27 22,2 9,2"), ('c', "24,6 6,4 12,19 21,21 3,19 28,22"), ('C', "26,4 4,6 11,17 25,10"),
            ('P', "23,3,5,2 4,3,5,1"), ('b', "29,2 2,2 18,13 8,15 21,9"), ('s', "25,8 5,8 15,9"), ('L', "29,9 2,9 13,27 19,2 11,20 18,16")),
        Make("sandgate", "Sandgate", "Sun-baked market town", 7,
            new Theme { SkyTop = C("3f7fc4"), SkyLow = C("d9e6ee"), Fog = C("d8cfb8"), Sun = new(1.15f, 1.02f, .8f), SunDir = new(.45f, .8f, .3f), Amb = new(.45f, .5f, .62f), Lamp = new(1.5f, .9f, .4f),
                Ground = C("bda070"), Floor = C("a99a80"), Wall = C("cdb488"), Brick = C("b07552"), Base = C("8d8270"), Metal = C("6f7f7a"), Wood = C("a9793f"), Trim = C("8a5a38") },
            "2,25,9,4 2,10,4,16 21,25,9,4 26,10,4,16 14,9,4,17 14,7,4,3 6,17,8,3 18,13,8,3 9,11,5,3 8,9,3,3",
            "2,15,4,4 18,13,5,3 9,3,3,3",
            ('c', "24,5 25,5 27,7 5,5 7,3 15,17 28,18 3,22 12,28 19,27"), ('C', "25,4 4,6 16,13 22,8,2,1 8,7"), ('P', "22,2,8,2 2,2,8,1"),
            ('b', "29,2 2,2 17,22 6,25 21,5"), ('s', "23,8 28,4 6,8 14,11 12,6"), ('L', "29,9 2,9 14,25 19,2")),
        Make("depot", "Depot 9", "Freight yard at dusk", 23,
            new Theme { SkyTop = C("1c2448"), SkyLow = C("d9785a"), Fog = C("6b5566"), Sun = new(1.05f, .68f, .48f), SunDir = new(-.65f, .5f, .35f), Amb = new(.45f, .46f, .7f), Lamp = new(2.2f, 1.6f, .85f),
                Ground = C("63625e"), Floor = C("77787a"), Wall = C("8a8f94"), Brick = C("86503f"), Base = C("4d5054"), Metal = C("3f6276"), Wood = C("8d6b45"), Trim = C("c49a2c"), Pine = true },
            "2,22,9,7 2,10,6,13 21,22,9,7 24,10,6,13 13,18,6,9 11,11,10,8 14,7,4,4 8,13,3,3 21,13,3,3 8,24,5,2 19,24,3,2",
            "11,11,10,8 2,14,6,5 9,3,3,3",
            ('k', "24,6,3,1 5,3,1,3 3,25,3,1 26,24,1,3 27,14,1,3"), ('c', "23,4 7,7 13,13 18,16 16,21 5,12"), ('C', "15,14,2,2 28,8 2,7 12,17 19,12"),
            ('P', "22,2,8,1 2,2,8,1"), ('b', "29,2 2,2 13,26 29,28 7,18 20,18"), ('s', "25,8 4,8 15,23 15,5"), ('L', "13,2 18,2 22,9 9,9 13,20 18,20 13,12 18,17 4,20 27,20 3,15 6,17")),
        Make("frostline", "Frostline", "Snowbound research post", 41,
            new Theme { SkyTop = C("7d99b8"), SkyLow = C("e6edf3"), Fog = C("ccd8e4"), Sun = new(.9f, .93f, 1.0f), SunDir = new(.3f, .65f, -.55f), Amb = new(.55f, .62f, .76f), Lamp = new(1.8f, 1.2f, .6f),
                Ground = C("d6dde6"), Floor = C("8b939c"), Wall = C("bac1c7"), Brick = C("6e5a50"), Base = C("5f6a74"), Metal = C("a2462f"), Wood = C("7a5c40"), Trim = C("33465a"), Pine = true },
            "2,24,9,5 2,10,3,14 4,16,6,3 21,24,9,5 27,10,3,14 22,16,6,3 9,14,14,6 14,19,4,7 15,7,3,7 9,7,3,8 20,7,3,8",
            "9,7,3,7 20,7,3,7 14,21,4,4",
            ('k', "15,16,2,2"), ('c', "24,7 7,4 10,18 21,15 28,20 3,13"), ('C', "26,4,1,2 5,4,1,2 12,14 19,19 16,10"), ('P', "22,2,8,1 2,2,8,1"),
            ('b', "2,2 29,2 9,19 22,14 12,2"), ('s', "25,7 6,7 15,25 16,4 13,17 18,16"), ('L', "9,26 22,26 13,15 19,15 2,9 29,9")),
        Make("range", "Training Yard", "Flat range for aim practice", 3,
            new Theme { SkyTop = C("2f5f9e"), SkyLow = C("cfe0ee"), Fog = C("c8d4de"), Sun = new(1.0f, .98f, .92f), SunDir = new(.3f, .8f, .45f), Amb = new(.55f, .6f, .7f), Lamp = new(1, .9f, .7f),
                Ground = C("7d8287"), Floor = C("8d9297"), Wall = C("9aa3ad"), Brick = C("7b5a4a"), Base = C("4f565e"), Metal = C("d0722c"), Wood = C("9a7348"), Trim = C("e0a030") },
            "6,6,20,25", "", ('b', "7,29 24,29"), ('c', "7,7 24,7")),
    };

    public static readonly Vector2I[][] Spawns =
    {
        new Vector2I[] { new(15, 29), new(13, 28), new(17, 28), new(14, 30), new(18, 30) },  // attackers
        new Vector2I[] { new(15, 3), new(13, 4), new(17, 4), new(14, 2), new(18, 2) },       // defenders
    };
}
