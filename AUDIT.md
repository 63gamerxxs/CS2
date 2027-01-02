# Audit (2027-01-02, from two gameplay recordings of the previous build)

| # | Problem | Cause | Status |
|---|---------|-------|--------|
| 1 | Hands float off the gun | Skinned arms posed separately from the weapon | Fixed: gloved hands modelled in gun space |
| 2 | Fights feel unfair and end fast | 5 m all-round vision, exact position from sounds, no lost-target memory, identical reactions | Fixed in code; balance not tried on a phone |
| 3 | Radar shows enemies behind you | Only wall sight was checked | Fixed |
| 4 | Dead screen shows your own ammo and weapons; kill feed covers weapon list | HUD ignored death and feed height | Fixed |
| 5 | Flat walls, no wear, blocky radar | Textures only | Fixed: 3D bricks near the player, roughness, smooth radar |
| 6 | Spectator view sits inside or behind teammates | Teammates spawn and walk through each other | Open |
| 7 | Death is one stiff fall; draw/inspect/holster animations missing | Procedural poses only | Open |
| 8 | Washed-out ground, roofs with no supports | Lighting exposure and map props | Open |
| 9 | Bots do not take cover, flank or coordinate | No cover points | Open |
| 10 | Sound: no music, occlusion or per-material footsteps | Not built | Open |

Plan: 6-9 next (movement, animation, lighting), then UI, audio, performance on a real phone.
