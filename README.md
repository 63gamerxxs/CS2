# Breachpoint

A native 5v5 tactical FPS for Android, written in **C#** with **Godot 4.4 (.NET)**. No WebView, no web code. Maps, textures, models and sounds are all generated in code.

## Modes
- **Competitive**: bomb defusal with bots, economy, halftime.
- **Deathmatch**: instant respawn with bots.
- **Practice alone**: no bots, free weapons, unlimited ammo, target dummies.
- **Aim trainer**: flick, tracking and reaction drills with saved best scores.

## Controls
Touch: left side moves, right side looks, on-screen buttons for the rest.
Keyboard: WASD, mouse, Space, Ctrl/C, R, E, B (buy), Q, F, 1-7, Tab, Esc.

## Build
The **Build** workflow compiles the C#, runs the bot self test and uploads `breachpoint-apk`.
Locally: open the folder in Godot 4.4.1 .NET, or run `dotnet build && godot -- --selftest`.
The APK is debug-signed and arm64 only. Godot's C# Android export is marked experimental.

## Code
`src/Data.cs` weapons and settings, `Maps.cs` maps and movement, `World.cs` rendering and light baking, `Models.cs` guns and soldiers, `Game.cs` and `Bots.cs` gameplay, `Hud.cs` and `Menu.cs` interface.
