/*
hud_notes.cpp - hints about keys, message boxes and the journal

Entities send the names of texts, the texts are in messages.<language>.json or titles.txt.
Copyright (C) 2026 PrimeXT contributors
Derived from halflife-featureful, Half Life 1 SDK license (LICENSES/Half-Life-1-SDK.txt):
Half Life 1 SDK Copyright(c) Valve Corp. Free distribution only.
SPDX-License-Identifier: LicenseRef-Half-Life-1-SDK
*/

#include "hud.h"
#include "utils.h"
#include "parsemsg.h"
#include "keydefs.h"
#include "hud_notes.h"
#include "hud_config.h"
#include "hud_text.h"
#include "hud_panel.h"
#include "html_text.h"
#include "inventory_hud.h"
#include "objective_hud.h"
#include "inspect_hud.h"
#include "coop_hud.h"
#include "story_hud.h"
#include "keypad_hud.h"
#include "note_hud.h"
#include "dialogue_hud.h"
#include "team_hud.h"
#include "team_orders_hud.h"
#include "wound_hud.h"
#include <algorithm>
#include <cctype>
#include <map>

static constexpr float HINT_TIME = 5.0f;
static constexpr float NOTIFICATION_TIME = 4.0f;
static constexpr int WHEEL_LINES = 3;
static constexpr int MOTD_BOX = -1;	// no entity

struct hint_t
{
	std::string	key;
	std::string	text;
	float		time;
};

struct message_box_t
{
	int			id;	// of the entity
	std::string	text;
	int			firstLine;
	std::vector<html::Line> lines;
	int			screenWidth;	// the lines were made for this width
	bool		formatted;	// and with this value of cl_html_text
};

static cvar_t *cl_html_text;

struct journal_page_t
{
	const journal_section_t *section;
	std::string	record;	// name of the text
	std::string	text;
	std::vector<std::string> lines;
	int			screenWidth;
};

struct notification_t
{
	std::string	text;
	float		time;
};

static CMessageTexts g_texts;
static bool g_texts_loaded;
static journal_config_t g_journal;
static std::vector<journal_page_t> g_pages;
static std::vector<notification_t> g_notifications;
static std::vector<message_box_t> g_boxes;
static std::vector<hint_t> g_hints;

// messages.json of the game and of the map, read when a text of a new map is asked for
static void LoadTexts( void )
{
	static std::string loaded;
	const char *level = gEngfuncs.pfnGetLevelName();	// "maps/<name>.bsp"
	if( g_texts_loaded && loaded == level )
		return;
	g_texts_loaded = true;
	loaded = level;

	// the later ones replace single texts
	const char *language = gEngfuncs.pfnGetCvarString( "ui_language" );
	const std::string map = loaded.substr( 0, loaded.find_last_of( '.' ));
	std::vector<std::string> files;
	for( const std::string &base : { std::string( "messages" ), map.empty() ? std::string() : map + "_messages" })
	{
		if( base.empty( ))
			continue;
		files.push_back( base + ".en.json" );
		files.push_back( base + ".json" );
		if( language && *language )
			files.push_back( base + "." + language + ".json" );
	}

	config::ErrorList errors;
	std::string text;
	g_texts.Clear();
	for( const std::string &file : files )
	{
		if( HudText_ReadFile( file, text ))
			g_texts.Read( text, file, errors, HudText_ReadFile );
	}
	for( const std::string &message : errors.Messages( ))
		gEngfuncs.Con_Printf( "^1Error:^7 %s\n", message.c_str( ));
}

static std::string FindText( const std::string &name )
{
	LoadTexts();
	if( const std::string *text = g_texts.Find( name ))
		return *text;
	const client_textmessage_t *title = name.empty() ? nullptr : TextMessageGet( name.c_str( ));
	return title && title->pMessage ? title->pMessage : name;
}

// maps write "#NAME"; a name which is not known stays as it is written
std::string HudNotes_Text( const std::string &name )
{
	if( name.size() < 2 || name[0] != '#' )
		return FindText( name );

	const std::string rest = name.substr( 1 );
	const std::string text = FindText( rest );
	return text == rest ? name : text;
}

static std::string KeyName( const char *command )
{
	const char *key = gEngfuncs.Key_LookupBinding( command[0] == '+' ? command + 1 : command );	// the engine skips the plus of the binding
	std::string name = key && *key ? key : "UNBOUND";
	std::transform( name.begin(), name.end(), name.begin(), []( unsigned char c ) { return (char)std::toupper( c ); });
	return name;
}

static std::string CommandText( const std::string &command )
{
	static const std::map<std::string, const char *> USUAL =
	{
		{ "+use", "Use" }, { "+jump", "Jump" }, { "+duck", "Duck" }, { "+attack", "Attack" }, { "+attack2", "Second attack" }, { "+reload", "Reload" },
		{ "+forward", "Move forward" }, { "+back", "Move back" }, { "+moveleft", "Move left" }, { "+moveright", "Move right" },
		{ "+speed", "Walk" }, { "+showscores", "Journal" }, { "impulse 100", "Flashlight" }, { "impulse 201", "Spray logo" },
		{ "lastinv", "Last weapon" }, { "save quick", "Quick save" }, { "load quick", "Quick load" },
	};
	LoadTexts();
	if( const std::string *text = g_texts.Find( command ))
		return *text;

	// the key settings of the menu, but "#" marks a name of the menu for a text that is not known here
	std::string file, result;
	config::ErrorList errors;
	if( HudText_ReadFile( "gfx/shell/kb_act.lst", file ))
	{
		config::ParseKeyValues( file, "gfx/shell/kb_act.lst", errors, [&]( const std::string &key, const std::string &value )
		{
			if( key == command && !value.empty() && value[0] != '#' )
				result = value;
			return std::string();
		});
	}
	const auto usual = USUAL.find( command );
	return result.empty() && usual != USUAL.end() ? usual->second : result;
}

static int __MsgFunc_HudHint( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	const std::string command = READ_STRING();
	const std::string name = READ_STRING();
	END_READ();

	hint_t hint;
	hint.time = HINT_TIME;
	hint.text = !name.empty() ? FindText( name ) : CommandText( command );
	if( !command.empty( ))
		hint.key = KeyName( command.c_str( ));
	if( hint.text.empty( ))
		hint.text = command;

	const auto it = std::find_if( g_hints.begin(), g_hints.end(), [&]( const hint_t &other ) { return other.key == hint.key && other.text == hint.text; });
	if( it != g_hints.end( ))
		it->time = HINT_TIME;
	else if( !hint.text.empty( ))
		g_hints.push_back( hint );
	return 1;
}

static int __MsgFunc_MessageBox( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	const bool open = READ_BYTE() != 0;
	const int id = READ_LONG();
	const std::string name = open ? READ_STRING() : "";
	END_READ();

	g_boxes.erase( std::remove_if( g_boxes.begin(), g_boxes.end(), [id]( const message_box_t &box ) { return box.id == id; }), g_boxes.end( ));
	if( open )
		g_boxes.push_back({ id, FindText( name ), 0, {}, 0, false });
	return 1;
}

static int __MsgFunc_Journal( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	const bool notify = READ_BYTE() != 0;
	const std::string name = READ_STRING();
	const std::string record = READ_STRING();
	END_READ();

	const auto page = std::find_if( g_pages.begin(), g_pages.end(), [&]( const journal_page_t &p ) { return !Q_stricmp( p.section->name.c_str(), name.c_str( )); });
	if( page == g_pages.end( ))
	{
		gEngfuncs.Con_Printf( "^1Error:^7 journal.json has no section \"%s\"\n", name.c_str( ));
		return 1;
	}

	const journal_section_t &section = *page->section;
	if( notify && !record.empty() && page->record != record )
	{
		std::string text = section.notification.empty() ? "" : FindText( section.notification );
		if( !section.notificationRight.empty( ))
			text += KeyName( "+showscores" ) + FindText( section.notificationRight );
		if( !text.empty( ))
			g_notifications.push_back({ text, NOTIFICATION_TIME });
		if( !section.sound.empty( ))
			gEngfuncs.pfnPlaySoundByName( const_cast<char *>( section.sound.c_str( )), VOL_NORM );
	}
	page->record = record;
	page->text = FindText( record );
	page->screenWidth = 0;
	return 1;
}

static hud_color_t HudColor( const std::optional<hud_color_t> &color )
{
	return color.value_or( hud_color_t{{ gHUD.m_color.r, gHUD.m_color.g, gHUD.m_color.b }} );
}

static void Fill( int x, int y, int width, int height, const hud_color_t &color, int alpha, bool additive )
{
	const auto function = additive ? gEngfuncs.pfnFillRGBA : gEngfuncs.pfnFillRGBABlend;
	function( x, y, width, height, color.rgb[0], color.rgb[1], color.rgb[2], alpha );
}

struct window_t
{
	int	x, y, width, height;	// inside of the padding
	int	Right( void ) const { return x + width; }
	int	Bottom( void ) const { return y + height; }
};

static window_t DrawWindow( bool draw = true )
{
	const int width = (int)( ScreenWidth * g_journal.width ), height = (int)( ScreenHeight * g_journal.height );
	const int x = ( ScreenWidth - width ) / 2, y = ( ScreenHeight - height ) / 2;
	const int paddingX = (int)( width * g_journal.paddingX ), paddingY = (int)( height * g_journal.paddingY );
	if( draw )
	{
		Fill( x, y, width, height, g_journal.background, g_journal.backgroundAlpha, g_journal.backgroundAdditive );
		const hud_color_t frame = HudColor( g_journal.frameColor );
		Fill( x, y, width, 1, frame, g_journal.frameAlpha, g_journal.frameAdditive );
		Fill( x, y + height - 1, width, 1, frame, g_journal.frameAlpha, g_journal.frameAdditive );
		Fill( x, y, 1, height, frame, g_journal.frameAlpha, g_journal.frameAdditive );
		Fill( x + width - 1, y, 1, height, frame, g_journal.frameAlpha, g_journal.frameAdditive );
	}
	return { x + paddingX, y + paddingY, width - paddingX * 2, height - paddingY * 2 };
}

static int RowsPerPage( void )
{
	return std::max( DrawWindow( false ).height / HudText_LineHeight() - 1, 1 );	// the last one tells how to close it
}

static void Scroll( message_box_t &box, int lines )
{
	box.firstLine = std::clamp( box.firstLine + lines, 0, std::max( (int)box.lines.size() - RowsPerPage(), 0 ));
}

// one line of the height of a row for each line of the text, pictures take several
static void SplitBox( message_box_t &box, int width )
{
	box.lines.clear();
	if( !html::IsHtml( box.text ))
	{
		for( const std::string &text : HudText_Split( box.text, width ))
		{
			html::Line line;
			line.pieces.push_back({ text, html::Style(), 0, 0 });
			box.lines.push_back( line );
		}
		return;
	}

	std::vector<html::Block> blocks = html::Parse( box.text );
	if( !box.formatted )
	{
		box.text = html::PlainText( blocks );
		SplitBox( box, width );
		return;
	}

	const int lineHeight = HudText_LineHeight();
	for( html::Line &line : html::Layout( blocks, width, HudText_Width( "    " ), HudText_Width ))
	{
		int rows = 1;
		if( line.kind == html::Kind::Image )
		{
			// only sprites of the game, the text may come from a foreign server
			const std::string &source = line.source;
			const bool sprite = !source.compare( 0, 8, "sprites/" ) && source.find( ".." ) == std::string::npos
				&& source.size() > 12 && !Q_stricmp( source.c_str() + source.size() - 4, ".spr" );
			const SpriteHandle handle = sprite ? SPR_Load( source.c_str( )) : 0;
			if( !handle )
				continue;
			line.width = SPR_Width( handle, 0 );
			line.height = SPR_Height( handle, 0 );
			if( line.x )	// centered, now that the size is known
				line.x = std::max(( width - line.width ) / 2, 0 );
			rows = ( line.height + lineHeight - 1 ) / lineHeight;
		}
		box.lines.push_back( line );
		for( int i = 1; i < rows; i++ )
			box.lines.push_back( html::Line());
		if( line.heading == 1 )
		{
			html::Line rule;
			rule.kind = html::Kind::Rule;
			box.lines.push_back( rule );
		}
	}
}

static void DrawLine( const html::Line &line, int x, int y, int width, int bottom, const hud_color_t &color )
{
	const int lineHeight = HudText_LineHeight();
	if( line.kind == html::Kind::Rule )
	{
		Rule( x, y + lineHeight / 2, width, 1, color, 200.0f );
		return;
	}
	if( line.kind == html::Kind::Image )
	{
		const SpriteHandle handle = y + line.height <= bottom ? SPR_Load( line.source.c_str( )) : 0;
		if( handle )
		{
			SPR_Set( handle, 255, 255, 255 );
			SPR_DrawHoles( 0, x + line.x, y, NULL );
		}
		return;
	}

	for( const html::Piece &piece : line.pieces )
	{
		// there is only one font: headings and marked words get other colours
		hud_color_t shown = color;
		if( line.heading )
			shown = line.heading == 3 ? MENU_LIGHT : MENU_ORANGE;
		else if( piece.style.bold )
			shown = {{ 255, 255, 255 }};
		else if( piece.style.italic )
			shown = MENU_LIGHT;
		if( piece.style.color >= 0 )
			shown = {{ ( piece.style.color >> 16 ) & 255, ( piece.style.color >> 8 ) & 255, piece.style.color & 255 }};
		HudText_Draw( x + piece.x, y, piece.text, shown.rgb[0], shown.rgb[1], shown.rgb[2] );
		if( piece.style.underline )
			Fill( x + piece.x, y + lineHeight - 1, piece.width, 1, shown, 220.0f );
	}
}

static void DrawMessageBox( message_box_t &box )
{
	const bool motd = box.id == MOTD_BOX;
	const window_t window = DrawWindow( !motd );
	if( motd )	// in the look of the main menu
	{
		const int pad = HudText_LineHeight();
		MenuBox( window.x - pad, window.y - pad, window.width + pad * 2, window.height + pad * 2, 230.0f, false );
	}
	const hud_color_t color = motd ? MENU_WHITE : HudColor( g_journal.textColor );
	const int lineHeight = HudText_LineHeight(), rows = RowsPerPage();
	const bool formatted = cl_html_text && cl_html_text->value != 0.0f;
	if( box.screenWidth != ScreenWidth || box.formatted != formatted )
	{
		const std::string source = box.text;
		box.formatted = formatted;
		SplitBox( box, window.width );
		box.text = source;	// for the next time
		box.screenWidth = ScreenWidth;
	}
	Scroll( box, 0 );

	const int count = (int)box.lines.size();
	const int bottom = window.y + rows * lineHeight;
	for( int i = 0; i < std::min( rows, count ); i++ )
		DrawLine( box.lines[box.firstLine + i], window.x, window.y + i * lineHeight, window.width, bottom, color );

	std::string help = "[" + KeyName( "+use" ) + "]";
	if( count > rows )
		help = std::to_string( box.firstLine + 1 ) + "-" + std::to_string( box.firstLine + rows ) + " / " + std::to_string( count ) + "  " + help;
	HudText_Draw( window.Right() - HudText_Width( help ), window.Bottom() - lineHeight, help, 255, 255, 255 );
}

static void DrawJournal( void )
{
	const window_t window = DrawWindow();
	const hud_color_t color = HudColor( g_journal.textColor );
	const int lineHeight = HudText_LineHeight();
	int y = window.y;

	for( journal_page_t &page : g_pages )
	{
		const int iconHeight = page.section->showInventory ? InventoryHud_JournalHeight() : 0;
		if( page.text.empty() && !iconHeight && !page.section->alwaysShow )
			continue;
		if( page.screenWidth != ScreenWidth )
		{
			page.lines = HudText_Split( page.text, window.width );
			page.screenWidth = ScreenWidth;
		}

		// the inventory is at the bottom if it is the last section
		const int height = lineHeight * ( (int)page.lines.size() + ( page.section->header.empty() ? 0 : 1 )) + iconHeight;
		if( iconHeight && &page == &g_pages.back( ))
			y = std::max( y, window.Bottom() - height );

		if( !page.section->header.empty( ))
		{
			HudText_Draw( window.x, y, FindText( page.section->header ), 255, 255, 255 );
			y += lineHeight;
		}
		for( const std::string &line : page.lines )
		{
			if( y + lineHeight > window.Bottom( ))
				break;
			HudText_Draw( window.x, y, line, color.rgb[0], color.rgb[1], color.rgb[2] );
			y += lineHeight;
		}
		if( iconHeight )
		{
			InventoryHud_DrawJournal( window.x, y );
			y += iconHeight;
		}
		y += lineHeight / 2;
	}
}

static void DrawHints( void )
{
	const hud_color_t color = HudColor( std::nullopt );
	const int lineHeight = HudText_LineHeight(), padding = lineHeight / 2;
	int y = ScreenHeight / 2;

	for( const hint_t &hint : g_hints )
	{
		const std::string key = hint.key.empty() ? "" : "[" + hint.key + "]  ";
		const int keyWidth = HudText_Width( key );
		const int width = keyWidth + HudText_Width( hint.text );
		const int x = ScreenWidth - padding * 3 - width;
		gEngfuncs.pfnFillRGBABlend( x - padding, y - padding, width + padding * 2, lineHeight + padding * 2, 0, 0, 0, 150 );
		HudText_Draw( x, y, key, 255, 255, 255 );
		HudText_Draw( x + keyWidth, y, hint.text, color.rgb[0], color.rgb[1], color.rgb[2] );
		y += lineHeight + padding * 3;
	}
}

static void DrawNotifications( void )
{
	const hud_color_t color = HudColor( g_journal.notificationColor );
	int y = (int)( ScreenHeight * g_journal.notificationY );
	for( const notification_t &notification : g_notifications )
	{
		int r = color.rgb[0], g = color.rgb[1], b = color.rgb[2];
		ScaleColors( r, g, b, (int)( 255 * std::min( notification.time, 1.0f )));
		HudText_Draw( (int)( ScreenWidth * g_journal.notificationX ), y, notification.text, r, g, b );
		y += HudText_LineHeight() * 5 / 4;
	}
}

template<class T> static void RemoveOld( std::vector<T> &list, float timeDelta )
{
	for( T &entry : list )
		entry.time -= timeDelta;
	list.erase( std::remove_if( list.begin(), list.end(), []( const T &entry ) { return entry.time <= 0.0f; }), list.end( ));
}

bool HudNotes_JournalIsOpen( void )
{
	if( !gHUD.m_Scoreboard.m_iShowscoresHeld || gEngfuncs.GetMaxClients() > 1 )
		return false;
	return std::any_of( g_pages.begin(), g_pages.end(), []( const journal_page_t &page )
	{
		return !page.text.empty() || page.section->alwaysShow || ( page.section->showInventory && InventoryHud_JournalHeight( ));
	});
}

void HudNotes_Draw( float timeDelta )
{
	RemoveOld( g_hints, timeDelta );
	RemoveOld( g_notifications, timeDelta );

	if( HudNotes_JournalIsOpen( ))
	{
		g_notifications.clear();
		DrawJournal();
		return;
	}
	InventoryHud_Draw();
	DrawHints();
	DrawNotifications();
	if( !g_boxes.empty( ))
		DrawMessageBox( g_boxes.back( ));
}

static void CloseMessageBox( void )
{
	if( g_boxes.empty( ))
		return;
	if( g_boxes.back().id != MOTD_BOX )
	{
		const std::string command = "close_messagebox " + std::to_string( g_boxes.back().id ) + "\n";
		gEngfuncs.pfnServerCmd( command.c_str( ));
	}
	g_boxes.pop_back();
}

void HudNotes_ShowMotd( const std::string &text )
{
	g_boxes.erase( std::remove_if( g_boxes.begin(), g_boxes.end(), []( const message_box_t &box ) { return box.id == MOTD_BOX; }), g_boxes.end( ));
	if( !text.empty( ))
		g_boxes.push_back({ MOTD_BOX, text, 0, {}, 0, false });
}

bool HudNotes_KeyDown( int key, const char *binding )
{
	if( g_boxes.empty() || HudNotes_JournalIsOpen( ))
		return false;

	switch( key )
	{
	case K_MWHEELDOWN: Scroll( g_boxes.back(), WHEEL_LINES ); return true;
	case K_MWHEELUP: Scroll( g_boxes.back(), -WHEEL_LINES ); return true;
	case K_PGDN: Scroll( g_boxes.back(), RowsPerPage( )); return true;
	case K_PGUP: Scroll( g_boxes.back(), -RowsPerPage( )); return true;
	}
	for( const char *command : { "+use", "+attack", "+attack2", "+jump" } )
	{
		if( binding && !Q_stricmp( binding, command ))
		{
			CloseMessageBox();
			return true;
		}
	}
	return false;
}

void HudNotes_Init( void )
{
	HOOK_MESSAGE( HudHint );
	HOOK_MESSAGE( MessageBox );
	HOOK_MESSAGE( Journal );
	ObjectiveHud_Init();
	InspectHud_Init();
	DialogueHud_Init();
	TeamHud_Init();
	CoopHud_Init();
	StoryHud_Init();
	KeypadHud_Init();
	NoteHud_Init();
	TeamOrders_Init();
	WoundHud_Init();
	gEngfuncs.pfnAddCommand( "messagebox_close", CloseMessageBox );
	cl_html_text = CVAR_REGISTER( "cl_html_text", "0", FCVAR_ARCHIVE );
	InventoryHud_Init();
}

void HudNotes_Reset( void )
{
	g_hints.clear();
	g_boxes.clear();
	g_notifications.clear();
	g_pages.clear();
	for( const journal_section_t &section : g_journal.sections )
		g_pages.push_back({ &section, "", "", {}, 0 });
	InventoryHud_Reset();
	ObjectiveHud_Reset();
	InspectHud_Reset();
	DialogueHud_Reset();
	TeamHud_Reset();
	CoopHud_Reset();
	StoryHud_Reset();
	KeypadHud_Reset();
	NoteHud_Reset();
	TeamOrders_Reset();
	WoundHud_Reset();
}

void HudNotes_VidInit( void )
{
	config::ErrorList errors;
	std::string text;

	g_texts_loaded = false;	// the name of the map is not known yet, see LoadTexts
	const char *language = gEngfuncs.pfnGetCvarString( "ui_language" );
	// the engine starts with the Cyrillic font, which has no umlauts or accents
	const char *charset = gEngfuncs.pfnGetCvarString( "con_charset" );
	static const char *const CYRILLIC[] = { "russian", "ukrainian", "bulgarian", "belarusian", "serbian" };
	const bool cyrillic = language && std::any_of( std::begin( CYRILLIC ), std::end( CYRILLIC ),
		[language]( const char *name ) { return !Q_stricmp( language, name ); });
	if( charset && !Q_stricmp( charset, "cp1251" ) && !cyrillic )
		gEngfuncs.Cvar_Set( "con_charset", "cp1252" );

	g_journal = journal_config_t();
	if( HudText_ReadFile( "journal.json", text ))
		g_journal.Read( text, "journal.json", errors );
	for( const std::string &message : errors.Messages( ))
		gEngfuncs.Con_Printf( "^1Error:^7 %s\n", message.c_str( ));

	InventoryHud_VidInit();
	ObjectiveHud_VidInit();
	TeamOrders_VidInit();
	HudNotes_Reset();
}
