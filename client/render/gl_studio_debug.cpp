/*
gl_studio_debug.cpp - debug drawing of studio models, split from gl_studio_draw.cpp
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
StudioDrawBones

===============
*/
void CStudioModelRenderer :: StudioDrawBones( void )
{
	mstudiobone_t *pbones = (mstudiobone_t *) ((byte *)m_pStudioHeader + m_pStudioHeader->boneindex);
	IDebugVisualizer *pVisualizer = Renderer_GetClientAPI().GetDebugVisualizer();

	const Vector limbColor( 1.0f, 0.7f, 0.0f );       // orange: bone -> parent segment
	const Vector jointColor( 0.0f, 0.0f, 0.8f );      // blue:   interior joint markers
	const Vector rootColor( 0.8f, 0.0f, 0.0f );       // red:    root-bone marker
	const float jointRadius = 1.5f;
	const float rootRadius = 2.5f;

	Vector origin, parentOrigin;
	for( int i = 0; i < m_pStudioHeader->numbones; i++ )
	{
		m_pModelInstance->m_pbones[i].GetOrigin( origin );

		if( pbones[i].parent >= 0 )
		{
			m_pModelInstance->m_pbones[pbones[i].parent].GetOrigin( parentOrigin );
			pVisualizer->DrawVector( parentOrigin, origin - parentOrigin, limbColor, std::nullopt, true );

			if( pbones[pbones[i].parent].parent != -1 )
				pVisualizer->DrawSphere( parentOrigin, jointRadius, jointColor, std::nullopt, true );
			pVisualizer->DrawSphere( origin, jointRadius, jointColor, std::nullopt, true );
		}
		else
		{
			pVisualizer->DrawSphere( origin, rootRadius, rootColor, std::nullopt, true );
		}
	}
}

/*
===============
StudioDrawHulls

===============
*/
void CStudioModelRenderer :: StudioDrawHulls( int iHitbox )
{
	const float alpha = (r_drawentities->value == 4) ? 0.5f : 1.0f;

	// setup bone lighting
	for( int i = 0; i < m_pStudioHeader->numbones; i++ )
		m_bonelightvecs[i] = m_pModelInstance->m_pbones[i].VectorIRotate( -m_pModelInstance->light.normal );

	IDebugVisualizer *pVisualizer = Renderer_GetClientAPI().GetDebugVisualizer();

	for( int i = 0; i < m_pStudioHeader->numhitboxes; i++ )
	{
		mstudiobbox_t *pbbox = (mstudiobbox_t *)((byte *)m_pStudioHeader + m_pStudioHeader->hitboxindex);
		if( iHitbox >= 0 && iHitbox != i )
			continue;

		std::array<Vector, 8> corners;
		for( int k = 0; k < 8; k++ )
		{
			vec3_t tmp;
			tmp[0] = (k & 1) ? pbbox[i].bbmin[0] : pbbox[i].bbmax[0];
			tmp[1] = (k & 2) ? pbbox[i].bbmin[1] : pbbox[i].bbmax[1];
			tmp[2] = (k & 4) ? pbbox[i].bbmin[2] : pbbox[i].bbmax[2];
			corners[k] = m_pModelInstance->m_pbones[pbbox[i].bone].VectorTransform( tmp );
		}

		const int colorIdx = pbbox[i].group % ARRAYSIZE( g_hullcolor );
		const Vector baseColor( g_hullcolor[colorIdx][0], g_hullcolor[colorIdx][1], g_hullcolor[colorIdx][2] );

		std::array<Vector, 6> faceColors;
		for( int j = 0; j < 6; j++ )
		{
			vec3_t normal = { 0.f, 0.f, 0.f };
			normal[j % 3] = (j < 3) ? 1.0f : -1.0f;
			float lv;
			StudioLighting( &lv, pbbox[i].bone, 0, normal );
			faceColors[j] = baseColor * Q_max( lv, tr.ambientFactor );
		}

		pVisualizer->DrawFilledBox( corners, faceColors, alpha, std::nullopt, true );
	}
}

/*
===============
StudioDrawAbsBBox

===============
*/
void CStudioModelRenderer :: StudioDrawAbsBBox( void )
{
	// looks ugly, skip
	if( RI->currententity == GET_VIEWMODEL( ))
		return;

	std::array<Vector, 8> corners;
	for( int i = 0; i < 8; i++ )
	{
		corners[i].x = (i & 1) ? m_pModelInstance->absmin[0] : m_pModelInstance->absmax[0];
		corners[i].y = (i & 2) ? m_pModelInstance->absmin[1] : m_pModelInstance->absmax[1];
		corners[i].z = (i & 4) ? m_pModelInstance->absmin[2] : m_pModelInstance->absmax[2];
	}

	const Vector baseColor( 0.5f, 0.5f, 1.0f );
	std::array<Vector, 6> faceColors;
	for( int j = 0; j < 6; j++ )
	{
		vec3_t normal = { 0.f, 0.f, 0.f };
		normal[j % 3] = (j < 3) ? 1.0f : -1.0f;
		float lv;
		StudioLighting( &lv, -1, 0, normal );
		faceColors[j] = baseColor * Q_max( lv, tr.ambientFactor );
	}

	Renderer_GetClientAPI().GetDebugVisualizer()->DrawFilledBox( corners, faceColors, 0.5f, std::nullopt, true, IDebugVisualizer::BlendMode::Additive );
}

void CStudioModelRenderer :: StudioDrawAttachments( bool bCustomFov )
{
	IDebugVisualizer *pVisualizer = Renderer_GetClientAPI().GetDebugVisualizer();
	const Vector axisColor( 1.0f, 0.0f, 0.0f );    // red: attachment axes
	const Vector originColor( 0.0f, 1.0f, 0.0f );  // green: attachment origin marker
	const float originRadius = 2.5f;

	for( int i = 0; i < m_pStudioHeader->numattachments; i++ )
	{
		mstudioattachment_t *pattachments = (mstudioattachment_t *) ((byte *)m_pStudioHeader + m_pStudioHeader->attachmentindex);
		Vector v[4];

		v[0] = m_pModelInstance->m_pbones[pattachments[i].bone].VectorTransform( pattachments[i].org );
		v[1] = m_pModelInstance->m_pbones[pattachments[i].bone].VectorTransform( g_vecZero );
		v[2] = m_pModelInstance->m_pbones[pattachments[i].bone].VectorTransform( g_vecZero );
		v[3] = m_pModelInstance->m_pbones[pattachments[i].bone].VectorTransform( g_vecZero );

		for( int j = 0; j < 4 && bCustomFov; j++ )
			StudioFormatAttachment( v[j] );

		pVisualizer->DrawVector( v[0], v[1] - v[0], axisColor, std::nullopt, false );
		pVisualizer->DrawVector( v[0], v[2] - v[0], axisColor, std::nullopt, false );
		pVisualizer->DrawVector( v[0], v[3] - v[0], axisColor, std::nullopt, false );
		pVisualizer->DrawSphere( v[0], originRadius, originColor, std::nullopt, false );
	}
}

void CStudioModelRenderer::StudioDrawBodyPartsBBox()
{
	mbodypart_t *bodyparts;

	// looks ugly, skip
	if( RI->currententity == GET_VIEWMODEL( ))
		return;

	if (m_pModelInstance->m_FlCache != NULL)
		bodyparts = &m_pModelInstance->m_FlCache->bodyparts.front();
	else if (m_pModelInstance->m_VlCache != NULL)
		bodyparts = &m_pModelInstance->m_VlCache->bodyparts.front();
	else
		bodyparts = &RI->currentmodel->studiocache->bodyparts.front();

	if (!bodyparts) {
		HOST_ERROR("%s missed cache\n", RI->currententity->model->name);
		return;
	}

	for (int i = 0; i < m_pStudioHeader->numbodyparts; ++i)
	{
		mbodypart_t* pBodyPart = &bodyparts[i];
		int index = RI->currententity->curstate.body / pBodyPart->base;
		index = index % pBodyPart->models.size();

		msubmodel_t* pSubModel = pBodyPart->models[index];
		if (!pSubModel) 
			continue; // blank submodel, just ignore

		for (int j = 0; j < pSubModel->meshes.size(); j++)
		{
			vbomesh_t *mesh = &pSubModel->meshes[j];
			CBoundingBox meshBounds = StudioGetMeshBounds(m_pModelInstance, mesh);
			Renderer_GetClientAPI().GetDebugVisualizer()->DrawAABB(
				meshBounds.GetMins(), meshBounds.GetMaxs(),
				Vector(0.2f, 1.0f, 0.2f), std::nullopt, true);
		}
	}
}

void CStudioModelRenderer :: StudioDrawDebug( cl_entity_t *e )
{
	matrix4x4 projMatrix, worldViewProjMatrix;
	bool bCustomFov = false;

	// don't reflect this entity in mirrors
	if( e->curstate.effects & EF_NOREFLECT && FBitSet( RI->params, RP_MIRRORVIEW ))
		return;

	// draw only in mirrors
	if( e->curstate.effects & EF_REFLECTONLY && !FBitSet( RI->params, RP_MIRRORVIEW ))
		return;

	// ignore in thirdperson, camera view or client is died
	if (e == GET_VIEWMODEL())
	{
		if( FBitSet( RI->params, RP_THIRDPERSON ) || Renderer_GetClientAPI().IsDead() || !UTIL_IsLocal( RI->view.entity ))
			return;

		if( !RP_NORMALPASS( ))
			return;

		bCustomFov = ComputeCustomFov( projMatrix, worldViewProjMatrix );
	}

	if( !StudioSetEntity( e ))
		return;

	GL_Blend( GL_FALSE );
	GL_AlphaTest( GL_FALSE );
	GL_BindShader( NULL );

	switch( (int)r_drawentities->value )
	{
	case 2:
		StudioDrawBones();
		break;
	case 3:
		StudioDrawHulls();
		break;
	case 4:
		gEngfuncs.pTriAPI->RenderMode( kRenderTransAdd );
		StudioDrawHulls ();
		gEngfuncs.pTriAPI->RenderMode( kRenderNormal );
		break;
	case 5:
		StudioDrawAbsBBox();
		break;
	case 6:
		StudioDrawAttachments( bCustomFov );
		break;
	case 7:
		StudioDrawBodyPartsBBox();
		break;
	}

	if( bCustomFov ) RestoreNormalFov( projMatrix, worldViewProjMatrix );
}
