/*
env_energywave.cpp - a wall of energy which runs outwards in all directions

It hits everything it reaches: a player is blinded in its colour, hears it and feels the
pressure; with "damage" it hurts. The client draws it (client/render/gl_energywave.cpp).
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "user_messages.h"
#include "entity_sounds.h"
#include "shake.h"

#define SF_ENERGYWAVE_ONCE	1

static const sound_script_default_t ENERGYWAVE_START = { "EnergyWave.Start", CHAN_STATIC, { "player/energywave_start.wav" }, 100.0f, 1.0f, ATTN_NORM };
static const sound_script_default_t ENERGYWAVE_HIT = { "EnergyWave.Hit", CHAN_STATIC, { "player/energywave_hit.wav" }, 100.0f, 1.0f, ATTN_NORM };

static const sound_script_default_t ENERGYWAVE_HUGE = { "EnergyWave.StartHuge", CHAN_STATIC, { "player/energywave_start.wav" }, 70.0f, 1.0f, ATTN_NONE };

class CEnvEnergyWave : public CPointEntity
{
	DECLARE_CLASS( CEnvEnergyWave, CPointEntity );
public:
	void Precache( void );
	void Spawn( void );
	void KeyValue( KeyValueData *pkvd );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void RunThink( void );

	DECLARE_DATADESC();

private:
	float	Radius( void ) { return m_flRadius > 0.0f ? m_flRadius : 1000.0f; }
	float	Speed( void ) { return m_flSpeed > 0.0f ? m_flSpeed : 700.0f; }
	Vector	Color( void ) { return pev->rendercolor == g_vecZero ? Vector( 64, 255, 96 ) : pev->rendercolor; }
	bool	Reached( CBaseEntity *pOther, float from, float to );
	void	Hit( CBaseEntity *pOther );

	float	m_flRadius;
	float	m_flSpeed;
	float	m_flHeight;	// of a wall standing on the origin, 0: a sphere
	float	m_flDamage;
	float	m_flBlind = 1.5f;	// seconds
	float	m_flBlindAlpha = 160.0f;
	float	m_flPressure = 1.0f;
	float	m_flOpacity = 1.0f;
	float	m_flColumn;
	float	m_flCore;
	float	m_flDust = 1.0f;
	float	m_flLight = 1.0f;
	float	m_flShake;
	float	m_flStart;
	float	m_flReached;
	EHANDLE	m_hUser;
};

LINK_ENTITY_TO_CLASS( env_energywave, CEnvEnergyWave );

BEGIN_DATADESC( CEnvEnergyWave )
	DEFINE_KEYFIELD( m_flRadius, FIELD_FLOAT, "radius" ),
	DEFINE_KEYFIELD( m_flSpeed, FIELD_FLOAT, "speed" ),
	DEFINE_KEYFIELD( m_flHeight, FIELD_FLOAT, "height" ),
	DEFINE_KEYFIELD( m_flDamage, FIELD_FLOAT, "damage" ),
	DEFINE_KEYFIELD( m_flBlind, FIELD_FLOAT, "blind" ),
	DEFINE_KEYFIELD( m_flBlindAlpha, FIELD_FLOAT, "blindalpha" ),
	DEFINE_KEYFIELD( m_flPressure, FIELD_FLOAT, "pressure" ),
	DEFINE_KEYFIELD( m_flOpacity, FIELD_FLOAT, "opacity" ),
	DEFINE_KEYFIELD( m_flColumn, FIELD_FLOAT, "column" ),
	DEFINE_KEYFIELD( m_flCore, FIELD_FLOAT, "core" ),
	DEFINE_KEYFIELD( m_flDust, FIELD_FLOAT, "dust" ),
	DEFINE_KEYFIELD( m_flLight, FIELD_FLOAT, "light" ),
	DEFINE_KEYFIELD( m_flShake, FIELD_FLOAT, "shake" ),
	DEFINE_FIELD( m_flStart, FIELD_TIME ),
	DEFINE_FIELD( m_flReached, FIELD_FLOAT ),
	DEFINE_FIELD( m_hUser, FIELD_EHANDLE ),
	DEFINE_FUNCTION( RunThink ),
END_DATADESC()

void CEnvEnergyWave::KeyValue( KeyValueData *pkvd )
{
	const struct { const char *name; float &value; } keys[] =
	{
		{ "radius", m_flRadius }, { "speed", m_flSpeed }, { "height", m_flHeight }, { "damage", m_flDamage },
		{ "blind", m_flBlind }, { "blindalpha", m_flBlindAlpha }, { "pressure", m_flPressure },
		{ "opacity", m_flOpacity }, { "column", m_flColumn }, { "core", m_flCore }, { "dust", m_flDust }, { "light", m_flLight }, { "shake", m_flShake },
	};

	for( const auto &key : keys )
	{
		if( FStrEq( pkvd->szKeyName, key.name ))
		{
			key.value = Q_atof( pkvd->szValue );
			pkvd->fHandled = TRUE;
			return;
		}
	}
	BaseClass::KeyValue( pkvd );
}

void CEnvEnergyWave::Precache( void )
{
	PrecacheSoundScript( ENERGYWAVE_START );
	PrecacheSoundScript( ENERGYWAVE_HIT );
	PrecacheSoundScript( ENERGYWAVE_HUGE );
}

void CEnvEnergyWave::Spawn( void )
{
	Precache();
}

void CEnvEnergyWave::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if( m_flStart > 0.0f )
		return;	// still running

	m_flStart = gpGlobals->time;
	m_flReached = 0.0f;
	m_hUser = pActivator;
	// a huge one is heard everywhere
	EmitSoundScript( Radius() > 3000.0f ? ENERGYWAVE_HUGE.name : ENERGYWAVE_START.name );

	const Vector origin = GetAbsOrigin();
	const Vector color = Color();
	MESSAGE_BEGIN( MSG_ALL, gmsgEnergyWave );
		WRITE_COORD( origin.x );
		WRITE_COORD( origin.y );
		WRITE_COORD( origin.z );
		WRITE_SHORT( (int)bound( 16.0f, Radius(), 32000.0f ));
		WRITE_SHORT( (int)bound( 16.0f, Speed(), 32000.0f ));
		WRITE_SHORT( (int)bound( 0.0f, m_flHeight, 32000.0f ));
		WRITE_BYTE( (int)color.x );
		WRITE_BYTE( (int)color.y );
		WRITE_BYTE( (int)color.z );
		WRITE_BYTE( (int)( bound( 0.0f, m_flOpacity, 1.0f ) * 255.0f ));
		WRITE_SHORT( (int)bound( 0.0f, m_flColumn, 32000.0f ));
		WRITE_SHORT( (int)bound( 0.0f, m_flCore, 32000.0f ));
		WRITE_BYTE( (int)( bound( 0.0f, m_flDust, 2.0f ) * 100.0f ));
		WRITE_BYTE( (int)( bound( 0.0f, m_flLight, 5.0f ) * 50.0f ));
	MESSAGE_END();

	// a huge wave shakes the ground for as long as it runs
	if( m_flShake > 0.0f )
		UTIL_ScreenShake( origin, m_flShake, 100.0f, Radius() / Speed(), Radius() * 2.0f, true );

	SetThink( &CEnvEnergyWave::RunThink );
	SetNextThink( 0.0f );
}

// the front passed it since the last look, and no wall is in the way
bool CEnvEnergyWave::Reached( CBaseEntity *pOther, float from, float to )
{
	const Vector origin = GetAbsOrigin();
	const Vector center = pOther->Center();
	Vector offset = center - origin;

	if( m_flHeight > 0.0f )
	{
		if( pOther->pev->absmax.z < origin.z - 16.0f || pOther->pev->absmin.z > origin.z + m_flHeight )
			return false;
		offset.z = 0.0f;
	}

	const float distance = offset.Length();
	if( distance < from || distance >= to )
		return false;

	TraceResult trace;
	UTIL_TraceLine( origin, center, ignore_monsters, const_cast<edict_t *>( edict( )), &trace );
	return trace.flFraction >= 1.0f;
}

void CEnvEnergyWave::Hit( CBaseEntity *pOther )
{
	if( pOther->IsPlayer( ))
	{
		if( m_flBlind > 0.0f )
			UTIL_ScreenFade( pOther, Color(), m_flBlind * 0.8f, m_flBlind * 0.2f, (int)bound( 0.0f, m_flBlindAlpha, 255.0f ), FFADE_IN );
		pOther->EmitSoundScript( ENERGYWAVE_HIT.name );
		UTIL_PressureWave( pOther->Center(), m_flPressure );
	}

	if( m_flDamage > 0.0f && pOther->pev->takedamage != DAMAGE_NO )
		pOther->TakeDamage( pev, pev, m_flDamage, DMG_ENERGYBEAM );
}

void CEnvEnergyWave::RunThink( void )
{
	const float front = Q_min( Speed() * ( gpGlobals->time - m_flStart ), Radius( ));

	CBaseEntity *pOther = NULL;
	while(( pOther = UTIL_FindEntityInSphere( pOther, GetAbsOrigin(), front + 64.0f )) != NULL )
	{
		if(( pOther->IsPlayer() || pOther->MyMonsterPointer() || pOther->pev->takedamage != DAMAGE_NO ) && Reached( pOther, m_flReached, front ))
			Hit( pOther );
	}
	m_flReached = front;

	if( front < Radius( ))
	{
		SetNextThink( 0.05f );
		return;
	}

	// it is gone: tell the map
	m_flStart = 0.0f;
	DontThink();
	SUB_UseTargets( m_hUser, USE_TOGGLE, 0 );
	if( FBitSet( pev->spawnflags, SF_ENERGYWAVE_ONCE ))
		UTIL_Remove( this );
}
