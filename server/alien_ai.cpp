/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "ai_hybrid.h"
#include "alien_ai.h"

#define GROUP_RANGE	768.0f

extern cvar_t ai_hybrid_debug;

bool AlienAI_Active( CBaseMonster *monster )
{
	return AI_Setting( AI_EXT_ALIENS ) != 0 && !monster->m_pCine;
}

void AlienAI_Log( CBaseMonster *monster, const char *what )
{
	if( ai_hybrid_debug.value != 0.0f )
		ALERT( at_console, "alien %i: %s\n", monster->entindex(), what );
}

// a place beside the monster which can be walked to; "seeing": the enemy is visible from there
static bool GoBeside( CBaseMonster *monster, bool seeing )
{
	if( monster->m_hEnemy == NULL )
		return false;
	Vector front = monster->m_vecEnemyLKP - monster->GetAbsOrigin();
	front.z = 0.0f;
	if( front.Length() < 1.0f )
		return false;
	front = front.Normalize();
	const Vector left( -front.y, front.x, 0.0f );
	const float first = RANDOM_LONG( 0, 1 ) ? 1.0f : -1.0f;

	for( float distance : { 160.0f, 96.0f, 256.0f } )
	{
		for( float side : { first, -first } )
		{
			const Vector spot = monster->GetAbsOrigin() + left * ( side * distance );
			if( monster->CheckLocalMove( monster->GetAbsOrigin(), spot, NULL, NULL ) != LOCALMOVE_VALID )
				continue;
			if( seeing )
			{
				TraceResult tr;
				UTIL_TraceLine( spot + monster->pev->view_ofs, monster->m_vecEnemyLKP + monster->m_hEnemy->pev->view_ofs,
					ignore_monsters, monster->edict(), &tr );
				if( tr.flFraction < 1.0f )
					continue;
			}
			if( monster->MoveToLocation( ACT_RUN, 2.0f, spot ))
				return true;
		}
	}
	return false;
}

bool AlienAI_SideStep( CBaseMonster *monster )
{
	return GoBeside( monster, false );
}

bool AlienAI_Peek( CBaseMonster *monster )
{
	return GoBeside( monster, true );
}

bool AlienAI_Distracts( CBaseMonster *monster )
{
	if( monster->m_hEnemy == NULL )
		return false;
	// with others of its kind at the same enemy, the nearest one does it
	const float own = ( monster->m_vecEnemyLKP - monster->GetAbsOrigin( )).Length();
	int others = 0;
	CBaseEntity *entity = NULL;
	while(( entity = UTIL_FindEntityByClassname( entity, STRING( monster->pev->classname ))) != NULL )
	{
		CBaseMonster *other = entity->MyMonsterPointer();
		if( !other || other == monster || !other->IsAlive() || (CBaseEntity *)other->m_hEnemy != (CBaseEntity *)monster->m_hEnemy
			|| ( other->GetAbsOrigin() - monster->GetAbsOrigin( )).Length() > GROUP_RANGE )
			continue;
		const float distance = ( monster->m_vecEnemyLKP - other->GetAbsOrigin( )).Length();
		if( distance < own || ( distance == own && other->entindex() < monster->entindex( )))
			return false;
		others++;
	}
	return others > 0;
}
