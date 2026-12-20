
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --

#pragma pack( 1 )

struct RREHeader
{
	// -- Rect Header
	U16 br_XPos;
	U16 br_YPos;
	U16 br_Width;
	U16 br_Height;
	U32 br_Encoding;
	// -- RRE Header
	U32 Rects;
	U8	BGColor;
};

struct RRERect
{
	U8	color;
	U16 x;
	U16 y;
	U16 w;
	U16 h;
};

#pragma pack( 0 )

// --

S32
myEnc_RRE_8 ( struct Config * cfg, struct UpdateNode * un, U32 tilenr, enum VNCEncoding encoding )
{
	struct RREHeader * header;
	U8 *			   rects;
	struct TileInfo *  ti;
	S32				   datalen;
	U32				   rectcnt;
	U32				   rectmax;
	U32				   rectsize;
	S32				   capacity;
	S32				   compact;
	S32				   run;
	S32				   rx;
	S32				   ry;
	S32				   x;
	S32				   y;
	S32				   w;
	S32				   h;
	U8 *			   colbuf;
	U8				   bgcol;
	U8				   col;

	//	SHELLBUF_PRINTF( "myEnc_RRE_8\n" );

	// --

	// Default error
	datalen = -1;

	// --
	// Get Tile Info
	// adjust so we only update requested Rect

	ti = &cfg->GfxRead_Screen_TileInfoBuffer[tilenr];
	x  = ti->X;
	y  = ti->Y;
	w  = ti->W;
	h  = ti->H;

	if ( x < un->un_Data.update.urm_XPos )
	{
		x = ( un->un_Data.update.urm_XPos );
		w -= ( un->un_Data.update.urm_XPos - ti->X );
	}

	if ( y < un->un_Data.update.urm_YPos )
	{
		y = ( un->un_Data.update.urm_YPos );
		h -= ( un->un_Data.update.urm_YPos - ti->Y );
	}

	if ( ( un->un_Data.update.urm_XPos + un->un_Data.update.urm_Width ) < ( ti->X + ti->W ) )
	{
		w -= ( ( ti->X + ti->W ) - ( un->un_Data.update.urm_XPos + un->un_Data.update.urm_Width ) );
	}

	if ( ( un->un_Data.update.urm_YPos + un->un_Data.update.urm_Height ) < ( ti->Y + ti->H ) )
	{
		h -= ( ( ti->Y + ti->H ) - ( un->un_Data.update.urm_YPos + un->un_Data.update.urm_Height ) );
	}

#ifdef DEBUG
	if ( ( x < 0 ) || ( y < 0 ) || ( w <= 0 ) || ( h <= 0 ) || ( ( x + w ) > ( ti->X + ti->W ) )
		 || ( ( y + h ) > ( ti->Y + ti->H ) ) )
	{
		if ( ! cfg->cfg_NetReason )
		{
			cfg->cfg_NetReason = mem_ASPrintF ( "Internal: Data Length error" );
		}

		SHELLBUF_PRINTF ( "raw data error : x %ld : y %ld : w %ld : h %ld :\n", x, y, w, h );
		goto bailout;
	}
#endif

	// --
	compact = encoding == ENCODE_CoRRE;
	if ( w <= 0 || h <= 0 || ( compact && ( w > 255 || h > 255 ) ) )
	{
		goto bailout;
	}

	// Stop when the encoded rectangle would exceed Raw or the output buffer.
	capacity = MIN ( cfg->NetSend_SendBufferSize, 12 + w * h * (S32)sizeof ( U8 ) );
	if ( capacity < (S32)sizeof ( struct RREHeader ) )
	{
		goto bailout;
	}

	header = (PTR)cfg->NetSend_SendBuffer;
	rects  = cfg->NetSend_SendBuffer + sizeof ( struct RREHeader );
	colbuf = (PTR)cfg->NetSend_EncBuffer;
	colbuf += ( y - ti->Y ) * ti->W + ( x - ti->X );
	bgcol = colbuf[0];

	rectsize = compact ? sizeof ( U8 ) + 4 : sizeof ( struct RRERect );
	rectmax	 = ( capacity - sizeof ( struct RREHeader ) ) / rectsize;
	rectcnt	 = 0;

	for ( ry = 0; ry < h; ry++ )
	{
		for ( rx = 0; rx < w; )
		{
			col = colbuf[ry * ti->W + rx];

			if ( col != bgcol )
			{
				if ( rectcnt >= rectmax )
				{
					// Not an error, just return -1 and try next Encoding
					goto bailout;
				}

				run = 1;

				while ( ( rx + run < w ) && ( colbuf[ry * ti->W + rx + run] == col ) )
				{
					run++;
				}

				U8 * out = rects + rectsize * rectcnt++;
				if ( compact )
				{
					memcpy ( out, &col, sizeof ( col ) );
					out[sizeof ( col ) + 0] = rx;
					out[sizeof ( col ) + 1] = ry;
					out[sizeof ( col ) + 2] = run;
					out[sizeof ( col ) + 3] = 1;
				}
				else
				{
					struct RRERect * rect = (PTR)out;
					rect->color			  = col;
					rect->x				  = rx;
					rect->y				  = ry;
					rect->w				  = run;
					rect->h				  = 1;
				}
				rx += run;
			}
			else
			{
				rx++;
			}
		}
	}

	// Zero rects is valid, if all colors is the same a BG color
	header->br_XPos		= x;
	header->br_YPos		= y;
	header->br_Width	= w;
	header->br_Height	= h;
	header->br_Encoding = compact ? 4 : 2;
	header->BGColor		= bgcol;
	header->Rects		= rectcnt;

	datalen = sizeof ( struct RREHeader );
	datalen += rectsize * rectcnt;

	cfg->SessionStatus.si_Pixels_Send += w * h;
	cfg->SessionStatus.si_Tiles_Total++;
	cfg->SessionStatus.si_Tiles[encoding]++;

	// --

bailout:

	return ( datalen );
}

// --
