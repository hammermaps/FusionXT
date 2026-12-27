/*
env_thunderbolt.cpp - strokes of lightning: by the weather, at a place or in a volume

A stroke hurts what is near, leaves a burnt spot and a fire which goes on hurting.
The client draws it (client/render/gl_lightning.cpp).
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "weapons.h"
#include "user_messages.h"
#include "lightning.h"
#include "lightning_params.h"

#define SF_LIGHTNING_START_OFF	1
#define SF_LIGHTNING_NO_SCORCH	2

static constexpr float FIRE_RADIUS = 48.0f;
static constexpr float FIRE_STEP = 0.5f;
static constexpr float FIRE_DAMAGE = 5.0f;	// each step
static constexpr float SKY_SEARCH = 4096.0f;

static void SendLightning( CBaseEntity *pPlayer, const Vector &ground, const Vector &top, int parts, float fireTime, int seed )
{
	MESSAGE_BEGIN( pPlayer ? MSG_ONE : MSG_ALL, gmsgLightning, NULL, pPlayer ? pPlayer->edict() : NULL );
		WRITE_COORD( ground.x );
		WRITE_COORD( ground.y );
		WRITE_COORD( ground.z );
		WRITE_COORD( top.x );
		WRITE_COORD( top.y );
		WRITE_COORD( top.z );
		WRITE_BYTE( parts );
		WRITE_BYTE( (int)bound( 0.0f, fireTime * 2.0f, 255.0f ));
		WRITE_SHORT( seed );
	MESSAGE_END();
}

// the burning spot
class CLightningFire : public CPointEntity
{
	DECLARE_CLASS( CLightningFire, CPointEntity );
public:
	void Spawn( void )
	{
		pev->solid = SOLID_NOT;
		SetThink( &CLightningFire::BurnThink );
		SetNextThink( FIRE_STEP );
	}

	void Start( float seconds, int seed )
	{
		pev->dmgtime = gpGlobals->time + seconds;
		pev->impulse = seed;
		SendLightning( NULL, GetAbsOrigin(), GetAbsOrigin(), LIGHTNING_FIRE, seconds, seed );
	}

	void SendInitialState( CBaseEntity *pPlayer )
	{
		if( pev->dmgtime > gpGlobals->time )
			SendLightning( pPlayer, GetAbsOrigin(), GetAbsOrigin(), LIGHTNING_FIRE, pev->dmgtime - gpGlobals->time, pev->impulse );
	}

	void BurnThink( void )
	{
		if( gpGlobals->time >= pev->dmgtime )
		{
			UTIL_Remove( this );
			return;
		}
		::RadiusDamage( GetAbsOrigin() + Vector( 0.0f, 0.0f, 12.0f ), pev, pev, FIRE_DAMAGE, FIRE_RADIUS, CLASS_NONE, DMG_BURN );
		SetNextThink( FIRE_STEP );
	}

	DECLARE_DATADESC();
};

LINK_ENTITY_TO_CLASS( lightning_fire, CLightningFire );

BEGIN_DATADESC( CLightningFire )
	DEFINE_FUNCTION( BurnThink ),
END_DATADESC()

void Lightning_Precache( void )
{
	PRECACHE_SOUND( "weather/thunder_close.wav" );
	PRECACHE_SOUND( "weather/thunder_mid.wav" );
	PRECACHE_SOUND( "weather/thunder_far.wav" );
}

void Lightning_Strike( const Vector &ground, const Vector &top, const lightning_hit_t &hit )
{
	const int seed = RANDOM_LONG( 0, 0x7FFF );
	SendLightning( NULL, ground, top, LIGHTNING_BOLT, 0.0f, seed );

	CBaseEntity *pWorld = CBaseEntity::Instance( INDEXENT( 0 ));
	if( hit.damage > 0.0f )
	{
		::RadiusDamage( ground + Vector( 0.0f, 0.0f, 8.0f ), pWorld->pev, pWorld->pev, hit.damage, hit.damageRadius, CLASS_NONE,
			DMG_SHOCK | DMG_BURN );
	}

	const bool water = UTIL_PointContents( ground + Vector( 0.0f, 0.0f, 1.0f )) == CONTENTS_WATER;
	if( water )
		return;

	if( hit.scorch )
	{
		TraceResult tr;
		UTIL_TraceLine( ground + Vector( 0.0f, 0.0f, 16.0f ), ground - Vector( 0.0f, 0.0f, 16.0f ), ignore_monsters, NULL, &tr );
		if( tr.flFraction < 1.0f )
			UTIL_TraceCustomDecal( &tr, "burnhole", RANDOM_FLOAT( 0.0f, 360.0f ));
	}

	if( hit.fireTime > 0.0f )
	{
		CLightningFire *pFire = GetClassPtr(( CLightningFire * )NULL );
		pFire->pev->classname = MAKE_STRING( "lightning_fire" );
		UTIL_SetOrigin( pFire, ground );
		pFire->Spawn();
		pFire->Start( hit.fireTime, seed );
	}
}

// the sky straight above the place, false under a roof or inside of something
static bool FindSky( const Vector &place, Vector &sky )
{
	if( UTIL_PointContents( place ) == CONTENTS_SOLID )
		return false;
	TraceResult tr;
	UTIL_TraceLine( place, place + Vector( 0.0f, 0.0f, SKY_SEARCH ), ignore_monsters, NULL, &tr );
	if( tr.fStartSolid )
		return false;
	// a BSP30 map stops in front of the sky, a PXWM one inside of it
	const Vector above( 0.0f, 0.0f, 2.0f );
	if( UTIL_PointContents( tr.vecEndPos + above ) != CONTENTS_SKY && UTIL_PointContents( tr.vecEndPos - above ) != CONTENTS_SKY )
		return false;
	sky = tr.vecEndPos - above * 2.0f;
	for( int i = 0; i < 64 && UTIL_PointContents( sky ) != CONTENTS_EMPTY; i++ )
		sky.z -= 16.0f;
	return true;
}

bool Lightning_StrikeArea( const Vector &center, const Vector &halfSize, float minDistance, const lightning_hit_t &hit )
{
	Vector best, bestSky;
	int found = 0;

	for( int i = 0; i < 64 && found < 8; i++ )
	{
		// if the wide area has nothing open, a closer one may: a yard between houses
		const float part = i < 32 ? 1.0f : 0.35f;
		const Vector place = center + Vector( RANDOM_FLOAT( -halfSize.x, halfSize.x ), RANDOM_FLOAT( -halfSize.y, halfSize.y ), 0.0f ) * part;
		if(( place - center ).Length2D() < minDistance )
			continue;

		// from the height of the center, or above a hill
		Vector sky;
		bool open = false;
		for( float lift = 16.0f; !open && lift <= 1040.0f; lift += 512.0f )
			open = FindSky( place + Vector( 0.0f, 0.0f, lift ), sky );
		if( !open )
			continue;

		TraceResult tr;
		UTIL_TraceLine( sky, sky - Vector( 0.0f, 0.0f, SKY_SEARCH * 2.0f ), dont_ignore_monsters, NULL, &tr );
		if( tr.fStartSolid || tr.flFraction >= 1.0f )
			continue;

		// high places draw it, but not always
		if( !found || ( tr.vecEndPos.z > best.z && RANDOM_FLOAT( 0.0f, 1.0f ) < 0.7f ))
		{
			best = tr.vecEndPos;
			bestSky = sky;
		}
		found++;
	}

	if( !found )
		return false;
	// the cloud is not right above
	Vector top = bestSky + Vector( RANDOM_FLOAT( -250.0f, 250.0f ), RANDOM_FLOAT( -250.0f, 250.0f ), 0.0f );
	if( UTIL_PointContents( top ) == CONTENTS_SOLID )
		top = bestSky;
	Lightning_Strike( best, top, hit );
	return true;
}

class CEnvThunderbolt : public CBaseDelay
{
	DECLARE_CLASS( CEnvThunderbolt, CBaseDelay );
public:
	void Precache( void ) { Lightning_Precache(); }
	void Spawn( void );
	void KeyValue( KeyValueData *pkvd );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void StrikeThink( void );
	STATE GetState( void ) { return m_bActive ? STATE_ON : STATE_OFF; }

	DECLARE_DATADESC();

private:
	bool IsBrush( void ) const { return pev->model && STRING( pev->model )[0] == '*'; }
	void Strike( void );
	// the target hears of every stroke, for sounds and the like
	void Announce( void ) { SUB_UseTargets( this, USE_TOGGLE, 0 ); }
	void Schedule( void ) { SetNextThink( 60.0f / m_flRate * RANDOM_FLOAT( 0.4f, 1.6f )); }

	float	m_flRate;		// strikes per minute, 0 = one for each trigger
	float	m_flRadius;		// around the entity, 0 = straight down onto its place
	float	m_flMinDistance;
	float	m_flDamage = 60.0f;
	float	m_flDamageRadius = 160.0f;
	float	m_flFireTime = 8.0f;
	bool	m_bActive;
};

LINK_ENTITY_TO_CLASS( env_thunderbolt, CEnvThunderbolt );

BEGIN_DATADESC( CEnvThunderbolt )
	DEFINE_KEYFIELD( m_flRate, FIELD_FLOAT, "rate" ),
	DEFINE_KEYFIELD( m_flRadius, FIELD_FLOAT, "radius" ),
	DEFINE_KEYFIELD( m_flMinDistance, FIELD_FLOAT, "mindistance" ),
	DEFINE_KEYFIELD( m_flDamage, FIELD_FLOAT, "damage" ),
	DEFINE_KEYFIELD( m_flDamageRadius, FIELD_FLOAT, "damageradius" ),
	DEFINE_KEYFIELD( m_flFireTime, FIELD_FLOAT, "firetime" ),
	DEFINE_FIELD( m_bActive, FIELD_BOOLEAN ),
	DEFINE_FUNCTION( StrikeThink ),
END_DATADESC()

void CEnvThunderbolt::KeyValue( KeyValueData *pkvd )
{
	const struct { const char *name; float &value; } keys[] =
	{
		{ "rate", m_flRate }, { "radius", m_flRadius }, { "mindistance", m_flMinDistance },
		{ "damage", m_flDamage }, { "damageradius", m_flDamageRadius }, { "firetime", m_flFireTime },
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

void CEnvThunderbolt::Spawn( void )
{
	Precache();
	pev->solid = SOLID_NOT;
	pev->movetype = MOVETYPE_NONE;
	if( IsBrush( ))
		SET_MODEL( edict(), STRING( pev->model ));	// for the size
	pev->effects |= EF_NODRAW;
	SetThink( &CEnvThunderbolt::StrikeThink );

	// without a name nothing could start it
	m_bActive = m_flRate > 0.0f && ( FStringNull( pev->targetname ) || !FBitSet( pev->spawnflags, SF_LIGHTNING_START_OFF ));
	if( m_bActive )
		Schedule();
}

void CEnvThunderbolt::Strike( void )
{
	Announce();

	lightning_hit_t hit;
	hit.damage = m_flDamage;
	hit.damageRadius = m_flDamageRadius;
	hit.fireTime = m_flFireTime;
	hit.scorch = !FBitSet( pev->spawnflags, SF_LIGHTNING_NO_SCORCH );

	if( IsBrush( ))
	{
		// inside the brush, from its top
		const Vector place( RANDOM_FLOAT( pev->absmin.x, pev->absmax.x ), RANDOM_FLOAT( pev->absmin.y, pev->absmax.y ), pev->absmax.z - 4.0f );
		TraceResult tr;
		UTIL_TraceLine( place, place - Vector( 0.0f, 0.0f, SKY_SEARCH ), dont_ignore_monsters, edict(), &tr );
		Lightning_Strike( tr.vecEndPos, place, hit );
		return;
	}

	const Vector origin = GetAbsOrigin();
	if( m_flRadius > 0.0f )
	{
		Lightning_StrikeArea( origin, Vector( m_flRadius, m_flRadius, 0.0f ), m_flMinDistance, hit );
		return;
	}

	TraceResult down, up;
	UTIL_TraceLine( origin, origin - Vector( 0.0f, 0.0f, SKY_SEARCH ), dont_ignore_monsters, edict(), &down );
	UTIL_TraceLine( origin, origin + Vector( 0.0f, 0.0f, 2048.0f ), ignore_monsters, edict(), &up );
	Lightning_Strike( down.vecEndPos, up.vecEndPos, hit );
}

void CEnvThunderbolt::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if( m_flRate <= 0.0f )
	{
		if( useType != USE_OFF )
			Strike();
		return;
	}

	if( !ShouldToggle( useType, m_bActive ))
		return;
	m_bActive = !m_bActive;
	if( m_bActive )
		SetNextThink( 0.5f );
	else DontThink();
}

void CEnvThunderbolt::StrikeThink( void )
{
	if( !m_bActive )
		return;
	Strike();
	Schedule();
}
