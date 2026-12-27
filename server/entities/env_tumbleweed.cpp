/*
env_tumbleweed.cpp - dry bushes which the wind rolls across the ground, as bodies of PhysX
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "physic.h"

#define SF_TUMBLEWEED_START_OFF	BIT( 0 )

static constexpr int	MAX_WEEDS = 16;
static constexpr float	MODEL_RADIUS = 22.0f;	// scripts/make_tumbleweed_model.py
static constexpr int	MODEL_VARIANTS = 3;
static constexpr float	STEP = 0.1f;		// the wind pushes in steps of this length
static constexpr float	FADE_TIME = 1.0f;
static constexpr float	OPACITY = 200.0f;	// the sky shines through the dry twigs

// One weed. It is not saved: the entity which made it makes new ones after loading.
class CTumbleweed : public CBaseEntity
{
	DECLARE_CLASS( CTumbleweed, CBaseEntity );
public:
	bool Start( const char *model, float scale, float opacity, const Vector &wind, float gust, float range, float lifetime );
	void EXPORT RollThink( void );
	void EXPORT FadeThink( void );
	void Leave( void );

	int TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType );
	int ObjectCaps( void ) { return ( CBaseEntity::ObjectCaps() & ~FCAP_ACROSS_TRANSITION ) | FCAP_DONT_SAVE; }

	DECLARE_DATADESC();

private:
	Vector	m_vecWind;
	Vector	m_vecStart;
	float	m_flGust;
	float	m_flRange;
	float	m_flEndTime;
	float	m_flRadius;
	float	m_flStuck;
	float	m_flPhase;
};

LINK_ENTITY_TO_CLASS( tumbleweed, CTumbleweed );

BEGIN_DATADESC( CTumbleweed )
	DEFINE_FUNCTION( RollThink ),
	DEFINE_FUNCTION( FadeThink ),
END_DATADESC()

bool CTumbleweed::Start( const char *model, float scale, float opacity, const Vector &wind, float gust, float range, float lifetime )
{
	pev->classname = MAKE_STRING( "tumbleweed" );
	SET_MODEL( edict(), model );
	pev->scale = scale;
	pev->body = RANDOM_LONG( 0, MODEL_VARIANTS - 1 );
	pev->rendermode = kRenderTransTexture;
	pev->renderamt = opacity;
	pev->solid = SOLID_NOT;		// never in the way of anybody
	pev->takedamage = DAMAGE_YES;	// explosions throw them around
	UTIL_SetSize( pev, g_vecZero, g_vecZero );

	m_vecWind = wind;
	m_vecStart = GetAbsOrigin();
	m_flGust = gust;
	m_flRange = range;
	m_flEndTime = gpGlobals->time + lifetime * RANDOM_FLOAT( 0.8f, 1.2f );
	m_flRadius = MODEL_RADIUS * scale * 0.9f;	// the outer twigs give way
	m_flPhase = RANDOM_FLOAT( 0.0f, 2.0f * M_PI );

	SetLocalVelocity( wind * 0.7f );
	if( !WorldPhysic->CreateSphereBody( this, m_flRadius, 0.45f ))
		return false;

	pev->movetype = MOVETYPE_PHYSIC;
	SetThink( &CTumbleweed::RollThink );
	pev->nextthink = gpGlobals->time + STEP;
	return true;
}

void CTumbleweed::RollThink( void )
{
	pev->nextthink = gpGlobals->time + STEP;

	const Vector origin = GetAbsOrigin();
	const Vector velocity = GetAbsVelocity();
	m_flStuck = velocity.Length2D() < m_vecWind.Length() * 0.2f ? m_flStuck + STEP : 0.0f;

	if( gpGlobals->time > m_flEndTime || ( origin - m_vecStart ).Length2D() > m_flRange || m_flStuck > 4.0f
		|| origin.z < m_vecStart.z - 2048.0f || UTIL_PointContents( origin ) == CONTENTS_WATER )
	{
		Leave();
		return;
	}

	// gusts which all weeds feel at the same time, and a little wandering of each one
	const float time = gpGlobals->time;
	const float strength = 1.0f + m_flGust * ( 0.6f * sin( time * 0.7f ) + 0.4f * sin( time * 1.9f ));
	const Vector side( -m_vecWind.y, m_vecWind.x, 0.0f );
	const Vector target = m_vecWind * strength + side * ( 0.3f * sin( time * 0.8f + m_flPhase ));

	Vector change = ( target - velocity ) * 0.12f;
	change.z = 0.0f;

	TraceResult trace;
	UTIL_TraceLine( origin, origin - Vector( 0, 0, m_flRadius + 6.0f ), ignore_monsters, edict(), &trace );
	if( trace.flFraction < 1.0f )
	{
		// hops, more of them in a gust or against something
		if( RANDOM_FLOAT( 0.0f, 1.0f ) < 0.05f * strength || m_flStuck > 1.0f )
			change.z = RANDOM_FLOAT( 60.0f, 150.0f ) * Q_max( strength, 0.6f );
	}

	WorldPhysic->AddForce( this, change, IPhysicLayer::ForceMode::VelocityChange );
}

int CTumbleweed::TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType )
{
	if( pev->movetype == MOVETYPE_PHYSIC && pevInflictor )
	{
		Vector away = GetAbsOrigin() - pevInflictor->origin;
		away.z = Q_max( away.z, 0.0f ) + 32.0f;
		WorldPhysic->AddForce( this, away.Normalize() * Q_min( flDamage * 8.0f, 700.0f ), IPhysicLayer::ForceMode::VelocityChange );
		m_flStuck = 0.0f;
	}
	return 0;
}

void CTumbleweed::Leave( void )
{
	pev->takedamage = DAMAGE_NO;
	SetThink( &CTumbleweed::FadeThink );
	pev->nextthink = gpGlobals->time + STEP;
}

void CTumbleweed::FadeThink( void )
{
	pev->renderamt -= 255.0f * STEP / FADE_TIME;
	if( pev->renderamt <= 0.0f )
	{
		WorldPhysic->RemoveBody( edict( ));
		UTIL_Remove( this );
		return;
	}
	pev->nextthink = gpGlobals->time + STEP;
}

// keeps a number of weeds on the way
class CEnvTumbleweed : public CPointEntity
{
	DECLARE_CLASS( CEnvTumbleweed, CPointEntity );
public:
	void Spawn( void );
	void Precache( void );
	void KeyValue( KeyValueData *pkvd );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	STATE GetState( void ) { return m_bActive ? STATE_ON : STATE_OFF; }
	void EXPORT SpawnThink( void );

	DECLARE_DATADESC();

private:
	bool Release( bool anywhere );
	const char *Model( void ) { return pev->model ? STRING( pev->model ) : "models/tumbleweed.mdl"; }

	int	m_iCount = 6;
	float	m_flRadius = 400.0f;	// width of the line on which they appear
	float	m_flRange = 2400.0f;
	float	m_flSpeed = 160.0f;
	float	m_flGust = 0.5f;
	float	m_flLifetime = 30.0f;
	float	m_flScaleMin = 0.6f;
	float	m_flScaleMax = 1.2f;
	BOOL	m_bActive = FALSE;

	EHANDLE	m_hWeeds[MAX_WEEDS];	// not saved, like the weeds
	bool	m_bFilled = false;
};

LINK_ENTITY_TO_CLASS( env_tumbleweed, CEnvTumbleweed );

BEGIN_DATADESC( CEnvTumbleweed )
	DEFINE_KEYFIELD( m_iCount, FIELD_INTEGER, "count" ),
	DEFINE_KEYFIELD( m_flRadius, FIELD_FLOAT, "radius" ),
	DEFINE_KEYFIELD( m_flRange, FIELD_FLOAT, "range" ),
	DEFINE_KEYFIELD( m_flSpeed, FIELD_FLOAT, "windspeed" ),
	DEFINE_KEYFIELD( m_flGust, FIELD_FLOAT, "gust" ),
	DEFINE_KEYFIELD( m_flLifetime, FIELD_FLOAT, "lifetime" ),
	DEFINE_KEYFIELD( m_flScaleMin, FIELD_FLOAT, "scalemin" ),
	DEFINE_KEYFIELD( m_flScaleMax, FIELD_FLOAT, "scalemax" ),
	DEFINE_FIELD( m_bActive, FIELD_BOOLEAN ),
	DEFINE_FUNCTION( SpawnThink ),
END_DATADESC()

void CEnvTumbleweed::KeyValue( KeyValueData *pkvd )
{
	float *number = nullptr;
	if( FStrEq( pkvd->szKeyName, "count" ))
	{
		m_iCount = bound( 0, Q_atoi( KeyNumber( pkvd )), MAX_WEEDS );
		pkvd->fHandled = TRUE;
		return;
	}
	else if( FStrEq( pkvd->szKeyName, "radius" )) number = &m_flRadius;
	else if( FStrEq( pkvd->szKeyName, "range" )) number = &m_flRange;
	else if( FStrEq( pkvd->szKeyName, "windspeed" )) number = &m_flSpeed;
	else if( FStrEq( pkvd->szKeyName, "gust" )) number = &m_flGust;
	else if( FStrEq( pkvd->szKeyName, "lifetime" )) number = &m_flLifetime;
	else if( FStrEq( pkvd->szKeyName, "scalemin" )) number = &m_flScaleMin;
	else if( FStrEq( pkvd->szKeyName, "scalemax" )) number = &m_flScaleMax;

	if( !number )
	{
		BaseClass::KeyValue( pkvd );
		return;
	}
	*number = Q_atof( KeyNumber( pkvd ));
	pkvd->fHandled = TRUE;
}

void CEnvTumbleweed::Precache( void )
{
	PRECACHE_MODEL( (char *)Model( ));
}

void CEnvTumbleweed::Spawn( void )
{
	Precache();
	pev->solid = SOLID_NOT;
	pev->effects |= EF_NODRAW;
	m_bActive = !FBitSet( pev->spawnflags, SF_TUMBLEWEED_START_OFF );
	SetThink( &CEnvTumbleweed::SpawnThink );
	pev->nextthink = gpGlobals->time + 1.0f;	// the world has its bodies then
}

void CEnvTumbleweed::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if( !ShouldToggle( useType, m_bActive ))
		return;

	m_bActive = !m_bActive;
	if( m_bActive )
	{
		pev->nextthink = gpGlobals->time + STEP;
		return;
	}

	for( EHANDLE &handle : m_hWeeds )
	{
		CTumbleweed *weed = static_cast<CTumbleweed *>( static_cast<CBaseEntity *>( handle ));
		if( weed )
			weed->Leave();
		handle = nullptr;
	}
	m_bFilled = false;
}

// on the line across the wind, at the start anywhere along the way, so that the ground is not empty
bool CEnvTumbleweed::Release( bool anywhere )
{
	UTIL_MakeVectors( Vector( 0, pev->angles.y, 0 ));
	const Vector forward = gpGlobals->v_forward;
	Vector spot = GetAbsOrigin() + gpGlobals->v_right * RANDOM_FLOAT( -m_flRadius, m_flRadius );
	if( anywhere )
		spot = spot + forward * RANDOM_FLOAT( 0.0f, m_flRange * 0.4f );

	const float scale = RANDOM_FLOAT( m_flScaleMin, Q_max( m_flScaleMin, m_flScaleMax ));

	// down to the ground below the height of the entity
	TraceResult trace;
	UTIL_TraceLine( spot + Vector( 0, 0, 64 ), spot - Vector( 0, 0, 2048 ), ignore_monsters, edict(), &trace );
	if( trace.fStartSolid || trace.flFraction >= 1.0f )
		return false;
	spot = trace.vecEndPos + Vector( 0, 0, MODEL_RADIUS * scale + 8.0f );

	CTumbleweed *weed = GetClassPtr( (CTumbleweed *)NULL );
	UTIL_SetOrigin( weed, spot );
	if( !weed->Start( Model(), scale, pev->renderamt > 0.0f ? pev->renderamt : OPACITY, forward * m_flSpeed, m_flGust, m_flRange, m_flLifetime ))
	{
		UTIL_Remove( weed );
		return false;
	}

	for( int i = 0; i < m_iCount; i++ )
	{
		if( m_hWeeds[i] == nullptr )
		{
			m_hWeeds[i] = weed;
			break;
		}
	}
	return true;
}

void CEnvTumbleweed::SpawnThink( void )
{
	if( !m_bActive || !WorldPhysic->Initialized( ))
		return;

	int alive = 0;
	for( int i = 0; i < m_iCount; i++ )
		alive += m_hWeeds[i] != nullptr;

	if( !m_bFilled )
	{
		for( ; alive < m_iCount; alive++ )
			Release( true );
		m_bFilled = true;
	}
	else if( alive < m_iCount )
		Release( false );	// one at a time, they should not come as a herd

	pev->nextthink = gpGlobals->time + RANDOM_FLOAT( 0.6f, 2.0f );
}
