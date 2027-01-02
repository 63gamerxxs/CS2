# Audit (2027-01-02, from two gameplay recordings of the previous build)

| # | Problem | Cause | Status |
|---|---------|-------|--------|
| 1 | Hands float off the gun | Skinned arms posed separately from the weapon | Fixed: gloved hands modelled in gun space |
| 2 | Fights feel unfair and end fast | 5 m all-round vision, exact position from sounds, no lost-target memory, identical reactions | Fixed in code; balance not tried on a phone |
| 3 | Radar shows enemies behind you | Only wall sight was checked | Fixed |
| 4 | Dead screen shows your own ammo and weapons; kill feed covers weapon list | HUD ignored death and feed height | Fixed |
| 5 | Flat walls, no wear, blocky radar | Textures only | Fixed: 3D bricks near the player, roughness, smooth radar |
| 6 | Spectator view sits inside or behind teammates | Teammates walked through each other; first-person spectating | Fixed: solid bodies, over-the-shoulder camera |
| 7 | Every death is the same fall; holster animation missing | Procedural poses only | Deaths now fall three ways; holster open (draw and inspect already exist) |
| 8 | Washed-out ground, floating roofs | Exposure and no supports | Fixed: lower exposure, wall posts |
| 9 | Bots do not take cover, flank or coordinate | No cover points | Cover when hurt or reloading, some bots flank; team calls still open |
| 10 | No music, wall muffling or surface footsteps; bots walked silently | Not built | Fixed: original menu loop, muffling, three surfaces, bot footsteps. Not heard on a device |

Plan: UI polish, then performance on a real phone.

Playtest feedback (2027-01-02 09:10), addressed: bots slower with steadier strides, longer reaction and wider aim, no bot headshots on Easy/Normal, aim assist pulls onto near targets, attackers use separate lanes and call out, helmets on both sides, gear tints, weapon finishes (Settings > Game). Open: an exact CS2 UI copy is out of scope (original design only).
