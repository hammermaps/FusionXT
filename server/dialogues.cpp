/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "dialogues.h"
#include "filesystem_utils.h"

static CDialogueSet g_dialogues;

static bool ReadFile( const std::string &path, std::vector<uint8_t> &data )
{
	return fs::FileExists( path.c_str( )) && fs::LoadFileToBuffer( path.c_str(), data );
}

static std::string_view Text( const std::vector<uint8_t> &data )
{
	return std::string_view( reinterpret_cast<const char *>( data.data( )), data.size( ));
}

// of the texts and movies
static std::string Language( void )
{
	const char *language = CVAR_GET_STRING( "ui_language" );
	return *language ? language : "english";
}

// "<name>.json" and the texts of "<name>_<ui_language>.json", the first may be of the language of the speech
static void ReadDialogues( const std::string &name, config::ErrorList &errors )
{
	std::vector<uint8_t> data;
	if( ReadFile( name + ".json", data ))
		g_dialogues.Read( Text( data ), name + ".json", errors );

	const std::string texts = name + "_" + Language() + ".json";
	if( ReadFile( texts, data ))
		g_dialogues.ReadTexts( Text( data ), texts, errors );
}

void Dialogues_Load( void )
{
	config::ErrorList errors;
	g_dialogues.Clear();
	ReadDialogues( "dialogues", errors );
	ReadDialogues( std::string( "maps/" ) + STRING( gpGlobals->mapname ) + "_dialogues", errors );
	g_dialogues.LocalizeVideos( Language(), []( const std::string &video ) {
		return fs::FileExists(( "media/" + video ).c_str( ));
	});
	for( const std::string &message : errors.Messages( ))
		ALERT( at_error, "%s\n", message.c_str( ));

	for( const std::string &sound : g_dialogues.Sounds( ))
		PRECACHE_SOUND( STRING( ALLOC_STRING( sound.c_str( ))));
	for( const std::string &video : g_dialogues.Videos( ))
		UTIL_PrecacheMovie( ALLOC_STRING( video.c_str( )), TRUE );
}

const CDialogueSet &Dialogues( void )
{
	return g_dialogues;
}
