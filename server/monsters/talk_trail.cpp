/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

// Followers who have lost their leader walk the way he went, ducking and
// jumping where he did.

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "talkmonster.h"
#include "player.h"
#include "ai_utility.h"
#include "ai_hybrid.h"
#include "pose_borrow.h"

#define TRAIL_EYES		30.0f
#define TRAIL_REACHED		16.0f	// narrow openings leave this much room
#define TRAIL_ARRIVED		112.0f	// to the leader
#define TRAIL_OVER		56.0f	// height of a jump over the higher end
#define TRAIL_JUMP_REACH	220.0f	// hops in a row are taken as one jump
#define TRAIL_JUMP_SPEED	140.0f	// at least, to get over what it jumps along
#define TRAIL_KEEP		64.0f	// from the leader when landing
#define TRAIL_QUEUE		320.0f	// behind a comrade that is close enough

extern cvar_t ai_hybrid_debug;

static const Vector TRAIL_STAND( 16, 16, 72 );
static const Vector TRAIL_LOW( 16, 16, 36 );

static bool AI_HasPoint( CBasePlayer *leader, int number )
{
	return number >= leader->m_iTrailFirst && number < leader->m_iTrailCount && number >= leader->m_iTrailCount - AI_TRAIL_SIZE;
}

bool CTalkMonster::Duck( bool duck )
{
	if( duck == m_bTrailDucked )
		return true;

	if( !duck )
	{
		TraceResult tr;
		UTIL_TraceHull( GetAbsOrigin() + Vector( 0, 0, 36 ), GetAbsOrigin() + Vector( 0, 0, 36 ), dont_ignore_monsters, human_hull, edict(), &tr );
		if( tr.fStartSolid )
			return false;
	}

	m_bTrailDucked = duck;
	UTIL_SetSize( pev, Vector( -16, -16, 0 ), duck ? TRAIL_LOW : TRAIL_STAND );
	// the eyes go down as well, or it would still see over its cover
	if( duck )
	{
		m_flStandView = pev->view_ofs.z;
		pev->view_ofs.z = TRAIL_EYES;
	}
	else
	{
		pev->view_ofs.z = m_flStandView;
		m_bCoverDucked = false;
		m_Activity = ACT_RESET;	// the own crouching sequence may still run
	}
	if( duck )
		DuckPose( false );
	else pev->iuser1 &= ~CF_BORROW_MASK;
	return true;
}

void CTalkMonster::DuckPose( bool moving )
{
	int own = LookupSequence( moving ? "crawling" : "crouching_idle" );
	if( own < 0 && !moving )
		own = LookupSequence( "crouch_idle" );

	pev->iuser1 &= ~CF_BORROW_MASK;
	if( own < 0 )
		pev->iuser1 |= moving ? CF_BORROW_CRAWL : CF_BORROW_CROUCH;
	else if( pev->sequence != own )
	{
		pev->sequence = own;
		ResetSequenceInfo();
	}
}

// anyone in the column over the spot, so nobody lands on a head
bool CTalkMonster::ComradeAt( const Vector &spot )
{
	CBaseEntity *list[16];
	const int count = UTIL_MonstersInSphere( list, ARRAYSIZE( list ), spot + Vector( 0, 0, 36 ), 128.0f );
	for( int i = 0; i < count; i++ )
	{
		if( list[i] != this && !list[i]->IsPlayer() && list[i]->IsAlive()
			&& ( list[i]->GetAbsOrigin() - spot ).Length2D() < 36.0f )
			return true;
	}
	return false;
}

// gets down from the head it has landed on. The two may stick in each other,
// so neither counts as standing and the engine says nothing about it.
bool CTalkMonster::HopOffHead( void )
{
	if( GetAbsVelocity().Length() > 1.0f )
		return false;

	CBaseEntity *list[16];
	CBaseEntity *below = NULL;
	const Vector origin = GetAbsOrigin();
	const int count = UTIL_MonstersInSphere( list, ARRAYSIZE( list ), origin, 96.0f );
	for( int i = 0; i < count && !below; i++ )
	{
		const Vector other = list[i]->GetAbsOrigin();
		const float top = other.z + list[i]->pev->maxs.z;
		if( list[i] != this && list[i]->IsAlive() && fabs( other.x - origin.x ) < 33.0f && fabs( other.y - origin.y ) < 33.0f
			&& fabs( origin.z + pev->mins.z - top ) < 8.0f )
			below = list[i];
	}

	if( !below )
	{
		// the one underneath is free again but still hangs
		if( !FBitSet( pev->flags, FL_ONGROUND ) && m_flTrailJump <= 0.0f && DROP_TO_FLOOR( edict( )) > 0 )
			SetAbsOrigin( pev->origin );
		return false;
	}

	Vector away = origin - below->GetAbsOrigin();
	away.z = 0.0f;
	if( away.Length() < 1.0f )
		away = Vector( RANDOM_FLOAT( -1.0f, 1.0f ), RANDOM_FLOAT( -1.0f, 1.0f ), 0.0f );

	ClearBits( pev->flags, FL_ONGROUND );
	SetAbsOrigin( origin + Vector( 0, 0, 4 ));
	SetAbsVelocity( away.Normalize() * 180.0f + Vector( 0, 0, 180 ));
	return true;
}

// ducks behind cover which hides it only that way, and whenever it waits there
void CTalkMonster::AIPosture( void )
{
	const bool hides = ( m_AI.action == AI_ACTION_COVER || m_AI.action == AI_ACTION_RETREAT ) && m_hEnemy != NULL && !IsMoving()
		&& ( m_Activity == ACT_IDLE || m_Activity == ACT_IDLE_ANGRY || m_bCoverDucked )
		&& ( m_IdealActivity == ACT_IDLE || m_IdealActivity == ACT_IDLE_ANGRY );
	bool low = false;
	if( hides )
	{
		TraceResult tr;
		UTIL_TraceLine( GetAbsOrigin() + Vector( 0, 0, TRAIL_EYES ), m_vecEnemyLKP + m_hEnemy->pev->view_ofs,
			ignore_monsters, ignore_glass, edict(), &tr );
		low = tr.flFraction != 1.0f;
	}

	if( low )
	{
		if( !m_bTrailDucked && Duck( true ))
		{
			m_bCoverDucked = true;
			if( ai_hybrid_debug.value != 0.0f )
				ALERT( at_console, "ai %i: ducks\n", entindex( ));
		}
		if( m_bCoverDucked )
			DuckPose( false );
	}
	else if( m_bCoverDucked )
		Duck( false );
}

// the newest point it can walk to, so it takes no detour of the leader
bool CTalkMonster::StartTrail( CBasePlayer *leader )
{
	const Vector origin = GetAbsOrigin();
	int best = -1;
	float nearest = 512.0f;

	for( int i = leader->m_iTrailCount - 1; AI_HasPoint( leader, i ); i-- )
	{
		const Vector spot = leader->m_vecTrail[i % AI_TRAIL_SIZE];
		const Vector way = spot - origin;
		const float distance = way.Length();
		if( distance < nearest )
		{
			nearest = distance;
			best = i;
		}
		if( way.Length2D() > 320.0f || fabs( way.z ) > 24.0f )
			continue;

		const bool low = ( leader->m_iTrailFlags[i % AI_TRAIL_SIZE] & AI_TRAIL_DUCKED ) || m_bTrailDucked;
		TraceResult tr;
		UTIL_TraceHull( origin + Vector( 0, 0, low ? 18 : 36 ), spot + Vector( 0, 0, low ? 18 : 36 ), ignore_monsters,
			low ? head_hull : human_hull, edict(), &tr );
		if( tr.flFraction == 1.0f && !tr.fStartSolid )
		{
			best = i;
			break;
		}
	}

	if( best < 0 )
		return false;

	m_iTrailNext = best;
	m_flTrailJump = 0.0f;
	m_flTrailBlocked = 0.0f;
	ChangeSchedule( GetScheduleOfType( SCHED_TLK_FOLLOW_TRAIL ));
	if( ai_hybrid_debug.value != 0.0f )
		ALERT( at_console, "ai %i: follows the trail from point %i of %i\n", entindex(), best, leader->m_iTrailCount );
	return true;
}

void CTalkMonster::TrailJump( const Vector &goal )
{
	Vector way = goal - GetAbsOrigin();
	const float rise = way.z;
	way.z = 0.0f;

	float forward, up;
	const float gravity = CVAR_GET_FLOAT( "sv_gravity" );
	AI_Ballistic( way.Length(), rise, TRAIL_OVER, gravity > 1.0f ? gravity : 800.0f, forward, up );
	m_vecTrailGoal = goal;
	m_vecTrailSpeed = way.Normalize() * bound( TRAIL_JUMP_SPEED, forward, 600.0f );
	m_flTrailJump = gpGlobals->time;
	if( !m_bTrailDucked && LookupSequence( "jump" ) < 0 )
		pev->iuser1 |= CF_BORROW_JUMP;

	ClearBits( pev->flags, FL_ONGROUND );
	SetAbsOrigin( GetAbsOrigin() + Vector( 0, 0, 1 ));
	SetAbsVelocity( m_vecTrailSpeed + Vector( 0, 0, Q_min( up, 600.0f )));
	if( ai_hybrid_debug.value != 0.0f )
		ALERT( at_console, "ai %i: jumps to %.0f %.0f %.0f\n", entindex(), goal.x, goal.y, goal.z );
}

void CTalkMonster::RunTrail( void )
{
	if( !IsFollowing() || !m_hTargetEnt->IsPlayer( ))
	{
		TaskFail();
		return;
	}
	CBasePlayer *leader = static_cast<CBasePlayer *>( (CBaseEntity *)m_hTargetEnt );

	if( m_flTrailJump <= 0.0f && HopOffHead( ))
		return;

	if( m_flTrailJump > 0.0f )
	{
		if( gpGlobals->time > m_flTrailJump + 0.2f && ( FBitSet( pev->flags, FL_ONGROUND ) || gpGlobals->time > m_flTrailJump + 2.0f ))
		{
			m_flTrailJump = 0.0f;
			pev->iuser1 &= ~CF_BORROW_JUMP;
			SetAbsVelocity( g_vecZero );

			// reached or flown over: that point is done
			const Vector rest = m_vecTrailGoal - GetAbsOrigin();
			if( fabs( rest.z ) < 48.0f && ( rest.Length2D() < 64.0f || DotProduct( rest, m_vecTrailSpeed ) <= 0.0f ))
				m_iTrailNext++;
		}
		else
		{
			// keeps pushing forward, so it gets over the edge it has risen along
			SetAbsVelocity( Vector( m_vecTrailSpeed.x, m_vecTrailSpeed.y, GetAbsVelocity().z ));
		}
		return;
	}

	if(( leader->GetAbsOrigin() - GetAbsOrigin( )).Length() < TRAIL_ARRIVED && FVisible( leader ) && Duck( false ))
	{
		if( ai_hybrid_debug.value != 0.0f )
			ALERT( at_console, "ai %i: caught up\n", entindex( ));
		TaskComplete();
		return;
	}

	if( !AI_HasPoint( leader, m_iTrailNext ))
	{
		if( m_iTrailNext < leader->m_iTrailCount )
			TaskFail();	// the trail has gone on without it
		else m_IdealActivity = ACT_IDLE;
		return;
	}

	// points it has already passed, after a long jump for one, are not walked back to
	while( AI_HasPoint( leader, m_iTrailNext + 1 ))
	{
		const Vector point = leader->m_vecTrail[m_iTrailNext % AI_TRAIL_SIZE];
		const Vector onwards = leader->m_vecTrail[( m_iTrailNext + 1 ) % AI_TRAIL_SIZE] - point;
		const Vector from = GetAbsOrigin() - point;
		if( from.Length() > 192.0f || DotProduct( onwards, from ) <= 0.0f || from.z < -24.0f )
			break;
		m_iTrailNext++;
	}

	const int slot = m_iTrailNext % AI_TRAIL_SIZE;
	const Vector target = leader->m_vecTrail[slot];
	const int flags = leader->m_iTrailFlags[slot];
	Vector way = target - GetAbsOrigin();
	const float distance = way.Length2D();

	if( distance < TRAIL_REACHED && fabs( way.z ) < 40.0f )
	{
		m_iTrailNext++;
		m_flTrailBlocked = 0.0f;
		return;
	}

	// low where this or the next way is low
	bool low = ( flags & AI_TRAIL_DUCKED ) != 0;
	if( AI_HasPoint( leader, m_iTrailNext - 1 ) && ( leader->m_iTrailFlags[( m_iTrailNext - 1 ) % AI_TRAIL_SIZE] & AI_TRAIL_DUCKED ))
		low = true;
	Duck( low );

	MakeIdealYaw( target );
	ChangeYaw( pev->yaw_speed > 0.0f ? pev->yaw_speed : 200.0f );

	if(( flags & AI_TRAIL_LEAP ) && FBitSet( pev->flags, FL_ONGROUND ))
	{
		// hops in a row and the edge of an obstacle are taken as one jump
		while( AI_HasPoint( leader, m_iTrailNext + 1 ))
		{
			const int after = ( m_iTrailNext + 1 ) % AI_TRAIL_SIZE;
			const Vector further = leader->m_vecTrail[after];
			const bool onTop = leader->m_vecTrail[m_iTrailNext % AI_TRAIL_SIZE].z > GetAbsOrigin().z + 24.0f;
			if( !( leader->m_iTrailFlags[after] & AI_TRAIL_LEAP ) && !onTop )
				break;
			if(( further - GetAbsOrigin( )).Length2D() > TRAIL_JUMP_REACH )
				break;
			m_iTrailNext++;
		}
		Vector goal = leader->m_vecTrail[m_iTrailNext % AI_TRAIL_SIZE];

		// not onto the leader or a comrade
		Vector back = GetAbsOrigin() - goal;
		back.z = 0.0f;
		if(( goal - leader->GetAbsOrigin( )).Length2D() < TRAIL_KEEP )
			goal = goal + back.Normalize() * TRAIL_KEEP;
		// a comrade stands there: beside or beyond him
		const Vector ahead = back.Normalize() * -1.0f;
		const Vector side( -ahead.y, ahead.x, 0.0f );
		const Vector places[] = { goal, goal + side * 48.0f, goal - side * 48.0f, goal + ahead * 48.0f };
		for( const Vector &place : places )
		{
			TraceResult tr;
			UTIL_TraceHull( place + Vector( 0, 0, 37 ), place + Vector( 0, 0, 37 ), ignore_monsters, human_hull, edict(), &tr );
			if( !tr.fStartSolid && !ComradeAt( place ))
			{
				TrailJump( place );
				return;
			}
		}
		m_IdealActivity = ACT_IDLE;	// one after the other
		return;
	}

	// walking only at the pace of the walk, or the feet slide over the floor
	const bool walks = !m_bTrailDucked && leader->GetAbsVelocity().Length2D() < 60.0f
		&& ( target - leader->GetAbsOrigin( )).Length() <= 192.0f;
	m_IdealActivity = walks ? ACT_WALK : ACT_RUN;
	if( m_bTrailDucked )
		DuckPose( true );

	float speed = m_flGroundSpeed * pev->framerate;
	if( walks )
		speed = bound( 30.0f, speed, 80.0f );
	else speed = bound( m_bTrailDucked ? 100.0f : 150.0f, speed, 320.0f );
	const float step = Q_min( speed * 0.1f, distance );

	if( WALK_MOVE( edict(), UTIL_VecToYaw( way ), step, WALKMOVE_NORMAL ))
	{
		m_flTrailBlocked = 0.0f;
		return;
	}

	// a comrade is waited for, with the leader near enough it has arrived
	if( ComradeAt( GetAbsOrigin() + way.Normalize() * 40.0f ))
	{
		m_IdealActivity = ACT_IDLE;
		if( m_bTrailDucked )
			DuckPose( false );
		m_flTrailBlocked += 0.1f;
		if(( leader->GetAbsOrigin() - GetAbsOrigin( )).Length() < TRAIL_QUEUE && FVisible( leader ) && Duck( false ))
			TaskComplete();
		else if( m_flTrailBlocked > 3.0f )
			TaskFail();	// looks for a way again
		return;
	}

	// a ledge or a gap
	m_flTrailBlocked += 0.1f;
	if( m_flTrailBlocked > 3.0f )
		TaskFail();
	else if( m_flTrailBlocked > 0.6f && FBitSet( pev->flags, FL_ONGROUND ))
		TrailJump( target );
}
