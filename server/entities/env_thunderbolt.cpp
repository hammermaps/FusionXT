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
#include "player.h"
#include "shake.h"

#define SF_LIGHTNING_START_OFF	1
#define SF_LIGHTNING_NO_SCORCH	2

static constexpr float FIRE_RADIUS = 48.0f;
static constexpr float FIRE_STEP = 0.5f;
static constexpr float FIRE_DAMAGE = 5.0f;	// each step
static constexpr float SKY_SEARCH = 4096.0f;
static constexpr float HUGE_ENERGY = 2.0f;
static constexpr float BOSS_HEALTH = 500.0f;	// more than this survives a direct stroke
static constexpr float LETHAL_DAMAGE = 10000.0f;	// no armour takes it

static void SendLightning( CBaseEntity *pPlayer, const Vector &ground, const Vector &top, int parts, float fireTime, int seed, float energy )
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
		WRITE_BYTE( (int)bound( 1.0f, energy * 50.0f, 255.0f ));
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

	void Start( float seconds, int seed, float energy )
	{
		pev->scale = energy;
		pev->dmgtime = gpGlobals->time + seconds;
		pev->impulse = seed;
		SendLightning( NULL, GetAbsOrigin(), GetAbsOrigin(), LIGHTNING_FIRE, seconds, seed, energy );
	}

	void SendInitialState( CBaseEntity *pPlayer )
	{
		if( pev->dmgtime > gpGlobals->time )
			SendLightning( pPlayer, GetAbsOrigin(), GetAbsOrigin(), LIGHTNING_FIRE, pev->dmgtime - gpGlobals->time, pev->impulse, pev->scale );
	}

	void BurnThink( void )
	{
		if( gpGlobals->time >= pev->dmgtime )
		{
			UTIL_Remove( this );
			return;
		}
		::RadiusDamage( GetAbsOrigin() + Vector( 0.0f, 0.0f, 12.0f ), pev, pev, FIRE_DAMAGE, FIRE_RADIUS * sqrt( pev->scale ), CLASS_NONE, DMG_BURN );
		SetNextThink( FIRE_STEP );
	}

	DECLARE_DATADESC();
};

LINK_ENTITY_TO_CLASS( lightning_fire, CLightningFire );

BEGIN_DATADESC( CLightningFire )
	DEFINE_FUNCTION( BurnThink ),
END_DATADESC()

static const sound_script_default_t SOUND_SHOCK = { "Thunderbolt.Shock", CHAN_BODY, { "weapons/electro4.wav" }, { 90.0f, 120.0f } };

void Lightning_Precache( void )
{
	PRECACHE_SOUND( "weather/thunder_close.wav" );
	PRECACHE_SOUND( "weather/thunder_mid.wav" );
	PRECACHE_SOUND( "weather/thunder_far.wav" );
	CBaseEntity::PrecacheSoundScript( SOUND_SHOCK );
}

// small ones are common, huge ones rare
static float RandomEnergy( void )
{
	const float dice = RANDOM_FLOAT( 0.0f, 1.0f );
	if( dice < 0.3f )
		return RANDOM_FLOAT( 0.35f, 0.65f );
	if( dice < 0.95f )
		return RANDOM_FLOAT( 0.8f, 1.3f );
	return RANDOM_FLOAT( 2.5f, 3.5f );
}

// Who is hit directly dies, only the big ones like a gargantua survive it. Who stands
// near gets an electric shock, weaker with the distance; walls between protect.
static void Electrocute( const Vector &spot, float energy, const lightning_hit_t &hit )
{
	const float direct = 32.0f + 32.0f * energy;
	const float reach = Q_max( hit.damageRadius * sqrt( energy ), direct + 1.0f );
	CBaseEntity *pWorld = CBaseEntity::Instance( INDEXENT( 0 ));

	CBaseEntity *pOther = NULL;
	while(( pOther = UTIL_FindEntityInSphere( pOther, spot, reach + 64.0f )) != NULL )
	{
		if( pOther->pev->takedamage == DAMAGE_NO )
			continue;

		// from the sides of its box, so a large one is hit anywhere on it
		const float x = Q_max( 0.0f, Q_max( pOther->pev->absmin.x - spot.x, spot.x - pOther->pev->absmax.x ));
		const float y = Q_max( 0.0f, Q_max( pOther->pev->absmin.y - spot.y, spot.y - pOther->pev->absmax.y ));
		const float z = Q_max( 0.0f, Q_max( pOther->pev->absmin.z - spot.z, spot.z - pOther->pev->absmax.z ));
		const float distance = Vector( x, y, z ).Length();
		if( distance >= reach )
			continue;

		TraceResult tr;
		UTIL_TraceLine( spot + Vector( 0.0f, 0.0f, 24.0f ), pOther->Center(), ignore_monsters, NULL, &tr );
		if( tr.flFraction < 1.0f && tr.pHit != pOther->edict( ))
			continue;

		const bool living = pOther->IsPlayer() || pOther->MyMonsterPointer() != NULL;
		if( distance < direct )
		{
			const bool boss = !pOther->IsPlayer() && pOther->pev->max_health > BOSS_HEALTH;
			// the body stays, it is not torn apart
			// some of them shrug off everything but blasts and beams
			pOther->TakeDamage( pWorld->pev, pWorld->pev, boss ? 200.0f * energy : LETHAL_DAMAGE,
				DMG_SHOCK | DMG_BURN | DMG_NEVERGIB | ( boss ? DMG_ENERGYBEAM : 0 ));
			continue;
		}

		const float part = 1.0f - ( distance - direct ) / ( reach - direct );
		pOther->TakeDamage( pWorld->pev, pWorld->pev, hit.damage * energy * ( 0.25f + 0.75f * part ), DMG_SHOCK );
		if( !living )
			continue;

		sound_modifier_t shock;
		shock.volumeScale = 0.4f + 0.6f * part;
		pOther->EmitSoundScript( SOUND_SHOCK.name, shock );
		if( pOther->IsPlayer( ))
		{
			UTIL_ScreenFade( pOther, Vector( 170, 200, 255 ), 0.5f * part + 0.2f, 0.05f, (int)( 60 + 120 * part ), FFADE_IN );
			pOther->pev->punchangle.x += RANDOM_FLOAT( -8.0f, 8.0f ) * part;
			pOther->pev->punchangle.z += RANDOM_FLOAT( -10.0f, 10.0f ) * part;
		}
	}
}

// The wave along the ground of a huge one: who is inside of its dome is thrown out,
// the harder the closer to the spot.
static void Shockwave( const Vector &spot, float energy )
{
	const float reach = 200.0f * energy;	// the radius of the dome, see gl_lightning.cpp

	CBaseEntity *pOther = NULL;
	while(( pOther = UTIL_FindEntityInSphere( pOther, spot, reach )) != NULL )
	{
		if( !pOther->IsPlayer() && !pOther->MyMonsterPointer( ))
			continue;
		Vector away = pOther->Center() - spot;
		const float part = 1.0f - bound( 0.0f, away.Length() / reach, 1.0f );
		away.z = 0.0f;
		if( away.Length() < 1.0f )
			away = Vector( 1.0f, 0.0f, 0.0f );
		pOther->pev->velocity = away.Normalize() * ( 500.0f + 500.0f * part ) + Vector( 0.0f, 0.0f, 300.0f + 150.0f * part );
		pOther->pev->flags &= ~FL_ONGROUND;
		if( pOther->IsPlayer( ))
			pOther->pev->punchangle.x = -10.0f - 10.0f * part;
	}

	UTIL_PressureWave( spot, energy * 0.6f );
}

void Lightning_Strike( const Vector &spot, const Vector &top, const lightning_hit_t &hit )
{
	const int seed = RANDOM_LONG( 0, 0x7FFF );
	const float energy = hit.energy > 0.0f ? bound( 0.1f, hit.energy, 5.0f ) : RandomEnergy();

	// the spot may be on the head of somebody, the ground is below
	TraceResult down;
	UTIL_TraceLine( spot + Vector( 0.0f, 0.0f, 4.0f ), spot - Vector( 0.0f, 0.0f, 256.0f ), ignore_monsters, NULL, &down );
	const Vector ground = down.flFraction < 1.0f && !down.fStartSolid ? down.vecEndPos : spot;
	SendLightning( NULL, spot, top, LIGHTNING_BOLT, 0.0f, seed, energy );

	if( hit.damage > 0.0f )
		Electrocute( spot, energy, hit );
	if( energy >= HUGE_ENERGY && hit.damage > 0.0f )
		Shockwave( ground, energy );

	if( UTIL_PointContents( ground + Vector( 0.0f, 0.0f, 1.0f )) == CONTENTS_WATER )
		return;

	if( hit.scorch )
	{
		// a huge one scorches a wider place
		const int spots = energy >= HUGE_ENERGY ? 5 : 1;
		for( int i = 0; i < spots; i++ )
		{
			const Vector aside( i ? RANDOM_FLOAT( -70.0f, 70.0f ) : 0.0f, i ? RANDOM_FLOAT( -70.0f, 70.0f ) : 0.0f, 0.0f );
			TraceResult tr;
			UTIL_TraceLine( ground + aside + Vector( 0.0f, 0.0f, 24.0f ), ground + aside - Vector( 0.0f, 0.0f, 32.0f ), ignore_monsters, NULL, &tr );
			if( tr.flFraction < 1.0f && !tr.fStartSolid )
				UTIL_TraceCustomDecal( &tr, "burnhole", RANDOM_FLOAT( 0.0f, 360.0f ));
		}
	}

	if( hit.fireTime > 0.0f )
	{
		CLightningFire *pFire = GetClassPtr(( CLightningFire * )NULL );
		pFire->pev->classname = MAKE_STRING( "lightning_fire" );
		UTIL_SetOrigin( pFire, ground );
		pFire->Spawn();
		pFire->Start( hit.fireTime * sqrt( energy ), seed, energy );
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
	float	m_flDamageRadius = 220.0f;
	float	m_flEnergy;		// 0 = at random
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
	DEFINE_KEYFIELD( m_flEnergy, FIELD_FLOAT, "energy" ),
	DEFINE_FIELD( m_bActive, FIELD_BOOLEAN ),
	DEFINE_FUNCTION( StrikeThink ),
END_DATADESC()

void CEnvThunderbolt::KeyValue( KeyValueData *pkvd )
{
	const struct { const char *name; float &value; } keys[] =
	{
		{ "rate", m_flRate }, { "radius", m_flRadius }, { "mindistance", m_flMinDistance },
		{ "damage", m_flDamage }, { "damageradius", m_flDamageRadius }, { "firetime", m_flFireTime },
		{ "energy", m_flEnergy },
	};

	for( const auto &key : keys )
	{
		if( FStrEq( pkvd->szKeyName, key.name ))
		{
			key.value = Q_atof( KeyNumber( pkvd ));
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
	hit.energy = m_flEnergy;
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
