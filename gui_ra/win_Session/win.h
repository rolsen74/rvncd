
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --

enum
{
	GID_Root,
	GID_Window,

	GID_Session_IP,
	GID_Session_Pixels,
	GID_Session_Pxl_Avr,
	GID_Session_Pxl_Min,
	GID_Session_Pxl_Max,
	GID_Session_Load,
	GID_Session_Read,
	GID_Session_Send,
	GID_Session_Tiles,
	GID_Session_Connect,
	GID_Session_Duration,

	GID_Session_Encoding,
	GID_LAST = GID_Session_Encoding + SESSION_TILE_COUNT
};

// --

void VARARGS68K Session_SetTags ( struct Config * cfg, PTR object, ... );
#define mySetTags Session_SetTags

extern Object * Session_GUIObjects[GID_LAST];
#define GUIObjects Session_GUIObjects

// --
