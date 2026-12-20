
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

#ifndef __VNC__RVNCD_H__
#error Include 'rVNCd.h' first
#endif

#ifndef __INC__RVNCD_ZLIB_H__
#define __INC__RVNCD_ZLIB_H__

// --

#ifdef _AOS4_
#include <proto/z.h>
typedef uint32 ZLibSize;
#define ZLib_Available() ( IZ != NULL )
#else
#include <zlib.h>
typedef uLongf ZLibSize;
#define ZLib_Available() ( 1 )
#define DeflateInit		 deflateInit
#define Deflate			 deflate
#define DeflateEnd		 deflateEnd
#define InflateInit		 inflateInit
#define Inflate			 inflate
#define InflateEnd		 inflateEnd
#define Compress2		 compress2
#define CompressBound	 compressBound
#define CRC32			 crc32
#endif

// --

S32	 ZLib_Init ( struct Config * cfg );
void ZLib_Free ( struct Config * cfg );
void ZLib_Cleanup ( struct Config * cfg );
void ZLib_Setup ( struct Config * cfg );

// --

#endif // __INC__RVNCD_ZLIB_H__
