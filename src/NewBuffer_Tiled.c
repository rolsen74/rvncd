/* SPDX-License-Identifier: GPL-3.0-or-later */

#include "rVNCd.h"

enum
{
	RFB_Hextile = 5,
	RFB_TRLE = 15,
	RFB_ZRLE = 16,
};

static void Put16( U8 *out, U32 value )
{
	out[0] = value >> 8;
	out[1] = value;
}

static void Put32( U8 *out, U32 value )
{
	Put16( out, value >> 16 );
	Put16( out + 2, value );
}

static void CompactPixel( const struct PixelMessage *pixel, U32 *bytes, U32 *skip )
{
U32 mask;

	if (( *bytes != 4 ) || ( ! pixel->pm_TrueColor ) || ( pixel->pm_Depth > 24 )
	||  ( pixel->pm_RedShift >= 32 ) || ( pixel->pm_GreenShift >= 32 ) || ( pixel->pm_BlueShift >= 32 ))
	{
		return;
	}

	mask = ((U32)pixel->pm_RedMax << pixel->pm_RedShift)
		| ((U32)pixel->pm_GreenMax << pixel->pm_GreenShift)
		| ((U32)pixel->pm_BlueMax << pixel->pm_BlueShift );

	if ( !( mask & 0xff000000UL ))
	{
		*bytes = 3;
		*skip = pixel->pm_BigEndian ? 1 : 0;
	}
	else if ( !( mask & 0xff ))
	{
		*bytes = 3;
		*skip = pixel->pm_BigEndian ? 0 : 1;
	}
}

static U8 *EncodeTile( U8 *out, const U8 *src, U32 width, U32 height,
	U32 stride, U32 pixelBytes, U32 bytes, U32 skip, S32 hextile )
{
const U8 *color;
const U8 *row;
U32 x;
U32 y;

	color = src + skip;

	for( y=0 ; y<height ; y++ )
	{
		row = src + y * stride + skip;
		for( x=0 ; x<width ; x++, row+=pixelBytes )
		{
			if ( memcmp( color, row, bytes ))
			{
				goto raw;
			}
		}
	}

	*out++ = hextile ? 2 : 1;
	memcpy( out, color, bytes );
	return( out + bytes );

raw:

	*out++ = hextile ? 1 : 0;
	for( y=0 ; y<height ; y++ )
	{
		row = src + y * stride + skip;
		for( x=0 ; x<width ; x++, row+=pixelBytes, out+=bytes )
		{
			memcpy( out, row, bytes );
		}
	}
	return( out );
}

static U32 CompactLength( U8 *out, U32 length )
{
	out[0] = length & 127;
	if ( length < 128 )
	{
		return( 1 );
	}
	out[0] |= 128;
	out[1] = ( length >> 7 ) & 127;
	if ( length < 16384 )
	{
		return( 2 );
	}
	out[1] |= 128;
	out[2] = length >> 14;
	return( 3 );
}

enum
{
	TIGHT_MIN_TO_COMPRESS = 12,
	TIGHT_FILL = 0x80,
	TIGHT_JPEG = 0x90,
	TIGHT_PNG = 0xa0,
	TIGHT_NO_ZLIB = 0xa0,
	TIGHT_EXPLICIT_FILTER = 0x40,
	TIGHT_PALETTE = 1,
	TIGHT_GRADIENT = 2,
};

static U32 ReadPackedPixel( const U8 *src, U32 bytes, S32 bigEndian )
{
	U32 color = 0;
	for( U32 i=0 ; i<bytes ; i++ )
	{
		color = ( color << 8 ) | src[bigEndian ? i : bytes - 1 - i];
	}
	return( color );
}

#ifdef HAVE_ZLIB
static void WritePackedPixel( U8 *out, U32 bytes, S32 bigEndian, U32 color )
{
	for( U32 i=0 ; i<bytes ; i++ )
	{
		out[bigEndian ? bytes - 1 - i : i] = color >> ( 8 * i );
	}
}

static U32 ScaleComponent( U32 color, U32 max, U32 shift, U32 targetMax )
{
	U32 value = ( color >> shift ) & max;
	return( max == targetMax ? value : ( value * targetMax + max / 2 ) / max );
}

#ifdef HAVE_JPEG
static void PixelToRGB( U8 *out, U32 color, const U32 max[3], const U32 shift[3] )
{
	for( U32 c=0 ; c<3 ; c++ )
	{
		out[c] = ScaleComponent( color, max[c], shift[c], 255 );
	}
}
#endif
#endif

static U32 TightPalette( const U8 *pixels, U8 *indices, U8 *palette,
	U32 width, U32 height, U32 bytes )
{
	U16 slots[512] = { 0 };
	U32 colors = 0;

	for( U32 i=0 ; i<width * height ; i++, pixels+=bytes )
	{
		U32 key = ReadPackedPixel( pixels, bytes, TRUE );
		U32 slot = (( key ^ ( key >> 16 )) * 2654435761U ) >> 23;
		while( slots[slot] && memcmp( pixels, palette + ( slots[slot] - 1 ) * bytes, bytes ))
		{
			slot = ( slot + 1 ) & 511;
		}

		if ( ! slots[slot] )
		{
			if ( colors == 256 )
			{
				return( 0 );
			}
			memcpy( palette + colors * bytes, pixels, bytes );
			slots[slot] = ++colors;
		}
		indices[i] = slots[slot] - 1;
	}

	if ( colors == 2 )
	{
		// Each monochrome row starts on a byte boundary.
		U8 *out = indices;
		for( U32 y=0 ; y<height ; y++ )
		{
			const U8 *row = indices + y * width;
			for( U32 x=0 ; x<width ; x+=8 )
			{
				U32 value = 0;
				for( U32 bit=0 ; bit<MIN( 8, width - x ) ; bit++ )
				{
					value |= row[x + bit] << ( 7 - bit );
				}
				*out++ = value;
			}
		}
	}
	return( colors );
}

#ifdef HAVE_ZLIB
static S32 TightGradient( const U8 *pixels, U8 *filtered, U32 width, U32 height,
	U32 bytes, S32 bigEndian, const U32 max[3], const U32 shift[3] )
{
	U32 stride = width * bytes;
	U32 copyScore = 0;
	U32 gradientScore = 0;

	for( U32 y=0 ; y<height ; y++ )
	{
		U32 left = 0;
		U32 aboveLeft = 0;
		for( U32 x=0 ; x<width ; x++, pixels+=bytes, filtered+=bytes )
		{
			U32 color = ReadPackedPixel( pixels, bytes, bigEndian );
			U32 above = y ? ReadPackedPixel( pixels - stride, bytes, bigEndian ) : 0;
			U32 delta = 0;

			for( U32 c=0 ; c<3 ; c++ )
			{
				S32 value = ( color >> shift[c] ) & max[c];
				S32 pred = (S32)(( left >> shift[c] ) & max[c] )
					+ (S32)(( above >> shift[c] ) & max[c] )
					- (S32)(( aboveLeft >> shift[c] ) & max[c] );
				pred = MIN( MAX( pred, 0 ), (S32)max[c] );
				U32 difference = (U32)( value - pred ) & max[c];
				delta |= difference << shift[c];

				copyScore += value <= 2 || (U32)value >= max[c] - MIN( max[c], 1 );
				gradientScore += difference <= 2 || difference >= max[c] - MIN( max[c], 1 );
			}
			WritePackedPixel( filtered, bytes, bigEndian, delta );
			left = color;
			aboveLeft = above;
		}
	}

	// Prefer the filter when prediction noticeably concentrates samples near zero.
	return( gradientScore > copyScore + width * height / 8 );
}

static U8 *FinishPNGChunk( U8 *out, const char *type, U32 length )
{
	Put32( out, length );
	memcpy( out + 4, type, 4 );
	Put32( out + 8 + length, CRC32( 0, out + 4, 4 + length ));
	return( out + 12 + length );
}

static S32 EncodeTightPNG( U8 *out, U32 capacity, const U8 *src, U32 width, U32 height,
	U32 stride, U32 bytes, S32 bigEndian, const U32 max[3], const U32 shift[3], S32 level )
{
	enum { PNG_OVERHEAD = 8 + 25 + 12 + 12 };
	static const U8 signature[] = { 137, 'P', 'N', 'G', 13, 10, 26, 10 };
	U32 sampleBytes = ( max[0] > 255 || max[1] > 255 || max[2] > 255 ) ? 2 : 1;
	U32 targetMax = sampleBytes == 2 ? 65535 : 255;
	U32 rowSize = 1 + 3 * sampleBytes * width;
	U32 length = rowSize * height;
	U8 *rows;

	if ( capacity <= PNG_OVERHEAD )
	{
		return( -1 );
	}

	rows = mem_Alloc( length );
	if ( ! rows )
	{
		return( -1 );
	}

	for( U32 y=0 ; y<height ; y++ )
	{
		U8 *row = rows + y * rowSize;
		const U8 *pixel = src + y * stride;
		U8 left[6] = { 0 };
		*row++ = 1; // PNG Sub filter

		for( U32 x=0 ; x<width ; x++, pixel+=bytes )
		{
			U32 color = ReadPackedPixel( pixel, bytes, bigEndian );
			U8 rgb[6];
			for( U32 c=0 ; c<3 ; c++ )
			{
				U32 value = ScaleComponent( color, max[c], shift[c], targetMax );
				WritePackedPixel( rgb + c * sampleBytes, sampleBytes, TRUE, value );
			}
			for( U32 i=0 ; i<3 * sampleBytes ; i++ )
			{
				*row++ = rgb[i] - left[i];
				left[i] = rgb[i];
			}
		}
	}

	memcpy( out, signature, sizeof( signature ));
	U8 *chunk = out + sizeof( signature );
	Put32( chunk + 8, width );
	Put32( chunk + 12, height );
	chunk[16] = sampleBytes * 8;
	memcpy( chunk + 17, "\x02\x00\x00\x00", 4 ); // RGB, noninterlaced
	chunk = FinishPNGChunk( chunk, "IHDR", 13 );

	ZLibSize compressed = capacity - PNG_OVERHEAD;
	S32 status = Compress2( chunk + 8, &compressed, rows, length, level );
	mem_Free( rows );
	if ( status != Z_OK )
	{
		return( -1 );
	}

	chunk = FinishPNGChunk( chunk, "IDAT", compressed );
	return( FinishPNGChunk( chunk, "IEND", 0 ) - out );
}

static S32 WriteTightImage( U8 *out, U8 control, U32 length )
{
	out[0] = control;
	U32 lengthBytes = CompactLength( out + 1, length );
	memmove( out + 1 + lengthBytes, out + 4, length );
	return( 1 + lengthBytes + length );
}
#endif

static S32 WriteTightBasic( struct Config *cfg, U8 *out, U32 capacity,
	const U8 *data, U32 length, const U8 *palette, U32 colors, U32 bytes, U8 filter )
{
	U8 *payload = out + 1;
	U32 filterHeader = filter == TIGHT_PALETTE ? 2 + colors * bytes : ( filter != 0 );
	if ( filterHeader > capacity )
	{
		return( -1 );
	}
	if ( filter )
	{
		*payload++ = filter;
		if ( filter == TIGHT_PALETTE )
		{
			*payload++ = colors - 1;
			memcpy( payload, palette, colors * bytes );
			payload += colors * bytes;
		}
	}
	out[0] = filter ? TIGHT_EXPLICIT_FILTER : 0;
	capacity -= filterHeader;

	S32 noZlib = cfg->cfg_TightNoZlib && ( ! cfg->cfg_ServerTightAvailable
		|| cfg->cfg_TightCompressionLevel == 0 || length <= 128 );
	if ( noZlib || length < TIGHT_MIN_TO_COMPRESS )
	{
		if ( length > capacity )
		{
			return( -1 );
		}
		if ( noZlib && length >= TIGHT_MIN_TO_COMPRESS )
		{
			out[0] |= TIGHT_NO_ZLIB;
			payload += CompactLength( payload, length );
		}
		memcpy( payload, data, length );
		return( payload - out + length );
	}

	#ifdef HAVE_ZLIB
	if ( ! cfg->cfg_ServerTightAvailable )
	{
		return( -1 );
	}

	z_stream *stream = & cfg->cfg_tightStream;
	if ( cfg->cfg_TightStreamLevel != cfg->cfg_TightCompressionLevel )
	{
		DeflateEnd( stream );
		memset( stream, 0, sizeof( *stream ));
		if ( DeflateInit( stream, cfg->cfg_TightCompressionLevel ) != Z_OK )
		{
			cfg->cfg_ServerTightAvailable = FALSE;
			return( -1 );
		}
		cfg->cfg_TightStreamLevel = cfg->cfg_TightCompressionLevel;
		out[0] |= 1; // Reset stream zero before this rectangle.
	}
	stream->next_in = (U8 *)data;
	stream->avail_in = length;
	stream->next_out = payload + 3;
	stream->avail_out = capacity;
	if (( Deflate( stream, Z_SYNC_FLUSH ) != Z_OK ) || stream->avail_in || ! stream->avail_out )
	{
		return( -2 );
	}
	U32 compressed = capacity - stream->avail_out;
	U32 lengthBytes = CompactLength( payload, compressed );
	memmove( payload + lengthBytes, payload + 3, compressed );
	return( payload - out + lengthBytes + compressed );
	#else
	return( -1 );
	#endif
}

static S32 EncodeTight( struct Config *cfg, const struct PixelMessage *pixel, U8 *out,
	const U8 *src, U32 width, U32 height, U32 stride, U32 pixelBytes, S32 png )
{
	const U32 max[3] = { pixel->pm_RedMax, pixel->pm_GreenMax, pixel->pm_BlueMax };
	const U32 shift[3] = { pixel->pm_RedShift, pixel->pm_GreenShift, pixel->pm_BlueShift };
	#ifdef HAVE_ZLIB
	const U32 rgbShift[3] = { 16, 8, 0 };
	#endif
	S32 trueColor = pixel->pm_TrueColor;
	for( U32 c=0 ; c<3 ; c++ )
	{
		trueColor = trueColor && max[c] && shift[c] < pixelBytes * 8
			&& max[c] <= (( (U32)0xffffffff >> ( 32 - pixelBytes * 8 )) >> shift[c] );
	}
	S32 rgb = trueColor && pixelBytes == 4 && pixel->pm_Depth == 24
		&& max[0] == 255 && max[1] == 255 && max[2] == 255;
	S32 bigEndian = pixel->pm_BigEndian;
	U32 bytes = rgb ? 3 : pixelBytes;
	U32 length = width * height * bytes;
	U32 capacity = cfg->NetSend_SendBufferSize - 16;
	U8 *input = mem_Alloc( length );
	U8 *scratch = NULL;
	S32 result = -1;
	S32 solid = TRUE;

	if ( ! input )
	{
		return( -1 );
	}

	U8 *to = input;
	for( U32 y=0 ; y<height ; y++ )
	{
		const U8 *from = src + y * stride;
		for( U32 x=0 ; x<width ; x++, from+=pixelBytes, to+=bytes )
		{
			if ( rgb )
			{
				U32 color = ReadPackedPixel( from, 4, bigEndian );
				to[0] = color >> shift[0];
				to[1] = color >> shift[1];
				to[2] = color >> shift[2];
			}
			else
			{
				memcpy( to, from, bytes );
			}
			solid = solid && ! memcmp( to, input, bytes );
		}
	}

	if ( solid )
	{
		out[0] = TIGHT_FILL;
		memcpy( out + 1, input, bytes );
		result = 1 + bytes;
		goto done;
	}

	U8 palette[256 * 4];
	U32 colors = 0;
	U32 indexLength = width * height;
	if ( ! png && length >= TIGHT_MIN_TO_COMPRESS )
	{
		scratch = mem_Alloc( length );
		if ( scratch )
		{
			colors = TightPalette( input, scratch, palette, width, height, bytes );
			if ( colors == 2 )
			{
				indexLength = (( width + 7 ) / 8 ) * height;
			}
			if ( colors && indexLength + colors * bytes + 2 < length )
			{
				result = WriteTightBasic( cfg, out, capacity, scratch, indexLength, palette, colors, bytes, TIGHT_PALETTE );
				goto done;
			}
		}
	}

	#ifdef HAVE_JPEG
	if ( trueColor && pixelBytes >= 2 && length >= TIGHT_MIN_TO_COMPRESS && cfg->cfg_TightJPEGQuality )
	{
		U8 *image = rgb ? input : mem_Alloc( width * height * 3 );
		if ( image )
		{
			if ( ! rgb )
			{
				for( U32 i=0 ; i<width * height ; i++ )
				{
					PixelToRGB( image + i * 3, ReadPackedPixel( input + i * bytes, bytes, bigEndian ), max, shift );
				}
			}
			S32 compressed = RFBEncodeJPEG( image, width, height, cfg->cfg_TightJPEGQuality, out + 4, capacity );
			if ( ! rgb )
			{
				mem_Free( image );
			}
			if ( compressed > 0 && (U32)compressed < length )
			{
				result = WriteTightImage( out, TIGHT_JPEG, compressed );
				goto done;
			}
		}
	}
	#endif

	if ( png )
	{
		#ifdef HAVE_ZLIB
		if ( trueColor )
		{
			S32 compressed = EncodeTightPNG( out + 4, capacity, input, width, height, width * bytes, bytes,
				rgb || bigEndian, max, rgb ? rgbShift : shift, cfg->cfg_TightCompressionLevel );
			if ( compressed > 0 )
			{
				result = WriteTightImage( out, TIGHT_PNG, compressed );
			}
		}
		#endif
		goto done;
	}

	#ifdef HAVE_ZLIB
	if ( scratch && trueColor && pixelBytes >= 2 && cfg->cfg_ServerTightAvailable
		&& cfg->cfg_TightCompressionLevel != 0 && !( cfg->cfg_TightNoZlib && length <= 128 )
		&& TightGradient( input, scratch, width, height, bytes, rgb || bigEndian, max, rgb ? rgbShift : shift ))
	{
		result = WriteTightBasic( cfg, out, capacity, scratch, length, NULL, 0, bytes, TIGHT_GRADIENT );
		goto done;
	}
	#endif
	result = WriteTightBasic( cfg, out, capacity, input, length, NULL, 0, bytes, 0 );

done:
	if ( scratch )
	{
		mem_Free( scratch );
	}
	mem_Free( input );
	return( result );
}

S32 myEnc_Tiled( struct Config *cfg, struct UpdateNode *un, U32 tilenr, enum VNCEncoding encoding )
{
const struct TileInfo *tile;
const struct PixelMessage *pixel;
const U8 *src;
U8 *header;
U8 *payload;
U8 *out;
S32 left;
S32 top;
S32 width;
S32 height;
U32 pixelBytes;
U32 stride;
U32 size;
U32 bytes;
U32 skip;
U32 x;
U32 y;
U32 wireEncoding;
S32 length;
S32 hextile;

	hextile = encoding == ENCODE_Hextile;
	size = ( encoding == ENCODE_ZRLE ) ? 64 : 16;
	wireEncoding = hextile ? RFB_Hextile : (( encoding == ENCODE_ZRLE ) ? RFB_ZRLE : RFB_TRLE );

	tile = & cfg->GfxRead_Screen_TileInfoBuffer[tilenr];
	pixel = & cfg->GfxRead_Encode_ActivePixel;
	left = MAX( tile->X, un->un_Data.update.urm_XPos );
	top = MAX( tile->Y, un->un_Data.update.urm_YPos );
	width = MIN( tile->X + tile->W, un->un_Data.update.urm_XPos + un->un_Data.update.urm_Width ) - left;
	height = MIN( tile->Y + tile->H, un->un_Data.update.urm_YPos + un->un_Data.update.urm_Height ) - top;

	pixelBytes = pixel->pm_BitsPerPixel / 8;
	if (( width <= 0 ) || ( height <= 0 ) || (( pixelBytes != 1 ) && ( pixelBytes != 2 ) && ( pixelBytes != 4 )))
	{
		return( -1 );
	}

	header = cfg->NetSend_SendBuffer;
	stride = tile->W * pixelBytes;
	src = cfg->NetSend_EncBuffer + ( top - tile->Y ) * stride + ( left - tile->X ) * pixelBytes;
	if ( encoding == ENCODE_Tight || encoding == ENCODE_TightPNG )
	{
		S32 png = encoding == ENCODE_TightPNG;
		if ( ! png && ! cfg->cfg_ServerTightAvailable && ! cfg->cfg_TightNoZlib )
		{
			return( -1 );
		}
		wireEncoding = png ? RFB_TightPNG : RFB_Tight;
		length = EncodeTight( cfg, pixel, header + 12, src, width, height, stride, pixelBytes, png );
		if ( length < 0 )
		{
			return( length );
		}
		goto write_header;
	}

	bytes = pixelBytes;
	skip = 0;
	if ( ! hextile )
	{
		CompactPixel( pixel, & bytes, & skip );
	}

	payload = header + 12;
	if ( encoding == ENCODE_ZRLE )
	{
		#ifdef HAVE_ZLIB
		if ( ! cfg->cfg_ServerZRLEAvailable )
		{
			return( -1 );
		}
		payload = mem_Alloc( width * height * bytes + (( width + 63 ) / 64 ) * (( height + 63 ) / 64 ));
		if ( ! payload )
		{
			return( -1 );
		}
		#else
		return( -1 );
		#endif
	}

	out = payload;
	for( y=0 ; y<(U32)height ; y+=size )
	{
		for( x=0 ; x<(U32)width ; x+=size )
		{
			out = EncodeTile( out, src + y * stride + x * pixelBytes,
				MIN( size, width - x ), MIN( size, height - y ), stride, pixelBytes, bytes, skip, hextile );
		}
	}

	length = out - payload;
	#ifdef HAVE_ZLIB
	if ( encoding == ENCODE_ZRLE )
	{
		z_stream *stream = & cfg->cfg_zrleStream;
		S32 capacity = cfg->NetSend_SendBufferSize - 16;
		S32 status;

		stream->next_in = payload;
		stream->avail_in = length;
		stream->next_out = header + 16;
		stream->avail_out = capacity;
		status = Deflate( stream, Z_SYNC_FLUSH );
		mem_Free( payload );

		if (( status != Z_OK ) || ( stream->avail_in ) || ( ! stream->avail_out ))
		{
			// A partially emitted stream cannot be used for later rectangles.
			return( -2 );
		}
		length = capacity - stream->avail_out;
		Put32( header + 12, length );
		length += 4;
	}

	#endif

write_header:
	Put16( header, left );
	Put16( header + 2, top );
	Put16( header + 4, width );
	Put16( header + 6, height );
	Put32( header + 8, wireEncoding );
	cfg->SessionStatus.si_Pixels_Send += width * height;
	cfg->SessionStatus.si_Tiles_Total++;
	// Tight JPEG is counted separately from lossless Tight rectangles.
	U32 tileStat = encoding;
	if (( encoding == ENCODE_Tight || encoding == ENCODE_TightPNG ) && ( header[12] >> 4 ) == 9 )
	{
		tileStat = SESSION_TILE_TIGHT_JPEG;
	}
	cfg->SessionStatus.si_Tiles[tileStat]++;
	return( length + 12 );
}
