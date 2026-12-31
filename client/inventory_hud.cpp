/*
inventory_hud.cpp - display of the things that the player carries

Every item can have an icon of sprites/hud.txt and a place on the screen in sprites/hud_inventory.json.
Copyright (C) 2026 PrimeXT contributors
Derived from halflife-featureful, Half Life 1 SDK license (LICENSES/Half-Life-1-SDK.txt):
Half Life 1 SDK Copyright(c) Valve Corp. Free distribution only.
SPDX-License-Identifier: LicenseRef-Half-Life-1-SDK
*/

#include "hud.h"
#include "utils.h"
#include "parsemsg.h"
#include "ammohistory.h"
#include "inventory_hud.h"
#include "hud_config.h"
#include "hud_text.h"
#include "fx_flags.h"
#include "hud_panel.h"
#include "hud_notes.h"
#include "story_hud.h"
#include <algorithm>
#include <vector>

struct carried_item_t
{
	std::string	name;
	int			count;
	const inventory_look_t *look;
	SpriteHandle	sprite;
	wrect_t		rect;

	int Width( void ) const { return rect.right - rect.left; }
	int Height( void ) const { return rect.bottom - rect.top; }
	bool ShowsCount( void ) const { return count > 1 || look->showCountWhenOne; }
	std::string CountText( void ) const { return ShowsCount() ? "x" + std::to_string( count ) : std::string(); }
	int FullWidth( void ) const { return Width() + ( ShowsCount() ? HudText_Width( CountText( )) : 0 ); }
};

static constexpr int GAP = 5;

static CInventoryLooks g_looks;
static std::vector<carried_item_t> g_items;

// everything the player carries, also items without an icon
struct owned_item_t
{
	std::string	name;
	int			count;
};

static std::vector<owned_item_t> g_owned;
static bool g_open;
static std::string g_received;
static float g_receivedUntil;

static constexpr float RECEIVED_TIME = 3.5f;

// "keycard_red" -> "Keycard red", unless the file names it
static std::string Title( const std::string &name )
{
	const inventory_look_t *look = g_looks.Find( name );
	if( look && !look->title.empty( ))
		return HudNotes_Text( look->title );

	std::string title = name.rfind( "item_", 0 ) == 0 ? name.substr( 5 ) : name;
	std::replace( title.begin(), title.end(), '_', ' ' );
	if( !title.empty( ))
		title[0] = (char)toupper( (unsigned char)title[0] );
	return HudNotes_Text( title );
}

static bool Listed( const std::string &name )
{
	const inventory_look_t *look = g_looks.Find( name );
	return !look || look->showInInventory;
}

static void Own( const std::string &name, int count, bool pickedUp )
{
	const auto it = std::find_if( g_owned.begin(), g_owned.end(), [&]( const owned_item_t &item ) { return item.name == name; });
	if( count <= 0 )
	{
		if( it != g_owned.end( ))
			g_owned.erase( it );
		return;
	}
	if( it != g_owned.end( ))
		it->count = count;
	else
		g_owned.push_back({ name, count });

	if( pickedUp && Listed( name ) && StoryHud_Active( ))
	{
		g_received = HudNotes_Text( "Received" ) + ": " + Title( name );
		g_receivedUntil = gHUD.m_flTime + RECEIVED_TIME;
	}
}

static int __MsgFunc_Inventory( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pszName, pbuf, iSize );
	const int flags = READ_BYTE();
	const int count = READ_SHORT();
	const std::string name = READ_STRING();
	END_READ();

	Own( name, count, FBitSet( flags, INVENTORY_SHOW_IN_HISTORY ));

	const auto it = std::find_if( g_items.begin(), g_items.end(), [&]( const carried_item_t &item ) { return item.name == name; });
	if( count <= 0 )
	{
		if( it != g_items.end( ))
			g_items.erase( it );
		return 1;
	}

	// an item without a look or an icon is only there for the logic of the map
	const inventory_look_t *look = g_looks.Find( name );
	const int sprite = look ? gHUD.GetSpriteIndex( look->sprite.c_str( )) : -1;
	if( sprite < 0 )
		return 1;

	if( it != g_items.end( ))
		it->count = count;
	else
		g_items.push_back({ name, count, look, gHUD.GetSprite( sprite ), gHUD.GetSpriteRect( sprite ) });
	if( FBitSet( flags, INVENTORY_SHOW_IN_HISTORY ) && look->showInHistory )
		gHR.AddToHistory( HISTSLOT_ITEM, look->sprite.c_str( ));
	return 1;
}

static void DrawItem( const carried_item_t &item, int x, int y )
{
	int r = gHUD.m_color.r, g = gHUD.m_color.g, b = gHUD.m_color.b;
	if( item.look->color )
	{
		r = item.look->color->rgb[0];
		g = item.look->color->rgb[1];
		b = item.look->color->rgb[2];
	}

	if( item.ShowsCount( ))
	{
		// brighter than the icon, a dark blue would be unreadable
		int textR = ( r + 255 ) / 2, textG = ( g + 255 ) / 2, textB = ( b + 255 ) / 2;
		ScaleColors( textR, textG, textB, g_looks.TextAlpha( ));
		HudText_Draw( x + item.Width(), y + std::max( item.Height() - HudText_LineHeight(), 0 ), item.CountText(), textR, textG, textB );
	}
	ScaleColors( r, g, b, item.look->alpha ? item.look->alpha : g_looks.SpriteAlpha( ));
	SPR_Set( item.sprite, r, g, b );
	SPR_DrawAdditive( 0, x, y, &item.rect );
}

static void DrawReceived( void )
{
	const float left = g_receivedUntil - gHUD.m_flTime;
	if( g_received.empty() || left <= 0.0f || left > RECEIVED_TIME )
		return;

	const float fade = Clamp01( Q_min( left * 2.0f, ( RECEIVED_TIME - left ) * 4.0f ));
	const int line = HudText_LineHeight();
	const int width = HudText_Width( g_received ) + line * 2;
	const int x = ( ScreenWidth - width ) / 2;
	const int y = ScreenHeight - line * 7;
	MenuBox( x, y, width, line * 2, 175 * fade, false );
	Text( x + line, y + line / 2, g_received, MENU_LIGHT, fade );
}

static void DrawPanel( void )
{
	const int line = HudText_LineHeight();
	const int pad = line / 2;
	const int width = Q_min( line * 22, ScreenWidth - pad * 4 );
	const int inner = width - pad * 2;
	const int icon = line * 3;

	struct row_t
	{
		std::string title, count;
		std::vector<std::string> text;
		const carried_item_t *picture;
		int height;
	};
	std::vector<row_t> rows;
	bool pictures = false;
	for( const owned_item_t &owned : g_owned )
	{
		if( !Listed( owned.name ))
			continue;
		row_t row;
		row.title = Title( owned.name );
		if( owned.count > 1 )
			row.count = "x" + std::to_string( owned.count );
		const auto it = std::find_if( g_items.begin(), g_items.end(), [&]( const carried_item_t &item ) { return item.name == owned.name; });
		row.picture = it != g_items.end() ? &*it : nullptr;
		pictures = pictures || row.picture;
		rows.push_back( row );
	}

	const int textX = pad + ( pictures ? icon + pad : 0 );
	int height = pad * 3 + line * 2;
	for( row_t &row : rows )
	{
		const auto owned = std::find_if( g_owned.begin(), g_owned.end(), [&]( const owned_item_t &item ) { return Title( item.name ) == row.title; });
		const inventory_look_t *look = owned != g_owned.end() ? g_looks.Find( owned->name ) : nullptr;
		if( look && !look->description.empty( ))
			row.text = HudText_Split( HudNotes_Text( look->description ), inner - textX );
		row.height = line * ( 1 + (int)row.text.size( )) + pad;
		if( row.picture )
			row.height = Q_max( row.height, row.picture->Height() + pad );
		height += row.height;
	}
	if( rows.empty( ))
		height += line + pad;

	const int x = ( ScreenWidth - width ) / 2;
	const int y = Q_max(( ScreenHeight - height ) / 3, pad );
	const int bottom = ScreenHeight - pad;
	MenuBox( x, y, width, Q_min( height, bottom - y ), 200, false );
	Text( x + pad, y + pad, HudNotes_Text( "INVENTORY" ), MENU_ORANGE, 1.0f );
	Rule( x + pad, y + pad + line + pad / 2, inner, 1, MENU_ORANGE, 255 );

	int rowY = y + pad * 2 + line + pad / 2;
	if( rows.empty( ))
		Text( x + pad, rowY, HudNotes_Text( "Nothing carried" ), MENU_WHITE, 0.7f );
	for( const row_t &row : rows )
	{
		if( rowY + row.height > bottom )
			break;
		if( row.picture )
		{
			const hud_color_t color = row.picture->look->color ? *row.picture->look->color : MENU_ORANGE;
			SPR_Set( row.picture->sprite, color.rgb[0], color.rgb[1], color.rgb[2] );
			SPR_DrawAdditive( 0, x + pad + Q_max( icon - row.picture->Width(), 0 ) / 2, rowY, &row.picture->rect );
		}
		Text( x + textX, rowY, row.title, MENU_WHITE, 1.0f );
		Text( x + width - pad - HudText_Width( row.count ), rowY, row.count, MENU_LIGHT, 1.0f );
		for( size_t i = 0; i < row.text.size(); i++ )
			Text( x + textX, rowY + line * (int)( i + 1 ), row.text[i], MENU_LIGHT, 0.7f );
		rowY += row.height;
	}
}

static void InventoryOpen( void )
{
	g_open = true;
}

static void InventoryClose( void )
{
	g_open = false;
}

bool InventoryHud_Key( int down, int key, const char *binding )
{
	// "i" opens it while nothing else is bound there
	if( key != 'i' || ( binding && *binding ) || !StoryHud_Active( ))
		return false;
	g_open = down != 0;
	return true;
}

void InventoryHud_Draw( void )
{
	int bottomWidth = -GAP;
	for( const carried_item_t &item : g_items )
	{
		if( item.look->place == inventory_place_t::Bottom )
			bottomWidth += item.FullWidth() + GAP;
	}

	int xBottom = ( ScreenWidth - bottomWidth ) / 2;
	int yLeft = ScreenHeight / 6, yRight = yLeft;
	for( const carried_item_t &item : g_items )
	{
		const int step = std::max( item.Height(), item.ShowsCount() ? HudText_LineHeight() : 0 ) + GAP;
		switch( item.look->place )
		{
		case inventory_place_t::TopLeft:
			DrawItem( item, GAP, yLeft );
			yLeft += step;
			break;
		case inventory_place_t::TopRight:
			DrawItem( item, ScreenWidth - GAP - item.FullWidth(), yRight );
			yRight += step;
			break;
		case inventory_place_t::Bottom:
			DrawItem( item, xBottom, ScreenHeight - GAP - item.Height( ));
			xBottom += item.FullWidth() + GAP;
			break;
		case inventory_place_t::Hide:
			break;
		}
	}

	if( !StoryHud_Active( ))
		return;
	DrawReceived();
	if( g_open )
		DrawPanel();
}

int InventoryHud_JournalHeight( void )
{
	int height = 0;
	for( const carried_item_t &item : g_items )
	{
		if( item.look->showInJournal )
			height = std::max( { height, item.Height(), HudText_LineHeight() } );
	}
	return height;
}

void InventoryHud_DrawJournal( int x, int y )
{
	for( const carried_item_t &item : g_items )
	{
		if( !item.look->showInJournal )
			continue;
		DrawItem( item, x, y );
		x += item.FullWidth() + GAP;
	}
}

void InventoryHud_Init( void )
{
	HOOK_MESSAGE( Inventory );
	gEngfuncs.pfnAddCommand( "+inventory", InventoryOpen );
	gEngfuncs.pfnAddCommand( "-inventory", InventoryClose );
}

void InventoryHud_VidInit( void )
{
	static const char *FILE_NAME = "sprites/hud_inventory.json";
	config::ErrorList errors;
	std::string text;

	g_items.clear();
	g_owned.clear();
	g_looks.Clear();
	if( HudText_ReadFile( FILE_NAME, text ))
		g_looks.Read( text, FILE_NAME, errors );
	for( const std::string &message : errors.Messages( ))
		gEngfuncs.Con_Printf( "^1Error:^7 %s\n", message.c_str( ));
}

void InventoryHud_Reset( void )
{
	g_items.clear();
	g_owned.clear();
	g_received.clear();
	g_open = false;
}
