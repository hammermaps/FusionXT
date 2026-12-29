/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "talkmonster.h"
#include "scrap_pile.h"
#include "filesystem_utils.h"

#define SCRAP_MODEL		"models/metalplategibs.mdl"
#define SCRAP_CALL_RANGE	2048.0f

LINK_ENTITY_TO_CLASS( item_scrap_pile, CScrapPile );

BEGIN_DATADESC( CScrapPile )
	DEFINE_KEYFIELD( m_iParts, FIELD_INTEGER, "parts" ),
END_DATADESC()

void CScrapPile::KeyValue( KeyValueData *pkvd )
{
	if( FStrEq( pkvd->szKeyName, "parts" ))
	{
		m_iParts = atoi( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else BaseClass::KeyValue( pkvd );
}

void CScrapPile::Precache( void )
{
	if( pev->model )
		PRECACHE_MODEL( STRING( pev->model ));
}

void CScrapPile::Spawn( void )
{
	// without an own model a few plates, if the game has them
	if( !pev->model && fs::FileExists( SCRAP_MODEL ))
		pev->model = MAKE_STRING( SCRAP_MODEL );
	Precache();
	if( pev->model )
		SET_MODEL( edict(), STRING( pev->model ));
	pev->solid = SOLID_NOT;
	pev->movetype = MOVETYPE_NONE;
	UTIL_SetOrigin( this, GetAbsOrigin( ));
}

bool CScrapPile::TakePart( void )
{
	if( m_iParts <= 0 )
		return false;
	if( --m_iParts == 0 )
		pev->effects |= EF_NODRAW;
	return true;
}

CScrapPile *CScrapPile::Nearest( const Vector &origin, float radius )
{
	CScrapPile *best = NULL;
	CBaseEntity *entity = NULL;
	while(( entity = UTIL_FindEntityByClassname( entity, "item_scrap_pile" )) != NULL )
	{
		CScrapPile *pile = static_cast<CScrapPile *>( entity );
		const float distance = ( pile->GetAbsOrigin() - origin ).Length();
		if( pile->HasParts() && distance < radius )
		{
			best = pile;
			radius = distance;
		}
	}
	return best;
}

// a script asks for a turret beside the pile: the nearest engineer who can
void CScrapPile::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	CTalkMonster *best = NULL;
	float bestDistance = SCRAP_CALL_RANGE;
	CBaseEntity *entity = NULL;
	while(( entity = UTIL_FindEntityByClassname( entity, "monster_human_torch_ally" )) != NULL )
	{
		CBaseMonster *monster = entity->MyMonsterPointer();
		CTalkMonster *engineer = monster ? monster->MyTalkMonsterPointer() : NULL;
		const float distance = ( entity->GetAbsOrigin() - GetAbsOrigin( )).Length();
		if( engineer && engineer->CanBuildTurret() && distance < bestDistance )
		{
			best = engineer;
			bestDistance = distance;
		}
	}
	if( best && HasParts( ))
	{
		UTIL_MakeVectors( GetAbsAngles( ));
		best->BuildTurret( GetAbsOrigin() + gpGlobals->v_forward * 80.0f );
	}
}
