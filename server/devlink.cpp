/*
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "devlink.h"
#include "devlink_socket.h"
#include <cmath>
#include <map>
#include <string>

namespace
{
constexpr int PROTOCOL = 1;
constexpr float ACTOR_INTERVAL = 0.1f;
constexpr int MAX_ACTORS = 256;

CDevLinkSocket s_link;
float s_lastActors;

// entities of the map by index, the serial number tells whether it is still the same one
struct Placed
{
	int	serial;
	Vector	origin;
};
std::map<int, Placed> s_placed;

constexpr float PICK_DISTANCE = 8192.0f;
constexpr float ICON_RADIUS = 14.0f;	// entity_show draws icons 24 units wide

const char *Parameter( const char *name )
{
	char *next = nullptr;
	return (*g_engfuncs.CheckParm)( (char *)name, &next ) ? next : nullptr;
}

void Start()
{
	static bool tried;
	if( tried )
		return;
	tried = true;

	const char *port = Parameter( "-devlink" );
	const char *token = port ? Parameter( "-devlink_token" ) : nullptr;
	if( !token )
		return;
	if( s_link.Listen( Q_atoi( port ), token ))
		ALERT( at_console, "devlink: waiting for the editor on port %s\n", port );
	else
		ALERT( at_console, "devlink: cannot use port %s\n", port );
}

void AppendString( std::string &json, const char *text )
{
	json += '"';
	for( const unsigned char *c = (const unsigned char *)( text ? text : "" ); *c; c++ )
	{
		if( *c == '"' || *c == '\\' )
		{
			json += '\\';
			json += (char)*c;
		}
		else if( *c < 32 )
			json += ' ';
		else json += (char)*c;
	}
	json += '"';
}

void AppendNumber( std::string &json, float value )
{
	char text[32];
	Q_snprintf( text, sizeof( text ), "%.2f", std::isfinite( value ) ? value : 0.0f );
	json += text;
}

void AppendVector( std::string &json, const Vector &value )
{
	json += '[';
	AppendNumber( json, value.x );
	json += ',';
	AppendNumber( json, value.y );
	json += ',';
	AppendNumber( json, value.z );
	json += ']';
}

void AppendEntity( std::string &json, const char *prefix, CBaseEntity *pEntity )
{
	json += ",\"";
	json += prefix;
	json += "\":";
	AppendString( json, pEntity ? STRING( pEntity->pev->classname ) : "" );
	if( !pEntity )
		return;
	json += ",\"";
	json += prefix;
	json += "_name\":";
	// the name of a player says more than its internal targetname
	AppendString( json, STRING(( pEntity->pev->flags & FL_CLIENT ) ? pEntity->pev->netname : pEntity->pev->targetname ));
	// the helper which waits for a delay has no place
	if( FClassnameIs( pEntity->pev, "DelayedEvent" ))
		return;
	json += ",\"";
	json += prefix;
	json += "_origin\":";
	// brush entities have their origin at 0 0 0
	AppendVector( json, ( pEntity->pev->absmin + pEntity->pev->absmax ) * 0.5f );
}

void SendHello()
{
	std::string json = "{\"type\":\"hello\",\"version\":" + std::to_string( PROTOCOL ) + ",\"map\":";
	AppendString( json, STRING( gpGlobals->mapname ));
	json += '}';
	s_link.Send( json );
}

void SendActors()
{
	std::string json = "{\"type\":\"actors\",\"time\":";
	AppendNumber( json, gpGlobals->time );
	json += ",\"actors\":[";
	int count = 0;

	for( int i = 1; i < gpGlobals->maxEntities && count < MAX_ACTORS; i++ )
	{
		edict_t *ed = INDEXENT( i );
		if( !ed || ed->free || !( ed->v.flags & ( FL_CLIENT|FL_MONSTER )))
			continue;
		// an empty place for a player
		if(( ed->v.flags & FL_CLIENT ) && FStringNull( ed->v.netname ))
			continue;

		if( count++ )
			json += ',';
		json += "{\"id\":" + std::to_string( i ) + ",\"class\":";
		AppendString( json, STRING( ed->v.classname ));
		json += ",\"name\":";
		AppendString( json, STRING(( ed->v.flags & FL_CLIENT ) ? ed->v.netname : ed->v.targetname ));
		json += ( ed->v.flags & FL_CLIENT ) ? ",\"player\":true" : ",\"player\":false";
		json += ",\"origin\":";
		AppendVector( json, ed->v.origin );
		json += ",\"yaw\":";
		AppendNumber( json, ( ed->v.flags & FL_CLIENT ) ? ed->v.v_angle.y : ed->v.angles.y );
		json += ",\"health\":";
		AppendNumber( json, ed->v.health );
		json += ( ed->v.deadflag == DEAD_NO ) ? ",\"alive\":true}" : ",\"alive\":false}";
	}
	json += "]}";
	s_link.Send( json );
}
bool IsBrushModel( CBaseEntity *pEntity )
{
	return STRING( pEntity->pev->model )[0] == '*';
}

// the point entity (or trigger) whose icon of entity_show is under the crosshair
CBaseEntity *IconInView( const Vector &eye, const Vector &forward, float reach )
{
	if( CVAR_GET_FLOAT( "entity_show" ) <= 0.0f )
		return NULL;

	CBaseEntity *best = NULL;
	float bestAlong = Q_min( reach + 16.0f, CVAR_GET_FLOAT( "entity_show_range" ));

	for( int i = 1; i < gpGlobals->maxEntities; i++ )
	{
		edict_t *ed = INDEXENT( i );
		if( !ed || ed->free || !ed->pvPrivateData || ( ed->v.flags & FL_CLIENT ))
			continue;
		CBaseEntity *pEntity = CBaseEntity::Instance( ed );
		// solid brushes are hit by the trace itself
		if( !pEntity || pEntity->pev->solid == SOLID_BSP )
			continue;
		const Vector center = IsBrushModel( pEntity ) ? ( pEntity->pev->absmin + pEntity->pev->absmax ) * 0.5f : pEntity->GetAbsOrigin();
		const Vector delta = center - eye;
		const float along = DotProduct( delta, forward );
		if( along < 1.0f || along >= bestAlong || ( delta - forward * along ).Length() > ICON_RADIUS )
			continue;
		bestAlong = along;
		best = pEntity;
	}
	return best;
}
}

void DevLink_Parsed( edict_t *ent )
{
	const int index = ENTINDEX( ent );
	if( index == 0 )
		s_placed.clear();	// the world comes first
	s_placed[index] = { ent->serialnumber, ent->v.origin };
}

void DevLink_Pick( CBaseEntity *pPlayer, bool add )
{
	if( !s_link.Connected( ))
	{
		ClientPrint( pPlayer->pev, HUD_PRINTCENTER, "no editor connected\n" );
		return;
	}

	UTIL_MakeVectors( pPlayer->pev->v_angle );
	const Vector eye = pPlayer->EyePosition();
	const Vector forward = gpGlobals->v_forward;
	const Vector end = eye + forward * PICK_DISTANCE;
	TraceResult tr;
	UTIL_TraceLine( eye, end, dont_ignore_monsters, pPlayer->edict(), &tr );

	CBaseEntity *pPicked = IconInView( eye, forward, ( tr.vecEndPos - eye ).Length( ));
	const bool icon = pPicked != NULL;
	if( !icon && tr.flFraction < 1.0f && tr.pHit && ENTINDEX( tr.pHit ) > 0 )
		pPicked = CBaseEntity::Instance( tr.pHit );

	// the sky is not something to select
	if( !pPicked && ( tr.flFraction >= 1.0f || UTIL_PointContents( tr.vecEndPos + forward * 2.0f ) == CONTENTS_SKY ))
		return;

	std::string json = "{\"type\":\"pick\",\"class\":";
	AppendString( json, pPicked ? STRING( pPicked->pev->classname ) : "worldspawn" );
	json += ",\"name\":";
	AppendString( json, pPicked ? STRING( pPicked->pev->targetname ) : "" );
	json += add ? ",\"add\":true" : ",\"add\":false";

	// where the map has put it, movers and monsters have left that place since
	Vector placed = g_vecZero;
	bool mapped = true;
	if( pPicked )
	{
		const auto found = s_placed.find( pPicked->entindex( ));
		mapped = found != s_placed.end() && found->second.serial == pPicked->edict()->serialnumber;
		if( mapped )
			placed = found->second.origin;
	}
	json += mapped ? ",\"mapped\":true,\"origin\":" : ",\"mapped\":false,\"origin\":";
	AppendVector( json, placed );

	// for brushes also the spot which was hit, in the coordinates of the map
	if( !icon && ( !pPicked || IsBrushModel( pPicked )))
	{
		Vector point = tr.vecEndPos;
		Vector normal = tr.vecPlaneNormal;
		if( pPicked )
		{
			point = point - pPicked->pev->origin;
			if( pPicked->pev->angles != g_vecZero )
			{
				UTIL_MakeVectors( pPicked->pev->angles );
				const auto local = []( const Vector &v )
				{
					return Vector( DotProduct( v, gpGlobals->v_forward ), -DotProduct( v, gpGlobals->v_right ), DotProduct( v, gpGlobals->v_up ));
				};
				point = local( point );
				normal = local( normal );
			}
			point = point + placed;
		}
		json += ",\"point\":";
		AppendVector( json, point );
		json += ",\"normal\":";
		AppendVector( json, normal );
	}
	json += '}';
	s_link.Send( json );

	if( pPicked )
	{
		ClientPrint( pPlayer->pev, HUD_PRINTCENTER, UTIL_VarArgs((char *)( mapped ? "editor: %s %s\n" : "%s %s is not from the map\n" ),
			STRING( pPicked->pev->classname ), STRING( pPicked->pev->targetname )));
	}
	else
	{
		const char *texture = TRACE_TEXTURE( INDEXENT( 0 ), eye, end );
		ClientPrint( pPlayer->pev, HUD_PRINTCENTER, UTIL_VarArgs((char *)"editor: wall %s\n", texture ? texture : "" ));
	}
}

void DevLink_Frame( void )
{
	Start();

	const bool connected = s_link.Poll( g_engfuncs.pfnTime( ));
	if( !s_link.Connected( ))
		return;

	if( connected )
	{
		SendHello();
		s_lastActors = 0.0f;
	}

	// the time starts again with every map
	if( fabs( gpGlobals->time - s_lastActors ) >= ACTOR_INTERVAL )
	{
		s_lastActors = gpGlobals->time;
		SendActors();
	}
}

void DevLink_MapStart( void )
{
	if( !s_link.Connected( ))
		return;
	SendHello();
	s_lastActors = 0.0f;
}

void DevLink_Fire( const char *targetName, CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if( !s_link.Connected( ))
		return;

	// without the suffixes which pass values
	std::string name = targetName;
	name = name.substr( 0, name.find_first_of( ".(" ));

	// the game uses these on every spawn and death, whether the map has them or not
	const bool found = UTIL_FindEntityByTargetname( NULL, name.c_str(), pActivator ) != NULL;
	if( !found && ( !name.compare( 0, 11, "game_player" ) || !name.compare( 0, 9, "game_team" )))
		return;

	// in the order of USE_TYPE
	static const char *uses[] = { "off", "on", "set", "toggle", "reset", "remove" };
	std::string json = "{\"type\":\"fire\",\"time\":";
	AppendNumber( json, gpGlobals->time );
	json += ",\"target\":";
	AppendString( json, name.c_str( ));
	json += ",\"use\":";
	AppendString( json, useType >= 0 && useType < (int)ARRAYSIZE( uses ) ? uses[useType] : "other" );
	json += ",\"value\":";
	AppendNumber( json, value );
	json += found ? ",\"found\":true" : ",\"found\":false";
	AppendEntity( json, "source", pCaller );
	AppendEntity( json, "activator", pActivator );
	json += '}';
	s_link.Send( json );
}
