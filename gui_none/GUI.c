
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --

struct GUIFunctions ActiveGUI = { 0 };

// --

void
myGUI_AddKeyMessage ( struct Config * cfg UNUSED, struct CommandKey * msg UNUSED )
{
}

// --

void
myGUI_EncodingMessage ( struct Config * cfg UNUSED, struct CommandEncoding * msg UNUSED )
{
}

// --

void
myGUI_PxlFmtRefresh ( struct Config * cfg UNUSED )
{
}

// --
