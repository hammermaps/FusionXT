/*
dialogue_set_test.cpp - regression test of the reader for dialogues.json
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

/*
g++ -std=c++17 -fsanitize=address -Igame_shared -Ibuild/vcpkg_installed/x64-linux/include tests/dialogue_set_test.cpp \
	game_shared/dialogue_set.cpp game_shared/config_file.cpp -o dialogue_set_test
./dialogue_set_test [more files to read without errors]
*/

#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include "dialogue_set.h"

int main( int argc, char **argv )
{
	CDialogueSet set;
	config::ErrorList errors;
	assert( set.Read( R"({
		"radio_sound": "a.wav",
		"speakers": { "base": { "name": "Base", "radio": true, "color": [1,2,3] }, "doc": { "entity": "medic" } },
		"dialogues": { "intro": { "fight": "stop", "lines": [
			{ "speaker": "base", "text": "0123456789012345", "sound": "b.wav" },
			{ "speaker": "doc", "text": "x", "duration": 7, "pause": 1 } ] } }
	})", "a", errors ));
	assert( errors.Messages().empty( ));
	const dialogue_t *intro = set.Find( "INTRO" );
	assert( intro && intro->fight == dialogue_fight_t::Stop && intro->lines.size() == 2 );
	assert( set.FindSpeaker( "base" )->radio && set.FindSpeaker( "base" )->color[2] == 3 );
	assert( set.FindSpeaker( "doc" )->name == "doc" && set.FindSpeaker( "doc" )->entity == "medic" );
	assert( CDialogueSet::LineTime( intro->lines[0] ) == 3.0f && CDialogueSet::LineTime( intro->lines[1] ) == 7.0f );
	assert( set.Sounds().size() == 2 );
	assert( !set.Read( R"({ "dialogues": { "x": {} } })", "b", errors ));
	assert( set.Find( "intro" ));

	for( int i = 1; i < argc; i++ )
	{
		std::ifstream file( argv[i], std::ios::binary );
		const std::string text(( std::istreambuf_iterator<char>( file )), std::istreambuf_iterator<char>( ));
		errors.Clear();
		assert( set.Read( text, argv[i], errors ) && errors.Messages().empty( ));
	}
	std::puts( "dialogue_set_test: ok" );
}
