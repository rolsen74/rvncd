
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

#ifndef __VNC__RVNCD_H__
#error Include 'rVNCd.h' first
#endif

#ifndef __INC__VNC_SERVER_H__
#define __INC__VNC_SERVER_H__

// --

S32	 myStart_Server ( struct Config * cfg );
void myStop_Server ( struct Config * cfg );

// --

#endif // __INC__VNC_SERVER_H__
