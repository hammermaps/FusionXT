// g++ -std=c++17 -fsanitize=address,undefined -Ibuild/vcpkg_installed/x64-linux/include tests/caption_file_test.cpp client/caption_file.cpp game_shared/config_file.cpp -o caption_file_test && ./caption_file_test [captions.json]
#include "../client/caption_file.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>

int main( int argc, char **argv )
{
	config::ErrorList errors;
	CCaptionFile file;

	file.Read( R"({ "profiles": { "sc": [ 1, 2, 3 ] }, // comment
		"captions": { "SC_ONE": { "speaker": "sc", "text": "Hallo." }, "SC_TWO": { "speaker": "sc", "text": "x", "duration": 12, "delay": 3 } } })", "test", errors );
	assert( errors.Empty() && file.Count() == 2 );
	assert( file.Find( "sc_one" )->text == "Hallo." && file.Find( "SC_ONE" )->color.b == 3 );
	assert( file.Find( "SC_TWO" )->duration == 12.0f && file.Find( "SC_TWO" )->delay == 3.0f );

	// a translation replaces texts and uses the profiles read before
	file.Read( R"({ "captions": { "sc_one": { "speaker": "sc", "text": "Hello." } } })", "test", errors );
	assert( errors.Empty() && file.Count() == 2 && file.Find( "SC_ONE" )->text == "Hello." );

	for( const char *text : { "{", R"({ "profiles": { "SC": [ 1, 2, 3 ] } })", R"({ "profiles": { "sc": [ 1, 2, 300 ] } })",
		R"({ "captions": { "A": { "text": "x" } } })", R"({ "captions": { "A": { "speaker": "zz", "text": "x" } } })" } )
	{
		config::ErrorList failed;
		file.Read( text, "test", failed );
		assert( failed.Messages().size() == 1 );
	}
	assert( file.Count() == 2 );
	file.Clear();
	assert( file.Count() == 0 );

	for( int i = 1; i < argc; i++ )
	{
		std::ifstream input( argv[i], std::ios::binary );
		file.Read( std::string(( std::istreambuf_iterator<char>( input )), std::istreambuf_iterator<char>( )), argv[i], errors );
	}
	for( const std::string &message : errors.Messages( ))
		std::cerr << message << "\n";
	assert( errors.Empty( ));
	std::cout << "caption_file_test: ok, " << file.Count() << " captions\n";
	return 0;
}
