
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --
// --- Library Bases

// --
// --- AmigaOS4 Interfaces

#ifdef _AOS4_

#ifdef HAVE_ZLIB
struct ZLibBase * ZBase = NULL;
struct ZIFace *	  IZ	= NULL;
#endif // HAVE_ZLIB

#endif // _AOS4_

// --

S32
System_Startup ( struct Config * cfg )
{
	S32 retval;

	// --

	if ( DoVerbose > 2 )
	{
		SHELLBUF_PRINTF ( "System_Startup\n" );
	}

	// --

	retval = FALSE;

	// --

	if ( ! System_Init ( cfg ) )
	{
		goto bailout;
	}

	// --

	if ( ! GFX_Init ( cfg ) )
	{
		goto bailout;
	}

	// --- Open Timer

	if ( ! Timer_Init () )
	{
		goto bailout;
	}

	// -- Open ZLib

#ifdef HAVE_ZLIB

	if ( ! ZLib_Init ( cfg ) )
	{
		goto bailout;
	}

#endif // HAVE_ZLIB

#ifdef HAVE_JPEG
	if ( ZLib_Available () )
		RFBJPEGInit ();
#endif

	retval = TRUE;

bailout:

	return ( retval );
}

// --

void
System_Shutdown ( struct Config * cfg )
{
	PTR node;

	// --

	if ( DoVerbose > 2 )
	{
		SHELLBUF_PRINTF ( "System_Shutdown\n" );
	}

	// --

	while ( ( node = List_RemHead ( &KeyLoggerList ) ) )
	{
		mem_Free ( node );
	}

	while ( ( node = List_RemHead ( &LogStringList ) ) )
	{
		mem_Free ( node );
	}

	// -- Close Libraries and Devices

	Timer_Free ();

#ifdef HAVE_JPEG
	RFBJPEGFree ();
#endif

	// -- Close ZLib

#ifdef HAVE_ZLIB

	ZLib_Free ( cfg );

#endif // HAVE_ZLIB

	// --

	GFX_Free ( cfg );

	// --

	Config_Free ( cfg );
	System_Free ();

	// --
}

// --
