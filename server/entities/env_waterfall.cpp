/*
env_waterfall.cpp - water that falls from an edge, see client/render/gl_waterfall.cpp
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "user_messages.h"

extern DLL_GLOBAL BOOL g_fGameOver;

#define SF_WATERFALL_START_OFF	1
#define WATERFALL_GRAVITY		800.0f	// same value in gl_waterfall.cpp
#define WATERFALL_MAX_DROP		4096.0f

// The origin is the middle of the edge, the yaw the direction the water is thrown.
class CEnvWaterfall : public CPointEntity
{
	DECLARE_CLASS( CEnvWaterfall, CPointEntity );
public:
	void Spawn( void );
	void Precache( void );
	void Activate( void );
	void KeyValue( KeyValueData *pkvd );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void UpdateOnRemove( void );
	void SendInitialState( CBaseEntity *pPlayer );
	STATE GetState( void ) { return m_bActive ? STATE_ON : STATE_OFF; }

	DECLARE_DATADESC();

private:
	float	MeasureDrop( void );
	Vector	LandingPoint( void ) const;
	void	Send( CBaseEntity *pPlayer );
	void	Sound( bool on );
	void	SoundThink( void ) { Sound( true ); }

	float	m_flWidth = 64.0f, m_flHeight = 0.0f, m_flSpeed = 60.0f;
	float	m_flDensity = 1.0f, m_flMist = 1.0f, m_flDrop = 0.0f;
	bool	m_bActive = false;
	string_t	m_iszSound;
};

LINK_ENTITY_TO_CLASS( env_waterfall, CEnvWaterfall );

BEGIN_DATADESC( CEnvWaterfall )
	DEFINE_KEYFIELD( m_flWidth, FIELD_FLOAT, "width" ),
	DEFINE_KEYFIELD( m_flHeight, FIELD_FLOAT, "height" ),
	DEFINE_KEYFIELD( m_flSpeed, FIELD_FLOAT, "flowspeed" ),
	DEFINE_KEYFIELD( m_flDensity, FIELD_FLOAT, "density" ),
	DEFINE_KEYFIELD( m_flMist, FIELD_FLOAT, "mist" ),
	DEFINE_KEYFIELD( m_iszSound, FIELD_STRING, "sound" ),
	DEFINE_FIELD( m_flDrop, FIELD_FLOAT ),
	DEFINE_FIELD( m_bActive, FIELD_BOOLEAN ),
	DEFINE_FUNCTION( SoundThink ),
END_DATADESC()

void CEnvWaterfall::KeyValue( KeyValueData *pkvd )
{
	pkvd->fHandled = TRUE;

	if( FStrEq( pkvd->szKeyName, "width" ))
		m_flWidth = bound( 8.0f, Q_atof( pkvd->szValue ), 2048.0f );
	else if( FStrEq( pkvd->szKeyName, "height" ))
		m_flHeight = bound( 0.0f, Q_atof( pkvd->szValue ), WATERFALL_MAX_DROP );
	else if( FStrEq( pkvd->szKeyName, "flowspeed" ))
		m_flSpeed = bound( 0.0f, Q_atof( pkvd->szValue ), 600.0f );
	else if( FStrEq( pkvd->szKeyName, "density" ))
		m_flDensity = bound( 0.1f, Q_atof( pkvd->szValue ), 1.0f );
	else if( FStrEq( pkvd->szKeyName, "mist" ))
		m_flMist = bound( 0.0f, Q_atof( pkvd->szValue ), 2.0f );
	else if( FStrEq( pkvd->szKeyName, "sound" ))
		m_iszSound = ALLOC_STRING( pkvd->szValue );
	else
	{
		pkvd->fHandled = FALSE;
		BaseClass::KeyValue( pkvd );
	}
}

void CEnvWaterfall::Precache( void )
{
	if( !FStringNull( m_iszSound ))
		PRECACHE_SOUND( STRING( m_iszSound ));
}

void CEnvWaterfall::Spawn( void )
{
	Precache();
	pev->solid = SOLID_NOT;
	pev->effects |= EF_NODRAW;
	m_bActive = !FBitSet( pev->spawnflags, SF_WATERFALL_START_OFF );
}

void CEnvWaterfall::Activate( void )
{
	BaseClass::Activate();

	// all brush entities are in place now
	if( m_flDrop <= 0.0f )
		m_flDrop = m_flHeight > 0.0f ? m_flHeight : MeasureDrop();

	if( m_bActive )
	{
		SetThink( &CEnvWaterfall::SoundThink );
		SetNextThink( 0.5f );
	}
}

// follows the water down to the ground or to the surface of a liquid
float CEnvWaterfall::MeasureDrop( void )
{
	UTIL_MakeVectors( Vector( 0.0f, pev->angles.y, 0.0f ));
	const Vector forward = gpGlobals->v_forward;
	const Vector lip = GetAbsOrigin();
	Vector from = lip + forward * 2.0f - Vector( 0.0f, 0.0f, 2.0f );

	for( float t = 0.05f; t < 4.0f; t += 0.05f )
	{
		const Vector to = lip + forward * ( 2.0f + m_flSpeed * t ) - Vector( 0.0f, 0.0f, 2.0f + 0.5f * WATERFALL_GRAVITY * t * t );
		TraceResult tr;
		UTIL_TraceLine( from, to, ignore_monsters, edict(), &tr );

		const Vector end = tr.flFraction < 1.0f ? tr.vecEndPos : to;
		const int contents = UTIL_PointContents( end );

		if( contents == CONTENTS_WATER || contents == CONTENTS_SLIME || contents == CONTENTS_LAVA )
		{
			// the surface is somewhere between the two points
			Vector air = from, liquid = end;
			for( int i = 0; i < 8; i++ )
			{
				const Vector middle = ( air + liquid ) * 0.5f;
				if( UTIL_PointContents( middle ) == contents )
					liquid = middle;
				else air = middle;
			}
			return lip.z - liquid.z;
		}

		if( tr.flFraction < 1.0f )
			return lip.z - tr.vecEndPos.z;

		if( lip.z - to.z >= WATERFALL_MAX_DROP )
			break;
		from = to;
	}
	return WATERFALL_MAX_DROP;
}

Vector CEnvWaterfall::LandingPoint( void ) const
{
	UTIL_MakeVectors( Vector( 0.0f, pev->angles.y, 0.0f ));
	const float time = sqrt( 2.0f * m_flDrop / WATERFALL_GRAVITY );
	return GetAbsOrigin() + gpGlobals->v_forward * ( m_flSpeed * time ) - Vector( 0.0f, 0.0f, m_flDrop );
}

void CEnvWaterfall::Sound( bool on )
{
	if( FStringNull( m_iszSound ))
		return;

	// where the water hits, that is where it is loud
	UTIL_EmitAmbientSound( edict(), LandingPoint(), STRING( m_iszSound ), on ? 1.0f : 0.0f, ATTN_NORM, on ? 0 : SND_STOP, PITCH_NORM );
}

void CEnvWaterfall::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if( !ShouldToggle( useType, m_bActive ))
		return;

	m_bActive = !m_bActive;
	Sound( m_bActive );
	Send( NULL );
}

void CEnvWaterfall::UpdateOnRemove( void )
{
	if( m_bActive && !g_fGameOver )
	{
		m_bActive = false;
		Send( NULL );
		if( !FStringNull( m_iszSound ))
			UTIL_EmitAmbientSound( edict(), GetAbsOrigin(), STRING( m_iszSound ), 0.0f, 0.0f, SND_STOP, 0 );
	}
	BaseClass::UpdateOnRemove();
}

void CEnvWaterfall::SendInitialState( CBaseEntity *pPlayer )
{
	if( m_bActive )
		Send( pPlayer );
}

void CEnvWaterfall::Send( CBaseEntity *pPlayer )
{
	MESSAGE_BEGIN( pPlayer ? MSG_ONE : MSG_ALL, gmsgWaterfall, NULL, pPlayer ? pPlayer->edict() : NULL );
		WRITE_SHORT( entindex( ));
		WRITE_BYTE( m_bActive );
		if( m_bActive )
		{
			const Vector origin = GetAbsOrigin();
			WRITE_COORD( origin.x );
			WRITE_COORD( origin.y );
			WRITE_COORD( origin.z );
			WRITE_SHORT( pev->angles.y );
			WRITE_SHORT( m_flWidth );
			WRITE_SHORT( m_flDrop );
			WRITE_SHORT( m_flSpeed );
			WRITE_BYTE( m_flDensity * 255.0f );
			WRITE_BYTE( m_flMist * 127.0f );
			// rendercolor 0 0 0 means white
			Vector color = pev->rendercolor;
			if( color == g_vecZero )
				color = Vector( 255.0f, 255.0f, 255.0f );
			WRITE_BYTE( color.x );
			WRITE_BYTE( color.y );
			WRITE_BYTE( color.z );
		}
	MESSAGE_END();
}
