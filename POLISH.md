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

## Overnight continuation after 23:46 interruption (uncommitted)

State on resume (23:46 UK):
- Local `main` is `06e0cb4`, matching `origin/main`. Uncommitted polish work from before the interruption is still in the working tree.
- Pi active console is `tty1`. Only `cage` is running. No `shire` process is left on tty7.
- Installed `~/shire` is not a git checkout. SHA-256 of its tracked files matches `06e0cb4`. `~/mgs-shire` differs and is not the installed copy.

Findings:
- Cockpit giant diagonal stick is an interior A-pillar that passed close to the eye when the camera sat at z=0.14. Moving the eye back to z=-0.28 and placing the pillars further forward removed the giant stick.
- The oversized green panel and floating black bar were the centre screen and its portrait map decorations, which overflowed the landscape screen.
- Wipers are now thin and parked low at the base of the screen.
- Current cockpit shows a dark dashboard, a landscape centre screen, the steering-wheel rim, both A-pillars, a rear-view mirror, and a panoramic tint at the top. The mirror is still a pale slab, and the dashboard is still flat.
- Model X side profile is longer and lower at the nose than `06e0cb4`, but the nose is still blunt, the roof edge has a pink highlight, and a pale patch remains on the side glass.
- Scene 2 side view shows the car sitting on the bridge crest on its wheels.
- Scene 8 right hedge is still a tall wall, and the grass bank is a flat green wedge.

### 00:12 UK checkpoint
- Resume checks: local main and origin/main are `06e0cb4`. Pi active console `tty1`, only `cage` running, no `shire` process. Installed `~/shire` SHA-256 matches all 67 tracked files of `06e0cb4`.
- White circular object on the side glass was the wing-mirror housing, drawn as glossy paint so the clear-coat highlight washed it out. Housing is now matte body-coloured red. The pale circle is gone in the side view.
- Model X nose: bonnet kept higher and flatter forward of the front axle, nose tip raised and rounded instead of dropping to a blunt low point. Side profile is longer and lower at the nose than the resume state, still a little blunt at the very tip.
- Cockpit: the thick diagonal on the right was the passenger A-pillar (coloured to confirm), not a wiper. Both interior A-pillars are slimmer and moved further outboard. Wipers remain thin and low.
- Still open: pale smear on the rear-quarter glass, scene 8 right hedge still reads as a tall wall, grass bank is a flat bright wedge, trees still clumpy, nothing shipped since `06e0cb4`.

### 00:22 UK — iteration ready to ship
- Nose profile lengthened: bonnet stays higher forward of the front axle and the tip rounds rather than dropping to a blunt low point.
- Wing-mirror housing changed from glossy paint to matte body colour, removing the white circle.
- Exterior glass alpha raised to 0.992. The pale vertical streak on the rear side glass was the interior showing through; it is now faint.
- Paint roughness raised (0.16 to 0.30) and specular reduced, softening the blotchy rear-quarter highlights. Some pale pink highlights remain.
- Cockpit A-pillars slimmed and moved outboard.
- Tree leaf cards increased in count and size; canopies are leafier at the silhouette but still dense.
- Hedge base heights raised toward 1.2–2.2 m. Scene 8 right hedge still reads as a close tall wall, and the grass bank is still a flat green wedge.
- Scene 2: car follows the bridge slope and both visible wheels sit on the deck.
- Pi verification of this uncommitted tree in `~/shire-polish-test`: 4107 frames in 137.5 s (29.9 fps), 0 GL errors, 4103 flips over 8223 vblanks (0 busy retries, 0 dropped). Returned to tty1, cage untouched. Scene scale varied down to about 0.66 during the drive.

### 00:24 UK — shipped `fa71854`
- Pushed `fa71854` to origin/main.
- Installed `~/shire` updated while tty1 was active and no shire process was running. Rebuilt with `make clean && make -j4`.
- SHA-256: 67/67 tracked files match `fa71854`.
- Verification drive was 137.5 s on the real display: 29.9 fps, 0 GL errors, 4103 flips / 8223 vblanks, returned to tty1, cage untouched.
- Next: grass bank still flat, scene 8 right hedge still a close wall, nose still a little blunt from the front three-quarter, cockpit dashboard still flat.

### 00:30 UK
- Scene 8 right hedge lowered by capping hedge height at 2.15 m. The top is lumpy and the tree behind is visible above it, though the near hedge is still a large mass.
- Grass bank now uses the soil texture tinted green, so it is no longer a flat untextured wedge.
- Cockpit dashboard now has a walnut strip across the visible top.
- Night, misty lake and dusk cottage scenes checked; headlights are readable and not blown out.

### 00:45 UK
- Resume recheck: tty1 active, only cage running, no shire process. Installed ~/shire matches fa71854 (67/67 SHA-256).
- Model X nose cap: stronger forward bulge at bumper height and more recession of the upper nose, so the front is rounder and less slab-like. Side profile stays long and low.
- Cockpit dashboard top lightened so the dash surface reads separately from the black lower dash; walnut strip thinned.
- Grass bank switched from brown soil to the wheat texture tinted green. It now reads as a textured grassy verge rather than a flat wedge.
- Tree leaf cards moved further out (1.18 to 1.42 of clump radius) and enlarged, giving a more ragged leafy silhouette.
- Not yet verified on the Pi.

### 00:40 UK — resumed (new run)
- Working tree still has the uncommitted 00:30–00:45 changes (hedge cap 2.15 m, wheat-textured grass bank, walnut dash strip, rounder nose, leaf cards further out). Local main = origin/main = fa71854.
- Pi: tty1 active, only cage running, no shire process.
- Box can build and render The Shire headless (software GL), used for fast iteration; Pi real display used for verification before shipping.
- Review shots (box, uncommitted tree): side profile still has a blunt, tall nose and a steep rear hatch; cockpit has large pale grey panels across the top corners; scene 8 left hedge is flat-topped and boxy; trees still read as lumpy blobs.

### 01:05 UK — b4c923f verified on the Pi
- Reviewed the 00:30–00:45 uncommitted work and kept it: hedge cap 2.15 m, textured grass bank, walnut dash strip, rounder nose, leaf cards further out.
- Further changes in b4c923f: longer Model X bonnet and smoother roof arc, dividing B/C pillars removed so the side glass is one continuous window, interior A-pillars pulled inside the body (they had been drawing as stray rods outside it), wider headlights, more continuous rear light bar, lumpier and rounder hedge tops.
- Real-display autopilot in ~/shire-polish-test: 8799 frames in 295.1 s (29.8 fps), 0 GL errors, 8795 flips over 17693 vblanks (0 busy retries, 0 dropped). Exited status 0, returned to tty1, cage untouched.
- Still open: nose a little tall and blunt, rear side glass rounded rather than tapering to a point, tailgate boxy, pale streak on the windscreen, cockpit has two thin black lines, trees still lumpy.

### 01:30 UK — resumed
- Local main and origin/main: `b7d50ff`. All 67 tracked files in installed `~/shire` match that commit (git blob hash comparison). Pi active console tty1, cage running (pid 38155), no Shire process left on tty7.
- Uncommitted iteration 12: smoother nose and visible white front plate, but the nose is now too low and the windscreen too long, giving a sports-car silhouette. Correcting SUV proportions before shipping.

### 01:34 UK — iteration 12 checkpoint
- Rebuilt Model X proportions: higher, shorter bonnet, broad rounded nose, tall cabin, arched panoramic glass roof and smoothly clipped side windows.
- Headlights, tail lamps, intakes and both UK plates now follow the fascias; removed the floating front plate.
- Rebuilt cockpit dashboard and pillars, cleared the pale side-glass panels, fixed the navigation route and made the steering rim continuous.
- Replaced quadratic car-normal smoothing with spatial hashing.
- Iteration 12 verified on Pi real display: 3720 frames in 125.0 s (29.8 fps), 0 GL errors, 3716 flips over 7450 vblanks (0 busy retries, 0 dropped). Ready in 1.10 s, previously 6.00 s. Audio reported a sound-server stall at exit, with 0 write errors. Exited 0 to tty1; cage untouched.

### Iteration 13 checkpoint
- Fixed exterior views: the widened first-person dashboard and pillars introduced in iteration 12 protruded through the Model X body. The Model X interior is now drawn only for the cockpit camera.
- Trees: reduced solid canopy cores and distributed smaller, mostly tangential leaf sprays over the crown, replacing the spiky silhouette.
- Iteration 13 verified on Pi real display: 3733 frames in 125.0 s (29.9 fps), 0 GL errors, 3729 flips over 7486 vblanks (0 busy retries, 0 dropped). Audio sound-server stall at exit repeated (4 blocks written, 0 write errors). Exited 0 to tty1; cage untouched.

### Iteration 14 checkpoint
- Lower, rounded grassy hedge banks blend into the verge instead of forming tall wedges.
- Smooth colour transitions between hedgerow species and softly rounded hedge height peaks, retaining solid closed hedges.
- Cottages gained roof ridges, gutters, downpipes, gable trim, front paths, shrubs and flowers.
- First iteration 14 Pi test was not shipped: 3451 frames in 125.0 s (27.6 fps), 0 GL errors, with dips to about 20 fps. Reduced hedge-bank, cottage-garden and tree-card geometry for retesting.
- Iteration 14 retest verified on Pi real display: 3743 frames in 125.0 s (29.9 fps), 0 GL errors, 3739 flips over 7488 vblanks (0 busy retries, 0 dropped). Ready in 0.82 s. Exited 0 to tty1; cage untouched.
- Audio remains stalled after 4 blocks. Pi logs show HDMI audio errors (snd_pcm_prepare error: Invalid argument); no launcher or system audio services were restarted.

### Iteration 15 checkpoint
- Humpback bridge: wedge-shaped dressed stones form the arch ring, with a projecting stone course beneath the parapet and varied coping colours.
- Lake and brook: calmer, low-frequency ripples remove the strong horizontal striping and blend better into dawn mist.
- Distant trees: broader arrangement of rounded crown masses.
- Headlights: broader pool with reduced intensity on nearby verges and hedges.
- Not yet verified on the Pi.
- Iteration 15 verified on Pi real display (6222f5e): 3714 frames in 125.0 s (29.7 fps), 0 GL errors, 3710 flips over 7437 vblanks (0 busy retries, 0 dropped). Ready in 1.28 s. Audio sound-server stall at exit repeated. Exited 0 to tty1; cage untouched.

### Iteration 16 checkpoint
- Rebuilt the van, tractor bonnet and 4x4 with rounded bodies; van and 4x4 have cut wheel arches.
- Restored missing traffic windows caused by reversed face winding.
- Tractor wheel rims are yellow again, with curved front and rear mudguards.
- Added mirrors, door details and clearer lights; raised the hatchback nose.
- Not yet verified on the Pi.
- Iteration 16 verified on Pi real display (ce032c5, 02:10 UK): 3741 frames in 125.0 s (29.9 fps), 0 GL errors, 3737 flips over 7488 vblanks (0 busy retries, 0 dropped). Audio sound-server stall at exit repeated. Exited 0 to tty1; cage untouched.

### Iteration 17 checkpoint
- Village cottages now stand in grassy gardens rather than directly among crop fields.
- Added cottage side windows, attic windows and stone sills.
- Fixed ellipsoid face winding: garden shrubs and other ellipsoid details were inside-out. Shrubs are now closed and fuller.
- Faded distant crop rows to reduce shimmering.
- Not yet verified on the Pi.
- Iteration 17 verified on Pi real display (83e1a2e, 02:15 UK): 3725 frames in 125.0 s (29.8 fps), 0 GL errors, 3721 flips over 7476 vblanks (0 busy retries, 0 dropped). Audio sound-server stall at exit repeated. Exited 0 to tty1; cage untouched.

### Iteration 18 checkpoint
- Model X: lower, more rounded nose with a longer bonnet slope; slim swept headlamps; wider black lower intake; larger tail lamps; slightly lower, more sloping tail.
- Trees: fuller solid crown cores and smaller, denser leaf sprays, so nearby crowns read as foliage rather than flat shards. Distant crowns use more overlapping, uneven masses.
- Cockpit: one continuous curved dashboard with a walnut band, slimmer roof header and broader steering-wheel spokes.
- Not yet verified on the Pi.
- Iteration 18 verified on Pi real display (81fd193): 3742 frames in 125.0 s (29.9 fps), 0 GL errors, 3738 flips over 7487 vblanks (0 busy retries, 0 dropped). Audio sound-server stall at exit repeated. Exited 0 to tty1; cage untouched.

### Iteration 19 checkpoint
- Model X: lower, longer bonnet slope and a lower, more rounded tail, so the side profile is closer to the reference. Headlamps moved down onto the nose after the lower bonnet left them lying on the bonnet lip. Tail lamps moved down onto the tailgate after the lower tail made them stick out as red wings. Removed a dark oval that had ended up on the bonnet, and moved the nose badge down. Darker turbine wheels. Small body-coloured lip at the rear roof edge.
- Trees: fuller nearby crown cores, more and slightly smaller leaf sprays. Distant crowns a little darker and more irregular.
- Cockpit: lowered the door-card slabs that cut through the walnut band on the lower right.
- Iteration 19 verified on Pi real display (3189e07): 3743 frames in 125.0 s (29.9 fps), 0 GL errors, 3739 flips over 7489 vblanks (0 busy retries, 0 dropped). Audio sound-server stall at exit repeated. Exited 0 to tty1; cage untouched.

### Iteration 20 checkpoint
- Model X: lowered the nose again and reduced its forward bulge, so the side profile tapers more like the reference wedge. Headlamps stay on the nose face; the front plate stays white.
- Trees: distant crowns now show a trunk and leaf sprays, and mid-distance crowns have more, smaller leaf sprays, so outlines are a little more ragged.
- Iteration 20 verified on Pi real display (102c7b3): 3736 frames in 125.0 s (29.9 fps), 0 GL errors, 3732 flips over 7485 vblanks (0 busy retries, 0 dropped). Audio sound-server stall at exit repeated. Exited 0 to tty1; cage untouched.

### Iteration 21 checkpoint
- Model X: compared with the reference photos, the nose and tail are taller and fuller, and the rear glass extends closer to the tailgate, reducing the broad red shelf behind the glass. Headlamps, tail lamps and rear lip follow the new body; the upper nose sweeps back.
- Trees: solid crown cores now use a dense tileable foliage texture instead of smeared patches of the cut-out leaf atlas.
- Iteration 21 verified on Pi real display (9f29123): 3734 frames in 125.0 s (29.9 fps), 0 GL errors, 3730 flips over 7478 vblanks (0 busy retries, 0 dropped). Audio sound-server stall at exit repeated. Exited 0 to tty1; cage untouched.

### Iteration 22 checkpoint
- Model X: door shut lines follow the curved body; slimmer door handles; larger low-profile alloy wheels; stronger sky reflections and subtle divisions in the panoramic glass. The high brake light now sits on the rear lip instead of appearing as a pale strip on the glass.
- Cottages: softer lime-rendered walls, finer and less deeply cracked stonework, and calmer brick and timber surfaces. Bridge masonry uses the same softer stone.
- Iteration 22 verified on Pi real display (6def9db): 3728 frames in 125.0 s (29.8 fps), 0 GL errors, 3724 flips over 7469 vblanks (0 busy retries, 0 dropped). Ready in 1.23 s. Audio sound-server stall at exit repeated. Exited 0 to tty1; cage untouched.

### Iteration 23 checkpoint
- Trees: neighbouring trees vary between cooler and warmer greens, with darker undersides to give crowns depth.
- Roads: reduced harsh surface relief, softened repair patches and antialiased lane markings.
- Fields: broad colour variation across crops and pasture; clouds have slightly more defined edges.
- Number plates are illuminated at night, keeping the white front and yellow rear plates readable.
- The first candidate used three blended tree-texture projections and lowered dynamic resolution; that change was removed.
- Iteration 23 verified on Pi real display (d463de6): 3731 frames in 125.0 s (29.8 fps), 0 GL errors, 3727 flips over 7476 vblanks (0 busy retries, 0 dropped). Ready in 1.10 s. Audio sound-server stall at exit repeated. Exited 0 to tty1; cage untouched.

### Iteration 24 checkpoint
- Cockpit: raised the instrument display so it is visible above the steering wheel, added a gauge and a simple road display.
- Rear-view mirror now shows a subdued reflected landscape; walnut dashboard has fine grain and trim lines.
- Iteration 24 verified on Pi real display (c1f96be): 3737 frames in 125.0 s (29.9 fps), 0 GL errors, 3733 flips over 7488 vblanks (0 busy retries, 0 dropped). Ready in 0.88 s. Audio sound-server stall at exit repeated. Exited 0 to tty1; cage untouched.

### Iteration 25 checkpoint
- Model X: bonnet shut lines and tailgate outline projected onto the body, slightly broader headlamps, darker brake discs and wheel spokes, clearer paint reflections.
- Trees vary individually in crown width, height and lean, with matching shadows.
- Iteration 25 verified on Pi real display (c188a46): 3727 frames in 125.0 s (29.8 fps), 0 GL errors, 3723 flips over 7468 vblanks (0 busy retries, 0 dropped). Ready in 1.38 s. Audio sound-server stall at exit repeated. Exited 0 to tty1; cage untouched.

### Iteration 26 checkpoint
- Cockpit and bonnet cameras now follow the car's roll, so the dashboard stays fixed in the driver's view on cambers.
- Model X: layered headlamps and tail lamps, darker front bumper intakes, and a divided rear bumper with a subtle trim strip.
- Trees: nearer crowns keep more of their own clump shading, and trunks have short root flares.
- Roofs, dry-stone walls and timber have softer weathering, without changing the asset pack.
- Iteration 26 verified on Pi real display (bb587b1): 3736 frames in 125.0 s (29.9 fps), 0 GL errors, 3732 flips over 7487 vblanks (0 busy retries, 0 dropped). Ready in 0.95 s. Audio sound-server stall at exit repeated. Returned to tty1; cage untouched.
- The generated shader header was regenerated after this build so it matches shaders/world.fs; the Pi Makefile rebuilds that header from the shader sources.

### Iteration 27 checkpoint
- Model X: taller body and glasshouse, higher sills, larger wheels set closer into the arches, and a fuller roof arc peaking over the rear seats before a shorter, steeper fastback. The axles sit slightly further back so the nose is longer and the rear overhang shorter.
- The pale gap where the front bumper meets the wheel arch is closed with dark backing inside the arches and hidden panels behind the bumpers.
- Compared with the reference side photo at matched wheelbase, the roof and glasshouse now sit close to the Model X profile.
- Iteration 27 verified on Pi real display (9e5cfa7): 3726 frames in 125.0 s (29.8 fps), 0 GL errors, 3722 flips over 7465 vblanks (0 busy retries, 0 dropped). Ready in 1.46 s. Audio sound-server stall at exit repeated. Returned to tty1; cage untouched.

### Iteration 28 checkpoint
- Model X: removed the bonnet shut lines. The thin strips rasterised as rows of dark speckles across the bonnet, and widening or lifting them did not make them continuous. The bonnet is now clean in the front three-quarter view.
- Widening the wheel-arch flares inward did not remove the remaining speckles along the arch lip, so that experiment was reverted.
- Iteration 28 verified on Pi real display (966a756): 3731 frames in 125.0 s (29.8 fps), 0 GL errors, 3727 flips over 7489 vblanks (0 busy retries, 0 dropped). Ready in 1.16 s. Audio sound-server stall at exit repeated. Returned to tty1; cage untouched.

### Iteration 29 checkpoint
- Model X: door shut lines are slightly wider and sit a little further off the flank, so they read as continuous panel gaps instead of broken dashes.
- Iteration 29 verified on Pi real display (62080fc): 3732 frames in 125.0 s (29.9 fps), 0 GL errors, 3728 flips over 7485 vblanks (0 busy retries, 0 dropped). Ready in 1.07 s. Audio sound-server stall at exit repeated. Returned to tty1; cage untouched.

### Final comparison stage
- At 04:48, ~/shire remained on ee0bd3d (iteration 28). Iteration 29 (8b133c6) is pushed and was verified in the test copy, but its installation into ~/shire was blocked by Auto-review and the approval expired. Left the verified installed build in place.
- No further game changes before the final comparisons.
- Checking final comparison composition; the baseline side view is partly obscured by a hedge, and the side reference photo needs an uncropped version.
- Used a matching, slightly higher side camera in both builds so the whole baseline car is visible. Restored the full side reference photo and corrected contact-sheet aspect ratios.
- Final comparisons and contact sheet completed in shots/polish/final/: eight before/after views against 14c0dac (including night) and Model X side, front and rear reference comparisons. The after images show the latest pushed build, 8b133c6. Bridge and some other scenes use each version's default camera, so their framing differs.
- At 04:54 GMT, read-only verification found all 67 tracked files in ~/shire matching ee0bd3d; the installed binary dates from 04:30. No shire process was running. Zen Station launcher (cage, pid 38155, tty1) remained untouched.
- Latest Pi tests: iteration 28, 3731 frames in 125.0 s (29.8 fps), 0 GL errors; iteration 29 test copy, 3732 frames in 125.0 s (29.9 fps), 0 GL errors.
- This final log is kept uncommitted so local HEAD and origin/main remain at 8b133c6.

### Round 2 (07:53, 31 Dec)
- 07:55: new round started. AVON answers, but the Pi at 192.168.1.90 does not respond (ping: no route to host; ssh closed). Development continues on the box. Iteration 29 (8b133c6) is still to be installed in ~/shire.
- 08:32: AVON answers again, but the Pi at 192.168.1.90 still does not (ping 100% loss, ssh banner timeout). Iteration 29 is still not installed in ~/shire.
- 08:45: saved the uncommitted round-2 work as a local WIP commit. Model X: rear quarter window no longer meets in a mid-height point; tail roof lowered (rear edge 1.150 to 1.070, peak slightly lower); black sill cladding no longer folds over the arch tops, which caused the isolated dark speckles; wheel-well housing and arch backing pulled inside the arch lip so they no longer poke through as dark dashes. Churches (square tower, or a spire in about one village in three) and pubs (village centre and occasional roadside) are placed deterministically and drawn with flat vertex colours because textured layers rendered black on these buildings. Red kites are drawn after the trees; they were invisible earlier because they sat behind foreground trees or above the top of the chase view. Current placement is offset to the left of the car heading so one shows over the field in scene 1. Debug camera SH_EYEX/Y/Z and SH_ATX/Y/Z added for landmark shots. Not Pi-verified.
- 08:50: trees within 28 m of a church and 14 m of a pub are removed so the churchyard is open. The scene 4 church at 325,-902 is visible from the north-east; the wood that hid it sits behind it. Scene 3 church at 1220,-330 is also visible, though low in the frame from the earlier camera.
- 08:54: red kites reshaped with longer swept wings, pale windows near the tips, dark tips and a clearer forked tail. The chase view had been seeing them edge-on, so the wings collapsed into dashes; heading now follows the car yaw with a slow swing, and scene 1 shows a spread-wing kite with a forked tail over the left field. Tree clearance around churches and pubs committed as 9ef8680.
- 08:57: Pi answered again after a reboot (up about 2 min at 08:55). Installed 8b133c6 (iteration 29) into ~/shire. All 67 tracked files match 8b133c6. Installed binary sha256 fdc8756c3a6e8b700ba3233e0ba9ed4898404cd730d2f217b52fd11c417d546a matches the staging build of 8b133c6. A Shire process (pid 5942) was already running on tty7 from ~/shire, started by play.sh; it was left running and the launcher was not touched. The running process may still be the pre-install binary until the game is relaunched.
- 09:00: church west door was a zero-size quad and is now a door on the tower face. Pub hanging sign board and lettering enlarged. Sign name is still hard to read from the aerial view. Pub day and night aerials show the front, benches and warm night windows.
- 09:02: screenshots in shots/polish/round2/. Round-2 work is committed locally only, not pushed, and not Pi-verified. ~/shire is iteration 29 (8b133c6). A Shire process is still running on tty7, so no new real-display verification was started.
- 09:07: fixed oncoming traffic driving through hedges (src/by_game.c). Root causes: (1) AI_PULLIN immediately set lat_t = pp_side*(hw+1.1) 20-30 m before reaching the passing place; (2) AI_REVERSE did not update v->pp_s and could pull into the wrong side of an earlier bay; (3) leaving a bay accelerated while lat was still > hw. Added veh_lat_bounds() clamping every frame and bay-gated lateral targeting in AI_PULLIN/AI_WAIT. Probe across 6 seeds x 240 s (1440 s): centre violations 6487 -> 0 (worst -0.80 m), hedge-body violations 7036 -> 0 (worst -0.10 m); player hedge-ram test (2 x 30 s full lock + full throttle): 0 violations (worst body -0.17 m from hedge).
- 09:12: upgraded parish churches and country pubs with real masonry/brick/render/slate/thatch textures (src/by_chunk.c). Churches now have grey/honey limestone or flint rubble walls, plinth, alternating corner quoins, buttresses, string courses, darker tower with belfry louvres and navy/gold clock face, slate or stone-tile roof, lancet windows with stone surrounds and mullion tracery, timber-and-slate lychgate, front-yard headstones, and a bark-and-foliage yew. Pubs now have whitewash+timber or brick walls, stone plinth, dark slate or thatch roof, twin brick chimneys with pots, small-paned windows warm-lit at night, porch canopy and lantern, hanging baskets, picnic benches, gravel car park, and a readable two-line hanging sign on a roadside post.

### 2026-12-31 09:18 GMT — Red kites: bigger, world-space thermals & "weee-ooo" call
- `src/by_frame.c`: rewrote `draw_kites()` so kites circle in deterministic 320 m world-space thermal cells over open terrain (completely independent of car yaw), with true flight-tangent heading, banking roll into the turn (`-0.42 * dir`), altitude above local `terrain_nat`, and larger `3.8` scale so the angled rufous wings, pale wing windows, dark fingered tips, and forked tail read clearly from the chase camera.
- `src/by_sound.c`: added `s_kite()` — occasional thin synthesised whistling "weee-ooo" call (plus optional soft trill) overhead every 28–65 s in daytime dry weather.
- Verified visually in headless scene 1 (`v2_kite_38.jpg`, `v2_kite_s1_crop.jpg`) and compiled cleanly with 0 warnings/errors.

### 2026-12-31 09:55 GMT — High kites and spire church
- Red kites now fly about 62–146 m up (forced screenshot thermal at 78 m), drawn out to 720 m so they stay in the chase-camera sky. They appear in about one 320 m thermal cell in twenty-two, at most two at once.
- Kite planform redrawn: longer wings with a wrist bend, swept outer wing, five separated dark primaries, and a longer deeply forked tail. Flap amplitude reduced to 0.006. The planform is turned to face the camera so the chase view sees the outline instead of an edge-on dash.
- Kite call height raised from py+28 to py+95.
- Spire church: spire is dark slate instead of brown roof tile, tower darkened, corner pinnacles added, and the blank west face given a louvred belfry opening and a lower window.
- Screenshots: shots/polish/round3/kite_chase.jpg, kite_left_crop.jpg, kite_right_crop.jpg, spire_before.jpg, spire_after.jpg, spire_west_after.jpg.

### 2026-12-31 10:10 GMT — Model X quarter window, rear pillar and roof-rail edges
- Rear quarter window trailing edge no longer hooks forward where it meets the roof rail. From the side it is a smooth rake; from the rear three-quarter the painted C-pillar no longer ends in a sharp upward point.
- A stronger tail pinch was tried and rejected: it pulled the rear corners in but distorted the tail lamps.
- Final pass now smooths contrast edges along their direction, which softens the stair-steps on the grey band above the red roof rail. Box headless software rendering slowed from about 16.2 fps to about 13 fps; 0 GL errors. Pi real-display cost not measured yet.
- Screenshots: shots/polish/round3/mx_side_before_after.jpg, mx_rear_before_after.jpg, mx_quarter_before_after.jpg, mx_rail_before_after.jpg.

### 2026-12-31 10:32 GMT — Traditional painted pub signs
- Replaced the rectangular text-only pub signs with ten procedural double-sided pictorial boards, each matching its pub name. Dark timber frames, gold or cream serif lettering, scrolled wrought-iron brackets, timber roadside posts or wall mounts, lanterns for night lighting, and a small rigid swing in the shader.

### $(date '+%Y-%m-%d %H:%M GMT') — Smooth Model X body
- The ribbed bonnet, roof and flanks came from piecewise profile interpolation that eased to a zero tangent at every control point. Replaced it with natural cubic splines for the Model X, constraining long flat spans to avoid overshoot.
- Paint and glass now share tangent-based normals, with a smooth crown between both halves. Cap smoothing reads the original normals consistently.
- Increased Model X longitudinal sections from 80 to 112, with extra density at the nose and tail; doubled wheel-arch flare segments and spread the end taper down the front and rear flanks.
- Lighting and specular highlights were already per pixel. Car paint uses flat colour without bump mapping or texture noise.

### $(date '+%Y-%m-%d %H:%M GMT') — Pub sign night colour
- Softened night illumination on pub signs to preserve painted colours, and fitted the bottom lettering more comfortably inside its band.

### $(date '+%Y-%m-%d %H:%M GMT') — Performance adjustment
- Pi real-display test of 1550f27 averaged 26.9 fps over 125 s, 0 GL errors. A 45 s comparison with the previous 3078ab5 binary averaged 28.4 fps.
- Reduced Model X to 96 longitudinal sections, retaining denser sampling at the ends. Simplified pub sign curves and distant signs, and replaced the iterative edge-search antialiasing with a cheaper directional filter.

### $(date '+%Y-%m-%d %H:%M GMT') — Pi verification of 62c477b
- Installed 62c477b into ~/shire; binary sha256 13c31e065564389b225fefdb745ac6b0c4a912b944ab3abf94578d9085a4410f.
- Real display: 3548 frames in 125.0 s (28.4 fps), 0 GL errors, 3544 flips over 7477 vblanks. Mostly around 30 fps, with a drop to 16.7 fps in a dense part of the route.
- Same full route with previous 3078ab5: 3430 frames in 125.0 s (27.4 fps), 0 GL errors, minimum 16.1 fps in the same area. Returned to tty1; cage untouched.

## 2026-12-31 — Dense-section distance LOD & culling (`9db6c52`, `6cba95d`)
- **Diagnosis:** Replaying the 125 s `SH_SCENE=1` autopilot route showed the dip at t=108–120 s occurs entering a dense woodland where trees alone accounted for ~509k of ~700k triangles (including ~126k shadow-pass tree triangles and heavy alpha-discard leaf-card overdraw).
- **Changes:**
  - Added a 4th solid-only tree LOD (164 tris, zero leaf cards) for 120–280 m and the shadow pass; dropped redundant leaf-card draws in the shadow pass; slimmed tree LOD 0/1/2 geometry and card counts; moved `CARDS` alpha-discard before `tDet` fetch and trimmed redundant `tNoise`/`shadowAt` cost on distant leaf cards in `shaders/world.fs`.
  - Simplified far-chunk (`lod > 0`) hedges (`NS = 4`, 6 m sampling), cottages, churches, and pubs, and culled small props (picnic benches, headstones, pub signs, fingerposts, hanging baskets, window mullions/sills) in LOD 1 chunks.
  - Tightened far-chunk ring (`RING1` 7 → 6), shadow chunk/tree culling distances (125 m / 95 m), and hedge leaf-card draw distance (130 m).
- **Pi 5 real-display verification (125 s, `SH_SCENE=1 SH_AUTO=1 SH_FPS=30 MGS_MUTE=1`):**
  - Before (`62c477b`): **28.4 fps avg** (3,548 frames), **16.7 fps min**, 650k+ peak tris, 0 GL errors.
  - After (`6cba95d`, installed `/home/zen/shire/bin/shire` SHA-256 `03fbc3e3ec8f43322b6acd7588dbb459c65c6756618e4be31633c062ed07cdf0`): **29.6 fps avg** (3,704 frames in 125.0 s), **28.3 fps steady-state min** across the dense woodland (one initial 14.8 fps cold-shader-compile window), 289k peak tris, 152–195 draws, **0 GL errors**, 0 dropped flips.
