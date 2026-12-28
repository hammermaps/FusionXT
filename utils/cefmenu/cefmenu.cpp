/*
cefmenu.cpp - draws the HTML main menu with CEF for the menu library
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later

Started by the game (xash3d/3rdparty/mainui/html), see protocol.h there.
CEF runs in its own process: it writes over argv, needs hundreds of megabytes
and may crash without taking the game with it.
*/
#include "include/cef_app.h"
#include "include/cef_client.h"
#include "include/cef_render_handler.h"
#include "protocol.h"
#include <chrono>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <string>
#include <sys/mman.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

using namespace htmlmenu;

static picture_t *g_picture;

static void SendCommand( const std::string &text )
{
	message_t message = {};
	message.type = MSG_COMMAND;
	snprintf( message.text, sizeof( message.text ), "%s", text.c_str( ));
	send( SOCKET_FD, &message, MessageSize( message ), MSG_NOSIGNAL );
}

class Menu : public CefClient, public CefRenderHandler, public CefLifeSpanHandler, public CefDisplayHandler,
	public CefRequestHandler, public CefContextMenuHandler, public CefLoadHandler
{
public:
	CefRefPtr<CefRenderHandler> GetRenderHandler() override { return this; }
	CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
	CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
	CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
	CefRefPtr<CefContextMenuHandler> GetContextMenuHandler() override { return this; }
	CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }

	void GetViewRect( CefRefPtr<CefBrowser>, CefRect &rect ) override { rect = CefRect( 0, 0, width, height ); }

	void OnPaint( CefRefPtr<CefBrowser>, PaintElementType type, const RectList &dirty, const void *buffer, int w, int h ) override
	{
		if( type != PET_VIEW || w > MAX_WIDTH || h > MAX_HEIGHT )
			return;

		g_picture->sequence.fetch_add( 1 );
		const bool resized = g_picture->width != (uint32_t)w || g_picture->height != (uint32_t)h;
		g_picture->width = w;
		g_picture->height = h;
		if( resized )
			Copy( (const uint8_t *)buffer, w, CefRect( 0, 0, w, h ));
		else for( const CefRect &rect : dirty )
			Copy( (const uint8_t *)buffer, w, rect );
		g_picture->sequence.fetch_add( 1 );
	}

	void OnAfterCreated( CefRefPtr<CefBrowser> b ) override { browser = b; }
	void OnBeforeClose( CefRefPtr<CefBrowser> ) override { browser = nullptr; }

	bool OnBeforePopup( CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, int, const CefString &, const CefString &,
		CefLifeSpanHandler::WindowOpenDisposition, bool, const CefPopupFeatures &, CefWindowInfo &, CefRefPtr<CefClient> &,
		CefBrowserSettings &, CefRefPtr<CefDictionaryValue> &, bool * ) override { return true; }

	// the page talks to the game with console.log( "fusionxt:verb argument" )
	bool OnConsoleMessage( CefRefPtr<CefBrowser>, cef_log_severity_t, const CefString &message, const CefString &source, int line ) override
	{
		const std::string text = message.ToString();
		if( !text.compare( 0, 9, "fusionxt:" ))
			SendCommand( text.substr( 9 ));
		else fprintf( stderr, "menu page %s:%d: %s\n", source.ToString().c_str(), line, text.c_str( ));
		return true;
	}

	// only files of the disk
	bool OnBeforeBrowse( CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, CefRefPtr<CefRequest> request, bool, bool ) override
	{
		return request->GetURL().ToString().compare( 0, 7, "file://" ) != 0;
	}

	void OnBeforeContextMenu( CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, CefRefPtr<CefContextMenuParams>, CefRefPtr<CefMenuModel> model ) override
	{
		model->Clear();
	}

	void OnLoadEnd( CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> frame, int ) override
	{
		if( frame->IsMain( ))
		{
			loaded = true;
			SendState();
		}
	}

	// each state holds only what has changed, none may get lost while the page loads
	void SendState()
	{
		if( !loaded || !browser || states.empty( ))
			return;
		browser->GetMainFrame()->ExecuteJavaScript( states, "", 0 );
		states.clear();
	}

	// false: the menu asks to stop
	bool Handle( const message_t &message )
	{
		if( message.type == MSG_RESIZE )
		{
			width = message.a > 0 && message.a <= MAX_WIDTH ? message.a : width;
			height = message.b > 0 && message.b <= MAX_HEIGHT ? message.b : height;
			if( browser )
				browser->GetHost()->WasResized();
		}
		else if( message.type == MSG_STATE )
		{
			states += "window.gameState && gameState(" + std::string( message.text, strnlen( message.text, sizeof( message.text ))) + ");";
			SendState();
		}
		if( !browser )
			return true;

		CefRefPtr<CefBrowserHost> host = browser->GetHost();
		CefMouseEvent mouse;
		mouse.x = message.a;
		mouse.y = message.b;
		mouse.modifiers = buttons;
		CefKeyEvent key;

		switch( message.type )
		{
		case MSG_MOUSE_MOVE:
			host->SendMouseMoveEvent( mouse, false );
			break;
		case MSG_MOUSE_BUTTON:
		{
			const bool right = ( message.c & 0xff ) == 2, down = ( message.c >> 8 ) != 0;
			const uint32_t flag = right ? EVENTFLAG_RIGHT_MOUSE_BUTTON : EVENTFLAG_LEFT_MOUSE_BUTTON;
			buttons = down ? buttons | flag : buttons & ~flag;
			mouse.modifiers = buttons;
			host->SendMouseClickEvent( mouse, right ? MBT_RIGHT : MBT_LEFT, !down, 1 );
			break;
		}
		case MSG_WHEEL:
			host->SendMouseWheelEvent( mouse, 0, message.c );
			break;
		case MSG_KEY:
			key.type = message.b ? KEYEVENT_RAWKEYDOWN : KEYEVENT_KEYUP;
			key.windows_key_code = message.a;
			host->SendKeyEvent( key );
			// Enter presses buttons only with its character
			if( message.a == 13 && message.b )
			{
				key.type = KEYEVENT_CHAR;
				key.character = key.unmodified_character = '\r';
				host->SendKeyEvent( key );
			}
			break;
		case MSG_CHAR:
			key.type = KEYEVENT_CHAR;
			key.windows_key_code = message.a;
			key.character = key.unmodified_character = (char16_t)message.a;
			host->SendKeyEvent( key );
			break;
		case MSG_VISIBLE:
			host->WasHidden( !message.a );
			break;
		}
		return true;
	}

	CefRefPtr<CefBrowser> browser;
	int width = 1280, height = 720;

private:
	// CEF gives premultiplied alpha, the engine blends with the plain color
	void Copy( const uint8_t *source, int w, const CefRect &rect )
	{
		uint8_t *target = reinterpret_cast<uint8_t *>( g_picture + 1 );
		for( int y = rect.y; y < rect.y + rect.height; y++ )
		{
			const uint8_t *in = source + ( (size_t)y * w + rect.x ) * 4;
			uint8_t *out = target + ( (size_t)y * w + rect.x ) * 4;
			for( int x = 0; x < rect.width; x++, in += 4, out += 4 )
			{
				const unsigned alpha = in[3];
				if( alpha == 0 || alpha == 255 )
					memcpy( out, in, 4 );
				else
				{
					for( int i = 0; i < 3; i++ )
						out[i] = (uint8_t)( in[i] >= alpha ? 255 : in[i] * 255 / alpha );
					out[3] = (uint8_t)alpha;
				}
			}
		}
	}

	std::string states;
	bool loaded = false;
	uint32_t buttons = 0;
	IMPLEMENT_REFCOUNTING( Menu );
};

// no network traffic of its own, no keyring of the desktop, no window
class App : public CefApp
{
public:
	void OnBeforeCommandLineProcessing( const CefString &, CefRefPtr<CefCommandLine> line ) override
	{
		for( const char *name : { "disable-background-networking", "disable-component-update", "disable-sync",
			"disable-domain-reliability", "no-pings", "use-mock-keychain", "disable-gpu", "disable-gpu-compositing" })
			line->AppendSwitch( name );
		line->AppendSwitchWithValue( "password-store", "basic" );
		line->AppendSwitchWithValue( "ozone-platform", "headless" );
		line->AppendSwitchWithValue( "host-resolver-rules", "MAP * ~NOTFOUND" );
	}
	IMPLEMENT_REFCOUNTING( App );
};

int main( int argc, char **argv )
{
	CefMainArgs args( argc, argv );
	CefRefPtr<App> app( new App );
	const int sub = CefExecuteProcess( args, app, nullptr );
	if( sub >= 0 )
		return sub;

	if( argc < 2 )
	{
		fprintf( stderr, "cefmenu is started by the game\n" );
		return 2;
	}
	// CEF writes the process title over argv
	const std::string page = argv[1];

	void *memory = mmap( nullptr, PICTURE_BYTES, PROT_READ | PROT_WRITE, MAP_SHARED, PICTURE_FD, 0 );
	if( memory == MAP_FAILED )
	{
		fprintf( stderr, "cefmenu: no shared memory, it is started by the game\n" );
		return 1;
	}
	g_picture = static_cast<picture_t *>( memory );
	// the processes of CEF must not keep the socket open
	fcntl( SOCKET_FD, F_SETFD, FD_CLOEXEC );
	fcntl( PICTURE_FD, F_SETFD, FD_CLOEXEC );

	CefSettings settings;
	settings.no_sandbox = true;
	settings.windowless_rendering_enabled = true;
	settings.log_severity = LOGSEVERITY_FATAL;
	const std::string cache = "/tmp/fusionxt-menu-" + std::to_string( getpid( ));
	CefString( &settings.root_cache_path ) = cache;
	if( !CefInitialize( args, settings, app, nullptr ))
		return 1;

	CefRefPtr<Menu> menu( new Menu );

	// the size comes first
	message_t message = {};
	if( recv( SOCKET_FD, &message, sizeof( message ), 0 ) >= (ssize_t)MESSAGE_HEADER )
		menu->Handle( message );

	CefWindowInfo window;
	window.SetAsWindowless( 0 );
	CefBrowserSettings browserSettings;
	browserSettings.windowless_frame_rate = 60;
	browserSettings.background_color = 0;	// transparent, the game is behind
	CefBrowserHost::CreateBrowser( window, menu, "file://" + page, browserSettings, nullptr, nullptr );

	for( ;; )
	{
		const ssize_t size = recv( SOCKET_FD, &message, sizeof( message ), MSG_DONTWAIT );
		if( size >= (ssize_t)MESSAGE_HEADER )
		{
			// only as much as the string is sent
			const size_t length = (size_t)size - MESSAGE_HEADER;
			message.text[length < sizeof( message.text ) ? length : sizeof( message.text ) - 1] = 0;
			menu->Handle( message );
			continue;
		}
		if( size == 0 || ( size < 0 && errno != EAGAIN && errno != EINTR ))
			break;
		CefDoMessageLoopWork();
		std::this_thread::sleep_for( std::chrono::milliseconds( 4 ));
	}

	if( menu->browser )
		menu->browser->GetHost()->CloseBrowser( true );
	for( int i = 0; i < 500 && menu->browser; i++ )
	{
		CefDoMessageLoopWork();
		std::this_thread::sleep_for( std::chrono::milliseconds( 4 ));
	}
	menu = nullptr;
	CefShutdown();
	const std::string remove = "rm -rf " + cache;
	return system( remove.c_str()) != 0;
}
