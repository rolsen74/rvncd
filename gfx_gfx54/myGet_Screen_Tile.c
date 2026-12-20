
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --

void
myGet_Screen_Tile ( struct Config * cfg, struct Screen * scr, U32 tilenr, U8 * buf1, S32 size )
{
	struct TileInfo * ti;
	S32				  sx;
	S32				  sy;
	S32				  ts;

	ti = cfg->GfxRead_Screen_TileInfoBuffer;
	ts = cfg->GfxRead_Screen_TileSize;
	sx = ti[tilenr].X;
	sy = ti[tilenr].Y;

	if ( cfg->GfxRead_Screen_ViewMode == VIEWMODE_View )
	{
		if ( cfg->GfxRead_Screen_Adr->ViewPort.DxOffset < 0 )
		{
			sx -= cfg->GfxRead_Screen_Adr->ViewPort.DxOffset;
		}

		if ( cfg->GfxRead_Screen_Adr->ViewPort.DyOffset < 0 )
		{
			sy -= cfg->GfxRead_Screen_Adr->ViewPort.DyOffset;
		}
	}

	// We need to clear the tile first?
	if ( ti[tilenr].C )
	{
		memset ( buf1, 0, size );
	}

	// gfx v54
	ReadPixelArray ( &scr->RastPort,
					 sx,								  // srcx
					 sy,								  // srcy
					 buf1,								  // Chunky
					 0,									  // dstx
					 0,									  // dsty
					 cfg->GfxRead_Encode_FormatSize * ts, // Bytes per row
					 cfg->GfxRead_Encode_Format2,		  // Format
					 ti[tilenr].W,						  // Width
					 ti[tilenr].H						  // Height
	);
}

// --

void
myGet_Screen_Strip ( struct Config * cfg, struct Screen * scr, S32 sy, S32 w, S32 h, U8 * buf, S32 stride )
{
	S32 sx = 0;

	if ( cfg->GfxRead_Screen_ViewMode == VIEWMODE_View )
	{
		if ( scr->ViewPort.DxOffset < 0 )
		{
			sx -= scr->ViewPort.DxOffset;
		}

		if ( scr->ViewPort.DyOffset < 0 )
		{
			sy -= scr->ViewPort.DyOffset;
		}
	}

	ReadPixelArray ( &scr->RastPort, sx, sy, buf, 0, 0, stride, cfg->GfxRead_Encode_Format2, w, h );
}

// --
