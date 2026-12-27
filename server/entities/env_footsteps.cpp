/*
env_footsteps.cpp - the steps of the player sound like another material

As a brush it is a zone, as a point entity it is switched by triggers for their activator.
The idea is the one of Spirit of Half-Life; here it names a material of scripts/*.mat, so that
client and server play the same sounds.
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"

class CEnvFootsteps : public CBaseEntity
{
	DECLARE_CLASS( CEnvFootsteps, CBaseEntity );
public:
	void Spawn( void );
	void KeyValue( KeyValueData *pkvd );
	void Touch( CBaseEntity *pOther );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	int ObjectCaps( void ) { return BaseClass::ObjectCaps() & ~FCAP_ACROSS_TRANSITION; }

	DECLARE_DATADESC();

private:
	string_t	m_iszMaterial;
};

LINK_ENTITY_TO_CLASS( env_footsteps, CEnvFootsteps );

BEGIN_DATADESC( CEnvFootsteps )
	DEFINE_KEYFIELD( m_iszMaterial, FIELD_STRING, "material" ),
END_DATADESC()

void CEnvFootsteps::KeyValue( KeyValueData *pkvd )
{
	if( FStrEq( pkvd->szKeyName, "material" ))
	{
		m_iszMaterial = ALLOC_STRING( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else BaseClass::KeyValue( pkvd );
}

void CEnvFootsteps::Spawn( void )
{
	if( FStringNull( m_iszMaterial ))
		ALERT( at_warning, "env_footsteps \"%s\" has no material\n", GetTargetname( ));
	pev->movetype = MOVETYPE_NONE;
	pev->solid = SOLID_NOT;
	pev->effects |= EF_NODRAW;

	if( pev->model && STRING( pev->model )[0] == '*' )
	{
		pev->solid = SOLID_TRIGGER;
		SET_MODEL( edict(), STRING( pev->model ));
	}
}

void CEnvFootsteps::Touch( CBaseEntity *pOther )
{
	if( !pOther->IsPlayer( ))
		return;
	CBasePlayer *pPlayer = (CBasePlayer *)pOther;
	pPlayer->m_iszStepZone = m_iszMaterial;
	pPlayer->m_flStepZoneUntil = gpGlobals->time + 0.2f;
}

void CEnvFootsteps::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	CBaseEntity *pOther = pActivator && pActivator->IsPlayer() ? pActivator : CBaseEntity::Instance( INDEXENT( 1 ));
	if( !pOther || !pOther->IsPlayer( ))
		return;

	CBasePlayer *pPlayer = (CBasePlayer *)pOther;
	if( ShouldToggle( useType, pPlayer->m_iszStepSet == m_iszMaterial ))
		pPlayer->m_iszStepSet = pPlayer->m_iszStepSet == m_iszMaterial ? iStringNull : m_iszMaterial;
}
