/*
monster_jump.cpp - monsters which jump after an enemy they can't walk to

Ported from halflife-featureful e58793ee. Half-Life SDK license, see LICENSE.
Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*/
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "schedule.h"
#include "game.h"
#include "entity_templates.h"
#include "monster_jump.h"

static const monster_jump_t DEFAULT_JUMP;

static const monster_jump_t &JumpOf( const CBaseMonster *monster )
{
	const monster_jump_t *jump = EntityTemplates_Jumping( monster );
	return jump ? *jump : DEFAULT_JUMP;
}

// speed upwards and time to the highest point
static void LaunchToHeight( float height, float &speed, float &time )
{
	const float gravity = Q_max( 1.0f, g_psv_gravity->value );
	time = sqrt( Q_max( 0.0f, height ) * 2.0f / gravity );
	speed = gravity * time;
}

static Vector TraceBottom( const Vector &pos, edict_t *ignore )
{
	TraceResult tr;
	UTIL_TraceLine( pos, pos - Vector( 0, 0, 500 ), ignore_monsters, ignore, &tr );
	return tr.vecEndPos;
}

static bool HullIsFree( const Vector &start, const Vector &end, IGNORE_MONSTERS monsters, int hull, edict_t *ignore )
{
	TraceResult tr;
	UTIL_TraceHull( start, end, monsters, hull, ignore, &tr );
	return !tr.fStartSolid && tr.flFraction == 1.0f;
}

int CBaseMonster::MyJumpHull( void )
{
	if( pev->size.x > 32.0f )
		return large_hull;
	return pev->size.z < 64.0f ? head_hull : human_hull;
}

// the start velocity of an arch to "target", zero if there is none
Vector CBaseMonster::CalcArchedJump( const Vector &target, float maxHeight, float maxDistance )
{
	const float myHeight = pev->size.z;
	const Vector halfHeight( 0.0f, 0.0f, myHeight * 0.5f );
	const Vector origin = GetAbsOrigin();
	Vector dest = target;
	Vector flat = dest - origin;
	flat.z = 0.0f;
	const float distance = flat.Length();

	if( distance < 48.0f )
		return g_vecZero;

	// too far: jump to get closer, if there is ground
	if( distance > maxDistance )
	{
		const Vector shift = flat.Normalize() * maxDistance;
		bool found = false;
		for( float part = 1.0f; part >= 0.5f && !found; part -= 0.5f )
		{
			dest.x = origin.x + shift.x * part;
			dest.y = origin.y + shift.y * part;
			if( UTIL_PointContents( dest ) == CONTENTS_SOLID )
				return g_vecZero;
			found = TraceBottom( dest, edict( )).z + 8.0f >= Q_min( origin.z, dest.z );
		}
		if( !found )
			return g_vecZero;
	}

	Vector middle = ( dest + origin ) * 0.5f;
	middle.z = Q_max( origin.z, dest.z ) + 1.0f;

	TraceResult ceiling;
	UTIL_TraceLine( middle, middle + Vector( 0, 0, Q_max( 500.0f, maxHeight + myHeight )), ignore_monsters, edict(), &ceiling );
	if( ceiling.fStartSolid )
		return g_vecZero;

	const float lowest = Q_max( dest.z, origin.z ) + myHeight * 0.25f;
	const float highest = Q_min( origin.z + maxHeight, Q_max( ceiling.vecEndPos.z - myHeight, lowest ));
	if( lowest - origin.z > maxHeight )
		return g_vecZero;

	float heights[3];
	int count = 0;
	if( lowest + myHeight * 0.5f <= highest )
		heights[count++] = ( highest + lowest ) * 0.5f;
	heights[count++] = highest;
	if( lowest <= highest )
		heights[count++] = lowest;

	const int hull = MyJumpHull();
	for( int i = 0; i < count; i++ )
	{
		Vector apex = middle;
		apex.z = heights[i];

		// the body flies an arch, two straight lines through its top are a fair test
		if( !HullIsFree( origin + halfHeight, apex + halfHeight, dont_ignore_monsters, hull, edict( )))
			continue;
		if( !HullIsFree( apex + halfHeight, dest + halfHeight, ignore_monsters, hull, edict( )))
			continue;

		float speed, time;
		LaunchToHeight( apex.z - origin.z, speed, time );
		if( time <= 0.0f )
			continue;
		return Vector(( apex.x - origin.x ) / time, ( apex.y - origin.y ) / time, speed );
	}
	return g_vecZero;
}

void CBaseMonster::SetJump( const Vector &velocity, const Vector &target )
{
	m_vecJumpVelocity = velocity;
	m_vecJumpTarget = target;	// not zero: straight up first, then forward
}

bool CBaseMonster::FindJumpToSpot( const Vector &target )
{
	const monster_jump_t &jump = JumpOf( this );
	const float myHeight = pev->size.z;
	const int hull = MyJumpHull();
	const Vector origin = GetAbsOrigin();

	const auto aboveIsFree = [&]()
	{
		return HullIsFree( origin + Vector( 0, 0, myHeight * 0.5f ), Vector( origin.x, origin.y, target.z + myHeight * 0.5f ),
			dont_ignore_monsters, hull, edict( ));
	};

	// up to the height of "dest" and from there over to it
	const auto rightAngleJump = [&]( const Vector &dest )
	{
		const Vector apex( origin.x, origin.y, dest.z + myHeight * 0.5f );
		if( !HullIsFree( apex, dest + Vector( 0, 0, myHeight * 0.5f ), ignore_monsters, hull, edict( )))
			return false;
		float speed, time;
		LaunchToHeight( apex.z + myHeight * 0.5f - origin.z, speed, time );
		SetJump( Vector( 0, 0, speed ), dest );
		return true;
	};

	Vector toTarget = target - origin;
	toTarget.z = 0.0f;

	if( toTarget.Length() < 48.0f )
	{
		if( fabs( origin.z - target.z ) <= myHeight )
			return false;	// there already
		if( origin.z < target.z )
			return aboveIsFree() && rightAngleJump( target );

		// the target is underneath: jump down beside
		const float offset = Q_min( 128.0f, jump.maxDistance );
		const int first = RANDOM_LONG( 0, 3 );
		for( int i = 0; i < 4; i++ )
		{
			const int side = ( first + i ) % 4;
			const Vector spot( origin.x + ( side == 0 ? offset : side == 1 ? -offset : 0.0f ),
				origin.y + ( side == 2 ? offset : side == 3 ? -offset : 0.0f ), target.z );
			const Vector velocity = CalcArchedJump( spot, jump.maxHeight, jump.maxDistance );
			if( velocity != g_vecZero )
			{
				SetJump( velocity, g_vecZero );
				return true;
			}
		}
		return false;
	}

	// not right onto the target: in front of it or beside it
	const Vector dir = toTarget.Normalize();
	const Vector side( dir.y, -dir.x, 0.0f );
	const Vector spots[3] = {
		target - dir * RANDOM_FLOAT( 45.0f, 50.0f ),
		target + side * RANDOM_FLOAT( 45.0f, 50.0f ),
		target - side * RANDOM_FLOAT( 45.0f, 50.0f ),
	};
	bool reachable[3] = {};
	const int first = RANDOM_LONG( 0, 2 );

	for( int i = 0; i < 3; i++ )
	{
		const int index = ( first + i ) % 3;
		if( TraceBottom( spots[index], edict( )).z + 8.0f < Q_min( origin.z, spots[index].z ))
			continue;
		reachable[index] = true;

		const Vector velocity = CalcArchedJump( spots[index], jump.maxHeight, jump.maxDistance );
		if( velocity != g_vecZero )
		{
			SetJump( velocity, g_vecZero );
			return true;
		}
	}

	// no arch: straight up and then forward
	if( origin.z < target.z && origin.z + jump.maxHeight >= target.z && aboveIsFree( ))
	{
		if( rightAngleJump( target ))
			return true;
		for( int i = 0; i < 3; i++ )
		{
			if( reachable[i] && rightAngleJump( spots[i] ))
				return true;
		}
	}
	return false;
}

// called when a chase has failed
bool CBaseMonster::TryJumpAfterEnemy( void )
{
	if( m_flNextJump > gpGlobals->time )
		return false;
	m_flNextJump = gpGlobals->time + 0.5f;

	CBaseEntity *enemy = m_hEnemy;
	if( !enemy || pev->movetype != MOVETYPE_STEP || !FBitSet( pev->flags, FL_ONGROUND ) || !EntityTemplates_CanJump( this ))
		return false;

	const Vector origin = enemy->GetAbsOrigin();
	return FindJumpToSpot( Vector( origin.x, origin.y, enemy->pev->absmin.z + 1.0f ));
}

void CBaseMonster::MakeCurrentJump( void )
{
	ClearBits( pev->flags, FL_ONGROUND );
	SetAbsVelocity( m_vecJumpVelocity );
	m_flNextJump = gpGlobals->time + 3.0f;
}

void CBaseMonster::JumpSequence( const std::optional<std::string> &name )
{
	if( !name || name->empty( ))
		return;
	const int sequence = LookupSequence( name->c_str( ));
	if( sequence < 0 )
		return;
	pev->sequence = sequence;
	pev->frame = 0;
	ResetSequenceInfo();
}

void CBaseMonster::StartJumpTask( void )
{
	m_IdealActivity = ACT_JUMP;

	const monster_jump_t &jump = JumpOf( this );
	if( jump.startSequence && !jump.startSequence->empty( ))
	{
		m_Activity = ACT_JUMP;
		JumpSequence( jump.startSequence );
	}
}

// waits for the moment to leave the ground
void CBaseMonster::RunJumpTask( void )
{
	const monster_jump_t &jump = JumpOf( this );
	if( jump.startFraction || !jump.animationEvent )
	{
		if( pev->frame / 255.0f >= jump.startFraction.value_or( 0.0f ) || m_fSequenceFinished )
		{
			MakeCurrentJump();
			TaskComplete();
		}
	}
	else if( m_fSequenceFinished )
		TaskComplete();	// the event has launched it
}

void CBaseMonster::HandleJumpEvent( int event )
{
	if( m_vecJumpVelocity != g_vecZero && JumpOf( this ).animationEvent == event )
		MakeCurrentJump();
}

void CBaseMonster::StartJumpFallTask( void )
{
	m_vecFallPrevOrigin = GetAbsOrigin();
	m_flFallStartTime = gpGlobals->time;
}

void CBaseMonster::RunJumpFallTask( void )
{
	MakeIdealYaw( m_vecEnemyLKP );
	ChangeYaw( pev->yaw_speed );

	// the second part of a jump which went straight up
	if( m_vecJumpTarget != g_vecZero && GetAbsVelocity().z <= 0.0f )
	{
		Vector forward = m_vecJumpTarget - GetAbsOrigin();
		forward.z = 0.0f;
		float speed, time;
		LaunchToHeight( Q_max( 16.0f, GetAbsOrigin().z - m_vecJumpTarget.z ), speed, time );
		SetAbsVelocity( forward / Q_max( 0.1f, time ));
		m_vecJumpTarget = g_vecZero;
	}

	if( m_fSequenceFinished )
	{
		const monster_jump_t &jump = JumpOf( this );
		JumpSequence( GetAbsVelocity().z > 0.0f ? jump.upSequence : jump.downSequence );
		SetYawSpeed();
	}

	if( FBitSet( pev->flags, FL_ONGROUND ) || ( pev->waterlevel > 1 && GetAbsVelocity().Length() < 1.0f ))
	{
		m_vecJumpVelocity = m_vecJumpTarget = g_vecZero;
		TaskComplete();
	}
	else if( m_vecFallPrevOrigin == GetAbsOrigin() && gpGlobals->time >= m_flFallStartTime + 1.0f )
	{
		ALERT( at_aiconsole, "%s: stuck in a jump\n", STRING( pev->classname ));
		DROP_TO_FLOOR( edict( ));
		m_vecJumpVelocity = m_vecJumpTarget = g_vecZero;
		TaskComplete();
	}
	m_vecFallPrevOrigin = GetAbsOrigin();
}
