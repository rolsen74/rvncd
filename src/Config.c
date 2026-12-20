
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2025 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --

const STR ConfigHeaderStr = "[RVNC SERVER CONFIG]\n";

// --

static const struct CFGNODE myIP2[] =
{
	CFG_IP(  "Allow",				CFGID_IP_Allow ),
	CFG_IP(  "Block",				CFGID_IP_Block ),
	CFG_END(),
};

static const struct CFGNODE myProgram2[] =
{
	CFG_VAL( "Verbose",				CFGID_Verbose, 0, 3 ),
	// --
	CFG_VAL( "DisableGUI",			CFGID_Program_DisableGUI, 0, 1 ),
	CFG_VAL( "DisableARexx",		CFGID_Program_DisableARexx, 0, 1 ),
	CFG_VAL( "DisableCxBroker",		CFGID_Program_DisableCxBroker, 0, 1 ),
	CFG_VAL( "WinMainStatus",		CFGID_Program_WinMainStatus, 0, WINSTAT_LAST - 1 ),
	CFG_VAL( "WinAboutStatus",		CFGID_Program_WinAboutStatus, 0, WINSTAT_LAST - 1 ),
	CFG_VAL( "WinKeyStatus",		CFGID_Program_WinKeyStatus, 0, WINSTAT_LAST - 1 ),
	CFG_VAL( "WinPixelStatus",		CFGID_Program_WinPixelStatus, 0, WINSTAT_LAST - 1 ),
	CFG_VAL( "WinSessionStatus",	CFGID_Program_WinSessionStatus, 0, WINSTAT_LAST - 1 ),
	CFG_VAL( "WinEncodingsStatus",	CFGID_Program_WinEncodingsStatus, 0, WINSTAT_LAST - 1 ),
	CFG_END(),
};

static const struct CFGNODE myServer2[] =
{
	CFG_VAL( "AutoStart",			CFGID_Server_AutoStart, 0, 1 ),
	CFG_VAL( "Port",				CFGID_Server_Port, 0, 65535 ),
	CFG_STR( "Name",				CFGID_Server_Name, MAX_SERVERNAME ),
	CFG_STR( "Password",			CFGID_Server_Password, MAX_SERVERPASSWORD ),

	CFG_VAL( "EncRRE",				CFGID_Server_EncRRE, 0, 1 ),
	CFG_VAL( "EncZLIB",				CFGID_Server_EncZLIB, 0, 1 ),
	CFG_VAL( "EncRichCursor",		CFGID_Server_EncRichCursor, 0, 1 ),

	CFG_VAL( "Protocol33",			CFGID_Server_Protocol33, 0, 1 ),
	CFG_VAL( "Protocol37",			CFGID_Server_Protocol37, 0, 1 ),
	CFG_VAL( "Protocol38",			CFGID_Server_Protocol38, 0, 1 ),

	CFG_VAL( "SendBell",			CFGID_Server_SendBell, 0, 1 ),
	CFG_VAL( "ShaderRegionDetect",	CFGID_Server_ShaderRegionDetect, 0, 1 ),
	CFG_VAL( "FollowFrontScreen",	CFGID_Server_FollowFrontScreen, 0, 1 ),
	CFG_VAL( "MulticoreEnabled",	CFGID_Server_MulticoreEnabled, 0, 1 ),
	CFG_VAL( "SendWatchDog",		CFGID_Server_SendWatchDog, 0, 1000 ),
	CFG_VAL( "SendTileBuffer",		CFGID_Server_SendTileBuffer, 0, 1024 ),

	CFG_VAL( "DisableBlanker",		CFGID_Server_DisableBlanker, 0, 1 ),

	CFG_VAL( "SendClipboard",		CFGID_Server_SendClipboard, 0, 1 ),
	CFG_VAL( "ReadClipboard",		CFGID_Server_ReadClipboard, 0, 1 ),

	CFG_VAL( "PointerType",			CFGID_Server_PointerType, 0, 1 ),
	CFG_STR( "PointerFile",			CFGID_Server_PointerFile, 0 ),

	CFG_VAL( "TileSize",			CFGID_Server_TileSize, 16, 256 ),
	CFG_VAL( "ScanMethod",			CFGID_Server_ScanMethod, 0, SCANMethod_Last ),
	CFG_VAL( "RequireTLS", CFGID_Server_RequireTLS, 0, 1 ),
	CFG_VAL( "AudioSend", CFGID_Server_AudioSend, 0, 1 ),
	CFG_VAL( "AudioReceive", CFGID_Server_AudioReceive, 0, 1 ),
	CFG_VAL( "AllowReboot", CFGID_Server_AllowReboot, 0, 1 ),
	CFG_VAL( "CopyRect", CFGID_Server_CopyRect, 0, 1 ),
	CFG_VAL( "Hextile", CFGID_Server_Hextile, 0, 1 ),
	CFG_VAL( "TRLE", CFGID_Server_TRLE, 0, 1 ),
	CFG_VAL( "ZRLE", CFGID_Server_ZRLE, 0, 1 ),
	CFG_VAL( "Tight", CFGID_Server_Tight, 0, 1 ),
	CFG_VAL( "TightJPEG", CFGID_Server_TightJPEG, 0, 1 ),
	CFG_VAL( "DesktopSize", CFGID_Server_DesktopSize, 0, 1 ),
	CFG_VAL( "LastRect", CFGID_Server_LastRect, 0, 1 ),
	CFG_STR( "ShareDir", CFGID_Server_ShareDir, MAX_FEATURE_PATH ),
	CFG_STR( "TLSCert", CFGID_Server_TLSCert, MAX_FEATURE_PATH ),
	CFG_STR( "TLSKey", CFGID_Server_TLSKey, MAX_FEATURE_PATH ),
	CFG_VAL( "DelayFrequency",		CFGID_Server_DelayFrequency, 0, 500 ),

	CFG_END(),
};

static const struct CFGNODE myLog2[] =
{
	CFG_VAL( "Enable",				CFGID_Log_Enable, 0, 1 ),
	CFG_STR( "LogFile",				CFGID_Log_File, 0 ),
	
	CFG_VAL( "Infos",				CFGID_Log_Infos, 0, 1 ),
	CFG_VAL( "Errors",				CFGID_Log_Errors, 0, 1 ),
	CFG_VAL( "Warnings",			CFGID_Log_Warnings, 0, 1 ),
	
	CFG_VAL( "ProgramStart",		CFGID_Log_ProgramStart, 0, 1 ),
	CFG_VAL( "ProgramStop",			CFGID_Log_ProgramStop, 0, 1 ),
	
	CFG_VAL( "ServerStart",			CFGID_Log_ServerStart, 0, 1 ),
	CFG_VAL( "ServerStop",			CFGID_Log_ServerStop, 0, 1 ),
	
	CFG_VAL( "UserConnect",			CFGID_Log_UserConnect, 0, 1 ),
	CFG_VAL( "UserDisconnect",		CFGID_Log_UserDisconnect, 0, 1 ),

	CFG_END(),
};

static const struct CFGNODE myActions2[] =
{
	CFG_VAL( "ProgramStartEnable",		CFGID_Action_ProgramStartEnable, 0, 1 ),
	CFG_STR( "ProgramStartBuffer",		CFGID_Action_ProgramStart, MAX_ACTIONBUFFER ),

	CFG_VAL( "ProgramStopEnable",		CFGID_Action_ProgramStopEnable, 0, 1 ),
	CFG_STR( "ProgramStopBuffer",		CFGID_Action_ProgramStop, MAX_ACTIONBUFFER ),

	CFG_VAL( "ServerStartEnable",		CFGID_Action_ServerStartEnable, 0, 1 ),
	CFG_STR( "ServerStartBuffer",		CFGID_Action_ServerStart, MAX_ACTIONBUFFER ),

	CFG_VAL( "ServerStopEnable",		CFGID_Action_ServerStopEnable, 0, 1 ),
	CFG_STR( "ServerStopBuffer",		CFGID_Action_ServerStop, MAX_ACTIONBUFFER ),

	CFG_VAL( "UserConnectEnable",		CFGID_Action_UserConnectEnable, 0, 1 ),
	CFG_STR( "UserConnectBuffer",		CFGID_Action_UserConnect, MAX_ACTIONBUFFER ),

	CFG_VAL( "UserDisconnectEnable",	CFGID_Action_UserDisconnectEnable, 0, 1 ),
	CFG_STR( "UserDisconnectBuffer",	CFGID_Action_UserDisconnect, MAX_ACTIONBUFFER ),
	CFG_END(),
};

const struct GPRNODE ConfigGroups2[] =
{
	GPR_STR( "[PROGRAM]",	myProgram2 ),
	// --
	GPR_STR( "[SERVER]",	myServer2 ),
	GPR_STR( "[LOG]",		myLog2 ),
	GPR_STR( "[ACTIONS]",	myActions2 ),
	GPR_STR( "[IP]",		myIP2 ),
	GPR_END()
};

// --

void Config_Reset( struct Config *cfg )
{
PTR node;

	if (( ! cfg ) || ( cfg->cfg_StructID != ID_CFG ))
	{
		goto bailout;
	}

	ObtainSemaphore( & cfg->IPSema );
	while(( node = List_RemHead( & cfg->IPList )))
	{
		mem_Free( node );
	}
	ReleaseSemaphore( & cfg->IPSema );

	if ( cfg->cfg_LogFilename )
	{
		mem_Free( cfg->cfg_LogFilename );
		cfg->cfg_LogFilename = NULL;
	}

	if ( cfg->cfg_PointerFilename )
	{
		mem_Free( cfg->cfg_PointerFilename );
		cfg->cfg_PointerFilename = NULL;
	}

	// cfg_PointerFilename2 may be in use

	// --

	cfg->cfg_LogInit = 1;
	cfg->cfg_LogEnable = 1;
	cfg->cfg_LogFilename = mem_Strdup( "Logdata" );
	cfg->cfg_LogFileLimit = 1024 * 1024;
	cfg->cfg_LogProgramStart = 0;
	cfg->cfg_LogProgramStop = 0;
	cfg->cfg_LogServerStart = 1;
	cfg->cfg_LogServerStop = 1;
	cfg->cfg_LogUserConnect = 1;
	cfg->cfg_LogUserDisconnect = 1;

	cfg->cfg_ProgramLogInfos = 1;
	cfg->cfg_ProgramLogErrors = 1;
	cfg->cfg_ProgramLogWarnings = 1;

	cfg->cfg_ActionsProgramStartEnable = 0;
	cfg->cfg_ActionsProgramStopEnable = 0;
	cfg->cfg_ActionsServerStartEnable = 0;
	cfg->cfg_ActionsServerStopEnable = 0;
	cfg->cfg_ActionsUserConnectEnable = 0;
	cfg->cfg_ActionsUserDisconnectEnable = 0;

	cfg->GfxRead_DelayFrequency = 150;

	// --
	cfg->AutoStart = FALSE;
	cfg->cfg_Disk_Settings.Port = 5900;
	cfg->cfg_Disk_Settings.RRE = TRUE;
	cfg->cfg_Disk_Settings.ZLib = TRUE;
	cfg->cfg_Disk_Settings.TileSize = 64;	// Default 64x64px tile size
	cfg->cfg_Disk_Settings.TileScanMethod = SCANMethod_Linear;
	cfg->cfg_Disk_Settings.TileBufferKB = 64;
	cfg->cfg_Disk_Settings.RichCursor = TRUE;
	cfg->cfg_Disk_Settings.SendClipboard = TRUE;
	cfg->cfg_Disk_Settings.ReadClipboard = TRUE;
	cfg->cfg_Disk_Settings.DisableBlanker = TRUE;
	cfg->cfg_Disk_Settings.ShaderRegionDetect = FALSE;
	cfg->cfg_Disk_Settings.FollowFrontScreen = TRUE;
	cfg->cfg_Disk_Settings.MulticoreEnabled = TRUE;
	sprintf( cfg->cfg_Disk_Settings.Name, "Amiga VNC Server" );
	cfg->cfg_Disk_Settings.Password[0] = 0;
	cfg->cfg_Disk_Settings.ScreenViewMode = VIEWMODE_Page;
	cfg->cfg_Disk_Settings.Protocol33 = TRUE;
	cfg->cfg_Disk_Settings.Protocol37 = TRUE;
	cfg->cfg_Disk_Settings.Protocol38 = TRUE;
	cfg->cfg_Disk_Settings.RequireTLS = FALSE;
	cfg->cfg_Disk_Settings.AudioSend = FALSE;
	cfg->cfg_Disk_Settings.AudioReceive = FALSE;
	cfg->cfg_Disk_Settings.AllowReboot = FALSE;
	cfg->cfg_Disk_Settings.CopyRect = TRUE;
	cfg->cfg_Disk_Settings.Hextile = TRUE;
	cfg->cfg_Disk_Settings.TRLE = TRUE;
	cfg->cfg_Disk_Settings.ZRLE = TRUE;
	cfg->cfg_Disk_Settings.Tight = TRUE;
	cfg->cfg_Disk_Settings.TightJPEG = TRUE;
	cfg->cfg_Disk_Settings.DesktopSize = TRUE;
	cfg->cfg_Disk_Settings.LastRect = TRUE;
	memset(cfg->cfg_Disk_Settings.ShareDir, 0, sizeof(cfg->cfg_Disk_Settings.ShareDir));
	memset(cfg->cfg_Disk_Settings.TLSCert, 0, sizeof(cfg->cfg_Disk_Settings.TLSCert));
	memset(cfg->cfg_Disk_Settings.TLSKey, 0, sizeof(cfg->cfg_Disk_Settings.TLSKey));


	// --

	if ( ActiveGUI.Set_Default_Config )
	{
		ActiveGUI.Set_Default_Config( cfg );
	}

	// --

bailout:

	return;
}

// --

struct Config *Config_Init( void )
{
struct Config *cfg;

	cfg = mem_AllocClr( sizeof( struct Config ));

	if ( ! cfg )
	{
		goto bailout;
	}

	cfg->cfg_StructID = ID_CFG;

	InitSemaphore( & cfg->GfxRead_Screen_Sema );
	InitSemaphore( & cfg->cfg_LogPrintFSema );
	InitSemaphore( & cfg->Server_UpdateSema );
	InitSemaphore( & cfg->IPSema );

	List_Init( & cfg->Server_UpdateList );
	List_Init( & cfg->Server_UpdateFree );
	List_Init( & cfg->IPList );

	Config_Reset( cfg );

bailout:

	return( cfg );
}

// --

void Config_Free( struct Config *cfg )
{
PTR node;

	if (( ! cfg ) || ( cfg->cfg_StructID != ID_CFG ))
	{
		goto bailout;
	}

	cfg->cfg_StructID = 0;

	ObtainSemaphore( & cfg->IPSema );
	while(( node = List_RemHead( & cfg->IPList )))
	{
		mem_Free( node );
	}
	ReleaseSemaphore( & cfg->IPSema );

	if (cfg->cfg_Config_Filename)
		mem_Free(cfg->cfg_Config_Filename);

	if ( cfg->cfg_Startup_Config_Filename )
	{
		mem_Free( cfg->cfg_Startup_Config_Filename );
	}

	if ( cfg->cfg_LogFilename )
	{
		mem_Free( cfg->cfg_LogFilename );
	}

	if ( cfg->cfg_PointerFilename )
	{
		mem_Free( cfg->cfg_PointerFilename );
	}

	if ( cfg->cfg_PointerFilename2 )
	{
		mem_Free( cfg->cfg_PointerFilename2 );
	}

	mem_Free( cfg );

bailout:

	return;
}

// --

S32 Config_Parse( struct Config *cfg, S32 argc, STR *argv )
{
S32 error;

	error = TRUE;

	if (( ! cfg ) || ( cfg->cfg_StructID != ID_CFG ))
	{
		goto bailout;
	}

	// Parse early user arguments
	if ( Config_ParseArgs( cfg, argc, argv, TRUE ))
	{
		goto bailout;
	}

	// Load and Parse Config file
	if ( Config_Read( cfg, cfg->cfg_Startup_Config_Filename, cfg->cfg_Startup_Config_Filename != NULL ))
	{
		goto bailout;
	}

	// Parse user arguments and overwrite Settings
	if ( Config_ParseArgs( cfg, argc, argv, FALSE ))
	{
		goto bailout;
	}

	error = FALSE;

bailout:

	return( error );
}

// --

STR Config_CopyString(STR buffer)
{
	STR start = buffer;
	STR end;
	STR result;
	S32 quote = 0;
	while (*start == ' ' || *start == '\t')
		++start;
	if (*start == '"' || *start == '\'')
		quote = *start++;
	end = start;
	while (*end && *end != '\n' && *end != '\r')
	{
		if (quote && *end == quote)
		{
			if (end[1] != quote)
				break;
			++end;
		}
		else if (!quote && (*end == ' ' || *end == '\t'))
			break;
		++end;
	}
	if (quote && *end != quote)
	{
		SHELLBUF_PRINTF("Missing string terminator\n");
		return NULL;
	}
	result = mem_AllocClr(end - start + 1);
	if (result)
	{
		STR out = result;
		while (start < end)
		{
			if (quote && *start == quote)
				++start;
			*out++ = *start++;
		}
	}
	return result;
}

// --

S32 Config_FeatureFlag(const char *variable, S32 configured)
{
	char value[8];
	if (GetVar((STR)variable, value, sizeof(value), 0) == 1)
	{
		if (value[0] == '1')
			return TRUE;
		if (value[0] == '0')
			return FALSE;
	}
	return configured;
}

S32 Config_FeaturePath(const char *variable, const char *configured, char *path)
{
	/* One spare byte distinguishes a full-length value from a truncated one. */
	char value[MAX_FEATURE_PATH + 2];
	S32 length = GetVar((STR)variable, value, sizeof(value), 0);
	if (length < 0)
	{
		strcpy(path, configured);
		return configured[0] != 0;
	}
	if (!length || length > MAX_FEATURE_PATH)
	{
		path[0] = 0;
		return TRUE;
	}
	memcpy(path, value, length);
	path[length] = 0;
	return TRUE;
}

S32 Config_TLSRequired(const struct Settings *settings)
{
	char path[MAX_FEATURE_PATH + 1];
	return settings->RequireTLS ||
		Config_FeaturePath("RVNCD_TLS_CERT", "", path) ||
		Config_FeaturePath("RVNCD_TLS_KEY", "", path);
}
