
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

#ifndef __VNC__RVNCD_H__
#error Include 'rVNCd.h' first
#endif

#ifndef __RVNCD_GFX_H__
#define __RVNCD_GFX_H__

// --

enum VNCPix		   myConvert_GFX54_2_VNC_Mode ( enum enPixelFormat gfx_mode );
enum enPixelFormat myConvert_VNC_2_GFX54_Mode ( enum VNCPix vnc_mode );
void			   myUpdate_Screen_Info ( struct Config * cfg, struct Screen * scr );
void			   myGet_Screen_Tile ( struct Config * cfg, struct Screen * scr, U32 tilenr, U8 * buf1, S32 size );
void			   myGet_Screen_Strip ( struct Config * cfg, struct Screen * scr, S32 sy, S32 w, S32 h, U8 * buf, S32 stride );

// --

#endif // __RVNCD_GFX_H__
