/*
 * The command "sky": looks of the sky by name, from scripts/sky_presets.json.
 *
 * A preset is made of the four entities of the sky, so it decides over those of the map
 * (the newest one which is on wins) and "sky map" brings the sky of the map back.
 * Copyright (C) 2026 PrimeXT contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "sky_presets.h"
#include "config_file.h"
#include "filesystem_utils.h"
#include "safe_string.h"

static const char *PRESET_FILE = "scripts/sky_presets.json";
static const char *PRESET_ENTITY = "sky_preset";	// targetname of what the command has made

struct sky_part_t
{
	const char	*section;
	const char	*classname;
	// keys which turn the effect off, where the preset says nothing about it
	const char	*off[5][2];
};

static const sky_part_t g_skyParts[] =
{
	{ "clouds", "env_clouds", { { "coverage", "0" } } },
	{ "night", "env_nightsky", { { "stars", "0" }, { "milkyway", "0" }, { "meteors", "0" }, { "moon", "0" } } },
	{ "aurora", "env_aurora", { { "strength", "0" } } },
	{ "weather", "env_skyweather", { } },
};

static void SetKey( CBaseEntity *pEntity, const char *key, const char *value )
{
	char keyName[64], keyValue[256];
	Str_Copy( keyName, key );
	Str_Copy( keyValue, value );

	KeyValueData data = {};
	data.szClassName = (char *)pEntity->GetClassname();
	data.szKeyName = keyName;
	data.szValue = keyValue;
	DispatchKeyValue( pEntity->edict(), &data );
}

// takes away what the command has made before and restores the sky picture it has replaced
static void RemovePreset( void )
{
	CBaseEntity *pEntity = NULL;
	while(( pEntity = UTIL_FindEntityByTargetname( pEntity, PRESET_ENTITY )) != NULL )
	{
		if( FBitSet( pEntity->pev->flags, FL_KILLME ))
			continue;

		if( !FStringNull( pEntity->pev->netname ))
		{
			CVAR_SET_STRING( "sv_skyname", STRING( pEntity->pev->netname ));
			pEntity->pev->netname = iStringNull;
		}
		UTIL_Remove( pEntity );
	}
}

static void MakePart( const sky_part_t &part, const rapidjson::Value &preset, float fadeTime, string_t oldSky )
{
	CBaseEntity *pEntity = CreateEntityByName( part.classname );
	if( !pEntity )
		return;

	const auto section = preset.FindMember( part.section );
	if( section != preset.MemberEnd() && section->value.IsObject( ))
	{
		for( const auto &key : section->value.GetObject( ))
		{
			if( key.value.IsString( ))
				SetKey( pEntity, key.name.GetString(), key.value.GetString( ));
			else if( key.value.IsNumber( ))
				SetKey( pEntity, key.name.GetString(), UTIL_VarArgs( "%g", key.value.GetDouble( )));
		}
	}
	else
	{
		for( const auto &off : part.off )
		{
			if( off[0] )
				SetKey( pEntity, off[0], off[1] );
		}
	}

	SetKey( pEntity, "fadetime", UTIL_VarArgs( "%g", fadeTime ));
	pEntity->pev->targetname = MAKE_STRING( PRESET_ENTITY );
	DispatchSpawn( pEntity->edict( ));
	pEntity->pev->netname = oldSky;
	pEntity->Use( NULL, NULL, USE_ON, 0.0f );
}

static void Cmd_Sky_f( void )
{
	std::vector<uint8_t> data;
	if( !fs::FileExists( PRESET_FILE ) || !fs::LoadFileToBuffer( PRESET_FILE, data ))
	{
		ALERT( at_console, "sky: %s is missing\n", PRESET_FILE );
		return;
	}

	rapidjson::Document document;
	config::ErrorList errors;
	const std::string_view text( reinterpret_cast<const char *>( data.data( )), data.size( ));
	if( !config::ParseJson( document, text, nullptr, PRESET_FILE, errors ) || !document.IsObject( ))
	{
		for( const std::string &message : errors.Messages( ))
			ALERT( at_console, "%s\n", message.c_str( ));
		return;
	}

	const char *name = CMD_ARGC() > 1 ? CMD_ARGV( 1 ) : "";
	const float fadeTime = CMD_ARGC() > 2 ? Q_max( Q_atof( CMD_ARGV( 2 )), 0.0f ) : 3.0f;

	if( !Q_stricmp( name, "map" ))
	{
		RemovePreset();
		ALERT( at_console, "sky: the sky of the map\n" );
		return;
	}

	const auto preset = document.FindMember( name );
	if( preset == document.MemberEnd() || !preset->value.IsObject( ))
	{
		std::string list = "map";
		for( const auto &entry : document.GetObject( ))
			list += std::string( ", " ) + entry.name.GetString();
		ALERT( at_console, "sky <name> [fade seconds]\nnames: %s\n", list.c_str( ));
		return;
	}

	RemovePreset();

	string_t oldSky = iStringNull;
	const auto picture = preset->value.FindMember( "sky" );
	if( picture != preset->value.MemberEnd() && picture->value.IsString( ))
	{
		oldSky = ALLOC_STRING( CVAR_GET_STRING( "sv_skyname" ));
		CVAR_SET_STRING( "sv_skyname", picture->value.GetString( ));
	}

	for( const sky_part_t &part : g_skyParts )
		MakePart( part, preset->value, fadeTime, oldSky );
	ALERT( at_console, "sky: %s\n", name );
}

void SkyPresets_Init( void )
{
	g_engfuncs.pfnAddServerCommand( "sky", Cmd_Sky_f );
}
