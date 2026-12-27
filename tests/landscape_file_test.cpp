// g++ -std=c++17 -fsanitize=address,undefined -Ibuild/vcpkg_installed/x64-linux/include tests/landscape_file_test.cpp game_shared/config_file.cpp -o landscape_file_test && ./landscape_file_test
#include "../game_shared/landscape_file.h"
#include <cassert>
#include <iostream>

int main()
{
	config::ErrorList errors;
	std::vector<landscape_desc_t> list;
	assert( ReadLandscapes( R"(// comment
		{ "landscapes": {
			"desert": { "indexMap": "maps/a.tga", "diffuseMap": "maps/b", "layers": [ "textures/sand", "", "textures/rock" ], "tessSize": 64, "texScale": 2 },
			"empty": {}
		} })", "test", list, errors ));
	assert( errors.Messages().empty() && list.size() == 2 );
	assert( list[0].name == "desert" && list[0].indexMap == "maps/a.tga" && list[0].diffuseMap == "maps/b" );
	assert( list[0].layers.size() == 3 && list[0].layers[1].empty() && list[0].tessSize == 64 && list[0].texScale == 2.0f );
	assert( list[1].layers.empty() && !list[1].tessSize && list[1].texScale == 0.0f );

	list.clear();
	assert( !ReadLandscapes( R"({ "landscapes": { "a": { "layer0": "x" } } })", "test", list, errors ));
	assert( list.empty() && !errors.Messages().empty( ));
	std::cout << "landscape_file_test: ok\n";
	return 0;
}
