// Copyright (C) 2026 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// g++ -std=c++17 -fsanitize=address,undefined tests/map_config_set_test.cpp game_shared/map_config_set.cpp -o map_config_set_test && ./map_config_set_test [cfg files]
#include "../game_shared/map_config_set.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>

int main( int argc, char **argv )
{
	std::vector<std::string> unknown;
	const map_config_t config = ParseMapConfig( "/// comment\r\n\r\n  weapon_crowbar\r\nammo_9mmclip 3\r\nammo!hand_grenade 6\r\nammo!9mm 0\r\n"
		"inventory!key 2\r\nstartarmor 20\r\nsuitlogon short\r\nsuitlight nvg\r\nitem_longjump\r\nsv_gravity 100\r\nwrong 1\r\n", unknown );
	assert( config.items.size() == 2 && config.items[0].first == "weapon_crowbar" && config.items[0].second == 1 && config.items[1].second == 3 );
	assert( config.ammo.size() == 1 && config.ammo[0].first == "Hand Grenade" && config.ammo[0].second == 6 );
	assert( config.inventory.size() == 1 && config.inventory[0].second == 2 );
	assert( config.startArmor == 20 && config.maxArmor == -1 && config.longJump && !config.noSuit );
	assert( config.suitLogon == map_config_t::LOGON_SHORT && config.suitLight == map_config_t::LIGHT_NIGHT_VISION );
	assert( unknown.size() == 1 && unknown[0] == "wrong" );

	for( int i = 1; i < argc; i++ )
	{
		std::ifstream file( argv[i] );
		const std::string text(( std::istreambuf_iterator<char>( file )), std::istreambuf_iterator<char>( ));
		unknown.clear();
		ParseMapConfig( text, unknown );
		for( const std::string &name : unknown )
			std::cout << argv[i] << ": unknown " << name << "\n";
	}
	std::cout << "ok\n";
	return 0;
}
