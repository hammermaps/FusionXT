/*
cefprobe.cpp - draws a page with CEF into a buffer and measures it
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later

cefprobe <page.html> <picture.ppm> [width height seconds]
No window and no display: the same way the menu would be drawn into a texture.
*/
#include "include/cef_app.h"
#include "include/cef_client.h"
#include "include/cef_render_handler.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

static double Now( void )
{
	return std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now().time_since_epoch()).count();
}

// proportional set size of this process and its children, shared pages counted once
static void Memory( int &processes, double &megabytes, double &cpuSeconds )
{
	cpuSeconds = 0.0;
	processes = 0;
	megabytes = 0.0;
	std::vector<int> wanted = { getpid() };
	for( size_t i = 0; i < wanted.size(); i++ )
	{
		DIR *dir = opendir( "/proc" );
		while( dirent *entry = readdir( dir ))
		{
			const int pid = atoi( entry->d_name );
			if( pid <= 0 )
				continue;
			char path[64], line[512];
			snprintf( path, sizeof( path ), "/proc/%d/stat", pid );
			if( FILE *f = fopen( path, "r" ))
			{
				const char *end = fgets( line, sizeof( line ), f ) ? strrchr( line, ')' ) : nullptr;
				int parent = 0;
				if( end && sscanf( end + 1, " %*c %d", &parent ) == 1 && parent == wanted[i] )
					wanted.push_back( pid );
				fclose( f );
			}
		}
		closedir( dir );
	}
	for( int pid : wanted )
	{
		char path[64], line[512];
		snprintf( path, sizeof( path ), "/proc/%d/stat", pid );
		if( FILE *f = fopen( path, "r" ))
		{
			const char *end = fgets( line, sizeof( line ), f ) ? strrchr( line, ')' ) : nullptr;
			unsigned long user = 0, system = 0;
			if( end && sscanf( end + 1, " %*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu", &user, &system ) == 2 )
				cpuSeconds += double( user + system ) / sysconf( _SC_CLK_TCK );
			fclose( f );
		}
		snprintf( path, sizeof( path ), "/proc/%d/smaps_rollup", pid );
		if( FILE *f = fopen( path, "r" ))
		{
			long kb;
			while( fgets( line, sizeof( line ), f ))
				if( sscanf( line, "Pss: %ld", &kb ) == 1 )
					megabytes += kb / 1024.0;
			fclose( f );
			processes++;
		}
	}
}

class Probe : public CefClient, public CefRenderHandler, public CefLifeSpanHandler
{
public:
	Probe( int width, int height ) : width( width ), height( height ) {}

	CefRefPtr<CefRenderHandler> GetRenderHandler() override { return this; }
	CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
	void GetViewRect( CefRefPtr<CefBrowser>, CefRect &rect ) override { rect = CefRect( 0, 0, width, height ); }

	void OnPaint( CefRefPtr<CefBrowser>, PaintElementType type, const RectList &dirty, const void *buffer, int w, int h ) override
	{
		if( type != PET_VIEW )
			return;
		const double start = Now();
		picture.assign( (const unsigned char *)buffer, (const unsigned char *)buffer + (size_t)w * h * 4 );
		copyTime += Now() - start;
		if( !paints++ )
			firstPaint = Now();
		for( const CefRect &r : dirty )
			dirtyPixels += (double)r.width * r.height;
	}
	void OnAfterCreated( CefRefPtr<CefBrowser> b ) override { browser = b; }
	void OnBeforeClose( CefRefPtr<CefBrowser> ) override { browser = nullptr; closed = true; }

	int width, height, paints = 0;
	bool closed = false;
	double firstPaint = 0.0, copyTime = 0.0, dirtyPixels = 0.0;
	std::vector<unsigned char> picture;
	CefRefPtr<CefBrowser> browser;
	IMPLEMENT_REFCOUNTING( Probe );
};

// no network traffic of its own, no keyring of the desktop, no display
class App : public CefApp
{
public:
	void OnBeforeCommandLineProcessing( const CefString &process, CefRefPtr<CefCommandLine> line ) override
	{
		for( const char *name : { "disable-background-networking", "disable-component-update", "disable-sync",
			"disable-domain-reliability", "no-pings", "use-mock-keychain", "disable-gpu", "disable-gpu-compositing" })
			line->AppendSwitch( name );
		line->AppendSwitchWithValue( "password-store", "basic" );
		line->AppendSwitchWithValue( "ozone-platform", "headless" );
		// every name resolves to nothing: only files of the disk
		line->AppendSwitchWithValue( "host-resolver-rules", "MAP * ~NOTFOUND" );
	}
	IMPLEMENT_REFCOUNTING( App );
};

static void Run( Probe *probe, double milliseconds )
{
	for( const double end = Now() + milliseconds; Now() < end; )
	{
		CefDoMessageLoopWork();
		std::this_thread::sleep_for( std::chrono::milliseconds( 2 ));
	}
}

int main( int argc, char **argv )
{
	const double start = Now();
	CefMainArgs args( argc, argv );
	CefRefPtr<App> app( new App );
	const int sub = CefExecuteProcess( args, app, nullptr );
	if( sub >= 0 )
		return sub;

	if( argc < 3 )
	{
		fprintf( stderr, "cefprobe <page.html> <picture.ppm> [width height seconds]\n" );
		return 2;
	}
	// CEF writes the process title over argv
	const std::string page = argv[1], picturePath = argv[2];
	const int width = argc > 3 ? atoi( argv[3] ) : 1280;
	const int height = argc > 4 ? atoi( argv[4] ) : 720;
	const double seconds = argc > 5 ? atof( argv[5] ) : 5.0;

	CefSettings settings;
	settings.no_sandbox = true;
	settings.windowless_rendering_enabled = true;
	settings.log_severity = LOGSEVERITY_ERROR;
	char cache[64];
	snprintf( cache, sizeof( cache ), "/tmp/cefprobe-%d", getpid());
	CefString( &settings.root_cache_path ) = cache;

	if( !CefInitialize( args, settings, app, nullptr ))
	{
		fprintf( stderr, "CefInitialize failed\n" );
		return 1;
	}
	const double initialized = Now();

	CefRefPtr<Probe> probe( new Probe( width, height ));
	CefWindowInfo window;
	window.SetAsWindowless( 0 );
	CefBrowserSettings browserSettings;
	browserSettings.windowless_frame_rate = 60;
	CefBrowserHost::CreateBrowser( window, probe, "file://" + page, browserSettings, nullptr, nullptr );

	while( !probe->paints && Now() - initialized < 20000.0 )
		Run( probe.get(), 2.0 );
	Run( probe.get(), 1000.0 );	// let the page settle
	const int paintsBefore = probe->paints;
	const double copyBefore = probe->copyTime, dirtyBefore = probe->dirtyPixels;
	int processes;
	double megabytes, cpuBefore, cpuAfter;
	Memory( processes, megabytes, cpuBefore );
	const double measure = Now();
	Run( probe.get(), seconds * 1000.0 );
	const double span = ( Now() - measure ) / 1000.0;
	const int frames = probe->paints - paintsBefore;

	Memory( processes, megabytes, cpuAfter );

	printf( "initialize      %7.0f ms\n", initialized - start );
	printf( "first picture   %7.0f ms after start\n", probe->paints ? probe->firstPaint - start : -1.0 );
	printf( "pictures        %7.1f per second\n", frames / span );
	if( frames )
	{
		printf( "copy of picture %7.2f ms\n", ( probe->copyTime - copyBefore ) / frames );
		printf( "changed area    %7.1f %%\n", ( probe->dirtyPixels - dirtyBefore ) / frames / ( (double)width * height ) * 100.0 );
	}
	// includes the loop of the probe, which runs every 2 ms
	printf( "cpu             %7.0f %% of one core\n", ( cpuAfter - cpuBefore ) / span * 100.0 );
	printf( "memory          %7.0f MB in %d processes\n", megabytes, processes );

	if( !probe->picture.empty( ))
	{
		if( FILE *f = fopen( picturePath.c_str(), "wb" ))
		{
			fprintf( f, "P6\n%d %d\n255\n", width, height );
			for( size_t i = 0; i < probe->picture.size(); i += 4 )
			{
				const unsigned char rgb[3] = { probe->picture[i + 2], probe->picture[i + 1], probe->picture[i] };
				fwrite( rgb, 1, 3, f );
			}
			fclose( f );
		}
	}

	if( probe->browser )
		probe->browser->GetHost()->CloseBrowser( true );
	for( const double end = Now() + 5000.0; !probe->closed && Now() < end; )
		Run( probe.get(), 2.0 );
	probe = nullptr;
	CefShutdown();
	std::string remove = std::string( "rm -rf " ) + cache;
	return system( remove.c_str()) != 0;
}
