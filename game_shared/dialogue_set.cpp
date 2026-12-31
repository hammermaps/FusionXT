/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "dialogue_set.h"
#include <algorithm>

static const char *DIALOGUE_SCHEMA = R"({
	"type": "object",
	"properties": {
		"radio_sound": { "type": "string" },
		"speakers": {
			"type": "object",
			"additionalProperties": {
				"type": "object",
				"properties": {
					"name": { "type": "string", "maxLength": 60 },
					"entity": { "type": "string" },
					"color": { "type": ["array", "string", "integer"], "items": { "type": "integer", "minimum": 0, "maximum": 255 }, "minItems": 3, "maxItems": 3 },
					"radio": { "type": "boolean" },
					"video": { "type": "string", "maxLength": 100 }
				},
				"additionalProperties": false
			}
		},
		"dialogues": {
			"type": "object",
			"additionalProperties": {
				"type": "object",
				"properties": {
					"fight": { "type": "string", "enum": ["pause", "talk", "stop"] },
					"lines": {
						"type": "array",
						"items": {
							"type": "object",
							"properties": {
								"speaker": { "type": "string" },
								"text": { "type": "string", "maxLength": 400 },
								"sound": { "type": "string" },
								"target": { "type": "string" },
								"duration": { "type": "number", "minimum": 0, "maximum": 120 },
								"pause": { "type": "number", "minimum": 0, "maximum": 120 }
							},
							"required": ["speaker", "text"],
							"additionalProperties": false
						}
					}
				},
				"required": ["lines"],
				"additionalProperties": false
			}
		}
	},
	"additionalProperties": false
})";

static void Get( const rapidjson::Value &object, const char *name, std::string &result )
{
	if( object.HasMember( name ))
		result = object[name].GetString();
}

static void Get( const rapidjson::Value &object, const char *name, float &result )
{
	if( object.HasMember( name ))
		result = object[name].GetFloat();
}

void CDialogueSet::Clear()
{
	m_speakers.clear();
	m_dialogues.clear();
	m_radioSound.clear();
}

bool CDialogueSet::Read( std::string_view text, std::string_view fileName, config::ErrorList &errors )
{
	rapidjson::Document document;
	if( !config::ParseJson( document, text, DIALOGUE_SCHEMA, fileName, errors ))
		return false;

	Get( document, "radio_sound", m_radioSound );
	if( document.HasMember( "speakers" ))
	{
		for( const auto &member : document["speakers"].GetObject( ))
		{
			dialogue_speaker_t speaker;
			speaker.name = member.name.GetString();
			Get( member.value, "name", speaker.name );
			Get( member.value, "entity", speaker.entity );
			Get( member.value, "video", speaker.video );
			if( member.value.HasMember( "radio" ))
				speaker.radio = member.value["radio"].GetBool();
			if( member.value.HasMember( "color" ))
			{
				speaker.hasColor = config::ParseColor( member.value["color"], speaker.color );
				if( !speaker.hasColor )
					errors.Add( fileName, 0, std::string( "speaker \"" ) + member.name.GetString() + "\": no color" );
			}
			m_speakers[member.name.GetString()] = std::move( speaker );
		}
	}
	if( document.HasMember( "dialogues" ))
	{
		for( const auto &member : document["dialogues"].GetObject( ))
		{
			dialogue_t dialogue;
			std::string fight;
			Get( member.value, "fight", fight );
			dialogue.fight = fight == "talk" ? dialogue_fight_t::Talk : fight == "stop" ? dialogue_fight_t::Stop : dialogue_fight_t::Pause;
			for( const auto &entry : member.value["lines"].GetArray( ))
			{
				dialogue_line_t line;
				Get( entry, "speaker", line.speaker );
				Get( entry, "text", line.text );
				Get( entry, "sound", line.sound );
				Get( entry, "target", line.target );
				Get( entry, "duration", line.duration );
				Get( entry, "pause", line.pause );
				dialogue.lines.push_back( std::move( line ));
			}
			m_dialogues[member.name.GetString()] = std::move( dialogue );
		}
	}
	return true;
}

bool CDialogueSet::ReadTexts( std::string_view text, std::string_view fileName, config::ErrorList &errors )
{
	CDialogueSet other;
	if( !other.Read( text, fileName, errors ))
		return false;

	for( const auto &speaker : other.m_speakers )
	{
		const auto it = m_speakers.find( speaker.first );
		if( it != m_speakers.end( ))
			it->second.name = speaker.second.name;
	}
	for( const auto &dialogue : other.m_dialogues )
	{
		const auto it = m_dialogues.find( dialogue.first );
		if( it == m_dialogues.end( ))
			continue;
		std::vector<dialogue_line_t> &lines = it->second.lines;
		if( lines.size() != dialogue.second.lines.size( ))
		{
			errors.Add( fileName, 0, "dialogue \"" + dialogue.first + "\": other number of lines" );
			continue;
		}
		for( size_t i = 0; i < lines.size(); i++ )
			lines[i].text = dialogue.second.lines[i].text;
	}
	return true;
}

const dialogue_t *CDialogueSet::Find( std::string_view id ) const
{
	const auto it = m_dialogues.find( id );
	return it != m_dialogues.end() ? &it->second : nullptr;
}

const dialogue_speaker_t *CDialogueSet::FindSpeaker( std::string_view id ) const
{
	const auto it = m_speakers.find( id );
	return it != m_speakers.end() ? &it->second : nullptr;
}

std::vector<std::string> CDialogueSet::Sounds() const
{
	std::vector<std::string> sounds;
	if( !m_radioSound.empty( ))
		sounds.push_back( m_radioSound );
	for( const auto &dialogue : m_dialogues )
	{
		for( const dialogue_line_t &line : dialogue.second.lines )
		{
			if( !line.sound.empty( ))
				sounds.push_back( line.sound );
		}
	}
	return sounds;
}

std::vector<std::string> CDialogueSet::Videos() const
{
	std::vector<std::string> videos;
	for( const auto &speaker : m_speakers )
	{
		if( !speaker.second.video.empty( ))
			videos.push_back( speaker.second.video );
	}
	return videos;
}

void CDialogueSet::LocalizeVideos( const std::string &language, const std::function<bool( const std::string & )> &exists )
{
	for( auto &speaker : m_speakers )
	{
		std::string &video = speaker.second.video;
		const size_t dot = video.rfind( '.' );
		if( language.empty() || dot == std::string::npos )
			continue;
		const std::string own = video.substr( 0, dot ) + "_" + language + video.substr( dot );
		if( exists( own ))
			video = own;
	}
}

float CDialogueSet::LineTime( const dialogue_line_t &line )
{
	if( line.duration > 0.0f )
		return line.duration;
	// letters, not the bytes of UTF-8
	const auto letters = std::count_if( line.text.begin(), line.text.end(), []( char c ) { return ( c & 0xC0 ) != 0x80; });
	return 2.0f + letters / 16.0f;
}
