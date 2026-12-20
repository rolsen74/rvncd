
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Warp3D Nova GPU-assisted screen diffing for rVNCd (AmigaOS 4)
*/

#ifdef HAVE_NOVADIFF

#include "rVNCd.h"

#define __NOLIBBASE__
#define __NOGLOBALIFACE__
#include <proto/Warp3DNova.h>
#undef __NOGLOBALIFACE__
#undef __NOLIBBASE__
#undef W3DN_CreateContextTags

#include "NovaDiff.h"
#include "nova_shaders.h"

// --

struct NovaCaptureUBO
{
	int32 captureSize[2];
	int32 tileSize;
	int32 pad;
};

struct NovaQuadVert
{
	float x;
	float y;
};

struct NovaDiffState
{
	struct Library * w3dnBase;
	struct Warp3DNovaIFace * iw3dn;
	struct Window * hiddenWin;
	W3DN_Context * ctx;

	W3DN_Shader * vertShader;
	W3DN_Shader * compareShader;
	W3DN_Shader * reduceShader;
	W3DN_ShaderPipeline * comparePipe;
	W3DN_ShaderPipeline * reducePipe;

	W3DN_VertexBuffer * vbo;
	W3DN_DataBuffer * dbo;
	W3DN_TextureSampler * sampler;
	W3DN_FrameBuffer * fbCompare;
	W3DN_FrameBuffer * fbReduce;

	struct BitMap * snapshotBM[2];
	W3DN_Texture * blockFlagsTex;
	struct BitMap * tileFlagsBM;
	struct RastPort tileFlagsRP;
	struct RastPort snapshotRP;
	U32 * tileFlagsHost;

	S32 capW;
	S32 capH;
	S32 tileW;
	S32 tileH;
	S32 tileSize;
	S32 blockW;
	S32 blockH;
	S32 curIdx;
	enum VNCPix lastFormat;
	S32 initialized;
	S32 screenReady;
	S32 hasSnapshot;
};

static struct NovaDiffState s_nova;

// --

static void
nova_FreeScreenResources ( void )
{
	s_nova.screenReady = FALSE;
	s_nova.hasSnapshot = FALSE;

	if ( s_nova.ctx )
	{
		s_nova.ctx->BindBitMapAsTexture ( NULL, 0, NULL, NULL );
		s_nova.ctx->BindBitMapAsTexture ( NULL, 1, NULL, NULL );
		s_nova.ctx->BindTexture ( NULL, 0, NULL, NULL );
		s_nova.ctx->BindTexture ( NULL, 1, NULL, NULL );
		s_nova.ctx->SetRenderTarget ( NULL, NULL );
		s_nova.ctx->WaitIdle ( 0 );
	}

	if ( s_nova.tileFlagsHost )
	{
		FreeVec ( s_nova.tileFlagsHost );
		s_nova.tileFlagsHost = NULL;
	}

	if ( s_nova.tileFlagsBM )
	{
		FreeBitMap ( s_nova.tileFlagsBM );
		s_nova.tileFlagsBM = NULL;
	}

	if ( s_nova.blockFlagsTex )
	{
		s_nova.ctx->DestroyTexture ( s_nova.blockFlagsTex );
		s_nova.blockFlagsTex = NULL;
	}

	for ( S32 i = 0; i < 2; i++ )
	{
		if ( s_nova.snapshotBM[i] )
		{
			FreeBitMap ( s_nova.snapshotBM[i] );
			s_nova.snapshotBM[i] = NULL;
		}
	}

	s_nova.capW = 0;
	s_nova.capH = 0;
	s_nova.tileW = 0;
	s_nova.tileH = 0;
	s_nova.tileSize = 0;
	s_nova.blockW = 0;
	s_nova.blockH = 0;
	s_nova.curIdx = 0;
}

// --

static W3DN_Shader *
nova_CompileShaderCtx ( struct Config * cfg, W3DN_Context * ctx, const uint8_t * spv, uint32 spvSize,
                        const char * label )
{
	W3DN_ErrorCode err = W3DNEC_SUCCESS;
	const char * log = NULL;

	W3DN_Shader * shader =
	    ctx->CompileShaderTags ( &err, W3DNTag_DataBuffer, (PTR)spv, W3DNTag_DataSize, spvSize, W3DNTag_Log,
	                             &log, W3DNTag_LogLevel, W3DNLL_ERROR, TAG_DONE );

	if ( log )
	{
		if ( !shader )
		{
			Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: shader %s error (%lu): %s", label, (ULONG)err, log );
		}
		ctx->DestroyShaderLog ( log );
	}

	return shader;
}

// --

static W3DN_Shader *
nova_CompileShader ( struct Config * cfg, const uint8_t * spv, uint32 spvSize, const char * label )
{
	return nova_CompileShaderCtx ( cfg, s_nova.ctx, spv, spvSize, label );
}

// --

static void nova_WorkerFree ( struct Config * cfg UNUSED );

static S32
nova_WorkerInit ( struct Config * cfg )
{
	W3DN_ErrorCode err = W3DNEC_SUCCESS;

	if ( s_nova.initialized )
	{
		return TRUE;
	}

	memset ( &s_nova, 0, sizeof ( s_nova ) );

	s_nova.w3dnBase = OpenLibrary ( "Warp3DNova.library", 0 );
	if ( !s_nova.w3dnBase )
	{
		Log_PrintF ( cfg, LOGTYPE_Info, "NovaDiff: Warp3DNova.library not available, using CPU diff" );
		goto fail;
	}

	s_nova.iw3dn = (struct Warp3DNovaIFace *)GetInterface ( s_nova.w3dnBase, "main", 1, NULL );
	if ( !s_nova.iw3dn )
	{
		Log_PrintF ( cfg, LOGTYPE_Warning, "NovaDiff: Warp3DNova main interface not available" );
		goto fail;
	}

	s_nova.hiddenWin = OpenWindowTags ( NULL, WA_Left, 0, WA_Top, 0, WA_Width, 1, WA_Height, 1, WA_Borderless,
	                                    TRUE, WA_Hidden, TRUE, TAG_DONE );

	s_nova.ctx = s_nova.iw3dn->W3DN_CreateContextTags (
	    &err, W3DNTag_Screen, NULL, W3DNTag_ReqFeature, W3DN_Q_RENDERTOTEXTURE, W3DNTag_ReqFeature,
	    W3DN_Q_BITMAPASTEXTURE, W3DNTag_ReqFeature, W3DN_Q_MAXTEXUNITS, W3DNTag_Min, 2, TAG_DONE );

	if ( !s_nova.ctx )
	{
		Log_PrintF ( cfg, LOGTYPE_Info, "NovaDiff: CreateContext failed (%lu), using CPU diff", (ULONG)err );
		goto fail;
	}

	s_nova.vertShader =
	    nova_CompileShader ( cfg, Fullscreen_vert_spv, sizeof ( Fullscreen_vert_spv ), "Fullscreen.vert" );
	s_nova.compareShader =
	    nova_CompileShader ( cfg, TileCompare_frag_spv, sizeof ( TileCompare_frag_spv ), "TileCompare.frag" );
	s_nova.reduceShader =
	    nova_CompileShader ( cfg, TileReduce_frag_spv, sizeof ( TileReduce_frag_spv ), "TileReduce.frag" );

	if ( !s_nova.vertShader || !s_nova.compareShader || !s_nova.reduceShader )
	{
		goto fail;
	}

	s_nova.comparePipe = s_nova.ctx->CreateShaderPipelineTags (
	    &err, W3DNTag_Shader, s_nova.vertShader, W3DNTag_Shader, s_nova.compareShader, TAG_DONE );

	s_nova.reducePipe = s_nova.ctx->CreateShaderPipelineTags (
	    &err, W3DNTag_Shader, s_nova.vertShader, W3DNTag_Shader, s_nova.reduceShader, TAG_DONE );

	if ( !s_nova.comparePipe || !s_nova.reducePipe )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: CreateShaderPipeline failed (%lu)", (ULONG)err );
		goto fail;
	}

	// 4-vertex + 6-index fullscreen quad
	s_nova.vbo = s_nova.ctx->CreateVertexBufferObjectTags (
	    &err, sizeof ( struct NovaQuadVert ) * 4 + sizeof ( uint32 ) * 6, W3DN_STATIC_DRAW, 2, TAG_DONE );
	if ( !s_nova.vbo )
	{
		goto fail;
	}

	err = s_nova.ctx->VBOSetArray ( s_nova.vbo, 0, W3DNEF_FLOAT, FALSE, 2, sizeof ( struct NovaQuadVert ), 0,
	                                4 );
	if ( err != W3DNEC_SUCCESS )
	{
		goto fail;
	}

	err = s_nova.ctx->VBOSetArray ( s_nova.vbo, 1, W3DNEF_UINT32, FALSE, 1, sizeof ( uint32 ),
	                                sizeof ( struct NovaQuadVert ) * 4, 6 );
	if ( err != W3DNEC_SUCCESS )
	{
		goto fail;
	}

	W3DN_BufferLock * vlock = s_nova.ctx->VBOLock ( &err, s_nova.vbo, 0, 0 );
	if ( !vlock )
	{
		goto fail;
	}

	struct NovaQuadVert * qv = (struct NovaQuadVert *)vlock->buffer;
	qv[0].x = -1.0f;
	qv[0].y = -1.0f;
	qv[1].x = 1.0f;
	qv[1].y = -1.0f;
	qv[2].x = 1.0f;
	qv[2].y = 1.0f;
	qv[3].x = -1.0f;
	qv[3].y = 1.0f;
	uint32 * idx = (uint32 *)( qv + 4 );
	idx[0] = 0;
	idx[1] = 1;
	idx[2] = 2;
	idx[3] = 0;
	idx[4] = 2;
	idx[5] = 3;
	s_nova.ctx->BufferUnlock ( vlock, 0, vlock->size );

	s_nova.ctx->SetShaderPipeline ( NULL, s_nova.comparePipe );
	s_nova.ctx->BindVertexAttribArray ( NULL, 0, s_nova.vbo, 0 );

	// Fragment uniform buffer: Capture { ivec2 captureSize; int tileSize; }
	uint64 dboSize = s_nova.ctx->ShaderGetTotalStorage ( s_nova.compareShader );
	if ( dboSize < sizeof ( struct NovaCaptureUBO ) )
	{
		dboSize = sizeof ( struct NovaCaptureUBO );
	}

	s_nova.dbo = s_nova.ctx->CreateDataBufferObjectTags ( &err, dboSize, W3DN_STREAM_DRAW, 2, TAG_DONE );
	if ( !s_nova.dbo )
	{
		goto fail;
	}

	err = s_nova.ctx->DBOSetBufferTags ( s_nova.dbo, 0, 0, sizeof ( struct NovaCaptureUBO ),
	                                     s_nova.compareShader, TAG_DONE );
	if ( err != W3DNEC_SUCCESS )
	{
		goto fail;
	}

	err = s_nova.ctx->DBOSetBufferTags ( s_nova.dbo, 1, 0, sizeof ( struct NovaCaptureUBO ),
	                                     s_nova.reduceShader, TAG_DONE );
	if ( err != W3DNEC_SUCCESS )
	{
		goto fail;
	}

	s_nova.sampler = s_nova.ctx->CreateTexSampler ( &err );
	if ( !s_nova.sampler )
	{
		goto fail;
	}

	s_nova.ctx->TSSetParametersTags ( s_nova.sampler, W3DN_TEXTURE_WRAP_S, W3DN_CLAMP_TO_EDGE,
	                                  W3DN_TEXTURE_WRAP_T, W3DN_CLAMP_TO_EDGE, W3DN_TEXTURE_MIN_FILTER,
	                                  W3DN_NEAREST, W3DN_TEXTURE_MAG_FILTER, W3DN_NEAREST, TAG_DONE );

	s_nova.fbCompare = s_nova.ctx->CreateFrameBuffer ( &err );
	s_nova.fbReduce = s_nova.ctx->CreateFrameBuffer ( &err );
	if ( !s_nova.fbCompare || !s_nova.fbReduce )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: CreateFrameBuffer failed (%lu)", (ULONG)err );
		goto fail;
	}

	s_nova.ctx->SetState ( NULL, W3DN_DEPTHTEST, W3DN_DISABLE );
	s_nova.ctx->SetState ( NULL, W3DN_CULLBACK, W3DN_DISABLE );
	s_nova.ctx->SetState ( NULL, W3DN_BLEND, W3DN_DISABLE );

	s_nova.initialized = TRUE;
	Log_PrintF ( cfg, LOGTYPE_Info, "NovaDiff: Warp3D Nova GPU diff initialized" );
	return TRUE;

fail:
	nova_WorkerFree ( cfg );
	return FALSE;
}

// --

static void
nova_WorkerFree ( struct Config * cfg UNUSED )
{
	nova_FreeScreenResources ();

	if ( s_nova.ctx )
	{
		s_nova.ctx->BindBitMapAsTexture ( NULL, 0, NULL, NULL );
		s_nova.ctx->BindBitMapAsTexture ( NULL, 1, NULL, NULL );
		s_nova.ctx->BindTexture ( NULL, 0, NULL, NULL );
		s_nova.ctx->BindTexture ( NULL, 1, NULL, NULL );
		s_nova.ctx->SetRenderTarget ( NULL, NULL );
		s_nova.ctx->WaitIdle ( 0 );

		if ( s_nova.fbCompare )
		{
			s_nova.ctx->DestroyFrameBuffer ( s_nova.fbCompare );
		}
		if ( s_nova.fbReduce )
		{
			s_nova.ctx->DestroyFrameBuffer ( s_nova.fbReduce );
		}
		if ( s_nova.sampler )
		{
			s_nova.ctx->DestroyTexSampler ( s_nova.sampler );
		}
		if ( s_nova.dbo )
		{
			s_nova.ctx->DestroyDataBufferObject ( s_nova.dbo );
		}
		if ( s_nova.vbo )
		{
			s_nova.ctx->DestroyVertexBufferObject ( s_nova.vbo );
		}
		if ( s_nova.comparePipe )
		{
			s_nova.ctx->DestroyShaderPipeline ( s_nova.comparePipe );
		}
		if ( s_nova.reducePipe )
		{
			s_nova.ctx->DestroyShaderPipeline ( s_nova.reducePipe );
		}
		if ( s_nova.vertShader )
		{
			s_nova.ctx->DestroyShader ( s_nova.vertShader );
		}
		if ( s_nova.compareShader )
		{
			s_nova.ctx->DestroyShader ( s_nova.compareShader );
		}
		if ( s_nova.reduceShader )
		{
			s_nova.ctx->DestroyShader ( s_nova.reduceShader );
		}

		s_nova.ctx->Destroy ();
		s_nova.ctx = NULL;
	}

	if ( s_nova.hiddenWin )
	{
		CloseWindow ( s_nova.hiddenWin );
		s_nova.hiddenWin = NULL;
	}

	if ( s_nova.iw3dn )
	{
		DropInterface ( (struct Interface *)s_nova.iw3dn );
		s_nova.iw3dn = NULL;
	}

	if ( s_nova.w3dnBase )
	{
		CloseLibrary ( s_nova.w3dnBase );
		s_nova.w3dnBase = NULL;
	}

	memset ( &s_nova, 0, sizeof ( s_nova ) );
}

// --

static void
nova_GetScreenOffset ( struct Config * cfg, struct Screen * scr, S32 * outSX, S32 * outSY )
{
	S32 sx = 0;
	S32 sy = 0;

	if ( cfg->GfxRead_Screen_ViewMode == VIEWMODE_View )
	{
		if ( scr->ViewPort.DxOffset < 0 )
		{
			sx -= scr->ViewPort.DxOffset;
		}
		if ( scr->ViewPort.DyOffset < 0 )
		{
			sy -= scr->ViewPort.DyOffset;
		}
	}

	*outSX = sx;
	*outSY = sy;
}

// --

static S32
nova_ScreenExists ( const struct Screen * screen )
{
	const struct Screen * node;

	for ( node = IntuitionBase->FirstScreen; node; node = node->NextScreen )
	{
		if ( node == screen )
		{
			return ( TRUE );
		}
	}

	return ( FALSE );
}

// --

static S32
nova_WorkerSetScreen ( struct Config * cfg, struct Screen * scr, S32 capW, S32 capH, S32 tileW, S32 tileH,
                       S32 tileSize )
{
	nova_FreeScreenResources ();

	if ( !s_nova.initialized || !scr || capW <= 0 || capH <= 0 || tileW <= 0 || tileH <= 0 )
	{
		return FALSE;
	}

	S32 blocksPerTile = ( tileSize + 7 ) / 8;
	S32 blockW = tileW * blocksPerTile;
	S32 blockH = tileH * blocksPerTile;

	W3DN_ErrorCode err = W3DNEC_SUCCESS;

	ULONG lock = LockIBase ( 0 );

	if ( !nova_ScreenExists ( scr ) )
	{
		UnlockIBase ( lock );

		return ( FALSE );
	}

	for ( S32 i = 0; i < 2; i++ )
	{
		s_nova.snapshotBM[i] = AllocBitMapTags ( capW, capH, 0, BMATags_Friend, scr->RastPort.BitMap,
		                                         BMATags_Displayable, TRUE, TAG_DONE );
	}

	s_nova.tileFlagsBM = AllocBitMapTags ( tileW, tileH, 0, BMATags_Friend, scr->RastPort.BitMap,
	                                       BMATags_Displayable, TRUE, TAG_DONE );

	UnlockIBase ( lock );

	for ( S32 i = 0; i < 2; i++ )
	{
		if ( !s_nova.snapshotBM[i] || GetBitMapAttr ( s_nova.snapshotBM[i], BMA_PIXELFORMAT ) == 0 )
		{
			Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: snapshotBM[%ld] invalid pixel format", (long)i );
			goto fail;
		}
	}

	if ( !s_nova.tileFlagsBM || GetBitMapAttr ( s_nova.tileFlagsBM, BMA_PIXELFORMAT ) == 0 )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: failed to allocate tileFlagsBM" );
		goto fail;
	}

	s_nova.blockFlagsTex =
	    s_nova.ctx->CreateTexture ( &err, W3DN_TEXTURE_2D, W3DNPF_RGBA, W3DNEF_UINT8, (uint32)blockW,
	                                (uint32)blockH, 1, FALSE, W3DN_STATIC_DRAW );

	if ( !s_nova.blockFlagsTex )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: CreateTexture blockFlagsTex failed (%lu)", (ULONG)err );
		goto fail;
	}

	s_nova.tileFlagsHost =
	    AllocVecTags ( (U32)tileW * (U32)tileH * 4, AVT_Type, MEMF_SHARED, AVT_ClearWithValue, 0, TAG_DONE );

	if ( !s_nova.tileFlagsHost )
	{
		goto fail;
	}

	InitRastPort ( &s_nova.tileFlagsRP );
	s_nova.tileFlagsRP.BitMap = s_nova.tileFlagsBM;

	InitRastPort ( &s_nova.snapshotRP );
	s_nova.snapshotRP.BitMap = s_nova.snapshotBM[0];

	// Bind blockFlagsTex to fbCompare and tileFlagsBM to fbReduce
	err = s_nova.ctx->FBBindBufferTags ( s_nova.fbCompare, W3DN_FB_COLOUR_BUFFER_0, W3DNTag_Texture,
	                                     s_nova.blockFlagsTex, TAG_DONE );
	if ( err != W3DNEC_SUCCESS )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: FBBindBuffer blockFlagsTex failed (%lu)", (ULONG)err );
		goto fail;
	}

	err = s_nova.ctx->FBBindBufferTags ( s_nova.fbReduce, W3DN_FB_COLOUR_BUFFER_0, W3DNTag_BitMap,
	                                     s_nova.tileFlagsBM, TAG_DONE );
	if ( err != W3DNEC_SUCCESS )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: FBBindBuffer tileFlagsBM failed (%lu)", (ULONG)err );
		goto fail;
	}

	{
		const float clr[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		s_nova.ctx->SetRenderTarget ( NULL, s_nova.fbCompare );
		s_nova.ctx->Clear ( NULL, clr, NULL, NULL );
		uint32 sid = s_nova.ctx->Submit ( &err );
		if ( sid )
		{
			s_nova.ctx->WaitDone ( sid, 0 );
		}
	}

	// Update Capture uniform buffer
	W3DN_BufferLock * dlock = s_nova.ctx->DBOLock ( &err, s_nova.dbo, 0, 0 );
	if ( !dlock )
	{
		goto fail;
	}

	struct NovaCaptureUBO * ubo = (struct NovaCaptureUBO *)dlock->buffer;
	ubo->captureSize[0] = capW;
	ubo->captureSize[1] = capH;
	ubo->tileSize = tileSize;
	ubo->pad = 0;
	s_nova.ctx->BufferUnlock ( dlock, 0, sizeof ( struct NovaCaptureUBO ) );

	s_nova.capW = capW;
	s_nova.capH = capH;
	s_nova.tileW = tileW;
	s_nova.tileH = tileH;
	s_nova.tileSize = tileSize;
	s_nova.blockW = blockW;
	s_nova.blockH = blockH;
	s_nova.curIdx = 1;
	s_nova.lastFormat = VNCPix_Unknown;
	s_nova.screenReady = TRUE;

	return TRUE;

fail:
	nova_FreeScreenResources ();
	return FALSE;
}

// --

static void
nova_ReadTileIntoChunky ( struct Config * cfg, struct BitMap * srcBM, U32 tilenr )
{
	struct TileInfo * ti = cfg->GfxRead_Screen_TileInfoBuffer;
	S32 ts = cfg->GfxRead_Screen_TileSize;
	S32 stride = ts * cfg->GfxRead_Encode_FormatSize;
	U8 * dst = cfg->GfxRead_Screen_ChunkyBuffer + tilenr * ts * stride;

	if ( ti[tilenr].C )
	{
		memset ( dst, 0, (size_t)ts * stride );
	}

	s_nova.snapshotRP.BitMap = srcBM;

	ReadPixelArray ( &s_nova.snapshotRP, ti[tilenr].X, ti[tilenr].Y, dst, 0, 0, stride,
	                 cfg->GfxRead_Encode_Format2, ti[tilenr].W, ti[tilenr].H );
}

// --

static S32
nova_WorkerStep ( struct Config * cfg, struct Screen * scr )
{
	if ( !s_nova.initialized || !s_nova.screenReady || !scr )
	{
		return FALSE;
	}

	S32 cur = s_nova.curIdx;
	S32 prev = cur ^ 1;
	S32 sx = 0;
	S32 sy = 0;
	ULONG lock = LockIBase ( 0 );

	if ( !nova_ScreenExists ( scr ) )
	{
		UnlockIBase ( lock );

		return ( FALSE );
	}

	nova_GetScreenOffset ( cfg, scr, &sx, &sy );

	BltBitMap ( scr->RastPort.BitMap, sx, sy, s_nova.snapshotBM[cur], 0, 0, s_nova.capW, s_nova.capH, 0xC0,
	            0xFF, NULL );

	UnlockIBase ( lock );

	if ( !s_nova.hasSnapshot )
	{
		s_nova.hasSnapshot = TRUE;
		s_nova.curIdx = prev;

		return ( TRUE );
	}

	W3DN_ErrorCode err = W3DNEC_SUCCESS;
	const float clearCol[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

	// 2. Pass 1: TileCompare (current vs previous -> fbCompare / blockFlagsTex)
	err = s_nova.ctx->SetRenderTarget ( NULL, s_nova.fbCompare );
	if ( err != W3DNEC_SUCCESS )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: SetRenderTarget P1 failed (%lu)", (ULONG)err );
		return FALSE;
	}

	s_nova.ctx->SetViewport ( NULL, 0.0, 0.0, (double)s_nova.blockW, (double)s_nova.blockH, 0.0, 1.0 );
	err = s_nova.ctx->SetShaderPipeline ( NULL, s_nova.comparePipe );
	if ( err != W3DNEC_SUCCESS )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: SetPipeline P1 (%lu)", (ULONG)err );
		return FALSE;
	}
	err = s_nova.ctx->BindVertexAttribArray ( NULL, 0, s_nova.vbo, 0 );
	if ( err != W3DNEC_SUCCESS )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: BindVBO P1 (%lu)", (ULONG)err );
		return FALSE;
	}
	err = s_nova.ctx->BindShaderDataBuffer ( NULL, W3DNST_FRAGMENT, s_nova.dbo, 0 );
	if ( err != W3DNEC_SUCCESS )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: BindDBO P1 (%lu)", (ULONG)err );
		return FALSE;
	}
	err = s_nova.ctx->BindBitMapAsTexture ( NULL, 0, s_nova.snapshotBM[cur], s_nova.sampler );
	if ( err != W3DNEC_SUCCESS )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: BindBM0 P1 (%lu)", (ULONG)err );
		return FALSE;
	}
	err = s_nova.ctx->BindBitMapAsTexture ( NULL, 1, s_nova.snapshotBM[prev], s_nova.sampler );
	if ( err != W3DNEC_SUCCESS )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: BindBM1 P1 (%lu)", (ULONG)err );
		return FALSE;
	}
	if ( s_nova.ctx->FBGetStatus ( s_nova.fbCompare ) != W3DNEC_SUCCESS )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: FBO P1 incomplete" );
		return FALSE;
	}
	s_nova.ctx->Clear ( NULL, clearCol, NULL, NULL );
	err = s_nova.ctx->DrawElements ( NULL, W3DN_PRIM_TRIANGLES, 0, 6, s_nova.vbo, 1 );
	if ( err != W3DNEC_SUCCESS )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: Draw P1 (%lu)", (ULONG)err );
		return FALSE;
	}

	// 3. Pass 2: TileReduce (blockFlagsTex -> fbReduce / tileFlagsBM)
	s_nova.ctx->BindBitMapAsTexture ( NULL, 1, NULL, NULL );
	err = s_nova.ctx->SetRenderTarget ( NULL, s_nova.fbReduce );
	if ( err != W3DNEC_SUCCESS )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: SetRenderTarget P2 failed (%lu)", (ULONG)err );
		return FALSE;
	}

	s_nova.ctx->SetViewport ( NULL, 0.0, 0.0, (double)s_nova.tileW, (double)s_nova.tileH, 0.0, 1.0 );
	err = s_nova.ctx->SetShaderPipeline ( NULL, s_nova.reducePipe );
	if ( err != W3DNEC_SUCCESS )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: SetPipeline P2 (%lu)", (ULONG)err );
		return FALSE;
	}
	err = s_nova.ctx->BindVertexAttribArray ( NULL, 0, s_nova.vbo, 0 );
	if ( err != W3DNEC_SUCCESS )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: BindVBO P2 (%lu)", (ULONG)err );
		return FALSE;
	}
	err = s_nova.ctx->BindShaderDataBuffer ( NULL, W3DNST_FRAGMENT, s_nova.dbo, 1 );
	if ( err != W3DNEC_SUCCESS )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: BindDBO P2 (%lu)", (ULONG)err );
		return FALSE;
	}
	err = s_nova.ctx->BindTexture ( NULL, 0, s_nova.blockFlagsTex, s_nova.sampler );
	if ( err != W3DNEC_SUCCESS )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: BindTex0 P2 (%lu)", (ULONG)err );
		return FALSE;
	}
	if ( s_nova.ctx->FBGetStatus ( s_nova.fbReduce ) != W3DNEC_SUCCESS )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: FBO P2 incomplete" );
		return FALSE;
	}
	s_nova.ctx->Clear ( NULL, clearCol, NULL, NULL );
	err = s_nova.ctx->DrawElements ( NULL, W3DN_PRIM_TRIANGLES, 0, 6, s_nova.vbo, 1 );
	if ( err != W3DNEC_SUCCESS )
	{
		Log_PrintF ( cfg, LOGTYPE_Error, "NovaDiff: Draw P2 (%lu)", (ULONG)err );
		return FALSE;
	}

	s_nova.ctx->BindTexture ( NULL, 0, NULL, NULL );
	s_nova.ctx->SetRenderTarget ( NULL, NULL );

	uint32 submitID = s_nova.ctx->Submit ( &err );
	if ( !submitID )
	{
		return FALSE;
	}
	s_nova.ctx->WaitDone ( submitID, 0 );

	// 4. Read back tiny tileFlagsBM (tileW * tileH * 4 bytes)
	ReadPixelArray ( &s_nova.tileFlagsRP, 0, 0, (U8 *)s_nova.tileFlagsHost, 0, 0, s_nova.tileW * 4,
	                 PIXF_A8R8G8B8, s_nova.tileW, s_nova.tileH );

	s_nova.curIdx = prev;

	return ( TRUE );
}

// --

static void
nova_ApplySnapshot ( struct Config * cfg, S32 fullRefresh )
{
	S8 * tileStatus;
	U32 totalTiles;
	struct BitMap * snapshot;

	ObtainSemaphore ( &cfg->GfxRead_Screen_Sema );

	tileStatus = cfg->GfxRead_Screen_TileArrayBuffer;
	totalTiles = cfg->GfxRead_Screen_Tiles;
	snapshot = s_nova.snapshotBM[s_nova.curIdx ^ 1];
	fullRefresh = fullRefresh || ( cfg->GfxRead_Encode_Format != s_nova.lastFormat );

	if ( tileStatus && cfg->GfxRead_Screen_ChunkyBuffer && cfg->GfxRead_Encode_FormatSize )
	{
		for ( U32 tilenr = 0; tilenr < totalTiles; tilenr++ )
		{
			if ( fullRefresh || ( s_nova.tileFlagsHost[tilenr] & 0x00FFFFFFU ) )
			{
				nova_ReadTileIntoChunky ( cfg, snapshot, tilenr );

				tileStatus[tilenr] = (S8)0x80;
			}
			else if ( tileStatus[tilenr] >= 0 )
			{
				tileStatus[tilenr]++;
			}
		}

		s_nova.lastFormat = cfg->GfxRead_Encode_Format;
	}

	ReleaseSemaphore ( &cfg->GfxRead_Screen_Sema );
}

// -- Child process & timeout IPC wrapper (keeps Gfx Read alive if W3DN_GCN hits GrimReaper)

enum NovaCmdType
{
	NOVA_CMD_INIT = 1,
	NOVA_CMD_SETSCREEN,
	NOVA_CMD_STEP,
	NOVA_CMD_QUIT
};

struct NovaCmdMsg
{
	struct Message msg;
	enum NovaCmdType cmd;
	struct Config * cfg;
	struct Screen * scr;
	S32 capW;
	S32 capH;
	S32 tileW;
	S32 tileH;
	S32 tileSize;
	S32 result;
};

struct NovaIPCState
{
	struct Process * childProc;
	struct MsgPort * childPort;
	struct MsgPort * replyPort;
	struct MsgPort * timerPort;
	struct VNCTimeRequest timerReq;
	struct Task * parentTask;
	S32 readyBit;
	S32 exitBit;
	S32 started;
	S32 cmdInFlight;
	S32 screenChanged;
	S32 fullRefresh;
	struct NovaCmdMsg cmdMsg;
};

static struct NovaIPCState s_ipc;

// --

static void
nova_ChildEntry ( void )
{
	struct MsgPort * port = (struct MsgPort *)AllocSysObjectTags ( ASOT_PORT, TAG_END );
	S32 running = TRUE;

	s_ipc.childPort = port;
	Signal ( s_ipc.parentTask, 1UL << s_ipc.readyBit );

	if ( !port )
	{
		Signal ( s_ipc.parentTask, 1UL << s_ipc.exitBit );
		return;
	}

	U32 portMask = 1UL << port->mp_SigBit;

	while ( running )
	{
		Wait ( portMask );

		struct NovaCmdMsg * m;
		while ( ( m = (struct NovaCmdMsg *)GetMsg ( port ) ) != NULL )
		{
			switch ( m->cmd )
			{
			case NOVA_CMD_INIT:
				m->result = nova_WorkerInit ( m->cfg );
				break;

			case NOVA_CMD_SETSCREEN:
				m->result = nova_WorkerSetScreen ( m->cfg, m->scr, m->capW, m->capH, m->tileW, m->tileH,
				                                   m->tileSize );
				break;

			case NOVA_CMD_STEP:
				m->result = nova_WorkerStep ( m->cfg, m->scr );
				break;

			case NOVA_CMD_QUIT:
				nova_WorkerFree ( m->cfg );
				m->result = TRUE;
				running = FALSE;
				break;

			default:
				m->result = FALSE;
				break;
			}

			ReplyMsg ( &m->msg );
		}
	}

	Forbid ();
	s_ipc.childPort = NULL;
	FreeSysObject ( ASOT_PORT, port );
	Signal ( s_ipc.parentTask, 1UL << s_ipc.exitBit );
}

// --

static S32
nova_PollInFlight ( void )
{
	if ( !s_ipc.cmdInFlight )
	{
		return TRUE;
	}

	if ( GetMsg ( s_ipc.replyPort ) == &s_ipc.cmdMsg.msg )
	{
		s_ipc.cmdInFlight = FALSE;
		return TRUE;
	}

	return FALSE;
}

// --

static S32
nova_SendAndWait ( U32 timeout_ms )
{
	U32 replyMask = 1UL << s_ipc.replyPort->mp_SigBit;
	U32 timerMask = 1UL << s_ipc.timerPort->mp_SigBit;

	s_ipc.cmdMsg.msg.mn_Node.ln_Type = NT_MESSAGE;
	s_ipc.cmdMsg.msg.mn_ReplyPort = s_ipc.replyPort;
	s_ipc.cmdMsg.msg.mn_Length = sizeof ( s_ipc.cmdMsg );

	PutMsg ( s_ipc.childPort, &s_ipc.cmdMsg.msg );

	s_ipc.timerReq.Request.io_Command = TR_ADDREQUEST;
	s_ipc.timerReq.Time.Seconds = timeout_ms / 1000UL;
	s_ipc.timerReq.Time.Microseconds = ( timeout_ms % 1000UL ) * 1000UL;
	SendIO ( (struct IORequest *)&s_ipc.timerReq );

	while ( TRUE )
	{
		U32 sigs = Wait ( replyMask | timerMask );

		if ( sigs & replyMask )
		{
			if ( GetMsg ( s_ipc.replyPort ) == &s_ipc.cmdMsg.msg )
			{
				if ( !CheckIO ( (struct IORequest *)&s_ipc.timerReq ) )
				{
					AbortIO ( (struct IORequest *)&s_ipc.timerReq );
				}
				WaitIO ( (struct IORequest *)&s_ipc.timerReq );
				SetSignal ( 0, timerMask );
				return TRUE;
			}
		}

		if ( sigs & timerMask )
		{
			WaitIO ( (struct IORequest *)&s_ipc.timerReq );
			SetSignal ( 0, timerMask );
			s_ipc.cmdInFlight = TRUE;
			return FALSE;
		}
	}
}

// --

S32
NovaDiff_Init ( struct Config * cfg )
{
	if ( s_ipc.started )
	{
		return TRUE;
	}

	memset ( &s_ipc, 0, sizeof ( s_ipc ) );
	s_ipc.readyBit = -1;
	s_ipc.exitBit = -1;

	s_ipc.replyPort = (struct MsgPort *)AllocSysObjectTags ( ASOT_PORT, TAG_END );
	s_ipc.timerPort = (struct MsgPort *)AllocSysObjectTags ( ASOT_PORT, TAG_END );
	s_ipc.readyBit = AllocSignal ( -1 );
	s_ipc.exitBit = AllocSignal ( -1 );

	if ( !s_ipc.replyPort || !s_ipc.timerPort || s_ipc.readyBit == -1 || s_ipc.exitBit == -1 || !TimerIOReq )
	{
		goto fail;
	}

	memcpy ( &s_ipc.timerReq, TimerIOReq, sizeof ( struct VNCTimeRequest ) );
	s_ipc.timerReq.Request.io_Message.mn_ReplyPort = s_ipc.timerPort;
	s_ipc.parentTask = FindTask ( NULL );

	s_ipc.childProc = CreateNewProcTags ( NP_Name, "rVNCd : NovaDiff Process", NP_Priority, PRI_STARTUP,
	                                      NP_Entry, nova_ChildEntry, NP_Child, TRUE, TAG_END );

	if ( !s_ipc.childProc )
	{
		goto fail;
	}

	Wait ( 1UL << s_ipc.readyBit );

	if ( !s_ipc.childPort )
	{
		Wait ( 1UL << s_ipc.exitBit );
		goto fail;
	}

	s_ipc.started = TRUE;

	s_ipc.cmdMsg.cmd = NOVA_CMD_INIT;
	s_ipc.cmdMsg.cfg = cfg;
	if ( !nova_SendAndWait ( 2000 ) )
	{
		Log_PrintF ( cfg, LOGTYPE_Warning,
		             "NovaDiff: init timed out (GrimReaper?), falling back to CPU diff until resumed" );
		return TRUE;
	}

	if ( !s_ipc.cmdMsg.result )
	{
		NovaDiff_Free ( cfg );
		return FALSE;
	}

	return TRUE;

fail:
	if ( s_ipc.readyBit != -1 )
	{
		FreeSignal ( s_ipc.readyBit );
	}
	if ( s_ipc.exitBit != -1 )
	{
		FreeSignal ( s_ipc.exitBit );
	}
	if ( s_ipc.timerPort )
	{
		FreeSysObject ( ASOT_PORT, s_ipc.timerPort );
	}
	if ( s_ipc.replyPort )
	{
		FreeSysObject ( ASOT_PORT, s_ipc.replyPort );
	}
	memset ( &s_ipc, 0, sizeof ( s_ipc ) );
	return FALSE;
}

// --

void
NovaDiff_Free ( struct Config * cfg )
{
	if ( !s_ipc.started )
	{
		return;
	}

	// Join any submitted command before freeing shared configuration or ports.
	if ( s_ipc.cmdInFlight )
	{
		WaitPort ( s_ipc.replyPort );

		nova_PollInFlight ();
	}

	if ( s_ipc.childPort )
	{
		s_ipc.cmdMsg.cmd = NOVA_CMD_QUIT;
		s_ipc.cmdMsg.cfg = cfg;
		s_ipc.cmdMsg.msg.mn_Node.ln_Type = NT_MESSAGE;
		s_ipc.cmdMsg.msg.mn_ReplyPort = s_ipc.replyPort;
		s_ipc.cmdMsg.msg.mn_Length = sizeof ( s_ipc.cmdMsg );
		PutMsg ( s_ipc.childPort, &s_ipc.cmdMsg.msg );
		WaitPort ( s_ipc.replyPort );
		GetMsg ( s_ipc.replyPort );
	}

	Wait ( 1UL << s_ipc.exitBit );

	if ( s_ipc.readyBit != -1 )
	{
		FreeSignal ( s_ipc.readyBit );
	}
	if ( s_ipc.exitBit != -1 )
	{
		FreeSignal ( s_ipc.exitBit );
	}
	if ( s_ipc.timerPort )
	{
		FreeSysObject ( ASOT_PORT, s_ipc.timerPort );
	}
	if ( s_ipc.replyPort )
	{
		FreeSysObject ( ASOT_PORT, s_ipc.replyPort );
	}
	memset ( &s_ipc, 0, sizeof ( s_ipc ) );
}

// --

void
NovaDiff_ScreenChanged ( void )
{
	s_ipc.screenChanged = TRUE;
	s_ipc.fullRefresh = TRUE;
}

// --

S32
NovaDiff_Step ( struct Config * cfg )
{
	struct Screen * scr;

	if ( ( !s_ipc.started ) || ( !nova_PollInFlight () ) )
	{
		return ( FALSE );
	}

	scr = cfg->GfxRead_Screen_Adr;

	if ( s_ipc.screenChanged )
	{
		s_ipc.screenChanged = FALSE;
		s_ipc.cmdMsg.cmd = NOVA_CMD_SETSCREEN;
		s_ipc.cmdMsg.cfg = cfg;
		s_ipc.cmdMsg.scr = scr;
		s_ipc.cmdMsg.capW = ( cfg->GfxRead_Screen_ViewMode == VIEWMODE_View ) ? cfg->GfxRead_Screen_ViewWidth
		                                                                      : cfg->GfxRead_Screen_PageWidth;
		s_ipc.cmdMsg.capH = ( cfg->GfxRead_Screen_ViewMode == VIEWMODE_View )
		                        ? cfg->GfxRead_Screen_ViewHeight
		                        : cfg->GfxRead_Screen_PageHeight;
		s_ipc.cmdMsg.tileW = cfg->GfxRead_Screen_TileWidth;
		s_ipc.cmdMsg.tileH = cfg->GfxRead_Screen_TileHeight;
		s_ipc.cmdMsg.tileSize = cfg->GfxRead_Screen_TileSize;

		if ( !nova_SendAndWait ( 200 ) )
		{
			Log_PrintF ( cfg, LOGTYPE_Warning, "NovaDiff: screen setup timed out, using CPU capture" );

			return ( FALSE );
		}
	}

	s_ipc.cmdMsg.cmd = NOVA_CMD_STEP;
	s_ipc.cmdMsg.cfg = cfg;
	s_ipc.cmdMsg.scr = scr;

	if ( !nova_SendAndWait ( 100 ) )
	{
		s_ipc.fullRefresh = TRUE;

		Log_PrintF ( cfg, LOGTYPE_Warning, "NovaDiff: frame timed out, using CPU capture" );

		return ( FALSE );
	}

	if ( !s_ipc.cmdMsg.result )
	{
		s_ipc.fullRefresh = TRUE;

		return ( FALSE );
	}

	nova_ApplySnapshot ( cfg, s_ipc.fullRefresh );

	s_ipc.fullRefresh = FALSE;

	return ( TRUE );
}

#endif
