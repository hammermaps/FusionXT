/*
hud_text.h - text of the HUD with line breaks
Copyright (C) 2026 PrimeXT contributors
Derived from halflife-featureful, Half Life 1 SDK license (LICENSES/Half-Life-1-SDK.txt):
Half Life 1 SDK Copyright(c) Valve Corp. Free distribution only.
SPDX-License-Identifier: LicenseRef-Half-Life-1-SDK
*/

#pragma once
#include <string>
#include <vector>

int HudText_Width( const std::string &text );
int HudText_LineHeight( void );
// breaks at spaces and at the line ends of the text
std::vector<std::string> HudText_Split( const std::string &text, int maxWidth );
void HudText_Draw( int x, int y, const std::string &text, int r, int g, int b );
// for the HUD font, which draws single bytes: with con_charset cp1252 the accented letters of
// UTF-8 become one byte each, else the text stays as it is
std::string HudText_SingleByte( const std::string &utf8 );
bool HudText_ReadFile( const std::string &path, std::string &text );
