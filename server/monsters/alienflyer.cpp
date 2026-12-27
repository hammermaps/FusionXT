/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
// monster_alienflyer of Half-Life: Decay: flies along path_corners and burns what is below it. Unlike there it
// steers directly to its goal, and without a path it goes after its enemy. Ported from Half-Life: Decay.

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "beam.h"
#include "env_explosion.h"
#include "key_reader.h"
#include "skill_values.h"
#include "filesystem_utils.h"

enum { SF_FLYER_WAIT = 64 };
enum { SF_FLYER_CORNER_BEAM = 8, SF_FLYER_CORNER_ATTACK = 16 };	// of the path_corner

constexpr float FLYER_INTERVAL = 0.1f;
constexpr float FLYER_SPEED = 320.0f;
constexpr float FLYER_ACCEL = 320.0f;	// per second
constexpr float FLYER_REACH = 96.0f;
constexpr float FLYER_HEIGHT = 240.0f;	// above an enemy
constexpr float FLYER_BEAM_DEPTH = 320.0f;
constexpr float FLYER_ATTACK_TIME = 2.5f;

class CAlienFlyer : public CBaseMonster
{
	DECLARE_CLASS( CAlienFlyer, CBaseMonster );
public:
	void Precache( void ) override
	{
		PRECACHE_MODEL( "models/flyer.mdl" );
		PRECACHE_MODEL( "sprites/xenobeam.spr" );
		PRECACHE_MODEL( "sprites/laserbeam.spr" );
		m_iGibs = fs::FileExists( "models/flyer_gibs.mdl" ) ? PRECACHE_MODEL( "models/flyer_gibs.mdl" ) : 0;
		PRECACHE_SOUND( "weapons/mortarhit.wav" );
	}

	void KeyValue( KeyValueData *pkvd ) override
	{
		if( !ReadStringKey( pkvd, "death_target", m_iszDeathTarget ))
			BaseClass::KeyValue( pkvd );
	}

	void Spawn( void ) override
	{
		if( !fs::FileExists( "models/flyer.mdl" ))
		{
			ALERT( at_error, "%s: models/flyer.mdl of Half-Life: Decay is missing\n", GetClassname( ));
			UTIL_Remove( this );
			return;
		}
		Precache();
		SET_MODEL( edict(), "models/flyer.mdl" );
		pev->movetype = MOVETYPE_FLY;
		pev->solid = SOLID_BBOX;
		UTIL_SetSize( pev, Vector( -32, -32, -64 ), Vector( 32, 32, 0 ));
		SetBits( pev->flags, FL_FLY );
		pev->takedamage = DAMAGE_AIM;
		if( !pev->health )
			pev->health = GetSkillValue( "flyer_health" );
		pev->max_health = pev->health;
		m_bloodColor = DONT_BLEED;
		m_flFieldOfView = -0.707f;
		m_flDistLook = 4096.0f;
		pev->sequence = 0;
		ResetSequenceInfo();
		m_vecHome = GetAbsOrigin();

		if( FBitSet( pev->spawnflags, SF_FLYER_WAIT ))
		{
			SetBits( pev->effects, EF_NODRAW );
			pev->solid = SOLID_NOT;
			pev->takedamage = DAMAGE_NO;
			return;
		}
		Start();
	}

	int Classify( void ) override { return m_iClass ? m_iClass : CLASS_ALIEN_MILITARY; }

	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override
	{
		if( !FBitSet( pev->effects, EF_NODRAW ))
			return;
		ClearBits( pev->effects, EF_NODRAW );
		pev->solid = SOLID_BBOX;
		pev->takedamage = DAMAGE_AIM;
		RelinkEntity( FALSE );
		Start();
	}

	// small arms only hurt the weak spots
	void TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType ) override
	{
		if( flDamage > 50.0f || ptr->iHitgroup == 1 || ptr->iHitgroup == 2 )
			AddMultiDamage( pevAttacker, this, flDamage, bitsDamageType );
		else
			UTIL_Ricochet( ptr->vecEndPos, 2.0f );
	}

	int TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType ) override
	{
		if( pev->takedamage == DAMAGE_NO )
			return 0;
		if( bitsDamageType & DMG_BLAST )
			flDamage *= 2.0f;
		pev->health -= flDamage;
		if( pev->health <= 0.0f )
			Killed( pevAttacker, GIB_NEVER );
		return 1;
	}

	void Killed( entvars_t *pevAttacker, int iGib ) override
	{
		RemoveBeams();
		pev->health = 0;
		pev->takedamage = DAMAGE_NO;
		pev->deadflag = DEAD_DEAD;
		pev->movetype = MOVETYPE_TOSS;
		pev->gravity = 0.3f;
		SetLocalAvelocity( Vector( 0, 120, 60 ));
		m_flCrash = gpGlobals->time + 2.5f;
		SetThink( &CAlienFlyer::DyingThink );
		pev->nextthink = gpGlobals->time + FLYER_INTERVAL;
		if( !FStringNull( m_iszDeathTarget ))
			UTIL_FireTargets( m_iszDeathTarget, this, this, USE_TOGGLE, 1.0f );
	}

	void UpdateOnRemove( void ) override
	{
		RemoveBeams();
		BaseClass::UpdateOnRemove();
	}

	DECLARE_DATADESC();

private:
	void Start( void )
	{
		SetBits( pev->flags, FL_MONSTER );	// not before: nobody shall see it while it waits
		m_hGoal = FStringNull( pev->target ) ? NULL : UTIL_FindEntityByTargetname( NULL, STRING( pev->target ));
		SetThink( &CAlienFlyer::HuntThink );
		pev->nextthink = gpGlobals->time + 0.5f;	// the path has to exist
	}

	void HuntThink( void )
	{
		StudioFrameAdvance();
		pev->nextthink = gpGlobals->time + FLYER_INTERVAL;

		if( m_hGoal == NULL && !FStringNull( pev->target ) && !m_bPathDone )
			m_hGoal = UTIL_FindEntityByTargetname( NULL, STRING( pev->target ));

		Look( (int)m_flDistLook );
		m_hEnemy = BestVisibleEnemy();

		Vector goal = m_vecHome;
		if( m_hGoal != NULL )
		{
			goal = m_hGoal->GetAbsOrigin();
			if(( goal - GetAbsOrigin( )).Length() < FLYER_REACH )
				ReachCorner();
		}
		else if( m_hEnemy != NULL )
		{
			goal = m_hEnemy->GetAbsOrigin() + Vector( 0, 0, FLYER_HEIGHT );
			const Vector offset = goal - GetAbsOrigin();
			if( offset.Length2D() < FLYER_REACH && gpGlobals->time > m_flNextAttack )
			{
				StartAttack();
				m_flNextAttack = gpGlobals->time + FLYER_ATTACK_TIME * 2.0f;
			}
		}
		Steer( goal );

		const bool attacking = gpGlobals->time < m_flAttackEnd;
		ShowBeams( attacking );
		if( attacking && gpGlobals->time >= m_flNextBurn )
		{
			m_flNextBurn = gpGlobals->time + 0.5f;
			Burn();
		}
	}

	void ReachCorner( void )
	{
		CBaseEntity *pCorner = m_hGoal;
		if( FBitSet( pCorner->pev->spawnflags, SF_FLYER_CORNER_BEAM | SF_FLYER_CORNER_ATTACK ))
			StartAttack();
		if( !FStringNull( pCorner->pev->message ))
			UTIL_FireTargets( pCorner->pev->message, this, this, USE_TOGGLE, 1.0f );
		m_hGoal = FStringNull( pCorner->pev->target ) ? NULL : UTIL_FindEntityByTargetname( NULL, STRING( pCorner->pev->target ));
		if( m_hGoal == NULL )
		{
			m_bPathDone = true;
			m_vecHome = pCorner->GetAbsOrigin();
		}
	}

	void StartAttack( void ) { m_flAttackEnd = gpGlobals->time + FLYER_ATTACK_TIME; }

	void Steer( const Vector &goal )
	{
		const Vector offset = goal - GetAbsOrigin();
		const float distance = offset.Length();
		const Vector wanted = distance > 1.0f ? offset * ( Q_min( FLYER_SPEED, distance * 2.0f ) / distance ) : g_vecZero;
		Vector velocity = GetAbsVelocity();
		const Vector change = wanted - velocity;
		const float step = FLYER_ACCEL * FLYER_INTERVAL;
		velocity = change.Length() > step ? velocity + change.Normalize() * step : wanted;
		SetAbsVelocity( velocity );

		// turn towards the enemy, else where it flies, and lean into it
		Vector look = velocity;
		if( m_hEnemy != NULL )
			look = m_hEnemy->GetAbsOrigin() - GetAbsOrigin();
		Vector angles = GetAbsAngles();
		float turn = 0.0f;
		if( look.Length2D() > 32.0f )
			turn = bound( -12.0f, UTIL_AngleDiff( UTIL_VecToYaw( look ), angles.y ), 12.0f );
		angles.y += turn;
		angles.x = bound( -15.0f, velocity.Length2D() * 0.04f, 15.0f );
		angles.z = -turn;
		SetAbsAngles( angles );
	}

	// everything in the column below
	void Burn( void )
	{
		CBaseEntity *pList[16];
		const Vector origin = GetAbsOrigin();
		const int count = UTIL_EntitiesInBox( pList, ARRAYSIZE( pList ), origin - Vector( 32, 32, FLYER_BEAM_DEPTH ),
			origin + Vector( 32, 32, 0 ), 0 );
		for( int i = 0; i < count; i++ )
		{
			CBaseEntity *pVictim = pList[i];
			if( pVictim != this && pVictim->pev->takedamage != DAMAGE_NO )
				pVictim->TakeDamage( pev, pev, GetSkillValue( "flyer_dmg_beam" ), DMG_ENERGYBEAM );
		}
	}

	// down to the ground, at most as far as it burns
	void ShowBeams( bool show )
	{
		if( !show )
		{
			RemoveBeams();
			return;
		}
		const Vector from = GetAbsOrigin() - Vector( 0, 0, 16 );
		TraceResult tr;
		UTIL_TraceLine( from, from - Vector( 0, 0, FLYER_BEAM_DEPTH ), ignore_monsters, edict(), &tr );
		for( int i = 0; i < 2; i++ )
		{
			CBeam *pBeam = static_cast<CBeam *>( static_cast<CBaseEntity *>( m_hBeam[i] ));
			if( !pBeam )
			{
				pBeam = CBeam::BeamCreate( i ? "sprites/laserbeam.spr" : "sprites/xenobeam.spr", i ? 30 : 255 );
				if( !pBeam )
					continue;
				pBeam->pev->spawnflags |= SF_BEAM_TEMPORARY;
				m_hBeam[i] = pBeam;
			}
			pBeam->PointsInit( from, tr.vecEndPos );
			pBeam->SetColor( 255, i ? 255 : 244, i ? 255 : 233 );
			pBeam->SetNoise( i ? 100 : 3 );
			pBeam->SetBrightness( i ? 125 : 150 );
			pBeam->SetScrollRate( i ? 35 : 40 );
		}
	}

	void RemoveBeams( void )
	{
		for( EHANDLE &beam : m_hBeam )
		{
			if( beam != NULL )
				UTIL_Remove( beam );
			beam = NULL;
		}
	}

	void DyingThink( void )
	{
		StudioFrameAdvance();
		pev->nextthink = gpGlobals->time + 0.2f;

		if( gpGlobals->time < m_flCrash && !FBitSet( pev->flags, FL_ONGROUND ))
		{
			const Vector spot = GetAbsOrigin() + Vector( RANDOM_FLOAT( -100, 100 ), RANDOM_FLOAT( -100, 100 ), RANDOM_FLOAT( -100, 0 ));
			ExplosionCreate( spot, g_vecZero, edict(), 40, FALSE );
			return;
		}

		const Vector spot = GetAbsOrigin();
		ExplosionCreate( spot, g_vecZero, edict(), 200, FALSE );
		EMIT_SOUND( edict(), CHAN_STATIC, "weapons/mortarhit.wav", VOL_NORM, 0.3f );
		if( m_iGibs )
		{
			MESSAGE_BEGIN( MSG_PVS, SVC_TEMPENTITY, spot );
				WRITE_BYTE( TE_BREAKMODEL );
				WRITE_COORD( spot.x );
				WRITE_COORD( spot.y );
				WRITE_COORD( spot.z );
				WRITE_COORD( 128 );
				WRITE_COORD( 128 );
				WRITE_COORD( 64 );
				WRITE_COORD( 0 );
				WRITE_COORD( 0 );
				WRITE_COORD( 200 );
				WRITE_BYTE( 30 );
				WRITE_SHORT( m_iGibs );
				WRITE_BYTE( 30 );
				WRITE_BYTE( 100 );
				WRITE_BYTE( BREAK_FLESH );
			MESSAGE_END();
		}
		UTIL_Remove( this );
	}

	EHANDLE	m_hGoal;
	EHANDLE	m_hBeam[2];
	Vector	m_vecHome;
	string_t	m_iszDeathTarget = iStringNull;
	float	m_flAttackEnd = 0.0f;
	float	m_flNextAttack = 0.0f;
	float	m_flNextBurn = 0.0f;
	float	m_flCrash = 0.0f;
	int	m_iGibs = 0;
	bool	m_bPathDone = false;
};

LINK_ENTITY_TO_CLASS( monster_alienflyer, CAlienFlyer );

BEGIN_DATADESC( CAlienFlyer )
	DEFINE_FIELD( m_hGoal, FIELD_EHANDLE ),
	DEFINE_ARRAY( m_hBeam, FIELD_EHANDLE, 2 ),
	DEFINE_FIELD( m_vecHome, FIELD_POSITION_VECTOR ),
	DEFINE_KEYFIELD( m_iszDeathTarget, FIELD_STRING, "death_target" ),
	DEFINE_FIELD( m_flAttackEnd, FIELD_TIME ),
	DEFINE_FIELD( m_flNextAttack, FIELD_TIME ),
	DEFINE_FIELD( m_flNextBurn, FIELD_TIME ),
	DEFINE_FIELD( m_flCrash, FIELD_TIME ),
	DEFINE_FIELD( m_iGibs, FIELD_INTEGER ),
	DEFINE_FIELD( m_bPathDone, FIELD_BOOLEAN ),
	DEFINE_FUNCTION( HuntThink ),
	DEFINE_FUNCTION( DyingThink ),
END_DATADESC()
