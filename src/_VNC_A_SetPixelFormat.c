
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --

#if 0

struct PixelMessage
{
	U8	pm_Type;
	U8	pm_Pad;
	U8	pm_Pad2;
	U8	pm_Pad3;
	U8	pm_BitsPerPixel;
	U8	pm_Depth;
	U8	pm_BigEndian;
	U8	pm_TrueColor;
	U16	pm_RedMax;
	U16	pm_GreenMax;
	U16	pm_BlueMax;
	U8	pm_RedShift;
	U8	pm_GreenShift;
	U8	pm_BlueShift;
	U8	pm_Pad4;
	U8	pm_Pad5;
	U8	pm_Pad6;
};

#endif

// --

static S32
ValidPixelFormat ( const struct PixelMessage * pixel )
{
	U32			 maxima[] = { pixel->pm_RedMax, pixel->pm_GreenMax, pixel->pm_BlueMax };
	U32			 shifts[] = { pixel->pm_RedShift, pixel->pm_GreenShift, pixel->pm_BlueShift };
	U32			 occupied = 0;
	U32			 used	  = 0;
	unsigned int i;
	U32			 bpp = pixel->pm_BitsPerPixel;

	if ( ( bpp != 8 && bpp != 16 && bpp != 32 ) || ! pixel->pm_TrueColor || ! pixel->pm_Depth || pixel->pm_Depth > bpp )
		return FALSE;
	for ( i = 0; i < 3; ++i )
	{
		U32 maximum = maxima[i];
		U32 shift	= shifts[i];
		U32 width	= 0;
		U32 mask;
		if ( ! maximum || maximum > 255 || ( maximum & ( maximum + 1 ) ) )
			return FALSE;
		for ( mask = maximum; mask; mask >>= 1 )
			++width;
		if ( shift + width > bpp )
			return FALSE;
		mask = maximum << shift;
		if ( occupied & mask )
			return FALSE;
		occupied |= mask;
		used += width;
	}
	return used <= pixel->pm_Depth;
}

S32
VNC_SetPixelFormat ( struct Config * cfg )
{
	struct PixelMessage * buf;
	// struct PixelMessage *pm;
	struct UpdateNode * un;
	S32					error;
	S32					size;
	S32					rc;

	error = TRUE;

	buf = cfg->NetRead_ReadBuffer;

	size = sizeof ( struct PixelMessage );

	rc = Func_NetRead ( cfg, buf, size, MSG_WAITALL );

	if ( rc <= 0 )
	{
		goto bailout;
	}

	if ( ( buf->pm_Type != 0 ) || ( rc != size ) )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "Invalid data (%ld != %ld)", rc, size );
		goto bailout;
	}

	if ( ! ValidPixelFormat ( buf ) )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "Unsupported RFB pixel format" );
		goto bailout;
	}

	ObtainSemaphore ( &cfg->Server_UpdateSema );

	un = List_RemHead ( &cfg->Server_UpdateFree );

	if ( ! un )
	{
		un = mem_AllocClr ( sizeof ( struct UpdateNode ) );

		if ( ! un )
		{
			SHELLBUF_PRINTF ( "Yikes Calloc failed\n" );
		}
	}

	if ( un )
	{
		//		SHELLBUF_PRINTF( "New Pixel Msg\n" );
		un->un_Type = UT_PixelMessage;
		memcpy ( &un->un_Data.pixel, buf, sizeof ( struct PixelMessage ) );
		List_AddTail ( &cfg->Server_UpdateList, &un->un_Node );
		error = FALSE;
	}

	ReleaseSemaphore ( &cfg->Server_UpdateSema );

	// --

bailout:

	return ( error );
}

// --
