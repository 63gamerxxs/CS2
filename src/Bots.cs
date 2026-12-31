// Bot brain: spot, aim, shoot, walk to the objective, plant and defuse.
using System;
using System.Collections.Generic;
using Godot;
namespace Breachpoint;

public partial class Game
{
    static readonly (float react, float error, float turn, int burst)[] Skill = { (.75f, .09f, 4, 3), (.45f, .055f, 7, 4), (.24f, .03f, 11, 6), (.13f, .016f, 15, 8) };

    Vector3 BotGoal(Actor a)
    {
        if (a.HeardT > 0 && Planted == null && Carrier != a) return a.Heard;
        if (Mode == Mode.Deathmatch)
        {
            if (a.Route.Count == 0) a.Post = Pick(Map.Cells(c => c is '.' or 'A' or 'B' or 'r'));
            return a.Post;
        }
        if (a.Team == "T")
        {
            if (Planted is Vector3 p) return p + new Vector3((a.Id % 3 - 1) * 4, 0, a.Id % 2 * 8 - 4);
            return Dropped ?? a.Post;
        }
        return Planted ?? a.Post;
    }

    void BotStep(Actor a, float dt)
    {
        int level = Settings.I("bots"); var skill = Skill[level];
        a.Think -= dt; a.HeardT -= dt;
        if (a.Think <= 0)
        {
            a.Think = .15f;
            Actor best = null; float bestD = 55;
            foreach (var o in Actors)
            {
                if (!o.Alive || o.Team == a.Team) continue;
                float d = Flat(a.Body.Pos, o.Body.Pos);
                bool facing = MathF.Abs(AngleDiff(YawTo(a.Body.Pos, o.Body.Pos), a.Yaw)) < 1.05f;
                if (d < bestD && (facing || d < 5 || a.Target == o) && a.Blind < .5f && CanSee(a, o)) { best = o; bestD = d; }
            }
            if (best != a.Target) { a.Target = best; a.Seen = 0; }
        }

        Vector3 wish = Vector3.Zero; bool jump = false, crouch = false;
        float wantYaw = a.Yaw, wantPitch = 0;
        var t = a.Target is { Alive: true } ? a.Target : null;
        if (t != null)
        {
            a.Seen += dt;
            float aimY = t.Body.Pos.Y + t.Body.Height * (level >= 2 && a.Seen > .8f ? .9f : .68f), err = skill.error * MathF.Max(.3f, 1 - a.Seen * .5f);
            wantYaw = YawTo(a.Eye, t.Body.Pos) + MathF.Sin(Time * 5.3f + a.Id * 7) * err;
            wantPitch = MathF.Atan2(aimY - a.Eye.Y, Flat(a.Eye, t.Body.Pos)) + MathF.Cos(Time * 4.1f + a.Id * 3) * err * .6f;
            if (a.Seen > skill.react && MathF.Abs(AngleDiff(wantYaw, a.Yaw)) < .12f)
            {
                if (!Rules.Weapons[a.Current].Auto || a.Shots % (skill.burst + 1) < skill.burst) Fire(a);
                else { a.Shots++; a.Cool = .28f; }
            }
            if (level > 0 && Flat(a.Body.Pos, t.Body.Pos) > 14) crouch = a.Id % 3 == 0;
        }
        else
        {
            a.Shots = 0;
            var goal = BotGoal(a);
            if (a.Route.Count == 0 || Flat(a.Goal, goal) > 3) { a.Goal = goal; a.Route = Map.Path(a.Body.Pos, goal); }
            while (a.Route.Count > 0 && Flat(a.Body.Pos, a.Route[0]) < .7f) a.Route.RemoveAt(0);
            if (a.Route.Count > 0 && Flat(a.Body.Pos, goal) > 1.3f)
            {
                wish = a.Route[0] - a.Body.Pos; wish.Y = 0;
                wantYaw = MathF.Atan2(-wish.X, -wish.Z);
                a.Stuck = new Vector2(a.Body.Vel.X, a.Body.Vel.Z).Length() < 1 ? a.Stuck + dt : 0;
                if (a.Stuck > .4f) { jump = true; wish += new Vector3(MathF.Sin(Time * 3 + a.Id), 0, MathF.Cos(Time * 3 + a.Id)) * 2; }
                if (a.Stuck > 1.5f) { a.Route.Clear(); a.Stuck = 0; }
            }
            else if (a.Team == "CT" && Planted == null) wantYaw = MathF.PI + MathF.Sin(Time * .5f + a.Id) * 1.3f;
            else wantYaw += dt * .8f;
            var w = Rules.Weapons[a.Current]; var (mag, reserve) = a.Ammo.GetValueOrDefault(a.Current);
            if (mag < w.Mag * .4f) StartReload(a);
            if (a.Slot != 2 && mag == 0 && reserve == 0) a.Slot = a.Slot == 0 ? 1 : 2;
        }
        float turn = MathF.Min(1, skill.turn * dt);
        a.Yaw += AngleDiff(wantYaw, a.Yaw) * turn;
        a.Pitch += (wantPitch - a.Pitch) * turn;
        bool busy = UseBomb(a, CanPlant(a) && (t == null || a.Seen > 3) || CanDefuse(a) && t == null, dt) > 0;
        if (Phase == Phase.Freeze || busy) { wish = Vector3.Zero; jump = false; a.Stuck = 0; }
        Movement.Move(a.Body, wish, Movement.Run * Rules.Weapons[a.Current].Speed, jump, crouch || busy, Map, dt);
    }
}
