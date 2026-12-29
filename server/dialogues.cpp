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

static void ReadDialogues( const std::string &path, config::ErrorList &errors )
{
	std::vector<uint8_t> data;
	if( fs::FileExists( path.c_str( )) && fs::LoadFileToBuffer( path.c_str(), data ))
		g_dialogues.Read( std::string_view( reinterpret_cast<const char *>( data.data( )), data.size( )), path, errors );
}

void Dialogues_Load( void )
{
	config::ErrorList errors;
	g_dialogues.Clear();
	ReadDialogues( "dialogues.json", errors );
	ReadDialogues( std::string( "maps/" ) + STRING( gpGlobals->mapname ) + "_dialogues.json", errors );
	for( const std::string &message : errors.Messages( ))
		ALERT( at_error, "%s\n", message.c_str( ));

	for( const std::string &sound : g_dialogues.Sounds( ))
		PRECACHE_SOUND( STRING( ALLOC_STRING( sound.c_str( ))));
}

const CDialogueSet &Dialogues( void )
{
	return g_dialogues;
}
