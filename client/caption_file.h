/*
caption_file.h - subtitles of sentences and sounds, sound/captions.json
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include "../game_shared/config_file.h"
#include <string>
#include <string_view>
#include <unordered_map>

struct caption_color_t
{
	int r = 255, g = 255, b = 255;
};

struct caption_t
{
	std::string		text;	// UTF-8
	caption_color_t	color;
	float			duration = 0.0f;	// seconds
	float			delay = 0.0f;
};

class CCaptionFile
{
public:
	void Clear();
	// { "profiles": { "sc": [r, g, b] }, "captions": { "NAME": { "speaker": "sc", "text": "...", "duration": 5, "delay": 1 } } }
	// adds to what has been read, a caption with the same name is replaced
	void Read( std::string_view text, std::string_view fileName, config::ErrorList &errors );
	const caption_t *Find( std::string_view name ) const;	// ignores the case
	size_t Count() const { return m_captions.size(); }

private:
	std::unordered_map<std::string, caption_color_t> m_profiles;
	std::unordered_map<std::string, caption_t> m_captions;
};
