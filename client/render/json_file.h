/*
json_file.h - loads a JSON data file for the renderer
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "config_file.h"
#include <rapidjson/document.h>

// false: the file is missing (silently) or does not fit the schema (reported)
inline bool R_LoadJsonFile( const char *name, const char *schema, rapidjson::Document &document )
{
	int length = 0;
	char *file = (char *)gEngfuncs.COM_LoadFile( (char *)name, 5, &length );
	if( !file )
		return false;

	config::ErrorList errors;
	const bool good = config::ParseJson( document, std::string_view( file, length ), schema, name, errors );
	gEngfuncs.COM_FreeFile( file );
	for( const std::string &message : errors.Messages( ))
		ALERT( at_error, "%s\n", message.c_str( ));
	return good;
}
