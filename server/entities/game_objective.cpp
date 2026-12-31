/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "player_entity.h"
#include "key_reader.h"
#include "user_messages.h"
#include "gamerules.h"
#include "coop.h"

#define SF_OBJECTIVE_REPEATABLE		BIT( 0 )
#define SF_OBJECTIVE_DONT_NOTIFY	BIT( 1 )

// shows a mission objective in the HUD, ticks it off or takes it away
class CGameObjective : public CPointEntity
{
	DECLARE_CLASS( CGameObjective, CPointEntity );
public:
	void KeyValue( KeyValueData *pkvd ) override
	{
		if( FStrEq( pkvd->szKeyName, "action" ))
		{
			pev->impulse = atoi( pkvd->szValue );
			pkvd->fHandled = TRUE;
		}
		else if( FStrEq( pkvd->szKeyName, "marker" ))
		{
			pev->noise3 = ALLOC_STRING( pkvd->szValue );
			pkvd->fHandled = TRUE;
		}
		else BaseClass::KeyValue( pkvd );
	}

	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) override
	{
		if( FStringNull( pev->netname ))
			ALERT( at_warning, "%s \"%s\" has no objective name\n", GetClassname(), GetTargetname( ));
		else if( g_pGameRules->IsCoOp( ))
			Coop_SetObjective( pev->netname, pev->message, pev->impulse, pev->noise3, !FBitSet( pev->spawnflags, SF_OBJECTIVE_DONT_NOTIFY ));
		else if( CBasePlayer *pPlayer = UTIL_TargetPlayer( pActivator, false ))
			pPlayer->SetObjective( pev->netname, pev->message, pev->impulse, pev->noise3, !FBitSet( pev->spawnflags, SF_OBJECTIVE_DONT_NOTIFY ));
		if( !FBitSet( pev->spawnflags, SF_OBJECTIVE_REPEATABLE ))
			UTIL_Remove( this );
	}
};

LINK_ENTITY_TO_CLASS( game_objective, CGameObjective );
