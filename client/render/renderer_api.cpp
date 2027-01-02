/*
renderer_api.cpp - implementation of the client-facing renderer API
Copyright (C) 2026 SNMetamorph

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/

#include "gl_gpu_particles.h"
#include "gl_sky_clouds.h"
#include "gl_waterfall.h"
#include "gl_sky_aurora.h"
#include "gl_sky_night.h"
#include "gl_sky_weather.h"
#include "gl_postprocess.h"

void R_SetFlashlightBattery( float battery );
#include "gl_local.h"
#include "gl_cvars.h"
#include "gl_precipitation.h"
#include "gl_effect_lights.h"
#include "gl_blast.h"
#include "gl_energywave.h"
#include "gl_lightning.h"
#include "r_weather.h"
#include "render_api/renderer_public.h"
#include "render_api/renderer_callbacks.h"

static bool R_PointToScreen( const Vector &point, Vector &screen )
{
	return RI && !R_WorldToScreen( point, screen );
}

static const client_renderer_api_t g_ClientRendererAPI =
{
	R_IsInitialized,
	R_UseCustomRenderer,
	R_IsNormalPass,
	GL_Init,
	GL_Shutdown,
	R_VidInit,
	R_InitializeConVars,
	R_SetViewParams,
	R_PointToScreen,
	R_AddEntity,
	CL_AllocDlight,
	R_SetupLightParams,
	R_SetDlightColor,
	R_SetDlightDie,
	EffectLights_AddBeamEntity,
	R_GetEngineStudio,
	R_StudioGetBounds,
	R_StudioPushEntityState,
	R_StudioPopEntityState,
	R_StudioModelStateToEntity,
	R_StudioDecalShoot,
	R_StudioRemoveAllDecals,
	R_StudioSetBonesExternal,
	R_StudioAttachmentPosDir,
	R_StudioAttachmentPosAng,
	R_GetModelFrameCount,
	CreateDecal,
	UTIL_CreateAurora,
	UTIL_RemoveAurora,
	Blast_ApplyShake,
	Blast_Wave,
	Blast_Blow,
	R_PlayerLightLevel,
	EnergyWave_Start,
	Lightning_Start,
	R_SetAirDust,
	R_GunSmoke,
	R_ParticleEffect,
	R_EmitGpuSparks,
	R_SetupRain,
	R_SetFog,
	R_SetPrecipVolume,
	R_SetSkyClouds,
	R_SetWaterfall,
	R_SetSkyAurora,
	R_SetSkyNight,
	R_SetSkyWeather,
	R_SetNightVision,
	R_SetWounds,
	R_SetFlashlightBattery,
	R_DrawPicture,
	R_GetPostFxEnabled,
	R_SetPostFxEnabled,
	R_ImGuiBackendInit,
	R_ImGuiBackendShutdown,
	R_ImGuiBackendNewFrame,
	R_ImGuiBackendRenderDrawData,
	GL_ShaderPrecacheProgress,
};

/*
====================
R_InitClientAPI

publish the renderer API for the client code
====================
*/
void R_InitClientAPI( void )
{
	if( Renderer_GetClientAPI().SetRendererAPI )
		Renderer_GetClientAPI().SetRendererAPI( &g_ClientRendererAPI );
}
