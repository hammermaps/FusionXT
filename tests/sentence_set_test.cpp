// g++ -std=c++17 -Igame_shared -Ibuild/vcpkg_installed/x64-linux/include tests/sentence_set_test.cpp game_shared/config_file.cpp -o sentence_set_test && ./sentence_set_test
#include "sentence_set.h"
#include <cassert>
#include <cstdio>

int main()
{
	sentence_set_t set;
	config::ErrorList errors;
	assert( ReadSentences( "// comment\n{ \"sentences\": { \"HG_GREN0\": \"hgrunt/grenade\", \"HG_GREN1\": \"a b(p90)\", \"SCI_X\": \"c\", \"BA_OK5\": \"d\" } }", "a", set, errors ));
	assert( set.names.size() == 4 && set.names[2] == "SCI_X" );
	assert( set.groups.size() == 2 );
	assert( set.groups[0].name == "HG_GREN" && set.groups[0].count == 2 );
	assert( set.groups[1].name == "BA_OK" && set.groups[1].count == 1 );

	// more than the old limits of 4096 sentences and 64 per group
	std::string big = "{ \"sentences\": {";
	for( int i = 0; i < 6000; i++ )
		big += ( i ? "," : "" ) + std::string( "\"BIG" ) + std::to_string( i ) + "\": \"x\"";
	sentence_set_t many;
	assert( ReadSentences( big + "}}", "b", many, errors ));
	assert( many.names.size() == 6000 && many.groups.size() == 1 && many.groups[0].count == 6000 );

	sentence_set_t wrong;
	assert( !ReadSentences( "{ \"sentences\": { \"A0\": 1 } }", "c", wrong, errors ));
	assert( !errors.Messages().empty( ));
	std::puts( "sentence_set_test: OK" );
}
