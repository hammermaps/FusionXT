/*
safe_string.h - copying and formatting into arrays of a fixed size
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once
#include <cstdarg>
#include <cstddef>
#include "stringlib.h"

// The destination has to be an array, its size is taken from it: a pointer does not
// compile. What does not fit is cut off, the result is always terminated.

template<size_t N> inline void Str_Copy( char (&dst)[N], const char *src )
{
	Q_strncpy( dst, src, N );
}

template<size_t N> inline void Str_Append( char (&dst)[N], const char *src )
{
	Q_strncat( dst, src, N );
}

#ifdef __GNUC__
__attribute__((format( printf, 3, 4 )))
#endif
inline int Str_Format( char *dst, size_t size, const char *format, ... )
{
	va_list args;
	va_start( args, format );
	const int length = Q_vsnprintf( dst, size, format, args );
	va_end( args );
	return length;	// -1 when cut off
}

// as Str_Format, the size is taken from the array
#define Str_Printf( dst, ... ) Str_Format( dst, sizeof( dst ) + Str_ArrayOnly( dst ), __VA_ARGS__ )

template<size_t N> constexpr size_t Str_ArrayOnly( char (&)[N] ) { return 0; }
