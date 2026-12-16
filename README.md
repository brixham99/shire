# The Shire

![A red Tesla Model X drives away along a two-way B-road between trimmed hedges, past wheat fields and hedgerow oaks under a bright, lightly clouded afternoon sky](screenshots/final_s1.png)

| A humpback bridge | A single-track stand-off |
|:---:|:---:|
| ![The red Model X crosses a stone humpback bridge over a brook at golden hour, seen side-on from the field](screenshots/final_s2.png) | ![On a narrow village lane between stone walls, the Model X reverses towards a refuge while a green tractor comes the other way](screenshots/final_s3.png) |

| A lake at dawn | Night drive |
|:---:|:---:|
| ![The Model X, headlights on, drives past a still lake in the early-morning mist](screenshots/final_s7.png) | ![At night the Model X's headlights light the lane ahead, with dark trees on either side](screenshots/final_s5.png) |

A relaxing drive through an endless English countryside. Part of **Modern Game Studio**: small,
bare-metal-style 3D games for the Raspberry Pi 5. Written in C with no SDL and no engine: EGL +
OpenGL ES 3.1 on the Pi's V3D, through GBM onto DRM/KMS, rendered at up to 1280x720 (with dynamic resolution down
to 66%) and upscaled to the display by the hardware, with input read raw from evdev and all sound synthesised at run time.

Like Hedgerow and Bella, The Shire ships baked texture and font assets (about 19 MB) and uses the richer GPU renderer
(painted texture layers with normal and detail maps, a shadow map, wet roads, rain, bloom). The whole countryside,
its road network and every mesh, including the red Model X and the lane traffic, are generated in code.

## About
You drive a red Tesla Model X along B-roads and narrow single-track lanes between hedges and dry-stone walls, past
patchwork fields, woods, villages and lakes, and over humpback bridges across the brooks. There is nowhere to get to:
the road network is real, with junctions, passing places and villages, and it goes on forever in every direction, so
you never find its edge. Time of day and the English weather move on by themselves, or you can choose them.
On a single-track lane you meet tractors, vans and cars coming the other way. Sometimes the other driver pulls into a
passing place; sometimes the tractor won't budge, and you have to reverse back to the refuge behind you.
With no controller connected, or until you touch the pad, the car drives itself on a "Sunday drive".

## Controls
| | |
|---|---|
| RT | accelerate |
| LT | brake; hold at a standstill to reverse |
| Left stick | steer |
| A | "Sunday drive" autopilot on / off |
| Y | camera: chase, low chase, cockpit, bonnet, roadside |
| RB | next weather |
| LB | leave the weather to the English climate (natural changes) |
| D-pad left / right | time of day back / forward |
| D-pad up | show / hide the HUD |
| X | horn |
| B | flash the headlights |
| Start | mute / unmute (`MGS_VOLUME=0..4`, `MGS_MUTE=1`) |
| Back / Guide | quit |

## Build (on the Pi 5, Raspberry Pi OS Lite)
    sudo apt install build-essential python3 libgbm-dev libegl-dev libgles-dev libdrm-dev zlib1g-dev
    make            # -> bin/shire (finds ../assets/ next to the binary, whatever the working directory)
    make size       # binary, asset and source footprint

The baked `assets/shire.pak` (painted texture layers, zlib) and `assets/font.bin`
(a 1024x1024 glyph atlas) are committed. `make assets` regenerates them with `tools/genassets.py` (numpy + Pillow).

## Run
    tools/play.sh shire     # takes the screen on tty7, returns to tty1 on quit
    bin/shire --headless --seconds 3 --shot shots/shire.ppm --shot-frame 90   # off-screen test, needs no display

A game must own the screen (be DRM master), so it can't draw from an SSH pty while another program holds the display.
`play.sh` switches to tty7 for it; Zen Station on tty1 keeps running and comes back when the game quits.
Frame pacing is capped at 30 fps (`SH_FPS=0` to run uncapped, `SH_FPS=60` for 60). Other knobs: `MGS_RES=WxH`
(default 1280x720), `SH_NOHUD=1`, `SH_SCENE=1..9` (fixed screenshot scenes), `SH_TOD=hour`, `SH_WX=0..6`.

## Layout
    engine/    gl.[ch] EGL/GLES/GBM/DRM + atomic page flips + plane-scaler upscale; input.[ch] evdev; audio.[ch] synth voices
               over PipeWire (libpulse-simple, dlopen) or ALSA; the rest is shared Modern Game Studio engine code
    src/       shire.c main loop and screenshot scenes; by_world.c road network, brooks, lakes, fields; by_chunk.c chunk
               geometry: roads, hedges, bridges, cottages, trees; by_models.c trees and vehicles; by_game.c driving, traffic,
               stand-offs, cameras, weather and time; by_render.c / by_frame.c GPU passes and chunk streaming; by_sound.c soundscape
    shaders/   GLSL ES 3.10, embedded into src/by_shaders.h by tools/embed.py
    tools/     genassets.py, embed.py, play.sh, run-on-vt.sh
    assets/    shire.pak, font.bin (prebaked)

On the Pi 5 it holds 30 fps with zero GL errors.
