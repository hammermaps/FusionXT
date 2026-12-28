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

#define SF_SPARK_TOGGLE		BIT( 5 )
#define SF_SPARK_START_ON		BIT( 6 )

class CEnvSpark : public CBaseDelay
{
	DECLARE_CLASS( CEnvSpark, CBaseDelay );
public:
	void Spawn( void );
	void Precache( void );
	void SparkThink( void );
	void SparkUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	virtual int ObjectCaps( void ) { return BaseClass :: ObjectCaps() & ~FCAP_ACROSS_TRANSITION; }
	void KeyValue( KeyValueData *pkvd );
	void MakeSpark( void );

	// with one of these set the effect is drawn by our own client message
	int	m_iStreakCount;		// 0: 8
	int	m_iStreakVelocity;	// 0: 200
	float	m_flSparkDuration;	// 0: 0.1
	float	m_flSparkScaleMin;	// 0: 0.5
	float	m_flSparkScaleMax;	// 0: 1
	float	m_flSparkVolume;	// 0: as the sound script
	int	m_iSparkSilent;
	int	m_iSparkSprite;

	DECLARE_DATADESC();
};