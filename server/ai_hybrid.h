/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

#include <chrono>

class CBaseMonster;

// what the new AI wants the monster to do, the schedules decide how
enum AIAction : int
{
	AI_ACTION_NONE = 0,	// the old behaviour
	AI_ACTION_SEARCH,	// lost the enemy: go where it is presumed and look around
};

struct AIState
{
	int		action;		// AIAction
	float		nextDecision;
	float		lastContact;	// time the enemy was seen or heard, 0 = no enemy
	float		velocityX;	// of the enemy at that time, to guess where it went
	float		velocityY;
	const char	*debugSchedule;	// last one reported by ai_hybrid_debug, not saved
};

void AI_RegisterVariables( void );
bool AI_Active( CBaseMonster *monster );
void AI_Think( CBaseMonster *monster );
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
