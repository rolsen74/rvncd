
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2025 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --

S32 Config_Read_VAL( struct Config *cfg, const struct CFGNODE *Cmd, const STR grpname, STR mem, S32 line )
{
S32 retval;
S32 val;

	retval = FALSE;

	val = atoi( mem );

	if (( val < Cmd->MinVal ) || ( val > Cmd->MaxVal ))
	{
		SHELLBUF_PRINTF4( "Config: %s '%s' Value %" PRId32 " out of range (Line %" PRId32 ")\n", grpname, Cmd->Name, val, line );
		goto bailout;
	}

	switch( Cmd->ID )
	{
		case CFGID_Server_Port:
		{
			cfg->cfg_Disk_Settings.Port = val;
			break;
		}

		case CFGID_Server_SendTileBuffer:
		{
			cfg->cfg_Disk_Settings.TileBufferKB = val;
			break;
		}

		case CFGID_Server_TileSize:
		{
			cfg->cfg_Disk_Settings.TileSize = val;
			break;
		}

		case CFGID_Server_SendWatchDog:
		{
			cfg->cfg_Disk_Settings.SendWatchDog = val;
			break;
		}

		case CFGID_Server_DelayFrequency:
		{
			cfg->GfxRead_DelayFrequency = val;
			break;
		}

		case CFGID_Verbose:
		{
			if ( ! DoVerboseLocked )
			{
				cfg->cfg_LoadVerbose = val;

				if ( DoVerbose > 0 )
				{
					SHELLBUF_PRINTF3( " %s %s = %" PRId32 "\n", grpname, Cmd->Name, val );
				}
			}	
			else
			{
				if ( DoVerbose > 0 )
				{
					SHELLBUF_PRINTF4( " %s %s = %" PRId32 " (Locked at %ld, skipping)\n", grpname, Cmd->Name, val, DoVerbose );
				}
			}
			break;
		}

		case CFGID_Program_DisableGUI:
		{
			cfg->cfg_Program_DisableGUI = val;
			break;
		}

		case CFGID_Program_DisableARexx:
		{
			cfg->cfg_Program_DisableARexx = val;
			break;
		}

		case CFGID_Program_DisableCxBroker:
		{
			cfg->cfg_Program_DisableCxBroker = val;
			break;
		}

		case CFGID_Program_WinMainStatus:
		{
			cfg->MainWinState = val;
			break;
		}

		case CFGID_Program_WinAboutStatus:
		{
			#ifdef WIN_About
			cfg->cfg_WinData[WIN_About].Status = val;
			#endif
			break;
		}

		case CFGID_Program_WinKeyStatus:
		{
			#ifdef WIN_KeyLogger
			cfg->cfg_WinData[WIN_KeyLogger].Status = val;
			#endif
			break;
		}

		case CFGID_Program_WinPixelStatus:
		{
			#ifdef WIN_PixelFormat
			cfg->cfg_WinData[WIN_PixelFormat].Status = val;
			#endif
			break;
		}

		case CFGID_Program_WinSessionStatus:
		{
			#ifdef WIN_Session
			cfg->cfg_WinData[WIN_Session].Status = val;
			#endif
			break;
		}

		case CFGID_Program_WinEncodingsStatus:
		{
			#ifdef WIN_Encodings
			cfg->cfg_WinData[WIN_Encodings].Status = val;
			#endif
			break;
		}

		// Server
		case CFGID_Server_EncRRE:
		{
			cfg->cfg_Disk_Settings.RRE = val;
			break;
		}

		case CFGID_Server_EncZLIB:
		{
			cfg->cfg_Disk_Settings.ZLib = val;
			break;
		}

		case CFGID_Server_SendBell:
		{
			cfg->cfg_Disk_Settings.SendBell = val;
			break;
		}

		case CFGID_Server_ShaderRegionDetect:
		{
			cfg->cfg_Disk_Settings.ShaderRegionDetect = val;
			break;
		}

		case CFGID_Server_FollowFrontScreen:
		{
			cfg->cfg_Disk_Settings.FollowFrontScreen = val;
			break;
		}

		case CFGID_Server_MulticoreEnabled:
		{
			cfg->cfg_Disk_Settings.MulticoreEnabled = val;
			break;
		}

		case CFGID_Server_AutoStart:
		{
			cfg->AutoStart = val;
			break;
		}

		case CFGID_Server_Protocol33:
		{
			cfg->cfg_Disk_Settings.Protocol33 = val;
			break;
		}

		case CFGID_Server_Protocol37:
		{
			cfg->cfg_Disk_Settings.Protocol37 = val;
			break;
		}

		case CFGID_Server_RequireTLS:
			cfg->cfg_Disk_Settings.RequireTLS = val;
			break;
		case CFGID_Server_AudioSend:
			cfg->cfg_Disk_Settings.AudioSend = val;
			break;
		case CFGID_Server_AudioReceive:
			cfg->cfg_Disk_Settings.AudioReceive = val;
			break;
		case CFGID_Server_AllowReboot:
			cfg->cfg_Disk_Settings.AllowReboot = val;
			break;
		case CFGID_Server_CopyRect:
			cfg->cfg_Disk_Settings.CopyRect = val;
			break;
		case CFGID_Server_Hextile:
			cfg->cfg_Disk_Settings.Hextile = val;
			break;
		case CFGID_Server_TRLE:
			cfg->cfg_Disk_Settings.TRLE = val;
			break;
		case CFGID_Server_ZRLE:
			cfg->cfg_Disk_Settings.ZRLE = val;
			break;
		case CFGID_Server_Tight:
			cfg->cfg_Disk_Settings.Tight = val;
			break;
		case CFGID_Server_TightJPEG:
			cfg->cfg_Disk_Settings.TightJPEG = val;
			break;
		case CFGID_Server_DesktopSize:
			cfg->cfg_Disk_Settings.DesktopSize = val;
			break;
		case CFGID_Server_LastRect:
			cfg->cfg_Disk_Settings.LastRect = val;
			break;

		case CFGID_Server_Protocol38:
		{
			cfg->cfg_Disk_Settings.Protocol38 = val;
			break;
		}

		case CFGID_Server_ScanMethod:
		{
			cfg->cfg_Disk_Settings.TileScanMethod = val;
			break;
		}

		case CFGID_Server_PointerType:
		{
			cfg->cfg_Disk_Settings.PointerType = val;
			break;
		}

		case CFGID_Server_SendClipboard:
		{
			cfg->cfg_Disk_Settings.SendClipboard = val;
			break;
		}

		case CFGID_Server_ReadClipboard:
		{
			cfg->cfg_Disk_Settings.ReadClipboard = val;
			break;
		}

		case CFGID_Server_EncRichCursor:
		{
			cfg->cfg_Disk_Settings.RichCursor = val;
			break;
		}

		case CFGID_Server_DisableBlanker:
		{
			cfg->cfg_Disk_Settings.DisableBlanker = val;
			break;
		}

		// Log
		case CFGID_Log_Enable:
		{
			cfg->cfg_LogEnable = val;
			break;
		}

		case CFGID_Log_Infos:
		{
			cfg->cfg_ProgramLogInfos = val;
			break;
		}

		case CFGID_Log_Errors:
		{
			cfg->cfg_ProgramLogErrors = val;
			break;
		}

		case CFGID_Log_Warnings:
		{
			cfg->cfg_ProgramLogWarnings = val;
			break;
		}

		case CFGID_Log_ProgramStart:
		{
			cfg->cfg_LogProgramStart = val;
			break;
		}

		case CFGID_Log_ProgramStop:
		{
			cfg->cfg_LogProgramStop = val;
			break;
		}

		case CFGID_Log_ServerStart:
		{
			cfg->cfg_LogServerStart = val;
			break;
		}

		case CFGID_Log_ServerStop:
		{
			cfg->cfg_LogServerStop = val;
			break;
		}

		case CFGID_Log_UserConnect:
		{
			cfg->cfg_LogUserConnect = val;
			break;
		}

		case CFGID_Log_UserDisconnect:
		{
			cfg->cfg_LogUserDisconnect = val;
			break;
		}

		// Actions
		case CFGID_Action_ProgramStopEnable:
		{
			cfg->cfg_ActionsProgramStopEnable = val;
			break;
		}

		case CFGID_Action_ProgramStartEnable:
		{
			cfg->cfg_ActionsProgramStartEnable = val;
			break;
		}

		case CFGID_Action_ServerStartEnable:
		{
			cfg->cfg_ActionsServerStartEnable = val;
			break;
		}

		case CFGID_Action_ServerStopEnable:
		{
			cfg->cfg_ActionsServerStopEnable = val;
			break;
		}

		case CFGID_Action_UserConnectEnable:
		{
			cfg->cfg_ActionsUserConnectEnable = val;
			break;
		}

		case CFGID_Action_UserDisconnectEnable:
		{
			cfg->cfg_ActionsUserDisconnectEnable = val;
			break;
		}

		default:
		{
			SHELLBUF_PRINTF2( "Unknown : VAL : '%s' (%" PRId32 ")\n", Cmd->Name, Cmd->ID );
			goto bailout;
		}
	}

	if (( Cmd->ID != CFGID_Verbose ) && ( DoVerbose > 0 ))
	{
		SHELLBUF_PRINTF3( " %s %s = %" PRId32 "\n", grpname, Cmd->Name, val );
	}

	retval = TRUE;

bailout:

	return( retval );
}
					
// --
