
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

#ifdef HAVE_ZLIB

// --

#include "rVNCd.h"

// --

S32
ZLib_Init ( struct Config * cfg UNUSED )
{
#ifdef _AOS4_
	ZBase = (PTR)OpenLibrary ( "z.library", 53 );
	if ( ZBase )
		IZ = (PTR)GetInterface ( (PTR)ZBase, "main", 1, NULL );

	if ( ! IZ )
	{
		Log_PrintF ( cfg, LOGTYPE_Warning, "Error opening z.library (v53), Disabling support" );
	}

#endif
	return TRUE;
}

// --

void
ZLib_Free ( struct Config * cfg UNUSED )
{
#ifdef _AOS4_
	if ( IZ )
	{
		DropInterface ( (PTR)IZ );
		IZ = NULL;
	}

	if ( ZBase )
	{
		CloseLibrary ( (PTR)ZBase );
		ZBase = NULL;
	}
#endif
}

// --

void
ZLib_Cleanup ( struct Config * cfg )
{
	if ( cfg->cfg_ServerTightAvailable )
	{
		DeflateEnd ( &cfg->cfg_tightStream );
		cfg->cfg_ServerTightAvailable = FALSE;
	}
	cfg->cfg_TightJPEGQuality = 0;
	cfg->cfg_TightNoZlib	  = FALSE;
	if ( cfg->cfg_ServerZRLEAvailable )
	{
		DeflateEnd ( &cfg->cfg_zrleStream );
		cfg->cfg_ServerZRLEAvailable = FALSE;
	}
	if ( cfg->cfg_ServerZLibAvailable )
	{
		DeflateEnd ( &cfg->cfg_zStream );
		cfg->cfg_ServerZLibAvailable = FALSE;
	}
}

// --

void
ZLib_Setup ( struct Config * cfg )
{
	cfg->cfg_TightCompressionLevel = Z_DEFAULT_COMPRESSION;
	if ( ! ZLib_Available () )
	{
		return;
	}

	if ( cfg->cfg_Active_Settings.ZLib && ! cfg->cfg_ServerZLibAvailable )
	{
		// Use fast compression (level 2) to reduce CPU bottleneck on Amiga CPUs
		cfg->cfg_ServerZLibAvailable = DeflateInit ( &cfg->cfg_zStream, 2 ) == Z_OK;
		if ( ! cfg->cfg_ServerZLibAvailable )
		{
			Log_PrintF ( cfg, LOGTYPE_Error, "Failed to initialize the Zlib encoding stream" );
		}
	}
	if ( cfg->cfg_Active_Settings.ZRLE && ! cfg->cfg_ServerZRLEAvailable )
	{
		cfg->cfg_ServerZRLEAvailable = DeflateInit ( &cfg->cfg_zrleStream, Z_DEFAULT_COMPRESSION ) == Z_OK;
	}
	if ( cfg->cfg_Active_Settings.Tight && ! cfg->cfg_ServerTightAvailable )
	{
		cfg->cfg_ServerTightAvailable = DeflateInit ( &cfg->cfg_tightStream, Z_DEFAULT_COMPRESSION ) == Z_OK;
		cfg->cfg_TightStreamLevel	  = Z_DEFAULT_COMPRESSION;
	}
}

// --

#endif // HAVE_ZLIB
