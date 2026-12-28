/*
gl_rpart.cpp - quake-like particle system
Copyright (C) 2014 Uncle Mike

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/

#include "gl_common.h"
#include "const.h"
#include <mathlib.h>
#include "gl_local.h"
#include "com_model.h"
#include "r_studioint.h"
#include "gl_rpart.h"
#include "pm_defs.h"
#include "event_api.h"
#include "triangleapi.h"
#include "gl_sprite.h"
#include "json_file.h"

CQuakePartSystem	g_pParticles;

bool CQuakePart :: Evaluate( float gravity )
{
	Vector org, org2, org3, vel;

	float time = ( tr.time - m_flTime );
	float time2 = time * time;

	float curAlpha = m_flAlpha + m_flAlphaVelocity * time;
	float curRadius = m_flRadius + m_flRadiusVelocity * time;
	float curLength = m_flLength + m_flLengthVelocity * time;

	if( curAlpha <= 0.0f || curRadius <= 0.0f || curLength <= 0.0f )
	{
		// faded out
		return false;
	}

	Vector curColor = m_vecColor + m_vecColorVelocity * time;

	org.x = m_vecOrigin.x + m_vecVelocity.x * time + m_vecAccel.x * time2;
	org.y = m_vecOrigin.y + m_vecVelocity.y * time + m_vecAccel.y * time2;
	org.z = m_vecOrigin.z + m_vecVelocity.z * time + m_vecAccel.z * time2 * gravity;

	if( FBitSet( m_iFlags, FPART_UNDERWATER ))
	{
		// underwater particle
		org2 = Vector( org.x, org.y, org.z + curRadius );

		int contents = POINT_CONTENTS( org );

		if( contents != CONTENTS_WATER && contents != CONTENTS_SLIME && contents != CONTENTS_LAVA )
		{
			// not underwater
			return false;
		}
	}

	if( FBitSet( m_iFlags, FPART_FRICTION ))
	{
		// water friction affected particle
		int contents = POINT_CONTENTS( org );

		if( contents <= CONTENTS_WATER && contents >= CONTENTS_LAVA )
		{
			// add friction		
			switch( contents )
			{
			case CONTENTS_WATER:
				m_vecVelocity *= 0.25f;
				m_vecAccel *= 0.25f;
				break;
			case CONTENTS_SLIME:
				m_vecVelocity *= 0.20f;
				m_vecAccel *= 0.20f;
				break;
			case CONTENTS_LAVA:
				m_vecVelocity *= 0.10f;
				m_vecAccel *= 0.10f;
				break;
			}
			
			// don't add friction again
			m_iFlags &= ~FPART_FRICTION;
			curLength = 1.0f;
				
			// reset
			m_flTime = tr.time;
			m_vecColor = curColor;
			m_flAlpha = curAlpha;
			m_flRadius = curRadius;
			m_vecOrigin = org;

			// don't stretch
			m_iFlags &= ~FPART_STRETCH;
			m_flLengthVelocity = 0.0f;
			m_flLength = curLength;
		}
	}

	if( FBitSet( m_iFlags, FPART_BOUNCE ))
	{
		// bouncy particle
		pmtrace_t pmtrace;
		gEngfuncs.pEventAPI->EV_SetTraceHull( 2 );
		gEngfuncs.pEventAPI->EV_PlayerTrace( m_vecLastOrg, org, PM_STUDIO_IGNORE, -1, &pmtrace );

		if( pmtrace.fraction != 1.0f )
		{
			// reflect velocity
			time = tr.time - (tr.frametime + tr.frametime * pmtrace.fraction);
			time = (time - m_flTime);

			vel.x = m_vecVelocity.x;
			vel.y = m_vecVelocity.y;
			vel.z = m_vecVelocity.z + m_vecAccel.z * gravity * time;

			float d = DotProduct( vel, pmtrace.plane.normal ) * 2.0f;
			m_vecVelocity = vel - pmtrace.plane.normal * d;
			m_vecVelocity *= bound( 0.0f, m_flBounceFactor, 1.0f );

			// check for stop or slide along the plane
			if( pmtrace.plane.normal.z > 0.0f && m_vecVelocity.z < 1.0f )
			{
				if( pmtrace.plane.normal.z >= 0.7f )
				{
					m_vecVelocity = g_vecZero;
					m_vecAccel = g_vecZero;
					m_iFlags &= ~FPART_BOUNCE;
				}
				else
				{
					// FIXME: check for new plane or free fall
					float dot = DotProduct( m_vecVelocity, pmtrace.plane.normal );
					m_vecVelocity += ( pmtrace.plane.normal * -dot );

					dot = DotProduct( m_vecAccel, pmtrace.plane.normal );
					m_vecAccel += ( pmtrace.plane.normal * -dot );
				}
			}

			org = pmtrace.endpos;
			curLength = 1.0f;

			// reset
			m_flTime = tr.time;
			m_vecColor = curColor;
			m_flAlpha = curAlpha;
			m_flRadius = curRadius;
			m_vecOrigin = org;

			// don't stretch
			m_iFlags &= ~FPART_STRETCH;
			m_flLengthVelocity = 0.0f;
			m_flLength = curLength;
		}
	}
	
	// save current origin if needed
	if( FBitSet( m_iFlags, ( FPART_BOUNCE|FPART_STRETCH )))
	{
		org2 = m_vecLastOrg;
		m_vecLastOrg = org;
	}

	// vertex lit particle
	if( FBitSet( m_iFlags, FPART_VERTEXLIGHT ))
	{
		Vector light;
		// gather static lighting
		gEngfuncs.pTriAPI->LightAtPoint( org, light );
		light *= (1.0f/255.0f);

		// gather dynamic lighting
		light += R_LightsForPoint( org, curRadius );

		// renormalize lighting
		float f = Q_max( Q_max( light.x, light.y ), light.z );
		if( f > 1.0f ) light *= ( 1.0f / f );
		curColor *= light;	// multiply to diffuse
	}

	if( FBitSet( m_iFlags, FPART_INSTANT ))
	{
		// instant particle
		m_flAlphaVelocity = 0.0f;
		m_flAlpha = 0.0f;
	}

	if( curRadius == 1.0f )
	{
		float scale = 0.0f;

		// hack a scale up to keep quake particles from disapearing
		scale += (org.x - GetVieworg().x) * GetVForward().x;
		scale += (org.y - GetVieworg().y) * GetVForward().y;
		scale += (org.z - GetVieworg().z) * GetVForward().z;
		if( scale >= 20.0f ) curRadius = 1.0f + scale * 0.004f;
	}

	Vector axis[3], verts[4];
	Vector absmin, absmax;

	// prepare to draw
	if( curLength != 1.0f )
	{
		// find orientation vectors
		axis[0] = GetVieworg() - org;
		axis[1] = org2 - org;
		axis[2] = CrossProduct( axis[0], axis[1] );

		axis[1] = axis[1].Normalize();
		axis[2] = axis[2].Normalize();

		// find normal
		axis[0] = CrossProduct( axis[1], axis[2] );
		axis[0] = axis[0].Normalize();

		org3 = org + ( axis[1] * -curLength );
		axis[2] *= m_flRadius;

		// setup vertexes
		verts[0] = org3 - axis[2];
		verts[1] = org3 + axis[2];
		verts[2] = org + axis[2];
		verts[3] = org - axis[2];
	}
	else
	{
		if( m_flRotation )
		{
			// Rotate it around its normal
			RotatePointAroundVector( axis[1], GetVForward(), GetVLeft(), m_flRotation );
			axis[2] = CrossProduct( GetVForward(), axis[1] );

			// the normal should point at the viewer
			axis[0] = -GetVForward();

			// Scale the axes by radius
			axis[1] *= curRadius;
			axis[2] *= curRadius;
		}
		else
		{
			// the normal should point at the viewer
			axis[0] = -GetVForward();

			// scale the axes by radius
			axis[1] = GetVLeft() * curRadius;
			axis[2] = GetVUp() * curRadius;
		}

		verts[0] = org + axis[1] - axis[2];
		verts[1] = org + axis[1] + axis[2];
		verts[2] = org - axis[1] + axis[2];
		verts[3] = org - axis[1] - axis[2];
	}

	ClearBounds( absmin, absmax );
	for( int i = 0; i < 4; i++ )
		AddPointToBounds( verts[i], absmin, absmax );
#if 0
	GL_Blend( GL_TRUE );

	if( FBitSet( m_iFlags, FPART_ADDITIVE ))
		pglBlendFunc( GL_SRC_ALPHA, GL_ONE );
	else pglBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );

	// draw the particle
	GL_Bind( GL_TEXTURE0, m_hTexture );

	pglTexEnvi( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE );

	if( FBitSet( m_iFlags, FPART_ADDITIVE ))
		pglColor4f( 1.0f, 1.0f, 1.0f, curAlpha );
	else pglColor4f( curColor.x, curColor.y, curColor.z, curAlpha );

	pglBegin( GL_QUADS );
		pglTexCoord2f( 0.0f, 1.0f );
		pglVertex3fv( verts[0] );

		pglTexCoord2f( 0.0f, 0.0f );
		pglVertex3fv( verts[1] );

		pglTexCoord2f( 1.0f, 0.0f );
		pglVertex3fv( verts[2] );

		pglTexCoord2f( 1.0f, 1.0f );
		pglVertex3fv( verts[3] );
	pglEnd();
#else
	CTransEntry entry;
	Vector4D partColor;
	int rendermode;

	if( FBitSet( m_iFlags, FPART_ADDITIVE ))
	{
		partColor = Vector4D( 1.0f, 1.0f, 1.0f, curAlpha );
		rendermode = kRenderTransAdd;
	}
	else
	{
		partColor = Vector4D( curColor.x, curColor.y, curColor.z, curAlpha );
		rendermode = kRenderTransTexture;
	}

	entry.SetRenderPrimitive( verts, partColor, m_hTexture, rendermode);
	entry.ComputeViewDistance( absmin, absmax );
	RI->frame.trans_list.AddToTail( entry );
#endif
	return true;
}

CQuakePartSystem :: CQuakePartSystem( void )
{
	memset( m_pParticles, 0, sizeof( CQuakePart ) * MAX_PARTICLES );

	m_pFreeParticles = m_pParticles;
	m_pActiveParticles = NULL;
}

CQuakePartSystem :: ~CQuakePartSystem( void )
{
}

void CQuakePartSystem :: Clear( void )
{
	m_pFreeParticles = m_pParticles;
	m_pActiveParticles = NULL;

	for( int i = 0; i < MAX_PARTICLES; i++ )
		m_pParticles[i].pNext = &m_pParticles[i+1];

	m_pParticles[MAX_PARTICLES-1].pNext = NULL;

	m_pAllowParticles = CVAR_REGISTER( "cl_particles", "1", FCVAR_ARCHIVE );
	m_pParticleLod = CVAR_REGISTER( "cl_particle_lod", "0", FCVAR_ARCHIVE );

	// loading TE shaders
	m_hDefaultParticle = FIND_TEXTURE( "*particle" );	// quake particle
	m_hSparks = LOAD_TEXTURE( "gfx/particles/spark", NULL, 0, TF_CLAMP );
	m_hSmoke = LOAD_TEXTURE( "gfx/particles/smoke", NULL, 0, TF_CLAMP );
	m_hWaterSplash = LOAD_TEXTURE( "gfx/particles/splash1", NULL, 0, TF_CLAMP );

	ParsePartInfos( "gfx/particles/effects.json" );
}

void CQuakePartSystem :: ParsePartInfos( const char *filename )
{
	// we parse our effects each call of VidInit because we need to keep textures and sprites an actual
	static const char *schema = R"({
		"type": "object",
		"definitions": {
			"value": { "type": [ "string", "number" ] },
			"vector": { "type": "array", "minItems": 3, "maxItems": 3, "items": { "$ref": "#/definitions/value" } }
		},
		"properties": {
			"effects": { "type": "object", "additionalProperties": {
				"type": "object",
				"properties": {
					"texture": { "type": "string" },
					"offset": { "$ref": "#/definitions/vector" }, "velocity": { "$ref": "#/definitions/vector" },
					"accel": { "$ref": "#/definitions/vector" }, "color": { "$ref": "#/definitions/vector" },
					"colorVelocity": { "$ref": "#/definitions/vector" },
					"alpha": { "$ref": "#/definitions/value" }, "alphaVelocity": { "$ref": "#/definitions/value" },
					"radius": { "$ref": "#/definitions/value" }, "radiusVelocity": { "$ref": "#/definitions/value" },
					"length": { "$ref": "#/definitions/value" }, "lengthVelocity": { "$ref": "#/definitions/value" },
					"rotation": { "$ref": "#/definitions/value" }, "bounceFactor": { "$ref": "#/definitions/value" },
					"frame": { "$ref": "#/definitions/value" }, "count": { "$ref": "#/definitions/value" },
					"normalSpeed": { "$ref": "#/definitions/value" },
					"light": { "type": "array", "minItems": 5, "maxItems": 5, "items": { "type": "number" } },
					"flags": { "type": "array", "items": { "type": "string" } },
					"useNormal": { "enum": [ "ignore", "ofs", "dir", "ofs+dir", "dir+ofs" ] }
				},
				"additionalProperties": false
			} }
		},
		"required": [ "effects" ]
	})";

	ALERT( at_aiconsole, "loading %s\n", filename );

	rapidjson::Document document;
	if( !R_LoadJsonFile( filename, schema, document ))
	{
		ALERT( at_error, "Cannot load %s\n", filename );
		return;
	}

	m_iNumPartInfo = 0;
	memset( &m_pPartInfo, 0, sizeof( m_pPartInfo ));

	for( const auto &effect : document["effects"].GetObject( ))
	{
		if( m_iNumPartInfo >= MAX_PARTINFOS )
		{
			ALERT ( at_error, "particle effects info limit exceeded %d > %d\n", m_iNumPartInfo, MAX_PARTINFOS );
			break;
		}

		CQuakePartInfo *pCur = &m_pPartInfo[m_iNumPartInfo++];
		Q_strncpy( pCur->m_szName, effect.name.GetString(), sizeof( pCur->m_szName ));
		ParsePartInfo( pCur, effect.value );
	}

	ALERT( at_aiconsole, "%d effects parsed\n", m_iNumPartInfo );
}

CQuakePartInfo *CQuakePartSystem :: FindPartInfo( const char *name )
{
	for( int i = 0; i <	m_iNumPartInfo; i++ )
	{
		if( !Q_stricmp( m_pPartInfo[i].m_szName, name ))
			return &m_pPartInfo[i];
	}

	return NULL;
}

void CQuakePartSystem :: CreateEffect( const char *name, const Vector &origin, const Vector &normal )
{
	if( !g_fRenderInitialized || !m_pAllowParticles->value )
		return;

	if( !name || !*name )
		return;

	CQuakePartInfo *pInfo = FindPartInfo( name );
	TextureHandle hTexture = m_hDefaultParticle;
	CQuakePart src;

	if( !pInfo )
	{
		ALERT( at_warning, "QuakeParticle: couldn't find effect '%s'\n", name );
		return;
	}

	// sparks
	int flags = pInfo->flags;

	if( FBitSet( flags, FPART_NOTWATER ) && POINT_CONTENTS( (float *)&origin ) == CONTENTS_WATER )
		return;

	int count = bound( 1, pInfo->count.Random(), 1024 ); // don't alloc too many particles

	// the pellets of one shot share their light
	static Vector lastLight;
	static float lastLightTime;

	if( pInfo->lightRadius > 0.0f && ( fabs( tr.time - lastLightTime ) > 0.02f || ( origin - lastLight ).Length() > 64.0f ))
	{
		lastLight = origin;
		lastLightTime = tr.time;

		CDynLight *light = CL_AllocDlight( 0 );
		R_SetupLightParams( light, origin + normal * 8.0f, g_vecZero, pInfo->lightRadius, 0.0f, LIGHT_OMNI, DLF_SOFT | DLF_NOSHADOWS );
		R_SetDlightColor( light, pInfo->lightColor );
		R_SetDlightDie( light, GET_CLIENT_TIME() + pInfo->lightTime );
	}

	for( int i = 0; i < count; i++ )
	{
		if( pInfo->m_pSprite )
		{
			int frame = bound( 0, pInfo->frame.Random(), pInfo->m_pSprite->numframes - 1 );
			mspriteframe_t *pframe = R_GetSpriteFrame( pInfo->m_pSprite, frame );
			if (pframe) {
				hTexture = TextureHandle(pframe);
			}
		}
		else {
			hTexture = pInfo->m_hTexture;
		}

		if( pInfo->normal == NORMAL_OFFSET || pInfo->normal == NORMAL_OFS_DIR )
		{
			src.m_vecOrigin.x = origin.x + pInfo->offset[0].Random() * normal.x;
			src.m_vecOrigin.y = origin.y + pInfo->offset[1].Random() * normal.y;
			src.m_vecOrigin.z = origin.z + pInfo->offset[2].Random() * normal.z;
		}
		else
		{
			src.m_vecOrigin.x = origin.x + pInfo->offset[0].Random();
			src.m_vecOrigin.y = origin.y + pInfo->offset[1].Random();
			src.m_vecOrigin.z = origin.z + pInfo->offset[2].Random();
		}

		if( pInfo->normal == NORMAL_DIRECTION || pInfo->normal == NORMAL_OFS_DIR )
		{
			src.m_vecVelocity.x = normal.x * pInfo->velocity[0].Random();
			src.m_vecVelocity.y = normal.y * pInfo->velocity[1].Random();
			src.m_vecVelocity.z = normal.z * pInfo->velocity[2].Random();
		}
		else
		{
			src.m_vecVelocity.x = pInfo->velocity[0].Random();
			src.m_vecVelocity.y = pInfo->velocity[1].Random();
			src.m_vecVelocity.z = pInfo->velocity[2].Random();
		}

		src.m_vecVelocity += normal * pInfo->normalSpeed.Random();

		src.m_vecAccel.x = pInfo->accel[0].Random();
		src.m_vecAccel.y = pInfo->accel[1].Random();
		src.m_vecAccel.z = pInfo->accel[2].Random();
		src.m_vecColor.x = pInfo->color[0].Random();
		src.m_vecColor.y = pInfo->color[1].Random();
		src.m_vecColor.z = pInfo->color[2].Random();
		src.m_vecColorVelocity.x = pInfo->colorVel[0].Random();
		src.m_vecColorVelocity.y = pInfo->colorVel[1].Random();
		src.m_vecColorVelocity.z = pInfo->colorVel[2].Random();
		src.m_flAlpha = pInfo->alpha.Random();
		src.m_flAlphaVelocity = pInfo->alphaVel.Random();
		src.m_flRadius = pInfo->radius.Random();
		src.m_flRadiusVelocity = pInfo->radiusVel.Random();
		src.m_flLength = pInfo->length.Random();
		src.m_flLengthVelocity = pInfo->lengthVel.Random();
		src.m_flRotation = pInfo->rotation.Random();
		src.m_flBounceFactor = pInfo->bounce.Random();

		if( !AddParticle( &src, hTexture, flags ))
			return; // out of particles?
	}
}

// a number, or a text "a..b" for a random number of that range
static RandomRange ReadRange( const rapidjson::Value &value )
{
	if( value.IsNumber( ))
		return RandomRange( value.GetFloat( ));
	char text[64];
	Q_strncpy( text, value.GetString(), sizeof( text ));
	return RandomRange( text );
}

static void ReadRangeVector( const rapidjson::Value &value, RandomRange out[3] )
{
	for( int i = 0; i < 3; i++ )
		out[i] = ReadRange( value[i] );
}

static int ReadParticleFlags( const rapidjson::Value &list )
{
	static const struct { const char *name; int flag; } flags[] =
	{
		{ "Bounce", FPART_BOUNCE }, { "Friction", FPART_FRICTION }, { "Light", FPART_VERTEXLIGHT },
		{ "Stretch", FPART_STRETCH }, { "Underwater", FPART_UNDERWATER }, { "Instant", FPART_INSTANT },
		{ "Additive", FPART_ADDITIVE }, { "NotInWater", FPART_NOTWATER },
	};

	int result = 0;
	for( const auto &word : list.GetArray( ))
	{
		bool known = false;
		for( const auto &entry : flags )
		{
			if( !Q_stricmp( word.GetString(), entry.name ))
			{
				result |= entry.flag;
				known = true;
			}
		}
		if( !known )
			ALERT( at_warning, "unknown value %s for 'flags'\n", word.GetString( ));
	}
	return result;
}

void CQuakePartSystem :: ParsePartInfo( CQuakePartInfo *info, const rapidjson::Value &effect )
{
	static const struct { const char *name; RandomRange CQuakePartInfo::*field; } values[] =
	{
		{ "alpha", &CQuakePartInfo::alpha }, { "alphaVelocity", &CQuakePartInfo::alphaVel },
		{ "radius", &CQuakePartInfo::radius }, { "radiusVelocity", &CQuakePartInfo::radiusVel },
		{ "length", &CQuakePartInfo::length }, { "lengthVelocity", &CQuakePartInfo::lengthVel },
		{ "rotation", &CQuakePartInfo::rotation }, { "bounceFactor", &CQuakePartInfo::bounce },
		{ "frame", &CQuakePartInfo::frame }, { "count", &CQuakePartInfo::count },
		{ "normalSpeed", &CQuakePartInfo::normalSpeed },
	};

	for( const auto &property : effect.GetObject( ))
	{
		const char *key = property.name.GetString();
		const rapidjson::Value &value = property.value;

		if( !Q_stricmp( key, "texture" ))
		{
			const char *name = value.GetString();
			const char *ext = COM_FileExtension( name );

			if( !Q_stricmp( ext, "tga" ) || !Q_stricmp( ext, "dds" ))
				info->m_hTexture = LOAD_TEXTURE( name, NULL, 0, TF_CLAMP );
			else if( !Q_stricmp( ext, "spr" ))
				info->m_pSprite = (model_t *)gEngfuncs.GetSpritePointer( SPR_Load( name ));

			if( !info->m_hTexture.Initialized() && !info->m_pSprite)
			{
				ALERT( at_error, "couldn't load texture for effect %s. using default particle\n", info->m_szName );
				info->m_hTexture = m_hDefaultParticle;
			}
		}
		else if( !Q_stricmp( key, "offset" ))
			ReadRangeVector( value, info->offset );
		else if( !Q_stricmp( key, "velocity" ))
			ReadRangeVector( value, info->velocity );
		else if( !Q_stricmp( key, "accel" ))
			ReadRangeVector( value, info->accel );
		else if( !Q_stricmp( key, "color" ))
			ReadRangeVector( value, info->color );
		else if( !Q_stricmp( key, "colorVelocity" ))
			ReadRangeVector( value, info->colorVel );
		else if( !Q_stricmp( key, "light" ))
		{
			info->lightColor = Vector( value[0].GetFloat(), value[1].GetFloat(), value[2].GetFloat( ));
			info->lightRadius = value[3].GetFloat();
			info->lightTime = value[4].GetFloat();
		}
		else if( !Q_stricmp( key, "flags" ))
			info->flags = ReadParticleFlags( value );
		else if( !Q_stricmp( key, "useNormal" ))
		{
			const char *mode = value.GetString();
			info->normal = !Q_stricmp( mode, "ignore" ) ? NORMAL_IGNORE : !Q_stricmp( mode, "ofs" ) ? NORMAL_OFFSET :
				!Q_stricmp( mode, "dir" ) ? NORMAL_DIRECTION : NORMAL_OFS_DIR;
		}
		else
		{
			for( const auto &entry : values )
			{
				if( !Q_stricmp( key, entry.name ))
					info->*entry.field = ReadRange( value );
			}
		}
	}
}

void CQuakePartSystem :: FreeParticle( CQuakePart *pCur )
{
	pCur->pNext = m_pFreeParticles;
	m_pFreeParticles = pCur;
}

CQuakePart *CQuakePartSystem :: AllocParticle( void )
{
	CQuakePart *pCur;

	if( !m_pFreeParticles )
	{
		ALERT( at_console, "Overflow %d particles\n", MAX_PARTICLES );
		return NULL;
	}

	if( m_pParticleLod->value > 1.0f )
	{
		if( !( RANDOM_LONG( 0, 1 ) % (int)m_pParticleLod->value ))
			return NULL;
	}

	pCur = m_pFreeParticles;
	m_pFreeParticles = pCur->pNext;
	pCur->pNext = m_pActiveParticles;
	m_pActiveParticles = pCur;

	return pCur;
}
	
void CQuakePartSystem :: Update( void )
{
	CQuakePart *pCur, *pNext;
	CQuakePart *pActive = NULL, *pTail = NULL;

	if( !m_pAllowParticles->value )
		return;

	if( FBitSet( RI->params, ( RP_ENVVIEW|RP_SKYVIEW )))
		return;

	GL_DepthMask( GL_FALSE );

	// fixed share: the path of a particle must not depend on the frame rate (as at 60 pictures a second)
	float gravity = tr.gravity / 60.0f;

	for( pCur = m_pActiveParticles; pCur != NULL; pCur = pNext )
	{
		// grab next now, so if the particle is freed we still have it
		pNext = pCur->pNext;

		if( !pCur->Evaluate( gravity ))
		{
			FreeParticle( pCur );
			continue;
		}

		pCur->pNext = NULL;

		if( !pTail )
		{
			pActive = pTail = pCur;
		}
		else
		{
			pTail->pNext = pCur;
			pTail = pCur;
		}
	}

	m_pActiveParticles = pActive;
}

bool CQuakePartSystem :: AddParticle( CQuakePart *src, TextureHandle texture, int flags )
{
	if( !src ) return false;

	CQuakePart *dst = AllocParticle();

	if( !dst ) return false;

	if (texture != TextureHandle::Null()) {
		dst->m_hTexture = texture;
	}
	else {
		dst->m_hTexture = m_hDefaultParticle;
	}

	dst->m_flTime = tr.time;
	dst->m_iFlags = flags;

	dst->m_vecOrigin = src->m_vecOrigin;
	dst->m_vecVelocity = src->m_vecVelocity;
	dst->m_vecAccel = src->m_vecAccel; 
	dst->m_vecColor = src->m_vecColor;
	dst->m_vecColorVelocity = src->m_vecColorVelocity;
	dst->m_flAlpha = src->m_flAlpha;

	dst->m_flRadius = src->m_flRadius;
	dst->m_flLength = src->m_flLength;
	dst->m_flRotation = src->m_flRotation;
	dst->m_flAlphaVelocity = src->m_flAlphaVelocity;
	dst->m_flRadiusVelocity = src->m_flRadiusVelocity;
	dst->m_flLengthVelocity = src->m_flLengthVelocity;
	dst->m_flBounceFactor = src->m_flBounceFactor;

	// needs to save old origin
	if( FBitSet( flags, ( FPART_BOUNCE|FPART_FRICTION )))
		dst->m_vecLastOrg = dst->m_vecOrigin;

	return true;
}

/*
=================
CL_ExplosionParticles
=================
*/
void CQuakePartSystem :: ExplosionParticles( const Vector &pos )
{
	CQuakePart src;
	int flags;

	if( !g_fRenderInitialized || !m_pAllowParticles->value )
		return;

	flags = (FPART_STRETCH|FPART_BOUNCE|FPART_FRICTION);

	int i;
	for( i = 0; i < 384; i++ )
	{
		src.m_vecOrigin.x = pos.x + RANDOM_LONG( -16, 16 );
		src.m_vecOrigin.y = pos.y + RANDOM_LONG( -16, 16 );
		src.m_vecOrigin.z = pos.z + RANDOM_LONG( -16, 16 );
		src.m_vecVelocity.x = RANDOM_LONG( -256, 256 );
		src.m_vecVelocity.y = RANDOM_LONG( -256, 256 );
		src.m_vecVelocity.z = RANDOM_LONG( -256, 256 );
		src.m_vecAccel.x = src.m_vecAccel.y = 0;
		src.m_vecAccel.z = -60 + RANDOM_FLOAT( -30, 30 );
		src.m_vecColor = Vector( 1, 1, 1 );
		src.m_vecColorVelocity = Vector( 0, 0, 0 );
		src.m_flAlpha = 1.0;
		src.m_flAlphaVelocity = -3.0;
		src.m_flRadius = 0.5 + RANDOM_FLOAT( -0.2, 0.2 );
		src.m_flRadiusVelocity = 0;
		src.m_flLength = 8 + RANDOM_FLOAT( -4, 4 );
		src.m_flLengthVelocity = 8 + RANDOM_FLOAT( -4, 4 );
		src.m_flRotation = 0;
		src.m_flBounceFactor = 0.2;

		if( !AddParticle( &src, m_hSparks, flags))
			return;
	}

	// smoke
	flags = FPART_VERTEXLIGHT;

	for( i = 0; i < 5; i++ )
	{
		src.m_vecOrigin.x = pos.x + RANDOM_FLOAT( -10, 10 );
		src.m_vecOrigin.y = pos.y + RANDOM_FLOAT( -10, 10 );
		src.m_vecOrigin.z = pos.z + RANDOM_FLOAT( -10, 10 );
		src.m_vecVelocity.x = RANDOM_FLOAT( -10, 10 );
		src.m_vecVelocity.y = RANDOM_FLOAT( -10, 10 );
		src.m_vecVelocity.z = RANDOM_FLOAT( -10, 10 ) + RANDOM_FLOAT( -5, 5 ) + 25;
		src.m_vecAccel = Vector( 0, 0, 0 );
		src.m_vecColor = Vector( 0, 0, 0 );
		src.m_vecColorVelocity = Vector( 0.75, 0.75, 0.75 );
		src.m_flAlpha = 0.5;
		src.m_flAlphaVelocity = RANDOM_FLOAT( -0.1, -0.2 );
		src.m_flRadius = 30 + RANDOM_FLOAT( -15, 15 );
		src.m_flRadiusVelocity = 15 + RANDOM_FLOAT( -7.5, 7.5 );
		src.m_flLength = 1;
		src.m_flLengthVelocity = 0;
		src.m_flRotation = RANDOM_LONG( 0, 360 );

		if( !AddParticle( &src, m_hSmoke, flags))
			return;
	}
}

/*
=================
CL_BulletParticles
=================
*/
void CQuakePartSystem :: SparkParticles( const Vector &org, const Vector &dir )
{
	CQuakePart src;

	if( !g_fRenderInitialized || !m_pAllowParticles->value )
		return;

	// sparks
	int flags = (FPART_STRETCH|FPART_BOUNCE|FPART_FRICTION);

	for( int i = 0; i < 16; i++ )
	{
		src.m_vecOrigin.x = org[0] + dir[0] * 2 + RANDOM_FLOAT( -1, 1 );
		src.m_vecOrigin.y = org[1] + dir[1] * 2 + RANDOM_FLOAT( -1, 1 );
		src.m_vecOrigin.z = org[2] + dir[2] * 2 + RANDOM_FLOAT( -1, 1 );
		src.m_vecVelocity.x = dir[0] * 180 + RANDOM_FLOAT( -60, 60 );
		src.m_vecVelocity.y = dir[1] * 180 + RANDOM_FLOAT( -60, 60 );
		src.m_vecVelocity.z = dir[2] * 180 + RANDOM_FLOAT( -60, 60 );
		src.m_vecAccel.x = src.m_vecAccel.y = 0;
		src.m_vecAccel.z = -120 + RANDOM_FLOAT( -60, 60 );
		src.m_vecColor = Vector( 1.0, 1.0f, 1.0f );
		src.m_vecColorVelocity = Vector( 0, 0, 0 );
		src.m_flAlpha = 1.0;
		src.m_flAlphaVelocity = -8.0;
		src.m_flRadius = 0.4 + RANDOM_FLOAT( -0.2, 0.2 );
		src.m_flRadiusVelocity = 0;
		src.m_flLength = 8 + RANDOM_FLOAT( -4, 4 );
		src.m_flLengthVelocity = 8 + RANDOM_FLOAT( -4, 4 );
		src.m_flRotation = 0;
		src.m_flBounceFactor = 0.2;

		if( !AddParticle( &src, m_hSparks, flags))
			return;
	}
}

/*
=================
CL_RicochetSparks
=================
*/
void CQuakePartSystem :: RicochetSparks( const Vector &org, float scale )
{
	CQuakePart src;

	if( !g_fRenderInitialized || !m_pAllowParticles->value )
		return;

	// sparks
	int flags = (FPART_STRETCH|FPART_BOUNCE|FPART_FRICTION);

	for( int i = 0; i < 16; i++ )
	{
		src.m_vecOrigin.x = org[0] + RANDOM_FLOAT( -1, 1 );
		src.m_vecOrigin.y = org[1] + RANDOM_FLOAT( -1, 1 );
		src.m_vecOrigin.z = org[2] + RANDOM_FLOAT( -1, 1 );
		src.m_vecVelocity.x = RANDOM_FLOAT( -60, 60 );
		src.m_vecVelocity.y = RANDOM_FLOAT( -60, 60 );
		src.m_vecVelocity.z = RANDOM_FLOAT( -60, 60 );
		src.m_vecAccel.x = src.m_vecAccel.y = 0;
		src.m_vecAccel.z = -120 + RANDOM_FLOAT( -60, 60 );
		src.m_vecColor = Vector( 1.0, 1.0f, 1.0f );
		src.m_vecColorVelocity = Vector( 0, 0, 0 );
		src.m_flAlpha = 1.0;
		src.m_flAlphaVelocity = -8.0;
		src.m_flRadius = scale + RANDOM_FLOAT( -0.2, 0.2 );
		src.m_flRadiusVelocity = 0;
		src.m_flLength = scale + RANDOM_FLOAT( -0.2, 0.2 );
		src.m_flLengthVelocity = scale + RANDOM_FLOAT( -0.2, 0.2 );
		src.m_flRotation = 0;
		src.m_flBounceFactor = 0.2;

		if( !AddParticle( &src, m_hSparks, flags))
			return;
	}
}

void CQuakePartSystem :: SmokeParticles( const Vector &pos, int count )
{
	CQuakePart src;

	if( !g_fRenderInitialized || !m_pAllowParticles->value )
		return;

	// smoke
	int flags = FPART_VERTEXLIGHT;

	for( int i = 0; i < count; i++ )
	{
		src.m_vecOrigin.x = pos.x + RANDOM_FLOAT( -10, 10 );
		src.m_vecOrigin.y = pos.y + RANDOM_FLOAT( -10, 10 );
		src.m_vecOrigin.z = pos.z + RANDOM_FLOAT( -10, 10 );
		src.m_vecVelocity.x = RANDOM_FLOAT( -10, 10 );
		src.m_vecVelocity.y = RANDOM_FLOAT( -10, 10 );
		src.m_vecVelocity.z = RANDOM_FLOAT( -10, 10 ) + RANDOM_FLOAT( -5, 5 ) + 25;
		src.m_vecAccel = Vector( 0, 0, 0 );
		src.m_vecColor = Vector( 0, 0, 0 );
		src.m_vecColorVelocity = Vector( 0.75, 0.75, 0.75 );
		src.m_flAlpha = 0.5;
		src.m_flAlphaVelocity = RANDOM_FLOAT( -0.1, -0.15 );
		src.m_flRadius = 30 + RANDOM_FLOAT( -15, 15 );
		src.m_flRadiusVelocity = 15 + RANDOM_FLOAT( -7.5, 7.5 );
		src.m_flLength = 1;
		src.m_flLengthVelocity = 0;
		src.m_flRotation = RANDOM_LONG( 0, 360 );

		if( !AddParticle( &src, m_hSmoke, flags))
			return;
	}
}

void CQuakePartSystem :: GunSmoke( const Vector &pos, int count )
{
	CQuakePart src;

	if( !g_fRenderInitialized || !m_pAllowParticles->value )
		return;

	// smoke
	int flags = FPART_VERTEXLIGHT;

	for( int i = 0; i < count; i++ )
	{
		src.m_vecOrigin.x = pos.x + RANDOM_FLOAT( -0.1f, 0.1f );
		src.m_vecOrigin.y = pos.y + RANDOM_FLOAT( -0.1f, 0.1f );
		src.m_vecOrigin.z = pos.z + RANDOM_FLOAT( -0.1f, 0.1f );
		src.m_vecVelocity.x = RANDOM_FLOAT( -5.1f, 5.1f );
		src.m_vecVelocity.y = RANDOM_FLOAT( -5.1f, 5.1f );
		src.m_vecVelocity.z = RANDOM_FLOAT( -5.1f, 5.1f );
		src.m_vecAccel = Vector( 0, 0, 0 );
		src.m_vecColor = Vector( 1.0f, 1.0f, 1.0f );
		src.m_vecColorVelocity = g_vecZero;
		src.m_flAlpha = 0.5;
		src.m_flAlphaVelocity = RANDOM_FLOAT( -0.2f, -0.4f );
		src.m_flRadius = RANDOM_FLOAT( 4.0f, 6.0f );
		src.m_flRadiusVelocity = 2.0f + RANDOM_FLOAT( -0.5, 0.5 );
		src.m_flLength = 1;
		src.m_flLengthVelocity = 0;
		src.m_flRotation = RANDOM_LONG( 0, 360 );

		if( !AddParticle( &src, m_hSmoke, flags))
			return;
	}
}

/*
=================
CL_BulletParticles
=================
*/
void CQuakePartSystem :: BulletParticles( const Vector &org, const Vector &dir )
{
	CQuakePart src;
	int cnt, count;

	if( !g_fRenderInitialized || !m_pAllowParticles->value )
		return;

	count = RANDOM_LONG( 3, 8 );
	cnt = POINT_CONTENTS( (float *)&org );

	if( cnt == CONTENTS_WATER )
		return;

	// sparks
	int flags = (FPART_STRETCH|FPART_BOUNCE|FPART_FRICTION|FPART_ADDITIVE);

	int i;
	for( i = 0; i < count; i++ )
	{
		src.m_vecOrigin.x = org[0] + dir[0] * 2 + RANDOM_FLOAT( -1, 1 );
		src.m_vecOrigin.y = org[1] + dir[1] * 2 + RANDOM_FLOAT( -1, 1 );
		src.m_vecOrigin.z = org[2] + dir[2] * 2 + RANDOM_FLOAT( -1, 1 );
		src.m_vecVelocity.x = dir[0] * 180 + RANDOM_FLOAT( -60, 60 );
		src.m_vecVelocity.y = dir[1] * 180 + RANDOM_FLOAT( -60, 60 );
		src.m_vecVelocity.z = dir[2] * 180 + RANDOM_FLOAT( -60, 60 );
		src.m_vecAccel.x = src.m_vecAccel.y = 0;
		src.m_vecAccel.z = -120 + RANDOM_FLOAT( -60, 60 );
		src.m_vecColor = Vector( 1.0, 1.0f, 1.0f );
		src.m_vecColorVelocity = Vector( 0, 0, 0 );
		src.m_flAlpha = 1.0;
		src.m_flAlphaVelocity = -8.0;
		src.m_flRadius = 0.4 + RANDOM_FLOAT( -0.2, 0.2 );
		src.m_flRadiusVelocity = 0;
		src.m_flLength = 8 + RANDOM_FLOAT( -4, 4 );
		src.m_flLengthVelocity = 8 + RANDOM_FLOAT( -4, 4 );
		src.m_flRotation = 0;
		src.m_flBounceFactor = 0.2;

		if( !AddParticle( &src, m_hSparks, flags))
			return;
	}

	// smoke
	flags = FPART_VERTEXLIGHT;

	for( i = 0; i < 3; i++ )
	{
		src.m_vecOrigin.x = org[0] + dir[0] * 5 + RANDOM_FLOAT( -1, 1 );
		src.m_vecOrigin.y = org[1] + dir[1] * 5 + RANDOM_FLOAT( -1, 1 );
		src.m_vecOrigin.z = org[2] + dir[2] * 5 + RANDOM_FLOAT( -1, 1 );
		src.m_vecVelocity.x = RANDOM_FLOAT( -2.5, 2.5 );
		src.m_vecVelocity.y = RANDOM_FLOAT( -2.5, 2.5 );
		src.m_vecVelocity.z = RANDOM_FLOAT( -2.5, 2.5 ) + (25 + RANDOM_FLOAT( -5, 5 ));
		src.m_vecAccel = Vector( 0, 0, 0 );
		src.m_vecColor = Vector( 0.4, 0.4, 0.4 );
		src.m_vecColorVelocity = Vector( 0.2, 0.2, 0.2 );
		src.m_flAlpha = 0.5;
		src.m_flAlphaVelocity = -(0.4 + RANDOM_FLOAT( 0, 0.2 ));
		src.m_flRadius = 3 + RANDOM_FLOAT( -1.5, 1.5 );
		src.m_flRadiusVelocity = 5 + RANDOM_FLOAT( -2.5, 2.5 );
		src.m_flLength = 1;
		src.m_flLengthVelocity = 0;
		src.m_flRotation = RANDOM_LONG( 0, 360 );

		if( !AddParticle( &src, m_hSmoke, flags))
			return;
	}
}
/*
================
R_GunSmoke

facade for the client code
================
*/
void R_GunSmoke( const Vector &pos, int count )
{
	g_pParticles.GunSmoke( pos, count );
}

void R_ParticleEffect( const char *name, const Vector &pos, const Vector &normal )
{
	g_pParticles.CreateEffect( name, pos, normal );
}
