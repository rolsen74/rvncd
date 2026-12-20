
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

#ifdef HAVE_APPLIB

// --

#include "rVNCd.h"

// --

U32						  AppID		   = 0;
U32						  AppBit	   = 0;
static struct MsgPort *	  AppPort	   = NULL;
struct Library *		  AppBase	   = NULL;
struct ApplicationIFace * IApplication = NULL;

// --

S32
App_Init ( struct Config * cfg, struct WBStartup * wbmsg )
{
	S32 retval;

	retval = FALSE;

	AppBase = OpenLibrary ( "application.library", 53 );
	if ( AppBase )
		IApplication = (PTR)GetInterface ( AppBase, "application", 2, NULL );

	if ( ! IApplication )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "Error opening application library (v53)" );
		goto bailout;
	}

	AppID = RegisterApplication ( "rVNCd", REGAPP_Description, "VNC server",
#ifdef GUI_RA
								  REGAPP_HasIconifyFeature, ! cfg->cfg_Program_DisableGUI,
#endif
								  REGAPP_WBStartup, (U32)wbmsg, REGAPP_LoadPrefs, FALSE, REGAPP_SavePrefs, FALSE, TAG_END );

	if ( ! AppID )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "Failed to register application" );
		goto bailout;
	}

	GetApplicationAttrs ( AppID, APPATTR_Port, &AppPort, TAG_END );

	if ( ! AppPort )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "Error failed to obtain App MsgPort" );
		goto bailout;
	}

	AppBit = 1UL << AppPort->mp_SigBit;

	retval = TRUE;

bailout:

	return ( retval );
}

// --

void
App_Free ( void )
{
	if ( AppID )
	{
		UnregisterApplication ( AppID, TAG_END );
		AppPort = NULL;
		AppBit	= 0;
		AppID	= 0;
	}

	if ( IApplication )
	{
		DropInterface ( (PTR)IApplication );
		IApplication = NULL;
	}

	if ( AppBase )
	{
		CloseLibrary ( AppBase );
		AppBase = NULL;
	}
}

// --

void
App_SetHidden ( S32 hidden )
{
	if ( AppID )
		SetApplicationAttrs ( AppID, APPATTR_Hidden, hidden, TAG_END );
}

#ifdef GUI_RA
static void
App_Show ( struct Config * cfg )
{
	if ( cfg->cfg_Program_DisableGUI )
		return;

	// Open the main window and restore any other windows hidden by App_Hide.
	cfg->cfg_WinData[WIN_Main].Status = WINSTAT_Open;
	for ( S32 window = WIN_LAST - 1; window >= 0; window-- )
	{
		if ( cfg->cfg_WinData[window].OpenWin && cfg->cfg_WinData[window].Status == WINSTAT_Open )
			cfg->cfg_WinData[window].OpenWin ( cfg );
	}

	if ( cfg->cfg_WinData[WIN_Main].WindowAdr )
	{
		struct Window * mainWindow = cfg->cfg_WinData[WIN_Main].WindowAdr;
		ScreenToFront ( mainWindow->WScreen );
		WindowToFront ( mainWindow );
		ActivateWindow ( mainWindow );
		App_SetHidden ( FALSE );
	}
}

static void
App_Hide ( struct Config * cfg )
{
	if ( cfg->cfg_Program_DisableGUI )
		return;

	for ( S32 window = 0; window < WIN_LAST; window++ )
	{
		if ( cfg->cfg_WinData[window].CloseWin && cfg->cfg_WinData[window].Status != WINSTAT_Close )
			cfg->cfg_WinData[window].CloseWin ( cfg );
	}
	App_SetHidden ( TRUE );
}
#endif

void
App_Handle ( struct Config * cfg UNUSED )
{
	struct ApplicationMsg * msg;

	while ( ( msg = (PTR)GetMsg ( AppPort ) ) )
	{
		switch ( msg->type )
		{
			case APPLIBMT_Quit:
			{
				Func_Quit ( cfg );
				break;
			}

			case APPLIBMT_ForceQuit:
			{
				Func_ForceQuit ( cfg );
				break;
			}

#ifdef GUI_RA
			case APPLIBMT_Hide:
				App_Hide ( cfg );
				break;
			case APPLIBMT_Unhide:
			case APPLIBMT_ToFront:
				App_Show ( cfg );
				break;
#endif

			default:
			{
				break;
			}
		}

		ReplyMsg ( (PTR)msg );
	}
}

// --

#endif // HAVE_APPLIB
