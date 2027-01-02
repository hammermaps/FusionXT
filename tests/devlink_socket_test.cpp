// g++ -std=c++17 -fsanitize=address,undefined tests/devlink_socket_test.cpp server/devlink_socket.cpp -o devlink_socket_test && ./devlink_socket_test
#include "../server/devlink_socket.h"
#include <arpa/inet.h>
#include <cassert>
#include <cerrno>
#include <cstdio>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

static constexpr int PORT = 27193;
static const char *TOKEN = "0123456789abcdef0123456789abcdef";

static int Connect( const std::string &first )
{
	const int s = socket( AF_INET, SOCK_STREAM, 0 );
	sockaddr_in address = {};
	address.sin_family = AF_INET;
	address.sin_port = htons( PORT );
	address.sin_addr.s_addr = htonl( INADDR_LOOPBACK );
	assert( connect( s, (sockaddr *)&address, sizeof( address )) == 0 );
	assert( send( s, first.data(), first.size(), 0 ) == (ssize_t)first.size( ));
	usleep( 20000 );
	return s;
}

static bool Closed( int s )
{
	char c;
	usleep( 20000 );
	const ssize_t received = recv( s, &c, 1, MSG_DONTWAIT );
	// closed with unread data is a reset
	return received == 0 || ( received < 0 && errno == ECONNRESET );
}

int main()
{
	CDevLinkSocket link;
	assert( !link.Listen( PORT, "short" ));
	assert( link.Listen( PORT, TOKEN ));

	// a web page posting to localhost
	int web = Connect( "POST / HTTP/1.1\r\nHost: localhost\r\n\r\n" );
	assert( !link.Poll( 0.0 ) && !link.Connected( ));
	assert( Closed( web ));
	close( web );

	// a silent connection is not kept
	int silent = Connect( "" );
	assert( !link.Poll( 1.0 ));
	link.Send( "secret" );
	assert( !link.Poll( 10.0 ));
	assert( Closed( silent ));	// closed without having got anything
	close( silent );

	int tool = Connect( std::string( TOKEN ) + "\n" );
	assert( link.Poll( 11.0 ) && link.Connected( ));
	assert( !link.Poll( 11.1 ));	// told once
	link.Send( "{\"type\":\"hello\"}" );
	char buffer[64] = {};
	usleep( 20000 );
	assert( recv( tool, buffer, sizeof( buffer ) - 1, 0 ) == 17 );
	assert( std::string( buffer ) == "{\"type\":\"hello\"}\n" );

	// a second tool is turned away, the first one stays
	int second = Connect( std::string( TOKEN ) + "\n" );
	link.Poll( 11.2 );
	assert( Closed( second ) && link.Connected( ));
	close( second );

	// a tool which does not read: nothing blocks, messages are dropped
	const std::string big( 100000, 'x' );
	for( int i = 0; i < 200; i++ )
		link.Send( big );
	assert( link.Dropped() > 0 && link.Connected( ));

	close( tool );
	usleep( 20000 );
	link.Poll( 12.0 );
	link.Send( big );	// must not end the program
	link.Poll( 12.1 );
	assert( !link.Connected( ));

	std::puts( "devlink socket test passed" );
	return 0;
}
