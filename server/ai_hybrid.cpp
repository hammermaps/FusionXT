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
#include "talkmonster.h"
#include "soundent.h"
#include "nodes.h"
#include "ai_traps.h"
#include "fx_flags.h"
#include "ai_hybrid.h"
#include "profiler.h"
#include "player.h"
#include "pose_borrow.h"

// the same order as AIExtension, -1 = the map decides
static cvar_t ai_switches[AI_EXT_COUNT] =
{
	{ "ai_hybrid", "-1", FCVAR_SERVER },
	{ "ai_follow_trail", "-1", FCVAR_SERVER },
	{ "ai_follow_room", "-1", FCVAR_SERVER },
	{ "ai_team_size", "-1", FCVAR_SERVER },
	{ "ai_team_fail", "-1", FCVAR_SERVER },
	{ "ai_team_medic", "-1", FCVAR_SERVER },
	{ "ai_team_revive", "-1", FCVAR_SERVER },
	{ "ai_team_hud", "-1", FCVAR_SERVER },
	{ "ai_team_orders", "-1", FCVAR_SERVER },
	{ "ai_wounds", "-1", FCVAR_SERVER },
	{ "ai_flashlights", "-1", FCVAR_SERVER },
	{ "ai_aliens", "-1", FCVAR_SERVER },
	{ "ai_light", "-1", FCVAR_SERVER },
	{ "ai_moves", "-1", FCVAR_SERVER },
	{ "ai_story_hud", "-1", FCVAR_SERVER },
	{ "ai_stamina", "-1", FCVAR_SERVER },
};
void PathSearch_Register( void );	// monsters/path_search.cpp
cvar_t ai_hybrid_debug = { "ai_hybrid_debug", "0", FCVAR_SERVER };

#define AI_DECISION_INTERVAL	0.3f
#define AI_LEADER_REACH		512.0f	// cover of a follower
#define AI_SEARCH_TIME		20.0f	// without contact before it gives up
#define AI_GUESS_TIME		1.0f	// how far the way of the enemy is continued
#define AI_HEAR_MOVED		128.0f	// a noise this far off changes the goal
#define AI_ROLE_TIME		6.0f	// until the roles are given again
#define AI_SEARCH_REACH		384.0f	// search spots lie within this
#define AI_SEARCH_SPACING	88.0f
#define AI_FLANK_SIDE		420.0f
#define AI_FLANK_BACK		120.0f
#define AI_CLAIM_TIME		8.0f
#define AI_BODY_RADIUS		56.0f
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
	for( cvar_t &cvar : ai_switches )
		CVAR_REGISTER( &cvar );
	CVAR_REGISTER( &ai_hybrid_debug );
	PathSearch_Register();
	g_engfuncs.pfnAddServerCommand( "ai_stats", AI_Stats_f );
}

bool AI_Active( CBaseMonster *monster )
{
	// scripts have priority
	return AI_Setting( AI_EXT_SOLDIERS ) && monster->HybridAICapable() && monster->IsAlive()
		&& monster->m_MonsterState != MONSTERSTATE_SCRIPT && !monster->m_pCine;
}

// the player it follows, NULL if none
static CBaseEntity *AI_Leader( CBaseMonster *monster )
{
	CTalkMonster *talk = monster->MyTalkMonsterPointer();
	return ( talk && talk->IsFollowing( )) ? (CBaseEntity *)monster->m_hTargetEnt : NULL;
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
	// the next fight hands out the roles anew
	monster->m_AI.role = AI_ROLE_ATTACK;
	monster->m_AI.flankDone = false;
	monster->m_AI.roleTime = 0.0f;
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

	const bool isClose = !monster->HasConditions( bits_COND_ENEMY_OCCLUDED )
		&& ( enemy->GetAbsOrigin() - monster->GetAbsOrigin( )).Length() <= 256.0f;

	if( monster->HasConditions( bits_COND_SEE_ENEMY ) || isClose )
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

// where the lost enemy probably went
static Vector AI_PresumedPosition( CBaseMonster *monster )
{
	const Vector start = monster->m_vecEnemyLKP;
	const Vector guess = start + Vector( monster->m_AI.velocityX, monster->m_AI.velocityY, 0.0f ) * AI_GUESS_TIME;
	TraceResult tr;
	UTIL_TraceHull( start, guess, ignore_monsters, human_hull, monster->edict(), &tr );
	return tr.fStartSolid ? start : Vector( tr.vecEndPos );
}

bool AI_FriendInFire( CBaseMonster *shooter, const Vector &from, const Vector &target, float spread )
{
	CBaseEntity *list[64];
	const Vector middle = ( from + target ) * 0.5f;
	const float radius = ( target - from ).Length() * 0.5f + AI_FRIEND_BEHIND;
	const int count = UTIL_MonstersInSphere( list, ARRAYSIZE( list ), middle, radius );
	for( int i = 0; i < count; i++ )
	{
		CBaseEntity *other = list[i];
		const Vector origin = other->GetAbsOrigin();
		if( other == shooter || !other->IsAlive() || other->Classify() != shooter->Classify() || fabs( origin.z - middle.z ) > 128.0f )
			continue;
		if( AI_InLineOfFire( from.x, from.y, target.x, target.y, origin.x, origin.y, spread ))
			return true;
	}
	return false;
}

// grenades on their way, not saved: they are gone after a few seconds
static struct { Vector spot; float until; int thrower; } g_grenades[16];
static int g_nextGrenade;

// a time of another map is farther ahead than a flight lasts
static bool AI_GrenadePending( float until )
{
	return until > gpGlobals->time && until <= gpGlobals->time + AI_GRENADE_FLIGHT;
}

bool AI_GrenadeNear( const Vector &spot )
{
	for( const auto &grenade : g_grenades )
	{
		if( AI_GrenadePending( grenade.until ) && ( grenade.spot - spot ).Length() < AI_GRENADE_KEEP_AWAY )
			return true;
	}
	return false;
}

bool AI_ClaimGrenade( CBaseMonster *thrower, const Vector &target )
{
	for( const auto &grenade : g_grenades )
	{
		if( AI_GrenadePending( grenade.until ) && ( grenade.spot - target ).Length() < AI_GRENADE_KEEP_AWAY )
			return grenade.thrower == thrower->entindex();
	}

	// not into the own people, of this squad or another
	CBaseEntity *list[64];
	int count = UTIL_MonstersInSphere( list, ARRAYSIZE( list ), target, AI_GRENADE_NEAR );
	for( int i = 0; i < count; i++ )
	{
		if( list[i] != thrower && list[i]->IsAlive() && list[i]->Classify() == thrower->Classify( ))
			return false;
	}

	g_grenades[g_nextGrenade] = { target, gpGlobals->time + AI_GRENADE_FLIGHT, thrower->entindex() };
	g_nextGrenade = ( g_nextGrenade + 1 ) % ARRAYSIZE( g_grenades );

	// whoever is on the way there stops and decides again
	count = UTIL_MonstersInSphere( list, ARRAYSIZE( list ), target, 1024.0f );
	for( int i = 0; i < count; i++ )
	{
		CBaseMonster *other = list[i]->MyMonsterPointer();
		if( other && other != thrower && AI_Active( other )
			&& ( other->m_AI.action == AI_ACTION_ATTACK || other->m_AI.action == AI_ACTION_SEARCH ) && other->IsMoving( ))
			other->ClearSchedule();
	}
	return true;
}

// one of the squad may throw a grenade there
static void AI_Grenade( CBaseMonster *monster, float unseen )
{
	CSquadMonster *squad = monster->MySquadMonsterPointer();
	CBaseMonster *keeper = ( squad && squad->InSquad( )) ? squad->MySquadLeader() : monster;
	if( gpGlobals->time < keeper->m_AI.grenadeTime || unseen < AI_GRENADE_AFTER || unseen > AI_GRENADE_UNTIL )
		return;

	// a searcher already has the presumed place
	const Vector target = monster->m_AI.action == AI_ACTION_SEARCH ? Vector( monster->m_vecEnemyLKP ) : AI_PresumedPosition( monster );
	if( !monster->AIThrowGrenade( target, monster->m_AI.action, unseen ))
		return;
	keeper->m_AI.grenadeTime = gpGlobals->time + AI_GRENADE_PAUSE;
	if( ai_hybrid_debug.value != 0.0f )
		ALERT( at_console, "ai %i: grenade at %.0f %.0f\n", monster->entindex(), target.x, target.y );
}

static void AI_StartSearch( CBaseMonster *monster )
{
	// it probably kept going for a while
	monster->m_vecEnemyLKP = AI_PresumedPosition( monster );

	AI_ShareGoal( monster );
	monster->ClearSchedule();
	AI_Report( monster, "searches" );
}

// the place of a monster in its squad, -1 without one
static int AI_SquadPlace( CBaseMonster *monster )
{
	CSquadMonster *squad = monster->MySquadMonsterPointer();
	if( !squad || !squad->InSquad( ))
		return -1;

	CSquadMonster *leader = squad->MySquadLeader();
	int place = 0;
	for( int i = 0; i < MAX_SQUAD_MEMBERS; i++ )
	{
		CSquadMonster *member = leader->MySquadMember( i );
		if( member == squad )
			return place;
		if( member )
			place++;
	}
	return -1;
}

// the leader hands out the roles of the squad
static void AI_UpdateRoles( CBaseMonster *monster )
{
	CSquadMonster *squad = monster->MySquadMonsterPointer();
	if( !squad || !squad->InSquad( ))
	{
		monster->m_AI.role = AI_ROLE_ATTACK;
		return;
	}

	CSquadMonster *leader = squad->MySquadLeader();
	if( gpGlobals->time < leader->m_AI.roleTime )
		return;
	leader->m_AI.roleTime = gpGlobals->time + AI_ROLE_TIME;

	CSquadMonster *list[AI_MAX_SQUAD];
	AIMember members[AI_MAX_SQUAD];
	int roles[AI_MAX_SQUAD], count = 0;
	for( int i = 0; i < MAX_SQUAD_MEMBERS && count < AI_MAX_SQUAD; i++ )
	{
		CSquadMonster *member = leader->MySquadMember( i );
		if( !member || !AI_Active( member ))
			continue;
		list[count] = member;
		members[count].support = member->AISupport();
		members[count].distance = ( member->GetAbsOrigin() - monster->m_vecEnemyLKP ).Length();
		members[count].health = member->pev->max_health > 0.0f ? member->pev->health / member->pev->max_health : 1.0f;
		count++;
	}

	AI_AssignRoles( members, count, roles );
	for( int i = 0; i < count; i++ )
	{
		AIState &state = list[i]->m_AI;
		if( state.role == roles[i] )
			continue;
		state.role = roles[i];
		state.flankDone = false;
		if( ai_hybrid_debug.value != 0.0f )
			ALERT( at_console, "ai %i: role %s\n", list[i]->entindex(), AI_RoleName( roles[i] ));
		if( roles[i] == AI_ROLE_FLANK && state.action == AI_ACTION_ATTACK )
			list[i]->ClearSchedule();
	}
}

static void AI_SetGoal( CBaseMonster *monster, const Vector &goal )
{
	monster->m_AI.goalX = goal.x;
	monster->m_AI.goalY = goal.y;
	monster->m_AI.goalZ = goal.z;
}

// another searcher nearby has claimed the place
static bool AI_SpotClaimed( CBaseMonster *monster, const Vector &spot )
{
	CBaseEntity *list[64];
	const int count = UTIL_MonstersInSphere( list, ARRAYSIZE( list ), spot, AI_SEARCH_REACH );
	for( int i = 0; i < count; i++ )
	{
		CBaseMonster *other = list[i]->MyMonsterPointer();
		if( !other || other == monster || !other->IsAlive() || other->m_AI.coverTime < gpGlobals->time )
			continue;
		if( Vector2D( other->m_AI.coverX - spot.x, other->m_AI.coverY - spot.y ).Length() < AI_SEARCH_SPACING )
			return true;
	}
	return false;
}

void AI_SearchSpot( CBaseMonster *monster )
{
	const Vector center = monster->m_vecEnemyLKP;
	AIState &state = monster->m_AI;

	// keep the own place while it still belongs to this search
	if( state.coverTime > gpGlobals->time && state.coverX == state.goalX && state.coverY == state.goalY
		&& Vector2D( state.goalX - center.x, state.goalY - center.y ).Length() <= AI_SEARCH_REACH )
		return;

	// the place itself, then rings around it
	Vector goal = center;
	for( int ring = 1; ring <= 3 && AI_SpotClaimed( monster, goal ); ring++ )
	{
		for( int i = 0; i < 6 * ring; i++ )
		{
			const float angle = ( i + monster->entindex( )) * ( 6.2831853f / ( 6 * ring ));
			TraceResult tr;
			UTIL_TraceHull( center, center + Vector( cos( angle ), sin( angle ), 0.0f ) * ( AI_SEARCH_SPACING * 1.1f * ring ),
				ignore_monsters, human_hull, monster->edict(), &tr );
			if( !tr.fStartSolid && !AI_SpotClaimed( monster, tr.vecEndPos ))
			{
				goal = tr.vecEndPos;
				break;
			}
		}
	}
	AI_SetGoal( monster, goal );
	state.coverX = goal.x;
	state.coverY = goal.y;
	state.coverTime = gpGlobals->time + AI_SEARCH_TIME;
}

bool AI_FlankSpot( CBaseMonster *monster )
{
	if( AI_Leader( monster ))
		return false;	// stays with its leader
	CSquadMonster *squad = monster->MySquadMonsterPointer();
	if( !squad || !squad->InSquad() || !WorldGraph.m_fGraphPresent || !WorldGraph.m_fGraphPointersSet )
		return false;

	const Vector enemy = monster->m_vecEnemyLKP;
	Vector front = enemy - squad->MySquadLeader()->GetAbsOrigin();
	front.z = 0.0f;
	if( front.Length() < 1.0f )
		return false;
	front = front.Normalize();

	// the side it is on already, so it does not cross the line of fire
	const Vector left( -front.y, front.x, 0.0f );
	const float offset = DotProduct( monster->GetAbsOrigin() - squad->MySquadLeader()->GetAbsOrigin(), left );
	const float side = fabs( offset ) > AI_BODY_RADIUS ? ( offset > 0.0f ? 1.0f : -1.0f )
		: (( AI_SquadPlace( monster ) & 1 ) ? 1.0f : -1.0f );
	const Vector wanted = enemy - front * AI_FLANK_BACK + left * ( side * AI_FLANK_SIDE );

	const int node = WorldGraph.FindNearestNode( wanted, monster );
	// a node on the other side would lead through the fire
	if( node == NO_NODE || DotProduct( WorldGraph.Node( node ).m_vecOrigin - enemy, left ) * side < 0.0f )
		return false;
	AI_SetGoal( monster, WorldGraph.Node( node ).m_vecOrigin );
	if( ai_hybrid_debug.value != 0.0f )
		ALERT( at_console, "ai %i: flanks to %.0f %.0f\n", monster->entindex(), monster->m_AI.goalX, monster->m_AI.goalY );
	return true;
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
	context.support = monster->AISupport();
	context.following = AI_Leader( monster ) != NULL;

	AI_UpdateRoles( monster );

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

const char *AI_SettingName( int extension )
{
	return ai_switches[extension].name;
}

int AI_Setting( AIExtension extension )
{
	if( ai_switches[extension].value >= 0.0f )
		return (int)ai_switches[extension].value;

	CWorld *world = static_cast<CWorld *>( g_pWorld );
	if( !world )
		return 0;
	if( world->m_iAIKeys[extension] > 0 )
		return world->m_iAIKeys[extension] - 1;
	if( !world->m_iAIAll )
		return 0;
#define AI_REVIVES		3	// per medic with "ai_extensions"
	return extension == AI_EXT_TEAM ? AI_TEAM_SIZE : extension == AI_EXT_REVIVE ? AI_REVIVES : 1;
}

// the soldiers of Half-Life and Opposing Force
static bool AI_IsSoldier( CBaseMonster *monster )
{
	return FClassnameIs( monster->pev, "monster_human_grunt" ) || FClassnameIs( monster->pev, "monster_human_grunt_ally" )
		|| FClassnameIs( monster->pev, "monster_human_medic_ally" ) || FClassnameIs( monster->pev, "monster_human_torch_ally" );
}

#define STRAFE_RANGE	1024.0f		// of the enemy
#define STRAFE_WAY	400.0f		// longer ways are run as usual
#define STRAFE_ANGLE	50.0f		// less than this is walking forward

bool AI_FaceWhileMoving( CBaseMonster *monster, const Vector &goal )
{
	const int flags = monster->pev->iuser1;
	bool strafe = false;
	CBaseEntity *enemy = monster->m_hEnemy;

	if( AI_Setting( AI_EXT_MOVES ) && enemy && enemy->IsAlive() && !monster->m_pCine && !( flags & CF_BORROW_MASK )
		&& ( monster->m_movementActivity == ACT_RUN || monster->m_movementActivity == ACT_WALK )
		&& ( AI_IsSoldier( monster ) || FClassnameIs( monster->pev, "monster_barney" ))
		&& ( goal - monster->GetAbsOrigin( )).Length2D() < STRAFE_WAY
		&& ( enemy->GetAbsOrigin() - monster->GetAbsOrigin( )).Length2D() < STRAFE_RANGE
		&& monster->FVisible( enemy ))
	{
		const Vector way = monster->m_Route[monster->m_iRouteIndex].vecLocation - monster->GetAbsOrigin();
		const float moving = UTIL_VecToYaw( way );
		const float facing = UTIL_VecToYaw( enemy->GetAbsOrigin() - monster->GetAbsOrigin( ));
		// kept up a bit longer than it takes to start, or it would flicker
		if( fabsf( UTIL_AngleDiff( moving, facing )) > (( flags & CF_STRAFE ) ? STRAFE_ANGLE - 15.0f : STRAFE_ANGLE ))
		{
			monster->MakeIdealYaw( enemy->GetAbsOrigin( ));
			if( !( flags & CF_STRAFE ) && ai_hybrid_debug.value != 0.0f )
				ALERT( at_console, "ai %i: walks facing the enemy, %.0f degrees\n", monster->entindex(), UTIL_AngleDiff( moving, facing ));
			// the legs against where the body looks now, not where it will look
			monster->pev->iuser1 = ( flags & ~CF_STRAFE_MASK ) | Borrow_PackStrafe( UTIL_AngleDiff( moving, monster->pev->angles.y ));
			strafe = true;
			if( fabsf( UTIL_AngleDiff( facing, monster->pev->angles.y )) < 15.0f )
				monster->AIFireMoving();
		}
	}

	if( !strafe )
		monster->pev->iuser1 &= ~CF_STRAFE_MASK;
	return strafe;
}

// the client draws the lamp
static void AI_Flashlight( CBaseMonster *monster )
{
	if( !AI_IsSoldier( monster ))
		return;
	if( AI_Setting( AI_EXT_FLASHLIGHT ) && monster->IsAlive( ))
		SetBits( monster->pev->iuser1, CF_FLASHLIGHT );
	else ClearBits( monster->pev->iuser1, CF_FLASHLIGHT );
}

#define LIGHT_DARK	12		// light level of the player up to which it is pitch dark
#define LIGHT_BRIGHT	48		// and from which the player is seen as usual
#define SIGHT_DARK	320.0f		// how far a monster sees into the dark
#define SIGHT_BRIGHT	2048.0f

bool AI_SeesInLight( CBaseMonster *monster, CBaseEntity *player )
{
	if( !AI_Setting( AI_EXT_LIGHT ))
		return true;

	// 0: the client has not told anything
	const int level = player->pev->light_level;
	// a lamp or a shot gives the player away
	if( level == 0 || level >= LIGHT_BRIGHT || FBitSet( player->pev->effects, EF_DIMLIGHT )
		|| static_cast<CBasePlayer *>( player )->m_iWeaponFlash > 0 )
		return true;

	const float share = bound( 0.0f, ( level - LIGHT_DARK ) / (float)( LIGHT_BRIGHT - LIGHT_DARK ), 1.0f );
	float range = SIGHT_DARK + ( SIGHT_BRIGHT - SIGHT_DARK ) * share * share;
	// who is already on to the player does not lose it that easily
	if( (CBaseEntity *)monster->m_hEnemy == player )
		range *= 1.5f;

	const bool seen = ( player->GetAbsOrigin() - monster->GetAbsOrigin( )).Length() <= range;
	if( !seen && ai_hybrid_debug.value != 0.0f && monster->entindex() % 4 == 0 )
		ALERT( at_console, "ai %i: too dark, light %i, sight %.0f\n", monster->entindex(), level, range );
	return seen;
}

void AI_Think( CBaseMonster *monster )
{
	AI_Flashlight( monster );
	if(( monster->pev->iuser1 & CF_STRAFE ) && ( !monster->IsMoving() || !monster->IsAlive( )))
		monster->pev->iuser1 &= ~CF_STRAFE_MASK;
	if( AI_Setting( AI_EXT_TRAIL ) || AI_Setting( AI_EXT_ROOM ) || monster->Summoned( ))
		monster->AIFollow();
	if(( AI_Setting( AI_EXT_SOLDIERS ) || AI_Setting( AI_EXT_FAIL ) || AI_Setting( AI_EXT_MEDIC ) || AI_Setting( AI_EXT_REVIVE ))
		&& monster->IsAlive() && monster->m_MonsterState != MONSTERSTATE_SCRIPT && !monster->m_pCine )
		monster->AIDuty();
	if(( AI_Setting( AI_EXT_ORDERS ) || monster->Summoned( )) && monster->IsAlive( ))
		monster->AIOrder();
	if( AI_Setting( AI_EXT_WOUNDS ) && monster->IsAlive( ))
		monster->AIWounds();
	if( !AI_Active( monster ))
	{
		AI_Forget( monster );
		return;
	}

	AI_UpdateMemory( monster );
	monster->AIPosture();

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
		{
			AI_Decide( monster, unseen );
			AI_Grenade( monster, unseen );

			const Vector front = Vector( monster->m_vecEnemyLKP ) - monster->GetAbsOrigin();
			monster->AILayTrap( Vector( front.x, front.y, 0.0f ), state.action );
			// only with its own eyes on the enemy
			if( monster->HasConditions( bits_COND_SEE_ENEMY ))
				AI_WatchCharges( monster, monster->m_hEnemy->GetAbsOrigin( ));
		}
	}

	const char *schedule = monster->m_pSchedule ? monster->m_pSchedule->pName : "";
	if( ai_hybrid_debug.value != 0.0f && schedule != state.debugSchedule )
	{
		state.debugSchedule = schedule;
		ALERT( at_console, "ai %i: state %i schedule \"%s\"\n", monster->entindex(), monster->m_MonsterState, schedule );
	}
}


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
	CBaseEntity *leader = AI_Leader( monster );
	std::pair<float, int> spots[AI_COVER_SPOTS];
	int count = 0, traces = 0;
	// several soldiers looking in the same step share the time budget
	const int limit = g_current.ms[AI_TIME_HYBRID] > AI_STEP_BUSY_MS ? AI_COVER_SPOTS_BUSY : AI_COVER_SPOTS;

	for( const auto &node : nodes )
	{
		if( count >= limit || traces >= AI_COVER_TRACES )
			break;

		const Vector origin = WorldGraph.Node( node.second ).m_vecOrigin;
		// a follower does not hide far from its leader
		if( leader && ( origin - leader->GetAbsOrigin( )).Length() > AI_LEADER_REACH )
			continue;
		TraceResult tr;
		traces++;
		// who can duck takes low cover as well
		const Vector head = monster->AICanDuck() ? Vector( 0, 0, 30 ) : monster->pev->view_ofs;
		UTIL_TraceLine( origin + head, eyes, ignore_monsters, ignore_glass, monster->edict(), &tr );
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
		spot.danger = AI_SpotInDanger( origin ) || AI_GrenadeNear( origin );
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

// narrow in any direction: a door or a passage
static bool AI_Narrow( CBaseMonster *monster, const Vector &spot )
{
	const Vector middle = spot + Vector( 0, 0, 36 );
	for( int i = 0; i < 4; i++ )
	{
		const float angle = i * 0.7853982f;
		const Vector reach( cos( angle ) * AI_NARROW, sin( angle ) * AI_NARROW, 0.0f );
		TraceResult first, second;
		UTIL_TraceLine( middle, middle + reach, ignore_monsters, monster->edict(), &first );
		UTIL_TraceLine( middle, middle - reach, ignore_monsters, monster->edict(), &second );
		if( first.flFraction < 1.0f && second.flFraction < 1.0f && ( first.flFraction + second.flFraction ) < 1.0f )
			return true;
	}
	return false;
}

static bool AI_Crowded( CBaseMonster *monster, const Vector &spot, float radius )
{
	CBaseEntity *list[8];
	const int count = UTIL_MonstersInSphere( list, ARRAYSIZE( list ), spot, radius );
	for( int i = 0; i < count; i++ )
	{
		if( list[i] != monster && !list[i]->IsPlayer() && list[i]->IsAlive( ))
			return true;
	}
	return false;
}

bool AI_FollowPlace( CBaseMonster *monster, CBaseEntity *leader, Vector &place )
{
	const Vector origin = monster->GetAbsOrigin();
	const Vector center = leader->GetAbsOrigin();
	const float distance = ( origin - center ).Length2D();

	if( distance > AI_FOLLOW_REACH )
		return false;	// the follow schedules bring it here first
	if( distance >= AI_FOLLOW_TOO_NEAR && !AI_Crowded( monster, origin, AI_FOLLOW_CROWDED ) && !AI_Narrow( monster, origin ))
		return false;

	const float view = leader->pev->v_angle.y * ( M_PI / 180.0f );
	for( int i = 0; i < AI_FOLLOW_PLACES; i++ )
	{
		// each one starts at another place
		const float angle = view + AI_FollowAngle( i + monster->entindex( )) * ( M_PI / 180.0f );
		const Vector wanted = center + Vector( cos( angle ), sin( angle ), 0.0f ) * AI_FOLLOW_DISTANCE;
		TraceResult tr;
		UTIL_TraceHull( center, wanted, ignore_monsters, human_hull, monster->edict(), &tr );
		if( tr.fStartSolid || ( tr.vecEndPos - center ).Length2D() < AI_FOLLOW_TOO_NEAR
			|| AI_Crowded( monster, tr.vecEndPos, AI_FOLLOW_CROWDED ) || AI_Narrow( monster, tr.vecEndPos ))
			continue;
		// the player's origin is at its middle, monsters stand on theirs
		place = tr.vecEndPos + Vector( 0, 0, leader->pev->mins.z );
		if( ai_hybrid_debug.value != 0.0f )
			ALERT( at_console, "ai %i: makes room, to %.0f %.0f\n", monster->entindex(), place.x, place.y );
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
