/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

#include <math.h>

// what the new AI wants a monster to do in a fight, the schedules decide how
enum AIAction : int
{
	AI_ACTION_NONE = 0,	// no fight: the old behaviour
	AI_ACTION_ATTACK,	// the old combat schedules
	AI_ACTION_SEARCH,	// lost the enemy: go where it is presumed and look around
	AI_ACTION_COVER,	// get out of sight, reload, wait
	AI_ACTION_RETREAT,	// get far away
	AI_ACTION_COUNT
};

struct AIContext
{
	float	health;		// 0 - 1 of the maximum
	float	ammo;		// 0 - 1 of the magazine
	float	squad;		// 0 - 1 of the largest size of the squad, 1 without one
	float	sinceDamage;	// seconds
	float	unseen;		// seconds without contact of the squad
	bool	seesEnemy;
	bool	canRetreat;
	bool	support = false;	// medics and engineers: stay back and in cover
	bool	following = false;	// stays with its leader, no searching
};

#define AI_LOSE_TIME		3.0f	// without contact before it starts to search
#define AI_WOUNDED		0.35f
#define AI_KEEP_BONUS		0.1f	// for the running action
#define AI_URGENT_MARGIN	0.3f	// more protection this much better ends the minimum duration

inline const char *AI_ActionName( int action )
{
	static const char *const names[AI_ACTION_COUNT] = { "none", "attack", "search", "cover", "retreat" };
	return ( action >= 0 && action < AI_ACTION_COUNT ) ? names[action] : "?";
}

inline float AI_MinDuration( int action )
{
	switch( action )
	{
	case AI_ACTION_ATTACK: return 1.0f;
	case AI_ACTION_COVER: return 3.0f;
	case AI_ACTION_RETREAT: return 6.0f;
	default: return 0.0f;
	}
}

inline float AI_Score( int action, const AIContext &c )
{
	const bool wounded = c.health < AI_WOUNDED;
	const bool lost = c.unseen > AI_LOSE_TIME;

	if( action == AI_ACTION_SEARCH && ( c.support || c.following ))
		return 0.0f;
	if( c.support && action == AI_ACTION_ATTACK )
		return c.seesEnemy ? 0.35f : 0.3f;
	if( c.support && action == AI_ACTION_COVER && ( c.seesEnemy || c.sinceDamage < 5.0f ))
		return 0.9f - 0.2f * c.health;

	switch( action )
	{
	case AI_ACTION_ATTACK:
		if( c.seesEnemy )
			return 0.55f + 0.25f * c.health * c.ammo;
		return lost ? 0.1f : 0.4f;
	case AI_ACTION_SEARCH:
		if( !lost )
			return 0.0f;
		return wounded ? 0.2f : 0.6f;
	case AI_ACTION_COVER:
	{
		float score = 0.0f;
		if( c.sinceDamage < 2.0f )
			score = 0.4f + 0.5f * ( 1.0f - c.health );
		if( c.ammo < 0.25f && c.seesEnemy && score < 0.85f )
			score = 0.85f;
		if( wounded && !c.seesEnemy && score < 0.65f )
			score = 0.65f;	// stays hidden instead of going after it
		return score;
	}
	case AI_ACTION_RETREAT:
		if( !c.canRetreat || ( !c.seesEnemy && c.sinceDamage > 5.0f ))
			return 0.0f;
		if( wounded )
			return 0.8f + ( AI_WOUNDED - c.health ) + ( 1.0f - c.squad ) * 0.2f;
		// the last one of a squad
		return ( c.squad <= 0.25f && c.health < 0.6f ) ? 0.75f : 0.0f;
	default:
		return 0.0f;
	}
}

// the next action of a fight, "age" is how long the current one runs
inline int AI_Choose( int current, float age, const AIContext &c )
{
	int best = AI_ACTION_ATTACK;
	float bestScore = -1.0f, currentScore = 0.0f;

	for( int action = AI_ACTION_ATTACK; action < AI_ACTION_COUNT; action++ )
	{
		const float score = AI_Score( action, c );
		if( action == current )
			currentScore = score;
		if( score > bestScore )
		{
			best = action;
			bestScore = score;
		}
	}

	if( current == AI_ACTION_NONE || best == current )
		return best;
	if( bestScore <= currentScore + AI_KEEP_BONUS )
		return current;
	// the actions are ordered by protection, never early back to less of it
	const bool urgent = best >= AI_ACTION_COVER && best > current && bestScore > currentScore + AI_URGENT_MARGIN;
	if( age < AI_MinDuration( current ) && !urgent )
		return current;
	return best;
}

#define AI_COVER_SPOTS		16	// rated for one search
#define AI_COVER_TRACES		64	// at most for finding them
#define AI_COVER_SPOTS_BUSY	4	// when the server step has spent much on the AI already
#define AI_STEP_BUSY_MS		0.2f
#define AI_COVER_WAYS		4	// best spots a way is tried to, routes are expensive
#define AI_COVER_TOO_NEAR	192.0f	// to the threat

struct AICoverSpot
{
	float	pathLength;	// way there
	float	maxPath;	// the longest one looked at
	float	threatDistance;
	bool	bodyHidden;	// not only the eyes
	bool	taken;		// another one stands or goes there
	bool	danger;		// a grenade or the like is near
	bool	retreat;	// far from the threat matters more
};

inline float AI_Clamp01( float value )
{
	return value < 0.0f ? 0.0f : value > 1.0f ? 1.0f : value;
}

inline float AI_ScoreCover( const AICoverSpot &spot )
{
	float score = spot.bodyHidden ? 0.3f : 0.0f;
	score += 0.4f * ( 1.0f - AI_Clamp01( spot.maxPath > 0.0f ? spot.pathLength / spot.maxPath : 1.0f ));
	score += ( spot.retreat ? 0.6f : 0.2f ) * AI_Clamp01(( spot.threatDistance - AI_COVER_TOO_NEAR ) / 800.0f );
	if( spot.threatDistance < AI_COVER_TOO_NEAR )
		score -= 0.4f;
	if( spot.taken )
		score -= 0.6f;
	if( spot.danger )
		score -= 1.0f;
	return score;
}

// what a soldier does for its squad while it attacks
enum AIRole : int
{
	AI_ROLE_ATTACK = 0,	// the old combat schedules
	AI_ROLE_SUPPRESS,	// keeps the enemy busy from where it is
	AI_ROLE_FLANK,		// gets to its side
	AI_ROLE_RESERVE,	// stays back
	AI_ROLE_COUNT
};

#define AI_MAX_SQUAD		8
#define AI_MAX_FLANKERS		2

inline const char *AI_RoleName( int role )
{
	static const char *const names[AI_ROLE_COUNT] = { "attack", "suppress", "flank", "reserve" };
	return ( role >= 0 && role < AI_ROLE_COUNT ) ? names[role] : "?";
}

struct AIMember
{
	float	distance;	// to the presumed enemy
	float	health;		// 0 - 1
	bool	support = false;	// always holds back
};

// the nearest healthy one attacks, the next one suppresses, up to two flank, the rest and the hurt hold back
inline void AI_AssignRoles( const AIMember *members, int count, int *roles )
{
	if( count > AI_MAX_SQUAD )
		count = AI_MAX_SQUAD;

	bool done[AI_MAX_SQUAD] = {};
	int healthy = 0;
	for( int i = 0; i < count; i++ )
	{
		if(( members[i].health < AI_WOUNDED || members[i].support ) && count > 1 )
		{
			roles[i] = AI_ROLE_RESERVE;
			done[i] = true;
		}
		else healthy++;
	}

	// a flanker only when two others stay in front
	int flankers = healthy - 2;
	if( flankers > AI_MAX_FLANKERS )
		flankers = AI_MAX_FLANKERS;

	for( int place = 0; place < healthy; place++ )
	{
		int nearest = -1;
		for( int i = 0; i < count; i++ )
		{
			if( !done[i] && ( nearest < 0 || members[i].distance < members[nearest].distance ))
				nearest = i;
		}
		done[nearest] = true;

		if( place == 0 )
			roles[nearest] = AI_ROLE_ATTACK;
		else if( place == 1 )
			roles[nearest] = AI_ROLE_SUPPRESS;
		else if( place < 2 + flankers )
			roles[nearest] = AI_ROLE_FLANK;
		else roles[nearest] = AI_ROLE_RESERVE;
	}
}

// a grenade at where the enemy is presumed, shortly after losing it
#define AI_GRENADE_AFTER	1.5f	// seconds without contact
#define AI_GRENADE_UNTIL	6.0f	// later the place is too uncertain
#define AI_GRENADE_PAUSE	10.0f	// for the whole squad
#define AI_FRIEND_BLAST		0.25f	// share of the damage of a grenade of the own side
#define AI_GRENADE_FLIGHT	5.5f	// until it has gone off, nobody goes there before
#define AI_GRENADE_KEEP_AWAY	320.0f
#define AI_GRENADE_NEAR		256.0f	// to the thrower and to friends
#define AI_GRENADE_FAR		1024.0f	// thrown by hand, the launcher shoots twice as far

inline bool AI_WantsGrenade( int action, float unseen, float distance, bool launcher )
{
	return action != AI_ACTION_RETREAT && unseen >= AI_GRENADE_AFTER && unseen <= AI_GRENADE_UNTIL
		&& distance > AI_GRENADE_NEAR && distance <= AI_GRENADE_FAR * ( launcher ? 2.0f : 1.0f );
}

#define AI_FRIEND_WIDTH		24.0f	// half a soldier and a bit
#define AI_FRIEND_BEHIND	96.0f	// bullets go on behind the target

// would a shot from a to b with the spread (sine of the half cone) hit someone at p, seen from above
inline bool AI_InLineOfFire( float ax, float ay, float bx, float by, float px, float py, float spread )
{
	const float dx = bx - ax, dy = by - ay;
	const float length = sqrtf( dx * dx + dy * dy );
	if( length < 1.0f )
		return false;
	const float along = (( px - ax ) * dx + ( py - ay ) * dy ) / length;
	if( along <= 0.0f || along > length + AI_FRIEND_BEHIND )
		return false;
	return fabsf(( px - ax ) * dy - ( py - ay ) * dx ) / length < AI_FRIEND_WIDTH + along * spread;
}

#define AI_TRAP_MARGIN		24.0f	// half a soldier and a bit
#define AI_CHOKE_REACH		192.0f	// to the walls of a passage or door
#define AI_CHOKE_WIDTH		256.0f	// widest one for a tripmine
#define AI_TRAP_SPACING		256.0f
#define AI_MINE_BEHIND		48.0f	// from the layer towards the enemy, he must not stand in the beam
#define AI_SATCHEL_RANGE	200.0f	// enemy to charge
#define AI_SATCHEL_SAFE		320.0f	// friends to charge
#define AI_SATCHEL_ORPHANED	5.0f	// seconds until the charge of a dead one is gone

inline float AI_DistanceToLine( float ax, float ay, float bx, float by, float px, float py )
{
	const float dx = bx - ax, dy = by - ay;
	const float square = dx * dx + dy * dy;
	const float t = square > 0.0f ? AI_Clamp01((( px - ax ) * dx + ( py - ay ) * dy ) / square ) : 0.0f;
	const float x = ax + dx * t - px, y = ay + dy * t - py;
	return sqrtf( x * x + y * y );
}

// would the move from a to b run into the beam from c to d, seen from above
inline bool AI_CrossesBeam( float ax, float ay, float bx, float by, float cx, float cy, float dx, float dy )
{
	const auto side = []( float px, float py, float qx, float qy, float rx, float ry )
	{ return ( qx - px ) * ( ry - py ) - ( qy - py ) * ( rx - px ); };

	if( side( ax, ay, bx, by, cx, cy ) * side( ax, ay, bx, by, dx, dy ) < 0.0f
		&& side( cx, cy, dx, dy, ax, ay ) * side( cx, cy, dx, dy, bx, by ) < 0.0f )
		return true;

	// ends near it and nearer than it began, leaving is allowed
	const float end = AI_DistanceToLine( cx, cy, dx, dy, bx, by );
	return end < AI_TRAP_MARGIN && end < AI_DistanceToLine( cx, cy, dx, dy, ax, ay );
}

// followers around the player
#define AI_FOLLOW_DISTANCE	112.0f	// of their places
#define AI_FOLLOW_TOO_NEAR	80.0f	// to the player
#define AI_FOLLOW_CROWDED	56.0f	// to another follower
#define AI_FOLLOW_REACH		384.0f	// farther away they still catch up
#define AI_NARROW		160.0f	// a door or passage which a follower shall not block
#define AI_FOLLOW_PLACES	7

// the angle of the place relative to the view of the player: behind, then to both sides
inline float AI_FollowAngle( int place )
{
	static const float angles[AI_FOLLOW_PLACES] = { 180.0f, 135.0f, -135.0f, 90.0f, -90.0f, 160.0f, -160.0f };
	return angles[place % AI_FOLLOW_PLACES];
}

// followers walk the trail of the player
#define AI_TRAIL_SIZE		256		// points, about 12000 units of way
#define AI_TRAIL_SPACING	48.0f
#define AI_TRAIL_DUCKED		1
#define AI_TRAIL_LEAP		2		// the way to this point went through the air
#define AI_TEAM_SIZE		5		// followers with "ai_extensions" in the world

// speed of a jump over "distance" which ends "rise" higher, "over" above the higher end
inline void AI_Ballistic( float distance, float rise, float over, float gravity, float &forward, float &up )
{
	const float apex = ( rise > 0.0f ? rise : 0.0f ) + over;
	up = sqrtf( 2.0f * gravity * apex );
	const float time = up / gravity + sqrtf( 2.0f * ( apex - rise ) / gravity );
	forward = distance / time;
}
