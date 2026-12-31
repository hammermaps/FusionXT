/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

#include <chrono>

class CBaseMonster;

#include "ai_utility.h"

struct AIState
{
	int		action;		// AIAction
	float		actionStart;
	float		lastDamage;
	int		squadSize;	// largest seen
	float		nextDecision;
	float		lastContact;	// time the enemy was seen or heard, 0 = no enemy
	float		velocityX;	// of the enemy at that time, to guess where it went
	float		velocityY;
	float		coverX;		// claimed cover, so others take another one
	float		coverY;
	float		coverTime;	// until then
	int		role;		// AIRole in its squad
	float		roleTime;	// next assignment, only used on the leader
	bool		flankDone;
	float		goalX;		// for TASK_GRUNT_GET_AI_PATH
	float		goalY;
	float		goalZ;
	float		grenadeTime;	// next one, on the leader for the squad
	const char	*debugSchedule;	// last one reported by ai_hybrid_debug, not saved
};

void AI_RegisterVariables( void );
bool AI_Active( CBaseMonster *monster );
// ai_light: false if it is too dark for the monster to make out the player
bool AI_SeesInLight( CBaseMonster *monster, CBaseEntity *player );
// ai_moves: true if the monster keeps facing its enemy while it walks to "goal"
bool AI_FaceWhileMoving( CBaseMonster *monster, const Vector &goal );
void AI_Think( CBaseMonster *monster );
// Extensions which a map or the server switches on, all are off by default.
// The cvar (not -1) comes before the key of the world, this before "ai_extensions".
enum AIExtension
{
	AI_EXT_SOLDIERS = 0,	// ai_hybrid: how the soldiers fight
	AI_EXT_TRAIL,		// ai_follow_trail: followers walk the way of the player
	AI_EXT_ROOM,		// ai_follow_room: followers make room for the player
	AI_EXT_TEAM,		// ai_team_size: how many may follow, 0 = as usual
	AI_EXT_FAIL,		// ai_team_fail: the mission fails if one of the team dies
	AI_EXT_MEDIC,		// ai_team_medic: the medic never runs out and heals everybody fully
	AI_EXT_REVIVE,		// ai_team_revive: how often each medic gets a fallen teammate back up
	AI_EXT_HUD,		// ai_team_hud: the health of the team at the top of the screen
	AI_EXT_ORDERS,		// ai_team_orders: the player tells the team what to do
	AI_EXT_WOUNDS,		// ai_wounds: red edges for the hurt player, the hurt are slower and take cover
	AI_EXT_FLASHLIGHT,	// ai_flashlights: soldiers carry a lamp, the client lights it in the dark
	AI_EXT_ALIENS,		// ai_aliens: how vortigaunts and alien grunts fight
	AI_EXT_LIGHT,		// ai_light: enemies see a player in the dark only from nearby
	AI_EXT_MOVES,		// ai_moves: soldiers walk sideways and backwards with the enemy in view
	AI_EXT_STORY_HUD,	// ai_story_hud: health, armor, ammo and player list in the look of the story panels
	AI_EXT_STAMINA,		// ai_stamina: running and jumping tire the player
	AI_EXT_COUNT
};
int AI_Setting( AIExtension extension );
const char *AI_SettingName( int extension );
// an own place for a follower beside or behind its leader, false if it may stay where it is
bool AI_FollowPlace( CBaseMonster *monster, CBaseEntity *leader, Vector &place );
// an own grenade is about to go off near the place
bool AI_GrenadeNear( const Vector &spot );
// a friend of any squad would be hit by a shot at the target
bool AI_FriendInFire( CBaseMonster *shooter, const Vector &from, const Vector &target, float spread );
// every throw asks first: one grenade per place, no friend there, the others stay away
bool AI_ClaimGrenade( CBaseMonster *thrower, const Vector &target );
// own place of the searcher around the presumed enemy, into the goal
void AI_SearchSpot( CBaseMonster *monster );
// a place beside the enemy as seen from the squad, into the goal
bool AI_FlankSpot( CBaseMonster *monster );
// best of several nodes which hide from the threat, starts the way there
bool AI_FindCover( CBaseMonster *monster, const Vector &threat, const Vector &viewOffset, float minDistance, float maxDistance );
void AI_Frame( void );		// once per server step, closes the times of the step
const char *AI_Describe( CBaseMonster *monster );

// server time of the monsters, printed by ai_stats
enum AITimer
{
	AI_TIME_MONSTER = 0,	// the whole think of a monster
	AI_TIME_SENSES,		// RunAI: senses, enemy and schedule
	AI_TIME_HYBRID,		// the new AI alone
	AI_TIME_COUNT
};

void AI_AddTime( AITimer timer, double milliseconds );

class CAITimerScope
{
public:
	explicit CAITimerScope( AITimer timer ) : m_timer( timer ), m_start( std::chrono::steady_clock::now( )) {}
	~CAITimerScope()
	{
		AI_AddTime( m_timer, std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - m_start ).count( ));
	}
private:
	AITimer m_timer;
	std::chrono::steady_clock::time_point m_start;
};
