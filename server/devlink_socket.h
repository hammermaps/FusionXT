/*
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

// A TCP port on 127.0.0.1 for one tool, normally the map editor. The tool sends the token in its
// first line, everything after that goes from the game to the tool, one message per line.
// Nothing ever blocks: messages for a tool which reads too slowly are dropped.
// Kept free of game headers, those do not get along with the ones of the system.
class CDevLinkSocket
{
public:
	~CDevLinkSocket() { Close(); }

	bool Listen( int port, const std::string &token );
	void Close();

	// accepts and reads. Returns true once for every tool which has just shown the token.
	bool Poll( double time );

	bool Connected() const { return m_authorized; }
	void Send( const std::string &line );
	unsigned Dropped() const { return m_dropped; }

private:
	void DropClient();
	void Flush();

	static constexpr size_t MAX_PENDING = 1 << 20;
	static constexpr double AUTH_TIME = 5.0;	// seconds for the token

	intptr_t m_listen = -1;
	intptr_t m_client = -1;
	bool m_authorized = false;
	double m_accepted = 0.0;
	unsigned m_dropped = 0;
	std::string m_token;
	std::string m_input;
	std::string m_output;
};
