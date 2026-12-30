# The Shire — Overnight Visual Polish Log

Baseline commit: `14c0dac`
Target hardware: Raspberry Pi 5 (Zen Station, `192.168.1.90`, V3D 7.1.10.2, OpenGL ES 3.1, 1280×720 → 1920×1080@60Hz locked 30 fps)

## Shipped Iterations

### Phase 1 (Initial Polish Pass — shipped at `0f3b9a8`)
- **`bfad49a` — Iteration 1 (Hedgerows & Dry-Stone Walls):**
  - Fixed inverted triangle winding on hedgerows so hedges are solid from every angle (never hollow/see-through).
  - Replaced open ends with rounded, grounded dome end caps, organic surface displacement, and removed floating alpha leaf-card slabs.
  - Added solid outward-facing end caps, grounded stone end piers, and weathered individual coping stones to dry-stone walls.
- **`0a7e4f1` — Iteration 2 (Model X Exterior, UK Number Plates & Turbine Wheels):**
  - Added baked 512×512 UK number plate texture layer (`L_PLATE = 19`): crisp white front & yellow rear `OP26 SHR` plates with UK green EV flash on the Model X, and `GL24 BWD` on traffic vehicles.
  - Fixed inverted wheel mesh winding (`det = -1`) and built 3D 10-spoke gunmetal Tesla turbine wheels with visible red brake calipers.
  - Tightened headlight/tail-light emissive bloom so lamps look crisp rather than blown out.
- **`1f54320` — Iteration 3 (Trees, Bridges, Cottages, Traffic & Lakes):**
  - Smoothed tree canopy vertex normals for softer sunlit foliage shading.
  - Upgraded traffic vehicles with wheel arches, mirrors, mudguards, and UK plates.
  - Fixed humpback bridge arch geometry and parapet coping; added stone plinths, window sills, lintels, and porch hoods to cottages.
  - Replaced sandy lake edges with natural mossy/reedy English shorelines.
- **`0f3b9a8` — Phase 1 Screenshots & Polish Log:** Verified 30.0 fps on Pi 5 (0 GL errors), 63/63 tracked files SHA-256 verified in `~/shire`.

### Phase 2 (Critical Review Pass — Model X Silhouette & Glass, Bridge, Scene 9, Hedgerow Variety, Headlights & Cockpit)
- **`47b4234` — Iteration 5 (True Model X SUV Proportions, Dark Reflective Glass & Clean Cockpit):**
  - Redesigned `build_modelx()` to true tall, chunky, bulbous Model X crossover SUV proportions (`5.04 m` L × `2.00 m` W × `1.70 m` H), rising beltline (`1.06 → 1.20 m`), higher rounded nose, fastback roof profile, 22" (`0.405 m`) turbine wheels, and thick matte-black SUV wheel-arch flares.
  - Upgraded `shaders/glass.fs` so exterior glass (`uMode.y > 0.5`) renders as near-opaque dark-tinted reflective smoked glass (`alpha 0.93–0.99`, strong Fresnel sky/horizon/ground reflection), completely eliminating the see-through roofless convertible look while keeping cockpit view (`uMode.y = 0.22`) clear.
  - Removed double-sided exterior body draw in cockpit mode and added slim interior A-pillars to `vm->inner`, eliminating the crooked diagonal black bar in `s6`.
- **`912738a` — Iteration 6 (Multi-Species Hedgerow Variety, Night Headlights, Water & Road Blending):**
  - Added organic multi-species hedgerow variation in `src/by_chunk.c` (per-run height personality, lumpy hawthorn/hazel crown silhouette, holly/hawthorn/field-maple colour patches) plus world-space multi-scale leaf-cluster breakup in `shaders/world.fs`.
  - Reworked `headlights()` in `shaders/common.glsl` (intensity `14.0 → 5.2`, smooth near-field ramp, feathered wide dipped-beam cone, warm LED tint), eliminating flat white headlight blobs in dusk (`s4`) and night (`s5`) scenes.
  - Enhanced lake ripples/Fresnel (`shaders/water.fs`) and road-to-verge edge blending (`shaders/road.fs`).
  - Restored humpback bridge framing in Scene 2 (`s -= 15`, `sc_h = 2.4f`) and improved misty lake framing in Scene 7 (`fog *= 0.32f`, `sc_dist = 13.5f`, `sc_h = 4.2f`).
- **`249f094` — Iteration 7 (Cockpit Bonnet & Low Chase Camera Clearance):**
  - Fixed upward normal winding on the cockpit red bonnet deck in `vm->inner`.
  - Raised and tightened `CAM_LOW` (`dist = 5.1f`, `hgt = 1.92f`, faster bend tracking) so narrow single-track dry-stone walls never clip the low chase camera.
- **`22268ae` — Iteration 8 (Bridge Parapet Coping Winding Fix — Scene 9 Root Cause):**
  - Identified and fixed inverted triangle winding on both sides of the humpback bridge parapet top coping in `bridge()` (`src/by_chunk.c`), which had made bridge parapets appear hollow/paper-thin from above (the mysterious grey slab in Scene 9).
- **`ade051e` & `a2cdcb8` — Iteration 8b/8c (Spotless Cockpit Framing with Active Wipers):**
  - Skipped exterior `vm->body` mesh in `CAM_COCKPIT` while keeping `vm->inner` (red bonnet, matte dash, 17" portrait nav screen, slim A-pillars) and animated windscreen wipers active.

## Real-Display Verification (Raspberry Pi 5, `tty7`, 125-Second Free Drive)

Verified commit `a2cdcb8` on the real display (`1920x1080@60Hz`, `1280x720` native `1.00` scene scale, Sunday drive autopilot):
- **Duration & FPS:** `3685 frames in 123.6 s (29.8 fps)` — locked 30 fps throughout.
- **Flip / Vblank pacing:** `3681 flips over 7368 vblanks (0 busy retries, 0 dropped)` (exact 2:1 30Hz/60Hz pacing).
- **OpenGL ES errors:** `0 GL errors`.
- **Audio:** `23167 blocks written, 0 write errors, worst block synth 0.68 ms of 5.33 ms`.
- **VT return:** Exited with status `0`; active console returned cleanly to `tty1` (`cage` untouched).

## Comparison Artifacts
- Baseline (`14c0dac`): `shots/polish/before/`
- Current Pi 5 V3D (`a2cdcb8`): `shots/polish/after/` & `screenshots/final_s1.png`..`final_s9.png`
- Side-by-side comparisons: `shots/polish/compare/cmp_*.png`

### Phase 3 (Final Polish Pass — `28c7db1`)
- **`28c7db1` — Iteration 9 (Smoked Tesla Glass Tint, Cockpit RHD Steering Wheel & Camera Presets):**
  - Deepened exterior smoked privacy glass tint in `shaders/glass.fs` (`baseTint = vec3(0.008, 0.011, 0.016)`, tighter sky-reflection weighting, sharper specular `pow(..., 320.0)`) so the Model X panoramic glass roof and side windows read as rich glossy black-tinted Tesla glass even under overcast, misty dawn (`s7`), and golden-hour (`s2`) skies.
  - Raised the RHD Tesla steering wheel slightly (`y = 1.07 m, z = 0.50 m`) in `vm->inner` so its top rim sits naturally in the lower-right driver view alongside the 17" portrait nav screen, clean red bonnet, slim A-pillar, and animated rain wipers (`s6`).
  - Centred Scene 2 on the crest of the stone humpback bridge (`s -= 18`) and added optional `SH_CAM_YAW` / `SH_CAM_DIST` / `SH_CAM_H` env overrides for repeatable same-camera regression shots.

## Final Real-Display Verification (`28c7db1`, Raspberry Pi 5, `tty7`, 125-Second Free Drive)
- **Duration & FPS:** `3710 frames in 123.9 s (29.9 fps)` — rock-solid locked 30 fps.
- **Flip / Vblank pacing:** `3706 flips over 7418 vblanks (0 busy retries, 0 dropped)`.
- **OpenGL ES errors:** `0 GL errors`.
- **Audio:** `23227 blocks written, 0 write errors, worst block synth 1.34 ms of 5.33 ms`.
- **VT return:** Exited with status `0`; active console returned cleanly to `tty1` (`cage` untouched).

## Final Same-Camera Before/After Comparisons (`14c0dac` vs `28c7db1` Pi 5 V3D)
- Model X side profile: `shots/polish/compare/cmp_car_side.png`
- Model X rear three-quarter: `shots/polish/compare/cmp_car_rear.png`
- Model X front three-quarter: `shots/polish/compare/cmp_car_front.png`
- Rain cockpit (`s6`): `shots/polish/compare/cmp_s6_cockpit.png`
- Humpback bridge (`s2`): `shots/polish/compare/cmp_s2_bridge.png`
- Hedgerows close-up (`s8`): `shots/polish/compare/cmp_s8_hedges.png`
- Narrow lane & bridge parapet (`s9`): `shots/polish/compare/cmp_s9_lane.png`
- Night headlights (`s5`): `shots/polish/compare/cmp_s5_night.png`
- Misty dawn lake (`s7`): `shots/polish/compare/cmp_s7_lake.png`
- 9-scene Pi 5 V3D contact sheet: `shots/polish/after/contact-sheet.png`
