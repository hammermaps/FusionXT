/*
footprint_set_test.cpp - reading of scripts/footprints.json
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later

g++ -std=c++17 -fsanitize=address -Igame_shared -Ibuild/vcpkg_installed/x64-linux/include tests/footprint_set_test.cpp game_shared/footprint_set.cpp game_shared/config_file.cpp -o footprint_set_test && ./footprint_set_test
(from the root of the repository; the include path is the one of rapidjson)
*/
#include "footprint_set.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>

int main()
{
	std::ifstream file( "game_dir/scripts/footprints.json" );
	std::stringstream text;
	text << file.rdbuf();

	footprints::FootprintSet set;
	config::ErrorList errors;
	assert( set.Load( text.str(), "footprints.json", errors ));
	assert( errors.Empty( ));

	const footprints::Foot *zombie = set.Find( "models/Zombie.mdl" );
	assert( zombie && zombie->shape == footprints::SHAPE_BOOT && zombie->stride == 36.0f );
	assert( set.Find( "models/houndeye.mdl" )->shape == footprints::SHAPE_PAW );
	assert( set.Find( "models\\garg.mdl" )->size > 3.0f );
	assert( !set.Find( "models/leech.mdl" ));
	assert( !set.Find( "" ));

	// "none" leaves nothing, and a broken file keeps what was read before
	assert( set.Load( R"({ "zombie": { "shape": "none" }, "barney": {} })", "a.json", errors ));
	assert( !set.Find( "zombie" ));
	assert( set.Find( "barney" )->spread == 5.0f );
	assert( !set.Load( R"({ "barney": { "shape": "hoof" } })", "b.json", errors ));
	assert( !errors.Empty( ));
	assert( set.Find( "barney" ));

	std::puts( "footprint_set: ok" );
	return 0;
}
