/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
/*

hud_sprite.cpp - hud_sprite, split from player.cpp

*/

#include "extdll.h"
#include "util.h"

#include "cbase.h"
#include "entity_templates.h"
#include "player_templates.h"
#include "filesystem_utils.h"
#include "env_weather.h"
#include "player.h"
#include "monster_info.h"
#include "game_features.h"
#include "skill_values.h"
#include "trains.h"
#include "func_vehicle.h"
#include "nodes.h"
#include "weapon_templates.h"
#include "weapons.h"
#include "soundent.h"
#include "monsters.h"
#include "shake.h"
#include "decals.h"
#include "gamerules.h"
#include "game.h"
#include "hltv.h"
#include "user_messages.h"
#include "ropes/CRope.h"
#include "mathlib.h"
#include "weapons/egon.h"
#include "weapons/gauss.h"
#include "cycler_weapon.h"
#include "fx_flags.h"
#include <algorithm>
#include "safe_string.h"
#include "entity_templates.h"
#include "ai_utility.h"
#include "follow_trail.h"
#include "coop.h"


#define SF_HUDSPR_ACTIVE	BIT( 0 )

class CHudSprite : public CBaseEntity
{
	DECLARE_CLASS( CHudSprite, CBaseEntity );
public:
	void Spawn( void );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	STATE GetState( void ) { return FBitSet( pev->spawnflags, SF_HUDSPR_ACTIVE ) ? STATE_ON : STATE_OFF; }
	void StartMessage( CBasePlayer *pPlayer );
};

LINK_ENTITY_TO_CLASS( hud_sprite, CHudSprite );

void CHudSprite::Spawn( void )
{
	if( g_pGameRules->IsMultiplayer( ))
	{
		REMOVE_ENTITY( edict() );	// only in single
		return;
	}

	if( FStringNull( pev->targetname ))
	{
		SetBits( pev->spawnflags, SF_HUDSPR_ACTIVE );
	}
}

void CHudSprite :: StartMessage( CBasePlayer *pPlayer )
{
	if( GetState() == STATE_OFF ) return; // inactive

	MESSAGE_BEGIN( MSG_ONE, gmsgStatusIcon, NULL, pPlayer->pev );
		WRITE_BYTE( GetState() );
		WRITE_STRING( STRING( pev->model ));
		WRITE_BYTE( pev->rendercolor.x );
		WRITE_BYTE( pev->rendercolor.y );
		WRITE_BYTE( pev->rendercolor.z );
	MESSAGE_END();
}

void CHudSprite :: Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	CBasePlayer *players[COOP_MAX_PLAYERS];
	const int count = Coop_TargetPlayers( pActivator, players );

	if( ShouldToggle( useType ))
	{
		if( FBitSet( pev->spawnflags, SF_HUDSPR_ACTIVE ))
			ClearBits( pev->spawnflags, SF_HUDSPR_ACTIVE );
		else SetBits( pev->spawnflags, SF_HUDSPR_ACTIVE );
	}

	for( int i = 0; i < count; i++ )
	{
		MESSAGE_BEGIN( MSG_ONE, gmsgStatusIcon, NULL, players[i]->pev );
			WRITE_BYTE( GetState() );
			WRITE_STRING( STRING( pev->model ));
			WRITE_BYTE( pev->rendercolor.x );
			WRITE_BYTE( pev->rendercolor.y );
			WRITE_BYTE( pev->rendercolor.z );
		MESSAGE_END();
	}
}
