/***
*
*	This product contains software technology licensed from Valve LLC.
*	Use, distribution, and modification of this code is restricted to
*	non-commercial enhancements to products from Valve LLC (Half-Life SDK license).
*
*	Ported from halflife-featureful (dlls/mapconfig.cpp).
*
***/
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "weapons.h"
#include "items.h"
#include "filesystem_utils.h"
#include "map_config.h"
#include "map_config_set.h"

extern int gEvilImpulse101;

static void Equip( CBasePlayer *player, const map_config_t &config )
{
	// no sounds and messages of picked up things
	gEvilImpulse101 = TRUE;

	if( !config.noSuit )
	{
		if( !player->HasWeapon( WEAPON_SUIT ) && config.suitLogon != map_config_t::LOGON_NONE )
			EMIT_SOUND_SUIT( player->edict(), config.suitLogon == map_config_t::LOGON_SHORT ? "!HEV_A0" : "!HEV_AAx" );
		player->AddWeapon( WEAPON_SUIT );
		player->m_bSuitLightRemoved = false;
	}

	if( config.suitLight == map_config_t::LIGHT_NOTHING )
		player->RemoveSuitLight();
	else if( config.suitLight == map_config_t::LIGHT_FLASHLIGHT )
	{
		player->m_bOwnFlashlight = true;
		player->m_bNightVision = false;
	}
	else if( config.suitLight == map_config_t::LIGHT_NIGHT_VISION )
	{
		player->RemoveSuitLight();
		player->m_bNightVision = true;
	}

	for( const auto &item : config.items )
	{
		for( int i = 0; i < item.second; i++ )
			player->GiveNamedItem( STRING( ALLOC_STRING( item.first.c_str( ))));
	}
	gEvilImpulse101 = FALSE;

	for( const auto &ammo : config.ammo )
	{
		const int index = CBasePlayer::GetAmmoIndex( ammo.first.c_str( ));
		if( index < 0 )
		{
			ALERT( at_console, "maps/%s.cfg: there is no ammo \"%s\"\n", STRING( gpGlobals->mapname ), ammo.first.c_str( ));
			continue;
		}
		char *name = const_cast<char *>( CBaseWeaponContext::AmmoInfoArray[index].pszName );
		player->GiveAmmo( ammo.second, name, MaxAmmoCarry( MAKE_STRING( name )));
	}

	for( const auto &item : config.inventory )
		player->GiveInventoryItem( ALLOC_STRING( item.first.c_str( )), item.second );

	if( config.maxHealth > 0 )
	{
		player->SetMaxHealth( config.maxHealth, true );
		player->pev->health = player->pev->max_health;
	}
	if( config.maxArmor >= 0 )
		player->SetMaxArmor( config.maxArmor, true );
	if( config.startArmor > 0 )
		player->pev->armorvalue = config.startArmor;
	if( config.startHealth > 0 )
		player->pev->health = config.startHealth;

	player->m_rgItems[ITEM_ANTIDOTE] = config.antidotes;
	player->m_iRadcans = config.radcans;
	player->m_iAdrenalines = config.adrenalines;
	if( config.longJump )
		player->SetLongJump( true );

	if( !config.playerTemplate.empty( ))
		player->ApplyPlayerTemplate( ALLOC_STRING( config.playerTemplate.c_str( )));
	if( !config.deploy.empty() && player->HasNamedPlayerItem( config.deploy.c_str( )))
		player->SelectItem( config.deploy.c_str( ));
}

static bool ApplyFile( CBasePlayer *player, const char *path )
{
	int length = 0;
	char *file = (char *)LOAD_FILE( path, &length );
	if( !file )
		return false;

	std::vector<std::string> unknown;
	const map_config_t config = ParseMapConfig( std::string_view( file, length ), unknown );
	FREE_FILE( file );
	for( const std::string &name : unknown )
		ALERT( at_console, "%s: unknown name \"%s\"\n", path, name.c_str( ));
	Equip( player, config );
	return true;
}

static bool ApplyMapFile( CBasePlayer *player )
{
	char path[128];
	Q_snprintf( path, sizeof( path ), "maps/%s.cfg", STRING( gpGlobals->mapname ));
	return ApplyFile( player, path );
}

bool MapConfig_ApplyFile( CBasePlayer *player )
{
	return ApplyMapFile( player ) || ApplyFile( player, "coop_loadout.cfg" );
}

void MapConfig_ApplyToPlayer( CBasePlayer *player )
{
	const bool equipped = ApplyMapFile( player );

	// unnamed game_player_settings count for the start, named ones wait for their trigger
	CBaseEntity *entity = NULL;
	while(( entity = UTIL_FindEntityByClassname( entity, "game_player_settings" )) != NULL )
	{
		if( !FStringNull( entity->pev->targetname ))
			continue;
		if( !equipped )
			entity->Use( player, player, USE_TOGGLE, 0 );
		else if( !FStringNull( entity->pev->target ))
			UTIL_FireTargets( STRING( entity->pev->target ), player, entity, USE_TOGGLE, 0 );
	}
}
