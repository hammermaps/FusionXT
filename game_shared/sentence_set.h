/*
sentence_set.h - reads sound/sentences.json
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "config_file.h"
#include <rapidjson/document.h>
#include <string>
#include <vector>

// { "sentences": { "<NAME>": "folder/word word(p90)", ... } }
//
// The number of a sentence is its place in the file, the server sends it to the client
// which reads the same file (engine/client/sound/s_vox.c). Names which end in numbers
// and follow each other are a group.
struct sentence_set_t
{
	struct group_t
	{
		std::string	name;	// without the number
		int		count;
	};

	std::vector<std::string>	names;
	std::vector<group_t>	groups;
};

inline bool ReadSentences( std::string_view text, std::string_view fileName, sentence_set_t &out, config::ErrorList &errors )
{
	static const char *schema = R"({
		"type": "object",
		"properties": { "sentences": { "type": "object", "additionalProperties": { "type": "string" } } },
		"required": [ "sentences" ]
	})";

	rapidjson::Document document;
	if( !config::ParseJson( document, text, schema, fileName, errors ))
		return false;

	std::string group;
	for( const auto &sentence : document["sentences"].GetObject( ))
	{
		const std::string name = sentence.name.GetString();
		out.names.push_back( name );

		const size_t last = name.find_last_not_of( "0123456789" );
		if( last == std::string::npos || last + 1 == name.size( ))
			continue; // no number, no group

		const std::string root = name.substr( 0, last + 1 );
		if( root != group )
		{
			group = root;
			out.groups.push_back( { root, 1 } );
		}
		else out.groups.back().count++;
	}
	return true;
}
