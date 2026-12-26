/*
player_templates.cpp - templates of the player (templates/player.json)
Copyright (C) 2026 PrimeXT contributors
Derived from halflife-featureful, Half Life 1 SDK license (LICENSES/Half-Life-1-SDK.txt):
Half Life 1 SDK Copyright(c) Valve Corp. Free distribution only.
SPDX-License-Identifier: LicenseRef-Half-Life-1-SDK
*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "player_templates.h"
#include "filesystem_utils.h"
#include <map>

static const char *FILE_NAME = "templates/player.json";

static const char *SCHEMA = R"({
	"type": "object",
	"additionalProperties": {
		"type": "object",
		"additionalProperties": false,
		"properties": {
			"ent_template": { "type": "string" },
			"maxspeed": { "type": "number", "minimum": 0 },
			"suit_sentences": { "type": "boolean" },
			"nosuit_allow_healthcharger": { "type": "boolean" },
			"play_hev_dead": { "enum": [ "always", "suit", "never" ] },
			"allowed_items": { "type": "array", "items": { "type": "string" } },
			"prohibited_items": { "type": "array", "items": { "type": "string" } }
		}
	}
})";

static std::map<std::string, player_template_t, config::NoCase> g_playerTemplates;

void PlayerTemplates_Load( void )
{
	g_playerTemplates.clear();

	std::vector<uint8_t> data;
	if( !fs::FileExists( FILE_NAME ) || !fs::LoadFileToBuffer( FILE_NAME, data ))
		return;

	config::ErrorList errors;
	rapidjson::Document document;
	const std::string_view text( reinterpret_cast<const char *>( data.data( )), data.size( ));
	if( config::ParseJson( document, text, SCHEMA, FILE_NAME, errors ))
	{
		for( const auto &member : document.GetObject( ))
		{
			const rapidjson::Value &value = member.value;
			player_template_t result;

			if( value.HasMember( "ent_template" ))
				result.entTemplate = value["ent_template"].GetString();
			if( value.HasMember( "maxspeed" ))
				result.maxSpeed = value["maxspeed"].GetFloat();
			if( value.HasMember( "suit_sentences" ))
				result.suitSentences = value["suit_sentences"].GetBool();
			if( value.HasMember( "nosuit_allow_healthcharger" ))
				result.nosuitHealthCharger = value["nosuit_allow_healthcharger"].GetBool();
			if( value.HasMember( "play_hev_dead" ))
			{
				const char *when = value["play_hev_dead"].GetString();
				result.hevDead = FStrEq( when, "always" ) ? player_template_t::HEV_DEAD_ALWAYS :
					FStrEq( when, "suit" ) ? player_template_t::HEV_DEAD_SUIT : player_template_t::HEV_DEAD_NEVER;
			}
			if( value.HasMember( "allowed_items" ))
				for( const auto &item : value["allowed_items"].GetArray( ))
					result.allowed.insert( item.GetString());
			if( value.HasMember( "prohibited_items" ))
				for( const auto &item : value["prohibited_items"].GetArray( ))
					result.prohibited.insert( item.GetString());

			g_playerTemplates[*member.name.GetString() ? member.name.GetString() : "default"] = std::move( result );
		}
	}

	for( const std::string &message : errors.Messages( ))
		ALERT( at_error, "%s\n", message.c_str( ));
}

bool PlayerTemplates_Exists( const char *name )
{
	return g_playerTemplates.count( std::string_view( name )) != 0;
}

const player_template_t *PlayerTemplate( const CBasePlayer *player )
{
	const char *name = FStringNull( player->m_iszPlayerTemplate ) ? "default" : STRING( player->m_iszPlayerTemplate );
	auto it = g_playerTemplates.find( std::string_view( name ));
	if( it == g_playerTemplates.end( ))
		it = g_playerTemplates.find( std::string_view( "default" ));
	return it != g_playerTemplates.end() ? &it->second : nullptr;
}

bool PlayerTemplates_AllowsItem( const CBasePlayer *player, const char *classname )
{
	const player_template_t *source = PlayerTemplate( player );
	if( !source )
		return true;
	if( !source->allowed.empty( ))
		return source->allowed.count( std::string_view( classname )) != 0;
	return source->prohibited.count( std::string_view( classname )) == 0;
}
