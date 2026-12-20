# Bug Report: `W3DN_GCN.library` V54.20 DSI (`GetBitMapAttr(NULL, BMA_PIXELFORMAT)`) with `BindBitMapAsTexture()`

**To:** Warp3D Nova / `W3DN_GCN.library` Maintainer  
**Subject:** `W3DN_GCN.library` V54.20 DSI (`0x80000003`) in `GetBitMapAttr(NULL, BMA_PIXELFORMAT)` when using `BindBitMapAsTexture()` with Render-to-Texture  

---

## 1. Environment
- **Hardware:** AmigaOne X5000/20 (Freescale P5020 e5500, 2000 MHz, 2 GB RAM)
- **GPU:** AMD Radeon RX (PCI Vendor `0x1002`, Device `0x67DF`)
- **System / Driver Versions (from GrimReaper):**
  - `Warp3DNova.library` V54.20
  - `W3DN_GCN.library` V54.20
  - `RadeonRX.chip` V2.23
  - `graphics.library` V54.260 (`graphics.library.kmod`)
  - `rtg.library` V54.90
  - `exec.library` V54.100

---

## 2. Summary
When using `BindBitMapAsTexture()` with offscreen RTG `BitMap`s (allocated via `AllocBitMapTags(..., BMATags_Friend, scr->RastPort.BitMap, BMATags_Displayable, TRUE, TAG_DONE)`) across two texture units (`0` and `1`) in a `W3DN_Q_RENDERTOTEXTURE` pass, `W3DN_CreateContextTags()`, `BindBitMapAsTexture()`, `DrawElements()`, and `Submit()` all return `W3DNEC_SUCCESS` (`0`), but `W3DN_GCN.library` (`section 0 @ 0xEFC0`) subsequently calls:

```c
IGraphics->GetBitMapAttr(NULL, BMA_PIXELFORMAT);
```

This causes a `0x80000003` DSI inside `graphics.library.kmod+0x0000ffac` (`lhz r8, 6(r4)` at `0x01CCFF2C`, `DAR = 0x00000007`).

---

## 3. Crash Details (GrimReaper)

### Register & Instruction Evidence
- **IP:** `0x01CCFF2C` (`graphics.library.kmod+0x0000ffac`)
- **Instruction:** `01ccff2c: a1040006  lhz r8,6(r4)`
- **DAR:** `0x00000007` (`NULL` + offset `6` / `bm->Rows`)
- **Key GPRs at trap:**
  - `GPR 3`: `0x6FFFF800` (`IGraphics`)
  - `GPR 4`: `0x00000000` (`NULL` `struct BitMap *`)
  - `GPR 5`: `0x00000013` (`19` = `BMA_PIXELFORMAT`)

### Stack Trace
```text
native kernel module graphics.library.kmod+0x0000ffac
module LIBS:Warp3DNova/W3DN_GCN.library (section 0 @ 0xEFC0)
module <caller>
```

---

## 4. What Was Tested & Isolated

We isolated the issue with a minimal standalone test (`_w3dn_test_fbo2`) on the X5000/20:

1. **Context creation:**
   - `W3DN_CreateContextTags(&err, W3DNTag_Screen, NULL, W3DNTag_ReqFeature, W3DN_Q_RENDERTOTEXTURE, W3DNTag_ReqFeature, W3DN_Q_BITMAPASTEXTURE, W3DNTag_ReqFeature, W3DN_Q_MAXTEXUNITS, W3DNTag_Min, 2, TAG_DONE)` → succeeds (`err = 0`).
2. **Offscreen BitMaps & explicit FBO:**
   - `bm0 = AllocBitMapTags(256, 256, 0, BMATags_Friend, scr->RastPort.BitMap, BMATags_Displayable, TRUE, TAG_DONE)` (verified `GetBitMapAttr(bm0, BMA_PIXELFORMAT) != 0`).
   - `bm1 = AllocBitMapTags(256, 256, 0, BMATags_Friend, scr->RastPort.BitMap, BMATags_Displayable, TRUE, TAG_DONE)` (verified `GetBitMapAttr(bm1, BMA_PIXELFORMAT) != 0`).
   - Explicit FBO created with `CreateFrameBuffer(&err)` and bound to a `W3DN_Texture *` (`W3DNPF_RGBA`, `W3DNEF_UINT8`) via `FBBindBufferTags(fb, W3DN_FB_COLOUR_BUFFER_0, W3DNTag_Texture, rtTex, TAG_DONE)` (no `NULL` default framebuffer, no depth/stencil attachment).
3. **Texture binding & draw:**
   - `BindBitMapAsTexture(NULL, 0, bm0, samp)` → `W3DNEC_SUCCESS` (`0`)
   - `BindBitMapAsTexture(NULL, 1, bm1, samp)` → `W3DNEC_SUCCESS` (`0`)
   - `DrawElements(NULL, W3DN_PRIM_TRIANGLES, 0, 6, vbo, 1)` → `W3DNEC_SUCCESS` (`0`)
   - `Submit(&err)` → returns a valid `submitID` (`err = 0`)
4. **Result:**
   - Even with explicit `CreateFrameBuffer()` + `SetRenderTarget()` + `W3DNTag_Texture` render target (and no depth buffer), the test still hit the exact same `0x80000003` DSI in `W3DN_GCN.library` (`0xEFC0`) → `graphics.library.kmod+0xFFAC` (`GetBitMapAttr(NULL, BMA_PIXELFORMAT)`).

### Control Test (Workaround Verification)
Replacing **only** `BindBitMapAsTexture()` with `CreateTexture()` + `TexUpdateImage()` + `BindTexture()`—while keeping the exact same `W3DN_CreateContextTags`, explicit `CreateFrameBuffer()`, `SetRenderTarget()`, `W3DN_VertexBuffer`, `W3DN_DataBuffer`, SPIR-V shaders, and `DrawElements()` calls—runs cleanly with **no crash**.

---

## 5. Minimal Reproducer (C)

```c
#include <stdio.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include <proto/Warp3DNova.h>
#undef W3DN_CreateContextTags

/* Requires a vertex shader (pos at location 0) and a fragment shader
 * sampling two sampler2D bindings at binding = 0 and binding = 1, plus
 * a uniform block at binding = 0. */

int main(void) {
    struct Library *base = IExec->OpenLibrary("Warp3DNova.library", 0);
    struct Warp3DNovaIFace *iw =
        (struct Warp3DNovaIFace *)IExec->GetInterface(base, "main", 1, NULL);
    W3DN_ErrorCode err = 0;
    struct Screen *scr = IIntuition->LockPubScreen(NULL);
    if (!iw || !scr) return 1;

    W3DN_Context *ctx = iw->W3DN_CreateContextTags(&err,
        W3DNTag_Screen, NULL,
        W3DNTag_ReqFeature, W3DN_Q_RENDERTOTEXTURE,
        W3DNTag_ReqFeature, W3DN_Q_BITMAPASTEXTURE,
        W3DNTag_ReqFeature, W3DN_Q_MAXTEXUNITS, W3DNTag_Min, 2,
        TAG_DONE);
    if (!ctx) return 1;

    struct BitMap *bm0 = IGraphics->AllocBitMapTags(256, 256, 0,
        BMATags_Friend, scr->RastPort.BitMap,
        BMATags_Displayable, TRUE, TAG_DONE);
    struct BitMap *bm1 = IGraphics->AllocBitMapTags(256, 256, 0,
        BMATags_Friend, scr->RastPort.BitMap,
        BMATags_Displayable, TRUE, TAG_DONE);
    IGraphics->BltBitMap(scr->RastPort.BitMap, 0, 0, bm0, 0, 0, 256, 256, 0xC0, 0xFF, NULL);
    IGraphics->BltBitMap(scr->RastPort.BitMap, 0, 0, bm1, 0, 0, 256, 256, 0xC0, 0xFF, NULL);

    W3DN_Texture *rtTex = ctx->CreateTexture(&err, W3DN_TEXTURE_2D,
        W3DNPF_RGBA, W3DNEF_UINT8, 32, 32, 1, FALSE, W3DN_STATIC_DRAW);
    W3DN_FrameBuffer *fb = ctx->CreateFrameBuffer(&err);
    ctx->FBBindBufferTags(fb, W3DN_FB_COLOUR_BUFFER_0,
        W3DNTag_Texture, rtTex, TAG_DONE);

    /* Compile SPIR-V shaders & create pipeline, VBO, DBO, sampler ... */
    /* Bind shaders, VBO, DBO, sampler, then: */
    ctx->SetRenderTarget(NULL, fb);
    ctx->SetViewport(NULL, 0.0, 0.0, 32.0, 32.0, 0.0, 1.0);
    ctx->BindBitMapAsTexture(NULL, 0, bm0, samp);
    ctx->BindBitMapAsTexture(NULL, 1, bm1, samp);

    err = ctx->DrawElements(NULL, W3DN_PRIM_TRIANGLES, 0, 6, vbo, 1);
    uint32 sid = ctx->Submit(&err);
    if (sid) ctx->WaitDone(sid, 1000000); /* Crashes with DSI 0x80000003 */

    return 0;
}
```

---

## 6. Impact on Applications (`rVNCd`)
`rVNCd` uses a two-pass Warp3D Nova shader pipeline (`TileCompare.frag` + `TileReduce.frag`) to detect dirty screen regions on the GPU without reading the entire framebuffer (`2560×1440` ≈ 14.7 MB) over PCIe on the CPU. Because `BindBitMapAsTexture()` crashes in `W3DN_GCN.library` V54.20, the only working fallback (`ReadPixelArray()` → `TexUpdateImage()`) forces a ~30 MB/frame CPU/PCIe round-trip, negating the performance benefit of GPU-side dirty-region detection.

Fixing the `NULL` `BitMap *` dereference in `W3DN_GCN.library` (`0xEFC0`) when `BindBitMapAsTexture()` is used across texture units with offscreen RTG `BitMap`s would enable true zero-copy `BitMap`-as-texture shader processing on AmigaOS 4.
