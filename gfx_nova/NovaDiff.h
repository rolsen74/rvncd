/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Warp3D Nova GPU-assisted screen diffing for rVNCd (AmigaOS 4)
*/

#ifndef __RVNCD_NOVA_DIFF_H__
#define __RVNCD_NOVA_DIFF_H__

struct Config;

S32 NovaDiff_Init ( struct Config * cfg );
void NovaDiff_Free ( struct Config * cfg );
void NovaDiff_ScreenChanged ( void );
S32 NovaDiff_Step ( struct Config * cfg );

#endif
