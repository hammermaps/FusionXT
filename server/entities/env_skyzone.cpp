/*
env_skyzone.cpp - changes the sky while the game runs, e.g. on the way through a tunnel

As a brush it is a zone, as a point entity it is switched by triggers. The sky is the
movevar sv_skyname: it goes to all players and into the saved games, the renderer
takes the new pictures and rebuilds the reflections.
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "triggers.h"

class CEnvSkyZone : public CBaseTrigger
{
	DECLARE_CLASS( CEnvSkyZone, CBaseTrigger );
public:
	void Spawn( void );
	void KeyValue( KeyValueData *pkvd );
	void Touch( CBaseEntity *pOther );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	STATE GetState( void ) { return IsCurrent( m_iszSky ) ? STATE_ON : STATE_OFF; }

	DECLARE_DATADESC();

private:
	static bool IsCurrent( string_t sky ) { return !FStringNull( sky ) && !Q_stricmp( CVAR_GET_STRING( "sv_skyname" ), STRING( sky )); }
	void SetSky( bool back, CBaseEntity *pActivator );

	string_t	m_iszSky;
	string_t	m_iszBackSky;		// sky behind the zone, against its angles
	string_t	m_iszBackTarget;
	string_t	m_sMaster;
};

LINK_ENTITY_TO_CLASS( env_skyzone, CEnvSkyZone );

BEGIN_DATADESC( CEnvSkyZone )
	DEFINE_KEYFIELD( m_iszSky, FIELD_STRING, "skyname" ),
	DEFINE_KEYFIELD( m_iszBackSky, FIELD_STRING, "backsky" ),
	DEFINE_KEYFIELD( m_iszBackTarget, FIELD_STRING, "backtarget" ),
	DEFINE_KEYFIELD( m_sMaster, FIELD_STRING, "master" ),
END_DATADESC()

void CEnvSkyZone::KeyValue( KeyValueData *pkvd )
{
	pkvd->fHandled = TRUE;

	if( FStrEq( pkvd->szKeyName, "skyname" ))
		m_iszSky = ALLOC_STRING( pkvd->szValue );
	else if( FStrEq( pkvd->szKeyName, "backsky" ))
		m_iszBackSky = ALLOC_STRING( pkvd->szValue );
	else if( FStrEq( pkvd->szKeyName, "backtarget" ))
		m_iszBackTarget = ALLOC_STRING( pkvd->szValue );
	else if( FStrEq( pkvd->szKeyName, "master" ))
		m_sMaster = ALLOC_STRING( pkvd->szValue );
	else
	{
		pkvd->fHandled = FALSE;
		BaseClass::KeyValue( pkvd );
	}
}

void CEnvSkyZone::Spawn( void )
{
	if( FStringNull( m_iszSky ))
		ALERT( at_warning, "env_skyzone \"%s\" has no skyname\n", GetTargetname( ));

	if( pev->model && STRING( pev->model )[0] == '*' )
	{
		InitTrigger();	// turns the angles into movedir
		return;
	}

	pev->solid = SOLID_NOT;
	pev->movetype = MOVETYPE_NONE;
	pev->effects |= EF_NODRAW;
}

void CEnvSkyZone::Touch( CBaseEntity *pOther )
{
	if( !pOther->IsPlayer() || !UTIL_IsMasterTriggered( m_sMaster, pOther ))
		return;

	// without backsky the direction does not matter
	const float along = DotProduct( pOther->pev->velocity, pev->movedir );
	if( !FStringNull( m_iszBackSky ))
	{
		if( fabs( along ) < 10.0f )
			return;		// standing or walking across keeps the sky
		SetSky( along < 0.0f, pOther );
	}
	else SetSky( false, pOther );
}

void CEnvSkyZone::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if( !UTIL_IsMasterTriggered( m_sMaster, pActivator ))
		return;

	if( useType == USE_OFF )
		SetSky( true, pActivator );
	else if( useType == USE_TOGGLE && !FStringNull( m_iszBackSky ))
		SetSky( IsCurrent( m_iszSky ), pActivator );
	else SetSky( false, pActivator );
}

void CEnvSkyZone::SetSky( bool back, CBaseEntity *pActivator )
{
	const string_t sky = back ? m_iszBackSky : m_iszSky;
	if( FStringNull( sky ) || IsCurrent( sky ))
		return;

	CVAR_SET_STRING( "sv_skyname", STRING( sky ));

	// fog, clouds or music of the other side
	const string_t fire = back ? m_iszBackTarget : pev->target;
	if( !FStringNull( fire ))
		UTIL_FireTargets( fire, pActivator, this, USE_TOGGLE, 0 );
}
