
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --

static void
StoreClipboard ( struct Config * cfg, STR data, U32 datalen )
{
	struct VNCMsgPort  port	 = { 0 };
	struct IOClipReq * ioreq = NULL;
	struct Library *   base	 = NULL;
	U32				   header[5];
	U32				   len;

	if ( ! MsgPort_Init ( &port ) )
	{
		goto bailout;
	}

#ifdef _AOS4_

	ioreq = AllocSysObjectTags ( ASOT_IOREQUEST, ASOIOR_ReplyPort, &port.vmp_MsgPort, ASOIOR_Size, sizeof ( struct IOClipReq ),
								 TAG_END );

#else

	ioreq = (PTR)CreateIORequest ( &port.vmp_MsgPort, sizeof ( struct IOClipReq ) );

#endif

	if ( ! ioreq )
	{
		goto bailout;
	}

	if ( OpenDevice ( "clipboard.device", 0, (PTR)ioreq, 0 ) )
	{
		goto bailout;
	}

	base = (PTR)ioreq->io_Device;

	// --

	len = datalen;
	len += 1;
	len &= ~1;

	header[0] = ID_FORM;
	header[1] = len + 12;
	header[2] = ID_FTXT;
	header[3] = ID_CHRS;
	header[4] = datalen;

	ioreq->io_Offset  = 0;
	ioreq->io_Error	  = 0;
	ioreq->io_ClipID  = 0;
	ioreq->io_Data	  = (PTR)header;
	ioreq->io_Length  = 20;
	ioreq->io_Command = CMD_WRITE;

	if ( DoIO ( (PTR)ioreq ) )
	{
		goto bailout;
	}

	if ( ioreq->io_Actual != 20 )
	{
		goto bailout;
	}

	ioreq->io_Data	  = data;
	ioreq->io_Length  = datalen;
	ioreq->io_Command = CMD_WRITE;

	if ( datalen && ( DoIO ( (PTR)ioreq ) || ioreq->io_Actual != datalen ) )
	{
		goto bailout;
	}

	if ( datalen & 1 )
	{
		char pad		 = 0;
		ioreq->io_Data	 = &pad;
		ioreq->io_Length = 1;
		if ( DoIO ( (PTR)ioreq ) || ioreq->io_Actual != 1 )
			goto bailout;
	}

	cfg->NetSend_ClipBoardData.cd_Ignore = cfg->NetSend_ClipBoardHookInstalled;

	ioreq->io_Command = CMD_UPDATE;

	if ( DoIO ( (PTR)ioreq ) )
	{
		cfg->NetSend_ClipBoardData.cd_Ignore = FALSE;
	}

bailout:

	if ( base )
	{
		CloseDevice ( (PTR)ioreq );
	}

	if ( ioreq )
	{
#ifdef _AOS4_

		FreeSysObject ( ASOT_IOREQUEST, ioreq );

#else

		DeleteIORequest ( ioreq );

#endif
	}

	MsgPort_Free ( &port );
}

#ifdef HAVE_ZLIB
static U32
ClipboardWord ( const U8 * data )
{
	return ( ( (U32)data[0] << 24 ) | ( (U32)data[1] << 16 ) | ( (U32)data[2] << 8 ) | data[3] );
}

static void
StoreExtendedText ( struct Config * cfg, U8 * data, U32 length, U32 flags )
{
	z_stream stream = { 0 };
	U8		 size[4];
	STR		 text = NULL;

	if ( InflateInit ( &stream ) != Z_OK )
	{
		return;
	}
	stream.next_in	 = data;
	stream.avail_in	 = length;
	stream.next_out	 = size;
	stream.avail_out = sizeof ( size );
	if ( Inflate ( &stream, Z_NO_FLUSH ) != Z_OK || stream.avail_out )
	{
		goto done;
	}

	U32 bytes = ClipboardWord ( size );
	if ( ! bytes || bytes > RFB_CLIPBOARD_LIMIT )
	{
		goto done;
	}
	text = mem_Alloc ( bytes );
	if ( ! text )
	{
		goto done;
	}

	stream.next_out	 = (U8 *)text;
	stream.avail_out = bytes;
	S32 status		 = Inflate ( &stream, Z_NO_FLUSH );
	if ( stream.avail_out || ( status != Z_OK && status != Z_STREAM_END ) || text[bytes - 1] )
	{
		goto done;
	}
	if ( ( flags & 0xffff ) == CLIP_Text && status != Z_STREAM_END )
	{
		U8 extra;
		stream.next_out	 = &extra;
		stream.avail_out = 1;
		if ( Inflate ( &stream, Z_FINISH ) != Z_STREAM_END || ! stream.avail_out )
		{
			goto done;
		}
	}
	if ( ( flags & 0xffff ) == CLIP_Text && stream.avail_in )
	{
		goto done;
	}

	// CHRS stores Latin-1. Convert representable UTF-8 and normalize line endings.
	U32 out = 0;
	for ( U32 i = 0; i < bytes - 1; i++ )
	{
		U8 ch = text[i];
		if ( ch == '\r' && text[i + 1] == '\n' )
		{
			continue;
		}
		if ( ch >= 128 )
		{
			U8 next = text[i + 1];
			if ( ( ch == 0xc2 || ch == 0xc3 ) && ( next & 0xc0 ) == 0x80 )
			{
				ch = ( ( ch & 3 ) << 6 ) | ( next & 63 );
				i++;
			}
			else
			{
				ch = '?';
				while ( ( (U8)text[i + 1] & 0xc0 ) == 0x80 )
				{
					i++;
				}
			}
		}
		text[out++] = ch;
	}
	StoreClipboard ( cfg, text, out );

done:
	if ( text )
	{
		mem_Free ( text );
	}
	InflateEnd ( &stream );
}

static void
ReceiveExtendedClipboard ( struct Config * cfg, U8 * data, U32 length )
{
	if ( length < 4 )
	{
		return;
	}

	U32 flags  = ClipboardWord ( data );
	U32 action = flags & 0xff000000;
	if ( flags & CLIP_Caps )
	{
		U32 sizes = 0;
		for ( U32 bits = flags & 0xffff; bits; bits >>= 1 )
		{
			sizes += bits & 1;
		}
		if ( length == 4 + sizes * 4 )
		{
			Forbid ();
			cfg->cfg_ClipboardPeerFlags = flags;
			Permit ();
		}
		return;
	}

	if ( action == CLIP_Provide && ( flags & CLIP_Text ) && cfg->cfg_Active_Settings.ReadClipboard )
	{
		StoreExtendedText ( cfg, data + 4, length - 4, flags );
		return;
	}

	if ( length != 4 )
	{
		return;
	}

	U32 pending = 0;
	if ( action == CLIP_Notify && ( flags & CLIP_Text ) && cfg->cfg_Active_Settings.ReadClipboard )
	{
		pending = CLIP_Request;
	}
	else if ( action == CLIP_Peek )
	{
		pending = CLIP_Notify;
	}
	else if ( action == CLIP_Request && ( flags & CLIP_Text ) && cfg->cfg_Active_Settings.SendClipboard )
	{
		pending = CLIP_Provide;
	}
	if ( pending )
	{
		Forbid ();
		cfg->cfg_ClipboardPending |= pending;
		Permit ();
	}
}
#endif

S32
VNC_Clipboard ( struct Config * cfg )
{
	struct ClipboardMessage header;
	STR						data	  = cfg->NetRead_ReadBuffer;
	STR						allocated = NULL;

	if ( Func_NetRead ( cfg, &header, sizeof ( header ), MSG_WAITALL ) != sizeof ( header ) || header.cm_Type != 6 )
	{
		return ( TRUE );
	}

	S32 extended = (S32)header.cm_Length < 0;
	U32 length	 = extended ? 0U - header.cm_Length : header.cm_Length;
	if ( ! length )
	{
		return ( FALSE );
	}
	if ( length > RFB_CLIPBOARD_LIMIT )
	{
		return ( TRUE );
	}

	S32 accept = cfg->cfg_Active_Settings.ReadClipboard;
	if ( extended )
	{
#ifdef HAVE_ZLIB
		accept = cfg->cfg_ExtendedClipboard && ZLib_Available ();
#else
		accept = FALSE;
#endif
	}

	U32 readSize = cfg->NetRead_ReadBufferSize;
	if ( accept && length > readSize )
	{
		data = allocated = mem_Alloc ( length );
	}

	if ( ! accept || ! data )
	{
		while ( length )
		{
			U32 chunk = MIN ( length, readSize );
			if ( Func_NetRead ( cfg, cfg->NetRead_ReadBuffer, chunk, MSG_WAITALL ) != (S32)chunk )
			{
				return ( TRUE );
			}
			length -= chunk;
		}
		return ( FALSE );
	}

	S32 error = Func_NetRead ( cfg, data, length, MSG_WAITALL ) != (S32)length;
	if ( ! error )
	{
		if ( ! extended )
		{
			StoreClipboard ( cfg, data, length );
		}
#ifdef HAVE_ZLIB
		else
		{
			ReceiveExtendedClipboard ( cfg, (U8 *)data, length );
		}
#endif
	}
	if ( allocated )
	{
		mem_Free ( allocated );
	}
	return ( error );
}
