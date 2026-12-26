/***
*
*	This product contains software technology licensed from Valve LLC.
*	Use, distribution, and modification of this code is restricted to
*	non-commercial enhancements to products from Valve LLC (Half-Life SDK license).
*
*	Ported from halflife-featureful (dlls/mapconfig.cpp).
*
***/
#include "map_config_set.h"
#include <cctype>
#include <cstdlib>
#include <sstream>

map_config_t ParseMapConfig( std::string_view text, std::vector<std::string> &unknown )
{
	map_config_t config;
	std::istringstream file{ std::string( text ) };
	std::string line;

	while( std::getline( file, line ))
	{
		std::istringstream words( line );
		std::string key, value;
		words >> key >> value;
		if( key.empty() || !std::isalpha( (unsigned char)key[0] ))
			continue;

		const int number = std::atoi( value.c_str( ));
		const int count = number < 1 ? 1 : number;
		const auto begins = [&key]( const char *start ) { return key.rfind( start, 0 ) == 0; };

		if( begins( "weapon_" ) || begins( "ammo_" ))
			config.items.emplace_back( key, count );
		else if( begins( "ammo!" ))
		{
			std::string name = key.substr( 5 );
			// the types with a space in their name are written with "_"
			if( name == "hand_grenade" || name == "Hand_Grenade" )
				name = "Hand Grenade";
			else if( name == "satchel_charge" || name == "Satchel_Charge" )
				name = "Satchel Charge";
			else if( name == "trip_mine" || name == "Trip_Mine" )
				name = "Trip Mine";
			if( !name.empty() && number > 0 )
				config.ammo.emplace_back( name, number );
		}
		else if( begins( "inventory!" ))
		{
			if( key.size() > 10 )
				config.inventory.emplace_back( key.substr( 10 ), count );
		}
		else if( key == "deploy" ) config.deploy = value;
		else if( key == "player_template" ) config.playerTemplate = value;
		else if( key == "starthealth" ) config.startHealth = number;
		else if( key == "startarmor" ) config.startArmor = number;
		else if( key == "maxhealth" ) config.maxHealth = number;
		else if( key == "maxarmor" ) config.maxArmor = number;
		else if( key == "nosuit" ) config.noSuit = true;
		else if( key == "item_longjump" ) config.longJump = true;
		else if( key == "item_antidote" ) config.antidotes = count;
		else if( key == "item_radiation" ) config.radcans = count;
		else if( key == "item_adrenaline" ) config.adrenalines = count;
		else if( key == "suitlogon" )
			config.suitLogon = value == "short" ? map_config_t::LOGON_SHORT : value == "long" ? map_config_t::LOGON_LONG : map_config_t::LOGON_NONE;
		else if( key == "suitlight" )
		{
			if( value == "flashlight" ) config.suitLight = map_config_t::LIGHT_FLASHLIGHT;
			else if( value == "nvg" || value == "nightvision" ) config.suitLight = map_config_t::LIGHT_NIGHT_VISION;
			else if( value == "no" || value == "nothing" ) config.suitLight = map_config_t::LIGHT_NOTHING;
		}
		else if( key != "nomedkit" && !begins( "sv_" ) && !begins( "mp_" ) && !begins( "npc_" ))
			unknown.push_back( key );
	}
	return config;
}
