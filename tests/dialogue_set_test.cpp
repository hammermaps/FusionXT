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
		"speakers": { "base": { "name": "Base", "radio": true, "color": [1,2,3], "video": "a.mp4" }, "doc": { "entity": "medic" } },
		"dialogues": { "intro": { "fight": "stop", "lines": [
			{ "speaker": "base", "text": "0123456789012345", "sound": "b.wav" },
			{ "speaker": "doc", "text": "x", "duration": 7, "pause": 1 } ] } }
	})", "a", errors ));
	assert( errors.Messages().empty( ));
	const dialogue_t *intro = set.Find( "INTRO" );
	assert( intro && intro->fight == dialogue_fight_t::Stop && intro->lines.size() == 2 );
	assert( set.FindSpeaker( "base" )->radio && set.FindSpeaker( "base" )->color[2] == 3 );
	assert( set.Videos().size() == 1 && set.Videos()[0] == "a.mp4" );
	set.LocalizeVideos( "french", []( const std::string &name ) { return name == "a_german.mp4"; });
	assert( set.Videos()[0] == "a.mp4" );
	assert( set.FindSpeaker( "doc" )->name == "doc" && set.FindSpeaker( "doc" )->entity == "medic" );
	assert( CDialogueSet::LineTime( intro->lines[0] ) == 3.0f && CDialogueSet::LineTime( intro->lines[1] ) == 7.0f );
	assert( set.Sounds().size() == 2 );
	assert( !set.Read( R"({ "dialogues": { "x": {} } })", "b", errors ));
	assert( set.Find( "intro" ));

	// another language: names and texts only, sounds and times stay
	errors.Clear();
	assert( set.ReadTexts( R"({
		"speakers": { "base": { "name": "Basis" }, "new": { "name": "x" } },
		"dialogues": { "intro": { "lines": [ { "speaker": "base", "text": "eins" }, { "speaker": "doc", "text": "zwei", "duration": 1 } ] },
			"other": { "lines": [] } }
	})", "c", errors ));
	intro = set.Find( "intro" );
	assert( errors.Messages().empty() && !set.FindSpeaker( "new" ) && !set.Find( "other" ));
	assert( set.FindSpeaker( "base" )->name == "Basis" && set.FindSpeaker( "base" )->radio );
	assert( intro->lines[0].text == "eins" && intro->lines[0].sound == "b.wav" && intro->lines[1].duration == 7.0f );
	assert( set.ReadTexts( R"({ "dialogues": { "intro": { "lines": [ { "speaker": "base", "text": "one" } ] } } })", "d", errors ));
	assert( errors.Messages().size() == 1 && set.Find( "intro" )->lines[0].text == "eins" );

	for( int i = 1; i < argc; i++ )
	{
		std::ifstream file( argv[i], std::ios::binary );
		const std::string text(( std::istreambuf_iterator<char>( file )), std::istreambuf_iterator<char>( ));
		errors.Clear();
		assert( set.Read( text, argv[i], errors ) && errors.Messages().empty( ));
	}
	std::puts( "dialogue_set_test: ok" );
}
