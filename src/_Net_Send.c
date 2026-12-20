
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
myProcess_Main ( struct Config * cfg )
{
	struct UpdateNode * un;
	enum UpdateStat		stat;
	U32					mask;
	S32					established = FALSE;

#ifndef HAVE_AMISSL
	if ( Config_TLSRequired ( &cfg->cfg_Active_Settings ) )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "TLS is configured but this rVNCd build lacks TLS" );
		goto bailout;
	}
#endif

	// -- Exchange VNC Info

	if ( DoVerbose > 0 )
	{
		SHELLBUF_PRINTF ( "\nVNC Init [1/6]\n\n" );
	}

	if ( VNC_Version ( cfg ) )
	{
		goto bailout;
	}

	if ( DoVerbose > 0 )
	{
		SHELLBUF_PRINTF ( "\nVNC Init [2/6]\n\n" );
	}

	switch ( cfg->NetSend_ClientProtocol )
	{
		case VNCProtocol_33:
		{
			if ( VNC_Authenticate_33 ( cfg ) )
			{
				goto bailout;
			}
			break;
		}

		case VNCProtocol_37:
		case VNCProtocol_38:
		{
			if ( VNC_Authenticate_List ( cfg ) )
			{
				goto bailout;
			}
			break;
		}

		default:
		{
			Log_PrintF ( cfg, LOGTYPE_Error, "Invalid Client Protocol type (%d)", cfg->NetSend_ClientProtocol );
			goto bailout;
		}
	}

	if ( DoVerbose > 0 )
	{
		SHELLBUF_PRINTF ( "\nVNC Init [3/6]\n\n" );
	}

	if ( VNC_ClientInit ( cfg ) )
	{
		goto bailout;
	}

	if ( DoVerbose > 0 )
	{
		SHELLBUF_PRINTF ( "VNC Init [4/6]\n\n" );
	}

	if ( VNC_ServerInit ( cfg ) )
	{
		goto bailout;
	}

	if ( DoVerbose > 0 )
	{
		SHELLBUF_PRINTF ( "VNC Init [5/6]\n\n" );
	}

	established = TRUE;
	if ( cfg->cfg_Active_Settings.DisableBlanker )
		Func_Blanker_Disable ( cfg );
	if ( cfg->cfg_Active_Settings.SendClipboard && Send_Install_ClipHook ( cfg ) )
		Log_PrintF ( cfg, LOGTYPE_Warning, "Could not install the clipboard change hook" );

	struct CommandSession * msg = mem_AllocClr ( sizeof ( *msg ) );
	if ( msg )
	{
		msg->cs_Command	 = CMD_Session;
		msg->cs_Starting = 1;
		MsgPort_PutMsg ( &CmdMsgPort, &msg->cs_Message );
	}
	if ( cfg->cfg_ActionsUserConnectEnable )
		DoAction_UserConnect ( cfg );

	// -- NetRead can now Read Requests

	cfg->NetRead_Idle = FALSE;

	// --

	// Clear ClipBoard signal
	SetSignal ( 0, cfg->NetSend_ClipBoardSignal );

	if ( DoVerbose > 0 )
	{
		Log_PrintF ( cfg, LOGTYPE_Info, "Client Connected" );
		SHELLBUF_PRINTF ( "VNC Init [6/6] -- Rock'n Roll\n\n" );
	}

	// --

	cfg->cfg_KickUser = 0;

	while ( ( cfg->cfg_ClientRunning ) && ( ! cfg->cfg_ServerShutdown ) && ( ! cfg->cfg_KickUser ) )
	{
		if ( cfg->cfg_Active_Settings.SendWatchDog )
		{
			WatchDog_StartTimer ( cfg );
		}

		ObtainSemaphore ( &cfg->Server_UpdateSema );

		un = List_GetHead ( &cfg->Server_UpdateList );

		ReleaseSemaphore ( &cfg->Server_UpdateSema );

		if ( un )
		{
			switch ( un->un_Type )
			{
				case UT_UpdateRequest:
				{
					stat = NewUpdateReq_Msg ( cfg, un );
					break;
				}

				case UT_PixelMessage:
				{
					stat = NewPixelFmt_Msg ( cfg, un );
					break;
				}

				case UT_EncodingMsg:
				{
					stat = NewEncoding_Msg ( cfg, un );
					break;
				}

				case UT_DesktopResize:
					stat = NewDesktopResize_Msg ( cfg );
					break;

				case UT_Beep:
				{
					stat = NewBeep_Msg ( cfg, un );
					break;
				}

#ifdef _AOS4_
				case UT_UltraFile:
					stat = RVNCUltraFileHandle ( cfg, un );
					break;
				case UT_Media:
					stat = RVNCServerMediaHandle ( cfg, un );
					break;
#endif
				default:
				{
					stat = US_Wait;
					//					stat = US_Error;
					break;
				}
			}

			// --
			// Move UpdateNode to Free List

			if ( stat == US_Handled )
			{
				if ( un->un_Buffer )
				{
					mem_Free ( un->un_Buffer );
					un->un_Buffer = NULL;
				}

				ObtainSemaphore ( &cfg->Server_UpdateSema );

#ifdef _AOS4_
				if ( un->un_Type == UT_Media )
					--cfg->cfg_MediaQueued;
				if ( un->un_Type == UT_UltraFile )
					--cfg->cfg_UltraFileQueued;
#endif
				Remove ( &un->un_Node );
				List_AddTail ( &cfg->Server_UpdateFree, &un->un_Node );

				ReleaseSemaphore ( &cfg->Server_UpdateSema );
			}
			else if ( stat == US_Wait && un->un_Type == UT_UpdateRequest )
			{
				ObtainSemaphore ( &cfg->Server_UpdateSema );
				if ( List_GetNext ( un ) )
				{
					Remove ( &un->un_Node );
					List_AddTail ( &cfg->Server_UpdateList, &un->un_Node );
				}
				ReleaseSemaphore ( &cfg->Server_UpdateSema );
			}
		}
		else
		{
			stat = US_Wait;
		}

#ifdef _AOS4_
		if ( stat != US_Error )
		{
			enum UpdateStat transfer = RVNCUltraFilePoll ( cfg );
			if ( transfer == US_Error || RVNCServerMediaPoll ( cfg ) )
				stat = US_Error;
			else if ( stat == US_Wait && transfer == US_Handled )
				stat = US_Handled;
		}
#endif
		if ( cfg->cfg_Active_Settings.SendWatchDog )
		{
			WatchDog_StopTimer ( cfg );
		}

		/**/ if ( stat == US_Error ) // Error
		{
			if ( ! cfg->cfg_NetReason )
			{
				cfg->cfg_NetReason = mem_ASPrintF ( "Internal: NewBufferUpdate Failed" );
			}
			break;
		}
		else if ( stat == US_Wait ) // No Change
		{
			struct VNCTimeVal start;
			struct VNCTimeVal stop;

			GetSysTime ( (PTR)&start );
#ifdef _AOS4_
			Delay ( cfg->cfg_Media ? 1 : 2 );
#else
			Delay ( 2 );
#endif
			GetSysTime ( (PTR)&stop );

			SubTime ( (PTR)&stop, (PTR)&start );

			Disable ();
			AddTime ( (PTR)&cfg->SessionStatus.si_Pixel_Time_Wait, (PTR)&stop );
			Enable ();
		}

		// --

		mask = CheckSignal ( NET_EXIT_SIGNAL | cfg->NetSend_ClipBoardSignal );

		if ( ( ( mask & ( NET_EXIT_SIGNAL ) ) == ( NET_EXIT_SIGNAL ) ) && ( cfg->NetSend_Exit ) )
		{
			cfg->cfg_ServerShutdown = TRUE;
			break;
		}

		if ( ( mask & cfg->NetSend_ClipBoardSignal ) && Send_Handle_ClipBoard ( cfg, 0 ) )
		{
			break;
		}
#ifdef HAVE_ZLIB
		if ( cfg->cfg_ExtendedClipboard && Send_ClipboardPending ( cfg ) )
		{
			break;
		}
#endif
	}

bailout:

	// --

	// --

	if ( established )
		myPrintSessionInfo ( cfg );

	cfg->cfg_ClientRunning = FALSE;
	return established;
}

// --

static S32
myProcess_Init ( struct Config * cfg, S32 * userCounted )
{
	PTR buf;
	S32 retval;
	S32 size;
	S32 cnt;

	retval = FALSE;

	// --

	cfg->cfg_ClientRunning		   = TRUE;
	cfg->NetSend_ClientSocket	   = -1;
	cfg->NetSend_ClipBoardSignalNr = -1;
	cfg->NetSend_ClipBoardSignal   = 0;
#ifdef HAVE_ZLIB
	cfg->cfg_ExtendedClipboard = FALSE;
	cfg->cfg_ClipboardPending  = 0;
#endif
	cfg->GfxRead_Screen_SupportChange = FALSE;

	// --

	Log_PrintF ( cfg, LOGTYPE_Info, "Client Starting up .. " );

	// --

	// 1x Tile chunky .. max 256x256x4 + 4096
	size = cfg->GfxRead_Screen_TileSize * cfg->GfxRead_Screen_TileSize * 4;
	size += ( 1 * 4096 ); // Space for Headers
	size += 4095;		  // Round up to 4k page
	size &= ~4095;

#ifdef _AOS4_

	buf = AllocVecTags ( size, AVT_PhysicalAlignment, 4096, AVT_Contiguous, TRUE, AVT_Alignment, 4096, AVT_Lock, TRUE, TAG_END );

#else

	buf = AllocVec ( size, MEMF_ANY );

#endif

	if ( ! buf )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "Error allocating memory (%ld Bytes)", size );
		goto bailout;
	}

	cfg->NetSend_SendBuffer		= buf;
	cfg->NetSend_SendBufferSize = size;

	// --

	// 1x Tile chunky .. max 256x256x4
	size = cfg->GfxRead_Screen_TileSize * cfg->GfxRead_Screen_TileSize * 4;
	size += 4095; // Round up to 4k page
	size &= ~4095;

#ifdef _AOS4_

	buf = AllocVecTags ( size, AVT_PhysicalAlignment, 4096, AVT_Contiguous, TRUE, AVT_Alignment, 4096, AVT_Lock, TRUE, TAG_END );

#else

	buf = AllocVec ( size, MEMF_ANY );

#endif

	if ( ! buf )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "Error allocating memory (%ld Bytes)", size );
		goto bailout;
	}

	cfg->NetSend_EncBuffer	   = buf;
	cfg->NetSend_EncBufferSize = size;

	// --

	if ( cfg->UserCount == 0 )
	{
		cfg->GfxRead_Encode_ActivePixelSet = FALSE;
		cfg->cfg_LastRect				   = FALSE;
		cfg->cfg_DesktopSize			   = FALSE;
		cfg->cfg_ExtendedDesktopSize	   = FALSE;
		cfg->NetSend_CopyLength			   = 0;
		cfg->NetSend_Frame				   = 0;
		memset ( &cfg->NetSend_Encodings1, 0, ENCODE_LAST * sizeof ( U8 ) );
		memset ( &cfg->NetSend_Encodings2, 0, ENCODE_LAST * sizeof ( struct myEncNode ) );
		memset ( &cfg->GfxRead_Encode_ActivePixel, 100, sizeof ( struct PixelMessage ) );

		// Always have Raw Enabled
		cfg->NetSend_Encodings1[ENCODE_Raw]			= TRUE;
		cfg->NetSend_Encodings2[ENCODE_Raw].Pos		= 0;
		cfg->NetSend_Encodings2[ENCODE_Raw].Enabled = TRUE;
		cfg->NetSend_Encodings2[ENCODE_Raw].EncType = TRUE;
	}

	// -- Wakeup GfxRead

	Forbid ();
	cfg->cfg_UserConnectSignal = TRUE;
	cfg->UserCount++;
	*userCounted = TRUE;
	Permit ();

	for ( cnt = 0; cnt < 50; cnt++ )
	{
		if ( cfg->cfg_UserConnectSignal )
		{
			Delay ( 2 );
		}
		else
		{
			break;
		}
	}

	// --

	if ( Tile_SendBuffer_Init ( cfg ) )
	{
#ifdef DEBUG
		SHELLBUF_PRINTF ( "Tile_SendBuffer_Init() failed\n" );
#endif
		goto bailout;
	}

	// --

	if ( Send_Open_Socket ( cfg ) )
	{
#ifdef DEBUG
		SHELLBUF_PRINTF ( "Send_Open_Socket() failed\n" );
#endif
		goto bailout;
	}

	// --

	if ( myStart_Net_Read ( cfg ) )
	{
#ifdef DEBUG
		SHELLBUF_PRINTF ( "myStart_Net_Read() failed\n" );
#endif
		goto bailout;
	}

	if ( cfg->cfg_Active_Settings.SendWatchDog )
	{
		if ( myStart_WatchDog ( cfg ) )
		{
#ifdef DEBUG
			SHELLBUF_PRINTF ( "myStart_WatchDog() failed\n" );
#endif
			goto bailout;
		}
	}

	// -- Setup Z Library

#ifdef HAVE_ZLIB
	ZLib_Setup ( cfg );
#endif // HAVE_ZLIB

	// --

	retval = TRUE;

bailout:

	return ( retval );
}

// --

static void
myProcess_Free ( struct Config * cfg, S32 established, S32 userCounted )
{
	S32 cnt;

	// --

	Log_PrintF ( cfg, LOGTYPE_Info, "Shutting down .. " );
	cfg->cfg_ClientRunning = FALSE;

	// --

#ifdef HAVE_ZLIB
	ZLib_Cleanup ( cfg );
#endif // HAVE_ZLIB

	myStop_WatchDog ( cfg );

	myStop_Net_Read ( cfg );
	struct UpdateNode * un;
	ObtainSemaphore ( &cfg->Server_UpdateSema );

	while ( TRUE )
	{
		un = List_RemHead ( &cfg->Server_UpdateList );

		if ( ! un )
		{
			break;
		}

		if ( un->un_Buffer )
		{
			mem_Free ( un->un_Buffer );
			un->un_Buffer = NULL;
		}

		List_AddTail ( &cfg->Server_UpdateFree, &un->un_Node );
	}

	ReleaseSemaphore ( &cfg->Server_UpdateSema );

#ifdef _AOS4_
	RVNCServerMediaClose ( cfg );
	RVNCUltraFileClose ( cfg );
#endif
#ifdef HAVE_AMISSL
	RVNCTLSClose ( cfg->cfg_TLS );
	cfg->cfg_TLS = NULL;
#endif

	Send_Close_Socket ( cfg );

	Tile_SendBuffer_Free ( cfg );

	// --

	if ( cfg->NetSend_CopyPixels )
	{
		mem_Free ( cfg->NetSend_CopyPixels );
		cfg->NetSend_CopyPixels = NULL;
	}

	if ( cfg->NetSend_EncBuffer )
	{
#ifdef _AOS4_
		UnlockMem ( cfg->NetSend_EncBuffer, cfg->NetSend_EncBufferSize );
#endif
		FreeVec ( cfg->NetSend_EncBuffer );
		cfg->NetSend_EncBuffer = NULL;
	}

	if ( cfg->NetSend_SendBuffer )
	{
#ifdef _AOS4_
		UnlockMem ( cfg->NetSend_SendBuffer, cfg->NetSend_SendBufferSize );
#endif
		FreeVec ( cfg->NetSend_SendBuffer );
		cfg->NetSend_SendBuffer = NULL;
	}

	// --

	if ( ! userCounted )
	{
		return;
	}

	if ( cfg->UserCount == 1 )
	{
		if ( established && cfg->cfg_Active_Settings.DisableBlanker )
		{
			Func_Blanker_Enable ( cfg );
		}

		if ( established && cfg->cfg_Active_Settings.SendClipboard )
		{
			Send_Remove_ClipHook ( cfg );
		}

		// --

		Forbid ();
		cfg->cfg_UserDisconnectSignal = TRUE;
		cfg->UserCount--;
		Permit ();

		for ( cnt = 0; cnt < 50; cnt++ )
		{
			if ( cfg->cfg_UserDisconnectSignal )
			{
				Delay ( 2 );
			}
			else
			{
				break;
			}
		}
	}
	else
	{
		Forbid ();
		cfg->UserCount--;
		Permit ();
	}

	// --
}

// --

static void
myServerProcess ( void )
{
	struct CommandSession * msg;
	struct StartMessage *	sm;
	struct Config *			Config;
	struct Task *			Parent;
	struct Task *			Self;
	S32						stat;
	S32						established = FALSE;
	S32						userCounted = FALSE;

	//--------

	Self = FindTask ( NULL );

	while ( TRUE )
	{
		sm = Self->tc_UserData;

		if ( sm )
		{
			break;
		}

		Delay ( 2 );
	}

	Parent = NULL;
	Config = sm->Config;

	//--------

	Config->NetSend_Exit	  = NULL;
	Config->cfg_NetSendStatus = PROCESS_Starting;

	stat = myProcess_Init ( Config, &userCounted );

	if ( stat )
	{
		Config->NetSend_Task	  = Self;
		Config->cfg_NetSendStatus = PROCESS_Running;

		// Set signal after Status
		Process_ReplyStart ( sm, TRUE );

		// --

		if ( Config->cfg_NetReason )
		{
			mem_Free ( Config->cfg_NetReason );
			Config->cfg_NetReason = NULL;
		}

		// --

		SetTaskPri ( Self, PRI_NETSEND );
		established = myProcess_Main ( Config );
		SetTaskPri ( Self, PRI_SHUTDOWN );

		Parent = Process_BeginCleanup ( &Config->cfg_NetSendStatus, &Config->NetSend_Task, &Config->NetSend_Exit );

		// --

		if ( Config->cfg_NetReason )
		{
			Log_PrintF ( Config, LOGTYPE_Info, "Client Shutdown .. %s", Config->cfg_NetReason );
			mem_Free ( Config->cfg_NetReason );
			Config->cfg_NetReason = NULL;
		}
		else if ( Parent )
		{
			Log_PrintF ( Config, LOGTYPE_Info, "Client Shutdown .. Normal shutdown" );
		}

		// --

		msg = established ? mem_AllocClr ( sizeof ( struct CommandSession ) ) : NULL;

		if ( msg )
		{
			msg->cs_Command	 = CMD_Session;
			msg->cs_Starting = 0;

			MsgPort_PutMsg ( &CmdMsgPort, &msg->cs_Message );
		}

		// --

		if ( established && Config->cfg_ActionsUserDisconnectEnable )
		{
			DoAction_UserDisconnect ( Config );
		}
	}

	myProcess_Free ( Config, established, userCounted );

	Config->cfg_NetSendStatus = PROCESS_Stopped;

	//--------

	if ( ! stat )
	{
		Process_ReplyStart ( sm, FALSE );
	}
	else if ( Parent )
	{
		Forbid ();
		Signal ( Parent, SIGBREAKF_CTRL_F );
	}
}

// --

S32
myStart_Net_Send ( struct Config * cfg )
{
	struct StartMessage msg;
	struct Process *	process;
	S32					error;
	S32					signal;

	error = TRUE;

	if ( DoVerbose > 2 )
	{
		SHELLBUF_PRINTF ( "myStart_Net_Send\n" );
	}

	// 0 = off, 1 = starting, 2 = running, 3 = shutting down

	while ( ( cfg->cfg_NetSendStatus == PROCESS_Starting ) || ( cfg->cfg_NetSendStatus == PROCESS_Stopping ) )
	{
		Delay ( 2 );
	}

	if ( cfg->cfg_NetSendStatus == PROCESS_Stopped )
	{
		signal = AllocSignal ( -1 );
		if ( signal < 0 )
		{
			return ( TRUE );
		}
		msg.Parent = FindTask ( NULL );
		msg.Signal = 1UL << signal;
		msg.Config = cfg;

#ifdef _AOS4_

		process = CreateNewProcTags ( NP_Name, "rVNCd : Net Send Process", NP_Priority, PRI_STARTUP, NP_Entry, myServerProcess,
									  NP_Child, TRUE, NP_UserData, &msg, TAG_END );

#else

		process = CreateNewProcTags ( NP_Name, "rVNCd : Net Send Process", NP_Priority, PRI_STARTUP, NP_Entry, myServerProcess,
									  TAG_END );

#endif

		if ( process )
		{
#ifndef _AOS4_
			process->pr_Task.tc_UserData = &msg;
#endif

			Wait ( msg.Signal );
			error = ! msg.Started;
		}
		FreeSignal ( signal );
	}
	else if ( cfg->cfg_NetSendStatus == PROCESS_Running )
	{
		error = FALSE;
	}

	return ( error );
}

// --

void
myStop_Net_Send ( struct Config * cfg )
{
	Process_Stop ( &cfg->cfg_NetSendStatus, &cfg->NetSend_Task, &cfg->NetSend_Exit, NULL, "NetSend" );
}

// --
