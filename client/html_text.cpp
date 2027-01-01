/*
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "html_text.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>

namespace html
{
static constexpr size_t MAX_NESTING = 32;
static constexpr int MAX_IMAGE_SIZE = 2048;

static std::string Lower( std::string text )
{
	for( char &c : text )
		c = (char)std::tolower( (unsigned char)c );
	return text;
}

bool IsHtml( const std::string &text )
{
	size_t start = text.compare( 0, 3, "\xEF\xBB\xBF" ) ? 0 : 3;
	while( start < text.size() && std::isspace( (unsigned char)text[start] ))
		start++;
	const std::string begin = Lower( text.substr( start, 14 ));
	return !begin.compare( 0, 5, "<html" ) || !begin.compare( 0, 14, "<!doctype html" );
}

static void AppendUtf8( std::string &out, unsigned long code )
{
	if( code < 0x80 )
		out += (char)code;
	else if( code < 0x800 )
	{
		out += (char)( 0xC0 | ( code >> 6 ));
		out += (char)( 0x80 | ( code & 0x3F ));
	}
	else if( code < 0x10000 )
	{
		out += (char)( 0xE0 | ( code >> 12 ));
		out += (char)( 0x80 | (( code >> 6 ) & 0x3F ));
		out += (char)( 0x80 | ( code & 0x3F ));
	}
}

// "&name;" at text[pos], moves pos behind it
static bool ReadEntity( const std::string &text, size_t &pos, std::string &out )
{
	static const std::map<std::string, unsigned long> NAMES =
	{
		{ "amp", '&' }, { "lt", '<' }, { "gt", '>' }, { "quot", '"' }, { "apos", '\'' }, { "nbsp", 0xA0 }, { "copy", 0xA9 },
		{ "auml", 0xE4 }, { "ouml", 0xF6 }, { "uuml", 0xFC }, { "Auml", 0xC4 }, { "Ouml", 0xD6 }, { "Uuml", 0xDC }, { "szlig", 0xDF },
		{ "euro", 0x20AC }, { "bull", 0x2022 },
	};
	const size_t end = text.find( ';', pos + 1 );
	if( end == std::string::npos || end - pos > 10 )
		return false;

	const std::string name = text.substr( pos + 1, end - pos - 1 );
	unsigned long code = 0;
	if( name.size() > 1 && name[0] == '#' )
		code = name[1] == 'x' || name[1] == 'X' ? std::strtoul( name.c_str() + 2, nullptr, 16 ) : std::strtoul( name.c_str() + 1, nullptr, 10 );
	else if( const auto it = NAMES.find( name ); it != NAMES.end( ))
		code = it->second;
	if( code < 32 || code > 0xFFFF )
		return false;
	AppendUtf8( out, code );
	pos = end + 1;
	return true;
}

static int ParseColor( const std::string &value )
{
	static const std::map<std::string, int> NAMES =
	{
		{ "black", 0x000000 }, { "white", 0xFFFFFF }, { "gray", 0x808080 }, { "grey", 0x808080 }, { "silver", 0xC0C0C0 },
		{ "red", 0xFF4030 }, { "green", 0x40C040 }, { "lime", 0x40FF40 }, { "blue", 0x4080FF }, { "yellow", 0xFFE040 },
		{ "orange", 0xFF8A24 }, { "cyan", 0x40E0E0 }, { "aqua", 0x40E0E0 }, { "magenta", 0xE040E0 }, { "purple", 0xA060E0 },
	};
	const std::string name = Lower( value );
	if( const auto it = NAMES.find( name ); it != NAMES.end( ))
		return it->second;
	if( name.empty() || name[0] != '#' || ( name.size() != 4 && name.size() != 7 )
		|| name.find_first_not_of( "0123456789abcdef", 1 ) != std::string::npos )
		return -1;

	const long number = std::strtol( name.c_str() + 1, nullptr, 16 );
	if( name.size() == 7 )
		return (int)number;
	return (int)((( number >> 8 ) * 0x11 ) << 16 | ((( number >> 4 ) & 15 ) * 0x11 ) << 8 | ( number & 15 ) * 0x11 );
}

using Attributes = std::map<std::string, std::string>;

// the part of a tag behind its name
static Attributes ReadAttributes( const std::string &text )
{
	Attributes result;
	size_t pos = 0;
	const auto space = [&]() { while( pos < text.size() && ( std::isspace( (unsigned char)text[pos] ) || text[pos] == '/' )) pos++; };

	for( space(); pos < text.size(); space( ))
	{
		const size_t start = pos;
		while( pos < text.size() && text[pos] != '=' && !std::isspace( (unsigned char)text[pos] ) && text[pos] != '/' )
			pos++;
		const std::string name = Lower( text.substr( start, pos - start ));
		std::string value;

		while( pos < text.size() && std::isspace( (unsigned char)text[pos] ))
			pos++;
		if( pos < text.size() && text[pos] == '=' )
		{
			for( pos++; pos < text.size() && std::isspace( (unsigned char)text[pos] ); pos++ ) {}
			if( pos < text.size() && ( text[pos] == '"' || text[pos] == '\'' ))
			{
				const size_t end = std::min( text.find( text[pos], pos + 1 ), text.size( ));
				value = text.substr( pos + 1, end - pos - 1 );
				pos = end + 1;
			}
			else
			{
				const size_t from = pos;
				while( pos < text.size() && !std::isspace( (unsigned char)text[pos] ))
					pos++;
				value = text.substr( from, pos - from );
			}
		}
		if( !name.empty( ))
			result[name] = value;
	}
	return result;
}

static int Number( const Attributes &attributes, const char *name )
{
	const auto it = attributes.find( name );
	return it == attributes.end() ? 0 : std::clamp( std::atoi( it->second.c_str( )), 0, MAX_IMAGE_SIZE );
}

// the colour of "color" or of style="color: ..."
static int TagColor( const Attributes &attributes )
{
	if( const auto it = attributes.find( "color" ); it != attributes.end( ))
		return ParseColor( it->second );
	const auto style = attributes.find( "style" );
	if( style == attributes.end( ))
		return -1;

	std::string rest = Lower( style->second );
	rest.erase( std::remove( rest.begin(), rest.end(), ' ' ), rest.end( ));
	for( size_t start = 0; start < rest.size( ); )
	{
		const size_t end = std::min( rest.find( ';', start ), rest.size( ));
		if( !rest.compare( start, 6, "color:" ))
			return ParseColor( rest.substr( start + 6, end - start - 6 ));
		start = end + 1;
	}
	return -1;
}

class Parser
{
public:
	std::vector<Block> Run_( const std::string &text );
private:
	struct Open
	{
		std::string	name;
		Style		style;
		bool		center;
		int			heading;
	};

	void Flush( void );
	void AddText( const std::string &text );
	void Tag( const std::string &name, bool closing, const Attributes &attributes );

	std::vector<Block> m_blocks;
	Block m_block;
	std::vector<Open> m_open;
	std::vector<int> m_lists;	// next number, 0 for <ul>
	bool m_space = false;	// white space was seen
};

void Parser::Flush( void )
{
	if( !m_block.runs.empty() || !m_block.marker.empty( ))
		m_blocks.push_back( m_block );
	m_block = Block();
	m_space = false;
}

void Parser::AddText( const std::string &text )
{
	const Open current = m_open.empty() ? Open{ "", Style(), false, 0 } : m_open.back();
	if( m_block.runs.empty( ))
	{
		m_block.center = current.center;
		m_block.heading = current.heading;
		m_block.indent = (int)m_lists.size();
		m_space = false;
	}
	m_block.runs.push_back({ ( m_space ? " " : "" ) + text, current.style });
	m_space = false;
}

void Parser::Tag( const std::string &name, bool closing, const Attributes &attributes )
{
	const bool heading = name.size() == 2 && name[0] == 'h' && name[1] >= '1' && name[1] <= '6';
	const bool block = heading || name == "p" || name == "div" || name == "center" || name == "ul" || name == "ol" || name == "li"
		|| name == "tr" || name == "table" || name == "body";

	if( name == "br" )
	{
		if( m_block.runs.empty( ))
			m_blocks.push_back( Block());	// an empty line
		else Flush();
		return;
	}
	if( name == "hr" )
	{
		Flush();
		Block rule;
		rule.kind = Kind::Rule;
		m_blocks.push_back( rule );
		return;
	}
	if( name == "img" )
	{
		Flush();
		Block image;
		image.kind = Kind::Image;
		image.center = !m_open.empty() && m_open.back().center;
		image.width = Number( attributes, "width" );
		image.height = Number( attributes, "height" );
		const auto source = attributes.find( "src" );
		if( source != attributes.end( ))
		{
			image.source = source->second;
			m_blocks.push_back( image );
		}
		return;
	}
	if(( name == "td" || name == "th" ) && !closing )
	{
		if( !m_block.runs.empty( ))
			m_block.runs.push_back({ "   ", Style() });
		return;
	}

	if( block )
		Flush();
	if( name == "ul" || name == "ol" )
	{
		if( closing && !m_lists.empty( ))
			m_lists.pop_back();
		else if( !closing && m_lists.size() < MAX_NESTING )
			m_lists.push_back( name == "ol" ? 1 : 0 );
	}

	if( closing )
	{
		for( size_t i = m_open.size(); i-- > 0; )
		{
			if( m_open[i].name == name )
			{
				m_open.resize( i );
				break;
			}
		}
		return;
	}

	if( name == "li" )
	{
		m_block.indent = std::max<int>( (int)m_lists.size(), 1 );
		m_block.marker = m_lists.empty() || !m_lists.back() ? "-" : std::to_string( m_lists.back()++ ) + ".";
	}
	if( m_open.size() >= MAX_NESTING )
		return;

	Open next = m_open.empty() ? Open{ "", Style(), false, 0 } : m_open.back();
	next.name = name;
	if( name == "b" || name == "strong" )
		next.style.bold = true;
	else if( name == "i" || name == "em" )
		next.style.italic = true;
	else if( name == "u" || name == "a" )
		next.style.underline = true;
	else if( name == "center" )
		next.center = true;
	else if( heading )
		next.heading = std::min( name[1] - '0', 3 );
	else if( name != "font" && name != "span" && name != "div" && name != "p" && name != "body" )
		return;	// unknown tags are left out, their text stays

	if( const auto align = attributes.find( "align" ); align != attributes.end( ))
		next.center = Lower( align->second ) == "center";
	const int color = TagColor( attributes );
	if( color >= 0 )
		next.style.color = color;
	m_open.push_back( next );
}

std::vector<Block> Parser::Run_( const std::string &text )
{
	std::string word;
	const auto endWord = [&]()
	{
		if( !word.empty( ))
			AddText( word );
		word.clear();
	};

	for( size_t pos = text.compare( 0, 3, "\xEF\xBB\xBF" ) ? 0 : 3; pos < text.size(); )
	{
		const char c = text[pos];
		const char next = pos + 1 < text.size() ? text[pos + 1] : 0;
		if( c == '<' && ( std::isalpha( (unsigned char)next ) || next == '/' || next == '!' ))
		{
			if( !text.compare( pos, 4, "<!--" ))
			{
				const size_t end = text.find( "-->", pos + 4 );
				pos = end == std::string::npos ? text.size() : end + 3;
				continue;
			}
			// ">" may be inside a quoted value
			size_t end = pos + 1;
			for( char quote = 0; end < text.size() && ( quote || text[end] != '>' ); end++ )
			{
				if( quote )
					quote = text[end] == quote ? 0 : quote;
				else if(( text[end] == '"' || text[end] == '\'' ) && text[end - 1] == '=' )
					quote = text[end];
			}
			const bool closing = next == '/';
			size_t start = pos + ( closing ? 2 : 1 ), stop = start;
			while( stop < end && ( std::isalnum( (unsigned char)text[stop] ) || text[stop] == '!' ))
				stop++;
			const std::string name = Lower( text.substr( start, stop - start ));
			endWord();
			pos = end + 1;

			if( name == "head" || name == "script" || name == "style" || name == "title" )
			{
				if( closing )
					continue;
				// nothing of it is shown
				const std::string close = "</" + name;
				size_t found = pos;
				while( found < text.size() && Lower( text.substr( found, close.size( ))) != close )
					found++;
				pos = std::min( text.find( '>', found ), text.size( )) + 1;
				continue;
			}
			Tag( name, closing, ReadAttributes( text.substr( stop, end - stop )));
		}
		else if( std::isspace( (unsigned char)c ))
		{
			endWord();
			m_space = true;
			pos++;
		}
		else if( c != '&' || !ReadEntity( text, pos, word ))
		{
			word += c;
			pos++;
		}
	}
	endWord();
	Flush();
	return m_blocks;
}

std::vector<Block> Parse( const std::string &text )
{
	return Parser().Run_( text );
}

static bool SameStyle( const Style &a, const Style &b )
{
	return a.color == b.color && a.bold == b.bold && a.italic == b.italic && a.underline == b.underline;
}

std::vector<Line> Layout( const std::vector<Block> &blocks, int maxWidth, int indentWidth, const Measure &measure )
{
	std::vector<Line> lines;
	for( const Block &block : blocks )
	{
		if( block.kind != Kind::Text )
		{
			Line line;
			line.kind = block.kind;
			line.source = block.source;
			line.width = std::min( block.width ? block.width : maxWidth, maxWidth );
			line.height = block.height;
			line.x = block.center ? ( maxWidth - ( block.width ? line.width : 0 )) / 2 : 0;
			lines.push_back( line );
			continue;
		}

		// headings get room above them
		if( block.heading && !lines.empty() && !( lines.back().kind == Kind::Text && lines.back().pieces.empty( )))
			lines.push_back( Line());

		const int left = std::min( block.indent * indentWidth, maxWidth / 2 );
		Line line;
		line.heading = block.heading;
		if( !block.marker.empty( ))
			line.pieces.push_back({ block.marker, Style(), std::max( left - measure( block.marker + " " ), 0 ), measure( block.marker ) });

		int end = left;	// of the last piece
		bool empty = true, space = false;
		const auto finish = [&]()
		{
			if( block.center )
			{
				for( Piece &piece : line.pieces )
					piece.x += std::max(( maxWidth - end ) / 2, 0 );
			}
			lines.push_back( line );
			line.pieces.clear();
			end = left;
			empty = true;
		};

		for( const Run &run : block.runs )
		{
			for( size_t start = 0; start < run.text.size( ); )
			{
				if( run.text[start] == ' ' )
				{
					space = true;
					start++;
					continue;
				}
				const size_t stop = std::min( run.text.find( ' ', start ), run.text.size( ));
				const std::string word = run.text.substr( start, stop - start );
				start = stop;

				const std::string gap = space && !empty ? " " : "";
				Piece *last = empty ? nullptr : &line.pieces.back();
				if( last && SameStyle( last->style, run.style ))
				{
					const std::string longer = last->text + gap + word;
					const int width = measure( longer );
					if( last->x + width <= maxWidth )
					{
						last->text = longer;
						last->width = width;
						end = last->x + width;
						space = false;
						continue;
					}
					finish();
				}
				else if( last && end + measure( gap + word ) > maxWidth )
					finish();

				const int x = end + ( empty ? 0 : measure( gap ));
				const int width = measure( word );
				line.pieces.push_back({ word, run.style, x, width });
				end = x + width;
				empty = false;
				space = false;
			}
		}
		if( !empty || !line.pieces.empty() || block.runs.empty( ))
			finish();
	}
	return lines;
}

std::string PlainText( const std::vector<Block> &blocks )
{
	std::string result;
	for( const Block &block : blocks )
	{
		if( block.kind == Kind::Rule )
			result += "----";
		if( !block.marker.empty( ))
			result += block.marker + " ";
		for( const Run &run : block.runs )
			result += run.text;
		if( block.kind != Kind::Image )
			result += '\n';
	}
	return result;
}
}
