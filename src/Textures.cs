// Procedural textures: one trim sheet per map theme plus soft particle sprites.
using System;
using Godot;
namespace Breachpoint;

public static class Textures
{
    public const int Strips = 8, Size = 2048, StripH = Size / Strips;
    public const float StripLen = 8; // metres per horizontal repeat; each strip is 1 m tall
    public const int Ground = 0, Floor = 1, Wall = 2, Brick = 3, Base = 4, Metal = 5, Wood = 6, Trim = 7;

    sealed class Canvas
    {
        public readonly byte[] P = new byte[Size * Size * 3];
        public void Rect(int x, int y, int w, int h, Color c, float a = 1)
        {
            int x1 = Math.Min(Size, x + w), y1 = Math.Min(Size, y + h);
            for (int j = Math.Max(0, y); j < y1; j++) for (int i = Math.Max(0, x); i < x1; i++)
            {
                int k = (j * Size + i) * 3;
                P[k] = (byte)(P[k] + (c.R * 255 - P[k]) * a); P[k + 1] = (byte)(P[k + 1] + (c.G * 255 - P[k + 1]) * a); P[k + 2] = (byte)(P[k + 2] + (c.B * 255 - P[k + 2]) * a);
            }
        }
        public void Bevel(int x, int y, int w, int h, int d = 3)
        {
            Rect(x, y, w, d, Colors.White, .22f); Rect(x, y, d, h, Colors.White, .22f);
            Rect(x, y + h - d, w, d, Colors.Black, .32f); Rect(x + w - d, y, d, h, Colors.Black, .32f);
        }
    }

    static void Noise(Canvas c, Random r, int y, int count, int size, float alpha)
    {
        for (int k = 0; k < count; k++)
        {
            int s = Math.Max(1, (int)(size * (.3 + r.NextDouble())));
            c.Rect(r.Next(Size), y + r.Next(Math.Max(1, StripH - s)), s, s, r.Next(2) == 0 ? Colors.Black : Colors.White, (float)r.NextDouble() * alpha);
        }
    }

    static void Cracks(Canvas c, Random r, int y, int n)
    {
        for (int k = 0; k < n; k++)
        {
            float x = r.Next(Size), cy = y + r.Next(StripH);
            for (int s = 0; s < 90; s++)
            {
                x += (float)r.NextDouble() * 3 - 1.5f; cy = Math.Clamp(cy + (float)r.NextDouble() * 3 - 1.5f, y + 2, y + StripH - 3);
                c.Rect((int)x, (int)cy, 2, 2, Colors.Black, .25f);
            }
        }
    }

    static void Blocks(Canvas c, Random r, int y, int rows, int cols, int gap, Color color)
    {
        int bw = Size / cols, bh = StripH / rows;
        c.Rect(0, y, Size, StripH, color.Darkened(.35f));
        for (int j = 0; j < rows; j++) for (int i = -1; i < cols; i++)
        {
            int x = i * bw + (j % 2) * bw / 2, by = y + j * bh;
            float shade = (float)r.NextDouble() * .16f; var tint = r.Next(2) == 0 ? Colors.Black : new Color(1, .94f, .88f);
            void Draw(int px) { c.Rect(px + gap, by + gap, bw - gap, bh - gap, color); c.Rect(px + gap, by + gap, bw - gap, bh - gap, tint, shade); c.Bevel(px + gap, by + gap, bw - gap, bh - gap); }
            Draw(x); if (x < 0) Draw(x + Size); // wraps so the strip tiles
        }
    }

    public static ImageTexture TrimSheet(Theme t)
    {
        var c = new Canvas(); var r = new Random(99);
        Color[] colors = { t.Ground, t.Floor, t.Wall, t.Brick, t.Base, t.Metal, t.Wood, t.Trim };
        for (int s = 0; s < Strips; s++)
        {
            int y = s * StripH; var col = colors[s];
            c.Rect(0, y, Size, StripH, col);
            if (s == Ground) { Noise(c, r, y, 9000, 4, .22f); Noise(c, r, y, 160, 14, .2f); }
            else if (s == Floor) { Blocks(c, r, y, 2, 16, 3, col); Cracks(c, r, y, 14); }
            else if (s == Wall)
            {
                Noise(c, r, y, 500, 40, .07f); Cracks(c, r, y, 9);
                for (int n = 0; n < 24; n++)
                {
                    int x = r.Next(Size), w = 3 + r.Next(14), h = (int)(StripH * (.3 + r.NextDouble() * .7));
                    for (int k = 0; k < 8; k++) c.Rect(x, y + k * h / 8, w, h / 8, new Color(.24f, .16f, .08f), .18f * (1 - k / 8f));
                }
            }
            else if (s == Brick) Blocks(c, r, y, 5, 24, 4, col);
            else if (s == Base) { Blocks(c, r, y, 2, 10, 6, col); Cracks(c, r, y, 6); }
            else if (s == Metal)
            {
                for (int x = 0; x < Size; x += 32) for (int k = 0; k < 32; k++)
                {
                    float v = MathF.Sin(k / 32f * MathF.Tau);
                    c.Rect(x + k, y, 1, StripH, v > 0 ? Colors.White : Colors.Black, MathF.Abs(v) * .28f);
                }
                for (int n = 0; n < 160; n++) c.Rect(r.Next(Size), y + r.Next(StripH - 14), 4 + r.Next(24), 3 + r.Next(10), new Color(.5f, .24f, .08f), (float)r.NextDouble() * .4f);
                for (int x = 8; x < Size; x += 64) { c.Rect(x, y + 14, 7, 7, Colors.Black, .45f); c.Rect(x, y + StripH - 20, 7, 7, Colors.Black, .45f); }
            }
            else if (s == Wood) // one crate panel per metre
            {
                int p = Size / 8, f = 26;
                for (int i = 0; i < 8; i++)
                {
                    int x = i * p;
                    for (int b = 0; b < 5; b++) { c.Rect(x, y + b * StripH / 5, p, StripH / 5, Colors.Black, (float)r.NextDouble() * .14f); c.Rect(x, y + b * StripH / 5, p, 3, Colors.Black, .4f); }
                    for (int n = 0; n < 60; n++) c.Rect(x + r.Next(p - 60), y + r.Next(StripH), 20 + r.Next(40), 1, new Color(.27f, .15f, .05f), .3f);
                    for (int px = f; px < p - f; px++)
                    {
                        int dy = y + f + (px - f) * (StripH - 2 * f - 24) / (p - 2 * f);
                        c.Rect(x + px, dy, 1, 24, col); c.Rect(x + px, dy, 1, 3, Colors.White, .2f); c.Rect(x + px, dy + 21, 1, 3, Colors.Black, .3f);
                    }
                    foreach (var (bx, by, bw, bh) in new[] { (0, 0, p, f), (0, StripH - f, p, f), (0, f, f, StripH - 2 * f), (p - f, f, f, StripH - 2 * f) })
                    { c.Rect(x + bx, y + by, bw, bh, col.Darkened(.12f)); c.Bevel(x + bx, y + by, bw, bh); }
                    foreach (var nx in new[] { 10, p - 18 }) foreach (var ny in new[] { 10, StripH - 18 }) c.Rect(x + nx, y + ny, 8, 8, new Color(.2f, .18f, .15f));
                }
            }
            else { c.Bevel(0, y, Size, 46, 6); c.Bevel(0, y + 56, Size, 128, 6); c.Bevel(0, y + 200, Size, 56, 6); Noise(c, r, y, 700, 9, .25f); }
            Noise(c, r, y, 5000, 2, .16f);
        }
        var img = Image.CreateFromData(Size, Size, false, Image.Format.Rgb8, c.P);
        img.GenerateMipmaps();
        return ImageTexture.CreateFromImage(img);
    }

    static ImageTexture soft;
    public const int SoftSize = 64;
    public static ImageTexture Soft()
    {
        if (soft != null) return soft;
        var img = Image.CreateEmpty(64, 64, false, Image.Format.Rgba8);
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++)
        {
            float d = new Vector2(x - 31.5f, y - 31.5f).Length() / 32;
            img.SetPixel(x, y, new Color(1, 1, 1, Mathf.Clamp(1 - d * d, 0, 1)));
        }
        return soft = ImageTexture.CreateFromImage(img);
    }
}
