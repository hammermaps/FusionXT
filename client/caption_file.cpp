/*
caption_file.cpp - subtitles of sentences and sounds, sound/captions.json
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "caption_file.h"
#include <cctype>

static const char *CAPTION_SCHEMA = R"({
	"type": "object",
	"properties": {
		"profiles": {
			"type": "object",
			"patternProperties": {
				"^[a-z][a-z]$": { "type": "array", "items": { "type": "integer", "minimum": 0, "maximum": 255 }, "minItems": 3, "maxItems": 3 }
			},
			"additionalProperties": false
		},
		"captions": {
			"type": "object",
			"additionalProperties": {
				"type": "object",
				"properties": {
					"speaker": { "type": "string", "minLength": 2, "maxLength": 2 },
					"text": { "type": "string" },
					"duration": { "type": "number", "minimum": 0, "maximum": 60 },
					"delay": { "type": "number", "minimum": 0, "maximum": 60 }
				},
				"required": [ "speaker", "text" ],
				"additionalProperties": false
			}
		}
	},
	"additionalProperties": false
})";

static std::string ToLower( std::string_view text )
{
	std::string result( text );
	for( char &c : result )
		c = (char)tolower( (unsigned char)c );
	return result;
}

void CCaptionFile::Clear()
{
	m_profiles.clear();
	m_captions.clear();
}

void CCaptionFile::Read( std::string_view text, std::string_view fileName, config::ErrorList &errors )
{
	rapidjson::Document document;

	if( !config::ParseJson( document, text, CAPTION_SCHEMA, fileName, errors ))
		return;

	if( document.HasMember( "profiles" ))
	{
		for( const auto &profile : document["profiles"].GetObject( ))
			m_profiles[profile.name.GetString()] = { profile.value[0].GetInt(), profile.value[1].GetInt(), profile.value[2].GetInt() };
	}

	if( !document.HasMember( "captions" ))
		return;

	for( const auto &entry : document["captions"].GetObject( ))
	{
		const std::string name = entry.name.GetString();
		const auto &value = entry.value;
		const auto profile = m_profiles.find( value["speaker"].GetString( ));

		if( profile == m_profiles.end( ))
		{
			errors.Add( fileName, 0, "\"" + name + "\": there is no profile \"" + value["speaker"].GetString() + "\"" );
			continue;
		}

		caption_t caption;
		caption.color = profile->second;
		caption.text = value["text"].GetString();
		if( value.HasMember( "duration" ))
			caption.duration = value["duration"].GetFloat();
		if( value.HasMember( "delay" ))
			caption.delay = value["delay"].GetFloat();
		m_captions[ToLower( name )] = std::move( caption );
	}
}

const caption_t *CCaptionFile::Find( std::string_view name ) const
{
	const auto entry = m_captions.find( ToLower( name ));
	return entry != m_captions.end() ? &entry->second : nullptr;
}
