/*
r_cvars.cpp - renderer console variables list
Copyright (C) 2011 Uncle Mike

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/

#include "gl_gpu_timer.h"
#include "gl_cvars.h"
#include "gl_pxwm_stream.h"
#include "gl_texture_stream.h"
#include "gl_pxwm_geometry.h"
#include "enginecallback.h"
#include "gl_gpu_particles.h"

cvar_t *r_test;	// just cvar for testify new effects
cvar_t *r_stencilbits;
cvar_t *r_drawentities;
cvar_t *gl_extensions;
cvar_t *gl_debug_verbose;
cvar_t *cv_dynamiclight;
cvar_t *r_detailtextures;
cvar_t *r_lighting_ambient;
cvar_t *r_lightstyle_lerping;
cvar_t *r_lighting_extended;
cvar_t *r_occlusion_culling;
cvar_t *r_show_lightprobes;
cvar_t *r_show_cubemaps;
cvar_t *r_show_viewleaf;
cvar_t *r_show_luminance;
cvar_t *cv_crosshair;
cvar_t *r_shadows;
cvar_t *r_light_batch;
cvar_t *r_ssao;
cvar_t *r_gpu_particles;
cvar_t *r_ssao_radius;
cvar_t *r_ssao_strength;
cvar_t *r_light_budget;
cvar_t *r_effect_lights;
cvar_t *r_movie_light;
cvar_t *r_blast_effects;
cvar_t *r_blast_feel;
cvar_t *r_blast_ringing;
cvar_t *r_blast_flash;
cvar_t *r_blast_wave;
cvar_t *r_blast_fire;
cvar_t *r_blast_sparks;
cvar_t *r_blast_dust;
cvar_t *r_blast_ring;
cvar_t *r_blast_chunks;
cvar_t *r_blast_variant;
cvar_t *r_blast_scale;
cvar_t *r_blast_water;
cvar_t *r_lightmap_budget;
cvar_t *r_texture_budget;
cvar_t *r_texture_lazy;
cvar_t *r_geometry_budget;
cvar_t *r_shadow_budget;
cvar_t *r_shadow_cache;
cvar_t *r_render_scale;
cvar_t *r_fullbright;
cvar_t *r_draw_beams;
cvar_t *r_overview;
cvar_t *r_novis;
cvar_t *r_nocull;
cvar_t *r_lockpvs;
cvar_t *r_lockfrustum;
cvar_t *gl_hdr;
cvar_t *r_tonemap;
cvar_t *r_bloom;
cvar_t *r_bloom_scale;
cvar_t *r_dof;
cvar_t *r_dof_hold_time;
cvar_t *r_dof_change_time;
cvar_t *r_dof_focal_length;
cvar_t *r_dof_fstop;
cvar_t *r_dof_debug;
cvar_t *r_pvs_radius;
cvar_t *r_allow_mirrors;
cvar_t *r_allow_portals;
cvar_t *r_portal_effect;
cvar_t *r_allow_screens;
cvar_t *r_allow_3dsky;
cvar_t *r_sky_occlude;
cvar_t *cv_renderer;
cvar_t *cv_brdf;
cvar_t *cv_bump;
cvar_t *cv_bumpvecs;
cvar_t *cv_specular;
cvar_t *cv_parallax;
cvar_t *r_relief_default;
cvar_t *r_baked_relief;
cvar_t *r_shader_precache;
cvar_t *cv_decals;
cvar_t *cv_realtime_puddles;
cvar_t *cv_shadow_offset;
cvar_t *r_cubemap;
cvar_t *r_cubemap_realtime;
cvar_t *cv_cube_lod_bias;
cvar_t *gl_alpha2coverage;
cvar_t *cv_gamma;
cvar_t *cv_brightness;
cvar_t *cv_water;
cvar_t *cv_decalsdebug;
cvar_t *cv_show_tbn;
cvar_t *cv_nosort;
cvar_t *r_lightmap;
cvar_t *r_speeds;
cvar_t *r_decals;
cvar_t *r_studio_decals;
cvar_t *r_studio_gloss;
cvar_t *r_hand;
cvar_t *r_sunshadows;
cvar_t *r_sun_allowed;
cvar_t *r_sun_daytime;
cvar_t *r_shadow_split_weight;
cvar_t *r_wireframe;
cvar_t *r_lightstyles;
cvar_t *r_polyoffset;
cvar_t *r_dynamic;
cvar_t *r_finish;
cvar_t *r_clear;
cvar_t *r_flashlight_flicker;
cvar_t *r_flashlight_brightness;
cvar_t *r_flashlight_texture;
cvar_t *r_npc_flashlights;
cvar_t *r_npc_flashlight_dark;
cvar_t *r_npc_flashlight_shadows;
cvar_t *r_grass;
cvar_t *r_grass_alpha;
cvar_t *r_grass_lighting;
cvar_t *r_grass_shadows;
cvar_t *r_grass_fade_start;
cvar_t *r_grass_fade_dist;
cvar_t *r_grass_far_density;
cvar_t *r_foliage;
cvar_t *r_foliage_lod;
cvar_t *r_foliage_dist;
cvar_t *r_foliage_shadows;
cvar_t *r_model_shadows;
cvar_t *r_model_shadows_dist;
cvar_t *r_foliage_density;
cvar_t *r_plant_push;
cvar_t *r_foliage_profile;
cvar_t *r_foliage_preset;
cvar_t *r_sky_seamless;
cvar_t *r_scissor_glass_debug;
cvar_t *r_scissor_light_debug;
cvar_t *r_showlightmaps;
cvar_t *r_recursion_depth;
cvar_t *r_shadowmap_size;
cvar_t *r_pssm_show_split;
cvar_t *r_renderplayershadow;
cvar_t *v_sunshafts;
cvar_t *v_glows;
cvar_t *v_posteffects;
cvar_t *r_postfx_enable;

#define QUALITY_LEVELS	4

static const char *const g_qualityNames[QUALITY_LEVELS] = { "low", "medium", "high", "ultra" };

struct quality_setting_t
{
	const char	*name;
	float		values[QUALITY_LEVELS];
};

// the cost of the effects is described in documentation/docs/eng/renderer_performance.md
static const quality_setting_t g_qualitySettings[] =
{
	{ "r_render_scale",		{ 0.65f,	0.85f,	1.0f,	1.0f } },
	{ "r_shadows",		{ 1.0f,	4.0f,	4.0f,	4.0f } },	// 2 and 3 cost more than 4
	{ "r_light_budget",		{ 4.0f,	8.0f,	16.0f,	0.0f } },
	{ "r_effect_lights",	{ 8.0f,	16.0f,	24.0f,	32.0f } },
	{ "r_blast_effects",	{ 0.0f,	1.0f,	1.0f,	1.0f } },
	{ "r_lightmap_budget",	{ 64.0f,	128.0f,	0.0f,	0.0f } },
	{ "r_texture_budget",	{ 256.0f,	512.0f,	0.0f,	0.0f } },
	{ "r_geometry_budget",	{ 64.0f,	128.0f,	0.0f,	0.0f } },
	{ "r_shadow_budget",	{ 1.0f,	2.0f,	2.0f,	0.0f } },
	{ "gl_shadowmap_size",	{ 512.0f,	512.0f,	1024.0f,	2048.0f } },
	{ "gl_parallax",		{ 0.0f,	2.0f,	2.0f,	2.0f } },	// 1 costs more than 2
	{ "r_lighting_brdf",	{ 0.0f,	1.0f,	1.0f,	1.0f } },
	{ "r_gpu_particles",	{ 0.0f,	1.0f,	1.0f,	1.0f } },
	{ "r_ssao",		{ 0.0f,	0.0f,	1.0f,	1.0f } },
	{ "r_bloom",		{ 0.0f,	1.0f,	1.0f,	1.0f } },
	{ "r_dof",		{ 0.0f,	0.0f,	1.0f,	1.0f } },
	{ "gl_sunshafts",		{ 0.0f,	1.0f,	1.0f,	1.0f } },
	{ "gl_realtime_puddles",	{ 0.0f,	0.0f,	0.0f,	1.0f } },
	{ "r_grass_shadows",	{ 0.0f,	1.0f,	1.0f,	1.0f } },
	{ "r_grass_fade_start",	{ 512.0f,	1024.0f,	1024.0f,	2048.0f } },
	{ "r_grass_fade_dist",	{ 1024.0f,	2048.0f,	2048.0f,	4096.0f } },
	{ "r_grass_far_density",	{ 0.2f,	0.35f,	0.5f,	1.0f } },
	{ "r_foliage_lod",		{ 0.5f,	0.75f,	1.0f,	2.0f } },
	{ "r_foliage_density",	{ 0.3f,	0.6f,	1.0f,	1.0f } },
	{ "r_foliage_dist",		{ 8192.0f,	0.0f,	0.0f,	0.0f } },
	{ "r_weather_surfaces",	{ 0.0f,	1.0f,	1.0f,	1.0f } },
	{ "r_weather_mist",		{ 0.0f,	1.0f,	1.0f,	1.0f } },
	{ "r_weather_particles",	{ 0.35f,	0.7f,	1.0f,	1.0f } },
	{ "r_weather_lens",		{ 0.0f,	1.0f,	1.0f,	1.0f } },
	{ "r_sky_aurora",		{ 0.0f,	1.0f,	1.0f,	1.0f } },
	{ "r_sky_night",		{ 0.0f,	1.0f,	1.0f,	1.0f } },
	{ "r_sky_weather",		{ 0.0f,	1.0f,	1.0f,	1.0f } },
	{ "r_foliage_shadows",	{ 0.0f,	1024.0f,	2048.0f,	4096.0f } },
	{ "r_model_shadows",	{ 0.0f,	6.0f,	12.0f,	16.0f } },
	{ "r_model_shadows_dist",	{ 768.0f,	768.0f,	1024.0f,	1536.0f } },
};

// number of the level that fits to the cvars, 0 if none does
static int R_FindQualityLevel( void )
{
	for( int level = 0; level < QUALITY_LEVELS; level++ )
	{
		bool fits = true;
		for( const quality_setting_t &setting : g_qualitySettings )
		{
			if( fabs( CVAR_GET_FLOAT( setting.name ) - setting.values[level] ) > 0.001f )
			{
				fits = false;
				break;
			}
		}
		if( fits )
			return level + 1;
	}
	return 0;
}

// A command, not a cvar: single settings can be changed afterwards and stay changed.
// "check" is used by the menu, it reads the result from r_quality_level.
static void R_Quality_f( void )
{
	const char *name = ( CMD_ARGC() > 1 ) ? CMD_ARGV( 1 ) : "";
	int wanted = -1;

	for( int level = 0; level < QUALITY_LEVELS; level++ )
	{
		if( !stricmp( name, g_qualityNames[level] ))
			wanted = level;
	}

	if( wanted >= 0 )
	{
		for( const quality_setting_t &setting : g_qualitySettings )
			CVAR_SET_FLOAT( setting.name, setting.values[wanted] );
		tr.params_changed = true;
	}

	const int level = R_FindQualityLevel();
	CVAR_SET_FLOAT( "r_quality_level", level );
	if( wanted < 0 && stricmp( name, "check" ))
		Msg( "usage: r_quality <low|medium|high|ultra>, now: %s\n", level > 0 ? g_qualityNames[level - 1] : "custom" );
}

void R_InitializeConVars()
{
	ADD_COMMAND( "r_quality", R_Quality_f );
	ADD_COMMAND( "r_lightmap_stream", Pxwm_StreamInfo_f );
	ADD_COMMAND( "r_texture_stream", TexStream_Info_f );
	ADD_COMMAND( "r_geometry_stream", Pxwm_GeometryInfo_f );
	R_GpuTimerInit();
	CVAR_REGISTER("r_quality_level", "0", 0);
	r_render_scale = CVAR_REGISTER("r_render_scale", "1", FCVAR_ARCHIVE);
	// setup some engine cvars for custom rendering
	r_shadows = CVAR_REGISTER("r_shadows", "4", FCVAR_ARCHIVE);
	r_light_batch = CVAR_REGISTER("gl_light_batch", "1", 0);
	r_gpu_particles = CVAR_REGISTER("r_gpu_particles", "1", FCVAR_ARCHIVE);
	ADD_COMMAND( "r_gpu_sparks", R_GpuSparksTest_f );
	r_ssao = CVAR_REGISTER("r_ssao", "1", FCVAR_ARCHIVE);
	r_ssao_radius = CVAR_REGISTER("r_ssao_radius", "40", FCVAR_ARCHIVE);
	r_ssao_strength = CVAR_REGISTER("r_ssao_strength", "1.3", FCVAR_ARCHIVE);
	r_light_budget = CVAR_REGISTER("r_light_budget", "16", FCVAR_ARCHIVE);
	r_effect_lights = CVAR_REGISTER("r_effect_lights", "24", FCVAR_ARCHIVE);
	r_movie_light = CVAR_REGISTER("r_movie_light", "1.5", FCVAR_ARCHIVE);
	r_blast_effects = CVAR_REGISTER("r_blast_effects", "1", FCVAR_ARCHIVE);
	r_blast_feel = CVAR_REGISTER("r_blast_feel", "1", FCVAR_ARCHIVE);
	r_blast_ringing = CVAR_REGISTER("r_blast_ringing", "1", FCVAR_ARCHIVE);
	r_blast_flash = CVAR_REGISTER("r_blast_flash", "1", FCVAR_ARCHIVE);
	r_blast_wave = CVAR_REGISTER("r_blast_wave", "1", FCVAR_ARCHIVE);
	r_blast_fire = CVAR_REGISTER("r_blast_fire", "1", FCVAR_ARCHIVE);
	r_blast_sparks = CVAR_REGISTER("r_blast_sparks", "1", FCVAR_ARCHIVE);
	r_blast_dust = CVAR_REGISTER("r_blast_dust", "1", FCVAR_ARCHIVE);
	r_blast_ring = CVAR_REGISTER("r_blast_ring", "1", FCVAR_ARCHIVE);
	r_blast_chunks = CVAR_REGISTER("r_blast_chunks", "1", FCVAR_ARCHIVE);
	r_blast_variant = CVAR_REGISTER("r_blast_variant", "0", FCVAR_ARCHIVE);
	r_blast_scale = CVAR_REGISTER("r_blast_scale", "1", FCVAR_ARCHIVE);
	r_blast_water = CVAR_REGISTER("r_blast_water", "1", FCVAR_ARCHIVE);
	r_lightmap_budget = CVAR_REGISTER("r_lightmap_budget", "0", FCVAR_ARCHIVE);
	r_texture_budget = CVAR_REGISTER("r_texture_budget", "0", FCVAR_ARCHIVE);
	r_texture_lazy = CVAR_REGISTER("r_texture_lazy", "1", FCVAR_ARCHIVE);
	r_geometry_budget = CVAR_REGISTER("r_geometry_budget", "0", FCVAR_ARCHIVE);
	r_shadow_budget = CVAR_REGISTER("r_shadow_budget", "2", FCVAR_ARCHIVE);
	r_shadow_cache = CVAR_REGISTER("gl_shadow_cache", "1", 0);
	r_shadow_split_weight = CVAR_REGISTER("r_pssm_split_weight", "0.9", FCVAR_ARCHIVE);
	r_pssm_show_split = CVAR_REGISTER("r_pssm_show_split", "0", 0); // debug feature
	r_scissor_glass_debug = CVAR_REGISTER("r_scissor_glass_debug", "0", FCVAR_ARCHIVE);
	r_scissor_light_debug = CVAR_REGISTER("r_scissor_light_debug", "0", FCVAR_ARCHIVE);
	r_recursion_depth = CVAR_REGISTER("gl_recursion_depth", "1", FCVAR_ARCHIVE);
	r_showlightmaps = CVAR_REGISTER("r_showlightmaps", "0", 0);

	// setup some engine cvars for custom rendering
	r_test = CVAR_GET_POINTER("gl_test");
	cv_nosort = CVAR_GET_POINTER("gl_nosort");
	r_overview = CVAR_GET_POINTER("dev_overview");
	r_fullbright = CVAR_GET_POINTER("r_fullbright");
	r_drawentities = CVAR_GET_POINTER("r_drawentities");
	gl_extensions = CVAR_GET_POINTER("gl_allow_extensions");
	r_finish = CVAR_GET_POINTER("gl_finish");
	cv_crosshair = CVAR_GET_POINTER("crosshair");
	r_lighting_ambient = CVAR_GET_POINTER("r_lighting_ambient");
	r_lightstyle_lerping = CVAR_GET_POINTER("cl_lightstyle_lerping");
	r_lighting_extended = CVAR_GET_POINTER("r_lighting_extended");
	r_draw_beams = CVAR_GET_POINTER("r_drawbeams");
	r_detailtextures = CVAR_GET_POINTER("r_detailtextures");
	r_speeds = CVAR_GET_POINTER("r_speeds");
	r_novis = CVAR_GET_POINTER("r_novis");
	r_nocull = CVAR_GET_POINTER("r_nocull");
	r_lockpvs = CVAR_GET_POINTER("r_lockpvs");
	r_lockfrustum = CVAR_GET_POINTER("r_lockfrustum");
	r_pvs_radius = CVAR_GET_POINTER("r_pvs_radius");
	r_wireframe = CVAR_GET_POINTER("gl_wireframe");
	r_lightmap = CVAR_GET_POINTER("r_lightmap");
	r_decals = CVAR_GET_POINTER("r_decals");
	r_clear = CVAR_GET_POINTER("gl_clear");
	r_flashlight_flicker = CVAR_REGISTER("r_flashlight_flicker", "1", FCVAR_ARCHIVE);
	r_flashlight_brightness = CVAR_REGISTER("r_flashlight_brightness", "1", FCVAR_ARCHIVE);
	r_flashlight_texture = CVAR_REGISTER("r_flashlight_texture", "0", FCVAR_ARCHIVE);
	r_npc_flashlights = CVAR_REGISTER("r_npc_flashlights", "4", FCVAR_ARCHIVE);
	r_npc_flashlight_dark = CVAR_REGISTER("r_npc_flashlight_dark", "0.25", FCVAR_ARCHIVE);
	r_npc_flashlight_shadows = CVAR_REGISTER("r_npc_flashlight_shadows", "1", FCVAR_ARCHIVE);
	r_dynamic = CVAR_GET_POINTER("r_dynamic");
	cv_gamma = CVAR_GET_POINTER("gamma");
	cv_brightness = CVAR_GET_POINTER("brightness");
	r_polyoffset = CVAR_GET_POINTER("gl_polyoffset");

	v_glows = CVAR_REGISTER("gl_glows", "1", FCVAR_ARCHIVE);
	gl_hdr = CVAR_REGISTER("gl_hdr", "1", FCVAR_GLCONFIG);
	r_dof = CVAR_REGISTER("r_dof", "1", FCVAR_ARCHIVE);
	r_dof_hold_time = CVAR_REGISTER("r_dof_hold_time", "0.2", FCVAR_ARCHIVE);
	r_dof_change_time = CVAR_REGISTER("r_dof_change_time", "0.8", FCVAR_ARCHIVE);
	r_dof_focal_length = CVAR_REGISTER("r_dof_focal_length", "600.0", FCVAR_ARCHIVE);
	r_dof_fstop = CVAR_REGISTER("r_dof_fstop", "8", FCVAR_ARCHIVE);
	r_dof_debug = CVAR_REGISTER("r_dof_debug", "0", FCVAR_ARCHIVE);

	cv_renderer = CVAR_REGISTER("gl_renderer", "1", FCVAR_CLIENTDLL | FCVAR_ARCHIVE);
	gl_debug_verbose = CVAR_REGISTER("gl_debug_verbose", "1", FCVAR_CLIENTDLL | FCVAR_ARCHIVE);
	cv_bump = CVAR_REGISTER("gl_bump", "1", FCVAR_ARCHIVE);
	cv_bumpvecs = CVAR_REGISTER("bump_vecs", "0", 0);
	cv_specular = CVAR_REGISTER("gl_specular", "1", FCVAR_ARCHIVE);
	cv_dynamiclight = CVAR_REGISTER("gl_dynlight", "1", FCVAR_ARCHIVE);
	cv_parallax = CVAR_REGISTER("gl_parallax", "2", FCVAR_ARCHIVE);
	r_relief_default = CVAR_REGISTER("r_relief_default", "0.06", FCVAR_ARCHIVE);
	r_baked_relief = CVAR_REGISTER("r_baked_relief", "1", FCVAR_ARCHIVE);
	r_shader_precache = CVAR_REGISTER("r_shader_precache", "1", FCVAR_ARCHIVE);
	cv_shadow_offset = CVAR_REGISTER("gl_shadow_offset", "0.02", FCVAR_ARCHIVE);
	cv_cube_lod_bias = CVAR_REGISTER("gl_cube_lod_bias", "3", FCVAR_ARCHIVE);
	gl_alpha2coverage = CVAR_REGISTER("gl_alpha2coverage", "1", FCVAR_GLCONFIG);
	cv_water = CVAR_REGISTER("gl_waterblur", "1", FCVAR_ARCHIVE);
	cv_decalsdebug = CVAR_REGISTER("gl_decals_debug", "0", FCVAR_ARCHIVE);
	cv_realtime_puddles = CVAR_REGISTER("gl_realtime_puddles", "0", FCVAR_ARCHIVE);
	r_cubemap = CVAR_REGISTER("r_cubemap_reflection", "1", FCVAR_ARCHIVE);
	r_cubemap_realtime = CVAR_REGISTER("r_cubemap_realtime", "0", FCVAR_ARCHIVE);
	r_sunshadows = CVAR_REGISTER("gl_sun_shadows", "1", FCVAR_ARCHIVE);
	r_sun_allowed = CVAR_REGISTER("r_sun_allowed", "0", FCVAR_ARCHIVE);
	r_sun_daytime = CVAR_REGISTER("r_sun_daytime", "12", FCVAR_CLIENTDLL);
	r_renderplayershadow = CVAR_REGISTER("r_renderplayershadow", "1", FCVAR_ARCHIVE);
	r_shadowmap_size = CVAR_REGISTER("gl_shadowmap_size", "1024", FCVAR_ARCHIVE);
	r_occlusion_culling = CVAR_REGISTER("r_occlusion_culling", "0", FCVAR_ARCHIVE);
	r_show_lightprobes = CVAR_REGISTER("r_show_lightprobes", "0", FCVAR_ARCHIVE);
	r_show_cubemaps = CVAR_REGISTER("r_show_cubemaps", "0", FCVAR_ARCHIVE);
	r_show_viewleaf = CVAR_REGISTER("r_show_viewleaf", "0", FCVAR_ARCHIVE);
	r_show_luminance = CVAR_REGISTER("r_show_luminance", "0", FCVAR_ARCHIVE);
	cv_decals = CVAR_REGISTER("gl_decals", "1", FCVAR_ARCHIVE);
	r_lightstyles = CVAR_REGISTER("gl_lightstyles", "1", FCVAR_ARCHIVE);
	r_allow_mirrors = CVAR_REGISTER("gl_allow_mirrors", "1", FCVAR_ARCHIVE);
	r_allow_portals = CVAR_REGISTER("gl_allow_portals", "1", FCVAR_ARCHIVE);
	r_portal_effect = CVAR_REGISTER("r_portal_effect", "1", FCVAR_ARCHIVE);	// shimmer on portals, 0..2
	r_allow_screens = CVAR_REGISTER("gl_allow_screens", "1", FCVAR_ARCHIVE);
	r_allow_3dsky = CVAR_REGISTER("gl_allow_3dsky", "1", FCVAR_ARCHIVE);
	r_sky_occlude = CVAR_REGISTER( "r_sky_occlude", "1", FCVAR_ARCHIVE );
	r_studio_decals = CVAR_REGISTER("r_studio_decals", "32", FCVAR_ARCHIVE);
	r_studio_gloss = CVAR_REGISTER("r_studio_gloss", "1", FCVAR_ARCHIVE);
	cv_show_tbn = CVAR_REGISTER("gl_show_basis", "0", FCVAR_ARCHIVE);
	cv_brdf = CVAR_REGISTER("r_lighting_brdf", "1", FCVAR_ARCHIVE);

	r_grass = CVAR_REGISTER("r_grass", "1", FCVAR_ARCHIVE);
	r_grass_alpha = CVAR_REGISTER("r_grass_alpha", "0.5", FCVAR_ARCHIVE);
	r_grass_lighting = CVAR_REGISTER("r_grass_lighting", "1", FCVAR_ARCHIVE);
	r_grass_shadows = CVAR_REGISTER("r_grass_shadows", "1", FCVAR_ARCHIVE);
	r_grass_fade_start = CVAR_REGISTER("r_grass_fade_start", "1024", FCVAR_ARCHIVE);
	r_grass_fade_dist = CVAR_REGISTER("r_grass_fade_dist", "2048", FCVAR_ARCHIVE);
	r_grass_far_density = CVAR_REGISTER("r_grass_far_density", "0.5", FCVAR_ARCHIVE);
	r_foliage = CVAR_REGISTER("r_foliage", "1", FCVAR_ARCHIVE);
	r_foliage_lod = CVAR_REGISTER("r_foliage_lod", "1", FCVAR_ARCHIVE);
	r_foliage_dist = CVAR_REGISTER("r_foliage_dist", "0", FCVAR_ARCHIVE);
	r_foliage_density = CVAR_REGISTER("r_foliage_density", "1", FCVAR_ARCHIVE);
	r_plant_push = CVAR_REGISTER("r_plant_push", "1", FCVAR_ARCHIVE);
	r_sky_seamless = CVAR_REGISTER("r_sky_seamless", "1", FCVAR_ARCHIVE);
	r_foliage_profile = CVAR_REGISTER("r_foliage_profile", "", 0);
	r_foliage_preset = CVAR_REGISTER("r_foliage_preset", "", 0);
	r_foliage_shadows = CVAR_REGISTER("r_foliage_shadows", "2048", FCVAR_ARCHIVE);
	r_model_shadows = CVAR_REGISTER("r_model_shadows", "12", FCVAR_ARCHIVE);
	r_model_shadows_dist = CVAR_REGISTER("r_model_shadows_dist", "1024", FCVAR_ARCHIVE);
}

