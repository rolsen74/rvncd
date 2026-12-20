
/*
 * Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
 *
 * This software is released under the GNU General Public License, version 3.
 * For the full text of the license, please visit:
 * https://www.gnu.org/licenses/gpl-3.0.html
 *
 * You can also find a copy of the license in the LICENSE file included with this software.
 */

// --

#include "rVNCd.h"
#ifdef _AOS4_
#include "RFB_Media.h"
#endif

// --

static S32
myRead_Unknown ( struct Config * cfg )
{
	S32 error;
	S32 rc;

	error = TRUE;

	rc = Func_NetRead ( cfg, cfg->NetRead_ReadBuffer, cfg->NetRead_ReadBufferSize, 0 );

	if ( rc <= 0 )
	{
		goto bailout;
	}

	Log_PrintF ( cfg, LOGTYPE_Info, "Skipping packet data (%ld)", rc );

	error = FALSE;

bailout:

	return ( error );
}

// --

S32
VNC_HandleCmds_37 ( struct Config * cfg )
{
	U8	type;
	S32 error;
	S32 stat;
	S32 rc;

	// --

	error = TRUE;

	rc = Func_NetRead ( cfg, &type, 1, MSG_WAITALL | MSG_PEEK );

	if ( rc <= 0 )
	{
		goto bailout;
	}

	// --

	switch ( type )
	{
			// Client -> Server Commands
			// v3.7 Protocol

		case 0: // Set Pixel Format
		{
			if ( DoVerbose > 2 )
			{
				SHELLBUF_PRINTF ( "VNC_SetPixelFormat\n" );
			}

			stat = VNC_SetPixelFormat ( cfg );
			break;
		}

			//   1 - Not used

		case 2: // Set Encoding
		{
			if ( DoVerbose > 2 )
			{
				SHELLBUF_PRINTF ( "VNC_SetEncoding\n" );
			}

			stat = VNC_SetEncoding ( cfg );
			break;
		}

		case 3: // Update Request
		{
			//			if ( DoVerbose > 2 )
			//			{
			//				SHELLBUF_PRINTF( "VNC_UpdateRequest\n" );
			//			}

			stat = VNC_UpdateRequest ( cfg );
			break;
		}

		case 4: // Key
		{
			if ( DoVerbose > 2 )
			{
				SHELLBUF_PRINTF ( "VNC_Keyboard\n" );
			}

			stat = VNC_Keyboard ( cfg );
			break;
		}

		case 5: // Mouse
		{
			if ( DoVerbose > 2 )
			{
				SHELLBUF_PRINTF ( "VNC_Mouse\n" );
			}

			stat = VNC_Mouse ( cfg );
			break;
		}

		case 6: // Clipboard
		{
			if ( DoVerbose > 2 )
			{
				SHELLBUF_PRINTF ( "VNC_Clipboard\n" );
			}

			stat = VNC_Clipboard ( cfg );
			break;
		}

#ifdef _AOS4_
		case RFB_ULTRA_FILE_TRANSFER:
			stat = RVNCUltraFileRead ( cfg );
			break;
#endif

		case RFB_SET_DESKTOP_SIZE:
			stat = VNC_SetDesktopSize ( cfg );
			break;

#ifdef _AOS4_
		case RVNC_MEDIA_MESSAGE:
			stat = RVNCServerMediaRead ( cfg );
			break;
#endif

		default:
		{
			stat = myRead_Unknown ( cfg );
			break;
		}
	}

	if ( stat )
	{
		error = TRUE;
		Log_PrintF ( cfg, LOGTYPE_Error, "Error Stat : %ld\n", stat );
		goto bailout;
	}

	// --

	error = FALSE;

bailout:

	return ( error );
}
