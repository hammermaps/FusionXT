/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
// monster_alien_priest of Half-Life: Decay: a controller with white hand balls and shots and a green head ball,
// which ends in a small warpball. Skill values are those of the controller. Ported from Half-Life: Decay.

#include "controller.h"
#include "controller_head_ball.h"
#include "controller_energy_ball.h"
#include "env_warpball.h"
#include "entity_sounds.h"

static const visual_default_t VISUAL_HAND_BALL = visual_default_t( "Priest.HandBall" ).Model( "sprites/flare6.spr" )
	.RenderMode( kRenderTransAdd ).Color( 255, 255, 255 ).Alpha( 255 ).Scale( 0.4f );
static const visual_default_t VISUAL_HEAD_BALL = visual_default_t( "Priest.HeadBall" ).Model( "sprites/flare6.spr" )
	.RenderMode( kRenderTransAdd ).Color( 128, 255, 128 ).Alpha( 255 ).Scale( 0.5f );
static const visual_default_t VISUAL_ZAP_BALL = visual_default_t( "Priest.ZapBall" ).Model( "sprites/flare6.spr" )
	.RenderMode( kRenderTransAdd ).Color( 255, 255, 255 ).Alpha( 255 ).Scale( 0.5f );

static const sound_script_default_t SOUND_HEAD_IMPACT = { "Priest.HeadImpact", CHAN_STATIC,
	{ "debris/beamstart9.wav" }, { 140, 160 }, 0.5f };
static const sound_script_default_t SOUND_ZAP_HIT = { "Priest.ZapHit", CHAN_STATIC,
	{ "debris/beamstart9.wav" }, { 90, 99 }, 0.3f };

class CPriest : public CController
{
	DECLARE_CLASS( CPriest, CController );
protected:
	const char *HeadBallClass( void ) const override { return "priest_head_ball"; }
	const char *EnergyBallClass( void ) const override { return "priest_energy_ball"; }
	const visual_default_t &HandBallVisual( void ) const override { return VISUAL_HAND_BALL; }
};

LINK_ENTITY_TO_CLASS( monster_alien_priest, CPriest );

class CPriestHeadBall : public CControllerHeadBall
{
	DECLARE_CLASS( CPriestHeadBall, CControllerHeadBall );
protected:
	const visual_default_t &BallVisual( void ) const override { return VISUAL_HEAD_BALL; }

	void Precache( void ) override
	{
		BaseClass::Precache();
		PrecacheSoundScript( SOUND_HEAD_IMPACT );
		UTIL_PrecacheOther( "env_warpball" );
	}

	void ImpactEffect( const Vector &spot ) override
	{
		CBaseEntity *pEntity = CBaseEntity::Create( "env_warpball", spot, g_vecZero, NULL );
		if( pEntity )
		{
			// small and without the noise and the shaking of a teleport
			CEnvWarpBall *pWarp = static_cast<CEnvWarpBall *>( pEntity );
			pWarp->pev->spawnflags = SF_REMOVE_ON_FIRE | SF_WARPBALL_NOSHAKE | SF_WARPBALL_NOSOUND;
			pWarp->pev->scale = 0.5f;
			pWarp->pev->button = 96;	// reach of its beams
			pWarp->PlayAt( spot, pWarp );
		}
		EmitAmbientSoundScript( spot, "Priest.HeadImpact" );
	}
};

LINK_ENTITY_TO_CLASS( priest_head_ball, CPriestHeadBall );

class CPriestZapBall : public CControllerZapBall
{
	DECLARE_CLASS( CPriestZapBall, CControllerZapBall );
protected:
	const visual_default_t &BallVisual( void ) const override { return VISUAL_ZAP_BALL; }

	void Precache( void ) override
	{
		BaseClass::Precache();
		PrecacheSoundScript( SOUND_ZAP_HIT );
	}

	void HitSound( const Vector &spot ) override
	{
		EmitAmbientSoundScript( spot, "Priest.ZapHit" );
	}
};

LINK_ENTITY_TO_CLASS( priest_energy_ball, CPriestZapBall );
