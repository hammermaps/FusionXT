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

#define SF_REMOVE_ON_FIRE	0x0001
#define SF_KILL_CENTER		0x0002
#define SF_WARPBALL_NOSHAKE	0x0004
#define SF_WARPBALL_DYNLIGHT	0x0008
#define SF_WARPBALL_NOSOUND	0x0010

class CEnvWarpBall : public CBaseEntity
{
	DECLARE_CLASS( CEnvWarpBall, CBaseEntity );
public:
	void Precache( void );
	void Spawn( void ) { Precache(); }
	void Think( void );
	void KeyValue( KeyValueData *pkvd );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	virtual int ObjectCaps( void ) { return BaseClass :: ObjectCaps() & ~FCAP_ACROSS_TRANSITION; }

	void PlayAt( const Vector &origin, CBaseEntity *pSource );

	DECLARE_DATADESC();

	Vector vecOrigin;

private:
	// 0 or an empty string: the usual value of the effect
	float		m_flAmplitude, m_flFrequency, m_flDuration, m_flVolume;
	float		m_flAiSoundDuration, m_flAmt2, m_flScale2, m_flFramerate2;
	int		m_iBeamCount, m_iAiSound;
	Vector		m_vecBeamColor, m_vecColor2;
	string_t		m_iszModel2;
};
