
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --

static U32
myDiffTileRange ( struct Config * cfg, const U8 * strip_buf, S32 strip_stride, U32 row, U32 start_tx, U32 end_tx )
{
	struct TileInfo * ti;
	U32				  tw		  = (U32)cfg->GfxRead_Screen_TileWidth;
	S32				  ts		  = cfg->GfxRead_Screen_TileSize;
	S32				  fmt_size	  = cfg->GfxRead_Encode_FormatSize;
	S32				  tile_stride = ts * fmt_size;
	S32				  tile_bytes  = ts * tile_stride;
	U32				  dirty_tiles = 0;
	U32				  tx;

	for ( tx = start_tx; tx < end_tx; tx++ )
	{
		U32		   tilenr	= row * tw + tx;
		U8 *	   dst_tile = &cfg->GfxRead_Screen_ChunkyBuffer[tile_bytes * tilenr];
		const U8 * src_tile = strip_buf + ( tx * tile_stride );
		U32		   row_bytes;
		U32		   dirty = 0;
		S32		   y;

		ti		  = &cfg->GfxRead_Screen_TileInfoBuffer[tilenr];
		row_bytes = (U32)( ti->W * fmt_size );

		for ( y = 0; y < ti->H; y++ )
		{
			U8 *	   dst = dst_tile + y * tile_stride;
			const U8 * src = src_tile + y * strip_stride;

			if ( memcmp ( dst, src, row_bytes ) )
			{
				memcpy ( dst, src, row_bytes );
				dirty = 1;
			}
		}

		if ( dirty )
		{
			cfg->GfxRead_Screen_TileArrayBuffer[tilenr] = 0x80;
			dirty_tiles++;
		}
		else
		{
			if ( cfg->GfxRead_Screen_TileArrayBuffer[tilenr] >= 0 )
			{
				cfg->GfxRead_Screen_TileArrayBuffer[tilenr]++;
			}
		}
	}

	return ( dirty_tiles );
}

// --

#ifdef _AOS4_

static void
myWorkerEntry ( void )
{
	struct WorkerSlot * ws	= (struct WorkerSlot *)FindTask ( NULL )->tc_UserData;
	S32					bit = AllocSignal ( -1 );

	if ( bit == -1 )
	{
		Signal ( ws->ws_Parent, ws->ws_DoneMask );
		return;
	}

	ws->ws_JobMask = 1UL << bit;
	Signal ( ws->ws_Parent, ws->ws_DoneMask );

	while ( TRUE )
	{
		Wait ( ws->ws_JobMask );

		if ( ws->ws_Stop )
		{
			break;
		}

		ws->ws_DirtyCount
			= myDiffTileRange ( ws->ws_Config, ws->ws_StripBuf, ws->ws_StripStride, ws->ws_Row, ws->ws_StartTX, ws->ws_EndTX );

		Signal ( ws->ws_Parent, ws->ws_DoneMask );
	}

	FreeSignal ( bit );
	Forbid ();
	Signal ( ws->ws_Parent, ws->ws_DoneMask );
}

#endif // _AOS4_

// --

void
WorkerPool_Init ( struct Config * cfg )
{
	cfg->WorkerPool_Count = 0;

#ifdef _AOS4_
	U32 num_cpus = 1;
	U32 target_workers;
	U32 i;
	S32 has_affinity;

	if ( ! cfg->cfg_Active_Settings.MulticoreEnabled )
	{
		return;
	}

	GetCPUInfoTags ( GCIT_NumberOfCPUs, &num_cpus, TAG_DONE );

	if ( num_cpus <= 1 )
	{
		return;
	}

	has_affinity = ( ( (struct Library *)SysBase )->lib_Version > 54 )
				   || ( ( (struct Library *)SysBase )->lib_Version == 54 && ( (struct Library *)SysBase )->lib_Revision >= 48 );

	target_workers = ( num_cpus > RVNCD_MAX_WORKERS ) ? RVNCD_MAX_WORKERS : num_cpus;

	for ( i = 0; i < target_workers; i++ )
	{
		struct WorkerSlot * ws = &cfg->WorkerPool_Slots[i];
		struct Process *	proc;
		S32					bit;

		memset ( ws, 0, sizeof ( struct WorkerSlot ) );

		bit = AllocSignal ( -1 );
		if ( bit == -1 )
		{
			break;
		}

		ws->ws_DoneBit	= bit;
		ws->ws_DoneMask = ( 1UL << bit );
		ws->ws_Parent	= FindTask ( NULL );
		ws->ws_Config	= cfg;

		proc = CreateNewProcTags ( NP_Name, "rVNCd : Worker", NP_Priority, PRI_STARTUP, NP_Entry, myWorkerEntry, NP_Child, TRUE,
								   NP_UserData, ws, TAG_END );

		if ( ! proc )
		{
			FreeSignal ( bit );
			ws->ws_DoneBit = -1;
			break;
		}

		Wait ( ws->ws_DoneMask );
		if ( ! ws->ws_JobMask )
		{
			FreeSignal ( bit );
			break;
		}

		ws->ws_Task = &proc->pr_Task;

		// ExecSG (exec.library V54.48+) defaults new tasks to core 0 unless
		// SetTaskAffinityTags assigns them across available cores.
		if ( has_affinity )
		{
			SetTaskAffinityTags ( (struct Task *)proc, STA_Core, STACORE_CLEAR, STA_Core, (U32)( i % num_cpus ), TAG_END );
		}

		cfg->WorkerPool_Count++;
	}

	if ( DoVerbose > 0 )
	{
		SHELLBUF_PRINTF2 ( "Multicore: %lu CPUs detected, %lu workers active\n", (unsigned long)num_cpus,
						   (unsigned long)cfg->WorkerPool_Count );
	}
#endif
}

// --

void
WorkerPool_Free ( struct Config * cfg )
{
#ifdef _AOS4_
	U32 i;

	for ( i = 0; i < cfg->WorkerPool_Count; i++ )
	{
		struct WorkerSlot * ws = &cfg->WorkerPool_Slots[i];

		ws->ws_Stop = TRUE;
		Signal ( ws->ws_Task, ws->ws_JobMask );
		Wait ( ws->ws_DoneMask );
		FreeSignal ( ws->ws_DoneBit );
	}
#endif

	cfg->WorkerPool_Count = 0;
}

// --

U32
WorkerPool_RunStripDiff ( struct Config * cfg, const U8 * strip_buf, S32 strip_stride, U32 row )
{
	U32 total_tx = (U32)cfg->GfxRead_Screen_TileWidth;
	U32 nworkers = cfg->WorkerPool_Count;

	if ( ( ! cfg->cfg_Active_Settings.MulticoreEnabled ) || ( nworkers <= 1 ) || ( total_tx < 4 ) )
	{
		return ( myDiffTileRange ( cfg, strip_buf, strip_stride, row, 0, total_tx ) );
	}

#ifdef _AOS4_
	U32 active	  = ( nworkers > total_tx ) ? total_tx : nworkers;
	U32 wait_mask = 0;
	U32 dirty	  = 0;
	U32 per		  = total_tx / active;
	U32 rem		  = total_tx % active;
	U32 cur		  = 0;
	U32 i;

	for ( i = 0; i < active; i++ )
	{
		struct WorkerSlot * ws	  = &cfg->WorkerPool_Slots[i];
		U32					count = per + ( ( i < rem ) ? 1 : 0 );

		ws->ws_StripBuf	   = strip_buf;
		ws->ws_StripStride = strip_stride;
		ws->ws_Row		   = row;
		ws->ws_StartTX	   = cur;
		ws->ws_EndTX	   = cur + count;
		ws->ws_DirtyCount  = 0;
		cur += count;

		wait_mask |= ws->ws_DoneMask;
		Signal ( ws->ws_Task, ws->ws_JobMask );
	}

	while ( wait_mask )
	{
		U32 got = Wait ( wait_mask );
		wait_mask &= ~got;
	}

	for ( i = 0; i < active; i++ )
	{
		dirty += cfg->WorkerPool_Slots[i].ws_DirtyCount;
	}

	return ( dirty );
#else
	return ( myDiffTileRange ( cfg, strip_buf, strip_stride, row, 0, total_tx ) );
#endif
}

// --
