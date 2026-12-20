# Tight encoding coverage

## Initial findings

rVNCd sends several valid Tight streams under RFB encoding 7. It omits two lossless filters and two related Tight modes.

| Mode | Server support |
| --- | --- |
| Fill | Sends one pixel value for a solid rectangle. |
| Basic with CopyFilter | Sends pixel data under the implicit CopyFilter. Uses one persistent zlib stream and sends payloads under 12 bytes directly. |
| Basic with PaletteFilter | Missing. Two-color rectangles and rectangles with up to 256 colors can use the current CopyFilter path, but the server does not emit palette indices. |
| Basic with GradientFilter | Missing. The encoder does not emit filtered color differences. |
| JPEG in Tight | Implemented for 32-bit true-color pixel formats with 24-bit depth and 8-bit RGB channels. It requires the JPEG setting, `jpeg.library`, and a client JPEG quality hint. RGB565 falls back to lossless encoding. |
| Tight without zlib | Missing. Extended uncompressed Basic mode is separate from the short-payload rule. The server does not recognize negotiation ID `-317`. |
| Tight PNG | Missing. The server does not recognize framebuffer encoding ID `-260`. |

The RFB spec permits a server to use one zlib stream. The current implementation uses stream 0 without sending stream-reset flags. It honors the standard JPEG quality hints `-32` through `-23` and initializes Tight with the default zlib level. It ignores the optional compression-level hints `-256` through `-247`. [Encoder](src/NewBuffer_Tiled.c#L110) · [Negotiation](src/NewEncoding_Msg.c#L175) · [Stream setup](sys_aos4/rVNCd_ZLib.c#L78) · [RFB specification](https://github.com/rfbproto/rfbproto/blob/master/rfbproto.rst#767tight-encoding) · [IANA encoding registry](https://www.iana.org/assignments/rfb/rfb.xhtml)

Tight currently requires an AmigaOS 4 build with zlib support. It also depends on the standalone Zlib setting at runtime because stream setup returns early when that setting is disabled, even if Tight is enabled. JPEG additionally requires `jpeg.library` at runtime. [Build options](makefile#L50) · [Stream setup](sys_aos4/rVNCd_ZLib.c#L78) · [JPEG library setup](src/NewBuffer_JPEG.c#L30)

A host-side check exercised the encoder's Fill, short Copy, and compressed Copy outputs. It also used a stub JPEG function to verify JPEG selection and the RGB565 fallback. This review did not exercise the native JPEG library or a live viewer.

## Implementation and verification

The server now sends both palette forms, GradientFilter, negotiated Tight without zlib, and Tight PNG. It honors the standard compression-level hints and resets the persistent Tight stream when its level changes. Tight, ZRLE, and standalone Zlib initialize independently. JPEG selection accepts RGB565 and other valid true-color 16-bit and 32-bit pixel formats. [Encoder](src/NewBuffer_Tiled.c#L87) · [Negotiation](src/NewEncoding_Msg.c#L78) · [Stream setup](sys_aos4/rVNCd_ZLib.c#L79)

Host checks decoded the output and compared it to the input pixels for Fill, short Copy, monochrome palettes with row padding, 256-color palettes, RGB and RGB565 gradients, both uncompressed Basic control forms, and RGB and RGB565 PNG. They also verified 16-bit PNG samples and chunk CRCs. A separate host build without zlib verified uncompressed Copy and Palette. JPEG selection used a stub.

The rebuilt AmigaOS 4 archive ran in QEMU with the standalone Zlib setting disabled. The test viewer received and decoded Tight Palette, Tight PNG, and Tight Without Zlib rectangles in the requested encoding order. It also resumed zlib-compressed Tight after changing the compression-level hint. Both rebuilt release archives passed `lha t`.

## Follow-up validation

- Native `jpeg.library` produced decodable JPEG rectangles in the AmigaOS 4.1 guest for 32-bit RGB and RGB565 under Tight and for 32-bit RGB under Tight PNG. Removing the JPEG quality hint on the same connection restored lossless PaletteFilter and GradientFilter rectangles. [JPEG selection](src/NewBuffer_Tiled.c#L483) · [JPEG library wrapper](src/NewBuffer_JPEG.c#L60)
- The host matrix produced 1,248 decodable rectangles across eight pixel formats, including indexed 8-bit color and RGB332, RGB565, RGB24, and RGB30 formats. It varied endian order, padded input rows, tile dimensions, color counts, and zlib levels. Mocked failure checks covered allocation, PNG staging, deflate, and stream reinitialization. The no-zlib build also sent Copy and Palette payloads. [Encoder](src/NewBuffer_Tiled.c#L88)
- The matrix observed 32 PNG fallbacks. Indexed non-solid rectangles use a different encoding because the PNG path takes true-color input. Four dense 256×256 RGB30 cases exceeded the per-tile PNG output capacity. The encoder returns a recoverable result in both cases and the sender tries the next encoding. [PNG capacity](src/NewBuffer_Tiled.c#L253) · [Encoding fallback](src/NewBuffer_Update_Tile_Fill.c#L167)
- Both archives passed `lha t` again. The AmigaOS 3 build and no-zlib host code were checked. AmigaOS 3 guest execution remains unverified.
