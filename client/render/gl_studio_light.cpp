/*
gl_studio_light.cpp - lighting of studio models, split from gl_studio_draw.cpp
Copyright (C) 2019 Uncle Mike

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.       
*/

#include "profiler.h"
#include "gl_common.h"
#include "gl_local.h"
#include "world_scene.h"
#include "com_model.h"
#include "r_studioint.h"
#include "pm_movevars.h"
#include "gl_lightgroup.h"
#include "gl_studio.h"
#include "gl_sprite.h"
#include "event_api.h"
#include <mathlib.h>
#include "pm_defs.h"
#include "stringlib.h"
#include "triangleapi.h"
#include "entity_types.h"
#include "gl_shader.h"
#include "gl_world.h"
#include "gl_cvars.h"
#include "gl_weather_surface.h"
#include "render_api/debug_visualizer.h"
#include "render_api/renderer_callbacks.h"
#include "pose_borrow_setup.h"


/*
===============
StudioLighting

used for lighting decals
===============
*/
void CStudioModelRenderer :: StudioLighting( float *lv, int bone, int flags, const Vector &normal )
{
	mstudiolight_t	*light = &m_pModelInstance->light;

	if( FBitSet( flags, STUDIO_NF_FULLBRIGHT ) || FBitSet( RI->currententity->curstate.effects, EF_FULLBRIGHT ) || R_FullBright( ))
	{
		*lv = 1.0f;
		return;
	}

	float	illum = light->ambientlight;

	if( FBitSet( flags, STUDIO_NF_FLATSHADE ))
	{
		illum += light->shadelight * 0.8f;
	}
          else
          {
		float	lightcos;

		if( bone != -1 ) lightcos = DotProduct( normal, m_bonelightvecs[bone] );
		else lightcos = DotProduct( normal, -light->normal ); // -1 colinear, 1 opposite
		if( lightcos > 1.0f ) lightcos = 1.0f;

		illum += light->shadelight;

 		// do modified hemispherical lighting
		lightcos = (lightcos + ( SHADE_LAMBERT - 1.0f )) / SHADE_LAMBERT;
		if( lightcos > 0.0f )
			illum -= light->shadelight * lightcos; 
		illum = Q_max( illum, 0.0f );
	}

	illum = Q_min( illum, 255.0f );
	*lv = illum * (1.0f / 255.0f);
}

/*
===============
CacheVertexLight

===============
*/
void CStudioModelRenderer :: CacheVertexLight( cl_entity_t *ent )
{
	if( FBitSet( ent->curstate.iuser1, CF_STATIC_ENTITY ) && ( ent->curstate.colormap > 0 ) && world->vertex_lighting != NULL )
	{
		Vector		org = m_pModelInstance->m_protationmatrix[3]; // model origin
		int		cacheID = ent->curstate.colormap - 1;
		dvlightlump_t	*vl = world->vertex_lighting;

		if( FBitSet( m_pModelInstance->info_flags, MF_VERTEX_LIGHTING ))
		{
			// does nothing
		}
		else if( !FBitSet( m_pModelInstance->info_flags, MF_VL_BAD_CACHE ))
		{
			// first initialization
			if( cacheID < vl->nummodels && vl->dataofs[cacheID] != -1 )
			{
				dmodelvertlight_t	*dml = (dmodelvertlight_t *)((byte *)world->vertex_lighting + vl->dataofs[cacheID]);
				byte		*vislight = ((byte *)world->vertex_lighting + vl->dataofs[cacheID]);

				// we have ID of vertex light cache and cache is present
				CreateStudioCacheVL( dml, cacheID );

				vislight += sizeof( *dml ) - ( sizeof( dvertlight_t ) * 3 ) + sizeof( dvertlight_t ) * dml->numverts;
				Mod_FindStaticLights( vislight, m_pModelInstance->lights, org );
			}
		}
	}
}

/*
===============
CacheSurfaceLight

===============
*/
void CStudioModelRenderer :: CacheSurfaceLight( cl_entity_t *ent )
{
	if( FBitSet( ent->curstate.iuser1, CF_STATIC_ENTITY ) && ( ent->curstate.colormap > 0 ) && world->surface_lighting != NULL )
	{
		Vector		org = m_pModelInstance->m_protationmatrix[3]; // model origin
		int		cacheID = ent->curstate.colormap - 1;
		dvlightlump_t	*vl = world->surface_lighting;

		if( FBitSet( m_pModelInstance->info_flags, MF_SURFACE_LIGHTING ))
		{
			if( m_pModelInstance->m_FlCache && m_pModelInstance->m_FlCache->update_light )
			{
				for( int j = 0; j < m_pModelInstance->m_FlCache->surfaces.size(); j++ )
				{
					mstudiosurface_t *surf = &m_pModelInstance->m_FlCache->surfaces[j];
					R_UpdateSurfaceParams( surf );
				}
				m_pModelInstance->m_FlCache->update_light = false;
			}
		}
		else if( !FBitSet( m_pModelInstance->info_flags, MF_VL_BAD_CACHE ))
		{
			// first initialization
			if( cacheID < vl->nummodels && vl->dataofs[cacheID] != -1 )
			{
				dmodelfacelight_t	*dml = (dmodelfacelight_t *)((byte *)world->surface_lighting + vl->dataofs[cacheID]);
				byte		*vislight = ((byte *)world->surface_lighting + vl->dataofs[cacheID]);

				// we have ID of vertex light cache and cache is present
				CreateStudioCacheFL( dml, cacheID );

				vislight += sizeof( *dml ) - ( sizeof( dfacelight_t ) * 3 ) + sizeof( dfacelight_t ) * dml->numfaces;
				Mod_FindStaticLights( vislight, m_pModelInstance->lights, org );
			}
		}
	}
}

/*
===============
StudioStaticLight

===============
*/
void CStudioModelRenderer :: StudioStaticLight( cl_entity_t *ent, mstudiolight_t *light )
{
	bool	ambient_light = false;
	bool	staticEntity = FBitSet(ent->curstate.iuser1, CF_STATIC_ENTITY);
	bool	badVertexLightCache = FBitSet(m_pModelInstance->info_flags, MF_VL_BAD_CACHE);
	bool lightprobesAvailable = world->numleaflights > 0 || WorldScene_HasLightProbes() || Pxwm_IsWorldLoaded();

	if( FBitSet( ent->model->flags, STUDIO_AMBIENT_LIGHT ))
		ambient_light = true;

	if( FBitSet( ent->curstate.iuser1, CF_STATIC_LIGHTMAPPED ))
		CacheSurfaceLight( ent );
	else CacheVertexLight( ent );

	if( m_pModelInstance->oldlight.nointerp )
	{
		m_pModelInstance->light_update = true;
		m_pModelInstance->lighttimecheck = 0.0f;
	}

	// refresh lighting every 0.1 secs
	if( m_pModelInstance->light_update )
	{
		if( !m_pModelInstance->lightpointvalid || ( ent->origin - m_pModelInstance->lightorigin ).Length() > 1.0f )
		{
			m_pModelInstance->lightpointvalid = true;
			m_pModelInstance->lightorigin = ent->origin;
			m_pModelInstance->lightpoint = R_FreeLightPoint( ent->origin, m_pModelInstance->absmin, m_pModelInstance->absmax, ent->curstate.movetype == MOVETYPE_NONE );
		}
		const Vector &lightPoint = m_pModelInstance->lightpoint;
		if (staticEntity && badVertexLightCache && !Pxwm_IsWorldLoaded() || !lightprobesAvailable && !worldmodel->lightdata)
		{
			float dynamic = r_dynamic->value;
			alight_t lighting;
			Vector dir;

			lighting.plightvec = dir;

			// setup classic Half-Life lighting
			r_dynamic->value = 0.0f; // ignore dlights
			const Vector origin = ent->origin;
			ent->origin = lightPoint;
			IEngineStudio.StudioDynamicLight( ent, &lighting );
			ent->origin = origin;
			r_dynamic->value = dynamic;

			m_pModelInstance->newlight.ambientlight = lighting.ambientlight;
			m_pModelInstance->newlight.shadelight = lighting.shadelight;
			m_pModelInstance->newlight.diffuse = lighting.color;
			m_pModelInstance->newlight.normal = -Vector( lighting.plightvec );
			R_PointAmbientFromLeaf( lightPoint, &m_pModelInstance->newlight );
		}
		else
		{
			R_LightForStudio( lightPoint, &m_pModelInstance->newlight, ambient_light );
		}
		R_FinishStudioLight( &m_pModelInstance->newlight );
		if( world->num_cubemaps <= 0 )
		{
			const Vector center = ( m_pModelInstance->absmin + m_pModelInstance->absmax ) * 0.5f;
			if( m_pModelInstance->sky < 0.0f || ( center - m_pModelInstance->skyorigin ).Length() > 24.0f )
			{
				m_pModelInstance->sky = R_MeasureSky( R_FreeLightPoint( center, m_pModelInstance->absmin, m_pModelInstance->absmax, false ));
				m_pModelInstance->skyorigin = center;
			}
			m_pModelInstance->newlight.sky = m_pModelInstance->sky;
		}
		m_pModelInstance->light_update = false;

		// init state if was not in frustum
		if( Q_abs( m_pModelInstance->cached_frame - tr.realframecount ) > 2 )
			m_pModelInstance->oldlight = m_pModelInstance->newlight;
	}

	float frac = (tr.time - m_pModelInstance->lighttimecheck) * LIGHT_INTERP_FACTOR;
	frac = bound( 0.0f, frac, 1.0f );

	memset( light, 0, sizeof( *light ));
	InterpolateOrigin( m_pModelInstance->oldlight.diffuse, m_pModelInstance->newlight.diffuse, light->diffuse, frac );
	InterpolateOrigin( m_pModelInstance->oldlight.normal, m_pModelInstance->newlight.normal, light->normal, frac );
	InterpolateOrigin( m_pModelInstance->oldlight.direct, m_pModelInstance->newlight.direct, light->direct, frac );
	light->sky = Lerp( frac, m_pModelInstance->oldlight.sky, m_pModelInstance->newlight.sky );
	light->ambientlight = Lerp( frac, m_pModelInstance->oldlight.ambientlight, m_pModelInstance->newlight.ambientlight );
	light->shadelight = Lerp( frac, m_pModelInstance->oldlight.shadelight, m_pModelInstance->newlight.shadelight );

	for( int i = 0; i < 6; i++ )
		InterpolateOrigin( m_pModelInstance->oldlight.ambient[i], m_pModelInstance->newlight.ambient[i], light->ambient[i], frac );

	// Sample the visible model volume, not its often floor-level entity origin.
	// Do not temporally drag old HDR lighting through walls or across teleports.
	if (!staticEntity && world->hdrProbes && CVAR_TO_BOOL(gl_hdr))
	{
		const Vector point = (m_pModelInstance->absmin + m_pModelInstance->absmax) * 0.5f;
		light->hasHdrProbes = R_SampleHdrProbes(point, light->hdrProbeSH, &m_pModelInstance->hdrProbeQuery);
	}
}

void CStudioModelRenderer :: ClearLightCache( void )
{
	for (int i = 0; i < m_ModelInstances.Count(); i++)
	{
		ModelInstance_t *instance = &m_ModelInstances[i];
		instance->light_update = true;
	}

	// clear models lightmaps cache
	for (int i = 0; i < MAX_LIGHTCACHE; i++)
	{
		mstudiocache_t *cache = tr.surface_light_cache[i];

		if (!cache || cache->surfaces.empty())
			continue;

		for (int j = 0; j < cache->surfaces.size(); j++)
		{
			mstudiosurface_t *surf = &cache->surfaces[j];
			SetBits(surf->flags, SURF_LM_UPDATE | SURF_GRASS_UPDATE);
		}
		cache->update_light = true;
	}
}
