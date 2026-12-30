/*
path_search.cpp - a way around things when nothing else finds one
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

// BuildRoute knows the straight line, one corner around an obstacle and the nodes of the
// map. This search over a grid finds pockets, corners and door openings on maps without
// nodes, too. It only runs after everything else failed, and not often.

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "foliage_trunks.h"
#include <algorithm>
#include <queue>
#include <unordered_map>
#include <vector>

namespace
{

constexpr int MAX_EXPANSIONS = 600;
constexpr float STEP_UP = 18.0f;
constexpr float MAX_DROP = 64.0f;
constexpr float MARGIN = 640.0f;	// how far around start and goal the way may lead
constexpr float SEARCH_INTERVAL = 0.05f;	// between the searches of all monsters
constexpr float RETRY_DELAY = 1.0f;	// of one monster
constexpr float FAILED_DELAY = 4.0f;	// no way: the search went through all it was allowed, about 3 ms

cvar_t ai_pathfind = { "ai_pathfind", "1", FCVAR_SERVER };

struct node_t
{
	Vector origin;
	int x, y, parent;
	float cost;
	bool closed;
};

float g_next_search;
std::unordered_map<int, float> g_retry;	// by entity

uint64_t Key( int x, int y, float z )
{
	return ( uint64_t( uint16_t( x )) << 32 ) | ( uint64_t( uint16_t( y )) << 16 ) | uint16_t( int( floor( z / 64.0f )));
}

// can the box of the monster be moved there in a straight line? Others are no obstacle.
bool IsClear( CBaseMonster *monster, const Vector &from, const Vector &to, TraceResult &tr )
{
	TRACE_MONSTER_HULL( monster->edict(), from, to, ignore_monsters, monster->edict(), &tr );
	return !tr.fStartSolid && !tr.fAllSolid && tr.flFraction == 1.0f;
}

// one step of the grid, gives the place on the ground there
bool Step( CBaseMonster *monster, const Vector &from, float x, float y, Vector &to )
{
	TraceResult tr;
	const Vector above( x, y, from.z + STEP_UP );
	TRACE_MONSTER_HULL( monster->edict(), above, above - Vector( 0, 0, STEP_UP + MAX_DROP ), ignore_monsters, monster->edict(), &tr );
	if( tr.fStartSolid || tr.fAllSolid || tr.flFraction == 1.0f )
		return false;	// a wall or a drop
	to = tr.vecEndPos;

	const float height = Q_max( from.z, to.z ) + STEP_UP;
	if( !IsClear( monster, Vector( from.x, from.y, height ), Vector( x, y, height ), tr ))
		return false;
	const float width = monster->pev->size.x * 0.5f;
	return !FoliageTrunks_Blocks( from + Vector( 0, 0, STEP_UP ), to + Vector( 0, 0, STEP_UP ), width );
}

}

void PathSearch_Register( void )
{
	CVAR_REGISTER( &ai_pathfind );
}

BOOL CBaseMonster::BuildGridRoute( const Vector &vecGoal, int iMoveFlag, CBaseEntity *pTarget )
{
	if( ai_pathfind.value == 0.0f || pev->movetype != MOVETYPE_STEP || FBitSet( pev->flags, FL_FLY|FL_SWIM ))
		return FALSE;

	// the time starts again with a new map
	if( g_next_search > gpGlobals->time + SEARCH_INTERVAL )
	{
		g_next_search = 0.0f;
		g_retry.clear();
	}
	float &retry = g_retry[entindex()];
	if( gpGlobals->time < g_next_search || gpGlobals->time < retry )
		return FALSE;
	g_next_search = gpGlobals->time + SEARCH_INTERVAL;
	retry = gpGlobals->time + RETRY_DELAY;

	const Vector start = GetAbsOrigin();
	const float step = bound( 32.0f, pev->size.x + 8.0f, 64.0f );
	const float x0 = Q_min( start.x, vecGoal.x ) - MARGIN, x1 = Q_max( start.x, vecGoal.x ) + MARGIN;
	const float y0 = Q_min( start.y, vecGoal.y ) - MARGIN, y1 = Q_max( start.y, vecGoal.y ) + MARGIN;
	// prefers the direction of the goal, finds it sooner than the shortest way
	auto Left = [&]( const Vector &at ) { return ( vecGoal - at ).Length() * 1.3f; };

	std::vector<node_t> nodes = { { start, 0, 0, -1, 0.0f, false } };
	std::unordered_map<uint64_t, int> known = { { Key( 0, 0, start.z ), 0 } };
	using entry_t = std::pair<float, int>;
	std::priority_queue<entry_t, std::vector<entry_t>, std::greater<entry_t>> open;
	open.push( { Left( start ), 0 } );

	int closest = 0, end = -1;
	for( int count = 0; !open.empty() && count < MAX_EXPANSIONS; )
	{
		const int current = open.top().second;
		open.pop();
		if( nodes[current].closed )
			continue;
		nodes[current].closed = true;
		count++;

		const node_t node = nodes[current];
		if( Left( node.origin ) < Left( nodes[closest].origin ))
			closest = current;

		if(( vecGoal - node.origin ).Length2D() < step * 1.5f && fabs( vecGoal.z - node.origin.z ) < 72.0f
			&& CheckLocalMove( node.origin, vecGoal, pTarget, NULL ) == LOCALMOVE_VALID )
		{
			end = current;
			break;
		}

		for( int dir = 0; dir < 8; dir++ )
		{
			static const int dirs[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { 1, -1 }, { -1, 1 }, { -1, -1 } };
			const int x = node.x + dirs[dir][0], y = node.y + dirs[dir][1];
			const float wx = start.x + x * step, wy = start.y + y * step;
			if( wx < x0 || wx > x1 || wy < y0 || wy > y1 )
				continue;
			const float cost = node.cost + ( dir < 4 ? step : step * 1.414f );
			const auto found = known.find( Key( x, y, node.origin.z ));
			if( found != known.end() && ( nodes[found->second].closed || nodes[found->second].cost <= cost ))
				continue;

			Vector to;
			if( !Step( this, node.origin, wx, wy, to ))
				continue;

			int num;
			if( found != known.end( ))
			{
				num = found->second;
				nodes[num] = { to, x, y, current, cost, false };
			}
			else
			{
				num = (int)nodes.size();
				nodes.push_back( { to, x, y, current, cost, false } );
				known[Key( x, y, node.origin.z )] = num;
			}
			open.push( { cost + Left( to ), num } );
		}
	}

	// not there: a part of the way, if it leads much nearer
	const bool reached = end >= 0;
	if( !reached )
	{
		retry = gpGlobals->time + FAILED_DELAY;
		if( Left( start ) - Left( nodes[closest].origin ) < 128.0f )
			return FALSE;
		end = closest;
	}

	std::vector<Vector> way;
	for( int num = end; num >= 0; num = nodes[num].parent )
		way.push_back( nodes[num].origin );
	std::reverse( way.begin(), way.end( ));
	if( reached )
		way.push_back( vecGoal );

	// only the corners are needed
	std::vector<Vector> corners;
	for( size_t i = 0; i + 1 < way.size(); )
	{
		size_t next = i + 1;
		while( next + 1 < way.size() && CheckLocalMove( way[i], way[next + 1], next + 2 == way.size() ? pTarget : NULL, NULL ) == LOCALMOVE_VALID )
			next++;
		corners.push_back( way[next] );
		i = next;
	}
	if( corners.empty( ))
		return FALSE;

	// a long way is searched again from the last corner which fits
	RouteNew();
	m_movementGoal = RouteClassify( iMoveFlag );
	m_vecMoveGoal = vecGoal;
	const int count = Q_min( (int)corners.size(), ROUTE_SIZE );
	for( int i = 0; i < count; i++ )
	{
		const bool last = i + 1 == count;
		m_Route[i].vecLocation = last ? ( reached ? vecGoal : corners.back( )) : corners[i];
		m_Route[i].iType = iMoveFlag | ( last ? bits_MF_IS_GOAL : bits_MF_TO_DETOUR );
	}
	ALERT( at_aiconsole, "%s %i: way with %i corners%s\n", GetClassname(), entindex(), count, reached ? "" : ", part of it" );
	return TRUE;
}
