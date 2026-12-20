
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --

S32
Config_Read_STR ( struct Config * cfg, const struct CFGNODE * Cmd, const STR grpname, STR mem, S32 line )
{
	S32 retval;
	S32 dofree;
	STR str;

	retval = FALSE;
	dofree = TRUE;

	str = Config_CopyString ( mem );

	if ( ! str )
	{
		SHELLBUF_PRINTF3 ( "Config: %s '%s' error copying string (Line %d)\n", grpname, Cmd->Name, line );
		goto bailout;
	}

	switch ( Cmd->ID )
	{
		case CFGID_Log_File:
		{
			if ( cfg->cfg_LogFilename )
			{
				mem_Free ( cfg->cfg_LogFilename );
			}

			cfg->cfg_LogFilename = str;
			dofree				 = FALSE;
			break;
		}

		case CFGID_Server_PointerFile:
		{
			if ( cfg->cfg_PointerFilename )
			{
				mem_Free ( cfg->cfg_PointerFilename );
			}

			cfg->cfg_PointerFilename = str;
			dofree					 = FALSE;
			break;
		}

		case CFGID_Server_ShareDir:
			if ( strlen ( str ) > MAX_FEATURE_PATH )
				goto bailout;
			strcpy ( cfg->cfg_Disk_Settings.ShareDir, str );
			break;
		case CFGID_Server_TLSCert:
			if ( strlen ( str ) > MAX_FEATURE_PATH )
				goto bailout;
			strcpy ( cfg->cfg_Disk_Settings.TLSCert, str );
			break;
		case CFGID_Server_TLSKey:
			if ( strlen ( str ) > MAX_FEATURE_PATH )
				goto bailout;
			strcpy ( cfg->cfg_Disk_Settings.TLSKey, str );
			break;

		case CFGID_Server_Name:
		{
			strncpy ( cfg->cfg_Disk_Settings.Name, str, MAX_SERVERNAME );
			cfg->cfg_Disk_Settings.Name[MAX_SERVERNAME] = 0;
			break;
		}

		case CFGID_Server_Password:
		{
			strncpy ( cfg->cfg_Disk_Settings.Password, str, MAX_SERVERPASSWORD );
			cfg->cfg_Disk_Settings.Password[MAX_SERVERPASSWORD] = 0;
			break;
		}

		case CFGID_Action_ProgramStart:
		{
			strncpy ( (char *)cfg->cfg_LoadActions[0], str, MAX_ACTIONBUFFER - 1 );
			cfg->cfg_LoadActions[0][MAX_ACTIONBUFFER - 1] = 0;
			break;
		}

		case CFGID_Action_ProgramStop:
		{
			strncpy ( (char *)cfg->cfg_LoadActions[1], str, MAX_ACTIONBUFFER - 1 );
			cfg->cfg_LoadActions[1][MAX_ACTIONBUFFER - 1] = 0;
			break;
		}

		case CFGID_Action_ServerStart:
		{
			strncpy ( (char *)cfg->cfg_LoadActions[2], str, MAX_ACTIONBUFFER - 1 );
			cfg->cfg_LoadActions[2][MAX_ACTIONBUFFER - 1] = 0;
			break;
		}

		case CFGID_Action_ServerStop:
		{
			strncpy ( (char *)cfg->cfg_LoadActions[3], str, MAX_ACTIONBUFFER - 1 );
			cfg->cfg_LoadActions[3][MAX_ACTIONBUFFER - 1] = 0;
			break;
		}

		case CFGID_Action_UserConnect:
		{
			strncpy ( (char *)cfg->cfg_LoadActions[4], str, MAX_ACTIONBUFFER - 1 );
			cfg->cfg_LoadActions[4][MAX_ACTIONBUFFER - 1] = 0;
			break;
		}

		case CFGID_Action_UserDisconnect:
		{
			strncpy ( (char *)cfg->cfg_LoadActions[5], str, MAX_ACTIONBUFFER - 1 );
			cfg->cfg_LoadActions[5][MAX_ACTIONBUFFER - 1] = 0;
			break;
		}

		default:
		{
			SHELLBUF_PRINTF2 ( "Unknown : STR : '%s' (%" PRId32 ")\n", Cmd->Name, Cmd->ID );
			goto bailout;
		}
	}

	if ( DoVerbose > 0 )
	{
		SHELLBUF_PRINTF3 ( " %s %s = '%s'\n", grpname, Cmd->Name, ( Cmd->ID == CFGID_Server_Password ) ? "<redacted>" : str );
	}

	if ( dofree )
	{
		mem_Free ( str );
	}

	retval = TRUE;

bailout:

	return ( retval );
}

// --
