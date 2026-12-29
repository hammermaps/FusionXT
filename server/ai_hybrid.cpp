/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include <algorithm>
#include <vector>

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "squadmonster.h"
#include "soundent.h"
#include "nodes.h"
#include "ai_hybrid.h"
#include "profiler.h"

static cvar_t ai_hybrid = { "ai_hybrid", "0", FCVAR_SERVER };
static cvar_t ai_hybrid_debug = { "ai_hybrid_debug", "0", FCVAR_SERVER };

#define AI_DECISION_INTERVAL	0.3f
#define AI_SEARCH_TIME		20.0f	// without contact before it gives up
#define AI_GUESS_TIME		1.0f	// how far the way of the enemy is continued
#define AI_HEAR_MOVED		128.0f	// a noise this far off changes the goal
#define AI_STATS_STEPS		4096	// steps kept for the percentile

struct AIStepTimes
{
	float ms[AI_TIME_COUNT];
	int monsters;
};

static AIStepTimes g_current;
static std::vector<AIStepTimes> g_steps;
static size_t g_nextStep;

void AI_AddTime( AITimer timer, double milliseconds )
{
	g_current.ms[timer] += static_cast<float>( milliseconds );
	if( timer == AI_TIME_MONSTER )
		g_current.monsters++;
}

void AI_Frame( void )
{
	if( g_steps.size() < AI_STATS_STEPS )
		g_steps.push_back( g_current );
	else g_steps[g_nextStep] = g_current;
	g_nextStep = ( g_nextStep + 1 ) % AI_STATS_STEPS;
	g_current = AIStepTimes();
}

static void AI_Stats_f( void )
{
	if( CMD_ARGC() > 1 && !Q_stricmp( CMD_ARGV( 1 ), "reset" ))
	{
		g_steps.clear();
		g_nextStep = 0;
		ALERT( at_console, "ai_stats: reset\n" );
		return;
	}
	if( g_steps.empty( ))
	{
		ALERT( at_console, "ai_stats: no server steps yet\n" );
		return;
	}

	static const char *const names[AI_TIME_COUNT] = { "monster think", "senses+schedule", "new ai" };
	double monsters = 0.0;
	for( const AIStepTimes &step : g_steps )
		monsters += step.monsters;

	ALERT( at_console, "ai_stats: %i steps, %.1f monster thinks per step\n", (int)g_steps.size(), monsters / g_steps.size( ));
	for( int timer = 0; timer < AI_TIME_COUNT; timer++ )
	{
		std::vector<float> values;
		double sum = 0.0;
		for( const AIStepTimes &step : g_steps )
		{
			values.push_back( step.ms[timer] );
			sum += step.ms[timer];
		}
		std::sort( values.begin(), values.end( ));
		ALERT( at_console, "  %-16s avg %.3f ms, 99%% %.3f ms, max %.3f ms\n", names[timer], sum / values.size(),
			values[( values.size() - 1 ) * 99 / 100], values.back( ));
	}
}

void AI_RegisterVariables( void )
{
	CVAR_REGISTER( &ai_hybrid );
	CVAR_REGISTER( &ai_hybrid_debug );
	g_engfuncs.pfnAddServerCommand( "ai_stats", AI_Stats_f );
}

bool AI_Active( CBaseMonster *monster )
{
	// scripts have priority
	return ai_hybrid.value != 0.0f && monster->HybridAICapable() && monster->IsAlive()
		&& monster->m_MonsterState != MONSTERSTATE_SCRIPT && !monster->m_pCine;
}

static void AI_Report( CBaseMonster *monster, const char *what )
{
	if( ai_hybrid_debug.value != 0.0f )
		ALERT( at_console, "ai %i: %s, goal %.0f %.0f %.0f\n", monster->entindex(), what,
			monster->m_vecEnemyLKP.x, monster->m_vecEnemyLKP.y, monster->m_vecEnemyLKP.z );
}

// a changed goal has to reach the squad, or the next think copies the old one back
static void AI_ShareGoal( CBaseMonster *monster )
{
	CSquadMonster *squad = monster->MySquadMonsterPointer();
	if( squad && squad->InSquad() && (CBaseEntity *)squad->MySquadLeader()->m_hEnemy == (CBaseEntity *)monster->m_hEnemy )
		squad->SquadPasteEnemyInfo();
}

// the latest contact of anyone in the squad with the same enemy
static float AI_SquadContact( CBaseMonster *monster )
{
	float contact = monster->m_AI.lastContact;
	CSquadMonster *squad = monster->MySquadMonsterPointer();
	if( !squad || !squad->InSquad( ))
		return contact;

	CSquadMonster *leader = squad->MySquadLeader();
	for( int i = 0; i < MAX_SQUAD_MEMBERS; i++ )
	{
		CSquadMonster *member = leader->MySquadMember( i );
		if( member && (CBaseEntity *)member->m_hEnemy == (CBaseEntity *)monster->m_hEnemy )
			contact = Q_max( contact, member->m_AI.lastContact );
	}
	return contact;
}

static void AI_SetAction( CBaseMonster *monster, int action )
{
	monster->m_AI.action = action;
	monster->m_AI.actionStart = gpGlobals->time;
}

static void AI_Forget( CBaseMonster *monster )
{
	monster->m_AI.action = AI_ACTION_NONE;
	monster->m_AI.lastContact = 0.0f;
}

static void AI_GiveUp( CBaseMonster *monster )
{
	CBaseEntity *enemy = monster->m_hEnemy;

	AI_Report( monster, "gives up" );
	// else the next GetEnemy takes it back from the list of old enemies
	for( int i = 0; i < MAX_OLD_ENEMIES; i++ )
	{
		if( monster->m_hOldEnemy[i] == enemy )
			monster->m_hOldEnemy[i] = NULL;
	}
	monster->m_hEnemy = NULL;
	monster->m_IdealMonsterState = MONSTERSTATE_ALERT;
	monster->ClearSchedule();
	AI_Forget( monster );
}

// what the monster knows about its enemy. The real position is only used while it is in sight
static void AI_UpdateMemory( CBaseMonster *monster )
{
	AIState &state = monster->m_AI;
	CBaseEntity *enemy = monster->m_hEnemy;

	if( monster->HasConditions( bits_COND_LIGHT_DAMAGE | bits_COND_HEAVY_DAMAGE ))
		state.lastDamage = gpGlobals->time;

	if( !enemy || !enemy->IsAlive( ))
	{
		AI_Forget( monster );
		return;
	}

	const bool near = !monster->HasConditions( bits_COND_ENEMY_OCCLUDED )
		&& ( enemy->GetAbsOrigin() - monster->GetAbsOrigin( )).Length() <= 256.0f;

	if( monster->HasConditions( bits_COND_SEE_ENEMY ) || near )
	{
		state.lastContact = gpGlobals->time;
		state.velocityX = enemy->GetAbsVelocity().x;
		state.velocityY = enemy->GetAbsVelocity().y;
		if( state.action == AI_ACTION_SEARCH )
		{
			AI_Report( monster, "found it again" );
			AI_SetAction( monster, AI_ACTION_ATTACK );
		}
		return;
	}

	// a new enemy which was only reported
	if( state.lastContact == 0.0f )
		state.lastContact = gpGlobals->time;

	// only the noise of a player is surely the enemy, gunfire may be the own squad
	if( state.action != AI_ACTION_SEARCH || !enemy->IsPlayer() || !monster->HasConditions( bits_COND_HEAR_SOUND ))
		return;

	CSound *sound = monster->PBestSound();
	if( !sound || !FBitSet( sound->m_iType, bits_SOUND_PLAYER ))
		return;

	state.lastContact = gpGlobals->time;
	if(( sound->m_vecOrigin - monster->m_vecEnemyLKP ).Length() > AI_HEAR_MOVED )
	{
		monster->m_vecEnemyLKP = sound->m_vecOrigin;
		AI_ShareGoal( monster );
		monster->ClearSchedule();
		AI_Report( monster, "heard it" );
	}
}

static void AI_StartSearch( CBaseMonster *monster )
{
	AIState &state = monster->m_AI;

	// it probably kept going for a while
	const Vector from = monster->m_vecEnemyLKP;
	const Vector way( state.velocityX * AI_GUESS_TIME, state.velocityY * AI_GUESS_TIME, 0.0f );
	if( way.Length() > 1.0f )
	{
		TraceResult tr;
		UTIL_TraceHull( from, from + way, ignore_monsters, human_hull, monster->edict(), &tr );
		if( !tr.fStartSolid )
			monster->m_vecEnemyLKP = tr.vecEndPos;
	}

	AI_ShareGoal( monster );
	monster->ClearSchedule();
	AI_Report( monster, "searches" );
}

static void AI_Decide( CBaseMonster *monster, float unseen )
{
	AIState &state = monster->m_AI;
	CSquadMonster *squad = monster->MySquadMonsterPointer();
	const int size = ( squad && squad->InSquad( )) ? squad->MySquadLeader()->SquadCount() : 0;
	state.squadSize = Q_max( state.squadSize, size );

	AIContext context;
	context.health = monster->pev->max_health > 0.0f ? monster->pev->health / monster->pev->max_health : 1.0f;
	context.ammo = monster->AIAmmo();
	context.squad = state.squadSize > 1 ? (float)Q_max( size, 1 ) / state.squadSize : 1.0f;
	context.sinceDamage = state.lastDamage > 0.0f ? gpGlobals->time - state.lastDamage : 1000.0f;
	context.unseen = unseen;
	context.seesEnemy = monster->HasConditions( bits_COND_SEE_ENEMY ) != FALSE;
	context.canRetreat = monster->AICanRetreat();

	const int action = AI_Choose( state.action, gpGlobals->time - state.actionStart, context );
	if( action == state.action )
		return;

	AI_SetAction( monster, action );
	AI_Report( monster, AI_ActionName( action ));
	if( action == AI_ACTION_SEARCH )
		AI_StartSearch( monster );
	else if( action == AI_ACTION_COVER || action == AI_ACTION_RETREAT )
		monster->ClearSchedule();	// the others wait for the running one to end
}

void AI_Think( CBaseMonster *monster )
{
	if( !AI_Active( monster ))
	{
		AI_Forget( monster );
		return;
	}

	AI_UpdateMemory( monster );

	const bool urgent = monster->HasConditions( bits_COND_NEW_ENEMY | bits_COND_HEAVY_DAMAGE );
	AIState &state = monster->m_AI;
	if( !urgent && gpGlobals->time < state.nextDecision )
		return;

	ZoneScopedN( "AI_Think" );
	CAITimerScope timer( AI_TIME_HYBRID );

	// spread the monsters over the interval, so they do not all decide in the same step
	const float spread = ( state.nextDecision == 0.0f ) ? ( monster->entindex() % 6 ) * ( AI_DECISION_INTERVAL / 6.0f ) : 0.0f;
	state.nextDecision = gpGlobals->time + AI_DECISION_INTERVAL + spread;

	if( (CBaseEntity *)monster->m_hEnemy )
	{
		const float unseen = gpGlobals->time - AI_SquadContact( monster );
		if( unseen > AI_SEARCH_TIME )
			AI_GiveUp( monster );
		else if( monster->m_MonsterState == MONSTERSTATE_COMBAT )
			AI_Decide( monster, unseen );
	}

	const char *schedule = monster->m_pSchedule ? monster->m_pSchedule->pName : "";
	if( ai_hybrid_debug.value != 0.0f && schedule != state.debugSchedule )
	{
		state.debugSchedule = schedule;
		ALERT( at_console, "ai %i: state %i schedule \"%s\"\n", monster->entindex(), monster->m_MonsterState, schedule );
	}
}

#define AI_CLAIM_TIME		8.0f
#define AI_BODY_RADIUS		56.0f

// someone stands there or a squad member is on the way
static bool AI_SpotTaken( CBaseMonster *monster, const Vector &spot )
{
	CBaseEntity *list[4];
	const int count = UTIL_MonstersInSphere( list, ARRAYSIZE( list ), spot, AI_BODY_RADIUS );
	for( int i = 0; i < count; i++ )
	{
		if( list[i] != monster && list[i]->IsAlive( ))
			return true;
	}

	CSquadMonster *squad = monster->MySquadMonsterPointer();
	if( !squad || !squad->InSquad( ))
		return false;

	CSquadMonster *leader = squad->MySquadLeader();
	for( int i = 0; i < MAX_SQUAD_MEMBERS; i++ )
	{
		CSquadMonster *member = leader->MySquadMember( i );
		if( !member || member == squad || member->m_AI.coverTime < gpGlobals->time )
			continue;
		const Vector2D way( member->m_AI.coverX - spot.x, member->m_AI.coverY - spot.y );
		if( way.Length() < AI_BODY_RADIUS )
			return true;
	}
	return false;
}

static bool AI_SpotInDanger( const Vector &spot )
{
	for( int i = CSoundEnt::ActiveList(); i != SOUNDLIST_EMPTY; )
	{
		CSound *sound = CSoundEnt::SoundPointerForIndex( i );
		if( !sound )
			break;
		if( FBitSet( sound->m_iType, bits_SOUND_DANGER ) && ( sound->m_vecOrigin - spot ).Length() < sound->m_iVolume )
			return true;
		i = sound->m_iNext;
	}
	return false;
}

bool AI_FindCover( CBaseMonster *monster, const Vector &threat, const Vector &viewOffset, float minDistance, float maxDistance )
{
	if( !WorldGraph.m_fGraphPresent || !WorldGraph.m_fGraphPointersSet )
		return false;

	ZoneScopedN( "AI_FindCover" );
	CAITimerScope timer( AI_TIME_HYBRID );

	if( maxDistance <= 0.0f )
		maxDistance = 784.0f;
	minDistance = Q_min( minDistance, maxDistance * 0.5f );

	const int myNode = WorldGraph.FindNearestNode( monster->GetAbsOrigin(), monster );
	if( myNode == NO_NODE )
		return false;
	int threatNode = WorldGraph.FindNearestNode( threat, monster );
	if( threatNode == NO_NODE )
		threatNode = myNode;
	const int hull = WorldGraph.HullIndex( monster );

	// the nearest ones first
	static std::vector<std::pair<float, int>> nodes;
	nodes.clear();
	for( int i = 0; i < WorldGraph.m_cNodes; i++ )
	{
		const float distance = ( WorldGraph.Node( i ).m_vecOrigin - monster->GetAbsOrigin( )).Length();
		if( distance >= minDistance && distance < maxDistance )
			nodes.emplace_back( distance, i );
	}
	std::sort( nodes.begin(), nodes.end( ));

	const Vector eyes = threat + viewOffset;
	std::pair<float, int> spots[AI_COVER_SPOTS];
	int count = 0, traces = 0;
	// several soldiers looking in the same step share the time budget
	const int limit = g_current.ms[AI_TIME_HYBRID] > AI_STEP_BUSY_MS ? AI_COVER_SPOTS_BUSY : AI_COVER_SPOTS;

	for( const auto &node : nodes )
	{
		if( count >= limit || traces >= AI_COVER_TRACES )
			break;

		const Vector origin = WorldGraph.Node( node.second ).m_vecOrigin;
		TraceResult tr;
		traces++;
		UTIL_TraceLine( origin + monster->pev->view_ofs, eyes, ignore_monsters, ignore_glass, monster->edict(), &tr );
		if( tr.flFraction == 1.0f )
			continue;

		// not a way past the threat
		const float path = WorldGraph.PathLength( myNode, node.second, hull, monster->m_afCapability );
		if( myNode != threatNode && path > WorldGraph.PathLength( threatNode, node.second, hull, monster->m_afCapability ))
			continue;
		if( !monster->FValidateCover( origin ))
			continue;

		AICoverSpot spot;
		spot.pathLength = path > 0.0f ? path : node.first;
		spot.maxPath = maxDistance;
		spot.threatDistance = ( origin - threat ).Length();
		UTIL_TraceLine( origin + Vector( 0, 0, 16 ), eyes, ignore_monsters, ignore_glass, monster->edict(), &tr );
		spot.bodyHidden = tr.flFraction != 1.0f;
		spot.taken = AI_SpotTaken( monster, origin );
		spot.danger = AI_SpotInDanger( origin );
		spot.retreat = monster->m_AI.action == AI_ACTION_RETREAT;
		spots[count++] = { AI_ScoreCover( spot ), node.second };
	}

	std::sort( spots, spots + count, []( const std::pair<float, int> &a, const std::pair<float, int> &b ) { return a.first > b.first; });

	for( int i = 0; i < count && i < AI_COVER_WAYS; i++ )
	{
		const Vector origin = WorldGraph.Node( spots[i].second ).m_vecOrigin;
		if( !monster->MoveToLocation( ACT_RUN, 0, origin ))
			continue;

		monster->m_AI.coverX = origin.x;
		monster->m_AI.coverY = origin.y;
		monster->m_AI.coverTime = gpGlobals->time + AI_CLAIM_TIME;
		if( ai_hybrid_debug.value != 0.0f )
			ALERT( at_console, "ai %i: cover %.0f %.0f, score %.2f of %i\n", monster->entindex(), origin.x, origin.y, spots[i].first, count );
		return true;
	}
	return false;
}

const char *AI_Describe( CBaseMonster *monster )
{
	if( !monster->HybridAICapable( ))
		return "not capable";
	return AI_Active( monster ) ? AI_ActionName( monster->m_AI.action ) : "off";
}
