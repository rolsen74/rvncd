
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"
#ifdef _AOS3_
#include <libraries/keymap.h>
// NewMouse keycodes for SDKs older than the AmigaOS 3.2 NDK.
#ifndef RAWKEY_WHEEL_UP
#define RAWKEY_WHEEL_UP	   0x7a
#define RAWKEY_WHEEL_DOWN  0x7b
#define RAWKEY_WHEEL_LEFT  0x7c
#define RAWKEY_WHEEL_RIGHT 0x7d
#endif
#endif

// --

#if 0

struct MouseMessage
{
	U8	mm_Type;
	U8	mm_Buttons;
	S16	mm_X;
	S16	mm_Y;
};

#endif

// --

static U32
myMarkDirty ( struct Config * cfg, U32 pos2 )
{
	U32 tilenr;
	S32 posx;
	S32 posy;
	S32 mx2;
	S32 my2;
	S32 mx;
	S32 my;
	S32 mw;
	S32 mh;
	S32 ts;
	S32 x;
	S32 y;

	tilenr = -1U;

	x = (S16)pos2;
	y = (S16)( pos2 >> 16 );

	mx = ( x > 0 ) ? x : 0;
	my = ( y > 0 ) ? y : 0;
	mw = ( x > 0 ) ? cfg->cfg_PointerWidth : cfg->cfg_PointerWidth + x;
	mh = ( y > 0 ) ? cfg->cfg_PointerHeight : cfg->cfg_PointerHeight + y;

	ts = cfg->GfxRead_Screen_TileSize;
	if ( ! cfg->GfxRead_Screen_TileArrayBuffer || ! ts )
		return tilenr;

	my2 = ( my / ts ) * ts;

	while ( TRUE )
	{
		posy = my2;

		if ( posy >= my + mh )
		{
			break;
		}

		if ( posy / ts >= cfg->GfxRead_Screen_TileHeight )
		{
			break;
		}

		mx2 = ( mx / ts ) * ts;

		while ( TRUE )
		{
			posx = mx2;

			if ( posx >= mx + mw )
			{
				break;
			}

			if ( posx / ts >= cfg->GfxRead_Screen_TileWidth )
			{
				break;
			}

			tilenr = ( posy / ts ) * ( cfg->GfxRead_Screen_TileWidth );
			tilenr += ( posx / ts );
			cfg->GfxRead_Screen_TileArrayBuffer[tilenr] = 0x80;

			mx2 += ts;
		}

		my2 += ts;
	}

	return ( tilenr );
}

U32
myMarkDirtyXY ( struct Config * cfg, S32 x, S32 y )
{
	U32 tilenr;

	tilenr = myMarkDirty ( cfg, ( (U32)(U16)y << 16 ) | (U16)x );

	return ( tilenr );
}

// --

S32
VNC_Mouse ( struct Config * cfg )
{
	struct IEPointerPixel Pointer;
	struct MouseMessage * mm;
	struct InputEvent	  Event;
	struct IOStdReq *	  IOReq;
	U32					  pos;
	S32					  hardcursor;
	S32					  error;
	S32					  code;
	S32					  size;
	S32					  rc;
	S32					  v1;
	S32					  v2;

	mm = cfg->NetRead_ReadBuffer;

	error = TRUE;

	size = sizeof ( struct MouseMessage );

	rc = Func_NetRead ( cfg, mm, size, MSG_WAITALL );

	if ( rc <= 0 )
	{
		goto bailout;
	}

	if ( ( mm->mm_Type != 5 ) || ( rc != size ) )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "Invalid data (%ld != %ld)", rc, size );
		goto bailout;
	}

	// -- Check if our Active screen is Front Most

	IOReq = cfg->NetRead_InputIOReq;

	// -- Handle Mouse Position

	pos = ( (U32)(U16)mm->mm_Y << 16 ) | (U16)mm->mm_X;

	ObtainSemaphore ( &cfg->GfxRead_Screen_Sema );
	if ( cfg->GfxRead_Screen_Adr && cfg->NetRead_OldMousePos != pos )
	{
		struct Screen * scr = cfg->GfxRead_Screen_Adr;
		S32				px	= mm->mm_X;
		S32				py	= mm->mm_Y;

		if ( cfg->GfxRead_Screen_ViewMode == VIEWMODE_View )
		{
			if ( scr->ViewPort.DxOffset < 0 )
			{
				px -= scr->ViewPort.DxOffset;
			}

			if ( scr->ViewPort.DyOffset < 0 )
			{
				py -= scr->ViewPort.DyOffset;
			}
		}

		if ( px < 0 )
			px = 0;
		if ( py < 0 )
			py = 0;
		if ( scr->Width > 0 && px >= scr->Width )
			px = scr->Width - 1;
		if ( scr->Height > 0 && py >= scr->Height )
			py = scr->Height - 1;

		cfg->cfg_CurMouseX = mm->mm_X;
		cfg->cfg_CurMouseY = mm->mm_Y;

		Pointer.iepp_Screen		= scr;
		Pointer.iepp_Position.X = (WORD)px;
		Pointer.iepp_Position.Y = (WORD)py;

		memset ( &Event, 0, sizeof ( Event ) );

		Event.ie_Class		  = IECLASS_NEWPOINTERPOS;
		Event.ie_SubClass	  = IESUBCLASS_PIXEL;
		Event.ie_Code		  = IECODE_NOBUTTON;
		Event.ie_Qualifier	  = cfg->NetRead_Qualifier;
		Event.ie_EventAddress = &Pointer;

		IOReq->io_Command = IND_WRITEEVENT;
		IOReq->io_Data	  = &Event;
		IOReq->io_Length  = sizeof ( Event );
		IOReq->io_Flags	  = 0;

		DoIO ( (PTR)IOReq );

		// are we Using Hardware Cursor ..
		hardcursor = ( ( cfg->cfg_Active_Settings.RichCursor ) && ( cfg->cfg_ServerSupportsCursor )
					   && ( cfg->NetSend_Encodings1[ENCODE_RichCursor] ) );

		if ( ! hardcursor )
		{
			myMarkDirty ( cfg, cfg->NetRead_OldMousePos );
			myMarkDirty ( cfg, pos );
		}

		// -- Set new Pos
		cfg->NetRead_OldMousePos = pos;
	}
	ReleaseSemaphore ( &cfg->GfxRead_Screen_Sema );

	// -- Handle Mouse Buttons

	if ( cfg->NetRead_OldMouseButtons != ( mm->mm_Buttons & 127 ) )
	{
		//  1 = Left
		//  2 = Middle
		//  4 = Right
		//  8 = scroll up
		// 16 = scroll down

		// -- Left Mouse Button

		v1 = mm->mm_Buttons & 1;
		v2 = cfg->NetRead_OldMouseButtons & 1;

		if ( v1 )
		{
			cfg->NetRead_Qualifier |= IEQUALIFIER_LEFTBUTTON;
			code = IECODE_LBUTTON;
		}
		else
		{
			cfg->NetRead_Qualifier &= ~IEQUALIFIER_LEFTBUTTON;
			code = IECODE_LBUTTON | IECODE_UP_PREFIX;
		}

		if ( v1 != v2 )
		{
			memset ( &Event, 0, sizeof ( Event ) );

			Event.ie_Class	   = IECLASS_RAWMOUSE;
			Event.ie_Qualifier = cfg->NetRead_Qualifier;
			Event.ie_Code	   = code;

			IOReq->io_Command = IND_WRITEEVENT;
			IOReq->io_Data	  = &Event;
			IOReq->io_Length  = sizeof ( Event );
			IOReq->io_Flags	  = 0;

			DoIO ( (PTR)IOReq );
		}

		// -- Middle Mouse Button

		v1 = mm->mm_Buttons & 2;
		v2 = cfg->NetRead_OldMouseButtons & 2;

		if ( v1 )
		{
			cfg->NetRead_Qualifier |= IEQUALIFIER_MIDBUTTON;
			code = IECODE_MBUTTON;
		}
		else
		{
			cfg->NetRead_Qualifier &= ~IEQUALIFIER_MIDBUTTON;
			code = IECODE_MBUTTON | IECODE_UP_PREFIX;
		}

		if ( v1 != v2 )
		{
			memset ( &Event, 0, sizeof ( Event ) );

			Event.ie_Class	   = IECLASS_RAWMOUSE;
			Event.ie_Qualifier = cfg->NetRead_Qualifier;
			Event.ie_Code	   = code;

			IOReq->io_Command = IND_WRITEEVENT;
			IOReq->io_Data	  = &Event;
			IOReq->io_Length  = sizeof ( Event );
			IOReq->io_Flags	  = 0;

			DoIO ( (PTR)IOReq );
		}

		// -- Right Mouse Button

		v1 = mm->mm_Buttons & 4;
		v2 = cfg->NetRead_OldMouseButtons & 4;

		if ( v1 )
		{
			cfg->NetRead_Qualifier |= IEQUALIFIER_RBUTTON;
			code = IECODE_RBUTTON;
		}
		else
		{
			cfg->NetRead_Qualifier &= ~IEQUALIFIER_RBUTTON;
			code = IECODE_RBUTTON | IECODE_UP_PREFIX;
		}

		if ( v1 != v2 )
		{
			memset ( &Event, 0, sizeof ( Event ) );

			Event.ie_Class	   = IECLASS_RAWMOUSE;
			Event.ie_Qualifier = cfg->NetRead_Qualifier;
			Event.ie_Code	   = code;

			IOReq->io_Command = IND_WRITEEVENT;
			IOReq->io_Data	  = &Event;
			IOReq->io_Length  = sizeof ( Event );
			IOReq->io_Flags	  = 0;

			DoIO ( (PTR)IOReq );
		}

		// RFB wheel bits represent steps on their rising edges.
		U8 wheel = ( mm->mm_Buttons & ~cfg->NetRead_OldMouseButtons ) & ( 8 | 16 | 32 | 64 );
		if ( wheel )
		{
			memset ( &Event, 0, sizeof ( Event ) );
			Event.ie_Qualifier = cfg->NetRead_Qualifier;
			IOReq->io_Command  = IND_WRITEEVENT;
			IOReq->io_Data	   = &Event;
			IOReq->io_Length   = sizeof ( Event );
			IOReq->io_Flags	   = 0;

#ifdef _AOS4_
			Event.ie_Class = IECLASS_MOUSEWHEEL;
			Event.ie_Y	   = ( wheel & 16 ? 1 : 0 ) - ( wheel & 8 ? 1 : 0 );
			Event.ie_X	   = ( wheel & 64 ? 1 : 0 ) - ( wheel & 32 ? 1 : 0 );
			DoIO ( (PTR)IOReq );
#else
			static const U8 codes[] = { RAWKEY_WHEEL_UP, RAWKEY_WHEEL_DOWN, RAWKEY_WHEEL_LEFT, RAWKEY_WHEEL_RIGHT };
			Event.ie_Class			= IECLASS_RAWKEY;
			for ( U8 direction = 0; direction < sizeof ( codes ); direction++ )
			{
				if ( wheel & ( 8 << direction ) )
				{
					Event.ie_Code = codes[direction];
					DoIO ( (PTR)IOReq );
				}
			}
#endif
		}

		cfg->NetRead_OldMouseButtons = ( mm->mm_Buttons & 127 );
	}

	error = FALSE;

bailout:

	return ( error );
}

// --
