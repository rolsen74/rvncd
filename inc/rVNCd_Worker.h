
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2025 Rene W. Olsen < renewolsen @ gmail . com >
*/

#ifndef __VNC__RVNCD_H__
#error Include 'rVNCd.h' first
#endif

#ifndef __INC__RVNCD_WORKER_H__
#define __INC__RVNCD_WORKER_H__

// --

#define RVNCD_MAX_WORKERS	4

struct WorkerSlot
{
	struct Task *		ws_Task;
	struct Task *		ws_Parent;
	struct Config *		ws_Config;
	S32					ws_DoneBit;
	U32					ws_DoneMask;
	const U8 *			ws_StripBuf;
	S32					ws_StripStride;
	U32					ws_Row;
	U32					ws_StartTX;
	U32					ws_EndTX;
	U32					ws_DirtyCount;
};

// --

void	WorkerPool_Init(			struct Config *cfg );
void	WorkerPool_Free(			struct Config *cfg );
U32		WorkerPool_DiffTileRange(	struct Config *cfg, const U8 *strip_buf, S32 strip_stride, U32 row, U32 start_tx, U32 end_tx );
U32		WorkerPool_RunStripDiff(	struct Config *cfg, const U8 *strip_buf, S32 strip_stride, U32 row );

// --

#endif // __INC__RVNCD_WORKER_H__
