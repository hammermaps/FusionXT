---
sidebar_position: 8
description: "Console variables and commands of the game which the other pages do not list."
---

# Console reference

Variables and commands of the game libraries. Those which belong to one feature are explained on the page of that
feature, for example [Cooperative game](./cooperative_game.md) (`mp_coop_*`), [Soldier AI](./soldier_ai.md) (`ai_*`),
[Renderer performance](./renderer_performance.md) (quality and budgets) and [Debugging utilities](./debugging_utils.md).
Commands of the engine itself are not listed. Difficulty values (`sk_*`) are on [Skill values](./skill_values.md).

Values in brackets are the defaults.

## View

| Variable | Meaning |
|---|---|
| `default_fov` (90) | field of view |
| `zoom_sensitivity_ratio` (1.2) | mouse sensitivity while zoomed |
| `cl_viewmodel_fov` (90) | field of view of the weapon in the hands |
| `cl_viewmodel_znear` (4) | near plane of that weapon |
| `cl_righthand` (0) | weapon in the right hand |
| `cl_weaponlag` (0.3) | how far the weapon follows behind a turn |
| `cl_bob`, `cl_bobup`, `cl_bobcycle` (0.01, 0.5, 0.8) | swaying while walking |
| `cl_vsmoothing` (0.05) | smoothing of the view on a server |
| `cl_waterdist` (4) | distance of the eye kept from a water surface |
| `cl_chasedist` (112) | distance of the third person camera |
| `v_centermove`, `v_centerspeed` | returning the view to level |
| `v_iyaw_*`, `v_iroll_*`, `v_ipitch_*` | slow movement of the view while standing idle |

## HUD

| Variable | Meaning |
|---|---|
| `hud_draw` (1) | show the HUD |
| `hud_color_red`, `hud_color_green`, `hud_color_blue` (255, 160, 0) | colour of the HUD |
| `hud_fastswitch` (0) | choose a weapon with one key press |
| `hud_centerid` (0) | name of the player looked at in the middle of the screen |
| `hud_saytext` (1), `hud_saytext_time` (5) | chat lines and how long they stay |
| `hud_deathnotice_time` (6) | how long a death notice stays |
| `hud_drawhistory_time` | how long a picked up item stays listed |
| `cl_html_text` (0) | text windows and the message of the day which begin with `<html>` are formatted, see [screen texts](./screen_texts.md#html-in-text-windows) |
| `motdfile` (motd.txt) | file of the message of the day, shown to a player who joins |

## Picture

| Variable | Meaning |
|---|---|
| `r_tonemap` (1) | tone mapping |
| `r_postfx_enable` (1) | post-processing of [env_postfx_controller](./entities/env_postfx_controller) |
| `r_ssao` (1), `r_ssao_radius`, `r_ssao_strength` (40, 1.3) | ambient occlusion in screen space, see [Renderer performance](./renderer_performance) |
| `cl_viewfeel` (1), `cl_view_breath`, `cl_view_sway`, `cl_view_jump`, `cl_view_crouch` (1, 0 to 2) | lively first person view: breathing, weapon sway while turning, knees giving way after jumps, smooth ducking; `cl_viewfeel 0` switches all off (also in the game options) |
| `r_gpu_particles` (1), `r_gpu_sparks [count]` | all sparks, simulated on the graphics card (0 = none); the command shows a burst |
| `r_sprite_batch` (1) | sprites and particle quads which follow each other are drawn in one call (0 = one call each, to compare) |
| `r_sprite_bench <count> [size] [soft]` | draws this many test sprites (`soft`: smoke, flash and fire particles) and prints the times every 3 seconds (0 = off) |
| `r_bloom_scale` (0.7) | strength of bloom |
| `r_dof_focal_length`, `r_dof_fstop` (600, 8) | depth of field: lens |
| `r_dof_hold_time`, `r_dof_change_time` (0.2, 0.8) | depth of field: how fast the focus follows |
| `r_dof_debug` (0) | show the focus of depth of field |
| `gl_waterblur` (1) | blur under water |
| `gl_posteffects` (1) | screen effects |
| `gl_dynlight` (1) | dynamic lights |
| `gl_lightstyles` (1) | flickering and switched light styles |
| `gl_glows` (1) | glow sprites |
| `gl_sun_shadows` (1) | shadows of the sun |
| `r_pssm_split_weight` (0.9) | distribution of the shadow cascades of the sun |
| `gl_parallax` (2) | depth of textures with a height map: 0 off, 1 simple, 2 occlusion mapping |
| `r_relief_default` (0.06) | depth for materials which give none themselves, 0 off |
| `gl_shadow_offset` (0.02) | offset of the self shadowing of relief decals |
| `r_grass_lighting` (1) | dynamic light on grass |
| `r_grass_alpha` (0.5) | alpha cut of grass |
| `gl_alpha2coverage` (1) | smooth edges of masked textures with multisampling |
| `r_cubemap_reflection` (1) | reflections from cubemaps |
| `r_cubemap_realtime` (0) | renew cubemaps while playing |
| `gl_cube_lod_bias` (3) | sharpness of the reflections |
| `gl_allow_mirrors`, `gl_allow_portals`, `gl_allow_screens`, `gl_allow_3dsky` (1) | mirrors, portals, camera screens, 3D sky |
| `gl_recursion_depth` (1) | how often mirrors and portals show each other |
| `r_studio_decals` (32) | most decals on one model |
| `r_studio_compatible` (1) | animation of models as in GoldSrc |
| `cl_lod_scale` (5), `cl_lod_bias` (0) | distance at which models change their detail |
| `cl_particles` (1) | particle effects |
| `cl_particle_lod` (0) | fewer particles in the distance |
| `r_occlusion_culling` (0) | skip what occlusion queries report as hidden |
| `r_sun_allowed` (0), `r_sun_daytime` (12) | with `r_sun_allowed 1` the sun stands where it would at this hour; `-1` keeps the sun of the map |

`r_gpu auto|discrete|integrated` chooses the graphics processor of a laptop from the next start on.

## Mouse
`m_rawinput 1` takes the raw values of the mouse. With `0` the pointer speed and acceleration of the desktop apply, also on Linux; use this with a touchpad. `sensitivity` scales both.

**Ctrl+Alt+G** releases mouse and keyboard while the game keeps running; a click into the game catches them again.

## Server rules

| Variable | Meaning |
|---|---|
| `mp_timelimit`, `mp_fraglimit` (0) | end of a multiplayer map |
| `mp_timeleft`, `mp_fragsleft` | what is left until then, read only |
| `mp_chattime` (10) | pause at the end of a map |
| `mp_teamplay` (0) | teams |
| `mp_teamlist` (`hgrunt;scientist`), `mp_defaultteam`, `mp_teamoverride` | names of the teams and who decides them |
| `mp_falldamage` (0) | realistic damage of falling |
| `mp_weaponstay` (0) | weapons stay when picked up |
| `mp_forcerespawn` (1) | dead players appear again without pressing a button |
| `mp_flashlight` (0) | flashlight in multiplayer |
| `mp_autocrosshair` (1) | crosshair which aims with the player |
| `mp_allowmonsters` (0) | monsters in multiplayer |
| `decalfrequency` (1) | seconds between two sprays of a player |
| `displaysoundlist` (0) | report of the sounds monsters can hear |

## Link to the map editor

Start parameters, not console variables: `-devlink <port> -devlink_token <token>` (the token has at least 16 characters). The game then listens on
127.0.0.1 for one tool, which sends the token as its first line. [HammerTime](./features.md) sets both when it starts a map (F9) and shows in its Live tab
where players and monsters are and what fires what. Without the parameters no port is opened.

The game sends one JSON object per line: `hello` (`version`, `map`) on connecting and on every map load, `actors` ten times a second (`id`, `class`, `name`,
`player`, `origin`, `yaw`, `health`, `alive`), and `fire` (`time`, `target`, `use`, `value`, `found`, `source`, `source_name`, `source_origin`, `activator`)
whenever targets are used, and `pick` (`class`, `name`, `add`, `mapped`, `origin`, and for brushes `point` and `normal` in map coordinates) when
something is selected. A tool which reads too slowly loses messages, the game never waits.

`whatis` tells what is under the crosshair, with the permanent numbers of the map editor (`entity ID`, `brush ID`); it needs no editor, so testers
can name them in a report. A box in the style of the menu shows them with name, target, health, face, texture, material, size, position and
distance; the console keeps one line to copy. The labels are translated by `messages.<language>.json`. Brush numbers are in PXWM maps only. `editor_mark x1 y1 z1 x2 y2 z2 …` and `editor_mark_clear` are how the editor outlines
its selection.

`cl_editor_pick 1` turns the mouse buttons into a selection tool: instead of shooting, left click sends `editor_pick` and right click
`editor_pick add`. HammerTime switches it with "Select in the game" and selects the wall, entity or icon of `entity_show` under the crosshair.

The editor starts the game with `host_escape_quit 1`: Escape then quits the game instead of opening the main menu. Windows of the game (notes, command wheel) still close first.

## Commands

| Command | Meaning |
|---|---|
| `+teamorder`, `teamorder_confirm`, `teamorder_cancel`, `teamorder_next`, `teamorder_member <n>` | wheel of the [orders for the team](./soldier_ai.md) |
| `+alt1` | alternative action of a weapon |
| `firstperson`, `thirdperson` | camera |
| `invnext`, `invprev`, `slot1`…`slot10`, `cancelselect` | weapon selection |
| `map_reload`, `map_reload_watch 1` | start a changed map [again where you are](./debugging_utils.md#reloading-a-changed-map) |
| `entpatch` | write the entity list of the map as `maps/<map>.ent` |
| `pastedecal <name>`, `cleardecals` | put a decal where the view points, remove the decals |
| `mat_editor` | editor of the [materials](./working_with_materials.md) |
| `shaderlist` | compiled shaders |
| `r_gputimes` | time of the graphics processor per pass, with `r_speeds 8` |
| `sky <name> [seconds]`, `sky map` | ready looks of the [sky](./sky_effects.md) |
| `r_quality <level>` | [quality levels](./renderer_performance.md) |
| `ui_imgui_demo` | demo window of Dear ImGui |
| `dump_entity_names`, `dump_entity_sizes`, `dump_strings` | classes, their memory and the strings of the map |
| `dump_entities` | state of all entities into a file |
| `dump_templates`, `dump_visuals`, `dump_warpballs`, `dump_soundscripts`, `dump_materials` | what the JSON files have set up |
| `dump_inventory`, `dump_ammo`, `dump_weapon_templates` | inventory, ammo and weapon templates |
| `game_features` | switches of the [game features](./game_features.md) |

The `dump_*` commands print only with `developer 1` or higher.
