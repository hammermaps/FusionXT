/*
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "hud_panel.h"
#include "parsemsg.h"
#include "note_hud.h"
#include "hud_notes.h"
#include "keydefs.h"
#include "config_file.h"
#include "render_api/renderer_public.h"
#include <map>
#include <vector>

static constexpr float LEAVE_DISTANCE = 96.0f;

static const char *NOTES_SCHEMA = R"({
	"type": "object",
	"properties": {
		"papers": { "type": "object", "additionalProperties": {
			"type": "object",
			"properties": {
				"image": { "type": "string" },
				"ink": { "type": "array", "items": { "type": "integer", "minimum": 0, "maximum": 255 }, "minItems": 3, "maxItems": 3 }
			},
			"required": ["image"],
			"additionalProperties": false
		}},
		"notes": { "type": "object", "additionalProperties": {
			"type": "object",
			"properties": {
				"paper": { "type": "string" },
				"title": { "type": "string" },
				"text": { "type": "string" },
				"picture": { "type": "string" },
				"picture_height": { "type": "number", "minimum": 0.05, "maximum": 0.7 }
			},
			"additionalProperties": false
		}}
	},
	"additionalProperties": false
})";

struct paper_t
{
	std::string	image;
	hud_color_t	ink = {{ 30, 30, 45 }};
};

struct note_t
{
	std::string	paper = "clean", title, text, picture;
	float		pictureHeight = 0.3f;	// of the page
};

static std::map<std::string, paper_t> g_papers;
static std::map<std::string, note_t> g_notes;

static struct
{
	bool	open;
	note_t	note;
	int	scroll;
	Vector	origin;
} g_page;

static std::string Member( const rapidjson::Value &object, const char *name, const std::string &otherwise )
{
	return object.HasMember( name ) ? std::string( object[name].GetString( )) : otherwise;
}

static void ReadFile( const std::string &file )
{
	std::string text;
	if( !HudText_ReadFile( file, text ))
		return;

	config::ErrorList errors;
	rapidjson::Document document;
	if( config::ParseJson( document, text, NOTES_SCHEMA, file, errors ))
	{
		if( document.HasMember( "papers" ))
		{
			for( const auto &member : document["papers"].GetObject( ))
			{
				paper_t &paper = g_papers[member.name.GetString( )];
				paper.image = member.value["image"].GetString();
				if( member.value.HasMember( "ink" ))
				{
					for( int i = 0; i < 3; i++ )
						paper.ink.rgb[i] = member.value["ink"][i].GetInt();
				}
			}
		}
		if( document.HasMember( "notes" ))
		{
			for( const auto &member : document["notes"].GetObject( ))
			{
				note_t &note = g_notes[member.name.GetString( )];
				note.paper = Member( member.value, "paper", note.paper );
				note.title = Member( member.value, "title", "" );
				note.text = Member( member.value, "text", "" );
				note.picture = Member( member.value, "picture", "" );
				if( member.value.HasMember( "picture_height" ))
					note.pictureHeight = member.value["picture_height"].GetFloat();
			}
		}
	}
	for( const std::string &message : errors.Messages( ))
		gEngfuncs.Con_Printf( "^1Error:^7 %s\n", message.c_str( ));
}

// read again with every page, so that a map maker sees changes at once
static void Load( void )
{
	g_papers.clear();
	g_notes.clear();
	for( const char *name : { "clean", "lined", "old", "bloody", "burnt", "creased", "crumpled" } )
		g_papers[name].image = std::string( "gfx/notes/" ) + name + ".png";

	ReadFile( "scripts/notes.json" );
	std::string map = gEngfuncs.pfnGetLevelName();	// "maps/<name>.bsp"
	map = map.substr( 0, map.find_last_of( '.' ));
	ReadFile( map + "_notes.json" );
}

static int __MsgFunc_Note( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	const std::string name = READ_STRING();
	END_READ();

	Load();
	const auto note = g_notes.find( name );
	if( note == g_notes.end( ))
	{
		gEngfuncs.Con_Printf( "^1Error:^7 there is no note \"%s\" in scripts/notes.json or the notes of the map\n", name.c_str( ));
		return 1;
	}
	gEngfuncs.Con_DPrintf( "note: %s (%s)\n", name.c_str(), note->second.paper.c_str( ));
	g_page.open = true;
	g_page.note = note->second;
	g_page.scroll = 0;
	g_page.origin = gHUD.m_vecOrigin;
	gEngfuncs.pfnPlaySoundByName( "buttons/blip1.wav", 0.4f );
	return 1;
}

static void Close( void )
{
	g_page.open = false;
}

void NoteHud_Draw( void )
{
	if( !g_page.open )
		return;
	if( gHUD.m_Health.m_iHealth <= 0 || ( gHUD.m_vecOrigin - g_page.origin ).Length() > LEAVE_DISTANCE )
	{
		Close();
		return;
	}

	const note_t &note = g_page.note;
	const auto found = g_papers.find( note.paper );
	const paper_t paper = found != g_papers.end() ? found->second : g_papers["clean"];

	const int height = ScreenHeight * 82 / 100;
	const int width = height * 4 / 5;
	const int x = ( ScreenWidth - width ) / 2;
	const int y = ( ScreenHeight - height ) / 2;
	if( !RendererAPI().DrawPicture( paper.image.c_str(), x, y, width, height, 1.0f ))
		Fill( x, y, width, height, {{ 230, 226, 214 }}, 255 );

	const int line = HudText_LineHeight();
	const int margin = width / 8;
	const int inner = width - margin * 2;
	const int bottom = y + height - margin;
	int textY = y + margin;

	if( !note.title.empty( ))
	{
		const std::string title = HudNotes_Text( note.title );
		Text( x + ( width - HudText_Width( title )) / 2, textY, title, paper.ink, 1.0f );
		Fill( x + margin, textY + line + line / 4, inner, 1, paper.ink, 160 );
		textY += line * 2;
	}
	if( !note.picture.empty( ))
	{
		// a drawing or a photo, as wide as it is high times 4:3
		const int pictureHeight = (int)( height * note.pictureHeight );
		const int pictureWidth = Q_min( pictureHeight * 4 / 3, inner );
		if( RendererAPI().DrawPicture( note.picture.c_str(), x + ( width - pictureWidth ) / 2, textY, pictureWidth, pictureHeight, 1.0f ))
			textY += pictureHeight + line / 2;
	}

	const std::vector<std::string> lines = HudText_Split( HudNotes_Text( note.text ), inner );
	const int rows = Q_max(( bottom - textY ) / line, 1 );
	g_page.scroll = bound( 0, g_page.scroll, Q_max( (int)lines.size() - rows, 0 ));
	for( int i = g_page.scroll; i < (int)lines.size() && i < g_page.scroll + rows; i++ )
		Text( x + margin, textY + line * ( i - g_page.scroll ), lines[i], paper.ink, 1.0f );
	if( (int)lines.size() > g_page.scroll + rows )
		Text( x + width - margin - HudText_Width( "..." ), bottom, "...", paper.ink, 1.0f );
}

bool NoteHud_Key( int down, int key, const char *binding )
{
	if( !g_page.open )
		return false;

	int scroll = 0;
	if( key == K_MWHEELDOWN || key == K_DOWNARROW || key == K_PGDN )
		scroll = 2;
	else if( key == K_MWHEELUP || key == K_UPARROW || key == K_PGUP )
		scroll = -2;
	const bool close = key == K_ESCAPE || key == K_MOUSE2 || key == K_MOUSE1 || ( binding && !Q_stricmp( binding, "+use" ));
	if( !scroll && !close )
		return false;
	if( down )
	{
		g_page.scroll += scroll;
		if( close )
			Close();
	}
	return down != 0;
}

static void CloseCommand( void )
{
	Close();
}

void NoteHud_Init( void )
{
	HOOK_MESSAGE( Note );
	gEngfuncs.pfnAddCommand( "note_close", CloseCommand );
}

void NoteHud_Reset( void )
{
	g_page.open = false;
}
