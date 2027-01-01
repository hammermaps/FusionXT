/*
Copyright (C) 2027 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include <functional>
#include <string>
#include <vector>

// A small part of HTML for text windows of the HUD (message boxes, message of the day).
// Nothing is loaded from elsewhere and nothing is run: the text may come from a foreign server.
namespace html
{
struct Style
{
	int		color = -1;	// 0xRRGGBB, -1: the colour of the window
	bool	bold = false;
	bool	italic = false;
	bool	underline = false;
};

struct Run
{
	std::string	text;	// UTF-8, may begin or end with one space
	Style		style;
};

enum class Kind
{
	Text,
	Rule,
	Image
};

struct Block	// a paragraph
{
	Kind		kind = Kind::Text;
	int			heading = 0;	// 1-3
	bool		center = false;
	int			indent = 0;	// level of lists
	std::string	marker;	// of a list entry
	std::vector<Run> runs;
	std::string	source;	// of an image
	int			width = 0, height = 0;	// of an image, 0: its own size
};

struct Piece
{
	std::string	text;
	Style		style;
	int			x = 0;	// from the left of the window
	int			width = 0;
};

struct Line
{
	Kind		kind = Kind::Text;
	int			heading = 0;
	std::vector<Piece> pieces;
	std::string	source;
	int			x = 0, width = 0, height = 0;	// of an image
};

using Measure = std::function<int( const std::string & )>;

// the text begins with <html> or <!DOCTYPE html>
bool IsHtml( const std::string &text );
std::vector<Block> Parse( const std::string &text );
std::vector<Line> Layout( const std::vector<Block> &blocks, int maxWidth, int indentWidth, const Measure &measure );
// without the formatting, one line per paragraph
std::string PlainText( const std::vector<Block> &blocks );
}
