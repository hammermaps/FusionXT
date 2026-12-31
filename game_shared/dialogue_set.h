/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include <map>
#include <string>
#include <string_view>
#include <functional>
#include <vector>
#include "config_file.h"

struct dialogue_speaker_t
{
	std::string	name;		// shown above the text, the key without it
	std::string	entity;		// targetname of who speaks, empty: only a voice
	int		color[3] = { 0, 0, 0 };
	bool		hasColor = false;
	bool		radio = false;
	std::string	video;		// movie in media/, shown while the speaker talks
};

struct dialogue_line_t
{
	std::string	speaker;
	std::string	text;
	std::string	sound;
	std::string	target;		// fired when the line starts
	float		duration = 0.0f;	// 0: by the length of the text
	float		pause = 0.4f;	// after the line
};

enum class dialogue_fight_t { Pause, Talk, Stop };

struct dialogue_t
{
	dialogue_fight_t fight = dialogue_fight_t::Pause;
	std::vector<dialogue_line_t> lines;
};

// dialogues.json and maps/<map>_dialogues.json, later files replace entries
class CDialogueSet
{
public:
	void Clear();
	bool Read( std::string_view text, std::string_view fileName, config::ErrorList &errors );
	// another language: only names of speakers and texts of lines, of what Read() knows
	bool ReadTexts( std::string_view text, std::string_view fileName, config::ErrorList &errors );
	const dialogue_t *Find( std::string_view id ) const;
	const dialogue_speaker_t *FindSpeaker( std::string_view id ) const;
	std::vector<std::string> Sounds() const;
	std::vector<std::string> Videos() const;
	// "a.mp4" becomes "a_<language>.mp4" where that one exists
	void LocalizeVideos( const std::string &language, const std::function<bool( const std::string &video )> &exists );

	const std::string &RadioSound() const { return m_radioSound; }
	static float LineTime( const dialogue_line_t &line );

private:
	std::map<std::string, dialogue_speaker_t, config::NoCase> m_speakers;
	std::map<std::string, dialogue_t, config::NoCase> m_dialogues;
	std::string m_radioSound;
};
