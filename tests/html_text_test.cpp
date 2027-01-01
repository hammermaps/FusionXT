// g++ -std=c++17 -fsanitize=address,undefined tests/html_text_test.cpp client/html_text.cpp -o html_text_test && ./html_text_test
#include "../client/html_text.h"
#include <cassert>
#include <cstdlib>
#include <iostream>

static int Measure( const std::string &text )
{
	return (int)text.size() * 10;
}

static std::string Text( const html::Line &line )
{
	std::string result;
	for( const html::Piece &piece : line.pieces )
		result += "[" + piece.text + "]";
	return result;
}

int main()
{
	assert( html::IsHtml( "\xEF\xBB\xBF\n <HTML>x" ) && html::IsHtml( "<!DOCTYPE html>" ));
	assert( !html::IsHtml( "Use <b> for bold" ) && !html::IsHtml( "" ));

	const auto blocks = html::Parse( "<html><head><title>no</title><style>p{}</style></head><body>"
		"<h1>Title</h1><p>one  <b>two</b>\nthree &amp; &lt;four&gt; &auml;&#65;</p><!-- <p>no</p> -->"
		"<ul><li>first</li><li><font color=\"#f00\">second</font></li></ul><ol><li>a</ol><hr>"
		"<center><img src=\"sprites/a.spr\" width=32></center><script>alert('<p>')</script></body></html>" );
	assert( blocks.size() == 7 );
	assert( blocks[0].heading == 1 && blocks[0].runs[0].text == "Title" );
	assert( blocks[1].runs.size() == 6 && blocks[1].runs[1].style.bold && blocks[1].runs[1].text == " two" );
	assert( blocks[2].marker == "-" && blocks[2].indent == 1 && blocks[3].runs[0].style.color == 0xFF0000 );
	assert( blocks[4].marker == "1." && blocks[5].kind == html::Kind::Rule );
	assert( blocks[6].kind == html::Kind::Image && blocks[6].center && blocks[6].width == 32 );
	assert( html::PlainText( blocks ) == "Title\none two three & <four> \xC3\xA4" "A\n- first\n- second\n1. a\n----\n" );

	// line breaks, words of one style are joined
	auto lines = html::Layout( html::Parse( "<p>aaaa bbbb <b>cccc</b> dddd</p>" ), 100, 20, Measure );
	assert( lines.size() == 2 && Text( lines[0] ) == "[aaaa bbbb]" && Text( lines[1] ) == "[cccc][dddd]" );
	assert( lines[1].pieces[1].x == 50 );

	// no space where the text has none
	lines = html::Layout( html::Parse( "<p>ab<b>cd</b></p>" ), 100, 20, Measure );
	assert( lines.size() == 1 && lines[0].pieces[1].x == 20 );

	lines = html::Layout( html::Parse( "<center>ab</center><br><p style='x: 1; color: red'>c</p>" ), 100, 20, Measure );
	assert( lines.size() == 3 && lines[0].pieces[0].x == 40 && lines[1].pieces.empty() && lines[2].pieces[0].style.color == 0xFF4030 );

	// broken input must neither crash nor hang
	const std::string seeds = "<html><ul><li><b x=\"y'>&#99999999;&;<<</ p><img src=><!--<h9></ol></ol>";
	std::srand( 1 );
	for( int round = 0; round < 20000; round++ )
	{
		std::string text;
		for( int i = std::rand() % 60; i > 0; i-- )
			text += seeds[std::rand() % seeds.size()];
		html::Layout( html::Parse( text ), 1 + std::rand() % 50, 10, Measure );
	}
	std::cout << "html_text ok\n";
	return 0;
}
