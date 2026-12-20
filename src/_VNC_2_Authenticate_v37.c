
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"
#ifdef HAVE_AMISSL
#include "RFB_TLS.h"
#endif

// --

static S32
SendSecurityResult ( struct Config * cfg, S32 failed )
{
	U32	 result[2];
	char reason[] = "VNC authentication failed";
	S32	 size;

	result[0] = failed ? 1 : 0;
	result[1] = sizeof ( reason ) - 1;
	size	  = ( ( failed ) && ( cfg->NetSend_ClientProtocol == VNCProtocol_38 ) ) ? sizeof ( result ) : sizeof ( result[0] );

	if ( Func_NetSend ( cfg, result, size ) != size )
	{
		return ( TRUE );
	}

	if ( size == sizeof ( result ) )
	{
		if ( Func_NetSend ( cfg, reason, result[1] ) != (S32)result[1] )
		{
			return ( TRUE );
		}
	}

	return ( failed );
}

static S32
doAuth_Type_2 ( struct Config * cfg )
{
	U8 * Response;
	U8	 Challenge[16];
	U8	 Password[8];
	S32	 rejected;
	S32	 stat;
	S32	 cnt;
	S32	 rc;

	rejected = TRUE;

	Response = (PTR)cfg->NetSend_SendBuffer;

	// -- Init Supported Auth Types

	// -- Send Challenge

#ifdef HAVE_AMISSL
	if ( cfg->cfg_TLS )
	{
		if ( ! RVNCTLSRandom ( cfg->cfg_TLS, Challenge, sizeof ( Challenge ) ) )
		{
			Log_PrintF ( cfg, LOGTYPE_Error, "Could not generate a VNC authentication challenge" );
			goto bailout;
		}
	}
	else
#endif
		if ( ! VNC_AuthChallenge ( cfg, Challenge, sizeof ( Challenge ) ) )
		goto bailout;

	memcpy ( cfg->NetSend_SendBuffer, Challenge, 16 );

	rc = Func_NetSend ( cfg, cfg->NetSend_SendBuffer, 16 );

	if ( rc != 16 )
	{
		goto bailout;
	}

	// -- Read Response

	rc = Func_NetRead ( cfg, cfg->NetSend_SendBuffer, 16, MSG_WAITALL );

	if ( rc != 16 )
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

	rejected = SendSecurityResult ( cfg, stat != 0 );

bailout:

	return ( rejected );
}

// --

#ifdef HAVE_AMISSL
static S32
AuthenticateVeNCrypt ( struct Config * cfg, const char * cert, const char * key )
{
	U8 version[2] = { 0, 2 };
	U8 selection[2];
	U8 offer[6] = { 0, 1, 0, 0, 1, 0 };
	U8 allowed	= 1;
	U8 reply[4];
	U8 subtype = cfg->cfg_Active_Settings.Password[0] ? 5 : 4;

	if ( cfg->NetSend_ClientProtocol != VNCProtocol_38 || ! *cert || ! *key )
	{
		return ( TRUE );
	}
	offer[5] = subtype;
	if ( Func_NetSend ( cfg, version, 2 ) != 2 || Func_NetRead ( cfg, selection, 2, MSG_WAITALL ) != 2
		 || memcmp ( version, selection, sizeof ( version ) )
		 || Func_NetSend ( cfg, offer, sizeof ( offer ) ) != sizeof ( offer ) || Func_NetRead ( cfg, reply, 4, MSG_WAITALL ) != 4
		 || memcmp ( reply, offer + 2, sizeof ( reply ) ) || Func_NetSend ( cfg, &allowed, 1 ) != 1 )
	{
		return ( TRUE );
	}
	cfg->cfg_TLS = RVNCTLSOpen ( cfg->NetSend_ISocket, cfg->NetSend_ClientSocket, NULL, NULL, cert, key );
	if ( ! cfg->cfg_TLS )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "VeNCrypt TLS failed to initialize or negotiate" );
		return ( TRUE );
	}
	return ( subtype == 5 ? doAuth_Type_2 ( cfg ) : SendSecurityResult ( cfg, FALSE ) );
}
#endif

S32
VNC_Authenticate_List ( struct Config * cfg )
{
	U8	types[3];
	U8	selected;
	S32 rejected;

	types[0] = 1;
	types[1] = cfg->cfg_Active_Settings.Password[0] ? 2 : 1;
#ifdef HAVE_AMISSL
	char cert[MAX_FEATURE_PATH + 1];
	char key[MAX_FEATURE_PATH + 1];
	if ( Config_TLSRequired ( &cfg->cfg_Active_Settings ) )
		types[1] = 19;
#endif

#ifdef _AOS4_
	if ( types[1] != 1 )
		RVNCUltraFileOpen ( cfg );
	if ( cfg->cfg_UltraFile && cfg->NetSend_ClientProtocol == VNCProtocol_38 )
	{
		types[0] = 2;
		types[2] = RFB_ULTRA_SECURITY;
	}
#endif

	if ( Func_NetSend ( cfg, types, types[0] + 1 ) != types[0] + 1 )
	{
		return ( TRUE );
	}

	if ( Func_NetRead ( cfg, &selected, sizeof ( selected ), MSG_WAITALL ) != sizeof ( selected ) )
	{
		return ( TRUE );
	}

#ifdef _AOS4_
	if ( types[0] == 2 && selected == RFB_ULTRA_SECURITY )
	{
		// UltraVNC announces its extensions, then repeats the security negotiation.
		const U32 continuation = 0xffffffff;
		types[0]			   = 1;
		if ( Func_NetSend ( cfg, (void *)&continuation, sizeof ( continuation ) ) != sizeof ( continuation )
			 || Func_NetSend ( cfg, types, 2 ) != 2 || Func_NetRead ( cfg, &selected, 1, MSG_WAITALL ) != 1 )
			return TRUE;
	}
#endif

	if ( selected != types[1] )
	{
		if ( cfg->NetSend_ClientProtocol == VNCProtocol_38 )
		{
			SendSecurityResult ( cfg, TRUE );
		}
		return ( TRUE );
	}

#ifdef HAVE_AMISSL
	if ( selected == 19 )
	{
		Config_FeaturePath ( "RVNCD_TLS_CERT", cfg->cfg_Active_Settings.TLSCert, cert );
		Config_FeaturePath ( "RVNCD_TLS_KEY", cfg->cfg_Active_Settings.TLSKey, key );
		return AuthenticateVeNCrypt ( cfg, cert, key );
	}
#endif

	if ( selected == 1 )
	{
		return ( ( cfg->NetSend_ClientProtocol == VNCProtocol_38 ) ? SendSecurityResult ( cfg, FALSE ) : FALSE );
	}

	rejected = doAuth_Type_2 ( cfg );
	Log_PrintF ( cfg, rejected ? LOGTYPE_Error : LOGTYPE_Info,
				 rejected ? "Password authentication failed" : "Password accepted" );
	return ( rejected );
}

// --
