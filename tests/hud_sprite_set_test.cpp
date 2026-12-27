// g++ -std=c++17 -fsanitize=address,undefined -Ibuild/vcpkg_installed/x64-linux/include tests/hud_sprite_set_test.cpp game_shared/hud_sprite_set.cpp game_shared/config_file.cpp -o hud_sprite_set_test && ./hud_sprite_set_test [json files]
#include "../game_shared/hud_sprite_set.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>

int main( int argc, char **argv )
{
	config::ErrorList errors;
	std::vector<HudSpriteEntry> list;

	assert( ReadHudSprites( "// comment\n{ \"640\": { \"crosshair\": [ \"crosshairs\", 1, 2, 3, 4 ] }, \"320\": { \"weapon\": [ \"a\", 0, 0, 8, 8 ] } }", "test", list, errors ));
	assert( errors.Empty() && list.size() == 2 );
	assert( list[0].name == "crosshair" && list[0].sprite == "crosshairs" && list[0].res == 640 && list[0].y == 2 && list[0].height == 4 );
	assert( list[1].res == 320 );

	list.clear();
	assert( !ReadHudSprites( "{ \"640\": { \"a\": [ \"b\", 1, 2, 3 ] } }", "test", list, errors ));
	assert( !ReadHudSprites( "{ \"big\": {} }", "test", list, errors ));
	assert( !ReadHudSprites( "{", "test", list, errors ));
	assert( list.empty() && errors.Messages().size() == 3 );

	for( int i = 1; i < argc; i++ )
	{
		std::ifstream file( argv[i], std::ios::binary );
		const std::string text(( std::istreambuf_iterator<char>( file )), std::istreambuf_iterator<char>( ));
		config::ErrorList fileErrors;
		list.clear();
		const bool ok = ReadHudSprites( text, argv[i], list, fileErrors );
		for( const std::string &message : fileErrors.Messages( ))
			std::cout << message << "\n";
		std::cout << argv[i] << ": " << list.size() << " sprites\n";
		assert( ok && !list.empty( ));
	}
	std::cout << "hud_sprite_set_test: ok\n";
	return 0;
}
