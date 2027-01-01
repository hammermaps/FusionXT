/*
gl_studio_draw.cpp - rendering studio models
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

#include "gl_texture_stream.h"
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
=================
SortSolidMeshes

sort by shaders to reduce state switches, then keep the meshes of a model together:
between them only what belongs to the material has to be set
=================
*/
int CStudioModelRenderer :: SortSolidMeshes( const CSolidEntry *a, const CSolidEntry *b )
{
	if( a->m_hProgram > b->m_hProgram )
		return -1;
	if( a->m_hProgram < b->m_hProgram )
		return 1;

	if( a->m_pParentEntity != b->m_pParentEntity )
		return a->m_pParentEntity < b->m_pParentEntity ? -1 : 1;
	if( a->m_pRenderModel != b->m_pRenderModel )
		return a->m_pRenderModel < b->m_pRenderModel ? -1 : 1;
	// meshes of one texture follow each other
	if( a->m_pMesh->skinref != b->m_pMesh->skinref )
		return a->m_pMesh->skinref < b->m_pMesh->skinref ? -1 : 1;

	return 0;
}

// the uniforms which differ between the materials of one model
static bool UniformOfMaterial( uniformType_t type )
{
	switch( type )
	{
	case UT_COLORMAP:
	case UT_NORMALMAP:
	case UT_GLOSSMAP:
	case UT_DETAILMAP:
	case UT_DETAILSCALE:
	case UT_GLOWMAP:
	case UT_HEIGHTMAP:
	case UT_RELIEFPARAMS:
	case UT_RENDERCOLOR:
	case UT_SMOOTHNESS:
	case UT_GLOSSCUT:
	case UT_REFRACTSCALE:
	case UT_REFLECTSCALE:
	case UT_ABERRATIONSCALE:
	case UT_SWAYHEIGHT:
		return true;
	default:
		return false;
	}
}

/*
================
StudioExtractBbox

Extract bbox from current sequence
================
*/
int CStudioModelRenderer :: StudioExtractBbox( studiohdr_t *phdr, int sequence, Vector &mins, Vector &maxs )
{
	if( !phdr || sequence < 0 || sequence >= phdr->numseq )
		return 0;

	mstudioseqdesc_t *pseqdesc = (mstudioseqdesc_t *)((byte *)phdr + phdr->seqindex) + sequence;
	mins = pseqdesc->bbmin;
	maxs = pseqdesc->bbmax;

	return 1;
}

/*
================
StudioGetBounds

Get bounds for a current sequence
================
*/
int CStudioModelRenderer :: StudioGetBounds( cl_entity_t *e, Vector bounds[2] )
{
	if( !e || e->modelhandle == INVALID_HANDLE )
		return 0;

	ModelInstance_t *inst = &m_ModelInstances[e->modelhandle];
	bounds[0] = inst->absmin;
	bounds[1] = inst->absmax;

	return 1;
}

/*
================
StudioGetBounds

Get bounds for a given mesh
================
*/
int CStudioModelRenderer :: StudioGetBounds( CSolidEntry *entry, Vector bounds[2] )
{
	if( !entry || entry->m_bDrawType != DRAWTYPE_MESH )
		return 0;

	if( !entry->m_pParentEntity || entry->m_pParentEntity->modelhandle == INVALID_HANDLE )
		return 0;

	vbomesh_t *vbo = entry->m_pMesh;

	if( !vbo || vbo->parentbone == 0xFF )
		return 0;

	ModelInstance_t *inst = &m_ModelInstances[entry->m_pParentEntity->modelhandle];
	CBoundingBox meshBounds = StudioGetMeshBounds(inst, vbo);
	bounds[0] = meshBounds.GetMins();
	bounds[1] = meshBounds.GetMaxs();
	return 1;
}

int CStudioModelRenderer::StudioGetBounds( CSolidEntry *entry, CBoundingBox &bounds )
{
	if( !entry || entry->m_bDrawType != DRAWTYPE_MESH )
		return 0;

	if( !entry->m_pParentEntity || entry->m_pParentEntity->modelhandle == INVALID_HANDLE )
		return 0;

	vbomesh_t *vbo = entry->m_pMesh;

	if( !vbo || vbo->parentbone == 0xFF )
		return 0;

	ModelInstance_t *inst = &m_ModelInstances[entry->m_pParentEntity->modelhandle];
	CBoundingBox meshBounds = StudioGetMeshBounds(inst, vbo);
	bounds = meshBounds;
	return 1;
}

/*
================
StudioGetBounds

Get world-space bounds for a given mesh, accounting all contained bones
================
*/
CBoundingBox CStudioModelRenderer::StudioGetMeshBounds(ModelInstance_t *inst, const vbomesh_t *mesh)
{
	Vector mins, maxs;
	bool boneWeighting = inst->m_pModel->poseToBone != nullptr;
	const mposetobone_t	*m = inst->m_pModel->poseToBone;

	ClearBounds(mins, maxs);
	for (const auto &[boneIndex, bound] : mesh->boneBounds) 
	{
		vec3_t worldSpaceMins, worldSpaceMaxs;
		matrix3x4 out = inst->m_pbones[boneIndex];
		if (boneWeighting) {
			out.ConcatTransforms(m->posetobone[boneIndex]);
		}
		TransformAABB(out, bound.GetMins(), bound.GetMaxs(), worldSpaceMins, worldSpaceMaxs);
		AddPointToBounds(worldSpaceMins, mins, maxs);
		AddPointToBounds(worldSpaceMaxs, mins, maxs);
	}
	ExpandBounds(mins, maxs, 0.5f); // create sentinel border for refractions
	return CBoundingBox(mins, maxs);
}

/*
================
UpdateLatchedVars

lerp custom values
================
*/
void CStudioModelRenderer :: UpdateLatchedVars( cl_entity_t *e, qboolean reset )
{
	if( !g_fRenderInitialized ) return;

	if( !StudioSetEntity( e )) return;

	// store old values to right lerping from
	m_pModelInstance->m_oldposeparams[0] = e->prevstate.vuser1[0];
	m_pModelInstance->m_oldposeparams[1] = e->prevstate.vuser1[1];
	m_pModelInstance->m_oldposeparams[2] = e->prevstate.vuser1[2];

	m_pModelInstance->m_oldposeparams[3] = e->prevstate.vuser2[0];
	m_pModelInstance->m_oldposeparams[4] = e->prevstate.vuser2[1];
	m_pModelInstance->m_oldposeparams[5] = e->prevstate.vuser2[2];

	m_pModelInstance->m_oldposeparams[6] = e->prevstate.vuser3[0];
	m_pModelInstance->m_oldposeparams[7] = e->prevstate.vuser3[1];
	m_pModelInstance->m_oldposeparams[8] = e->prevstate.vuser3[2];

	m_pModelInstance->m_oldposeparams[ 9] = e->prevstate.vuser4[0];
	m_pModelInstance->m_oldposeparams[10] = e->prevstate.vuser4[1];
	m_pModelInstance->m_oldposeparams[11] = e->prevstate.vuser4[2];
}

/*
================
StudioComputeBBox

Compute a full bounding box for current sequence
================
*/
int CStudioModelRenderer :: StudioComputeBBox( void )
{
	Vector p1, p2, scale = Vector( 1.0f, 1.0f, 1.0f );
	int sequence = RI->currententity->curstate.sequence;
	Vector origin, mins, maxs;

	if( FBitSet( m_pModelInstance->info_flags, MF_STATIC_BOUNDS ))
		return true; // bounds already computed

	if( !StudioExtractBbox( m_pStudioHeader, sequence, mins, maxs ))
		return false;

	if (m_pModelInstance->m_bExternalBones)
	{
		mins = RI->currententity->curstate.mins;
		maxs = RI->currententity->curstate.maxs;
	}

	// FIXME: some problems in studiomdl compiler?
	if( BoundsIsCleared( mins, maxs ) || BoundsIsNull( mins, maxs ))
	{
		mstudioseqdesc_t *pseqdesc = (mstudioseqdesc_t *)((byte *)m_pStudioHeader + m_pStudioHeader->seqindex) + sequence;
		ALERT( at_aiconsole, "%s: sequence: %s has invalid bbox\n", RI->currentmodel->name, pseqdesc->label );
		// some seqeunces can have invalid bbox size, so we need to start from default size
		AddPointToBounds( RI->currentmodel->mins, mins, maxs );
		AddPointToBounds( RI->currentmodel->maxs, mins, maxs );
	}

	// prevent to compute env_static bounds every frame
	if( FBitSet( RI->currententity->curstate.iuser1, CF_STATIC_ENTITY ) )
		SetBits( m_pModelInstance->info_flags, MF_STATIC_BOUNDS );

	if( FBitSet( RI->currententity->curstate.iuser1, CF_STATIC_ENTITY ))
	{
		if( RI->currententity->curstate.startpos != g_vecZero )
			scale = RI->currententity->curstate.startpos;
	}
	else if( RI->currententity->curstate.scale > 0.0f && RI->currententity->curstate.scale <= 16.0f )
	{
		// apply studiomodel scale (clamp scale to prevent too big sizes on some HL maps)
		scale = Vector( RI->currententity->curstate.scale );
	}

	Vector angles = StudioGetAngles();

	// don't rotate player model, only aim
	if( RI->currententity->player ) 
		angles[PITCH] = 0;

	origin = StudioGetOrigin();

	matrix3x4 transform = matrix3x4( g_vecZero, angles, scale );

	// rotate and scale bbox for env_static
	TransformAABB( transform, mins, maxs, mins, maxs );

	// compute abs box
	m_pModelInstance->absmin = mins + origin;
	m_pModelInstance->absmax = maxs + origin;
	m_pModelInstance->radius = RadiusFromBounds( mins, maxs );
	m_pModelInstance->origin = origin;

	return true;
}

/*
====================
AddBlendSequence

multiple blends
====================
*/
void CStudioModelRenderer :: AddBlendSequence( int oldseq, int newseq, float prevframe, bool gaitseq )
{
	mstudioseqdesc_t *poldseqdesc = (mstudioseqdesc_t *)((byte *)m_pStudioHeader + m_pStudioHeader->seqindex) + oldseq;
	mstudioseqdesc_t *pnewseqdesc = (mstudioseqdesc_t *)((byte *)m_pStudioHeader + m_pStudioHeader->seqindex) + newseq;

	// the bone setup may still be on another model, its sequences are not ours
	m_boneSetup.SetStudioPointers( m_pStudioHeader, m_pModelInstance->m_poseparameter );

	// sequence has changed, hold the previous sequence info
	if( oldseq != newseq && oldseq >= 0 && oldseq < m_pStudioHeader->numseq && !FBitSet( pnewseqdesc->flags, STUDIO_SNAP ))
	{
		mstudioblendseq_t	*pseqblending;

		// move current sequence into circular buffer
		m_pModelInstance->m_current_seqblend = (m_pModelInstance->m_current_seqblend + 1) & MASK_SEQBLENDS;

		pseqblending = &m_pModelInstance->m_seqblend[m_pModelInstance->m_current_seqblend];

		pseqblending->blendtime = tr.time;
		pseqblending->sequence = oldseq;
		pseqblending->cycle = prevframe / m_boneSetup.LocalMaxFrame( oldseq );
		pseqblending->gaitseq = gaitseq;
		pseqblending->fadeout = Q_min( poldseqdesc->fadeouttime / 100.0f, pnewseqdesc->fadeintime / 100.0f );
		if( pseqblending->fadeout <= 0.0f )
			pseqblending->fadeout = 0.2f; // force to default
	}
}

/*
====================
CalcStairSmoothValue

smoothing stepsize height
====================
*/
float CStudioModelRenderer :: CalcStairSmoothValue( float oldz, float newz, float smoothtime, float smoothvalue )
{
	if( oldz < newz )
		return bound( newz - tr.movevars->stepsize, oldz + smoothtime * smoothvalue, newz );
	if( oldz > newz )
		return bound( newz, oldz - smoothtime * smoothvalue, newz + tr.movevars->stepsize );
	return 0.0f;
}

/*
====================
StudioCheckLOD

check special bodygroup
====================
*/
int CStudioModelRenderer :: StudioCheckLOD( void )
{
	mstudiobodyparts_t    *m_pBodyPart;
    
	for( int i = 0; i < m_pStudioHeader->numbodyparts; i++ )
	{
		m_pBodyPart = (mstudiobodyparts_t *)((byte *)m_pStudioHeader + m_pStudioHeader->bodypartindex) + i;
        
		if( !Q_stricmp( m_pBodyPart->name, "studioLOD" ))
			return m_pBodyPart->nummodels;
	}

	return 0; // no lod-levels for this model
}

const Vector CStudioModelRenderer::StudioGetOrigin()
{
	return RI->currententity->origin;
}

const Vector CStudioModelRenderer::StudioGetAngles()
{
	return RI->currententity->angles;
}

/*
====================
StudioSetUpTransform

====================
*/
void CStudioModelRenderer :: StudioSetUpTransform( void )
{
	cl_entity_t	*e = RI->currententity;
	bool		disable_smooth = false;
	float		step, smoothtime;
	int		numLods;

	if( !m_fShootDecal && RI->currententity->curstate.renderfx != kRenderFxDeadPlayer )
	{
		if (m_iDrawModelType == DRAWSTUDIO_RUNEVENTS)
			e = gEngfuncs.GetLocalPlayer();

		// calculate how much time has passed since the last V_CalcRefdef
		smoothtime = bound( 0.0f, tr.time - m_pModelInstance->lerp.stairtime, 0.1f );
		m_pModelInstance->lerp.stairtime = tr.time;

		if( e->curstate.onground == -1 || FBitSet( e->curstate.effects, EF_NOINTERP ))
			disable_smooth = true;

		if( e->curstate.movetype != MOVETYPE_STEP && e->curstate.movetype != MOVETYPE_WALK )
			disable_smooth = true;

		if( !FBitSet( m_pModelInstance->info_flags, MF_INIT_SMOOTHSTAIRS ))
		{
			SetBits( m_pModelInstance->info_flags, MF_INIT_SMOOTHSTAIRS );
			disable_smooth = true;
		}

		if( disable_smooth )
		{
			m_pModelInstance->lerp.stairoldz = e->origin[2];
		}
		else
		{
			step = CalcStairSmoothValue( m_pModelInstance->lerp.stairoldz, e->origin[2], smoothtime, STAIR_INTERP_TIME );
			if( step ) m_pModelInstance->lerp.stairoldz = e->origin[2] = step;
		}
		e = RI->currententity;
	}

	Vector origin = StudioGetOrigin();
	Vector angles = StudioGetAngles();
	Vector scale = Vector( 1.0f, 1.0f, 1.0f );

	// apply lodnum to model
	if(( numLods = StudioCheckLOD( )) != 0 )
	{
		float  radius = Q_max( m_pModelInstance->radius, 1.0f ); // to avoid division by zero
#if 1
		float screenSize = ComputePixelWidthOfSphere( origin, 0.5f );
		float lodMetric = screenSize != 0.0f ? (100.0f / screenSize) : 0.0f;
		int lodnum = (int)( lodMetric / radius * 2.0f );
#else
		float lodDist = (origin - RI->view.origin).Length() * RI->view.lodScale;
		int lodnum = (int)( lodDist / radius );
		if( CVAR_TO_BOOL( m_pCvarLodScale ))
			lodnum /= (int)fabs( m_pCvarLodScale->value );
#endif
		if( CVAR_TO_BOOL( m_pCvarLodBias ))
			lodnum += (int)fabs( m_pCvarLodBias->value );

		// set derived LOD
		e->curstate.body = Q_min( lodnum, numLods - 1 );
	}

	if( e->curstate.renderfx != kRenderFxDeadPlayer )
	{
		int	gaitsequence = 0;

		// don't rotate clients, only aim
		if( e->player ) angles[PITCH] = 0.0f;

		if( e->curstate.gaitsequence != m_pModelInstance->lerp.gaitsequence )
		{
			AddBlendSequence( m_pModelInstance->lerp.gaitsequence, e->curstate.gaitsequence, m_pModelInstance->lerp.gaitframe, true );
			m_pModelInstance->lerp.gaitsequence = e->curstate.gaitsequence;
		}
	}

	if( FBitSet( RI->currententity->curstate.effects, EF_NOINTERP ) || ( tr.realframecount - m_pModelInstance->cached_frame ) > 1 )
	{
		m_pModelInstance->lerp.sequence = RI->currententity->curstate.sequence;
	}
	else if( RI->currententity->curstate.sequence != m_pModelInstance->lerp.sequence )
	{
		AddBlendSequence( m_pModelInstance->lerp.sequence, RI->currententity->curstate.sequence, m_pModelInstance->lerp.frame );
		m_pModelInstance->lerp.sequence = RI->currententity->curstate.sequence;
	}

	// store prevseqblending manually, engine doesn't it
	e->latched.prevseqblending[0] = e->curstate.blending[0];
	e->latched.prevseqblending[1] = e->curstate.blending[1];

	// don't blend sequences for a dead player or a viewmodel, faceprotect
	if( m_iDrawModelType > DRAWSTUDIO_NORMAL || RI->currententity->curstate.renderfx == kRenderFxDeadPlayer )
		memset( &m_pModelInstance->m_seqblend, 0, sizeof( m_pModelInstance->m_seqblend ));

	if( RI->currententity->curstate.iuser1 & CF_STATIC_ENTITY )
	{
		if( RI->currententity->curstate.startpos != g_vecZero )
			scale = RI->currententity->curstate.startpos;
	}
	else if( RI->currententity->curstate.scale > 0.0f && RI->currententity->curstate.scale <= 16.0f )
	{
		// apply studiomodel scale (clamp scale to prevent too big sizes on some HL maps)
		scale = Vector( RI->currententity->curstate.scale, RI->currententity->curstate.scale, RI->currententity->curstate.scale );
	}

	// build the rotation matrix
	m_pModelInstance->m_protationmatrix = matrix3x4( origin, angles, scale );

	if( RI->currententity == GET_VIEWMODEL() && IsViewModelMirrored())
	{
		// inverse the right vector
		m_pModelInstance->m_protationmatrix.SetRight( -m_pModelInstance->m_protationmatrix.GetRight() );
	}

	StudioFxTransform( e, m_pModelInstance->m_protationmatrix );
}

/*
====================
StudioEstimateFrame

====================
*/
float CStudioModelRenderer :: StudioEstimateFrame( mstudioseqdesc_t *pseqdesc )
{
	int numframes = m_boneSetup.LocalMaxFrame( RI->currententity->curstate.sequence );
	double fps = m_boneSetup.LocalFPS( RI->currententity->curstate.sequence );
	double dfdt = 0, f = 0;

	if( !m_fShootDecal && tr.time >= RI->currententity->curstate.animtime )
		dfdt = (tr.time - RI->currententity->curstate.animtime) * RI->currententity->curstate.framerate * fps;

	if( numframes > 1 )
		f = (RI->currententity->curstate.frame * numframes) / 256.0;

	f += dfdt;

	if( pseqdesc->flags & STUDIO_LOOPING ) 
	{
		if( numframes > 1 )
		{
			f -= (int)(f / numframes) * numframes;
		}

		if( f < 0.0 ) 
		{
			f += numframes;
		}
	}
	else 
	{
		if( f >= numframes ) 
		{
			f = numframes;
		}

		if( f < 0.0 ) 
		{
			f = 0.0;
		}
	}

	return f;
}

/*
====================
StudioEstimateFrame

====================
*/
float CStudioModelRenderer :: StudioEstimateGaitFrame( mstudioseqdesc_t *pseqdesc )
{
	double f;
	cl_entity_t *e = RI->currententity;
	int numframes = m_boneSetup.LocalMaxFrame( e->curstate.gaitsequence );
	float t = StudioEstimateInterpolant();
	float currGaitFrame = e->curstate.fuser1;
	float &lastGaitFrame = m_pModelInstance->lerp.lastgaitframe;
	float &prevGaitFrame = m_pModelInstance->lerp.prevgaitframe;

	if (numframes > 1)
	{
		if (fabsf(currGaitFrame - lastGaitFrame) > 0.001) {
			prevGaitFrame = lastGaitFrame;
		}

		float normCurrFrame = currGaitFrame / (float)numframes;
		float normPrevFrame = prevGaitFrame / (float)numframes;
		f = LoopingLerp(t, normPrevFrame, normCurrFrame) * numframes;
		lastGaitFrame = currGaitFrame;
	}
	else {
		f = 0.0;
	}

	if( pseqdesc->flags & STUDIO_LOOPING ) 
	{
		if( numframes > 1 )
		{
			f -= (int)(f / numframes) * numframes;
		}

		if( f < 0.0 ) 
		{
			f += numframes;
		}
	}
	else 
	{
		if( f >= numframes - 1.001 ) 
		{
			f = numframes - 1.001;
		}

		if( f < 0.0 ) 
		{
			f = 0.0;
		}
	}

	return f;
}

/*
====================
StudioEstimateInterpolant

====================
*/
float CStudioModelRenderer :: StudioEstimateInterpolant()
{
	cl_entity_t *e = RI->currententity;
	double dadt = 1.0;
	const double interval = 0.1; // animtime update interval is always fixed and equals 0.1 sec

	if (!m_fShootDecal && (e->curstate.animtime >= e->latched.prevanimtime + 0.01f))
	{
		dadt = (tr.time - e->curstate.animtime) / interval;
		dadt = bound(0.0, dadt, 2.0); // allow value to be above 1.0 for extrapolation in case of update didn't came in time
	}
	return static_cast<float>(dadt);
}

/*
====================
StudioInterpolatePoseParams

====================
*/
void CStudioModelRenderer :: StudioInterpolatePoseParams( cl_entity_t *e, float dadt )
{
	if( !m_boneSetup.CountPoseParameters( ))
	{
		// interpolate blends
		m_pModelInstance->m_poseparameter[0] = (e->curstate.blending[0] * dadt + e->latched.prevblending[0] * (1.0f - dadt)) / 255.0f;
		m_pModelInstance->m_poseparameter[1] = (e->curstate.blending[1] * dadt + e->latched.prevblending[1] * (1.0f - dadt)) / 255.0f;
	}
	else
	{
		m_pModelInstance->m_poseparameter[0] = (e->curstate.vuser1[0] * dadt + m_pModelInstance->m_oldposeparams[0] * (1.0f - dadt));
		m_pModelInstance->m_poseparameter[1] = (e->curstate.vuser1[1] * dadt + m_pModelInstance->m_oldposeparams[1] * (1.0f - dadt));
		m_pModelInstance->m_poseparameter[2] = (e->curstate.vuser1[2] * dadt + m_pModelInstance->m_oldposeparams[2] * (1.0f - dadt));

		m_pModelInstance->m_poseparameter[3] = (e->curstate.vuser2[0] * dadt + m_pModelInstance->m_oldposeparams[3] * (1.0f - dadt));
		m_pModelInstance->m_poseparameter[4] = (e->curstate.vuser2[1] * dadt + m_pModelInstance->m_oldposeparams[4] * (1.0f - dadt));
		m_pModelInstance->m_poseparameter[5] = (e->curstate.vuser2[2] * dadt + m_pModelInstance->m_oldposeparams[5] * (1.0f - dadt));

		m_pModelInstance->m_poseparameter[6] = (e->curstate.vuser3[0] * dadt + m_pModelInstance->m_oldposeparams[6] * (1.0f - dadt));
		m_pModelInstance->m_poseparameter[7] = (e->curstate.vuser3[1] * dadt + m_pModelInstance->m_oldposeparams[7] * (1.0f - dadt));
		m_pModelInstance->m_poseparameter[8] = (e->curstate.vuser3[2] * dadt + m_pModelInstance->m_oldposeparams[8] * (1.0f - dadt));

		m_pModelInstance->m_poseparameter[ 9] = (e->curstate.vuser4[0] * dadt + m_pModelInstance->m_oldposeparams[ 9] * (1.0f - dadt));
		m_pModelInstance->m_poseparameter[10] = (e->curstate.vuser4[1] * dadt + m_pModelInstance->m_oldposeparams[10] * (1.0f - dadt));
		m_pModelInstance->m_poseparameter[11] = (e->curstate.vuser4[2] * dadt + m_pModelInstance->m_oldposeparams[11] * (1.0f - dadt));
	}

	// a model may take the movement of the mouth and the shape of the lips as pose parameters
	const int count = Q_min( m_boneSetup.CountPoseParameters( ), MAXSTUDIOPOSEPARAM );
	for( int i = 0; i < count; i++ )
	{
		const mstudioposeparamdesc_t *pose = m_boneSetup.pPoseParameter( i );
		if( !pose )
			break;

		if( !Q_stricmp( pose->name, "mouth_open" ))
			m_pModelInstance->m_poseparameter[i] = bound( 0.0f, e->mouth.mouthopen / 64.0f, 1.0f );
		else if( !Q_stricmp( pose->name, "mouth_wide" ))
			m_pModelInstance->m_poseparameter[i] = e->mouth.mouthwide / 255.0f;
		else if( !Q_stricmp( pose->name, "mouth_round" ))
			m_pModelInstance->m_poseparameter[i] = e->mouth.mouthround / 255.0f;
	}
}

/*
====================
StudioInterpolateControllers

====================
*/
void CStudioModelRenderer :: StudioInterpolateControllers( cl_entity_t *e, float dadt )
{
	mstudiobonecontroller_t *pbonecontroller = (mstudiobonecontroller_t *)((byte *)m_pStudioHeader + m_pStudioHeader->bonecontrollerindex);

	// interpolate controllers
	for( int j = 0; j < m_pStudioHeader->numbonecontrollers; j++ )
	{
		int i = pbonecontroller[j].index;
		float value;

		if( i <= 3 )
		{
			// check for 360% wrapping
			if( FBitSet( pbonecontroller[j].type, STUDIO_RLOOP ))
			{
				if( abs( e->curstate.controller[i] - e->latched.prevcontroller[i] ) > 128 )
				{
					int a = (e->curstate.controller[j] + 128) % 256;
					int b = (e->latched.prevcontroller[j] + 128) % 256;
					value = ((a * dadt) + (b * (1.0f - dadt)) - 128);
				}
				else 
				{
					value = ((e->curstate.controller[i] * dadt + (e->latched.prevcontroller[i]) * (1.0f - dadt)));
				}
			}
			else 
			{
				value = (e->curstate.controller[i] * dadt + e->latched.prevcontroller[i] * (1.0 - dadt));
			}
			m_pModelInstance->m_controller[i] = bound( 0, Q_rint( value ), 255 );
		}
	}
}

/*
====================
StudioGetAnim

====================
*/
mstudioanim_t *CStudioModelRenderer :: StudioGetAnim( model_t *pModel, mstudioseqdesc_t *pseqdesc )
{
	mstudioseqgroup_t *pseqgroup;
	cache_user_t *paSequences;

	pseqgroup = (mstudioseqgroup_t *)((byte *)m_pStudioHeader + m_pStudioHeader->seqgroupindex) + pseqdesc->seqgroup;

	if( pseqdesc->seqgroup == 0 )
		return (mstudioanim_t *)((byte *)m_pStudioHeader + pseqgroup->data + pseqdesc->animindex);

	paSequences = (cache_user_t *)pModel->submodels;

	if( paSequences == NULL )
	{
		paSequences = (cache_user_t *)IEngineStudio.Mem_Calloc( MAXSTUDIOGROUPS, sizeof( cache_user_t ));
		pModel->submodels = (dmodel_t *)paSequences;
	}

	// check for already loaded
	if( !IEngineStudio.Cache_Check(( struct cache_user_s *)&(paSequences[pseqdesc->seqgroup] )))
	{
		char filepath[128], modelpath[128], modelname[64];

		COM_FileBase( pModel->name, modelname );
		COM_ExtractFilePath( pModel->name, modelpath );

		// NOTE: here we build real sub-animation filename because stupid user may rename model without recompile
		Q_snprintf( filepath, sizeof( filepath ), "%s/%s%i%i.mdl", modelpath, modelname, pseqdesc->seqgroup / 10, pseqdesc->seqgroup % 10 );

		ALERT( at_console, "loading: %s\n", filepath );
		IEngineStudio.LoadCacheFile( filepath, (struct cache_user_s *)&paSequences[pseqdesc->seqgroup] );			
	}

	return (mstudioanim_t *)((byte *)paSequences[pseqdesc->seqgroup].data + pseqdesc->animindex);
}

/*
====================
Studio_FxTransform

====================
*/
void CStudioModelRenderer :: StudioFxTransform( cl_entity_t *ent, matrix3x4 &transform )
{
	switch( ent->curstate.renderfx )
	{
	case kRenderFxDistort:
	case kRenderFxHologram:
		if( RANDOM_LONG( 0, 49 ) == 0 )
		{
			// choose between x & z
			switch( RANDOM_LONG( 0, 1 ))
			{
			case 0:
				transform.SetForward( transform.GetForward() * RANDOM_FLOAT( 1.0f, 1.484f ));
				break; 
			case 1:
				transform.SetUp( transform.GetUp() * RANDOM_FLOAT( 1.0f, 1.484f ));
				break;
			}
		}
		else if( RANDOM_LONG( 0, 49 ) == 0 )
		{
			transform[3][RANDOM_LONG( 0, 2 )] += RANDOM_FLOAT( -10.0f, 10.0f );
		}
		break;
	case kRenderFxExplode:
		{
			float scale = 1.0f + ( tr.time - ent->curstate.animtime ) * 10.0f;
			if( scale > 2 ) scale = 2; // don't blow up more than 200%
			transform.SetRight( transform.GetRight() * scale );
		}
		break;
	}
}

/*
====================
StudioSetupModel

used only by decals code
====================
*/
int CStudioModelRenderer :: StudioSetupModel( int bodypart, mstudiomodel_t **ppsubmodel, msubmodel_t **ppvbomodel )
{
	mstudiobodyparts_t *pbodypart;
	mstudiomodel_t *psubmodel;
	mbodypart_t *pCachedParts;
	msubmodel_t *pvbomodel;
	int index;

	if( bodypart > m_pStudioHeader->numbodyparts )
		bodypart = 0;

	if( m_pModelInstance->m_VlCache != NULL )
		pCachedParts = &m_pModelInstance->m_VlCache->bodyparts[bodypart];
	else pCachedParts = &RI->currentmodel->studiocache->bodyparts[bodypart];
	pbodypart = (mstudiobodyparts_t *)((byte *)m_pStudioHeader + m_pStudioHeader->bodypartindex) + bodypart;

	index = RI->currententity->curstate.body / pbodypart->base;
	index = index % pbodypart->nummodels;

	psubmodel = (mstudiomodel_t *)((byte *)m_pStudioHeader + pbodypart->modelindex) + index;
	pvbomodel = pCachedParts->models[index];

	*ppsubmodel = psubmodel;
	*ppvbomodel = pvbomodel;

	return index;
}

/*
===============
StudioClientEvents

===============
*/
void CStudioModelRenderer :: StudioClientEvents( void )
{
	mstudioseqdesc_t	*pSeqDesc;
	mstudioevent_t	*pEvent;
	int iSeqNum = RI->currententity->curstate.sequence;

	// invalid sequence number, just ignore it
	if (iSeqNum < 0 || iSeqNum >= m_pStudioHeader->numseq)
		return;

	pSeqDesc = (mstudioseqdesc_t *)((byte *)m_pStudioHeader + m_pStudioHeader->seqindex) + iSeqNum;
	pEvent = (mstudioevent_t *)((byte *)m_pStudioHeader + pSeqDesc->eventindex);

	// no events for this animation or gamepaused
	if( pSeqDesc->numevents == 0 || tr.frametime == 0 )
		return;

	// don't playing events from thirdperson model
	if( RP_LOCALCLIENT( RI->currententity ) && !FBitSet( RI->params, RP_THIRDPERSON ))
		return;

	float frame = StudioEstimateFrame( pSeqDesc ); // get start offset
	float start = frame - RI->currententity->curstate.framerate * tr.frametime * pSeqDesc->fps;
	float end = frame;

	for( int i = 0; i < pSeqDesc->numevents; i++ )
	{
		// ignore all non-client-side events
		if( pEvent[i].event < EVENT_CLIENT )
			continue;

		if( (float)pEvent[i].frame > start && (float)pEvent[i].frame <= end )
			Renderer_GetClientAPI().StudioEvent( &pEvent[i], RI->currententity );
	}
}

/*
====================
StudioFormatAttachment

====================
*/
void CStudioModelRenderer :: StudioFormatAttachment( Vector &point )
{
	float worldx = tan( (float)RI->view.fov_x * M_PI / 360.0 );
	float viewx = tan( m_flViewmodelFov * M_PI / 360.0 );

	// BUGBUG: workaround
	if( viewx == 0.0f ) viewx = 1.0f;

	// aspect ratio cancels out, so only need one factor
	// the difference between the screen coordinates of the 2 systems is the ratio
	// of the coefficients of the projection matrices (tan (fov/2) is that coefficient)
	float factor = worldx / viewx;

	// get the coordinates in the viewer's space.
	Vector tmp = point - GetVieworg();
	Vector vTransformed;

	vTransformed.x = DotProduct( GetVLeft(), tmp );
	vTransformed.y = DotProduct( GetVUp(), tmp );
	vTransformed.z = DotProduct( GetVForward(), tmp );
	vTransformed.x *= factor;
	vTransformed.y *= factor;

	// Transform back to world space.
	Vector vOut = (GetVLeft() * vTransformed.x) + (GetVUp() * vTransformed.y) + (GetVForward() * vTransformed.z);
	point = GetVieworg() + vOut;
}

/*
===============
ChooseStudioProgram

Select the program for mesh (diffuse\bump\debug)
===============
*/
word CStudioModelRenderer :: ChooseStudioProgram( studiohdr_t *phdr, mstudiomaterial_t *mat, bool lightpass, bool hdrVertexStream )
{
	bool bone_weights = FBitSet( m_pStudioHeader->flags, STUDIO_HAS_BONEWEIGHTS ) != 0;
	int lightmode = LIGHTSTATIC_NONE;

	if( FBitSet( m_pModelInstance->info_flags, MF_SURFACE_LIGHTING ))
		lightmode = LIGHTSTATIC_SURFACE;
	else if( FBitSet( m_pModelInstance->info_flags, MF_VERTEX_LIGHTING ))
		lightmode = LIGHTSTATIC_VERTEX;

	if( FBitSet( RI->params, RP_SHADOWVIEW ))
		return ShaderSceneDepth( mat, bone_weights, phdr->numbones );

	if( lightpass )
	{
		return ShaderLightForward( RI->currentlight, mat, bone_weights, phdr->numbones );
	}
	else
	{
		return ShaderSceneForward( mat, lightmode, bone_weights, phdr->numbones, hdrVertexStream );
	}
}

/*
====================
AddMeshToDrawList

====================
*/
void CStudioModelRenderer :: AddMeshToDrawList( studiohdr_t *phdr, vbomesh_t *mesh, bool lightpass )
{
	// static entities allows to cull each part individually
	const bool skipCulling = CVAR_TO_BOOL(r_nocull);
	if( FBitSet( RI->currententity->curstate.iuser1, CF_STATIC_ENTITY ) )
	{
		CBoundingBox meshBounds = StudioGetMeshBounds(m_pModelInstance, mesh);
		if (!skipCulling)
		{
			if (!Mod_CheckBoxVisible(meshBounds.GetMins(), meshBounds.GetMaxs()))
				return; // occulded

			if (R_CullBox(meshBounds.GetMins(), meshBounds.GetMaxs()))
				return; // culled
		}
	}

	int m_skinnum = bound( 0, RI->currententity->curstate.skin, phdr->numskinfamilies - 1 );
	short *pskinref = (short *)((byte *)phdr + phdr->skinindex);
	if( m_skinnum != 0 && m_skinnum < phdr->numskinfamilies )
		pskinref += (m_skinnum * phdr->numskinref);

	mstudiomaterial_t *mat = NULL;
	bool cache_from_model = false;

	if( RI->currentmodel == IEngineStudio.GetModelByIndex( RI->currententity->curstate.weaponmodel ))
		cache_from_model = true;

	if( cache_from_model )
		mat = &RI->currentmodel->materials[pskinref[mesh->skinref]];
	else mat = &m_pModelInstance->materials[pskinref[mesh->skinref]]; // NOTE: use local copy for right cache shadernums

	bool flagAdditive = FBitSet(mat->flags, STUDIO_NF_ADDITIVE);
	bool flagMasked = FBitSet(mat->flags, STUDIO_NF_MASKED);
	bool texAlphaBlend = (flagAdditive || flagMasked) && FBitSet(mat->flags, STUDIO_NF_HAS_ALPHA);
	bool texAlphaToCoverage = FBitSet(mat->flags, STUDIO_NF_ALPHATOCOVERAGE);
	bool transparent = texAlphaBlend && !texAlphaToCoverage;
	bool solid = R_OpaqueEntity(RI->currententity) && !transparent ? true : false;

	if( !lightpass && !FBitSet( RI->params, RP_SHADOWVIEW ))
	{
		// one texture spans the larger part of a figure, which makes this finer than needed
		const TextureHandle textures[] = { mat->gl_diffuse_id, mat->gl_normalmap_id, mat->gl_specular_id,
			mat->gl_heightmap_id, mat->gl_glowmap_id };
		const Vector origin = RI->currententity->origin;
		TexStream_UseTextures( textures, int( ARRAYSIZE( textures )), 1.0f / 128.0f, origin - Vector( 32.0f, 32.0f, 32.0f ),
			origin + Vector( 32.0f, 32.0f, 64.0f ));
	}

	// goes into regular arrays
	if( FBitSet( RI->params, RP_SHADOWVIEW ))
	{
		if( FBitSet( mat->flags, STUDIO_NF_ADDITIVE ) && FBitSet( mat->flags, STUDIO_NF_HAS_ALPHA ))
			solid = true; // add alpha-glasses to shadowlist
		lightpass = false;
	}

	if( lightpass )
	{
		if( FBitSet( mat->flags, STUDIO_NF_FULLBRIGHT ))
			return; // can't light fullbrights

		if( RI->currentlight->type == LIGHT_DIRECTIONAL )
		{
			if( FBitSet( mat->flags, STUDIO_NF_NOSUNLIGHT ))
				return; // shader was failed to compile
		}
		else
		{
			if( FBitSet( mat->flags, STUDIO_NF_NODLIGHT ))
				return; // shader was failed to compile
		}
	}
	else
	{
		if( FBitSet( mat->flags, STUDIO_NF_NODRAW ))
			return; // shader was failed to compile
	}

	word hProgram = 0;

	if( !( hProgram = ChooseStudioProgram( phdr, mat, lightpass, mesh->hdrVao != 0 )))
		return; // failed to build shader, don't draw this surface
	glsl_program_t *shader = &glsl_programs[hProgram];

	if( lightpass )
	{
		CSolidEntry entry;
		entry.SetRenderMesh( mesh, hProgram );
		RI->frame.light_meshes.AddToTail( entry );
	}
	else if( solid )
	{
		CSolidEntry entry;
		entry.SetRenderMesh( mesh, hProgram );
		RI->frame.solid_meshes.AddToTail( entry );
	}
	else
	{
		CTransEntry entry;
		entry.SetRenderMesh(mesh, hProgram);
		if (mesh->parentbone != 0xFF)
		{
			CBoundingBox meshBounds = StudioGetMeshBounds(m_pModelInstance, mesh);
			if (ScreenCopyRequired(shader)) {
				entry.ComputeScissor(meshBounds.GetMins(), meshBounds.GetMaxs());
			}
			else {
				entry.ComputeViewDistance(meshBounds.GetMins(), meshBounds.GetMaxs());
			}
		}
		RI->frame.trans_list.AddToTail(entry);
	}
}

/*
====================
AddBodyPartToDrawList

====================
*/
void CStudioModelRenderer :: AddBodyPartToDrawList( studiohdr_t *phdr, mbodypart_t *bodyparts, int bodypart, bool lightpass )
{
	if( !bodyparts ) bodyparts = &RI->currentmodel->studiocache->bodyparts.front();
	if( !bodyparts ) HOST_ERROR( "%s missed cache\n", RI->currententity->model->name );

	bodypart = bound( 0, bodypart, phdr->numbodyparts );
	mbodypart_t *pBodyPart = &bodyparts[bodypart];
	int index = RI->currententity->curstate.body / pBodyPart->base;
	index = index % pBodyPart->models.size();

	msubmodel_t *pSubModel = pBodyPart->models[index];
	if( !pSubModel ) return; // blank submodel, just ignore

	for( int i = 0; i < pSubModel->meshes.size(); i++ )
		AddMeshToDrawList( phdr, &pSubModel->meshes[i], lightpass );
}

/*
=================
AddStudioModelToDrawList

do culling, compute bones, add meshes to list
=================
*/
void CStudioModelRenderer :: AddStudioModelToDrawList( cl_entity_t *e, bool update )
{
	ZoneScoped;
	if( !StudioSetEntity( e ))
		return;

	if( !StudioComputeBBox( ))
		return; // invalid sequence

	if( !Mod_CheckBoxVisible( m_pModelInstance->absmin, m_pModelInstance->absmax ))
	{
		r_stats.c_culled_entities++;
		return;
	}

	if( R_CullModel( RI->currententity, m_pModelInstance->absmin, m_pModelInstance->absmax ))
	{
		r_stats.c_culled_entities++;
		return; // culled
	}

	// no cache for local player in firstperson
	if( RP_LOCALCLIENT( RI->currententity ) && !FBitSet( RI->params, RP_THIRDPERSON ))
		m_pModelInstance->cached_frame = -1;

	bool has_boneweights = FBitSet(m_pStudioHeader->flags, STUDIO_HAS_BONEWEIGHTS) != 0;
	m_pModelInstance->visframe = tr.realframecount; // visible	

	if( m_pModelInstance->cached_frame != tr.realframecount )
	{
		StudioSetUpTransform( );

		if( RI->currententity->curstate.movetype == MOVETYPE_FOLLOW && RI->currententity->curstate.aiment > 0 )
		{
			cl_entity_t *parent = gEngfuncs.GetEntityByIndex( RI->currententity->curstate.aiment );
			if( parent != NULL && parent->modelhandle != INVALID_HANDLE )
			{
				ModelInstance_t *inst = &m_ModelInstances[parent->modelhandle];
				StudioMergeBones( m_pModelInstance->m_protationmatrix, m_pModelInstance->m_pbones, inst->m_pbones, RI->currentmodel, parent->model );

				mposetobone_t *m = m_pModelInstance->m_pModel->poseToBone;

				// convert bones into compacted GLSL array
				if (has_boneweights)
				{
					for( int i = 0; i < m_pStudioHeader->numbones; i++ )
					{
						matrix3x4 out = m_pModelInstance->m_pbones[i].ConcatTransforms( m->posetobone[i] );
						out.CopyToArray4x3( &m_pModelInstance->m_glstudiobones[i*3] );
						m_pModelInstance->m_studioquat[i] = out.GetQuaternion();
						m_pModelInstance->m_studiopos[i] = out.GetOrigin();
					}
				}
				else
				{
					for( int i = 0; i < m_pStudioHeader->numbones; i++ )
					{
						m_pModelInstance->m_pbones[i].CopyToArray4x3( &m_pModelInstance->m_glstudiobones[i*3] );
						m_pModelInstance->m_studioquat[i] = m_pModelInstance->m_pbones[i].GetQuaternion();
						m_pModelInstance->m_studiopos[i] = m_pModelInstance->m_pbones[i].GetOrigin();
					}
				}
			}
			else
			{
				ALERT( at_error, "FollowEntity: %i with model %s has missed parent!\n",
				RI->currententity->index, RI->currentmodel->name );
				return;
			}
		}
		else StudioSetupBones( );

		// calc attachments only once per frame
		StudioCalcAttachments( m_pModelInstance->m_pbones );
		StudioClientEvents( );

		if( RI->currententity->index > 0 )
		{
			// because RI->currententity may be not equal his index e.g. for viewmodel
			cl_entity_t *ent = GET_ENTITY( RI->currententity->index );
			memcpy( ent->attachment, RI->currententity->attachment, sizeof( Vector ) * 4 );
		}

		// grab the static lighting from world
		StudioStaticLight( RI->currententity, &m_pModelInstance->light );

		model_t *pweaponmodel = NULL;

		if( RI->currententity->curstate.weaponmodel )
			pweaponmodel = IEngineStudio.GetModelByIndex( RI->currententity->curstate.weaponmodel );

		if (pweaponmodel && RI->currentmodel)
		{
			m_pStudioHeader = (studiohdr_t *)IEngineStudio.Mod_Extradata( pweaponmodel );

			StudioMergeBones( m_pModelInstance->m_protationmatrix, m_pModelInstance->m_pwpnbones, m_pModelInstance->m_pbones, pweaponmodel, RI->currentmodel );

			mposetobone_t *m = pweaponmodel->poseToBone;

			// convert bones into compacted GLSL array
			if (has_boneweights)
			{
				for( int i = 0; i < m_pStudioHeader->numbones; i++ )
				{
					matrix3x4 out = m_pModelInstance->m_pwpnbones[i].ConcatTransforms( m->posetobone[i] );
					out.CopyToArray4x3( &m_pModelInstance->m_glweaponbones[i*3] );
					m_pModelInstance->m_weaponquat[i] = out.GetQuaternion();
					m_pModelInstance->m_weaponpos[i] = out.GetOrigin();
				}
			}
			else
			{
				for( int i = 0; i < m_pStudioHeader->numbones; i++ )
				{
					m_pModelInstance->m_pwpnbones[i].CopyToArray4x3( &m_pModelInstance->m_glweaponbones[i*3] );
					m_pModelInstance->m_weaponquat[i] = m_pModelInstance->m_pwpnbones[i].GetQuaternion();
					m_pModelInstance->m_weaponpos[i] = m_pModelInstance->m_pwpnbones[i].GetOrigin();
				}
			}

			m_pStudioHeader = (studiohdr_t *)IEngineStudio.Mod_Extradata( RI->currentmodel );
		}

		// add visible lights to vislight matrix
		R_MarkVisibleLights( m_pModelInstance->lights );

		// now this frame cached
		m_pModelInstance->cached_frame = tr.realframecount;
	}

	if(( m_iDrawModelType == DRAWSTUDIO_RUNEVENTS ) || r_drawentities->value == 2.0f )
		return;

	model_t *pweaponmodel = NULL;
	mbodypart_t *pbodyparts = NULL;

	if( update )
	{
		if( RI->currententity->curstate.weaponmodel )
			pweaponmodel = IEngineStudio.GetModelByIndex( RI->currententity->curstate.weaponmodel );
		m_pModelInstance = NULL;
		return;
	}

	// change shared model with instanced model for this entity (it has personal vertex light cache)
	if( m_pModelInstance->m_FlCache != NULL )
		pbodyparts = &m_pModelInstance->m_FlCache->bodyparts.front();
	else if( m_pModelInstance->m_VlCache != NULL )
		pbodyparts = &m_pModelInstance->m_VlCache->bodyparts.front();

	for( int i = 0 ; i < m_pStudioHeader->numbodyparts; i++ )
		AddBodyPartToDrawList( m_pStudioHeader, pbodyparts, i, ( RI->currentlight != NULL ));

	if( RI->currententity->curstate.weaponmodel )
		pweaponmodel = IEngineStudio.GetModelByIndex( RI->currententity->curstate.weaponmodel );

	if (pweaponmodel && RI->currentmodel)
	{
		RI->currentmodel = pweaponmodel;
		m_pStudioHeader = (studiohdr_t *)IEngineStudio.Mod_Extradata( RI->currentmodel );

		// add weaponmodel parts
		for( int i = 0 ; i < m_pStudioHeader->numbodyparts; i++ )
			AddBodyPartToDrawList( m_pStudioHeader, NULL, i, ( RI->currentlight != NULL ));
	}

	m_pModelInstance = NULL;
}

/*
=================
RunViewModelEvents

=================
*/
void CStudioModelRenderer :: RunViewModelEvents( void )
{
	if( !CVAR_TO_BOOL( m_pCvarDrawViewModel ))
		return;

	// ignore in thirdperson, camera view or client is died
	if( FBitSet( RI->params, RP_THIRDPERSON ) || Renderer_GetClientAPI().IsDead() || !UTIL_IsLocal( RI->view.entity ))
		return;

	if( !RP_NORMALPASS( )) return;

	if( !IEngineStudio.Mod_Extradata( GET_VIEWMODEL()->model ))
		return;

	RI->currententity = GET_VIEWMODEL();
	RI->currentmodel = RI->currententity->model;
	if( !RI->currentmodel ) return;

	RI->currententity->curstate.renderamt = R_ComputeFxBlend( RI->currententity );

	// tell the particle system about visibility
	RI->currententity->curstate.messagenum = Renderer_GetClientAPI().GetCurrentMessageNum();

	m_iDrawModelType = DRAWSTUDIO_RUNEVENTS;

	SET_CURRENT_ENTITY( RI->currententity );
	AddStudioModelToDrawList( RI->currententity );
	SET_CURRENT_ENTITY( NULL );

	m_iDrawModelType = DRAWSTUDIO_NORMAL;
	RI->currententity = NULL;
	RI->currentmodel = NULL;
}

bool CStudioModelRenderer :: ComputeCustomFov( matrix4x4 &projMatrix, matrix4x4 &worldViewProjMatrix )
{
	float flDesiredFOV = 90.0f;

	// bound FOV values
	if( m_pCvarViewmodelFov->value < 50 )
		gEngfuncs.Cvar_SetValue( "cl_viewmodel_fov", 50 );
	else if( m_pCvarViewmodelFov->value > 120 )
		gEngfuncs.Cvar_SetValue( "cl_viewmodel_fov", 120 );

	if (m_pCvarViewmodelZNear->value <= 0.0)
		m_pCvarViewmodelZNear->value = 4.0f;

	// Find the offset our current FOV is from the default value
	const float flFOVOffset = 90.0f - (float)RI->view.fov_x;
	const float viewmodelZNear = m_pCvarViewmodelZNear->value;

	switch( m_iDrawModelType )
	{
	case DRAWSTUDIO_VIEWMODEL:
		// Adjust the viewmodel's FOV to move with any FOV offsets on the viewer's end
		m_flViewmodelFov = flDesiredFOV = m_pCvarViewmodelFov->value - flFOVOffset;
		break;
	default:	// failed case, unchanged
		flDesiredFOV = RI->view.fov_x;
		break;
	}

	// calc local FOV
	int screenWidth, screenHeight;
	Renderer_GetClientAPI().GetScreenSize( &screenWidth, &screenHeight );
	float fov_x = flDesiredFOV;
	float fov_y = V_CalcFov( fov_x, screenWidth, screenHeight );

	if( fov_x != RI->view.fov_x )
	{
		projMatrix = RI->view.projectionMatrix;
		worldViewProjMatrix = RI->view.worldProjectionMatrix;
		R_SetupProjectionMatrix( fov_x, fov_y, RI->view.projectionMatrix, viewmodelZNear );
		RI->view.worldProjectionMatrix = RI->view.projectionMatrix.Concat( RI->view.worldMatrix );
		RI->view.worldProjectionMatrix.CopyToArray( RI->glstate.modelviewProjectionMatrix );
		RI->view.projectionMatrix.CopyToArray( RI->glstate.projectionMatrix );

		pglMatrixMode( GL_PROJECTION );
		pglLoadMatrixf( RI->glstate.projectionMatrix );
		GL_SyncViewMatrices();

		return true;
	}

	return false;
}

void CStudioModelRenderer :: RestoreNormalFov( matrix4x4 &projMatrix, matrix4x4 &worldViewProjMatrix )
{
	// restore original matrix
	RI->view.projectionMatrix = projMatrix;
	RI->view.worldProjectionMatrix = worldViewProjMatrix;
	RI->view.worldProjectionMatrix.CopyToArray( RI->glstate.modelviewProjectionMatrix );
	RI->view.projectionMatrix.CopyToArray( RI->glstate.projectionMatrix );

	pglMatrixMode( GL_PROJECTION );
	pglLoadMatrixf( RI->glstate.projectionMatrix );
		GL_SyncViewMatrices();
}

/*
=================
DrawViewModel

=================
*/
bool CStudioModelRenderer :: IsViewModelMirrored( void ) const
{
	return CVAR_TO_BOOL( m_pCvarHand ) != Renderer_GetClientAPI().IsViewModelMirrored();
}

void CStudioModelRenderer :: DrawViewModel( void )
{
	cl_entity_t	*view = GET_VIEWMODEL();

	if( !CVAR_TO_BOOL( m_pCvarDrawViewModel ))
		return;

	// ignore in thirdperson, camera view or client is died
	if( FBitSet( RI->params, RP_THIRDPERSON ) || Renderer_GetClientAPI().IsDead() || !UTIL_IsLocal( RI->view.entity ))
		return;

	if( !RP_NORMALPASS( ) )
		return;

	// tell the particle system about visibility
	view->curstate.messagenum = Renderer_GetClientAPI().GetCurrentMessageNum();

	// hack the depth range to prevent view model from poking into walls
	GL_DepthRange( gldepthmin, gldepthmin + 0.3f * ( gldepthmax - gldepthmin ));

	// backface culling for left-handed weapons
	if( IsViewModelMirrored( ))
		GL_FrontFace( !glState.frontFace );

	m_iDrawModelType = DRAWSTUDIO_VIEWMODEL;
	RI->frame.solid_meshes.RemoveAll();
	RI->frame.trans_list.RemoveAll();
	view->curstate.weaponmodel = 0;

	matrix4x4 projMatrix, worldViewProjMatrix;

	bool bCustom = ComputeCustomFov( projMatrix, worldViewProjMatrix );

	// prevent ugly blinking when weapon is changed
	view->model = MODEL_HANDLE( Renderer_GetClientAPI().GetViewModelIndex() );

	// copy viewhands modelindx into weaponmodel
	if( view->index > 0 )
	{
		cl_entity_t *ent = GET_ENTITY( view->index );
		view->curstate.weaponmodel = ent->curstate.iuser3;
	}

	// we can't draw head shield and viewmodel for once call
	// because water blur separates them
	AddStudioModelToDrawList( view );

	RenderSolidStudioList();
	R_RenderTransList();

	if( bCustom ) RestoreNormalFov( projMatrix, worldViewProjMatrix );

	// restore depth range
	GL_DepthRange( gldepthmin, gldepthmax );

	// backface culling for left-handed weapons
	if( IsViewModelMirrored( ))
		GL_FrontFace( !glState.frontFace );

	m_iDrawModelType = DRAWSTUDIO_NORMAL;
	GL_BindShader( NULL );
}

void CStudioModelRenderer :: DrawMeshFromBuffer( const vbomesh_t *mesh )
{
	const bool hdrVertex = RI->currentshader && FBitSet(RI->currentshader->status, SHADER_HDR_VERTEX_LIGHTING);
	pglBindVertexArray(hdrVertex && mesh->hdrVao ? mesh->hdrVao : mesh->vao);

	if( GL_Support( R_DRAW_RANGEELEMENTS_EXT ))
		pglDrawRangeElements( GL_TRIANGLES, 0, mesh->numVerts - 1, mesh->numElems, GL_UNSIGNED_INT, 0 );
	else pglDrawElements( GL_TRIANGLES, mesh->numElems, GL_UNSIGNED_INT, 0 );

	r_stats.c_total_tris += (mesh->numElems / 3);
	r_stats.num_flushes_total++;
}

void CStudioModelRenderer :: BuildMeshListForLight( CDynLight *pl, bool solid )
{
	Vector bounds[2];
	const bool skipCulling = CVAR_TO_BOOL(r_nocull);
	RI->frame.light_meshes.RemoveAll();

	if( solid )
	{
		// check solid meshes for light intersection
		for( int i = 0; i < RI->frame.solid_meshes.Count(); i++ )
		{
			CSolidEntry *entry = &RI->frame.solid_meshes[i];
			StudioGetBounds( entry, bounds );

			if( !skipCulling && pl->frustum.CullBoxFast( bounds[0], bounds[1] ))
				continue;	// no interaction

			// setup the global pointers
			if( !StudioSetEntity( entry ))
				continue;

			if( FBitSet( RI->currententity->curstate.effects, EF_FULLBRIGHT ))
				continue;

			AddMeshToDrawList( m_pStudioHeader, entry->m_pMesh, true );
		}
	}
	else
	{
		// check trans meshes for light intersection
		for( int i = 0; i < RI->frame.trans_list.Count(); i++ )
		{
			CTransEntry *entry = &RI->frame.trans_list[i];

			if( entry->m_bDrawType != DRAWTYPE_MESH )
				continue;

			StudioGetBounds( entry, bounds );
			if( !skipCulling && pl->frustum.CullBoxFast( bounds[0], bounds[1] ))
				continue;	// no interaction

			// setup the global pointers
			if( !StudioSetEntity( entry ))
				continue;

			if( FBitSet( RI->currententity->curstate.effects, EF_FULLBRIGHT ))
				continue;

			AddMeshToDrawList( m_pStudioHeader, entry->m_pMesh, true );
		}
	}
}

void CStudioModelRenderer :: DrawLightForMeshList( void )
{
	pglBlendFunc( GL_ONE, GL_ONE );

	// sorting list to reduce shader switches
	if( !CVAR_TO_BOOL( cv_nosort ))
		RI->frame.light_meshes.Sort( SortSolidMeshes );

	GL_AlphaFunc( GL_GEQUAL, 0.5f );
	RI->currententity = NULL;
	RI->currentmodel = NULL;
	m_pCurrentMaterial = NULL;

	for( int i = 0; i < RI->frame.light_meshes.Count(); i++ )
	{
		CSolidEntry *entry = &RI->frame.light_meshes[i];
		DrawSingleMesh(entry, ( i == 0 ), true);
	}

	GL_Cull( GL_FRONT );
}

void CStudioModelRenderer :: RenderDynLightList( bool solid )
{
	if( FBitSet( RI->params, RP_ENVVIEW|RP_SKYVIEW ))
		return;

	if( !FBitSet( RI->view.flags, RF_HASDYNLIGHTS ))
		return;

	if( R_FullBright( )) return;

	GL_DEBUG_SCOPE();
	GL_Blend( GL_TRUE );
	GL_AlphaTest( GL_FALSE );
	GL_DepthMask( GL_FALSE );

	static std::vector<light_group_t> groups;
	static light_list_t lit[MAX_LIGHT_GROUP], split[1 << MAX_LIGHT_GROUP];
	auto &meshes = RI->frame.light_meshes;

	R_CollectLightGroups( false, groups );
	for( const light_group_t &group : groups )
	{
		for( int i = 0; i < group.count; i++ )
		{
			R_BeginLightPass( group, BIT( i ));
			BuildMeshListForLight( group.lights[i], solid );
			if( group.count > 1 )
				lit[i].assign( meshes.Base(), meshes.Base() + meshes.Count( ));
			else if( meshes.Count( ))
				DrawLightForMeshList();
		}

		if( group.count == 1 )
			continue;

		if( solid )
			R_SplitLightLists( RI->frame.solid_meshes, lit, group.count, split );
		else R_SplitLightLists( RI->frame.trans_list, lit, group.count, split );

		for( int mask = 1; mask < ( 1 << group.count ); mask++ )
		{
			if( split[mask].empty( ))
				continue;

			R_BeginLightPass( group, mask );
			meshes.RemoveAll();
			for( CSolidEntry &entry : split[mask] )
			{
				entry.m_hProgram = R_LightGroupShader( entry.m_hProgram );
				if( entry.m_hProgram )
					meshes.AddToTail( entry );
			}
			DrawLightForMeshList();
		}
	}
	R_EndLightPass();

	GL_SelectTexture( glConfig.max_texture_units - 1 ); // force to cleanup all the units
	GL_CleanUpTextureUnits( 0 );
}

void CStudioModelRenderer :: DrawSingleMesh( CSolidEntry *entry, bool force, bool specialPass )
{
	bool	cache_has_changed = false;
	static int cached_lightmap = -1;
	Vector4D	lightstyles, lightdir;
	bool	weapon_model = false;
	float	r, g, b, a, *v;
	int	map;

	if( entry->m_bDrawType != DRAWTYPE_MESH )
		return;

	if( RI->currentmodel != entry->m_pRenderModel )
		cache_has_changed = true;

	if( RI->currententity != entry->m_pParentEntity )
		cache_has_changed = true;

	RI->currentmodel = entry->m_pRenderModel;
	cl_entity_t *e = RI->currententity = entry->m_pParentEntity;
	m_pStudioHeader = (studiohdr_t *)IEngineStudio.Mod_Extradata( RI->currentmodel );
	int m_skinnum = bound( 0, RI->currententity->curstate.skin, MAXSTUDIOSKINS - 1 );

	ASSERT( RI->currententity->modelhandle != INVALID_HANDLE );

	ModelInstance_t *inst = m_pModelInstance = &m_ModelInstances[e->modelhandle];
	int num_bones = Q_min( m_pStudioHeader->numbones, glConfig.max_skinning_bones );
	vbomesh_t *pMesh = entry->m_pMesh;
	mstudiomaterial_t *mat;

	// whether anything but the material has changed since the mesh before
	bool otherThanMaterial = force || cache_has_changed;

	if( pMesh->lightmapnum != cached_lightmap )
	{
		cached_lightmap = pMesh->lightmapnum;
		cache_has_changed = otherThanMaterial = true;
	}

	short *pskinref = (short *)((byte *)m_pStudioHeader + m_pStudioHeader->skinindex);
	if( m_skinnum != 0 && m_skinnum < m_pStudioHeader->numskinfamilies )
		pskinref += (m_skinnum * m_pStudioHeader->numskinref);

	if( entry->m_pRenderModel == IEngineStudio.GetModelByIndex( e->curstate.weaponmodel ))
		weapon_model = true;

	if (weapon_model)
		mat = &entry->m_pRenderModel->materials[pskinref[pMesh->skinref]];
	else 
		mat = &m_pModelInstance->materials[pskinref[pMesh->skinref]]; // NOTE: use local copy for right cache shadernums

	mstudiolight_t *light = &inst->light;

	if( mat != m_pCurrentMaterial )
		cache_has_changed = true;

	m_pCurrentMaterial = mat;
	bool texHasAlpha = FBitSet(mat->flags, STUDIO_NF_HAS_ALPHA);
	bool texFlagMasked = FBitSet(mat->flags, STUDIO_NF_MASKED);
	bool texAlphaToCoverage = FBitSet(mat->flags, STUDIO_NF_ALPHATOCOVERAGE);

	if( force || ( RI->currentshader != &glsl_programs[entry->m_hProgram] ))
	{
		// force to bind new shader
		GL_BindShader( &glsl_programs[entry->m_hProgram] );	
		cache_has_changed = otherThanMaterial = true;
	}

	bool screenCopyRequired = ScreenCopyRequired(RI->currentshader);
	if( FBitSet( RI->params, RP_SHADOWVIEW ))
	{
		if (texFlagMasked)
		{
			GL_AlphaFunc( GL_GEQUAL, 0.5f );
			GL_AlphaTest( GL_TRUE );
		}
		else if (texHasAlpha)
		{
			GL_AlphaFunc( GL_GEQUAL, 0.999f );
			GL_AlphaTest( GL_TRUE );
		}
		else GL_AlphaTest( GL_FALSE );
	}
	else
	{
		if (!specialPass)
		{
			if (!screenCopyRequired)
			{
				const int rendermode = entry->m_pParentEntity->curstate.rendermode;
				if (entry->IsTranslucent() && rendermode != kRenderNormal && rendermode != kRenderTransAlpha)
				{
					// the whole entity is transparent, holes of the texture stay holes
					GL_AlphaTest(GL_FALSE);
					GL_Blend(GL_TRUE);
				}
				else if (texFlagMasked && texHasAlpha && !texAlphaToCoverage)
				{
					GL_AlphaTest(GL_FALSE);
					GL_Blend(GL_TRUE);
				}
				else if (texFlagMasked)
				{
					GL_AlphaTest(GL_TRUE);
					GL_Blend(GL_FALSE);
				}
				else
				{
					GL_AlphaTest(GL_FALSE);
					GL_Blend(GL_FALSE);
				}
			}
			else
			{
				// we don't need alpha test nor alpha blending, because screencopy used for that
				GL_AlphaTest(GL_FALSE);
				GL_Blend(GL_FALSE);
			}
		}
		else 
		{
			// in shadow/light pass we shouldn't use alpha blending
			if (FBitSet(mat->flags, STUDIO_NF_MASKED))
				GL_AlphaTest(GL_TRUE);
			else
				GL_AlphaTest(GL_FALSE);
		}
	}

	if (!specialPass)
	{
		if (texFlagMasked && texHasAlpha && texAlphaToCoverage) {
			GL_AlphaToCoverage(true);
		}
		else {
			GL_AlphaToCoverage(false);
		}
	}

	if (FBitSet(mat->flags, STUDIO_NF_TWOSIDE)) {
		GL_Cull(GL_NONE);
	}
	else {
		GL_Cull(GL_FRONT);
	}

	// each transparent surfaces reqiured an actual screencopy
	if (screenCopyRequired && entry->IsTranslucent())
	{
		CTransEntry *trans = (CTransEntry *)entry;
		if (trans->m_bScissorReady)
		{
			trans->RequestScreencopy();
			cache_has_changed = otherThanMaterial = true; // force to refresh uniforms
			r_stats.c_screen_copy++;
		}
	}

	glsl_program_t *shader = RI->currentshader;
	CDynLight *pl = RI->currentlight;	// may be NULL

	// sometime we can't set the uniforms
	if( !cache_has_changed || !shader || !shader->numUniforms || !shader->uniforms )
	{
		// just draw mesh and out
		DrawMeshFromBuffer( pMesh );
		return;
	}

	// setup specified uniforms (and texture bindings)
	for( int i = 0; i < shader->numUniforms; i++ )
	{
		uniform_t *u = &shader->uniforms[i];

		// bones, lights and the like are still those of the mesh before
		if( !otherThanMaterial && !UniformOfMaterial( u->type ))
			continue;

		if( R_SetLightGroupUniform( u ))
			continue;

		switch( u->type )
		{
		case UT_COLORMAP:
			u->SetValue( mat->gl_diffuse_id.ToInt() );
			break;
		case UT_NORMALMAP:
			u->SetValue( mat->gl_normalmap_id.ToInt() );
			break;
		case UT_GLOSSMAP:
			u->SetValue( mat->gl_specular_id.ToInt() );
			break;
		case UT_DETAILMAP:
			u->SetValue( mat->gl_detailmap_id.ToInt() );
			break;
		case UT_PROJECTMAP:
			if( pl && pl->type == LIGHT_SPOT )
				u->SetValue( pl->spotlightTexture.ToInt() );
			else u->SetValue( tr.whiteTexture.ToInt() );
			break;
		case UT_SHADOWMAP:
		case UT_SHADOWMAP0:
			if( pl ) u->SetValue( pl->shadowTexture[0].ToInt() );
			else u->SetValue( tr.depthTexture.ToInt() );
			break;
		case UT_SHADOWMAP1:
			if( pl ) u->SetValue( pl->shadowTexture[1].ToInt() );
			else u->SetValue( tr.depthTexture.ToInt() );
			break;
		case UT_SHADOWMAP2:
			if( pl ) u->SetValue( pl->shadowTexture[2].ToInt() );
			else u->SetValue( tr.depthTexture.ToInt() );
			break;
		case UT_SHADOWMAP3:
			if( pl ) u->SetValue( pl->shadowTexture[3].ToInt() );
			else u->SetValue( tr.depthTexture.ToInt() );
			break;
		case UT_LIGHTMAP:
			if( pMesh->lightmapnum != -1 )
				u->SetValue( tr.lightmaps[pMesh->lightmapnum].lightmap.ToInt() );
			else u->SetValue( tr.whiteTexture.ToInt() );
			break;
		case UT_DELUXEMAP:
			if( pMesh->lightmapnum != -1 )
				u->SetValue( tr.lightmaps[pMesh->lightmapnum].deluxmap.ToInt() );
			else u->SetValue( tr.whiteTexture.ToInt() );
			break;
		case UT_DECALMAP:
			// unacceptable for studiomodels
			u->SetValue( tr.whiteTexture.ToInt() );
			break;
		case UT_SCREENMAP:
			u->SetValue( tr.screen_color.ToInt() );
			break;
		case UT_DEPTHMAP:
			u->SetValue( tr.screen_depth.ToInt() );
			break;
		case UT_ENVMAP0:
		case UT_ENVMAP:
			if (!RP_CUBEPASS() && inst->cubemap[0] != NULL) {
				u->SetValue(inst->cubemap[0]->texture.ToInt());
			}
			else {
				u->SetValue(world->defaultCubemap.texture.ToInt());
			}
			break;
		case UT_ENVMAP1:
			if (!RP_CUBEPASS() && inst->cubemap[1] != NULL) {
				u->SetValue(inst->cubemap[1]->texture.ToInt());
			}
			else {
				u->SetValue(world->defaultCubemap.texture.ToInt());
			}
			break;
		case UT_SPECULARMAPIBL0:
			if (!RP_CUBEPASS() && inst->cubemap[0] != NULL) {
				u->SetValue(inst->cubemap[0]->textureSpecularIBL.ToInt());
			}
			else {
				u->SetValue(world->defaultCubemap.textureSpecularIBL.ToInt());
			}
			break;
		case UT_SPECULARMAPIBL1:
			if (!RP_CUBEPASS() && inst->cubemap[1] != NULL) {
				u->SetValue(inst->cubemap[1]->textureSpecularIBL.ToInt());
			}
			else {
				u->SetValue(world->defaultCubemap.textureSpecularIBL.ToInt());
			}
			break;
		case UT_BRDFAPPROXMAP:
			u->SetValue(tr.brdfApproxTexture.ToInt());
			break;
		case UT_GLOWMAP:
			u->SetValue( mat->gl_glowmap_id.ToInt() );
			break;
		case UT_HEIGHTMAP:
			u->SetValue( mat->gl_heightmap_id.ToInt() );
			break;
		case UT_RELIEFPARAMS:
		{
			float width = mat->gl_heightmap_id.GetWidth();
			float height = mat->gl_heightmap_id.GetHeight();
			u->SetValue(width, height, mat->reliefScale, cv_shadow_offset->value);
			break;
		}
		case UT_FITNORMALMAP:
			u->SetValue( tr.normalsFitting.ToInt() );
			break;
		case UT_MODELMATRIX:
			u->SetValue( &inst->m_glmatrix[0] );
			break;
		case UT_BONESARRAY:
			if( weapon_model )
				u->SetValue( &inst->m_glweaponbones[0][0], num_bones * 3 );
			else u->SetValue( &inst->m_glstudiobones[0][0], num_bones * 3 );
			break;
		case UT_BONEQUATERNION:
			if( weapon_model )
				u->SetValue( &inst->m_weaponquat[0][0], num_bones );
			else u->SetValue( &inst->m_studioquat[0][0], num_bones );
			break;
		case UT_BONEPOSITION:
			if( weapon_model )
				u->SetValue( &inst->m_weaponpos[0][0], num_bones );
			else u->SetValue( &inst->m_studiopos[0][0], num_bones );
			break;
		case UT_SCREENSIZEINV:
			u->SetValue( 1.0f / (float)glState.width, 1.0f / (float)glState.height );
			break;
		case UT_ZFAR:
			u->SetValue( -tr.farclip * 1.74f );
			break;
		case UT_LIGHTSTYLES:
			for( map = 0; map < MAXLIGHTMAPS; map++ )
			{
				if( inst->styles[map] != 255 )
					lightstyles[map] = tr.lightstyle[inst->styles[map]];
				else lightstyles[map] = 0.0f;
			}
			u->SetValue( lightstyles.x, lightstyles.y, lightstyles.z, lightstyles.w );
			break;
		case UT_LIGHTSTYLEVALUES:
			u->SetValue( &tr.lightstyle[0], MAX_LIGHTSTYLES );
			break;
		case UT_REALTIME:
			u->SetValue( (float)tr.time );
			break;
		case UT_DETAILSCALE:
			u->SetValue( mat->detailScale[0], mat->detailScale[1] );
			break;
		case UT_FOGPARAMS:
			u->SetValue( tr.fogColor[0], tr.fogColor[1], tr.fogColor[2], tr.fogDensity );
			break;
		case UT_WEATHERMAP:
			u->SetValue( R_WeatherMap().ToInt( ));
			break;
		case UT_WEATHERPARAMS:
		{
			const float *weather = R_WeatherSurfaceParams();
			float wet = weather[0], snow = weather[1];
			const int movetype = RI->currententity->curstate.movetype;
			if( RI->currententity == GET_VIEWMODEL( ))
				wet = snow = 0.0f;
			else if( RI->currententity->player || movetype == MOVETYPE_STEP || movetype == MOVETYPE_FOLLOW || movetype == MOVETYPE_FLY )
				snow *= 0.4f; // most of it falls off who moves
			u->SetValue( wet, snow, weather[2], weather[3] );
			break;
		}
		case UT_FOGRANGE:
			u->SetValue( tr.fogStart, tr.fogHeight );
			break;
		case UT_SHADOWPARMS:
			if( pl != NULL )
			{
				float shadowWidth = 1.0f / (float)pl->shadowTexture[0].GetWidth();
				float shadowHeight = 1.0f / (float)pl->shadowTexture[0].GetHeight();
				// depth scale and bias and shadowmap resolution
				u->SetValue( shadowWidth, shadowHeight, -pl->projectionMatrix[2][2], pl->projectionMatrix[3][2] );
			}
			else u->SetValue( 0.0f, 0.0f, 0.0f, 0.0f );
			break;
		case UT_TEXOFFSET: // FIXME: implement conveyors?
			u->SetValue( 0.0f, 0.0f );
			break;
		case UT_VIEWORIGIN:
			u->SetValue( GetVieworg().x, GetVieworg().y, GetVieworg().z );
			break;
		case UT_VIEWRIGHT:
			u->SetValue( GetVRight().x, GetVRight().y, GetVRight().z );
			break;
		case UT_RENDERCOLOR:
			if( shader == m_pShellProgram )
			{
				// black means that the map has not set it
				const color24 &color = e->curstate.rendercolor;
				const bool unset = !color.r && !color.g && !color.b;
				r = unset ? 1.0f : color.r / 255.0f;
				g = unset ? 1.0f : color.g / 255.0f;
				b = unset ? 1.0f : color.b / 255.0f;
				u->SetValue( r, g, b, 0.1f + e->curstate.renderamt * 0.05f );
				break;
			}
			if( e->curstate.rendermode == kRenderNormal )
			{
				r = g = b = a = 1.0f;
			}
			else
			{
				int sum = (e->curstate.rendercolor.r + e->curstate.rendercolor.g + e->curstate.rendercolor.b);

				if( sum > 0 )
				{
					r = e->curstate.rendercolor.r / 255.0f;
					g = e->curstate.rendercolor.g / 255.0f;
					b = e->curstate.rendercolor.b / 255.0f;
				}
				else
				{
					r = g = b = 1.0f;
				}

				if( e->curstate.rendermode != kRenderTransAlpha )
					a = e->curstate.renderamt / 255.0f;
				else a = 1.0f;
			}

			if( FBitSet( mat->flags, STUDIO_NF_ADDITIVE ))
				a = 0.65f; // FIXME: 0.5 looks ugly
			u->SetValue( r, g, b, a );
			break;
		case UT_SMOOTHNESS:
			u->SetValue( mat->smoothness );
			break;
		case UT_GLOSSCUT:
			u->SetValue( Q_max( mat->glossCut, 1.0f - bound( 0.0f, r_studio_gloss->value, 1.0f )));
			break;
		case UT_SHADOWMATRIX:
			if( pl ) u->SetValue( &pl->gl_shadowMatrix[0][0], MAX_SHADOWMAPS );
			break;
		case UT_SHADOWSPLITDIST:
			v = RI->view.parallelSplitDistances;
			u->SetValue( v[0], v[1], v[2], v[3] );
			break;
		case UT_TEXELSIZE:
			u->SetValue( 1.0f / (float)sunSize[0], 1.0f / (float)sunSize[1], 1.0f / (float)sunSize[2], 1.0f / (float)sunSize[3] );
			break;
		case UT_LIGHTGAMMA:
			u->SetValue(tr.light_gamma);
			break;
		case UT_LIGHTDIR:
			if( pl )
			{
				if( pl->type == LIGHT_DIRECTIONAL ) lightdir = -tr.sky_normal;
				else lightdir = pl->frustum.GetPlane( FRUSTUM_FAR )->normal;
				u->SetValue( lightdir.x, lightdir.y, lightdir.z, pl->fov );
			}
			else u->SetValue( light->normal.x, light->normal.y, light->normal.z );
			break;
		case UT_LIGHTDIFFUSE:
			if( pl )
			{
				const Vector color = pl->RenderColor();
				u->SetValue( color.x, color.y, color.z );
			}
			else u->SetValue( light->direct.x, light->direct.y, light->direct.z );
			break;
		case UT_LIGHTORIGIN:
			if( pl ) u->SetValue( pl->origin.x, pl->origin.y, pl->origin.z, pl->ShaderRadius( )); 
			break;
		case UT_LIGHTVIEWPROJMATRIX:
			if( pl )
			{
				GLfloat gl_lightViewProjMatrix[16];
				pl->lightviewProjMatrix.CopyToArray( gl_lightViewProjMatrix );
				u->SetValue( &gl_lightViewProjMatrix[0] );
			}
			break;
		case UT_AMBIENTFACTOR:
			if( pl && pl->type == LIGHT_DIRECTIONAL )
				u->SetValue( tr.sun_ambient );
			else u->SetValue( tr.ambientFactor );
			break;
		case UT_SUNREFRACT:
			u->SetValue( tr.sun_refract );
			break;
		case UT_SKYHIDDEN:
			u->SetValue( world->num_cubemaps > 0 ? 0.0f : 1.0f - light->sky );
			break;
		case UT_AMBIENTCUBE:
			u->SetValue( &light->ambient[0][0], 6 );
			break;
		case UT_HDRPROBESH:
			u->SetValue(&light->hdrProbeSH[0][0], 9);
			break;
		case UT_HDRPROBEENABLED:
			u->SetValue(light->hasHdrProbes ? 1 : 0);
			break;
		case UT_LERPFACTOR:
			u->SetValue( inst->lerpFactor );
			break;
		case UT_REFRACTSCALE:
			u->SetValue( bound( 0.0f, mat->refractScale, 1.0f ));
			break;
		case UT_REFLECTSCALE:
			u->SetValue( bound( 0.0f, mat->reflectScale, 1.0f ));
			break;
		case UT_ABERRATIONSCALE:
			u->SetValue( bound( 0.0f, mat->aberrationScale, 1.0f ));
			break;
		case UT_BOXMINS:
			if( world->num_cubemaps > 0 )
			{
				Vector mins[2];
				mins[0] = inst->cubemap[0]->mins;
				mins[1] = inst->cubemap[1]->mins;
				u->SetValue( &mins[0][0], 2 );
			}
			break;
		case UT_BOXMAXS:
			if( world->num_cubemaps > 0 )
			{
				Vector maxs[2];
				maxs[0] = inst->cubemap[0]->maxs;
				maxs[1] = inst->cubemap[1]->maxs;
				u->SetValue( &maxs[0][0], 2 );
			}
			break;
		case UT_CUBEORIGIN:
			if( world->num_cubemaps > 0 )
			{
				Vector origin[2];
				origin[0] = inst->cubemap[0]->origin;
				origin[1] = inst->cubemap[1]->origin;
				u->SetValue( &origin[0][0], 2 );
			}
			break;
		case UT_CUBEMIPCOUNT:
			if( world->num_cubemaps > 0 )
			{
				r = Q_max( 1, inst->cubemap[0]->numMips - cv_cube_lod_bias->value );
				g = Q_max( 1, inst->cubemap[1]->numMips - cv_cube_lod_bias->value );
				u->SetValue( r, g );
			}
			break;
		case UT_LIGHTNUMS0:
			u->SetValue( (float)inst->lights[0], (float)inst->lights[1], (float)inst->lights[2], (float)inst->lights[3] );
			break;
		case UT_LIGHTNUMS1:
			u->SetValue( (float)inst->lights[4], (float)inst->lights[5], (float)inst->lights[6], (float)inst->lights[7] );
			break;
		case UT_LIGHTSCALE:
			u->SetValue( tr.direct_scale );
			break;
		case UT_LIGHTTHRESHOLD:
			u->SetValue( tr.light_threshold );
			break;
		case UT_SWAYHEIGHT:
			u->SetValue(mat->swayHeight);
			break;
		default:
			ALERT( at_error, "%s: unhandled uniform %s\n", RI->currentshader->name, u->name );
			break;
		}
	}

	DrawMeshFromBuffer( pMesh );
}

// draws the mesh once more, a bit larger and only as light
void CStudioModelRenderer::RenderGlowShell( const CSolidEntry *entry )
{
	if( entry->m_bDrawType != DRAWTYPE_MESH || entry->m_pParentEntity->curstate.renderfx != kRenderFxGlowShell )
		return;

	studiohdr_t *phdr = (studiohdr_t *)IEngineStudio.Mod_Extradata( entry->m_pRenderModel );
	char options[MAX_OPTIONS_LENGTH] = {};
	if( phdr->numbones == 1 )
		GL_AddShaderDirective( options, "MAXSTUDIOBONES 1" );
	if( FBitSet( phdr->flags, STUDIO_HAS_BONEWEIGHTS ))
		GL_AddShaderDirective( options, "APPLY_BONE_WEIGHTING" );

	CSolidEntry shell = *entry;
	shell.m_hProgram = GL_FindUberShader( "forward/glowshell", options );
	if( !shell.m_hProgram )
		return;
	m_pShellProgram = &glsl_programs[shell.m_hProgram];

	GL_AlphaToCoverage( false );
	GL_AlphaTest( GL_FALSE );
	GL_Blend( GL_TRUE );
	pglBlendFunc( GL_ONE, GL_ONE );
	GL_DepthMask( GL_FALSE );
	if( m_iDrawModelType == DRAWSTUDIO_NORMAL )
		GL_ClipPlane( true );

	DrawSingleMesh( &shell, true, true );

	m_pShellProgram = nullptr;
	GL_AlphaTest( GL_FALSE );
	GL_DepthMask( GL_TRUE );
	GL_Blend( GL_FALSE );
	pglBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
}

void CStudioModelRenderer :: RenderSolidStudioList( void )
{
	if( !RI->frame.solid_meshes.Count() )
		return;

	GL_AlphaFunc( GL_GEQUAL, 0.5f );
	GL_Blend( GL_FALSE );
	GL_AlphaTest( GL_FALSE );
	GL_DepthMask( GL_TRUE );

	if( GL_Support( R_SEAMLESS_CUBEMAP ))
		pglEnable( GL_TEXTURE_CUBE_MAP_SEAMLESS );

	// sorting list to reduce shader switches
	if( !CVAR_TO_BOOL( cv_nosort ))
		RI->frame.solid_meshes.Sort( SortSolidMeshes );

	RI->currententity = NULL;
	RI->currentmodel = NULL;
	m_pCurrentMaterial = NULL;

	int i;

	for( i = 0; i < RI->frame.solid_meshes.Count(); i++ )
	{
		CSolidEntry *entry = &RI->frame.solid_meshes[i];

		if( entry->m_bDrawType != DRAWTYPE_MESH )
			continue;

		if( m_iDrawModelType == DRAWSTUDIO_NORMAL )
		{
			GL_DepthRange( gldepthmin, gldepthmax );
			GL_ClipPlane( true );
		}

		DrawSingleMesh(entry, (i == 0), false);
	}

	if( GL_Support( R_SEAMLESS_CUBEMAP ))
		pglDisable( GL_TEXTURE_CUBE_MAP_SEAMLESS );

	if( m_iDrawModelType == DRAWSTUDIO_NORMAL )
		GL_DepthRange( gldepthmin, gldepthmax );

	GL_AlphaToCoverage( false );
	GL_AlphaTest( GL_FALSE );
	GL_ClipPlane( true );
	GL_Cull( GL_FRONT );

	RenderDynLightList( true );

	GL_CleanupDrawState();

	for( i = 0; i < RI->frame.solid_meshes.Count(); i++ )
		RenderGlowShell( &RI->frame.solid_meshes[i] );

	// now draw studio decals (unsorted)
	for( i = 0; i < RI->frame.solid_meshes.Count(); i++ )
	{
		DrawDecal( &RI->frame.solid_meshes[i] );
	}
}

// Additive drawing shows every layer of a model, so a ghost looks hollow. With
// the depth of all its meshes written first, only the front surface is drawn.
void CStudioModelRenderer :: RenderGhostDepth( CTransEntry *entry )
{
	pglColorMask( GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE );
	GL_Blend( GL_FALSE );
	GL_DepthMask( GL_TRUE );
	if( m_iDrawModelType == DRAWSTUDIO_NORMAL )
	{
		GL_DepthRange( gldepthmin, gldepthmax );
		GL_ClipPlane( true );
	}

	DrawSingleMesh( entry, true, false );

	pglColorMask( GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE );
}

void CStudioModelRenderer :: RenderTransMesh( CTransEntry *entry )
{
	if( entry->m_bDrawType != DRAWTYPE_MESH )
		return;

	GL_DEBUG_SCOPE();
	GL_AlphaFunc( GL_GEQUAL, 0.5f );
	GL_DepthMask( GL_TRUE );

	if( m_iDrawModelType == DRAWSTUDIO_NORMAL )
	{
		GL_DepthRange( gldepthmin, gldepthmax );
		GL_ClipPlane( true );
	}

	const int rendermode = entry->m_pParentEntity->curstate.rendermode;
	if( rendermode == kRenderGlow || rendermode == kRenderTransAdd )
	{
		pglBlendFunc( GL_SRC_ALPHA, GL_ONE );
		GL_DepthMask( GL_FALSE );
		if( rendermode == kRenderGlow && FBitSet( entry->m_pParentEntity->curstate.effects, EF_NODEPTHTEST ))
			pglDisable( GL_DEPTH_TEST );
	}
	else
	{
		pglBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
		pglEnable( GL_DEPTH_TEST );
	}

	// draw decals behind the glass
	DrawDecal( entry, GL_BACK );

	DrawSingleMesh( entry, true, false );
	GL_AlphaToCoverage( false );

	// draw decals that lies on glass
	DrawDecal( entry, GL_FRONT );
	RenderGlowShell( entry );

	pglEnable( GL_DEPTH_TEST );
	GL_DepthMask( GL_TRUE );
	GL_Blend( GL_FALSE );
	GL_ClipPlane( true );
}

void CStudioModelRenderer :: RenderShadowStudioList( void )
{
	if( !RI->frame.solid_meshes.Count() )
		return;

	RI->currententity = NULL;
	RI->currentmodel = NULL;
	m_pCurrentMaterial = NULL;
	GL_DEBUG_SCOPE();

	for( int i = 0; i < RI->frame.solid_meshes.Count(); i++ )
	{
		CSolidEntry *entry = &RI->frame.solid_meshes[i];
		DrawSingleMesh(entry, ( i == 0 ), true);
	}

	GL_AlphaToCoverage( false );
	GL_AlphaTest( GL_FALSE );
	GL_CleanupDrawState();
}

void CStudioModelRenderer :: RenderDebugStudioList( bool bViewModel )
{
	int i;

	if( r_drawentities->value <= 1.0f ) return;

	if( FBitSet( RI->params, RP_SHADOWVIEW|RP_ENVVIEW|RP_SKYVIEW ))
		return;

	GL_DEBUG_SCOPE();
	GL_CleanupDrawState();

	if( bViewModel )
	{
		StudioDrawDebug( GET_VIEWMODEL( ));
	}
	else
	{
		// render debug lines
		for( i = 0; i < tr.num_draw_entities; i++ )
			StudioDrawDebug( tr.draw_entities[i] );
	}
}
