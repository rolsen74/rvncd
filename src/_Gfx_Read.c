
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2025 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

#if defined(_AOS4_) && defined(HAVE_GFX54)
#include "NovaDiff.h"
#endif

// --

static void mySetScreen( struct Config *cfg, struct Screen *scr );

// --
#define DO_OWN_CMP_CPY
#ifdef  DO_OWN_CMP_CPY

static inline U64 myMemCompare( U64 *buf2, U64 *buf1, U32 size )
{
U64 dirty;
U32 loop;
U32 rem;
U64 a;
U64 b;
U32 i;
U8 *s8;
U8 *d8;
U8 sa;
U8 sb;

	// 64bit memcmp + memcpy, with no if brance inside loop
	// Looks like we are hitting the bandwidth wall
	// atleast on a1222

	dirty	= 0;
	loop	= size / 8;
	rem		= size & 7;
	s8		= (U8 *)(buf1 + loop);
	d8		= (U8 *)(buf2 + loop);

	for( i=0 ; i<loop ; i++ )
	{
		a		 = buf1[i];
		b		 = buf2[i];
		dirty	|= a ^ b;
		buf2[i]	 = a;
	}

	// Handle remaning bytes 0-7
	for( i=0 ; i<rem ; i++ )
	{
		sa		 = s8[i];
		sb		 = d8[i];
		dirty	|= sa ^ sb;
		d8[i]	 = sa;
	}

	return( dirty );
}

#endif
// --

static void myCheckTile( struct Config *cfg, U32 pos )
{
//struct TileInfo *ti;
struct Screen *scr;
struct Screen *cur;
U8 *buf1;
U8 *buf2;
S32 stat;
S32 size;
U32 tilenr;
S32 lock;
S32 ts;

	// --

	if (( cfg->GfxRead_Screen_Adr == NULL )
	||	( cfg->GfxRead_Screen_Tiles <= pos )
	||	( cfg->GfxRead_Encode_Format == 0 )
	||	( cfg->GfxRead_Encode_FormatSize == 0 ))
	{
		goto bailout;
	}

	// --

	ts		= cfg->GfxRead_Screen_TileSize;
//	ti		= cfg->GfxRead_Screen_TileInfoBuffer;
	tilenr	= cfg->GfxRead_Screen_TileRandomBuffer[pos];
	buf1	= cfg->GfxRead_Screen_TileCheckBuffer;
	size	= cfg->GfxRead_Encode_FormatSize * ts * ts;
	buf2	= & cfg->GfxRead_Screen_ChunkyBuffer[ size * tilenr ];

	// -- Atleast try too see if the Screen still is there

	scr = cfg->GfxRead_Screen_Adr;

	lock = LockIBase( 0 );

	cur = IntuitionBase->FirstScreen;

	while( cur )
	{
		if ( scr == cur )
		{
			break;
		}
		else
		{
			cur = cur->NextScreen;
		}
	}

	UnlockIBase( lock );

	if ( ! cur )
	{
		mySetScreen( cfg, NULL );
		goto bailout;
	}

	// --

	myGet_Screen_Tile( cfg, scr, tilenr, buf1, size );

	// --
{
//	struct VNCTimeVal start;
//	struct VNCTimeVal stop;
//	GetSysTime( (PTR) & start );


	ObtainSemaphore( & cfg->GfxRead_Screen_Sema );

	#ifdef DO_OWN_CMP_CPY
	stat = myMemCompare( (PTR) buf2, (PTR) buf1, (U32) size ) ? 1 : 0;
	#else
	stat = memcmp( buf2, buf1, size ) ? 1 : 0;
	#endif

	if ( stat )
	{
		#ifndef DO_OWN_CMP_CPY
		memcpy( buf2, buf1, size ) ;
		#endif

		cfg->GfxRead_Screen_TileArrayBuffer[tilenr] = 0x80;
	}
	else
	{
		if ( cfg->GfxRead_Screen_TileArrayBuffer[tilenr] >= 0 )
		{
			 cfg->GfxRead_Screen_TileArrayBuffer[tilenr]++;
		}
	}

	ReleaseSemaphore( & cfg->GfxRead_Screen_Sema );


//	GetSysTime( (PTR) & stop );

//	SubTime( (PTR) & stop, (PTR) & start );

//	static U64 __aa = 0;
//	static U64 __bb = 0;
//	__aa += stop.Microseconds;
//	__bb += 1;

//	DEBUGPRINTF( DebugPrintF( "GfxRipper : %06lld : %06ld : %ld\n", __aa/__bb, stop.Microseconds, stat );
}



	// --

bailout:

	return;
}

// --

static S32 myTileCheck( struct Config *cfg )
{
PTR buf;
S32 size;
S32 err;

	err = TRUE;

	if ( cfg->GfxRead_Screen_TileCheckBuffer )
	{
		#ifdef _AOS4_
		UnlockMem( cfg->GfxRead_Screen_TileCheckBuffer, cfg->GfxRead_Screen_TileCheckSize );
		#endif
		FreeVec( cfg->GfxRead_Screen_TileCheckBuffer );
		cfg->GfxRead_Screen_TileCheckBuffer = NULL;
	}

	// 1x Tile chunky .. max 256x256x4
	size = cfg->GfxRead_Screen_TileSize * cfg->GfxRead_Screen_TileSize * 4;

	#ifdef _AOS4_

	buf = AllocVecTags( size,
		AVT_PhysicalAlignment, 4096,
		AVT_Contiguous, TRUE,
		AVT_Alignment, 4096,
		AVT_Lock, TRUE,
		TAG_END
	);

	#else

	buf = AllocVec( size, MEMF_ANY );

	#endif

	if ( ! buf )
	{
		Log_PrintF( cfg, LOGTYPE_Error, "1: Error allocating memory. (%ld Bytes)", size );
		goto bailout;
	}

	cfg->GfxRead_Screen_TileCheckSize = size;
	cfg->GfxRead_Screen_TileCheckBuffer = buf;

	// Allocate full-width tile-row strip buffer for batched ReadPixelArray + multicore diff
	if ( cfg->GfxRead_Screen_StripBuffer )
	{
		#ifdef _AOS4_
		UnlockMem( cfg->GfxRead_Screen_StripBuffer, cfg->GfxRead_Screen_StripSize );
		#endif
		FreeVec( cfg->GfxRead_Screen_StripBuffer );
		cfg->GfxRead_Screen_StripBuffer = NULL;
		cfg->GfxRead_Screen_StripSize = 0;
	}

	{
		S32 strip_size = cfg->GfxRead_Screen_TileWidth * cfg->GfxRead_Screen_TileSize * cfg->GfxRead_Screen_TileSize * 4;
		if ( strip_size > 0 )
		{
			#ifdef _AOS4_
			PTR sbuf = AllocVecTags( strip_size,
				AVT_PhysicalAlignment, 4096,
				AVT_Contiguous, TRUE,
				AVT_Alignment, 4096,
				AVT_Lock, TRUE,
				TAG_END
			);
			#else
			PTR sbuf = AllocVec( strip_size, MEMF_ANY );
			#endif
			if ( sbuf )
			{
				cfg->GfxRead_Screen_StripSize = strip_size;
				cfg->GfxRead_Screen_StripBuffer = sbuf;
			}
		}
	}

	err = FALSE;

bailout:

	return( err );
}

// --

static void myCheckStrip( struct Config *cfg, U32 row )
{
struct Screen *scr;
struct Screen *cur;
struct TileInfo *ti;
S32 strip_stride;
S32 strip_w;
S32 strip_h;
S32 strip_y;
S32 lock;
S32 ts;

	if (( cfg->GfxRead_Screen_Adr == NULL )
	||	( cfg->GfxRead_Screen_StripBuffer == NULL )
	||	( (U32)cfg->GfxRead_Screen_TileHeight <= row )
	||	( cfg->GfxRead_Encode_Format == 0 )
	||	( cfg->GfxRead_Encode_FormatSize == 0 ))
	{
		return;
	}

	ts = cfg->GfxRead_Screen_TileSize;
	ti = & cfg->GfxRead_Screen_TileInfoBuffer[ row * cfg->GfxRead_Screen_TileWidth ];
	strip_y = ti->Y;
	strip_h = ti->H;
	strip_w = ( cfg->GfxRead_Screen_ViewMode == VIEWMODE_View ) ? cfg->GfxRead_Screen_ViewWidth : cfg->GfxRead_Screen_PageWidth;
	if ( strip_w > ( cfg->GfxRead_Screen_TileWidth * ts ))
	{
		strip_w = cfg->GfxRead_Screen_TileWidth * ts;
	}
	strip_stride = cfg->GfxRead_Screen_TileWidth * ts * cfg->GfxRead_Encode_FormatSize;

	scr = cfg->GfxRead_Screen_Adr;

	lock = LockIBase( 0 );
	cur = IntuitionBase->FirstScreen;
	while( cur )
	{
		if ( scr == cur )
		{
			break;
		}
		cur = cur->NextScreen;
	}
	UnlockIBase( lock );

	if ( ! cur )
	{
		mySetScreen( cfg, NULL );
		return;
	}

	myGet_Screen_Strip( cfg, scr, strip_y, strip_w, strip_h, cfg->GfxRead_Screen_StripBuffer, strip_stride );

	ObtainSemaphore( & cfg->GfxRead_Screen_Sema );
	WorkerPool_RunStripDiff( cfg, cfg->GfxRead_Screen_StripBuffer, strip_stride, row );
	ReleaseSemaphore( & cfg->GfxRead_Screen_Sema );
}

// --

// Read Hold Screen
static void myReadHoleScreen( struct Config *cfg )
{
U32 cnt;

	if ( cfg->GfxRead_Screen_StripBuffer )
	{
		for( cnt=0 ; cnt<(U32)cfg->GfxRead_Screen_TileHeight ; cnt++ )
		{
			myCheckStrip( cfg, cnt );
		}
	}
	else
	{
		for( cnt=0 ; cnt<cfg->GfxRead_Screen_Tiles ; cnt++ )
		{
			myCheckTile( cfg, cnt );
		}
	}
}

// --

static S32 myScreenChunky( struct Config *cfg )
{
PTR buf;
S32 size;
S32 err;

	err = TRUE;

	if ( cfg->GfxRead_Screen_ChunkyBuffer )
	{
		#ifdef _AOS4_
		UnlockMem( cfg->GfxRead_Screen_ChunkyBuffer, cfg->GfxRead_Screen_ChunkySize );
		#endif
		FreeVec( cfg->GfxRead_Screen_ChunkyBuffer );
		cfg->GfxRead_Screen_ChunkyBuffer = NULL;
	}

	// We may allocate more memory than the screen use
	// to fit the tiles.. and those border tiles need zero memory

	size = (( cfg->GfxRead_Screen_TileWidth  * cfg->GfxRead_Screen_TileSize ) * 
			( cfg->GfxRead_Screen_TileHeight * cfg->GfxRead_Screen_TileSize ) * ( 4 ));

	#ifdef _AOS4_

	buf = AllocVecTags( size,
		AVT_PhysicalAlignment, 4096,
		AVT_Contiguous, TRUE,
		AVT_Alignment, 4096,
		AVT_Clear, 0,
		AVT_Lock, TRUE,
		TAG_END
	);

	#else

	buf = AllocVec( size, MEMF_ANY | MEMF_CLEAR );

	#endif

	if ( ! buf )
	{
		Log_PrintF( cfg, LOGTYPE_Error, "2: Error allocating memory. (%ld Bytes)", size );
		goto bailout;
	}

	cfg->GfxRead_Screen_ChunkySize = size;
	cfg->GfxRead_Screen_ChunkyBuffer = buf;

	err = FALSE;

bailout:

	return( err );
}

// --

static S32 myTileArray( struct Config *cfg )
{
PTR buf;
S32 size;
S32 err;

	err = TRUE;

	if ( cfg->GfxRead_Screen_TileArrayBuffer )
	{
		mem_Free( cfg->GfxRead_Screen_TileArrayBuffer );
		cfg->GfxRead_Screen_TileArrayBuffer = NULL;
	}

	size = cfg->GfxRead_Screen_Tiles;

	buf = mem_AllocClr( size * sizeof( S8 ));

	if ( buf == NULL )
	{
		Log_PrintF( cfg, LOGTYPE_Error, "3: Error allocating memory. (%ld Bytes)", size );
		goto bailout;
	}

	cfg->GfxRead_Screen_TileArrayBuffer = buf;

	err = FALSE;

bailout:

	return( err );
}

// --

static S32 myTilesInfo( struct Config *cfg )
{
struct TileInfo *ti;
S32 error;
S32 size;
S32 pos;
S32 ts;
S32 xx;
S32 yy;
S32 x;
S32 y;
S32 w;
S32 h;
S32 c;

	error = TRUE;

	if ( cfg->GfxRead_Screen_TileInfoBuffer )
	{
		mem_Free( cfg->GfxRead_Screen_TileInfoBuffer );
		cfg->GfxRead_Screen_TileInfoBuffer = NULL;
	}

	size = cfg->GfxRead_Screen_Tiles;

	ti = mem_Alloc( size * sizeof( struct TileInfo ));

	if ( ! ti )
	{
		Log_PrintF( cfg, LOGTYPE_Error, "4: Error allocating memory. (%ld Bytes)", size * sizeof( struct TileInfo ));
		goto bailout;
	}

	cfg->GfxRead_Screen_TileInfoBuffer = ti;

	// --

	pos = 0;

	ts = cfg->GfxRead_Screen_TileSize;

	for( yy=0 ; yy < cfg->GfxRead_Screen_TileHeight ; yy++ )
	{
		for( xx=0 ; xx < cfg->GfxRead_Screen_TileWidth ; xx++, pos++ )
		{
			x = ts * xx;
			y = ts * yy;
			w = ts;
			h = ts;
			c = FALSE;

			if ( x + ts > cfg->GfxRead_Screen_PageWidth )
			{
				w = ts - ( x + ts - cfg->GfxRead_Screen_PageWidth );
				c = TRUE;
			}

			if ( y + ts > cfg->GfxRead_Screen_PageHeight )
			{
				h = ts - ( y + ts - cfg->GfxRead_Screen_PageHeight );
				c = TRUE;
			}

			ti[pos].X = x;
			ti[pos].Y = y;
			ti[pos].W = w;
			ti[pos].H = h;
			ti[pos].C = c;
		}
	}

	// --

	error = FALSE;

bailout:

	return( error );
}

// --

static S32 myRandomizeTiles( struct Config *cfg )
{
S32 *buf;
S32 *rnd;
S32 offset;
S32 error;
S32 size;
S32 pos;
S32 val;
S32 i;

	error = TRUE;

	size = cfg->GfxRead_Screen_TileWidth * cfg->GfxRead_Screen_TileHeight;

	if ( cfg->GfxRead_Screen_TileRandomBuffer )
	{
		mem_Free( cfg->GfxRead_Screen_TileRandomBuffer );
		cfg->GfxRead_Screen_TileRandomBuffer = NULL;
	}

	buf = mem_Alloc( size * sizeof( S32 ));

	if ( buf == NULL )
	{
		Log_PrintF( cfg, LOGTYPE_Error, "5: Error allocating memory. (%ld Bytes)", size * sizeof( S32 ));
		goto bailout;
	}

	cfg->GfxRead_Screen_TileRandomBuffer = buf;

	// --

	/**/ if ( cfg->cfg_Active_Settings.TileScanMethod == SCANMethod_Linear )
	{
		for( i=0 ; i<size ; i++ )
		{
			buf[i] = i;
		}
	}
	else // ( cfg->cfg_Active_Settings.TileScanMethod == SCANMethod_Random )
	{
		rnd = mem_Alloc( size * sizeof( S32 ));

		if ( rnd == NULL )
		{
			Log_PrintF( cfg, LOGTYPE_Error, "6: Error allocating memory. (%ld Bytes)", size * sizeof( S32 ));
			goto bailout;
		}

		for( i=0 ; i<size ; i++ )
		{
			rnd[i] = i;
		}

		pos = 0;

		for( i=size ; i > 0 ; i-- )
		{
			offset = rand() % i;

			val = rnd[offset];

			buf[pos++] = val;

			memmove( & rnd[offset], &rnd[offset+1], ( i - offset - 1 ) * sizeof( S32 ) );
		}

		mem_Free( rnd );
	}

	// --

	error = FALSE;

bailout:

	return( error );
}

// --

static void mySetScreen( struct Config *cfg, struct Screen *scr )
{
//U32 modeid;
//U32 pixfmt;
S32 err;

	ObtainSemaphore( & cfg->GfxRead_Screen_Sema );

	err = TRUE;

	if ( scr == NULL )
	{
		cfg->GfxRead_Screen_Adr			= NULL;
		cfg->GfxRead_Screen_PageWidth	= 0;
		cfg->GfxRead_Screen_PageHeight	= 0;
		cfg->GfxRead_Screen_ViewWidth	= 0;
		cfg->GfxRead_Screen_ViewHeight	= 0;
		cfg->GfxRead_Screen_Format		= VNCPix_Unknown;
		cfg->GfxRead_Screen_TileWidth	= 0;
		cfg->GfxRead_Screen_TileHeight	= 0;
		cfg->GfxRead_Screen_Tiles		= 0;

		if ( cfg->GfxRead_Screen_StripBuffer )
		{
			#ifdef _AOS4_
			UnlockMem( cfg->GfxRead_Screen_StripBuffer, cfg->GfxRead_Screen_StripSize );
			#endif
			FreeVec( cfg->GfxRead_Screen_StripBuffer );
			cfg->GfxRead_Screen_StripBuffer = NULL;
			cfg->GfxRead_Screen_StripSize = 0;
		}

		if ( cfg->GfxRead_Screen_TileCheckBuffer )
		{
			#ifdef _AOS4_
			UnlockMem( cfg->GfxRead_Screen_TileCheckBuffer, cfg->GfxRead_Screen_TileCheckSize );
			#endif
			FreeVec( cfg->GfxRead_Screen_TileCheckBuffer );
			cfg->GfxRead_Screen_TileCheckBuffer = NULL;
		}

		if ( cfg->GfxRead_Screen_ChunkyBuffer )
		{
			#ifdef _AOS4_
			UnlockMem( cfg->GfxRead_Screen_ChunkyBuffer, cfg->GfxRead_Screen_ChunkySize );
			#endif
			FreeVec( cfg->GfxRead_Screen_ChunkyBuffer );
			cfg->GfxRead_Screen_ChunkyBuffer = NULL;
		}

		if ( cfg->GfxRead_Screen_TileArrayBuffer )
		{
			mem_Free( cfg->GfxRead_Screen_TileArrayBuffer );
			cfg->GfxRead_Screen_TileArrayBuffer = NULL;
		}

		if ( cfg->GfxRead_Screen_TileInfoBuffer )
		{
			mem_Free( cfg->GfxRead_Screen_TileInfoBuffer );
			cfg->GfxRead_Screen_TileInfoBuffer = NULL;
		}

		if ( cfg->GfxRead_Screen_TileRandomBuffer )
		{
			mem_Free( cfg->GfxRead_Screen_TileRandomBuffer );
			cfg->GfxRead_Screen_TileRandomBuffer = NULL;
		}

		if ( cfg->GfxRead_PubScreenAdr )
		{
			UnlockPubScreen( NULL, cfg->GfxRead_PubScreenAdr );
			cfg->GfxRead_PubScreenAdr = NULL;
		}

		#if defined(_AOS4_) && defined(HAVE_GFX54)
		NovaDiff_SetScreen( cfg, NULL, 0, 0, 0, 0, 0 );
		#endif

		mySetEncoding_Format( cfg, VNCPix_Unknown );

		err = FALSE;
	}
	else
	{
		// Sets:
		//  cfg->GfxRead_Screen_Adr
		//  cfg->GfxRead_Screen_PageWidth
		//  cfg->GfxRead_Screen_PageHeight
		//  cfg->GfxRead_Screen_ModeID
		//  cfg->GfxRead_Screen_Format
		//  cfg->GfxRead_Screen_ViewWidth
		//  cfg->GfxRead_Screen_ViewHeight
		myUpdate_Screen_Info( cfg, scr );

		// ############################################

		cfg->GfxRead_Screen_ViewMode	= cfg->cfg_Active_Settings.ScreenViewMode;

		if (( cfg->GfxRead_Screen_ViewMode == VIEWMODE_View ) && ( cfg->GfxRead_Screen_ModeID ))
		{
			cfg->GfxRead_Screen_TileWidth	= ( cfg->GfxRead_Screen_ViewWidth  + cfg->GfxRead_Screen_TileSize - 1 ) / cfg->GfxRead_Screen_TileSize;
			cfg->GfxRead_Screen_TileHeight	= ( cfg->GfxRead_Screen_ViewHeight + cfg->GfxRead_Screen_TileSize - 1 ) / cfg->GfxRead_Screen_TileSize;
			cfg->GfxRead_Screen_Tiles		= ( cfg->GfxRead_Screen_TileWidth  * cfg->GfxRead_Screen_TileHeight );
		}
		else
		{
			// if we don't have the ModeID, force Page mode
			cfg->GfxRead_Screen_ViewMode	= VIEWMODE_Page;
			cfg->GfxRead_Screen_TileWidth	= ( cfg->GfxRead_Screen_PageWidth  + cfg->GfxRead_Screen_TileSize - 1 ) / cfg->GfxRead_Screen_TileSize;
			cfg->GfxRead_Screen_TileHeight	= ( cfg->GfxRead_Screen_PageHeight + cfg->GfxRead_Screen_TileSize - 1 ) / cfg->GfxRead_Screen_TileSize;
			cfg->GfxRead_Screen_Tiles		= ( cfg->GfxRead_Screen_TileWidth  * cfg->GfxRead_Screen_TileHeight );
		}

		if ( myRandomizeTiles( cfg ))
		{
			goto bailout;
		}

		if ( myTilesInfo( cfg ))
		{
			goto bailout;
		}

		if ( myTileArray( cfg ))
		{
			goto bailout;
		}

		if ( myScreenChunky( cfg ))
		{
			goto bailout;
		}

		if ( myTileCheck( cfg ))
		{
			goto bailout;
		}

		mySetEncoding_Format( cfg, cfg->GfxRead_Screen_Format );

		// Must be after SetEncoding
		myReadHoleScreen( cfg );

		#if defined(_AOS4_) && defined(HAVE_GFX54)
		if ( cfg->cfg_Active_Settings.ShaderRegionDetect )
		{
			S32 capW = ( cfg->GfxRead_Screen_ViewMode == VIEWMODE_View ) ? cfg->GfxRead_Screen_ViewWidth  : cfg->GfxRead_Screen_PageWidth;
			S32 capH = ( cfg->GfxRead_Screen_ViewMode == VIEWMODE_View ) ? cfg->GfxRead_Screen_ViewHeight : cfg->GfxRead_Screen_PageHeight;
			NovaDiff_SetScreen( cfg, scr, capW, capH,
				cfg->GfxRead_Screen_TileWidth, cfg->GfxRead_Screen_TileHeight, cfg->GfxRead_Screen_TileSize );
		}
		#endif

		err = FALSE;
	}

bailout:

	if (( err ) && ( scr ))
	{
		mySetScreen( cfg, NULL );
	}

	ReleaseSemaphore( & cfg->GfxRead_Screen_Sema );
}

// --

static void myDetectScrChange( struct Config *cfg )
{
struct Screen *scr;
S32 lock;
S32 w;
S32 h;

	// --

// cfg->GfxRead_Screen_SupportChange = 1;

	if ( ! cfg->cfg_Active_Settings.FollowFrontScreen )
	{
		if ( cfg->GfxRead_PubScreenAdr == NULL )
		{
			cfg->GfxRead_PubScreenAdr = LockPubScreen( NULL );
		}

		scr = cfg->GfxRead_PubScreenAdr;
	}
	else
	{
		if ( cfg->GfxRead_PubScreenAdr )
		{
			UnlockPubScreen( NULL, cfg->GfxRead_PubScreenAdr );
			cfg->GfxRead_PubScreenAdr = NULL;
		}

		// --

		lock = LockIBase( 0 );

		scr = IntuitionBase->FirstScreen;

		UnlockIBase( lock );

		if (( scr )
		&&	( ! cfg->cfg_DesktopSize )
		&&	( cfg->NetSend_ClientWidth > 0 )
		&&	( cfg->NetSend_ClientHeight > 0 )
		&&	(( scr->Width != cfg->NetSend_ClientWidth ) || ( scr->Height != cfg->NetSend_ClientHeight )))
		{
			// Client does not support DesktopSize: keep current screen if valid,
			// otherwise fall back to default public screen if its size matches.
			goto bailout;
		}
	}

	// --

	w = ( scr ) ? scr->Width  : 0;
	h = ( scr ) ? scr->Height : 0;

	if (( cfg->GfxRead_Screen_Adr == scr )
	&&	( cfg->GfxRead_Screen_PageWidth	== w )
	&&	( cfg->GfxRead_Screen_PageHeight == h ))
	{
		goto bailout;
	}

	// --

	mySetScreen( cfg, scr );

	#ifdef __RVNCD_GUI_H__
	myGUI_PxlFmtRefresh( cfg );
	#endif // __RVNCD_GUI_H__

	// --

bailout:

	return;
}

// --

static void myProcess_Main( struct Config *cfg )
{
S32 delay;
U32 wait;
U32 mask;
S32 pos;

	delay = 0;
	pos = 0;

	cfg->GfxRead_Screen_SupportChange = TRUE;

	wait = NET_EXIT_SIGNAL;

	while( TRUE )  
	{
		mask = CheckSignal( wait );

		if ((( mask & ( NET_EXIT_SIGNAL )) == ( NET_EXIT_SIGNAL )) && ( cfg->GfxRead_Exit ))
		{
			break;
		}

		if ( cfg->UserCount ) 
		{
			myDetectScrChange( cfg );

			// Clear after ScrChange
			cfg->cfg_UserConnectSignal = FALSE;

			if ( cfg->GfxRead_Screen_Adr )
			{
				#if defined(_AOS4_) && defined(HAVE_GFX54)
				S32 nova_rc = ( cfg->cfg_Active_Settings.ShaderRegionDetect ) ? NovaDiff_Step( cfg, cfg->GfxRead_Screen_Adr ) : 0;
				if ( nova_rc > 0 )
				{
					if ( cfg->GfxRead_DelayFrequency )
					{
						Delay( ( nova_rc > 1 ) ? 1 : 4 );
					}
				}
				else
				#endif
				if ( cfg->GfxRead_Screen_StripBuffer )
				{
					if (( --pos < 0 ) || ( (U32)pos >= (U32)cfg->GfxRead_Screen_TileHeight ))
					{
						pos = cfg->GfxRead_Screen_TileHeight - 1;
					}

					myCheckStrip( cfg, (U32)pos );

					if ( cfg->GfxRead_DelayFrequency )
					{
						delay += cfg->GfxRead_Screen_TileWidth;

						if ( cfg->GfxRead_DelayFrequency <= delay )
						{
							Delay( 2 );
							delay = 0;
						}
					}
				}
				else
				{
					if (( --pos < 0 ) || ( (U32)pos >= cfg->GfxRead_Screen_Tiles ))
					{
						pos = cfg->GfxRead_Screen_Tiles - 1;
					}

					myCheckTile( cfg, pos );

					if ( cfg->GfxRead_DelayFrequency )
					{
						delay++;

						if ( cfg->GfxRead_DelayFrequency <= delay )
						{
							Delay( 2 );
							delay = 0;
						}
					}
				}
			}
			else
			{
				Delay( 25 );
			}
		}
		else
		{
			if ( cfg->GfxRead_Screen_Adr )
			{
				mySetScreen( cfg, NULL );
			}

			cfg->cfg_UserDisconnectSignal = FALSE;
			Delay( 2 );
			pos = 0;
		}
	}
}

// --

static S32 myProcess_Init( struct Config *cfg )
{
S32 retval;

	retval = FALSE;

	WorkerPool_Init( cfg );

	#if defined(_AOS4_) && defined(HAVE_GFX54)
	if ( cfg->cfg_Active_Settings.ShaderRegionDetect )
	{
		NovaDiff_Init( cfg );
	}
	#endif

	retval = TRUE;

//bailout:

	return( retval );
}

// --

static void myProcess_Free( struct Config *cfg )
{
	#if defined(_AOS4_) && defined(HAVE_GFX54)
	NovaDiff_Free( cfg );
	#endif

	WorkerPool_Free( cfg );

	// --
	// Free Screen Resources
	mySetScreen( cfg, NULL );
}

// --

static void myServerProcess( void )
{
struct StartMessage *sm;
struct Config *Config;
struct Task *Parent;
struct Task *Self;
S32 stat;

	//--------

	Self = FindTask( NULL );

	while( TRUE )
	{
		sm = Self->tc_UserData;

		if ( sm )
		{
			break;
		}

		Delay( 2 );
	}

	Parent = NULL;
	Config = sm->Config;

	//--------

	Config->GfxRead_Exit = NULL;
	Config->cfg_GfxReadStatus = PROCESS_Starting;

	stat = myProcess_Init( Config );

	if ( stat )
	{
		Config->GfxRead_Task = Self;
		Config->cfg_GfxReadStatus = PROCESS_Running;

		// Set signal after Status
		Process_ReplyStart( sm, TRUE );

		// --

		SetTaskPri( Self, PRI_GFX );
		myProcess_Main( Config );
		SetTaskPri( Self, PRI_SHUTDOWN );

		// --

		Parent = Process_BeginCleanup( & Config->cfg_GfxReadStatus, & Config->GfxRead_Task, & Config->GfxRead_Exit );
	}

	myProcess_Free( Config );

	Config->cfg_GfxReadStatus = PROCESS_Stopped;

	//--------

	if ( ! stat )
	{
		Process_ReplyStart( sm, FALSE );
	}
	else if ( Parent )
	{
		Forbid();
		Signal( Parent, SIGBREAKF_CTRL_F );
	}
}

// --

S32 myStart_Gfx_Read( struct Config *cfg )
{
struct StartMessage msg;
struct Process *process;
S32 error;
S32 signal;

	error = TRUE;

	if ( DoVerbose > 2 )
	{
		SHELLBUF_PRINTF( "myStart_Gfx_Read\n" );
	}

	// 0 = off, 1 = starting, 2 = running, 3 = shutting down

	while(( cfg->cfg_GfxReadStatus == PROCESS_Starting ) 
	||	  ( cfg->cfg_GfxReadStatus == PROCESS_Stopping ))
	{
		Delay( 2 );
	}

	if ( cfg->cfg_GfxReadStatus == PROCESS_Stopped )
	{
		signal = AllocSignal( -1 );
		if ( signal < 0 )
		{
			return( TRUE );
		}
		msg.Parent = FindTask( NULL );
		msg.Signal = 1UL << signal;
		msg.Config = cfg;

		#ifdef _AOS4_

		process = CreateNewProcTags(
			NP_Name,		"rVNCd : Gfx Read Process",
			NP_Priority,	PRI_STARTUP,
			NP_Entry,		myServerProcess,
			NP_Child,		TRUE,
			NP_UserData,	& msg,
			TAG_END
		);

		#else

		process = CreateNewProcTags(
			NP_Name,		"rVNCd : Gfx Read Process",
			NP_Priority,	PRI_STARTUP,
			NP_Entry,		myServerProcess,
			TAG_END
		);

		#endif

		if ( process )
		{
			#ifndef _AOS4_
			process->pr_Task.tc_UserData = & msg;
			#endif

			Wait( msg.Signal );
			error = ! msg.Started;
		}
		FreeSignal( signal );
	}
	else if ( cfg->cfg_GfxReadStatus == PROCESS_Running )
	{
		error = FALSE;
	}

	return( error );
}

// --

void myStop_Gfx_Read( struct Config *cfg )
{
	#ifdef DEBUG
	if ( cfg->UserCount > 0 )
	{
		SHELLBUF_PRINTF( "\n##\n## WARNING User(s) %d still connected\n##\n\n", cfg->UserCount );
		Delay( 2 );
	}
	#endif

	Process_Stop( & cfg->cfg_GfxReadStatus, & cfg->GfxRead_Task, & cfg->GfxRead_Exit, NULL, "GfxRead" );
}

// --
