---
sidebar_position: 4
description: "Light and picture of PrimeXT-GM: HDR, materials, shadows, sky and the settings which steer them."
---

# Lighting and rendering

## Baked light and HDR

`pxrad -hdr` adds linear light maps, light probes for models and HDR vertex light next to the normal data. Without HDR
data the renderer falls back to the normal light maps. A new bake without `-hdr` removes the HDR data again.

The settings `gl_hdr`, automatic exposure and bloom work on the result.

## Materials

Normal, gloss, height (parallax) and glow maps lie next to the texture as `_norm`, `_gloss`, `_hmap` and `_luma`.
See [working with materials](./working_with_materials.md) and [textures](./working_with_textures.md).
`r_studio_gloss` scales the glossy light on models.

![Normal, gloss and glow maps on metal (`pbr_test`)](../../static/img/screens/materials_pbr.jpg)

*Normal, gloss and glow maps on metal (`pbr_test`).*

![Height maps give bricks and joints depth (`parallax_test`)](../../static/img/screens/parallax.jpg)

*Height maps give bricks and joints depth (`parallax_test`).*

## Lights and shadows

- Omni lights are drawn four at a time (`gl_light_batch`).
- `r_light_budget` and `r_shadow_budget` limit how many lights and shadow maps a frame may use; unchanged shadow maps
  are kept (`gl_shadow_cache`).
- Moving objects cast shadows also in baked light (`r_model_shadows`).
- Original BSP30 maps get the same dynamic lights.

![Three dynamic lights of different colors in one room](../../static/img/screens/dynamic_lights.jpg)

*Three dynamic lights of different colors in one room.*

## Sky

- The six sides of a sky are joined to a seamless cube map (`r_sky_seamless`).
- Clouds drift over the sky, with or without [env_clouds](./entities/env_clouds.md).
- A 3D sky room works as described in [env_sky](./entities/env_sky.md).
- Sky faces hide what lies behind them (`r_sky_occlude`).

![A seamless sky with drifting clouds (`weather_test`)](../../static/img/screens/sky_clouds.jpg)

*A seamless sky with drifting clouds (`weather_test`).*

![A 3D sky room behind the playing area (`env_sky`)](../../static/img/screens/sky_room.jpg)

*A 3D sky room behind the playing area (`env_sky`).*

## Night vision and flashlight

The night vision goggles behave like an image intensifier with limited range, halos and noise. The flashlight has a soft
edge, unrest and an emptying battery (`r_flashlight_brightness`, `r_flashlight_flicker`, `r_flashlight_texture`).

![The flashlight in a dark hall](../../static/img/screens/flashlight.jpg)

*The flashlight in a dark hall.*

![The same kind of hall through the night vision goggles](../../static/img/screens/night_vision.jpg)

*The same kind of hall through the night vision goggles.*

## Reflections, mirrors and portals

Cubemaps reflect the surroundings in wet and polished surfaces. Mirrors, monitors and portals draw a second view of the map.

![Reflections on a water surface (`env_cubemap`)](../../static/img/screens/reflections.jpg)

*Reflections on a water surface (`env_cubemap`).*

![A mirror at the end of a room (`mirror_test`)](../../static/img/screens/mirror.jpg)

*A mirror at the end of a room (`mirror_test`).*

![A look through a portal (`portal_test`)](../../static/img/screens/portal.jpg)

*A look through a portal (`portal_test`).*

## Settings and measuring

The graphics quality menu is under Configuration, Video. In the console: `r_quality`, `r_render_scale`, `r_speeds 8`,
`r_gputimes`. Details in [renderer performance](./renderer_performance.md).

## Trying it

`pbr_test` (materials), `env_cubemap` (reflections), `parallax_test`, `mirror_test`, `light_groups_test`.
