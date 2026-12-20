
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --

U32
ClipBoard_CallBack ( struct Hook * h, PTR o UNUSED, PTR msgptr UNUSED )
{
	// struct ClipHookMsg *msg = (PTR) msgptr;
	struct ClipData * cd;
	struct Config *	  cfg;

	cd	= (PTR)h->h_Data;
	cfg = cd->cd_Config;

	if ( ( cd ) && ( cfg ) )
	{
		if ( cfg->NetSend_ClipBoardData.cd_Ignore == FALSE )
		{
			//			cd->cd_ID = msg->chm_ClipID;
			if ( cfg->cfg_Active_Settings.SendClipboard )
			{
				Signal ( cd->cd_Task, cfg->NetSend_ClipBoardSignal );
			}
		}
		else
		{
			// We are just written to CB, so this can be ignored
			cfg->NetSend_ClipBoardData.cd_Ignore = FALSE;
		}
	}

	return ( 0 );
}

// --

S32
Send_Install_ClipHook ( struct Config * cfg )
{
	struct IOClipReq * ioreq;
	struct ClipData *  cd;
	struct Hook *	   hook;
	S32				   error;

	error = TRUE;

	Log_PrintF ( cfg, LOGTYPE_Info, "Installing ClipBoard Hook" );

	if ( ! MsgPort_Init ( &cfg->NetSend_ClipBoardMsgPort ) )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "Error creating ClipBoard MsgPort" );
		goto bailout;
	}

	//	cfg->NetSend_ClipBoardMsgPort = AllocSysObjectTags( ASOT_PORT,
	//		TAG_END
	//	);
	//
	//	if ( cfg->NetSend_ClipBoardMsgPort == NULL )
	//	{
	//		Log_PrintF( cfg, LOGTYPE_Error, "Error creating ClipBoard MsgPort" );
	//		goto bailout;
	//	}

#ifdef _AOS4_

	cfg->NetSend_ClipBoardIOReq
		= AllocSysObjectTags ( ASOT_IOREQUEST, ASOIOR_ReplyPort, &cfg->NetSend_ClipBoardMsgPort.vmp_MsgPort, ASOIOR_Size,
							   sizeof ( struct IOClipReq ), TAG_END );

#else

	cfg->NetSend_ClipBoardIOReq
		= (PTR)CreateIORequest ( &cfg->NetSend_ClipBoardMsgPort.vmp_MsgPort, sizeof ( struct IOClipReq ) );

#endif

	if ( ! cfg->NetSend_ClipBoardIOReq )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "Error creating ClipBoard IORequest" );
		goto bailout;
	}

	if ( OpenDevice ( "clipboard.device", 0, (PTR)cfg->NetSend_ClipBoardIOReq, 0 ) )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "Error opening ClipBoard device" );
		goto bailout;
	}

	cfg->NetSend_ClipBoardBase = (PTR)cfg->NetSend_ClipBoardIOReq->io_Device;

	// --

	cfg->NetSend_ClipBoardSignalNr = AllocSignal ( -1 );

	if ( cfg->NetSend_ClipBoardSignalNr == -1 )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "Error allocating ClipBoard Signal" );
		goto bailout;
	}

	cfg->NetSend_ClipBoardSignal = 1UL << cfg->NetSend_ClipBoardSignalNr;

	// --

	cd			  = &cfg->NetSend_ClipBoardData;
	cd->cd_Config = cfg;
	cd->cd_Task	  = FindTask ( NULL );
	cd->cd_ID	  = -1;
	cd->cd_Ignore = FALSE;

	hook		  = &cfg->NetSend_ClipBoardHook;
	hook->h_Entry = (long unsigned int ( * ) ())ClipBoard_CallBack;
	hook->h_Data  = cd;

	ioreq			  = cfg->NetSend_ClipBoardIOReq;
	ioreq->io_Data	  = (PTR)hook;
	ioreq->io_Length  = 1;
	ioreq->io_Command = CBD_CHANGEHOOK;

	if ( DoIO ( (PTR)ioreq ) )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "Error installing ClipBoard Hook" );
		goto bailout;
	}

	cfg->NetSend_ClipBoardHookInstalled = TRUE;

	// We do not use the MsgPort or IOReq untell we need
	// to remove the Hook again, so sort of waste.

	// But it will be really bad if freed resources
	// and when we needed to Remove the hook again, we
	// failed to alloc the resources again, this
	// would leave us when a hanging hook and result
	// in a crash the next time clipboard is used.

	error = FALSE;

bailout:

	return ( error );
}

// --

void
Send_Remove_ClipHook ( struct Config * cfg )
{
	struct IOClipReq * ioreq;

	Log_PrintF ( cfg, LOGTYPE_Info, "Removing ClipBoard Hook" );

	if ( cfg->NetSend_ClipBoardHookInstalled )
	{
		ioreq			  = cfg->NetSend_ClipBoardIOReq;
		ioreq->io_Data	  = (PTR)&cfg->NetSend_ClipBoardHook;
		ioreq->io_Length  = 0;
		ioreq->io_Command = CBD_CHANGEHOOK;

		DoIO ( (PTR)ioreq );

		cfg->NetSend_ClipBoardHookInstalled = FALSE;
	}

	if ( cfg->NetSend_ClipBoardSignalNr != -1 )
	{
		FreeSignal ( cfg->NetSend_ClipBoardSignalNr );
		cfg->NetSend_ClipBoardSignalNr = -1;
	}

	if ( cfg->NetSend_ClipBoardBase )
	{
		CloseDevice ( (PTR)cfg->NetSend_ClipBoardIOReq );
		cfg->NetSend_ClipBoardBase = NULL;
	}

	if ( cfg->NetSend_ClipBoardIOReq )
	{
#ifdef _AOS4_

		FreeSysObject ( ASOT_IOREQUEST, cfg->NetSend_ClipBoardIOReq );

#else

		DeleteIORequest ( cfg->NetSend_ClipBoardIOReq );

#endif

		cfg->NetSend_ClipBoardIOReq = NULL;
	}

	MsgPort_Free ( &cfg->NetSend_ClipBoardMsgPort );

	//	if ( cfg->NetSend_ClipBoardMsgPort )
	//	{
	//		FreeSysObject( ASOT_PORT, cfg->NetSend_ClipBoardMsgPort );
	//		cfg->NetSend_ClipBoardMsgPort = NULL;
	//	}
}

// --

#if 0

struct ClipboardMessage
{
	U8	cm_Type;
	U8	cm_Pad;
	U8	cm_Pad2;
	U8	cm_Pad3;
	U32	cm_Length;
	// Text String
};

#endif

#ifdef HAVE_ZLIB
static S32
SendExtendedClipboard ( struct Config * cfg, U32 flags, PTR data, U32 length )
{
	struct ClipboardMessage header = { 3, 0, 0, 0, 0U - ( 4 + length ) };
	return ( Func_NetSend ( cfg, &header, sizeof ( header ) ) != sizeof ( header )
			 || Func_NetSend ( cfg, &flags, sizeof ( flags ) ) != sizeof ( flags )
			 || ( length && Func_NetSend ( cfg, data, length ) != (S32)length ) );
}

S32
Send_ClipboardCaps ( struct Config * cfg, S32 enabled )
{
	U32 flags = CLIP_Caps;
	U32 size  = 0;

	enabled = enabled && ZLib_Available ();
	Forbid ();
	if ( ! enabled || ! cfg->cfg_ExtendedClipboard )
	{
		cfg->cfg_ClipboardPeerFlags = CLIP_Text | CLIP_Request | CLIP_Notify | CLIP_Provide;
		cfg->cfg_ClipboardPending	= 0;
	}
	cfg->cfg_ExtendedClipboard = enabled;
	Permit ();

	if ( ! enabled )
	{
		return ( FALSE );
	}
	if ( cfg->cfg_Active_Settings.ReadClipboard )
	{
		flags |= CLIP_Text | CLIP_Notify | CLIP_Provide;
	}
	if ( cfg->cfg_Active_Settings.SendClipboard )
	{
		flags |= CLIP_Text | CLIP_Request | CLIP_Peek;
	}
	return ( SendExtendedClipboard ( cfg, flags, &size, ( flags & CLIP_Text ) ? sizeof ( size ) : 0 ) );
}

static S32
ProvideClipboardText ( struct Config * cfg, const U8 * text, U32 length )
{
	U32 bytes = 1; // UTF-8 text includes the terminating NUL.
	for ( U32 i = 0; i < length; i++ )
	{
		bytes += 1 + ( text[i] >= 128 || ( text[i] == '\n' && ( ! i || text[i - 1] != '\r' ) ) );
	}
	if ( bytes > RFB_CLIPBOARD_LIMIT )
	{
		return ( FALSE );
	}

	U8 *	 plain		= mem_Alloc ( 4 + bytes );
	ZLibSize size		= CompressBound ( 4 + bytes );
	U8 *	 compressed = mem_Alloc ( size );
	S32		 error		= FALSE;

	if ( plain && compressed )
	{
		plain[0] = bytes >> 24;
		plain[1] = bytes >> 16;
		plain[2] = bytes >> 8;
		plain[3] = bytes;
		U8 * out = plain + 4;
		for ( U32 i = 0; i < length; i++ )
		{
			U8 ch = text[i];
			if ( ch >= 128 )
			{
				*out++ = 0xc0 | ( ch >> 6 );
				*out++ = 0x80 | ( ch & 63 );
			}
			else
			{
				if ( ch == '\n' && ( ! i || text[i - 1] != '\r' ) )
				{
					*out++ = '\r';
				}
				*out++ = ch;
			}
		}
		*out = 0;

		if ( Compress2 ( compressed, &size, plain, 4 + bytes, Z_DEFAULT_COMPRESSION ) == Z_OK
			 && size <= RFB_CLIPBOARD_LIMIT - 4 )
		{
			error = SendExtendedClipboard ( cfg, CLIP_Provide | CLIP_Text, compressed, size );
		}
	}
	if ( plain )
	{
		mem_Free ( plain );
	}
	if ( compressed )
	{
		mem_Free ( compressed );
	}
	return ( error );
}

S32
Send_ClipboardPending ( struct Config * cfg )
{
	Forbid ();
	U32 peer				  = cfg->cfg_ClipboardPeerFlags;
	U32 pending				  = cfg->cfg_ClipboardPending & peer;
	cfg->cfg_ClipboardPending = 0;
	Permit ();

	if ( ( pending & CLIP_Request ) && ( peer & CLIP_Text ) && SendExtendedClipboard ( cfg, CLIP_Request | CLIP_Text, NULL, 0 ) )
	{
		return ( TRUE );
	}
	if ( ( pending & CLIP_Notify ) && Send_Handle_ClipBoard ( cfg, CLIP_Notify ) )
	{
		return ( TRUE );
	}
	return ( ( pending & CLIP_Provide ) && ( peer & CLIP_Text ) && Send_Handle_ClipBoard ( cfg, CLIP_Provide ) );
}
#endif

S32
Send_Handle_ClipBoard ( struct Config * cfg, U32 action UNUSED )
{
	struct ClipboardMessage header;
	struct VNCMsgPort		port = { 0 };
	struct IOClipReq *		ioreq;
	struct Library *		base;
	U32						data[3];
	STR						buf;
	S32						len;
	S32						error = FALSE;
#ifdef HAVE_ZLIB
	S32 notified = FALSE;
	if ( ! action && cfg->cfg_ExtendedClipboard && ( cfg->cfg_ClipboardPeerFlags & CLIP_Notify ) )
	{
		action = CLIP_Notify;
	}
#endif

	buf	 = NULL;
	base = NULL;
	//	port = NULL;
	ioreq = NULL;

	if ( cfg->cfg_Active_Settings.SendClipboard )
	{
		if ( ! MsgPort_Init ( &port ) )
		{
			Log_PrintF ( cfg, LOGTYPE_Error, "ClipHandle - Error creating MsgPort" );
			goto bailout;
		}

		//		port = AllocSysObjectTags( ASOT_PORT,
		//			TAG_END
		//		);
		//
		//		if ( port == NULL )
		//		{
		//			Log_PrintF( cfg, LOGTYPE_Error, "ClipHandle - Error creating MsgPort" );
		//			goto bailout;
		//		}

#ifdef _AOS4_

		ioreq = AllocSysObjectTags ( ASOT_IOREQUEST, ASOIOR_ReplyPort, &port.vmp_MsgPort, ASOIOR_Size,
									 sizeof ( struct IOClipReq ), TAG_END );

#else

		ioreq = (PTR)CreateIORequest ( &port.vmp_MsgPort, sizeof ( struct IOClipReq ) );

#endif

		if ( ! ioreq )
		{
			Log_PrintF ( cfg, LOGTYPE_Error, "ClipHandle - Error creating IORequest" );
			goto bailout;
		}

		if ( OpenDevice ( "clipboard.device", 0, (PTR)ioreq, 0 ) )
		{
			Log_PrintF ( cfg, LOGTYPE_Error, "ClipHandle - Error opening ClipBoard" );
			goto bailout;
		}

		base = (PTR)ioreq->io_Device;

		// --

		ioreq->io_Offset  = 0;
		ioreq->io_Error	  = 0;
		ioreq->io_ClipID  = 0;
		ioreq->io_Data	  = (PTR)data;
		ioreq->io_Length  = 12;
		ioreq->io_Command = CMD_READ;

		if ( DoIO ( (PTR)ioreq ) )
		{
			Log_PrintF ( cfg, LOGTYPE_Error, "ClipHandle - Error reading from ClipBoard" );
			goto bailout;
		}

		if ( ioreq->io_Actual != 12 )
		{
			Log_PrintF ( cfg, LOGTYPE_Error, "ClipHandle - Error invalid length" );
			goto bailout;
		}

		if ( data[0] != ID_FORM )
		{
			Log_PrintF ( cfg, LOGTYPE_Error, "ClipHandle - Error invalid data header" );
			goto bailout;
		}

		if ( data[2] != ID_FTXT )
		{
			Log_PrintF ( cfg, LOGTYPE_Error, "ClipHandle - Unsupported IFF type" );
			goto bailout;
		}

		// Parse IFF .. Find CHRS Chunk

		while ( TRUE )
		{
			ioreq->io_Data	  = (PTR)data;
			ioreq->io_Length  = 8;
			ioreq->io_Command = CMD_READ;

			if ( DoIO ( (PTR)ioreq ) )
			{
				Log_PrintF ( cfg, LOGTYPE_Error, "ClipHandle - Error reading data" );
				goto bailout;
			}

			if ( ioreq->io_Actual != 8 )
			{
				Log_PrintF ( cfg, LOGTYPE_Error, "ClipHandle - Error invalid length" );
				goto bailout;
			}

			if ( data[0] == ID_CHRS )
			{
				break;
			}

			// -- Skip Chunk

			len = data[1];
			len += 1;
			len &= ~1;

			ioreq->io_Data	  = NULL;
			ioreq->io_Length  = len;
			ioreq->io_Command = CMD_READ;

			if ( DoIO ( (PTR)ioreq ) )
			{
				Log_PrintF ( cfg, LOGTYPE_Error, "ClipHandle - Error skipping data" );
				goto bailout;
			}
		}

		if ( data[1] > RFB_CLIPBOARD_LIMIT )
		{
			Log_PrintF ( cfg, LOGTYPE_Warning, "Clipboard text exceeds the 16 MiB transfer limit" );
			goto bailout;
		}

#ifdef HAVE_ZLIB
		if ( action == CLIP_Notify )
		{
			error	 = SendExtendedClipboard ( cfg, CLIP_Notify | ( data[1] ? CLIP_Text : 0 ), NULL, 0 );
			notified = TRUE;
			goto bailout;
		}
#endif

		if ( ! data[1] )
		{
#ifdef HAVE_ZLIB
			if ( action == CLIP_Provide )
			{
				error = ProvideClipboardText ( cfg, NULL, 0 );
			}
#endif
			goto bailout;
		}
		buf = mem_Alloc ( data[1] );

		if ( buf == NULL )
		{
			Log_PrintF ( cfg, LOGTYPE_Error, "ClipHandle - Error allocating memory (%ld)", data[1] );
			goto bailout;
		}

		ioreq->io_Data	  = buf;
		ioreq->io_Length  = data[1];
		ioreq->io_Command = CMD_READ;

		if ( DoIO ( (PTR)ioreq ) || ioreq->io_Actual != data[1] )
		{
			Log_PrintF ( cfg, LOGTYPE_Error, "ClipHandle - Error reading data" );
			goto bailout;
		}

#ifdef HAVE_ZLIB
		if ( action == CLIP_Provide )
		{
			error = ProvideClipboardText ( cfg, (const U8 *)buf, data[1] );
			goto bailout;
		}
#endif

		header.cm_Type	 = 3; // Server Cut Text
		header.cm_Pad	 = 0;
		header.cm_Pad2	 = 0;
		header.cm_Pad3	 = 0;
		header.cm_Length = data[1];

		error = Func_NetSend ( cfg, &header, sizeof ( header ) ) != sizeof ( header )
				|| Func_NetSend ( cfg, buf, data[1] ) != (S32)data[1];
	}

	// --

bailout:

	if ( buf )
	{
		mem_Free ( buf );
	}

	if ( base )
	{
		// -- Reading past end to indicate we are done,
		// it's a ClipBoard thing.

		ioreq->io_Actual = 1;

		while ( ioreq->io_Actual )
		{
			ioreq->io_Data	  = NULL;
			ioreq->io_Actual  = 1;
			ioreq->io_Length  = 1024 * 1024;
			ioreq->io_Command = CMD_READ;

			if ( DoIO ( (PTR)ioreq ) )
			{
				break;
			}
		}

		// --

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

	//	if ( port )
	//	{
	//		FreeSysObject( ASOT_PORT, port );
	//	}

#ifdef HAVE_ZLIB
	if ( action == CLIP_Notify && ! notified )
	{
		error = SendExtendedClipboard ( cfg, CLIP_Notify, NULL, 0 );
	}
#endif
	return ( error );
}

// --
