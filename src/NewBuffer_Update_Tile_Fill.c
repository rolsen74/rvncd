
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --

static S32
CopyPreviousTile ( struct Config * cfg, const struct TileInfo * tile )
{
	U16 rect[8];

	// Only copy from an earlier update, using exactly the pixels sent to the client.
	if ( ( cfg->NetSend_CopyLength != cfg->NetSend_EncBufferUsed ) || ( cfg->NetSend_CopyFrame == cfg->NetSend_Frame )
		 || ( tile->W != cfg->NetSend_CopyW ) || ( tile->H != cfg->NetSend_CopyH )
		 || ( ( tile->X == cfg->NetSend_CopyX ) && ( tile->Y == cfg->NetSend_CopyY ) )
		 || ( memcmp ( cfg->NetSend_CopyPixels, cfg->NetSend_EncBuffer, cfg->NetSend_CopyLength ) ) )
	{
		return ( 0 );
	}

	rect[0] = tile->X;
	rect[1] = tile->Y;
	rect[2] = tile->W;
	rect[3] = tile->H;
	rect[4] = 0;
	rect[5] = 1;
	rect[6] = cfg->NetSend_CopyX;
	rect[7] = cfg->NetSend_CopyY;
	memcpy ( cfg->NetSend_SendBuffer, rect, sizeof ( rect ) );
	cfg->SessionStatus.si_Pixels_Send += tile->W * tile->H;
	cfg->SessionStatus.si_Tiles_Total++;
	cfg->SessionStatus.si_Tiles[ENCODE_CopyRect]++;
	return ( sizeof ( rect ) );
}

static void
RememberTile ( struct Config * cfg, const struct TileInfo * tile )
{
	if ( ! cfg->NetSend_CopyPixels )
	{
		cfg->NetSend_CopyPixels = mem_Alloc ( cfg->NetSend_EncBufferSize );
		if ( ! cfg->NetSend_CopyPixels )
		{
			return;
		}
	}

	memcpy ( cfg->NetSend_CopyPixels, cfg->NetSend_EncBuffer, cfg->NetSend_EncBufferUsed );
	cfg->NetSend_CopyLength = cfg->NetSend_EncBufferUsed;
	cfg->NetSend_CopyX		= tile->X;
	cfg->NetSend_CopyY		= tile->Y;
	cfg->NetSend_CopyW		= tile->W;
	cfg->NetSend_CopyH		= tile->H;
	cfg->NetSend_CopyFrame	= cfg->NetSend_Frame;
}

S32
NewBuffer_Update_Tile_Fill ( struct Config * cfg, struct UpdateNode * un, U32 tilenr, S32 hardcursor )
{
	enum VNCEncoding		t;
	const struct TileInfo * tile;
	S32						wholeTile;
	S32						datalen;
	S32						cnt;

	/*
	** Handle 1 Tile
	**
	** Return : -1 for Error, or the number of bytes to send
	**
	** Tile size   : max 256x256x4 bytes
	** Fill Buffer : NetSend_SendBuffer with data
	** Buffer size : 1 tile + 4096 + (4095 rounding) bytes
	*/

	// --
	// Get Tile Buffer (in correct Pixel format)

	ObtainSemaphore ( &cfg->GfxRead_Screen_Sema );

	datalen = cfg->GfxRead_Encode_RenderTile ( cfg, cfg->NetSend_EncBuffer, tilenr );

	ReleaseSemaphore ( &cfg->GfxRead_Screen_Sema );

	if ( datalen <= 0 )
	{
		SHELLBUF_PRINTF ( "myNewFill: GfxRead_Encode_RenderTile error\n" );
		goto bailout;
	}

	cfg->NetSend_EncBufferUsed = datalen;

	// --

	if ( ! hardcursor )
	{
		// Draw Soft Cursor on top of Tile, if we overlap
		NewBuffer_Cursor_Soft ( cfg, cfg->NetSend_EncBuffer, tilenr );
	}

	// --

	tile	  = &cfg->GfxRead_Screen_TileInfoBuffer[tilenr];
	wholeTile = ( un->un_Data.update.urm_XPos <= tile->X ) && ( un->un_Data.update.urm_YPos <= tile->Y )
				&& ( un->un_Data.update.urm_XPos + un->un_Data.update.urm_Width >= tile->X + tile->W )
				&& ( un->un_Data.update.urm_YPos + un->un_Data.update.urm_Height >= tile->Y + tile->H );

	if ( cfg->NetSend_Encodings1[ENCODE_CopyRect] && wholeTile && un->un_Data.update.urm_Incremental )
	{
		datalen = CopyPreviousTile ( cfg, tile );
		if ( datalen )
		{
			RememberTile ( cfg, tile );
			goto bailout;
		}
	}

	// An update to part of a previously remembered tile invalidates it.
	cfg->NetSend_CopyLength = 0;
	datalen					= -1;

	for ( cnt = 0; cnt < ENCODE_LAST; cnt++ )
	{
		// We will loop untell datalen is positive..
		// as Raw is always enabled, this
		// should never fail.. (if done right)
		//
		// if an encoding fails, it should return
		// negative and we just try the next one
		//

		if ( ! cfg->NetSend_Encodings2[cnt].Enabled )
		{
			continue;
		}

		t = cfg->NetSend_Encodings2[cnt].Type;

		switch ( t )
		{
			case ENCODE_Raw:
			{
				datalen = myEnc_Raw ( cfg, un, tilenr );

				if ( datalen <= 0 )
				{
					// if this fail.. we are done
					goto bailout;
				}
				break;
			}

			case ENCODE_RRE:
			case ENCODE_CoRRE:
			{
				if ( cfg->cfg_Active_Settings.RRE )
				{
					datalen = myEnc_RRE ( cfg, un, tilenr, t );
				}
				break;
			}

			case ENCODE_Hextile:
			case ENCODE_TRLE:
			case ENCODE_ZRLE:
			case ENCODE_Tight:
			case ENCODE_TightPNG:
			{
				datalen = myEnc_Tiled ( cfg, un, tilenr, t );
				if ( datalen == -2 )
				{
					goto bailout;
				}
				break;
			}

#ifdef HAVE_ZLIB
			case ENCODE_ZLib:
			{
				if ( cfg->cfg_Active_Settings.ZLib )
				{
					datalen = myEnc_ZLib ( cfg, un, tilenr );
					if ( datalen == -2 )
					{
						goto bailout;
					}
				}
				break;
			}
#endif // HAVE_ZLIB

			default:
			{
				SHELLBUF_PRINTF1 ( "Unknown Encoding : (%ld) :\n", t );
				break;
			}
		}

		if ( datalen > 0 )
		{
			// Done
			break;
		}
	}

	if ( datalen < 0 )
	{
		// One last try
		datalen = myEnc_Raw ( cfg, un, tilenr );
	}
	if ( ( datalen > 0 ) && ( wholeTile ) && ( cfg->NetSend_Encodings1[ENCODE_CopyRect] ) )
	{
		const U8 * wire = cfg->NetSend_SendBuffer;
		if ( ( wire[11] != 7 ) || ( ( wire[12] >> 4 ) != 9 ) )
		{
			RememberTile ( cfg, tile );
		}
	}

bailout:

#ifdef DEBUG
	if ( datalen <= 0 )
	{
		SHELLBUF_PRINTF ( "myNewFill: error datalen %ld\n", datalen );
	}
#endif

	return ( datalen );
}

// --
