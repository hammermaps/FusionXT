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
***/

#include "trigger_teleport.h"

LINK_ENTITY_TO_CLASS( trigger_teleport, CTriggerTeleport );
LINK_ENTITY_TO_CLASS( info_teleport_destination, CPointEntity );

void CTriggerTeleport :: Spawn( void )
{
	InitTrigger();
	if( m_bStartInactive )
		SetUse( &CTriggerTeleport::ToggleUse );
	else SetTouch( &CBaseTrigger::TeleportTouch );
}

BEGIN_DATADESC( CTriggerTeleport )
	DEFINE_FIELD( m_bStartInactive, FIELD_BOOLEAN ),
	DEFINE_FUNCTION( ToggleUse ),
END_DATADESC()

void CTriggerTeleport::KeyValue( KeyValueData *pkvd )
{
	if( FStrEq( pkvd->szKeyName, "teleport_start_inactive" ))
	{
		m_bStartInactive = Q_atoi( pkvd->szValue ) != 0;
		pkvd->fHandled = TRUE;
	}
	else BaseClass::KeyValue( pkvd );
}

// only of a teleport that starts inactive
void CTriggerTeleport::ToggleUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	const BOOL active = m_pfnTouch != NULL;
	if( !ShouldToggle( useType, active ))
		return;

	if( active )
		SetTouch( NULL );
	else SetTouch( &CBaseTrigger::TeleportTouch );
}
