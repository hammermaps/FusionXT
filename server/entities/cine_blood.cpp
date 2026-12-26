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
// cine_blood: once triggered it bleeds 20 times and marks the floor below.
// Ported from halflife-featureful.

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "decals.h"

class CCineBlood : public CBaseEntity
{
	DECLARE_CLASS( CCineBlood, CBaseEntity );
public:
	void Spawn( void )
	{
		pev->solid = SOLID_NOT;
		pev->health = 20;	// counts the gushes
		SetUse( &CCineBlood::BloodStart );
	}

	void BloodStart( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
	{
		SetThink( &CCineBlood::BloodGush );
		pev->nextthink = gpGlobals->time;
	}

	void BloodGush( void )
	{
		pev->nextthink = gpGlobals->time + 0.1f;

		if( pev->health-- < 0 )
		{
			UTIL_Remove( this );
			return;
		}

		UTIL_MakeVectors( GetAbsAngles( ));

		if( RANDOM_FLOAT( 0.0f, 1.0f ) < 0.7f )
			UTIL_BloodDrips( GetAbsOrigin(), UTIL_RandomBloodVector(), BLOOD_COLOR_RED, 10 );
		else
			UTIL_BloodStream( GetAbsOrigin(), UTIL_RandomBloodVector(), BLOOD_COLOR_RED, RANDOM_LONG( 50, 150 ));

		if( RANDOM_FLOAT( 0.0f, 1.0f ) < 0.75f )
		{
			Vector dir = Vector( 0.0f, 0.0f, -1.0f );
			dir += (RANDOM_FLOAT( -1.0f, 1.0f ) * 0.6f * gpGlobals->v_right) + (RANDOM_FLOAT( -1.0f, 1.0f ) * 0.6f * gpGlobals->v_forward);

			TraceResult tr;
			UTIL_TraceLine( GetAbsOrigin() + Vector( 0.0f, 0.0f, 64.0f ), GetAbsOrigin() + dir * 256.0f, ignore_monsters, edict(), &tr );

			if( tr.flFraction != 1.0f )
				UTIL_BloodDecalTrace( &tr, BLOOD_COLOR_RED );
		}
	}

	DECLARE_DATADESC();
};

BEGIN_DATADESC( CCineBlood )
	DEFINE_FUNCTION( BloodStart ),
	DEFINE_FUNCTION( BloodGush ),
END_DATADESC()

LINK_ENTITY_TO_CLASS( cine_blood, CCineBlood );
