# The Shire — Visual Polish Log (30 Dec 2026)

Baseline commit: `14c0dac` ("The Shire: a relaxing drive through an endless English countryside")

## Summary of Shipped Commits

1. **`bfad49a` — Iteration 1: Solid outward-wound capped hedges and dry-stone wall end caps**
   - Fixed inverted triangle winding in `hedge_run()` (`src/by_chunk.c`), which previously caused backface culling to hide the outside of every hedge and expose the hollow interior.
   - Added 2-ring rounded dome end caps (`hedge_cap()`) grounded `-0.38 m` into the verge so hedges are completely sealed at every gate, passing place, and junction.
   - Upgraded hedge cross-sections to `NS = 11` (LOD 0) with arc-length `V` UVs (no vertical leaf stretching), multi-octave organic displacement, subtle base AO darkening, and removed the floating `M_CARD` leaf-card slabs.
   - Added solid outward-facing end caps, grounded stone end piers, and tightly-packed weathered natural coping stones to `wall_run()`.

2. **`0a7e4f1` — Iteration 2: Tesla Model X redesign, panoramic glass roof, 3D turbine wheels, UK `OP26 SHR` plates, cockpit polish**
   - Added baked texture layer `L_PLATE = 19` (`tools/genassets.py`, `assets/shire.pak`, `src/by_layers.h`) containing crisp UK-style number plates: `OP26 SHR` (white front + yellow rear with UK green EV flash) for the Model X, and `GL24 BWD` (white front + yellow rear) for traffic.
   - Added crisp acrylic plate material handling and tightened lamp emissive intensity in `shaders/world.fs` so dusk/night headlights no longer blow out into white fog blocks.
   - Fixed reflection-inverted winding (`det = -1`) in `build_wheel()` (`src/by_models.c`) that previously culled outer tyres and spokes; replaced with proper `+90°` Z-rotation and 3D 10-spoke gunmetal Tesla turbine wheels with dark brake discs and red brake calipers.
   - Narrowed/shortened underside floor pan in `loft_body()` so it no longer clips tyres or protrudes past the rear bumper.
   - Redesigned `build_modelx()` with a sweeping panoramic glass windscreen + full glass roof, gloss-black B/C pillars, sleek red A-pillar/cant rails, smooth grille-less nose with slim lower intake and Tesla T badges, matte-black rear lip spoiler, rear diffuser, chrome tailgate bar, flush chrome handles meeting at the B-pillar, flush LED light bars, white front / yellow rear `OP26 SHR` plates, and cleaner cockpit/wipers.

3. **`1f54320` — Iteration 3: Smooth tree canopies, traffic wheel arches & UK plates, humpback bridge arch fix, cottage sills/porches, natural lake shorelines**
   - Smoothed `M_FOLIAGE` vertex normals in `build_tree()` (`src/by_models.c`) toward the outward crown shell so oak/ash/beech/willow canopies read as soft leafy domes instead of flat-shaded polygons (0 extra GPU cost).
   - Added wheel arches + dark wheel-well housings, bumpers, grille, wing mirrors, and UK `GL24 BWD` plates to `build_hatch()`; added wing mirrors, twin rear door windows/seam, rubbing strips, and UK plates to `build_van()`; added curved rear mudguards, exhaust stack, front ballast weights, cab seat, and rear yellow plate to `build_tractor()`; added wheel-arch flares, wing mirrors, and UK plates to `build_4x4()`.
   - Upgraded `humpback()` (`src/by_chunk.c`) to `N = 28` with smooth arch springing, wider spandrel walls (eliminating the UV seam tear and grass poke-through), continuous stone parapet coping, and proud stone voussoirs.
   - Upgraded `cottage()` (`src/by_chunk.c`) with darker stone foundation plinths, 3D protruding stone window sills and lintels, slate front-door porch hoods, and warmer Cotswold cream/limewash render.
   - Replaced flat sandy lake banks in `shaders/terrain.fs` with a damp mossy/reedy dark-earth-to-grass shoreline gradient, and deepened lake water tint/sky reflections in `shaders/water.fs`.

4. **Iteration 4 (this commit) — README screenshots & POLISH.md**
   - Refreshed `screenshots/final_s1.png`, `final_s2.png`, `final_s3.png`, `final_s5.png`, `final_s7.png` from verified Raspberry Pi 5 V3D 7.1.10.2 captures.

## Raspberry Pi 5 Verification (Zen Station, `192.168.1.90`)

- **GPU:** V3D 7.1.10.2, OpenGL ES 3.1 Mesa 26.2.8, Cortex-A76 native `-O2` build (0 compiler warnings).
- **Real Display (`tools/play.sh shire` on tty7, `1920x1080@60Hz`, plane-scaled from `1280x720`):**
  - Steady-state frame rate: **30.0 fps locked** (`29.9–30.1 fps`, `cpu+submit 2.97–5.37 ms avg`, `scene scale 1.00`, `0 busy retries, 0 dropped`).
  - **0 GL errors** across 396 frames; PipeWire audio `2580 blocks written, 0 write errors`.
  - Clean exit back to `tty1` (launcher untouched).
- **Pi 5 V3D GPU Preset Scenes (1280x720, headless, 0 GL errors on all 12 captures):**
  - Scene 1 (Afternoon lane): 33.3 fps
  - Scene 2 (Humpback bridge): 41.7 fps
  - Scene 3 (Single-track cottages & tractor): 33.5 fps
  - Scene 4 (Dusk village): 36.0 fps
  - Scene 5 (Night drive): 36.6 fps
  - Scene 6 (Rain cockpit): 31.1 fps
  - Scene 7 (Misty dawn lake): 33.4 fps
  - Scene 8 (Drizzle hedged lane): 37.5 fps
  - Scene 9 (Midday lane & walls): 42.1 fps
  - Model X Front / Rear / Side close-ups: 43.3 / 39.5 / 42.8 fps

## Artifacts (Local Box, Untracked)

- `shots/polish/before/` — Baseline Pi 5 renders (9 scenes + Model X front/rear/side).
- `shots/polish/after/` — Final Pi 5 renders (9 scenes + Model X front/rear/side + `contact-sheet.png`).
- `shots/polish/comparisons/` — Side-by-side before/after comparison sheets.
