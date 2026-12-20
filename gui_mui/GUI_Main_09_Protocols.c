
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --

Object *
GUI_Main_09_Protocol_Page ( struct Config * cfg UNUSED )
{
	Object * o;

	o = MUI_NewObject( MUIC_Group,

		MUIA_Group_Child,		MUI_NewObject( MUIC_Rectangle,
		End,

		MUIA_Group_Child,	MUI_NewObject(MUIC_Text,
			MUIA_Text_Contents, "Protocol settings are read from rVNCd.config.",
		End,

		MUIA_Group_Child,		MUI_NewObject( MUIC_Rectangle,
		End,
	End;

	return( o );
}

// --
