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
#include <string>

namespace
{
constexpr int PROTOCOL = 1;
constexpr float ACTOR_INTERVAL = 0.1f;
constexpr int MAX_ACTORS = 256;

CDevLinkSocket s_link;
float s_lastActors;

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
