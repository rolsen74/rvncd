
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --

S32
VNC_AuthChallenge ( struct Config * cfg, U8 * data, U32 length )
{
#ifdef _AOS4_
	struct VNCMsgPort port	  = { 0 };
	struct IOStdReq * request = NULL;
	U32				  done	  = 0;
	if ( MsgPort_Init ( &port ) )
		request = AllocSysObjectTags ( ASOT_IOREQUEST, ASOIOR_Size, sizeof ( *request ), ASOIOR_ReplyPort, &port.vmp_MsgPort,
									   TAG_END );
	if ( request && ! OpenDevice ( TIMERNAME, UNIT_ENTROPY, (PTR)request, 0 ) )
	{
		while ( done < length )
		{
			request->io_Command = TR_READENTROPY;
			request->io_Data	= data + done;
			request->io_Length	= length - done;
			request->io_Actual	= 0;
			if ( DoIO ( (PTR)request ) || ! request->io_Actual || request->io_Actual > length - done )
				break;
			done += request->io_Actual;
		}
		CloseDevice ( (PTR)request );
	}
	if ( request )
		FreeSysObject ( ASOT_IOREQUEST, request );
	MsgPort_Free ( &port );
	if ( done != length )
		Log_PrintF ( cfg, LOGTYPE_Error, "timer.device could not provide a VNC authentication challenge" );
	return done == length;
#else
	U32 i;
	(void)cfg;
	for ( i = 0; i < length; ++i )
		data[i] = rand () & 0xff;
	return TRUE;
#endif
}

static S32
doAuth ( struct Config * cfg )
{
	U8 *  Response; //[16];
	U8	  Challenge[16];
	U8	  Password[8];
	U32 * auth;
	S32	  rejected;
	S32	  stat;
	S32	  cnt;
	S32	  rc;

	rejected = TRUE;

	auth	 = (PTR)cfg->NetSend_SendBuffer;
	Response = (PTR)cfg->NetSend_SendBuffer;

	// --

	*auth = 2; // Need Auth

	rc = Func_NetSend ( cfg, auth, 4 );

	if ( rc <= 0 )
	{
		goto bailout;
	}

	// -- Send Challenge

	if ( ! VNC_AuthChallenge ( cfg, Challenge, sizeof ( Challenge ) ) )
		goto bailout;

	memcpy ( cfg->NetSend_SendBuffer, Challenge, 16 );

	rc = Func_NetSend ( cfg, cfg->NetSend_SendBuffer, 16 );

	if ( rc <= 0 )
	{
		goto bailout;
	}

	// -- Read Response

	rc = Func_NetRead ( cfg, cfg->NetSend_SendBuffer, 16, MSG_WAITALL );

	if ( rc <= 0 )
	{
		goto bailout;
	}

	// -- Check Response

	for ( cnt = 0; cnt < 8 && cfg->cfg_Active_Settings.Password[cnt]; cnt++ )
	{
		Password[cnt] = cfg->cfg_Active_Settings.Password[cnt];
	}

	for ( ; cnt < 8; cnt++ )
	{
		Password[cnt] = 0;
	}

	deskey ( Password, DE1 );

	des ( &Response[0], &Response[0] );
	des ( &Response[8], &Response[8] );

	stat = memcmp ( Challenge, Response, 16 );

	// 0 = Okay
	// 1 = Failed .. this also closes connection .. no retries
	// 2 = Too Many fails.. close connection
	*auth = ( stat ) ? 1 : 0;

	if ( *auth )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "Password authenticate failed" );
	}
	else
	{
		Log_PrintF ( cfg, LOGTYPE_Info, "Password accepted" );
	}

	rc = Func_NetSend ( cfg, auth, 4 );

	if ( rc <= 0 )
	{
		goto bailout;
	}

	rejected = ( stat ) ? TRUE : FALSE;

bailout:

	return ( rejected );
}

// --

static S32
doNoAuth ( struct Config * cfg )
{
	U32 * auth;
	S32	  rejected;
	S32	  rc;

	rejected = TRUE;

	auth = (PTR)cfg->NetSend_SendBuffer;

	*auth = 1; // No Auth

	rc = Func_NetSend ( cfg, auth, 4 );

	if ( rc <= 0 )
	{
		goto bailout;
	}

	rejected = FALSE;

bailout:

	return ( rejected );
}

// --

S32
VNC_Authenticate_33 ( struct Config * cfg )
{
#ifdef HAVE_AMISSL
	if ( Config_TLSRequired ( &cfg->cfg_Active_Settings ) )
	{
		U32	 result[2] = { 0, sizeof ( "TLS requires RFB 3.8" ) - 1 };
		char reason[]  = "TLS requires RFB 3.8";
		if ( Func_NetSend ( cfg, result, sizeof ( result ) ) == sizeof ( result ) )
			Func_NetSend ( cfg, reason, result[1] );
		return ( TRUE );
	}
#endif

	S32 rejected;

	if ( cfg->cfg_Active_Settings.Password[0] )
	{
		rejected = doAuth ( cfg );
	}
	else
	{
		rejected = doNoAuth ( cfg );
	}

	return ( rejected );
}

// --
