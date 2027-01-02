/*
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "devlink_socket.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace
{
#ifdef _WIN32
using socket_t = SOCKET;
bool Valid( intptr_t s ) { return s != -1; }
void CloseSocket( intptr_t s ) { closesocket( (socket_t)s ); }
bool WouldBlock() { return WSAGetLastError() == WSAEWOULDBLOCK; }
bool MakeNonBlocking( socket_t s ) { u_long on = 1; return ioctlsocket( s, FIONBIO, &on ) == 0; }
constexpr int SEND_FLAGS = 0;
#else
using socket_t = int;
bool Valid( intptr_t s ) { return s >= 0; }
void CloseSocket( intptr_t s ) { close( (int)s ); }
bool WouldBlock() { return errno == EWOULDBLOCK || errno == EAGAIN || errno == EINTR; }
bool MakeNonBlocking( socket_t s ) { return fcntl( s, F_SETFL, fcntl( s, F_GETFL, 0 ) | O_NONBLOCK ) == 0; }
#ifdef MSG_NOSIGNAL
constexpr int SEND_FLAGS = MSG_NOSIGNAL;	// a closed tool must not end the game
#else
constexpr int SEND_FLAGS = 0;
#endif
#endif
}

bool CDevLinkSocket::Listen( int port, const std::string &token )
{
	Close();
	// a short token could be guessed
	if( port <= 0 || port > 65535 || token.size() < 16 )
		return false;

#ifdef _WIN32
	WSADATA data;
	if( WSAStartup( MAKEWORD( 2, 2 ), &data ) != 0 )
		return false;
#endif
	const socket_t s = socket( AF_INET, SOCK_STREAM, IPPROTO_TCP );
#ifdef _WIN32
	if( s == INVALID_SOCKET )
		return false;
#else
	if( s < 0 )
		return false;
	const int on = 1;
	setsockopt( s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof( on ));
#endif

	sockaddr_in address = {};
	address.sin_family = AF_INET;
	address.sin_port = htons( (uint16_t)port );
	address.sin_addr.s_addr = htonl( INADDR_LOOPBACK );	// never reachable from outside

	if( bind( s, (const sockaddr *)&address, sizeof( address )) != 0 || listen( s, 1 ) != 0 || !MakeNonBlocking( s ))
	{
		CloseSocket( (intptr_t)s );
		return false;
	}
	m_listen = (intptr_t)s;
	m_token = token;
	return true;
}

void CDevLinkSocket::Close()
{
	DropClient();
	if( Valid( m_listen ))
		CloseSocket( m_listen );
	m_listen = -1;
}

void CDevLinkSocket::DropClient()
{
	if( Valid( m_client ))
		CloseSocket( m_client );
	m_client = -1;
	m_authorized = false;
	m_input.clear();
	m_output.clear();
}

bool CDevLinkSocket::Poll( double time )
{
	if( !Valid( m_listen ))
		return false;

	const socket_t accepted = accept( (socket_t)m_listen, nullptr, nullptr );
#ifdef _WIN32
	if( accepted != INVALID_SOCKET )
#else
	if( accepted >= 0 )
#endif
	{
		// one tool at a time
		if( Valid( m_client ) || !MakeNonBlocking( accepted ))
			CloseSocket( (intptr_t)accepted );
		else
		{
			m_client = (intptr_t)accepted;
			m_accepted = time;
			m_dropped = 0;
		}
	}

	if( !Valid( m_client ))
		return false;

	bool justAuthorized = false;
	char buffer[256];
	for( ;; )
	{
		const int received = (int)recv( (socket_t)m_client, buffer, sizeof( buffer ), 0 );
		if( received == 0 || ( received < 0 && !WouldBlock( )))
		{
			DropClient();
			return false;
		}
		if( received < 0 )
			break;
		if( m_authorized )
			continue;	// nothing to receive yet

		m_input.append( buffer, received );
		const size_t end = m_input.find( '\n' );
		if( end != std::string::npos )
		{
			// anything else, like a web page posting to localhost, is turned away
			if( m_input.compare( 0, end, m_token ) != 0 )
			{
				DropClient();
				return false;
			}
			m_authorized = justAuthorized = true;
			m_input.clear();
		}
		else if( m_input.size() > m_token.size( ))
		{
			DropClient();
			return false;
		}
	}

	if( !m_authorized && ( time - m_accepted > AUTH_TIME || time < m_accepted ))
		DropClient();

	Flush();
	return justAuthorized && m_authorized;
}

void CDevLinkSocket::Send( const std::string &line )
{
	if( !m_authorized )
		return;
	if( m_output.size() + line.size() + 1 > MAX_PENDING )
	{
		m_dropped++;
		return;
	}
	m_output += line;
	m_output += '\n';
	Flush();
}

void CDevLinkSocket::Flush()
{
	while( Valid( m_client ) && !m_output.empty( ))
	{
		const int sent = (int)send( (socket_t)m_client, m_output.data(), (int)m_output.size(), SEND_FLAGS );
		if( sent > 0 )
			m_output.erase( 0, sent );
		else
		{
			if( sent < 0 && !WouldBlock( ))
				DropClient();
			return;
		}
	}
}
