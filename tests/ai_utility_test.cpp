/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

// g++ -std=c++17 -fsanitize=address -Igame_shared tests/ai_utility_test.cpp -o ai_utility_test && ./ai_utility_test
#include <cassert>
#include <cstdio>
#include <initializer_list>

#include "ai_utility.h"
#include "pose_borrow.h"

static AIContext Fresh()
{
	return { 1.0f, 1.0f, 1.0f, 100.0f, 0.0f, true, true };
}

int main()
{
	AIContext c = Fresh();
	assert( AI_Choose( AI_ACTION_NONE, 0.0f, c ) == AI_ACTION_ATTACK );

	// out of sight: waits first, then searches
	c.seesEnemy = false;
	c.unseen = 1.0f;
	assert( AI_Choose( AI_ACTION_ATTACK, 5.0f, c ) == AI_ACTION_ATTACK );
	c.unseen = 4.0f;
	assert( AI_Choose( AI_ACTION_ATTACK, 5.0f, c ) == AI_ACTION_SEARCH );

	// hit while healthy it keeps attacking, hit while hurt it takes cover
	c = Fresh();
	c.sinceDamage = 0.0f;
	assert( AI_Choose( AI_ACTION_ATTACK, 5.0f, c ) == AI_ACTION_ATTACK );
	c.health = 0.5f;
	assert( AI_Choose( AI_ACTION_ATTACK, 5.0f, c ) == AI_ACTION_ATTACK || AI_Score( AI_ACTION_COVER, c ) > 0.6f );
	c.ammo = 0.1f;
	assert( AI_Choose( AI_ACTION_ATTACK, 5.0f, c ) == AI_ACTION_COVER );

	// the cover lasts, even when the reason is gone
	c = Fresh();
	assert( AI_Choose( AI_ACTION_COVER, 1.0f, c ) == AI_ACTION_COVER );
	assert( AI_Choose( AI_ACTION_COVER, 4.0f, c ) == AI_ACTION_ATTACK );

	// badly wounded: retreats at once, but not when it has to hold its place
	c = Fresh();
	c.health = 0.2f;
	c.sinceDamage = 0.0f;
	assert( AI_Choose( AI_ACTION_ATTACK, 0.0f, c ) == AI_ACTION_RETREAT );
	c.canRetreat = false;
	assert( AI_Choose( AI_ACTION_ATTACK, 5.0f, c ) != AI_ACTION_RETREAT );

	// wounded and out of sight it stays hidden instead of searching
	c = Fresh();
	c.health = 0.2f;
	c.seesEnemy = false;
	c.unseen = 10.0f;
	assert( AI_Choose( AI_ACTION_RETREAT, 7.0f, c ) == AI_ACTION_COVER );

	// hidden but with a fresh contact, a wounded one does not go after the enemy
	c.unseen = 0.5f;
	c.sinceDamage = 8.0f;
	assert( AI_Choose( AI_ACTION_RETREAT, 7.0f, c ) == AI_ACTION_COVER );

	// a retreat is not cut short, even when its reason is gone for a moment
	c.sinceDamage = 100.0f;
	assert( AI_Choose( AI_ACTION_RETREAT, 1.0f, c ) == AI_ACTION_RETREAT );

	// cover: near and hidden beats far, but not a taken or dangerous one
	AICoverSpot nearSpot = { 100.0f, 784.0f, 600.0f, true, false, false, false };
	AICoverSpot farSpot = nearSpot;
	farSpot.pathLength = 700.0f;
	assert( AI_ScoreCover( nearSpot ) > AI_ScoreCover( farSpot ));
	AICoverSpot taken = nearSpot;
	taken.taken = true;
	assert( AI_ScoreCover( taken ) < AI_ScoreCover( farSpot ));
	AICoverSpot grenade = nearSpot;
	grenade.danger = true;
	assert( AI_ScoreCover( grenade ) < AI_ScoreCover( taken ));
	// a retreat prefers the distance
	farSpot.threatDistance = 1200.0f;
	farSpot.retreat = nearSpot.retreat = true;
	nearSpot.threatDistance = 250.0f;
	farSpot.pathLength = 500.0f;
	assert( AI_ScoreCover( farSpot ) > AI_ScoreCover( nearSpot ));

	// roles of a squad of five: one in front, one suppresses, two flank, the hurt one holds back
	const AIMember members[5] = { { 500.0f, 1.0f }, { 200.0f, 1.0f }, { 300.0f, 0.2f }, { 400.0f, 1.0f }, { 900.0f, 1.0f } };
	int roles[5];
	AI_AssignRoles( members, 5, roles );
	assert( roles[1] == AI_ROLE_ATTACK && roles[3] == AI_ROLE_SUPPRESS && roles[2] == AI_ROLE_RESERVE );
	assert( roles[0] == AI_ROLE_FLANK && roles[4] == AI_ROLE_FLANK );
	// never more than two flankers, none for a pair
	const AIMember many[8] = { { 1, 1 }, { 2, 1 }, { 3, 1 }, { 4, 1 }, { 5, 1 }, { 6, 1 }, { 7, 1 }, { 8, 1 } };
	int all[8], flankers = 0;
	AI_AssignRoles( many, 8, all );
	for( int role : all )
		flankers += role == AI_ROLE_FLANK;
	assert( flankers == AI_MAX_FLANKERS );
	int pair[2];
	AI_AssignRoles( many, 2, pair );
	assert( pair[0] == AI_ROLE_ATTACK && pair[1] == AI_ROLE_SUPPRESS );

	// grenades only shortly after the loss, not too near and not while retreating
	assert( AI_WantsGrenade( AI_ACTION_ATTACK, 2.0f, 500.0f, false ));
	assert( !AI_WantsGrenade( AI_ACTION_ATTACK, 0.0f, 500.0f, false ));
	assert( !AI_WantsGrenade( AI_ACTION_SEARCH, 12.0f, 500.0f, false ));
	assert( !AI_WantsGrenade( AI_ACTION_ATTACK, 2.0f, 100.0f, false ));
	assert( !AI_WantsGrenade( AI_ACTION_RETREAT, 2.0f, 500.0f, false ));
	assert( !AI_WantsGrenade( AI_ACTION_COVER, 2.0f, 1500.0f, false ) && AI_WantsGrenade( AI_ACTION_COVER, 2.0f, 1500.0f, true ));

	// line of fire: in front, beside, behind the shooter, far behind the target, spread grows
	assert( AI_InLineOfFire( 0, 0, 500, 0, 200, 0, 0.09f ));
	assert( !AI_InLineOfFire( 0, 0, 500, 0, 200, 80, 0.09f ));
	assert( !AI_InLineOfFire( 0, 0, 500, 0, -50, 0, 0.09f ));
	assert( AI_InLineOfFire( 0, 0, 500, 0, 560, 0, 0.09f ) && !AI_InLineOfFire( 0, 0, 500, 0, 700, 0, 0.09f ));
	assert( !AI_InLineOfFire( 0, 0, 500, 0, 100, 50, 0.09f ) && AI_InLineOfFire( 0, 0, 500, 0, 400, 50, 0.09f ));

	// tripmine beam from 0,0 to 128,0: crossing and approaching are blocked, leaving and passing by are not
	assert( AI_CrossesBeam( 64, -100, 64, 100, 0, 0, 128, 0 ));
	assert( AI_CrossesBeam( 64, -100, 64, -10, 0, 0, 128, 0 ));
	assert( !AI_CrossesBeam( 64, -10, 64, -100, 0, 0, 128, 0 ));
	assert( !AI_CrossesBeam( 200, -100, 200, 100, 0, 0, 128, 0 ));
	assert( !AI_CrossesBeam( 0, -100, 128, -100, 0, 0, 128, 0 ));

	// places of followers are behind and beside, never in front
	for( int i = 0; i < 16; i++ )
		assert( AI_FollowAngle( i ) >= 90.0f || AI_FollowAngle( i ) <= -90.0f );

	// a jump reaches its target: flat, up and down
	for( float rise : { 0.0f, 40.0f, -128.0f } )
	{
		float forward, up;
		AI_Ballistic( 200.0f, rise, 56.0f, 800.0f, forward, up );
		const float time = 200.0f / forward;
		assert( fabsf( up * time - 400.0f * time * time - rise ) < 0.5f );
	}

	// medics and engineers hide from a seen enemy and never lead the attack
	{
		AIContext support;
		support.health = support.ammo = support.squad = 1.0f;
		support.sinceDamage = 1000.0f;
		support.unseen = 0.0f;
		support.seesEnemy = true;
		support.canRetreat = true;
		support.support = true;
		assert( AI_Choose( AI_ACTION_NONE, 0.0f, support ) == AI_ACTION_COVER );
		support.seesEnemy = false;
		support.unseen = 10.0f;
		assert( AI_Choose( AI_ACTION_NONE, 0.0f, support ) != AI_ACTION_SEARCH );
		support.support = false;
		assert( AI_Choose( AI_ACTION_NONE, 0.0f, support ) == AI_ACTION_SEARCH );
		support.following = true;
		assert( AI_Choose( AI_ACTION_NONE, 0.0f, support ) != AI_ACTION_SEARCH );

		const AIMember squad[] = { { 100.0f, 1.0f, true }, { 500.0f, 1.0f }, { 600.0f, 1.0f }, { 200.0f, 1.0f, true } };
		int roles[4];
		AI_AssignRoles( squad, 4, roles );
		assert( roles[0] == AI_ROLE_RESERVE && roles[3] == AI_ROLE_RESERVE );
		assert( roles[1] == AI_ROLE_ATTACK && roles[2] == AI_ROLE_SUPPRESS );
	}

	// the bones of the other skeletons
	{
		char name[32];
		Borrow_BoneName( "Bip02 L Calf", name, sizeof( name ));
		assert( !strcmp( name, "bip01 l leg1" ) && Borrow_IsLegBone( name ));
		Borrow_BoneName( "Bip01 R Thigh", name, sizeof( name ));
		assert( !strcmp( name, "bip01 r leg" ));
		Borrow_BoneName( "Bip01 Spine", name, sizeof( name ));
		assert( !Borrow_IsLegBone( name ));
	}

	std::puts( "ai_utility_test: ok" );
	return 0;
}
