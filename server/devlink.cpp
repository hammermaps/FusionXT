/*
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "devlink.h"
#include "devlink_socket.h"
#include "worldformat/pxwm_c_api.h"
#include "user_messages.h"
#include "material.h"
#include <vector>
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
	int	editorId;
};
std::map<int, Placed> s_placed;

// the brushes of the map with the numbers of the editor (EDID), read when first asked for
struct EditorBrush
{
	uint32_t		id, entity;
	std::vector<float>	planes;
};
std::vector<EditorBrush> s_brushes;
bool s_brushesRead;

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

void DevLink_Parsed( edict_t *ent, int editorId )
{
	const int index = ENTINDEX( ent );
	if( index == 0 )
	{
		// the world comes first
		s_placed.clear();
		s_brushes.clear();
		s_brushesRead = false;
	}
	s_placed[index] = { ent->serialnumber, ent->v.origin, editorId };
}

namespace
{
void ReadBrushes()
{
	if( s_brushesRead )
		return;
	s_brushesRead = true;

	char path[256];
	Q_snprintf( path, sizeof( path ), "maps/%s.pxwm", STRING( gpGlobals->mapname ));
	int length = 0;
	byte *file = LOAD_FILE( path, &length );
	if( !file )
		return;

	char error[256] = "";
	pxwm_world_t *world = pxwm_world_load_bytes( file, length, error, sizeof( error ));
	FREE_FILE( file );
	size_t size = 0;
	const uint8_t *data = world ? pxwm_world_editor_ids( world, &size ) : nullptr;

	size_t at = 0;
	const auto read = [&]( void *out, size_t bytes )
	{
		if( !data || bytes > size - at )
			return false;
		memcpy( out, data + at, bytes );
		at += bytes;
		return true;
	};

	uint32_t header[2];
	if( read( header, sizeof( header )) && header[0] == 1 )
	{
		for( uint32_t i = 0; i < header[1]; i++ )
		{
			uint32_t info[3];
			if( !read( info, sizeof( info )) || info[2] > 1024 )
				break;
			EditorBrush brush = { info[0], info[1], std::vector<float>( info[2] * 4 ) };
			if( !read( brush.planes.data(), brush.planes.size() * sizeof( float )))
				break;
			s_brushes.push_back( std::move( brush ));
		}
	}
	if( world )
		pxwm_world_free( world );
}

// the brush which has the hit face, 0 if the map does not say
int BrushAt( const Vector &point, const Vector &normal )
{
	ReadBrushes();

	int best = 0;
	float bestDistance = 1.0f;	// the hit lies a hair above the face

	for( const EditorBrush &brush : s_brushes )
	{
		float onFace = 1e9f;
		bool outside = brush.planes.empty();
		for( size_t i = 0; i + 3 < brush.planes.size() && !outside; i += 4 )
		{
			const Vector face( brush.planes[i], brush.planes[i + 1], brush.planes[i + 2] );
			const float above = DotProduct( face, point ) - brush.planes[i + 3];
			outside = above > 1.0f;
			if( DotProduct( face, normal ) > 0.95f )
				onFace = Q_min( onFace, fabs( above ));
		}
		if( !outside && onFace <= bestDistance )
		{
			bestDistance = onFace;
			best = brush.id;
		}
	}
	return best;
}

// the box around a brush: the corners are where three of its planes meet
bool BrushSize( int id, Vector &size )
{
	for( const EditorBrush &brush : s_brushes )
	{
		if( (int)brush.id != id )
			continue;

		const size_t count = brush.planes.size() / 4;
		const auto normal = [&]( size_t i ) { return Vector( brush.planes[i * 4], brush.planes[i * 4 + 1], brush.planes[i * 4 + 2] ); };
		const auto distance = [&]( size_t i ) { return brush.planes[i * 4 + 3]; };
		Vector mins( 1e9f, 1e9f, 1e9f ), maxs( -1e9f, -1e9f, -1e9f );

		for( size_t a = 0; a < count; a++ )
		for( size_t b = a + 1; b < count; b++ )
		for( size_t c = b + 1; c < count; c++ )
		{
			const float volume = DotProduct( normal( a ), CrossProduct( normal( b ), normal( c )));
			if( fabs( volume ) < 0.001f )
				continue;
			const Vector corner = ( CrossProduct( normal( b ), normal( c )) * distance( a ) + CrossProduct( normal( c ), normal( a )) * distance( b )
				+ CrossProduct( normal( a ), normal( b )) * distance( c )) * ( 1.0f / volume );
			bool inside = true;
			for( size_t i = 0; i < count && inside; i++ )
				inside = DotProduct( normal( i ), corner ) - distance( i ) < 0.1f;
			for( int axis = 0; axis < 3 && inside; axis++ )
			{
				mins[axis] = Q_min( mins[axis], corner[axis] );
				maxs[axis] = Q_max( maxs[axis], corner[axis] );
			}
		}
		size = maxs - mins;
		return mins.x <= maxs.x;
	}
	return false;
}

// what a player looks at
struct Aimed
{
	CBaseEntity	*entity = nullptr;	// NULL: the world
	bool		mapped = true;	// false: made while the game runs
	Vector		placed = g_vecZero;	// where the map puts the entity
	int		entityId = 0;
	int		brushId = 0;
	bool		brushHit = false;	// point and normal are set, in map coordinates
	Vector		point = g_vecZero, normal = g_vecZero;
	const char	*texture = "";
	Vector		hit = g_vecZero;	// where the crosshair meets it, in the game
	float		distance = 0.0f;
};

bool Aim( CBaseEntity *pPlayer, Aimed &out )
{
	UTIL_MakeVectors( pPlayer->pev->v_angle );
	const Vector eye = pPlayer->EyePosition();
	const Vector forward = gpGlobals->v_forward;
	const Vector end = eye + forward * PICK_DISTANCE;
	TraceResult tr;
	UTIL_TraceLine( eye, end, dont_ignore_monsters, pPlayer->edict(), &tr );

	out.entity = IconInView( eye, forward, ( tr.vecEndPos - eye ).Length( ));
	const bool icon = out.entity != NULL;
	if( !icon && tr.flFraction < 1.0f && tr.pHit && ENTINDEX( tr.pHit ) > 0 )
		out.entity = CBaseEntity::Instance( tr.pHit );

	// the sky is not something to select
	if( !out.entity && ( tr.flFraction >= 1.0f || UTIL_PointContents( tr.vecEndPos + forward * 2.0f ) == CONTENTS_SKY ))
		return false;

	// where the map has put it, movers and monsters have left that place since
	const auto found = s_placed.find( out.entity ? out.entity->entindex() : 0 );
	const bool known = found != s_placed.end() && ( !out.entity || found->second.serial == out.entity->edict()->serialnumber );
	if( known )
	{
		out.placed = out.entity ? found->second.origin : g_vecZero;
		out.entityId = found->second.editorId;
	}
	out.mapped = !out.entity || known;

	if( !icon && ( !out.entity || IsBrushModel( out.entity )))
	{
		out.brushHit = true;
		out.point = tr.vecEndPos;
		out.normal = tr.vecPlaneNormal;
		if( out.entity )
		{
			out.point = out.point - out.entity->pev->origin;
			if( out.entity->pev->angles != g_vecZero )
			{
				UTIL_MakeVectors( out.entity->pev->angles );
				const auto local = []( const Vector &v )
				{
					return Vector( DotProduct( v, gpGlobals->v_forward ), -DotProduct( v, gpGlobals->v_right ), DotProduct( v, gpGlobals->v_up ));
				};
				out.point = local( out.point );
				out.normal = local( out.normal );
			}
			out.point = out.point + out.placed;
		}
		out.brushId = BrushAt( out.point, out.normal );
	}

	out.hit = icon ? out.entity->pev->origin : tr.vecEndPos;
	out.distance = ( out.hit - eye ).Length();

	if( out.brushHit )
	{
		const char *texture = TRACE_TEXTURE( out.entity ? out.entity->edict() : INDEXENT( 0 ), eye, end );
		out.texture = texture ? texture : "";
	}
	return true;
}

// "func_door door1 · entity 7 · brush 42"
const char *Describe( const Aimed &aimed )
{
	static char text[256];
	if( aimed.entity )
		Q_snprintf( text, sizeof( text ), "%s %s", STRING( aimed.entity->pev->classname ), STRING( aimed.entity->pev->targetname ));
	else Q_snprintf( text, sizeof( text ), "wall %s", aimed.texture );

	if( !aimed.mapped )
		Q_strncat( text, " (not from the map)", sizeof( text ));
	if( aimed.entity && aimed.entityId )
		Q_strncat( text, UTIL_VarArgs((char *)" | entity ID %i", aimed.entityId ), sizeof( text ));
	if( aimed.brushId )
		Q_strncat( text, UTIL_VarArgs((char *)" | brush ID %i", aimed.brushId ), sizeof( text ));
	return text;
}

// the box on the screen; "@..." are fixed texts which the client translates
void ShowPanel( CBaseEntity *pPlayer, const Aimed &aimed, const char *footer )
{
	std::vector<std::pair<const char *, std::string>> rows;
	const auto number = []( float value ) { return std::to_string( (int)floor( value + 0.5f )); };
	const auto triple = [&]( const Vector &v, const char *between ) { return number( v.x ) + between + number( v.y ) + between + number( v.z ); };

	if( aimed.entity && aimed.entity->pev->targetname )
		rows.emplace_back( "Name", STRING( aimed.entity->pev->targetname ));
	if( aimed.entity && aimed.entityId )
		rows.emplace_back( "Entity ID", std::to_string( aimed.entityId ));
	if( aimed.brushId )
		rows.emplace_back( "Brush ID", std::to_string( aimed.brushId ));
	if( aimed.entity && aimed.entity->pev->target )
		rows.emplace_back( "Target", STRING( aimed.entity->pev->target ));
	if( aimed.entity && aimed.entity->pev->health > 0.0f )
		rows.emplace_back( "Health", number( aimed.entity->pev->health ));

	if( aimed.brushHit )
	{
		const float up = aimed.normal.z;
		rows.emplace_back( "Face", up > 0.7f ? "@Floor" : up < -0.7f ? "@Ceiling" : fabs( up ) < 0.3f ? "@Side wall" : "@Slope" );
		if( *aimed.texture )
		{
			rows.emplace_back( "Texture", aimed.texture );
			const matdesc_t *material = COM_FindMaterial( aimed.texture );
			if( material && material->effects )
				rows.emplace_back( "Material", material->effects->name );
		}
	}

	Vector size;
	if( aimed.brushId && BrushSize( aimed.brushId, size ))
		rows.emplace_back( "Size", triple( size, " x " ));
	else if( aimed.entity )
		rows.emplace_back( "Size", triple( aimed.entity->pev->size, " x " ));
	rows.emplace_back( "Position", triple( aimed.entity ? aimed.entity->Center() : aimed.hit, "  " ));

	char distance[48];
	Q_snprintf( distance, sizeof( distance ), "%.1f m (%.0f)", aimed.distance * 0.0254f, aimed.distance );
	rows.emplace_back( "Distance", distance );

	MESSAGE_BEGIN( MSG_ONE, gmsgInspect, NULL, pPlayer->edict( ));
		WRITE_STRING( aimed.entity ? STRING( aimed.entity->pev->classname ) : "@Wall" );
		WRITE_STRING( !aimed.mapped ? "@Made while the game runs" : footer );
		WRITE_BYTE( rows.size( ));
		for( const auto &row : rows )
		{
			WRITE_STRING( row.first );
			WRITE_STRING( row.second.c_str( ));
		}
	MESSAGE_END();
}
}

void DevLink_WhatIs( CBaseEntity *pPlayer )
{
	Aimed aimed;
	if( !Aim( pPlayer, aimed ))
		return;
	const char *text = UTIL_VarArgs((char *)"%s\n", Describe( aimed ));
	ClientPrint( pPlayer->pev, HUD_PRINTCONSOLE, text );	// to be copied into a report
	ShowPanel( pPlayer, aimed, "" );
}

void DevLink_Pick( CBaseEntity *pPlayer, bool add )
{
	if( !s_link.Connected( ))
	{
		ClientPrint( pPlayer->pev, HUD_PRINTCENTER, "no editor connected\n" );
		return;
	}

	Aimed aimed;
	if( !Aim( pPlayer, aimed ))
		return;

	std::string json = "{\"type\":\"pick\",\"class\":";
	AppendString( json, aimed.entity ? STRING( aimed.entity->pev->classname ) : "worldspawn" );
	json += ",\"name\":";
	AppendString( json, aimed.entity ? STRING( aimed.entity->pev->targetname ) : "" );
	json += add ? ",\"add\":true" : ",\"add\":false";
	json += aimed.mapped ? ",\"mapped\":true,\"origin\":" : ",\"mapped\":false,\"origin\":";
	AppendVector( json, aimed.placed );
	json += ",\"id\":" + std::to_string( aimed.entityId ) + ",\"brush\":" + std::to_string( aimed.brushId );
	if( aimed.brushHit )
	{
		json += ",\"point\":";
		AppendVector( json, aimed.point );
		json += ",\"normal\":";
		AppendVector( json, aimed.normal );
	}
	json += '}';
	s_link.Send( json );

	ShowPanel( pPlayer, aimed, "@Selected in the editor" );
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
