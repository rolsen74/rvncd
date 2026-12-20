
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --
// -- Tile Render 1,2 or 4 Bytes same Screen/Client Format

S32
TileRender_Copy ( struct Config * cfg, PTR dstbuf, U32 tilenr )
{
	struct TileInfo * ti;
	PTR				  scrbuf;
	S32				  len;
	S32				  cnt;
	S32				  ts;
	S32				  tw;
	S32				  w;

	// --

	ti = &cfg->GfxRead_Screen_TileInfoBuffer[tilenr];
	ts = cfg->GfxRead_Screen_TileSize;
	tw = cfg->GfxRead_Encode_FormatSize * ts;

	scrbuf = (PTR)( (U32)cfg->GfxRead_Screen_ChunkyBuffer + tilenr * ts * tw );

	if ( ti->W != ts )
	{
		// Limited Tile Width

		w = ti->W * cfg->GfxRead_Encode_FormatSize;

		for ( cnt = 0; cnt < ti->H; cnt++ )
		{
			memcpy ( dstbuf, scrbuf, w );
			scrbuf = (PTR)( (U32)scrbuf + tw );
			dstbuf = (PTR)( (U32)dstbuf + w );
		}

		len = w * ti->H;
	}
	else
	{
		// Full Tile Width

		len = ti->W * ti->H * cfg->GfxRead_Encode_FormatSize;

		memcpy ( dstbuf, scrbuf, len );
	}

	// --

	return ( len );
}

// --
// -- 8 Bit

S32
TileRender_Generic_8 ( struct Config * cfg, PTR buf, U32 tilenr )
{
	struct TileInfo * ti;
	const U8 *		  row;
	const U8 *		  px;
	U8 *			  dst;
	S32				  ts;
	S32				  stride;
	S32				  x;
	S32				  y;
	S32				  w;
	S32				  h;
	U8				  irs = cfg->GfxRead_Encode_RedShift;
	U8				  igs = cfg->GfxRead_Encode_GreenShift;
	U8				  ibs = cfg->GfxRead_Encode_BlueShift;
	U8				  ors = cfg->GfxRead_Encode_ActivePixel.pm_RedShift;
	U8				  ogs = cfg->GfxRead_Encode_ActivePixel.pm_GreenShift;
	U8				  obs = cfg->GfxRead_Encode_ActivePixel.pm_BlueShift;

	dst	   = buf;
	ti	   = &cfg->GfxRead_Screen_TileInfoBuffer[tilenr];
	ts	   = cfg->GfxRead_Screen_TileSize;
	stride = ts * sizeof ( U32 );
	row	   = &cfg->GfxRead_Screen_ChunkyBuffer[ts * stride * tilenr];
	w	   = ti->W;
	h	   = ti->H;

	for ( y = 0; y < h; y++ )
	{
		px = row;
		for ( x = 0; x < w; x++ )
		{
			*dst++ = ( ( px[1] >> irs ) << ors ) | ( ( px[2] >> igs ) << ogs ) | ( ( px[3] >> ibs ) << obs );
			px += 4;
		}
		row += stride;
	}

	return ( w * h );
}

// --
// -- 16 Bit

S32
TileRender_Generic_16BE ( struct Config * cfg, PTR buf, U32 tilenr )
{
	struct TileInfo * ti;
	const U8 *		  row;
	const U8 *		  px;
	U16 *			  dst;
	S32				  ts;
	S32				  stride;
	S32				  x;
	S32				  y;
	S32				  w;
	S32				  h;
	U8				  irs = cfg->GfxRead_Encode_RedShift;
	U8				  igs = cfg->GfxRead_Encode_GreenShift;
	U8				  ibs = cfg->GfxRead_Encode_BlueShift;
	U8				  ors = cfg->GfxRead_Encode_ActivePixel.pm_RedShift;
	U8				  ogs = cfg->GfxRead_Encode_ActivePixel.pm_GreenShift;
	U8				  obs = cfg->GfxRead_Encode_ActivePixel.pm_BlueShift;

	dst	   = buf;
	ti	   = &cfg->GfxRead_Screen_TileInfoBuffer[tilenr];
	ts	   = cfg->GfxRead_Screen_TileSize;
	stride = ts * sizeof ( U32 );
	row	   = &cfg->GfxRead_Screen_ChunkyBuffer[ts * stride * tilenr];
	w	   = ti->W;
	h	   = ti->H;

	for ( y = 0; y < h; y++ )
	{
		px = row;
		for ( x = 0; x < w; x++ )
		{
			*dst++ = (U16)( ( ( px[1] >> irs ) << ors ) | ( ( px[2] >> igs ) << ogs ) | ( ( px[3] >> ibs ) << obs ) );
			px += 4;
		}
		row += stride;
	}

	return ( w * h * 2 );
}

// --
// -- 16 Bit Little Endian

S32
TileRender_Generic_16LE ( struct Config * cfg, PTR buf, U32 tilenr )
{
	struct TileInfo * ti;
	const U8 *		  row;
	const U8 *		  px;
	U16 *			  dst;
	U16				  col;
	S32				  ts;
	S32				  stride;
	S32				  x;
	S32				  y;
	S32				  w;
	S32				  h;
	U8				  irs = cfg->GfxRead_Encode_RedShift;
	U8				  igs = cfg->GfxRead_Encode_GreenShift;
	U8				  ibs = cfg->GfxRead_Encode_BlueShift;
	U8				  ors = cfg->GfxRead_Encode_ActivePixel.pm_RedShift;
	U8				  ogs = cfg->GfxRead_Encode_ActivePixel.pm_GreenShift;
	U8				  obs = cfg->GfxRead_Encode_ActivePixel.pm_BlueShift;

	dst	   = buf;
	ti	   = &cfg->GfxRead_Screen_TileInfoBuffer[tilenr];
	ts	   = cfg->GfxRead_Screen_TileSize;
	stride = ts * sizeof ( U32 );
	row	   = &cfg->GfxRead_Screen_ChunkyBuffer[ts * stride * tilenr];
	w	   = ti->W;
	h	   = ti->H;

	for ( y = 0; y < h; y++ )
	{
		px = row;
		for ( x = 0; x < w; x++ )
		{
			col	   = (U16)( ( ( px[1] >> irs ) << ors ) | ( ( px[2] >> igs ) << ogs ) | ( ( px[3] >> ibs ) << obs ) );
			*dst++ = SWAP16 ( col );
			px += 4;
		}
		row += stride;
	}

	return ( w * h * 2 );
}

// --
// -- 32 Bit

S32
TileRender_Generic_32BE ( struct Config * cfg, PTR buf, U32 tilenr )
{
	struct TileInfo * ti;
	const U8 *		  row;
	const U8 *		  px;
	U32 *			  dst;
	S32				  ts;
	S32				  stride;
	S32				  x;
	S32				  y;
	S32				  w;
	S32				  h;
	U8				  irs = cfg->GfxRead_Encode_RedShift;
	U8				  igs = cfg->GfxRead_Encode_GreenShift;
	U8				  ibs = cfg->GfxRead_Encode_BlueShift;
	U8				  ors = cfg->GfxRead_Encode_ActivePixel.pm_RedShift;
	U8				  ogs = cfg->GfxRead_Encode_ActivePixel.pm_GreenShift;
	U8				  obs = cfg->GfxRead_Encode_ActivePixel.pm_BlueShift;

	dst	   = buf;
	ti	   = &cfg->GfxRead_Screen_TileInfoBuffer[tilenr];
	ts	   = cfg->GfxRead_Screen_TileSize;
	stride = ts * sizeof ( U32 );
	row	   = &cfg->GfxRead_Screen_ChunkyBuffer[ts * stride * tilenr];
	w	   = ti->W;
	h	   = ti->H;

	for ( y = 0; y < h; y++ )
	{
		px = row;
		for ( x = 0; x < w; x++ )
		{
			*dst++ = ( (U32)( px[1] >> irs ) << ors ) | ( (U32)( px[2] >> igs ) << ogs ) | ( (U32)( px[3] >> ibs ) << obs );
			px += 4;
		}
		row += stride;
	}

	return ( w * h * 4 );
}

// --
// -- 32 Bit Little Endian

S32
TileRender_Generic_32LE ( struct Config * cfg, PTR buf, U32 tilenr )
{
	struct TileInfo * ti;
	const U8 *		  row;
	const U8 *		  px;
	U32 *			  dst;
	U32				  col;
	S32				  ts;
	S32				  stride;
	S32				  x;
	S32				  y;
	S32				  w;
	S32				  h;
	U8				  irs = cfg->GfxRead_Encode_RedShift;
	U8				  igs = cfg->GfxRead_Encode_GreenShift;
	U8				  ibs = cfg->GfxRead_Encode_BlueShift;
	U8				  ors = cfg->GfxRead_Encode_ActivePixel.pm_RedShift;
	U8				  ogs = cfg->GfxRead_Encode_ActivePixel.pm_GreenShift;
	U8				  obs = cfg->GfxRead_Encode_ActivePixel.pm_BlueShift;

	dst	   = buf;
	ti	   = &cfg->GfxRead_Screen_TileInfoBuffer[tilenr];
	ts	   = cfg->GfxRead_Screen_TileSize;
	stride = ts * sizeof ( U32 );
	row	   = &cfg->GfxRead_Screen_ChunkyBuffer[ts * stride * tilenr];
	w	   = ti->W;
	h	   = ti->H;

	for ( y = 0; y < h; y++ )
	{
		px = row;
		for ( x = 0; x < w; x++ )
		{
			col	   = ( (U32)( px[1] >> irs ) << ors ) | ( (U32)( px[2] >> igs ) << ogs ) | ( (U32)( px[3] >> ibs ) << obs );
			*dst++ = SWAP32 ( col );
			px += 4;
		}
		row += stride;
	}

	return ( w * h * 4 );
}

// --
