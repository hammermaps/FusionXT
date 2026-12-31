/*
player_template.cpp - gives the player another template of templates/player.json
Copyright (C) 2026 PrimeXT contributors
Derived from halflife-featureful, Half Life 1 SDK license (LICENSES/Half-Life-1-SDK.txt):
Half Life 1 SDK Copyright(c) Valve Corp. Free distribution only.
SPDX-License-Identifier: LicenseRef-Half-Life-1-SDK
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "player_templates.h"
#include "coop.h"

class CPlayerTemplateSwitch : public CPointEntity
{
	DECLARE_CLASS( CPlayerTemplateSwitch, CPointEntity );
public:
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
	{
		CBasePlayer *players[COOP_MAX_PLAYERS];
		const int count = Coop_TargetPlayers( pActivator, players );
		if( !count )
			return;
		const char *name = FStringNull( pev->netname ) ? "default" : STRING( pev->netname );
		if( !PlayerTemplates_Exists( name ))
			ALERT( at_error, "player_template: no \"%s\" in templates/player.json\n", name );
		for( int i = 0; i < count; i++ )
			players[i]->ApplyPlayerTemplate( pev->netname );
	}

	STATE GetState( void ) { return GetState( nullptr ); }

	// as a master: does the player have this template?
	STATE GetState( CBaseEntity *pActivator )
	{
		CBaseEntity *target = pActivator && pActivator->IsPlayer() ? pActivator : UTIL_PlayerByIndex( 1 );
		if( !target )
			return STATE_OFF;
		const string_t current = static_cast<CBasePlayer *>( target )->m_iszPlayerTemplate;
		return Q_stricmp( FStringNull( current ) ? "default" : STRING( current ),
			FStringNull( pev->netname ) ? "default" : STRING( pev->netname )) ? STATE_OFF : STATE_ON;
	}
};

LINK_ENTITY_TO_CLASS( player_template, CPlayerTemplateSwitch );
