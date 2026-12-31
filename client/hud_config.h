/*
hud_config.h - texts and settings of the journal, message boxes and inventory of the HUD
Copyright (C) 2026 PrimeXT contributors
Derived from halflife-featureful, Half Life 1 SDK license (LICENSES/Half-Life-1-SDK.txt):
Half Life 1 SDK Copyright(c) Valve Corp. Free distribution only.
SPDX-License-Identifier: LicenseRef-Half-Life-1-SDK
*/

#pragma once
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "config_file.h"

struct hud_color_t
{
	int	rgb[3];
};

// messages.<language>.json: names and their texts, in the file itself or in another one
class CMessageTexts
{
public:
	using ReadFile = std::function<bool( const std::string &path, std::string &text )>;

	void Clear() { m_texts.clear(); }
	bool Read( std::string_view text, std::string_view fileName, config::ErrorList &errors, const ReadFile &readFile );
	const std::string *Find( std::string_view name ) const;

private:
	std::map<std::string, std::string, config::NoCase> m_texts;
};

struct journal_section_t
{
	std::string	name;
	std::string	header;
	std::string	notification;	// the name of the key is put between the two parts
	std::string	notificationRight;
	std::string	sound;
	bool		showInventory = false;
	bool		alwaysShow = false;
};

// journal.json
struct journal_config_t
{
	bool Read( std::string_view text, std::string_view fileName, config::ErrorList &errors );

	std::vector<journal_section_t> sections;
	// parts of the screen, the padding is a part of the window
	float	width = 0.7f, height = 0.7f;
	float	paddingX = 0.05f, paddingY = 0.05f;
	float	notificationX = 1.0f / 18, notificationY = 0.2f;
	std::optional<hud_color_t> textColor, notificationColor, frameColor;	// default: the one of the HUD
	hud_color_t	background = {{ 0, 0, 0 }};
	int		backgroundAlpha = 160, frameAlpha = 255;
	bool	backgroundAdditive = false, frameAdditive = false;
};

// objectives.json, everything is optional
struct objectives_config_t
{
	bool Read( std::string_view text, std::string_view fileName, config::ErrorList &errors );

	std::string	header = "OBJECTIVES";	// name of a text or the text
	float		x = 0.02f, y = 0.35f;	// parts of the screen
	std::optional<hud_color_t> color, doneColor, failedColor;
	float		doneTime = 6.0f;	// a finished one stays this long
	std::string	soundNew, soundDone;
	bool		distance = true;
	bool		marker = true;
	float		metersPerUnit = 0.0254f;
	float		width = 0.26f;	// of the panel, part of the screen
	std::optional<hud_color_t> textColor, backgroundColor;
	int		backgroundAlpha = 185;	// 0: no panel
	bool		banner = true;	// announces changes in the middle of the screen
	float		bannerTime = 4.0f;
	std::string	bannerNew = "NEW OBJECTIVE", bannerDone = "OBJECTIVE COMPLETE", bannerFailed = "OBJECTIVE FAILED";
};

// team_orders.json, everything is optional
struct team_order_entry_t
{
	int		order;	// team_order_t
	std::string	label;
};

struct team_orders_config_t
{
	team_orders_config_t();
	bool Read( std::string_view text, std::string_view fileName, config::ErrorList &errors );

	std::vector<team_order_entry_t> orders;	// clockwise from the top
	std::string	ghostModel;	// empty: like the soldier
	std::string	sound;
};

enum class inventory_place_t { TopLeft, TopRight, Bottom, Hide };

struct inventory_look_t
{
	std::string	sprite;	// name in sprites/hud.txt
	std::optional<hud_color_t> color;
	int			alpha = 0;	// 0: the one of the file
	inventory_place_t place = inventory_place_t::TopLeft;
	bool		showInHistory = true;
	bool		showInJournal = true;
	bool		showCountWhenOne = false;
	// the inventory of the story HUD
	std::string	title;		// empty: made from the name of the item
	std::string	description;
	bool		showInInventory = true;
};

// sprites/hud_inventory.json
class CInventoryLooks
{
public:
	CInventoryLooks() { Clear(); }
	void Clear();
	bool Read( std::string_view text, std::string_view fileName, config::ErrorList &errors );
	const inventory_look_t *Find( std::string_view item ) const;
	int SpriteAlpha() const { return m_spriteAlpha; }
	int TextAlpha() const { return m_textAlpha; }

private:
	std::map<std::string, inventory_look_t, config::NoCase> m_looks;
	int	m_spriteAlpha, m_textAlpha;
};
