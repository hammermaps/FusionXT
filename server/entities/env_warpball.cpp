/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/

#include "env_warpball.h"
#include "beam.h"
#include "env_sprite.h"
#include "entity_sounds.h"
#include "soundent.h"
#include "visuals.h"

LINK_ENTITY_TO_CLASS( env_warpball, CEnvWarpBall );
LINK_ENTITY_TO_CLASS( effect_warpball, CEnvWarpBall );	// name of Half-Life: Decay

static const sound_script_default_t SOUND_START = { "WarpBall.Start", CHAN_BODY,
	{ "debris/beamstart2.wav" } };
static const sound_script_default_t SOUND_FLASH = { "WarpBall.Flash", CHAN_ITEM,
	{ "debris/beamstart7.wav" } };

BEGIN_DATADESC( CEnvWarpBall )
	DEFINE_FIELD( vecOrigin, FIELD_POSITION_VECTOR ),
	DEFINE_FIELD( m_flAmplitude, FIELD_FLOAT ),
	DEFINE_FIELD( m_flFrequency, FIELD_FLOAT ),
	DEFINE_FIELD( m_flDuration, FIELD_FLOAT ),
	DEFINE_FIELD( m_flVolume, FIELD_FLOAT ),
	DEFINE_FIELD( m_flAiSoundDuration, FIELD_FLOAT ),
	DEFINE_FIELD( m_flAmt2, FIELD_FLOAT ),
	DEFINE_FIELD( m_flScale2, FIELD_FLOAT ),
	DEFINE_FIELD( m_flFramerate2, FIELD_FLOAT ),
	DEFINE_FIELD( m_iBeamCount, FIELD_INTEGER ),
	DEFINE_FIELD( m_iAiSound, FIELD_INTEGER ),
	DEFINE_FIELD( m_vecBeamColor, FIELD_VECTOR ),
	DEFINE_FIELD( m_vecColor2, FIELD_VECTOR ),
	DEFINE_FIELD( m_iszModel2, FIELD_STRING ),
END_DATADESC()

void CEnvWarpBall :: KeyValue( KeyValueData *pkvd )
{
	static const struct
	{
		const char *key;
		float CEnvWarpBall::*field;
	} numbers[] =
	{
		{ "amplitude", &CEnvWarpBall::m_flAmplitude },
		{ "frequency", &CEnvWarpBall::m_flFrequency },
		{ "duration", &CEnvWarpBall::m_flDuration },
		{ "volume", &CEnvWarpBall::m_flVolume },
		{ "aisound_duration", &CEnvWarpBall::m_flAiSoundDuration },
		{ "renderamt2", &CEnvWarpBall::m_flAmt2 },
		{ "scale2", &CEnvWarpBall::m_flScale2 },
		{ "framerate2", &CEnvWarpBall::m_flFramerate2 },
	};
	for( const auto &number : numbers )
	{
		if( FStrEq( pkvd->szKeyName, number.key ))
		{
			this->*number.field = atof( KeyNumber( pkvd ));
			pkvd->fHandled = TRUE;
			return;
		}
	}

	if( FStrEq( pkvd->szKeyName, "beamcount" ))
	{
		m_iBeamCount = atoi( KeyNumber( pkvd ));
		pkvd->fHandled = TRUE;
	}
	else if( FStrEq( pkvd->szKeyName, "aisound" ))
	{
		m_iAiSound = atoi( KeyNumber( pkvd ));
		pkvd->fHandled = TRUE;
	}
	else if( FStrEq( pkvd->szKeyName, "beamcolor" ))
	{
		UTIL_StringToVector( (float *)m_vecBeamColor, pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if( FStrEq( pkvd->szKeyName, "rendercolor2" ))
	{
		UTIL_StringToVector( (float *)m_vecColor2, pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if( FStrEq( pkvd->szKeyName, "model2" ))
	{
		m_iszModel2 = ALLOC_STRING( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "radius"))
	{
		pev->button = atoi( KeyNumber( pkvd ));
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "warp_target"))
	{
		pev->message = ALLOC_STRING(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "damage_delay"))
	{
		pev->frags = atof( KeyNumber( pkvd ));
		pkvd->fHandled = TRUE;
	}
	else
		CBaseEntity::KeyValue( pkvd );
}

void CEnvWarpBall::Precache( void )
{
	PRECACHE_MODEL( "sprites/lgtning.spr" );
	PRECACHE_MODEL( "sprites/Fexplo1.spr" );
	if( pev->model )
		PRECACHE_MODEL( STRING( pev->model ));
	if( m_iszModel2 )
		PRECACHE_MODEL( STRING( m_iszModel2 ));

	PrecacheSoundScript( SOUND_START );
	PrecacheSoundScript( SOUND_FLASH );
	for( string_t sound : { pev->noise1, pev->noise2 } )
	{
		if( sound )
			UTIL_PrecacheSound( STRING( sound ));
	}
}

void CEnvWarpBall::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	CBaseEntity *pTarget = UTIL_FindEntityByTargetname( NULL, STRING( pev->message ));
	CBaseEntity *pSource = pTarget ? pTarget : this;

	PlayAt( pSource->GetAbsOrigin(), pSource );
}

void CEnvWarpBall::PlayAt( const Vector &origin, CBaseEntity *pSource )
{
	int iTimes = 0;
	int iDrawn = 0;
	TraceResult tr;

	const float radius = pev->button > 0 ? pev->button : 192;
	const float volume = m_flVolume > 0.0f && m_flVolume <= 1.0f ? m_flVolume : 1.0f;
	const bool silent = FBitSet( pev->spawnflags, SF_WARPBALL_NOSOUND );
	// sounds of the map come in place of both usual ones
	const bool ownSounds = pev->noise1 || pev->noise2 || m_flVolume > 0.0f || m_iSoundRadius;
	auto emit = [&]( string_t own, const char *usual )
	{
		const char *sample = own ? STRING( own ) : usual;
		if( sample )
			UTIL_EmitAmbientSound( pSource->edict(), origin, sample, volume, m_iSoundRadius ? GetSoundAttenuation() : ATTN_NORM, 0, PITCH_NORM );
	};

	vecOrigin = origin;
	if( !silent )
	{
		if( ownSounds )
		{
			emit( pev->noise1, "debris/beamstart2.wav" );
			emit( pev->noise2, pev->noise1 ? NULL : "debris/beamstart7.wav" );
		}
		else
		{
			pSource->EmitSoundScript( "WarpBall.Start" );
			pSource->EmitSoundScript( "WarpBall.Flash" );
		}
	}

	if( !FBitSet( pev->spawnflags, SF_WARPBALL_NOSHAKE ))
		UTIL_ScreenShake( vecOrigin, m_flAmplitude > 0.0f ? m_flAmplitude : 6.0f, m_flFrequency > 0.0f ? m_flFrequency : 160.0f,
			m_flDuration > 0.0f ? m_flDuration : 1.0f, pev->button );

	const Vector color = pev->rendercolor != g_vecZero ? Vector( pev->rendercolor ) : Vector( 77, 210, 130 );
	const float scale = pev->scale > 0.0f ? pev->scale : 1.0f;
	const float framerate = pev->framerate > 0.0f ? pev->framerate : 18.0f;
	const float amount = pev->renderamt > 0.0f ? pev->renderamt : 255.0f;
	auto flash = [&]( const char *model, const Vector &tint, float alpha, float size, float rate )
	{
		CSprite *pSpr = CSprite::SpriteCreate( model, vecOrigin, TRUE );
		// a child of the warpball itself would not be drawn, as it has no model
		if( m_hParent != NULL )
			pSpr->SetParent( (CBaseEntity *)m_hParent );
		pSpr->AnimateAndDie( rate );
		pSpr->SetTransparency( pev->rendermode ? pev->rendermode : kRenderGlow, tint.x, tint.y, tint.z, alpha,
			pev->renderfx ? pev->renderfx : kRenderFxNoDissipation );
		pSpr->SetScale( size );
	};

	flash( pev->model ? STRING( pev->model ) : "sprites/Fexplo1.spr", color, amount, scale, framerate );
	if( m_iszModel2 )
		flash( STRING( m_iszModel2 ), m_vecColor2 != g_vecZero ? m_vecColor2 : color, m_flAmt2 > 0.0f ? m_flAmt2 : amount,
			m_flScale2 > 0.0f ? m_flScale2 : scale, m_flFramerate2 > 0.0f ? m_flFramerate2 : framerate );

	if( FBitSet( pev->spawnflags, SF_WARPBALL_DYNLIGHT ))
	{
		const visual_t light = visual_default_t( "" ).Color( color.x, color.y, color.z ).Radius( 200.0f * scale ).Life( 1.5f ).visual;
		SendVisualLight( vecOrigin, &light );
	}

	if( m_iAiSound )
		CSoundEnt::InsertSound( m_iAiSound, vecOrigin, radius, m_flAiSoundDuration > 0.0f ? m_flAiSoundDuration : 0.3f );

	const Vector beamColor = m_vecBeamColor != g_vecZero ? m_vecBeamColor : Vector( 20, 243, 20 );
	const int iBeams = m_iBeamCount > 0 ? RANDOM_LONG( m_iBeamCount / 2, m_iBeamCount ) : RANDOM_LONG( 20, 40 );
	while (iDrawn < iBeams && iTimes < (iBeams * 3))
	{
		const Vector vecDest = radius * (Vector(RANDOM_FLOAT(-1,1), RANDOM_FLOAT(-1,1), RANDOM_FLOAT(-1,1)).Normalize());
		UTIL_TraceLine( vecOrigin, vecOrigin + vecDest, ignore_monsters, NULL, &tr);
		if (tr.flFraction != 1.0)
		{
			// we hit something.
			iDrawn++;
			CBeam *pBeam = CBeam::BeamCreate("sprites/lgtning.spr", 200);
			pBeam->PointsInit( vecOrigin, tr.vecEndPos );
			pBeam->SetColor( beamColor.x, beamColor.y, beamColor.z );
			pBeam->SetNoise( 65 );
			pBeam->SetBrightness( 220 );
			pBeam->SetWidth( 30 );
			pBeam->SetScrollRate( 35 );
			pBeam->SetThink( &CBeam:: SUB_Remove );
			pBeam->pev->nextthink = gpGlobals->time + RANDOM_FLOAT(0.5, 1.6);
		}
		iTimes++;
	}
	pev->nextthink = gpGlobals->time + pev->frags;
}

void CEnvWarpBall::Think( void )
{
	SUB_UseTargets( this, USE_TOGGLE, 0);
 
	if ( pev->spawnflags & SF_KILL_CENTER )
	{
		CBaseEntity *pMonster = NULL;

		while ((pMonster = UTIL_FindEntityInSphere( pMonster, vecOrigin, 72 )) != NULL)
		{
			if ( FBitSet( pMonster->pev->flags, FL_MONSTER ) || FClassnameIs( pMonster->pev, "player"))
				pMonster->TakeDamage ( pev, pev, 100, DMG_GENERIC );
		}
	}
	if ( pev->spawnflags & SF_REMOVE_ON_FIRE ) UTIL_Remove( this );
}
