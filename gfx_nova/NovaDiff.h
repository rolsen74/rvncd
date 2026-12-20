/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Warp3D Nova GPU-assisted screen diffing for rVNCd (AmigaOS 4)
*/

#ifndef __RVNCD_NOVA_DIFF_H__
#define __RVNCD_NOVA_DIFF_H__

struct Config;
struct Screen;

S32  NovaDiff_Validate( struct Config *cfg, STR errbuf, S32 errbuf_len );
S32  NovaDiff_Init( struct Config *cfg );
void NovaDiff_Free( struct Config *cfg );
S32  NovaDiff_SetScreen( struct Config *cfg, struct Screen *scr, S32 capW, S32 capH, S32 tileW, S32 tileH, S32 tileSize );
S32  NovaDiff_Step( struct Config *cfg, struct Screen *scr );

#endif /* __RVNCD_NOVA_DIFF_H__ */
