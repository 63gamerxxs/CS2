# Breachpoint

A 5v5 bomb-defusal FPS for phones (landscape), in the style of classic tactical shooters. Original maps, art, characters and sounds, all generated in code. Single player with bots.

## Play
- **Android:** open the latest run under *Actions → Build*, download `breachpoint-debug-apk`, unzip and install the APK.
- **Browser:** `npm install && npm run dev`

Desktop keys: WASD, mouse, Space (hold to bunny hop), Ctrl/C crouch, R reload, Q or 1-3 swap, right click scope, E plant/defuse, G/H/J grenades, B buy, Tab scores, F inspect. On touch, tap the score for the scoreboard.

## What's in it
- Maps: Saffron Court, Sandgate, Depot 9, Frostline
- Weapons: knife, 2 pistols, SMG, shotgun, 2 rifles, sniper; HE, flash and smoke grenades
- Rounds, economy, armor, defuse kit, half-time swap, first to 9
- Movement with air strafing and bunny hopping

## Techniques
| Technique | Where |
|---|---|
| Frustum culling | level split into 16 chunks, each with its own bounding sphere (`world.js`) |
| Occlusion culling | cached potentially visible set from wall sight lines (`nav.js`) |
| Draw call batching | merged chunk meshes on one material; merged gun and soldier parts |
| Level of detail | props per chunk, soldiers (rigged, low poly, impostor) |
| Billboard impostors | distant soldiers and the tree line (`models.js`) |
| Light baking | sun shadows, ambient occlusion and lamps into a lightmap at map load |
| Object pooling | tracers, particles, decals, casings, audio voices |
| Mesh quantization | 16-bit positions and UVs, 8-bit colours for level geometry |
| Trim sheets | one 8-strip texture per map (`textures.js`) |
| Tree shaking | named ES imports, bundled by Vite |
| Audio synthesis | every sound computed at start-up (`audio.js`) |
| Procedural generation | textures, wall dressing, props, models |

## Checks
`npm test` covers map connectivity, visibility culling, movement and match rules. CI runs tests, the web build and the Android debug APK.
