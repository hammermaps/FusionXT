/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "nodes.h"
#include "ggrenade.h"
#include "ai_hybrid.h"
#include "ai_traps.h"
#include <vector>
#include <queue>
#include <algorithm>
#include <float.h>

extern cvar_t ai_hybrid_debug;
static std::vector<EHANDLE> g_traps;

static CGrenade *AI_Trap( EHANDLE &handle )
{
	CBaseEntity *entity = handle;
	if( !entity )
		return nullptr;
	CGrenade *trap = static_cast<CGrenade *>( entity );
	return trap->m_iTrapSide != 0 ? trap : nullptr;
}

void AI_RegisterTrap( CBaseEntity *trap )
{
	for( EHANDLE &handle : g_traps )
	{
		if( !AI_Trap( handle ))
		{
			handle = trap;
			return;
		}
	}
	g_traps.emplace_back();
	g_traps.back() = trap;
}

void AI_ClearTraps( void )
{
	g_traps.clear();
}

bool AI_TrapInWay( CBaseMonster *monster, const Vector &start, const Vector &end )
{
	if( g_traps.empty( ))
		return false;

	const int side = monster->Classify();
	for( EHANDLE &handle : g_traps )
	{
		CGrenade *trap = AI_Trap( handle );
		// a charge is only set off with the own side out of reach
		if( !trap || trap->m_iTrapSide != side || !FClassnameIs( trap->pev, "monster_tripmine" ))
			continue;

		const Vector from = trap->GetAbsOrigin();
		const Vector &to = trap->m_vecTrapEnd;
		if( from.z < start.z - 8.0f || from.z > start.z + 80.0f )
			continue;
		if( AI_CrossesBeam( start.x, start.y, end.x, end.y, from.x, from.y, to.x, to.y ))
			return true;
	}
	return false;
}

// Dijkstra over the links, the precomputed routes know nothing about traps
static int AI_FindWay( CBaseMonster *monster, int *path, int maxCount, int source, int destination )
{
	const int hull = WorldGraph.HullIndex( monster );
	const int hullBit = 1 << hull;
	static std::vector<float> cost;
	static std::vector<int> previous;
	cost.assign( WorldGraph.m_cNodes, FLT_MAX );
	previous.assign( WorldGraph.m_cNodes, -1 );
	cost[source] = 0.0f;

	std::priority_queue<std::pair<float, int>, std::vector<std::pair<float, int>>, std::greater<std::pair<float, int>>> open;
	open.emplace( 0.0f, source );
	while( !open.empty( ))
	{
		const auto [so_far, node] = open.top();
		open.pop();
		if( node == destination )
			break;
		if( so_far > cost[node] )
			continue;

		for( int i = 0; i < WorldGraph.Node( node ).m_cNumLinks; i++ )
		{
			const CLink &link = WorldGraph.NodeLink( node, i );
			const int next = link.m_iDestNode;
			const float total = so_far + link.m_flWeight;
			if( total >= cost[next] || !( link.m_afLinkInfo & hullBit ))
				continue;
			if( link.m_pLinkEnt && !WorldGraph.HandleLinkEnt( node, link.m_pLinkEnt, monster->m_afCapability, CGraph::NODEGRAPH_DYNAMIC ))
				continue;
			if( AI_TrapInWay( monster, WorldGraph.Node( node ).m_vecOrigin, WorldGraph.Node( next ).m_vecOrigin ))
				continue;
			cost[next] = total;
			previous[next] = node;
			open.emplace( total, next );
		}
	}

	if( destination != source && previous[destination] < 0 )
		return 0;

	std::vector<int> way;
	for( int node = destination; node >= 0; node = previous[node] )
		way.push_back( node );
	std::reverse( way.begin(), way.end( ));

	const int count = Q_min( (int)way.size(), maxCount );
	std::copy( way.begin(), way.begin() + count, path );
	return count;
}

int AI_AvoidTraps( CBaseMonster *monster, int *path, int count, int maxCount, int source, int destination )
{
	if( g_traps.empty( ))
		return count;

	Vector from = monster->GetAbsOrigin();
	for( int i = 0; i < count; i++ )
	{
		const Vector to = WorldGraph.Node( path[i] ).m_vecOrigin;
		if( AI_TrapInWay( monster, from, to ))
			return AI_FindWay( monster, path, maxCount, source, destination );
		from = to;
	}
	return count;
}

static bool AI_TrapNear( const Vector &spot )
{
	for( EHANDLE &handle : g_traps )
	{
		CGrenade *trap = AI_Trap( handle );
		if( trap && ( trap->GetAbsOrigin() - spot ).Length() < AI_TRAP_SPACING )
			return true;
	}
	return false;
}

bool AI_FindChoke( CBaseMonster *monster, const Vector &front, Vector &wall, Vector &normal, Vector &other )
{
	Vector across( -front.y, front.x, 0.0f );
	if( across.Length() < 0.1f )
		return false;
	across = across.Normalize();

	Vector towards( front.x, front.y, 0.0f );
	towards = towards.Normalize();
	const Vector stand = monster->GetAbsOrigin() + Vector( 0, 0, 24 );
	const Vector middle = stand + towards * AI_MINE_BEHIND;
	TraceResult first, second;
	UTIL_TraceLine( stand, middle, ignore_monsters, monster->edict(), &first );
	if( first.flFraction != 1.0f )
		return false;
	UTIL_TraceLine( middle, middle + across * AI_CHOKE_REACH, ignore_monsters, monster->edict(), &first );
	UTIL_TraceLine( middle, middle - across * AI_CHOKE_REACH, ignore_monsters, monster->edict(), &second );

	// only the world, a mine on a door would be lost with it
	if( first.flFraction == 1.0f || second.flFraction == 1.0f || ENTINDEX( first.pHit ) != 0 || ENTINDEX( second.pHit ) != 0 )
		return false;
	if(( first.vecEndPos - second.vecEndPos ).Length() > AI_CHOKE_WIDTH || fabs( first.vecPlaneNormal.z ) > 0.3f )
		return false;

	wall = first.vecEndPos;
	normal = first.vecPlaneNormal;
	other = second.vecEndPos;
	return !AI_TrapNear( wall );
}

bool AI_PlaceTripmine( CBaseMonster *monster, const Vector &front )
{
	Vector wall, normal, other;
	if( !AI_FindChoke( monster, front, wall, normal, other ))
		return false;

	// no owner while it is created: it is set like one of the map
	CBaseEntity *mine = CBaseEntity::Create( "monster_tripmine", wall + normal * 8.0f, UTIL_VecToAngles( normal ), monster->edict( ));
	if( !mine )
		return false;

	CGrenade *trap = static_cast<CGrenade *>( mine );
	trap->m_iTrapSide = monster->Classify();
	trap->m_vecTrapEnd = other;
	AI_RegisterTrap( mine );
	if( ai_hybrid_debug.value != 0.0f )
		ALERT( at_console, "ai %i: tripmine at %.0f %.0f\n", monster->entindex(), wall.x, wall.y );
	return true;
}

bool AI_PlaceSatchel( CBaseMonster *monster )
{
	const Vector spot = monster->GetAbsOrigin() + Vector( 0, 0, 16 );
	if( AI_TrapNear( spot ))
		return false;

	CBaseEntity *charge = CBaseEntity::Create( "monster_satchel", spot, Vector( 0, monster->GetAbsAngles().y, 0 ), monster->edict( ));
	if( !charge )
		return false;

	CGrenade *trap = static_cast<CGrenade *>( charge );
	trap->m_iTrapSide = monster->Classify();
	trap->m_vecTrapEnd = spot;
	trap->m_hTrapLayer = monster;
	AI_RegisterTrap( charge );
	if( ai_hybrid_debug.value != 0.0f )
		ALERT( at_console, "ai %i: satchel at %.0f %.0f\n", monster->entindex(), spot.x, spot.y );
	return true;
}

void AI_WatchCharges( CBaseMonster *monster, const Vector &enemy )
{
	for( EHANDLE &handle : g_traps )
	{
		CGrenade *trap = AI_Trap( handle );
		if( !trap || (CBaseEntity *)trap->m_hTrapLayer != monster || !FClassnameIs( trap->pev, "monster_satchel" )
			|| ( trap->GetAbsOrigin() - enemy ).Length() > AI_SATCHEL_RANGE )
			continue;

		CBaseEntity *list[64];
		const int count = UTIL_MonstersInSphere( list, ARRAYSIZE( list ), trap->GetAbsOrigin(), AI_SATCHEL_SAFE );
		int i = 0;
		while( i < count && !( list[i]->IsAlive() && list[i]->Classify() == monster->Classify( )))
			i++;
		if( i < count )
			continue;

		if( ai_hybrid_debug.value != 0.0f )
			ALERT( at_console, "ai %i: sets off its satchel\n", monster->entindex( ));
		trap->m_iTrapSide = 0;
		trap->Use( monster, monster, USE_ON, 0 );
	}
}
