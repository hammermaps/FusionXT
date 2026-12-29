/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "ai_utility.h"
#include "follow_trail.h"
#include "ai_hybrid.h"

static void AI_AddPoint( CBasePlayer *player, const Vector &spot, int flags )
{
	const int slot = player->m_iTrailCount % AI_TRAIL_SIZE;
	player->m_vecTrail[slot] = spot;
	player->m_iTrailFlags[slot] = flags;
	player->m_iTrailCount++;
}

void AI_RecordTrail( CBasePlayer *player )
{
	if( !AI_Setting( AI_EXT_TRAIL ))
	{
		player->m_bTrailBroken = true;
		return;
	}

	// on a train or lift the places stay behind, it is no way to walk either
	CBaseEntity *ground = FBitSet( player->pev->flags, FL_ONGROUND ) ? player->GetGroundEntity() : NULL;
	if( ground != NULL && IsMovingGround( ground ) )
	{
		player->m_bTrailAir = false;
		player->m_bTrailBroken = true;
		return;
	}

	// flying, swimming and climbing is no way to walk
	if( player->pev->movetype != MOVETYPE_WALK || player->pev->waterlevel > 1 )
	{
		player->m_bTrailAir = false;
		player->m_bTrailBroken = true;
		return;
	}

	Vector feet = player->GetAbsOrigin();
	feet.z += player->pev->mins.z;
	const int ducked = FBitSet( player->pev->flags, FL_DUCKING ) ? AI_TRAIL_DUCKED : 0;

	if( !FBitSet( player->pev->flags, FL_ONGROUND ))
	{
		// the point where he takes off
		if( !player->m_bTrailAir && !player->m_bTrailBroken && player->m_iTrailCount > player->m_iTrailFirst )
		{
			const int last = ( player->m_iTrailCount - 1 ) % AI_TRAIL_SIZE;
			if(( player->m_vecTrail[last] - player->m_vecTrailGround ).Length() > 8.0f )
				AI_AddPoint( player, player->m_vecTrailGround, ducked );
		}
		player->m_bTrailAir = true;
		return;
	}

	const bool landed = player->m_bTrailAir;
	player->m_bTrailAir = false;

	if( player->m_iTrailCount > player->m_iTrailFirst && !player->m_bTrailBroken )
	{
		const int last = ( player->m_iTrailCount - 1 ) % AI_TRAIL_SIZE;
		const Vector way = feet - player->m_vecTrail[last];
		// teleported
		if( !landed && ( feet - player->m_vecTrailGround ).Length() > 256.0f )
			player->m_bTrailBroken = true;
		else if( !landed && way.Length2D() < AI_TRAIL_SPACING && fabs( way.z ) < 24.0f
			&& ducked == ( player->m_iTrailFlags[last] & AI_TRAIL_DUCKED ))
		{
			player->m_vecTrailGround = feet;
			return;
		}
	}

	if( player->m_bTrailBroken )
		player->m_iTrailFirst = player->m_iTrailCount;	// the old way does not lead here

	AI_AddPoint( player, feet, ducked | (( landed && !player->m_bTrailBroken ) ? AI_TRAIL_LEAP : 0 ));
	player->m_bTrailBroken = false;
	player->m_vecTrailGround = feet;
}
