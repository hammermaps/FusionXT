/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
/*===== generic grenade.cpp ========================================================*/

#pragma once

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "nodes.h"
#include "decals.h"

//===================grenade

// Grenades flagged with this will be triggered when the owner calls detonateSatchelCharges
#define SF_DETONATE		0x0001

// Contact Grenade / Timed grenade / Satchel Charge
class CGrenade : public CBaseMonster
{
	DECLARE_CLASS( CGrenade, CBaseMonster );
public:
	void Spawn( void );

	typedef enum { SATCHEL_DETONATE = 0, SATCHEL_RELEASE } SATCHELCODE;

	static CGrenade *ShootTimed( entvars_t *pevOwner, Vector vecStart, Vector vecVelocity, float time );
	static CGrenade *ShootContact( entvars_t *pevOwner, Vector vecStart, Vector vecVelocity );
	static CGrenade *ShootSatchelCharge( entvars_t *pevOwner, Vector vecStart, Vector vecVelocity );
	static void UseSatchelCharges( entvars_t *pevOwner, SATCHELCODE code );

	void Explode( Vector vecSrc, Vector vecAim );
	void Smoke( void );

	void BounceTouch( CBaseEntity *pOther );
	void SlideTouch( CBaseEntity *pOther );
	void ExplodeTouch( CBaseEntity *pOther );
	void DangerSoundThink( void );
	void PreDetonate( void );
	void Detonate( void );
	void DetonateUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void TumbleThink( void );
	void WobbleThink( void );

	// a PhysX ball which flies like the engine's toss, but bounces and rolls
	bool BecomeBody( void );
	void LeaveBody( void );
	void BodyHitsMonsters( void );
	void BrakeOnGround( float keep );
	// the ball of a thrown grenade or spore, radius 0: the body is something else
	virtual float BallRadius( void ) const { return 3.0f; }
	virtual float BallRestitution( void ) const { return 0.175f; }
	virtual void BodyTouch( CBaseEntity *pOther ) { BounceTouch( pOther ); }	// a traced hit of a monster
	virtual int Restore( CRestore &restore );

	DECLARE_DATADESC();

	virtual void BounceSound( void );
	virtual int BloodColor( void ) { return DONT_BLEED; }
	virtual void Killed( entvars_t *pevAttacker, int iGib );
	virtual BOOL IsProjectile( void ) { return TRUE; }
	virtual void Explode( TraceResult *pTrace, int bitsDamageType );

	bool m_bBody;
	Vector m_vecLastOrigin;	// monsters are traced from here
	int m_iTrapSide;		// class of the monster which laid it as a trap, else 0
	Vector m_vecTrapEnd;	// where the beam of a tripmine ends
	EHANDLE m_hTrapLayer;	// the only one who sets off its charge
	float m_flTrapGone;		// the layer of the charge is dead
	// how hard a body has hit something since the last call: false for rolling and resting,
	// else the loudness of BounceSound is set and the material which was hit is heard
	bool Impact( void );
	Vector m_vecFlight;		// velocity of the body before the hit
	float m_flBounceVolume;	// 0: as the script says
	BOOL m_fRegisteredSound;// whether or not this grenade has issued its DANGER sound to the world sound list yet.
};