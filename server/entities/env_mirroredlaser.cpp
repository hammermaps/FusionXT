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
// The laser of Half-Life: Decay which is passed on by mirrors. Unlike there it follows moving mirrors all the time,
// ends at the first thing in its way and fires a mirror's targets only when the beam arrives at it or leaves it.
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "beam.h"
#include "key_reader.h"

constexpr int MIRROR_MAX_STEPS = 16;
constexpr float MIRROR_INTERVAL = 0.1f;
constexpr float MIRROR_HALF_SIZE = 24.0f;

enum { SF_MIRROR_FINAL = 1, SF_MIRROR_FIREONCE = 2 };
enum { SF_MIRRORED_LASER_STARTON = 1 };

// a box which sends a beam on in the direction of its angles
class CLaserMirror : public CPointEntity
{
	DECLARE_CLASS( CLaserMirror, CPointEntity );
public:
	void Precache( void ) override
	{
		if( !FStringNull( pev->model ))
			PRECACHE_MODEL( GetModel( ));
	}

	void KeyValue( KeyValueData *pkvd ) override
	{
		if( !ReadStringKey( pkvd, "activated_target", m_iszLit ) && !ReadStringKey( pkvd, "snoozed_target", m_iszUnlit )
			&& !ReadStringKey( pkvd, "globalstate", m_iszGlobal ) && !ReadKey( pkvd, "useglobalstatewhen", m_iGlobalMode )
			&& !ReadKey( pkvd, "searchdistance", m_flDistance ))
			BaseClass::KeyValue( pkvd );
	}

	void Spawn( void ) override
	{
		Precache();
		if( !FStringNull( pev->model ))
			SET_MODEL( edict(), GetModel( ));
		pev->movetype = MOVETYPE_NONE;
		SetSolid( true );
	}

	// switches the mirror off and on: a mirror which is off lets the beam pass
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override
	{
		if( ShouldToggle( useType, pev->solid != SOLID_NOT ))
			SetSolid( pev->solid == SOLID_NOT );
	}

	STATE GetState( void ) override { return pev->solid != SOLID_NOT ? STATE_ON : STATE_OFF; }

	void SetLit( bool lit )
	{
		// a global state may forbid what the arriving beam would fire
		const bool gated = !FStringNull( m_iszGlobal ) && m_iGlobalMode >= 0
			&& gGlobalState.EntityGetState( m_iszGlobal ) != m_iGlobalMode;
		if( !lit )
		{
			Fire( m_iszUnlit );
		}
		else if( !gated && !( FBitSet( pev->spawnflags, SF_MIRROR_FIREONCE ) && m_bFired ))
		{
			m_bFired = true;
			Fire( m_iszLit );
		}
	}

	float Distance( float fallback ) const { return m_flDistance > 0.0f ? m_flDistance : fallback; }

	DECLARE_DATADESC();

private:
	void SetSolid( bool solid )
	{
		pev->solid = solid ? SOLID_BBOX : SOLID_NOT;
		UTIL_SetSize( pev, Vector( -MIRROR_HALF_SIZE, -MIRROR_HALF_SIZE, -MIRROR_HALF_SIZE ),
			Vector( MIRROR_HALF_SIZE, MIRROR_HALF_SIZE, MIRROR_HALF_SIZE ));
		RelinkEntity( FALSE );
	}

	void Fire( string_t target )
	{
		if( !FStringNull( target ))
			UTIL_FireTargets( target, this, this, USE_TOGGLE, 0.0f );
	}

	string_t	m_iszLit = iStringNull;
	string_t	m_iszUnlit = iStringNull;
	string_t	m_iszGlobal = iStringNull;
	int	m_iGlobalMode = -1;
	float	m_flDistance = 0.0f;
	bool	m_bFired = false;
};

LINK_ENTITY_TO_CLASS( env_lasermirror, CLaserMirror );

BEGIN_DATADESC( CLaserMirror )
	DEFINE_KEYFIELD( m_iszLit, FIELD_STRING, "activated_target" ),
	DEFINE_KEYFIELD( m_iszUnlit, FIELD_STRING, "snoozed_target" ),
	DEFINE_KEYFIELD( m_iszGlobal, FIELD_STRING, "globalstate" ),
	DEFINE_KEYFIELD( m_iGlobalMode, FIELD_INTEGER, "useglobalstatewhen" ),
	DEFINE_KEYFIELD( m_flDistance, FIELD_FLOAT, "searchdistance" ),
	DEFINE_FIELD( m_bFired, FIELD_BOOLEAN ),
END_DATADESC()

class CMirroredLaser : public CPointEntity
{
	DECLARE_CLASS( CMirroredLaser, CPointEntity );
public:
	void Precache( void ) override { PRECACHE_MODEL( "sprites/laserbeam.spr" ); }

	void KeyValue( KeyValueData *pkvd ) override
	{
		if( !ReadKey( pkvd, "searchdistance", m_flDistance ) && !ReadKey( pkvd, "maxstep", m_iMaxSteps )
			&& !ReadKey( pkvd, "damage", pev->dmg ))
			BaseClass::KeyValue( pkvd );
	}

	void Spawn( void ) override
	{
		Precache();
		if( m_flDistance <= 0.0f )
			m_flDistance = 1024.0f;
		m_iMaxSteps = m_iMaxSteps <= 0 ? MIRROR_MAX_STEPS : Q_min( m_iMaxSteps, MIRROR_MAX_STEPS );
		if( pev->rendercolor == g_vecZero )
			pev->rendercolor = Vector( 0, 255, 0 );
		if( !pev->renderamt )
			pev->renderamt = 150;
		pev->solid = SOLID_NOT;
		m_bOn = FStringNull( pev->targetname ) || FBitSet( pev->spawnflags, SF_MIRRORED_LASER_STARTON );
		if( m_bOn )
			pev->nextthink = gpGlobals->time + 0.5f;	// the mirrors have to exist
	}

	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override
	{
		if( !ShouldToggle( useType, m_bOn ))
			return;
		m_bOn = !m_bOn;
		pev->nextthink = gpGlobals->time + 0.01f;
	}

	STATE GetState( void ) override { return m_bOn ? STATE_ON : STATE_OFF; }

	void Think( void ) override
	{
		CBaseEntity *mirrors[MIRROR_MAX_STEPS] = {};
		int count = 0;
		int segments = 0;

		if( m_bOn )
		{
			Trace( mirrors, count, segments );
			pev->nextthink = gpGlobals->time + MIRROR_INTERVAL;
		}

		for( int i = segments; i < MIRROR_MAX_STEPS; i++ )
		{
			if( m_hBeam[i] != NULL )
				UTIL_Remove( m_hBeam[i] );
			m_hBeam[i] = NULL;
		}

		Notify( mirrors, count );
	}

	void UpdateOnRemove( void ) override
	{
		for( EHANDLE &beam : m_hBeam )
		{
			if( beam != NULL )
				UTIL_Remove( beam );
			beam = NULL;
		}
		BaseClass::UpdateOnRemove();
	}

	DECLARE_DATADESC();

private:
	// a brush which mirrors the beam by the slope of its face
	static bool Reflects( CBaseEntity *pHit, const TraceResult &tr )
	{
		if( FClassnameIs( pHit->pev, "func_lasermirror" ))
			return true;
		if( UTIL_GetModelType( pHit->pev->modelindex ) != mod_brush )
			return false;
		const char *texture = TRACE_TEXTURE( pHit->edict(), tr.vecEndPos + tr.vecPlaneNormal * 2, tr.vecEndPos - tr.vecPlaneNormal * 2 );
		return texture && !Q_strnicmp( texture, "reflect", 7 );
	}

	void Trace( CBaseEntity *mirrors[], int &count, int &segments )
	{
		UTIL_MakeVectors( GetAbsAngles( ));
		Vector start = GetAbsOrigin();
		Vector dir = gpGlobals->v_forward;
		float distance = m_flDistance;
		edict_t *ignore = edict();

		while( segments < m_iMaxSteps )
		{
			TraceResult tr;
			UTIL_TraceLine( start, start + dir * distance, dont_ignore_monsters, ignore, &tr );
			CBaseEntity *pHit = tr.flFraction < 1.0f ? CBaseEntity::Instance( tr.pHit ) : NULL;
			CLaserMirror *pMirror = pHit && FClassnameIs( pHit->pev, "env_lasermirror" ) ? static_cast<CLaserMirror *>( pHit ) : NULL;

			if( pMirror )
			{
				SetSegment( segments++, start, pMirror->GetAbsOrigin( ));
				bool seen = false;
				for( int i = 0; i < count; i++ )
					seen |= mirrors[i] == pMirror;
				if( seen )
					break;	// a closed ring
				mirrors[count++] = pMirror;
				if( FBitSet( pMirror->pev->spawnflags, SF_MIRROR_FINAL ))
					break;
				start = pMirror->GetAbsOrigin();
				UTIL_MakeVectors( pMirror->GetAbsAngles( ));
				dir = gpGlobals->v_forward;
				distance = pMirror->Distance( m_flDistance );
				ignore = pMirror->edict();
				continue;
			}

			CBeam *pBeam = SetSegment( segments++, start, tr.vecEndPos );
			if( !pHit )
				break;
			if( Reflects( pHit, tr ))
			{
				dir = dir - tr.vecPlaneNormal * ( 2.0f * DotProduct( dir, tr.vecPlaneNormal ));
				start = tr.vecEndPos + dir;
				ignore = tr.pHit;
				continue;
			}
			if( pBeam && pev->dmg > 0.0f )
				pBeam->BeamDamageInstant( &tr, pev->dmg * MIRROR_INTERVAL );
			break;
		}
	}

	CBeam *SetSegment( int index, const Vector &start, const Vector &end )
	{
		CBeam *pBeam = static_cast<CBeam *>( static_cast<CBaseEntity *>( m_hBeam[index] ));
		if( !pBeam )
		{
			pBeam = CBeam::BeamCreate( "sprites/laserbeam.spr", 32 );
			if( !pBeam )
				return NULL;
			m_hBeam[index] = pBeam;
		}
		pBeam->PointsInit( start, end );
		pBeam->SetColor( pev->rendercolor.x, pev->rendercolor.y, pev->rendercolor.z );	// env_render may change it
		pBeam->SetBrightness( pev->renderamt );
		pBeam->SetScrollRate( 35 );
		pBeam->SetNoise( 1 );
		return pBeam;
	}

	// tells the mirrors the beam has reached or lost
	void Notify( CBaseEntity *mirrors[], int count )
	{
		CBaseEntity *before[MIRROR_MAX_STEPS];
		for( int i = 0; i < MIRROR_MAX_STEPS; i++ )
			before[i] = m_hLit[i];
		// remember first: a fired target may use this laser again
		for( int i = 0; i < MIRROR_MAX_STEPS; i++ )
			m_hLit[i] = i < count ? mirrors[i] : NULL;

		for( CBaseEntity *old : before )
		{
			bool still = false;
			for( int i = 0; i < count; i++ )
				still |= mirrors[i] == old;
			if( old && !still )
				static_cast<CLaserMirror *>( old )->SetLit( false );
		}
		for( int i = 0; i < count; i++ )
		{
			bool known = false;
			for( CBaseEntity *old : before )
				known |= old == mirrors[i];
			if( !known )
				static_cast<CLaserMirror *>( mirrors[i] )->SetLit( true );
		}
	}

	EHANDLE	m_hBeam[MIRROR_MAX_STEPS];
	EHANDLE	m_hLit[MIRROR_MAX_STEPS];
	float	m_flDistance = 0.0f;
	int	m_iMaxSteps = 0;
	bool	m_bOn = false;
};

LINK_ENTITY_TO_CLASS( env_mirroredlaser, CMirroredLaser );

BEGIN_DATADESC( CMirroredLaser )
	DEFINE_ARRAY( m_hBeam, FIELD_EHANDLE, MIRROR_MAX_STEPS ),
	DEFINE_ARRAY( m_hLit, FIELD_EHANDLE, MIRROR_MAX_STEPS ),
	DEFINE_KEYFIELD( m_flDistance, FIELD_FLOAT, "searchdistance" ),
	DEFINE_KEYFIELD( m_iMaxSteps, FIELD_INTEGER, "maxstep" ),
	DEFINE_FIELD( m_bOn, FIELD_BOOLEAN ),
END_DATADESC()
