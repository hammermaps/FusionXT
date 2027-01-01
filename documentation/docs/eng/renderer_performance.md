---
sidebar_position: 14
description: Quality levels, render resolution, GPU times per pass and the settings that cost the most in the FusionXT renderer.
---

# Renderer Performance

The cost of a frame is mostly decided by the number of shaded pixels. On slow GPUs a smaller render resolution and fewer per-pixel effects help much more than less geometry.

## Quality levels

The main menu has a quality slider under **Configuration → Video → Graphics quality**. The page also offers the render resolution, shadows, dynamic lights, grass distance and the single effects. Changes apply at once; when they no longer fit to a level, the slider shows *Custom*.

The console command `r_quality <low|medium|high|ultra>` does the same as the slider:

| Setting | low | medium | high | ultra |
| --- | --- | --- | --- | --- |
| `r_render_scale` | 0.65 | 0.85 | 1 | 1 |
| `r_shadows` | 1 | 4 | 4 | 4 |
| `r_light_budget` | 4 | 8 | 16 | 0 |
| `r_effect_lights` | 8 | 16 | 24 | 32 |
| `r_lightmap_budget` | 64 | 128 | 0 | 0 |
| `r_texture_budget` | 256 | 512 | 0 | 0 |
| `r_geometry_budget` | 64 | 128 | 0 | 0 |
| `r_shadow_budget` | 1 | 2 | 2 | 0 |
| `gl_shadowmap_size` | 512 | 512 | 1024 | 2048 |
| `gl_parallax` | 0 | 2 | 2 | 2 |
| `r_lighting_brdf` | 0 | 1 | 1 | 1 |
| `r_ssao` | 0 | 0 | 1 | 1 |
| `r_bloom` | 0 | 1 | 1 | 1 |
| `r_dof` | 0 | 0 | 1 | 1 |
| `gl_sunshafts` | 0 | 1 | 1 | 1 |
| `gl_realtime_puddles` | 0 | 0 | 0 | 1 |
| `r_grass_shadows` | 0 | 1 | 1 | 1 |
| `r_grass_fade_start` | 512 | 1024 | 1024 | 2048 |
| `r_grass_fade_dist` | 1024 | 2048 | 2048 | 4096 |
| `r_grass_far_density` | 0.2 | 0.35 | 0.5 | 1 |
| `r_foliage_lod` | 0.5 | 0.75 | 1 | 2 |
| `r_foliage_density` | 0.3 | 0.6 | 1 | 1 |
| `r_foliage_dist` | 8192 | 0 | 0 | 0 |
| `r_foliage_shadows` | 0 | 1024 | 2048 | 4096 |
| `r_model_shadows` | 0 | 6 | 12 | 16 |
| `r_model_shadows_dist` | 768 | 768 | 1024 | 1536 |
| `r_weather_surfaces` | 0 | 1 | 1 | 1 |
| `r_weather_mist` | 0 | 1 | 1 | 1 |
| `r_weather_particles` | 0.35 | 0.7 | 1 | 1 |
| `r_weather_lens` | 0 | 1 | 1 | 1 |

The command only sets these values, the level isn't stored itself. Single settings can be changed afterwards and are saved as usual.

![The menu of the graphics quality](../../static/img/screens/quality_menu.jpg)

*The menu of the graphics quality.*

## Render resolution

`r_render_scale` (0.1 to 1, default 1) draws the scene smaller than the window. The last post effect enlarges the picture; the HUD and menus keep the full resolution. The scene is never lower than 256 lines. The setting needs `gl_hdr 1` and has no effect without it.

## Settings worth knowing

- `r_shadows`: 0 is off, 1 has hard edges. The soft filter 4 is faster and smoother than 2 and 3.
- `r_light_budget` (default 16): how many dynamic lights are drawn at most. The renderer keeps those that are bright and large on the screen, the others fade out within a quarter of a second. The own flashlight always stays, sunlight isn't counted. 0 removes the limit.
- `r_movie_light` (default 1.5): light of the screens which play a movie, one effect light each; 0 turns it off.
- Movies are decoded and converted beside the main thread and reach the card through pixel buffers: on an
  Intel Iris Xe a 1080p movie took under 0.1 ms of a frame there on average, with a single hitch when it starts.
- `r_effect_lights` (default 24, at most 32): how many explosions, projectiles, beams and other glowing effects give light, see [effect lights](effect_lights.md). 0 turns them off.
- `r_lightmap_budget` (default 0): video memory in MB for the lightmaps of PXWM maps, 0 keeps all of them loaded. HDR lightmaps are not covered by the limit and always stay loaded. With a limit, the pages around the player are loaded ahead and those that were not used for the longest time are dropped. A page that is missing when it is drawn is loaded at once, so the picture does not change; if more pages are visible than fit, the limit is exceeded. `r_lightmap_stream` prints what is loaded. The largest test map uses 263 MB without and about 64 MB with a limit of 64. The limit only helps when video memory is short, it does not raise the frame rate otherwise.
- `r_texture_budget` (default 0): video memory in MB for the material textures of PXWM maps, 0 loads all of them completely. With a limit, every texture of 256 pixels or more keeps only its small mip levels, and the levels that are needed for the distance to the player are read in the background. A texture can be less sharp for a moment after a fast move; if the limit is too small for the visible textures, all of them become less sharp. Load the map again after changing the value from 0 to a limit. Textures of models, decals, grass, detail textures and BSP30 maps are not covered by the budget (see `r_texture_lazy`). The mip levels are stored in `cache/textures` in the game directory, which can be deleted at any time while the game is not running. `r_texture_stream` prints what is loaded.
- `r_texture_lazy` (default 1): material textures of BSP30 maps and models which come from a loose BC5 or BC7 `.dds` file (the HD packs) are loaded with their small mip levels only, up to 128 pixels. The larger levels are read in the background once the texture is drawn, and stay loaded; in the first frames of a map this happens at once. A texture can be less sharp for a moment when it comes into view. On `c1a0` with HD textures this needs about 600 MB less video memory. Textures from `.tga` files, WADs or pak archives are loaded completely. It takes effect for textures loaded afterwards.
- `r_baked_relief` (default 1): maps without a deluxemap (original BSP30 and PXWM) store no direction of the baked light, so normal maps would only show under dynamic lights. With this setting the baked light is shaded with an assumed direction. A surface without a normal map does not change.
- `r_shader_precache` (default 1): every shader variant the game needs is noted in `cache/glsl/variants.txt`. With the first picture of a map after the start, the noted variants and those of `glsl/variants.txt` (shipped with the game) are built while a progress bar is shown, so they don't stall the game later. This takes under a second when the driver still has them, about 9 seconds for 160 variants without (NVIDIA). A single player game goes on while the bar is shown.

The menu has these and further settings (HD content, relief depth, normal maps, anti-aliasing, anisotropic filtering, shadows of figures, weather) on the page "Graphics details" of the graphics quality menu (`menu_renderdetails`).
- `r_geometry_budget` (default 0): video memory in MB for the geometry of PXWM maps, 0 keeps all of it loaded. With a limit, the geometry around the player is loaded ahead and the parts that were not used for the longest time are dropped. Missing parts are loaded when they are drawn, so the picture does not change. If more is visible than fits, the buffers grow and shrink again later. Grass, plants and models are not covered. The largest test map has 109 MB of geometry. `r_geometry_stream` prints what is loaded.
- `r_model_shadows` (default 12, at most 16): how many moving objects cast a shadow in the light of the lightmap. The closest characters, models, items and pushable brushes get one; `r_model_shadows_dist` (default 1024) is the distance at which it has faded out. The shadow falls away from the strongest light at the object, gets softer with the distance to it and only darkens the world, not other models. Entities with disabled shadows, `env_static` and moving brushes such as doors are left out. It works on all maps, needs `r_shadows` above 0 and is independent of the shadows of dynamic lights. `r_renderplayershadow 0` hides the own shadow. 0 turns the feature off. 15 animated characters took 0.13 ms on an RTX 5060 and 0.7 ms on an Iris Xe (1280x720).
- `r_shadow_budget` (default 2): how many shadow maps of resting lights are redrawn per frame because something moved in their range. The others keep the last map until it's their turn, so shadows of moving objects can lag a few frames behind. New and moving lights are always drawn at once. 0 removes the limit.
- `gl_shadow_cache` (default 1): keeps the shadow maps of point and spot lights until the light or an object in its range moves. 0 redraws all of them in each frame and exists for comparison. The swaying of grass isn't followed.
- `r_ssao` (default 1): darkens corners, gaps and the lines where things touch, on the opaque world and on models; not on the sky, on transparent surfaces, on the view model or in reflections. It needs compute shaders. 2 shows the occlusion alone, for comparison. `r_ssao_radius` (40) is the reach in units, `r_ssao_strength` (1.3) how dark it gets. It fades out with the fog and between 1500 and 2500 units.
- `r_gpu_particles` (default 1): sparks are simulated and drawn on the graphics card (compute shaders). They bounce off what the camera sees, so behind a corner or outside the picture they fly on. All sparks use it: bullet hits, `env_spark`, sparking machines, armour, explosions, burning spots and energy waves, up to 16384 at once. Particle effects ask for them with `gpuSparks` in `gfx/particles/effects.json`. 0 switches the sparks off. `r_gpu_sparks [count]` shows a burst.
- `r_sprite_batch` (default 1): sprites and particle quads which follow each other are drawn in one call, up to 14 textures at once. 0 draws each on its own, for comparison. Solid sprites and shock waves are always drawn on their own. With 4000 small particles in view (1280x720) the frame took 25.6 instead of 15.2 ms on an RTX 5060 and 13.7 instead of 7.9 ms on an Iris Xe; with a few hundred the frame rate does not change, only the processor has less to do. Large clouds which overlap stay limited by the painted area. `r_sprite_bench <count> [size] [soft]` repeats the measurement.
- `gl_parallax`: 2 stops at the first hit and is faster than 1, which always takes all steps.
- `gl_light_batch` (default 1): draws up to four point lights in one pass. 0 draws each light separately and exists for comparison.
- `r_grass_far_density` (default 0.5): share of the bushes that is left in the distance, 1 draws all of them. The grass gets thinner from 512 units on and reaches this share `r_grass_fade_start` units later; single bushes shrink, so nothing pops up. Works for PXWM maps. On a dense meadow (ten times the usual density, 1280x720) 1 / 0.5 / 0.2 took 2.6 / 1.7 / 1.0 ms on an RTX 5060 and 16.7 / 11.6 / 7.2 ms on an Iris Xe.
- `r_grass`: 0 is off, 1 uses the plain light map, 2 also uses the light direction of maps compiled with directional light.
- `r_weather_surfaces` (default 1): wet and snowy surfaces on maps with [env_rain](./entities/env_rain.md). 0 is off.
- `r_weather_mist` (default 1): factor for the mist on the ground while it rains. 0 is off, which saves the most on integrated graphics.
- `r_weather_particles` (default 1): density of rain and snow, 0 is the classic drawing with sprites.
- `r_weather_lens` (default 1): drops of rain on the camera when the player looks up. It costs only while drops are visible.
- `r_foliage` (default 1): trees, bushes and flowers, see [Vegetation](./vegetation.md). 0 is off.
- `r_foliage_lod` (default 1): factor for the distances at which plants change to simpler versions and small ones disappear.
- `r_foliage_density` (default 1): share of the scattered small plants (flowers, grass, bushes) that is drawn. Trees and plants placed by hand always stay.
- `r_foliage_dist` (default 0): plants farther away than this aren't drawn, 0 has no limit.
- `r_foliage_shadows` (default 2048): distance up to which plants cast shadows from the sun, 0 turns these off.
- `r_sky_seamless` (default 1): joins the six pictures of a sky into one cubemap when the map is loaded. This removes the visible edges between them and evens out small differences in brightness. It takes 4 bytes per pixel of video memory, 24 MB for pictures with 1024 x 1024 pixels. 0 draws the single pictures. Pictures whose content doesn't fit together still show an edge.
- `r_studio_gloss` (default 1): share of the glossy light on all models (NPCs, weapons, items), 0 - 1. Some models of Half-Life get a pale rim or look like plastic with it; 0 turns it off, values between tone it down. Walls and floors are not changed. The setting is saved. For single models use `"gloss" "0"` in their material, see [Working with materials](working_with_materials.md).
- `sv_far_movers` (default 0.1, server): seconds between two steps of trains, doors and other brush movers that the player can't see and that are more than 1024 units away. No time is lost, they arrive on schedule. Fast movers take shorter steps. 0 moves them in each frame. It works on PXWM maps with visibility data in single player.
- `sv_fps` (default -1, server): steps per second of the game simulation. -1 means 60 in single player and 0 in multiplayer. 0 runs it once per rendered frame, so a high frame rate also means more simulation work. With 60 the server runs 60 steps per second and the client draws moving entities between the last two steps, one step late. Own movement and aiming still react in each frame. On a large map with many entities (1280x720) 60 raised the frame rate from 141–273 to 203–575 FPS on an RTX 5060 and from 102–159 to 114–179 FPS on an Iris Xe. Frames that contain a simulation step take longer than the others, which is noticeable on slow processors; try 0 if the picture stutters there. The smoothing works in single player. The setting is saved.

## Measuring

`r_speeds 8` shows the GPU time of each pass, averaged over several frames. The command `r_gputimes` prints the same numbers to the console. Time spent in an inner pass isn't counted for the outer one: `lights` is not part of `world`. The driver has to support `GL_ARB_timer_query`.

`scripts/benchmark_render.py` measures whole frames with [MangoHud](https://github.com/flightlessmango/MangoHud) on Linux and can compare two runs. Large maps need a longer `--load` time. Always measure an optimized build (`scripts/build_all.sh --release`); debug builds are several times slower.

`r_sky_night` draws stars, moon and shooting stars of `env_nightsky`, 0.07 ms at 720p on a current card.

`r_sky_weather` draws heat lightning, rainbow and sandstorm of `env_skyweather`.
