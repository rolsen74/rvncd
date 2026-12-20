
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --

#ifdef SHOW_WORK_TILE
U32 TileOOO = 0;
#endif

static enum UpdateStat
SendDesktopSize ( struct Config * cfg, U16 width, U16 height, S32 denied )
{
	S32 extended   = cfg->cfg_ExtendedDesktopSize;
	U32 encoding   = extended ? RFB_EXT_DESKTOP_SIZE : (U32)-223;
	U8	update[36] = { 0,
					   0,
					   0,
					   1,
					   0,
					   denied,
					   0,
					   denied,
					   width >> 8,
					   width,
					   height >> 8,
					   height,
					   encoding >> 24,
					   encoding >> 16,
					   encoding >> 8,
					   encoding,
					   1,
					   0,
					   0,
					   0,
					   0,
					   0,
					   0,
					   0,
					   0,
					   0,
					   0,
					   0,
					   width >> 8,
					   width,
					   height >> 8,
					   height,
					   0,
					   0,
					   0,
					   0 };
	if ( Tile_SendBuffer_Send ( cfg, update, extended ? sizeof ( update ) : 16 ) || Tile_SendBuffer_Flush ( cfg ) )
	{
		return ( US_Error );
	}
	if ( denied )
	{
		return ( US_Okay );
	}

	cfg->NetSend_CopyLength		   = 0;
	cfg->NetSend_ClientWidth	   = width;
	cfg->NetSend_ClientHeight	   = height;
	cfg->NetSend_ScreenCurrentTile = 0;
	return ( US_Okay );
}

enum UpdateStat
NewDesktopResize_Msg ( struct Config * cfg )
{
	if ( ! cfg->cfg_ExtendedDesktopSize )
	{
		return ( US_Okay );
	}
	return ( SendDesktopSize ( cfg, cfg->NetSend_ClientWidth, cfg->NetSend_ClientHeight, TRUE ) );
}

static enum UpdateStat
SendUpdate ( struct Config * cfg, struct UpdateNode * un )
{
	struct GfxRectHeader * header;
	enum UpdateStat		   stat;
	S32					   hardcursor;
	S32					   doCursor;
	S32					   lastrect;
	U32					   tilesend;
	U32					   total;
	U32					   tiles;
	S32					   width;
	S32					   height;

#ifdef _AOS4_
	int media = RVNCServerMediaOffer ( cfg );
	if ( media )
		return media > 0 ? US_Okay : US_Error;
#endif
	if ( cfg->GfxRead_Screen_ViewMode == VIEWMODE_View )
	{
		width  = cfg->GfxRead_Screen_ViewWidth;
		height = cfg->GfxRead_Screen_ViewHeight;
	}
	else
	{
		width  = cfg->GfxRead_Screen_PageWidth;
		height = cfg->GfxRead_Screen_PageHeight;
	}

	if ( ( width <= 0 ) || ( height <= 0 ) || ( width > 65535 ) || ( height > 65535 ) )
	{
		return ( US_Error );
	}

	S32 changed = width != cfg->NetSend_ClientWidth || height != cfg->NetSend_ClientHeight;
	if ( changed && ! cfg->cfg_DesktopSize )
	{
		Log_PrintF ( cfg, LOGTYPE_Info, "Screen dimensions changed and the client does not support DesktopSize" );
		return ( US_Error );
	}

	if ( changed || ( cfg->cfg_ExtendedDesktopSize && ! un->un_Data.update.urm_Incremental ) )
	{
		// The layout update contains no pixels. Refresh them on the next request.
		if ( cfg->GfxRead_Screen_TileArrayBuffer )
		{
			memset ( cfg->GfxRead_Screen_TileArrayBuffer, 0x80, cfg->GfxRead_Screen_Tiles );
		}
		return ( SendDesktopSize ( cfg, width, height, FALSE ) );
	}

	cfg->NetSend_Frame++;
	tilesend = 0;
	lastrect = 0;

	// --
	// Sending RichCursor Updates, without a BufferUpdateReq
	// could fail if Client changed Screen format
	// happens with RealVNC client

	// --
	// Make a copy, so it don't change during Render
	cfg->cfg_RenderMouseX = cfg->cfg_CurMouseX;
	cfg->cfg_RenderMouseY = cfg->cfg_CurMouseY;

	// --

	doCursor = FALSE;
	tiles	 = NewBuffer_Update_Tile_Count ( cfg, un );
	total	 = tiles;

	// --
	// are we Using Hardware Cursor ..
	hardcursor = ( ( cfg->cfg_Active_Settings.RichCursor ) && ( cfg->cfg_ServerSupportsCursor )
				   && ( cfg->NetSend_Encodings1[ENCODE_RichCursor] ) );

	if ( ( hardcursor ) && ( cfg->cfg_UpdateCursor ) )
	{
		doCursor = TRUE;
		total++;
	}

	if ( total == 0 && un->un_Data.update.urm_Incremental )
		return US_Wait;

	// --
	if ( cfg->cfg_LastRect )
	{
		lastrect = TRUE;
		total++;
	}

	// --
	// Send Tile Header

	header			 = (PTR)cfg->NetSend_SendBuffer;
	header->bm_Type	 = 0; // Framebuffer Update
	header->bm_Pad	 = 0;
	header->bm_Rects = total;

	if ( Tile_SendBuffer_Send ( cfg, header, sizeof ( *header ) ) )
	{
		stat = US_Error;
		goto bailout;
	}

	// --
	// Update tiles needed updates?

	if ( total == 0 )
	{
		// lets return okay, so it can check queue
		// and if queue is empty, it will call delay
		stat = US_Okay;
		goto bailout;
	}

	// --
	// Print Cursor info

	if ( cfg->cfg_ServerCursorStat != hardcursor )
	{
		cfg->cfg_ServerCursorStat = hardcursor;

		if ( hardcursor )
		{
			Log_PrintF ( cfg, LOGTYPE_Info, "Using Rich cursor" );
		}
		else
		{
			Log_PrintF ( cfg, LOGTYPE_Info, "Using Soft cursor" );
		}
	}

	// --
	// Update Graphics Tiles

	if ( tiles )
	{
		stat = NewBuffer_Update_Tile_Check ( cfg, un, tiles, hardcursor, &tilesend );

		if ( stat != US_Okay )
		{
			goto bailout;
		}
	}

	// --
	// Update Cursor Tile

	if ( doCursor )
	{
		stat = NewBuffer_Cursor_Rich ( cfg );

		if ( stat != US_Okay )
		{
			goto bailout;
		}

		tilesend++;
		cfg->cfg_UpdateCursor = FALSE;
	}

	// -- All Done

	stat = US_Okay; // No wait
	//	stat = US_Wait;		// Do a Delay(2)

bailout:

	if ( ( stat == US_Okay ) && ( lastrect ) )
	{
		stat = NewBuffer_LastRect ( cfg );
	}

	if ( ( stat == US_Okay ) && ( Tile_SendBuffer_Flush ( cfg ) ) )
	{
		stat = US_Error;
	}

	return ( stat );
}

// --

enum UpdateStat
NewUpdateReq_Msg ( struct Config * cfg, struct UpdateNode * un )
{
	// Screen changes can replace the tile arrays while a frame is being encoded.
	ObtainSemaphore ( &cfg->GfxRead_Screen_Sema );
	enum UpdateStat stat = SendUpdate ( cfg, un );
	ReleaseSemaphore ( &cfg->GfxRead_Screen_Sema );
	return ( stat );
}
