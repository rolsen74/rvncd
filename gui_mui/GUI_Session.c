
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --

static Object * SessionWindow;
static Object * SessionText;
static char		SessionContents[768];

void
MUIGUI_RefreshSessionWindow ( struct Config * cfg )
{
	char text[sizeof ( SessionContents )];
	char count[32];
	char duration[64];
	char sent[32];
	char received[32];
	U32	 used;
	U64	 total;

	if ( ! SessionWindow )
		return;

	if ( ! cfg->cfg_SessionUsed )
	{
		strcpy ( text, "No viewer session yet." );
	}
	else
	{
		const S32 * address = cfg->SessionStatus.si_IPAddr;
		LogTime_GetDurationTime ( &cfg->SessionStatus.si_LogTime, duration, sizeof ( duration ) );
		Session_GetBytes ( sent, sizeof ( sent ), cfg->SessionStatus.si_Send_Bytes );
		Session_GetBytes ( received, sizeof ( received ), cfg->SessionStatus.si_Read_Bytes );
		total = cfg->SessionStatus.si_Tiles_Total;
		Session_GetProcent ( count, sizeof ( count ), total, total );
		used = snprintf ( text, sizeof ( text ), "Viewer %ld.%ld.%ld.%ld\nDuration %s\nSent %s, received %s\n\nTotal tiles %s",
						  (long)address[0], (long)address[1], (long)address[2], (long)address[3], duration, sent, received,
						  count );
		for ( U32 i = 0; i < SESSION_TILE_COUNT && used < sizeof ( text ); i++ )
		{
			Session_GetProcent ( count, sizeof ( count ), total, cfg->SessionStatus.si_Tiles[i] );
			used += snprintf ( text + used, sizeof ( text ) - used, "\n%s %s", Session_TileNames[i], count );
		}
	}

	if ( strcmp ( text, SessionContents ) )
	{
		strcpy ( SessionContents, text );
		set ( SessionText, MUIA_Text_Contents, SessionContents );
	}
}

S32
MUIGUI_OpenSessionWindow ( struct Config * cfg )
{
	if ( ! SessionWindow )
	{
		SessionWindow = MUI_NewObject( MUIC_Window,
			MUIA_Window_Title, "rVNCd - Session Information",
			MUIA_Window_RootObject, MUI_NewObject( MUIC_Group,
				MUIA_Group_Child, SessionText = MUI_NewObject( MUIC_Text,
					MUIA_Text_Contents, "",
				End,
			End,
		End;
		if ( ! SessionWindow )
			return TRUE;

		DoMethod( App, OM_ADDMEMBER, SessionWindow );
		DoMethod( SessionWindow, MUIM_Notify, MUIA_Window_CloseRequest, TRUE,
			App, 2, MUIM_Application_ReturnID, GID_CloseSession );
	}

	MUIGUI_RefreshSessionWindow ( cfg );
	set ( SessionWindow, MUIA_Window_Open, TRUE );
	cfg->cfg_WinData[WIN_Session].Status = WINSTAT_Open;
	return FALSE;
}

void
MUIGUI_CloseSessionWindow ( struct Config * cfg )
{
	if ( SessionWindow )
	{
		set ( SessionWindow, MUIA_Window_Open, FALSE );
		DoMethod ( App, OM_REMMEMBER, SessionWindow );
		MUI_DisposeObject ( SessionWindow );
		SessionWindow	   = NULL;
		SessionText		   = NULL;
		SessionContents[0] = 0;
	}
	cfg->cfg_WinData[WIN_Session].Status = WINSTAT_Close;
}
