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

#pragma once

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "client.h"
#include "player.h"
#include "func_door.h"

#define SF_GLOBAL_SET		BIT( 0 )	// set global state to initial state on spawn
#define SF_GLOBAL_ACT_AS_MASTER	BIT( 2 )	// entities can name it as master, on while the state is on
#define GLOBAL_MODE_MODIFY_VALUE	4	// on adds one, off takes one, set sets the number
#define GLOBAL_MODE_OBEY_USE_TYPE	5	// on, off or toggle as the caller says

class CEnvGlobal : public CBaseDelay
{
	DECLARE_CLASS( CEnvGlobal, CBaseDelay );
public:
	void Spawn( void );
	void KeyValue( KeyValueData *pkvd );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	virtual int ObjectCaps( void ) { return BaseClass :: ObjectCaps() & ~FCAP_ACROSS_TRANSITION; }
	STATE GetState( void ) override	// as a master: on while the state is on
	{
		if( !FBitSet( pev->spawnflags, SF_GLOBAL_ACT_AS_MASTER ))
			return BaseClass::GetState();
		return gGlobalState.EntityGetState( m_globalstate ) == GLOBAL_ON ? STATE_ON : STATE_OFF;
	}

	DECLARE_DATADESC();
	
	int	m_triggermode;
	int	m_initialstate;
	int	m_initialvalue;
	bool	CalcRatio( CBaseEntity *locus, float *result ) override;
	string_t	m_globalstate;
};