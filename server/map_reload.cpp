// Copyright (C) 2027 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// map_reload: starts the map again after it or its entity patch (maps/<map>.ent) was changed, and puts the player
// back where they were, with their equipment. The level itself is not kept: entities are as the map says.

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "coop.h"
#include "map_reload.h"
#include "filesystem_utils.h"

static cvar_t g_watch = { "map_reload_watch", "0", 0 };

static struct
{
	char	map[64];
	Vector	origin, angles;
	int	movetype, flags;
	bool	pending;
} g_place;

// file times of the map which is running, and when to look at them again
static long g_mapTime, g_patchTime;
// what was seen last: the compilers write the files one after another, wait until they are quiet
static long g_seenMapTime, g_seenPatchTime;
static int g_quiet;
static float g_nextCheck;

static long FileTime( const char *extension )
{
	char path[128];
	Q_snprintf( path, sizeof( path ), "maps/%s%s", STRING( gpGlobals->mapname ), extension );

	return fs::GetFileTime( path );
}

// a native PXWM map is maps/<map>.pxwm
static long MapTime()
{
	return Q_max( FileTime( ".bsp" ), FileTime( ".pxwm" ));
}

static void Reload()
{
	CBasePlayer *player = (CBasePlayer *)UTIL_PlayerByIndex( 1 );

	g_place.pending = false;
	if( player && player->IsAlive( ))
	{
		Q_strncpy( g_place.map, STRING( gpGlobals->mapname ), sizeof( g_place.map ));
		g_place.origin = player->GetAbsOrigin();
		g_place.angles = player->pev->v_angle;
		g_place.movetype = player->pev->movetype;
		g_place.flags = player->pev->flags & ( FL_GODMODE | FL_NOTARGET );
		g_place.pending = true;
		Equipment_Keep( player );
	}

	// in a game with others "changelevel" keeps them connected
	char command[128];
	Q_snprintf( command, sizeof( command ), "%s %s\n", gpGlobals->maxClients > 1 ? "changelevel" : "map",
		STRING( gpGlobals->mapname ));
	SERVER_COMMAND( command );
}

void MapReload_Init()
{
	CVAR_REGISTER( &g_watch );
	g_engfuncs.pfnAddServerCommand( "map_reload", Reload );
}

void MapReload_MapStarted()
{
	g_mapTime = MapTime();
	g_patchTime = FileTime( ".ent" );
	g_seenMapTime = g_mapTime;
	g_seenPatchTime = g_patchTime;
	g_quiet = 0;
	g_nextCheck = 0.0f;
}

void MapReload_Think()
{
	if( g_watch.value != 0.0f && gpGlobals->time >= g_nextCheck )
	{
		g_nextCheck = gpGlobals->time + 1.0f;
		const long mapTime = MapTime(), patchTime = FileTime( ".ent" );
		if( mapTime != g_seenMapTime || patchTime != g_seenPatchTime )
			g_quiet = 0;
		else if(( mapTime != g_mapTime || patchTime != g_patchTime ) && ++g_quiet >= 3 )
		{
			// only once for a change
			g_mapTime = mapTime;
			g_patchTime = patchTime;
			Reload();
			return;
		}
		g_seenMapTime = mapTime;
		g_seenPatchTime = patchTime;
	}

	if( !g_place.pending || stricmp( g_place.map, STRING( gpGlobals->mapname )))
		return;

	// after the spawn has given the player what the map gives
	CBasePlayer *player = (CBasePlayer *)UTIL_PlayerByIndex( 1 );
	if( !player || !player->IsAlive() || gpGlobals->time < 1.5f )
		return;

	g_place.pending = false;
	Equipment_GiveBack( player );
	UTIL_SetOrigin( player, g_place.origin );
	player->SetAbsVelocity( g_vecZero );
	player->SetAbsAngles( Vector( 0, g_place.angles.y, 0 ));
	player->pev->v_angle = g_place.angles;
	player->pev->fixangle = TRUE;
	player->pev->movetype = g_place.movetype;
	player->pev->flags |= g_place.flags;
}
