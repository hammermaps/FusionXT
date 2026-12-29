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
#include "ai_hybrid.h"
#include "profiler.h"

static cvar_t ai_hybrid = { "ai_hybrid", "0", FCVAR_SERVER };
static cvar_t ai_hybrid_debug = { "ai_hybrid_debug", "0", FCVAR_SERVER };

#define AI_DECISION_INTERVAL	0.3f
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

void AI_Think( CBaseMonster *monster )
{
	if( !AI_Active( monster ))
		return;

	const bool urgent = monster->HasConditions( bits_COND_NEW_ENEMY | bits_COND_HEAVY_DAMAGE );
	AIState &state = monster->m_AI;
	if( !urgent && gpGlobals->time < state.nextDecision )
		return;

	ZoneScopedN( "AI_Think" );
	CAITimerScope timer( AI_TIME_HYBRID );

	// spread the monsters over the interval, so they do not all decide in the same step
	const float spread = ( state.nextDecision == 0.0f ) ? ( monster->entindex() % 6 ) * ( AI_DECISION_INTERVAL / 6.0f ) : 0.0f;
	state.nextDecision = gpGlobals->time + AI_DECISION_INTERVAL + spread;

	const char *schedule = monster->m_pSchedule ? monster->m_pSchedule->pName : "";
	if( ai_hybrid_debug.value != 0.0f && schedule != state.debugSchedule )
	{
		state.debugSchedule = schedule;
		ALERT( at_console, "ai %i: state %i schedule \"%s\"\n", monster->entindex(), monster->m_MonsterState, schedule );
	}
}

const char *AI_Describe( CBaseMonster *monster )
{
	if( !monster->HybridAICapable( ))
		return "not capable";
	return AI_Active( monster ) ? "active" : "off";
}
