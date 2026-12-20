# rVNCd – Amiga VNC Server

rVNCd is a native VNC server for **AmigaOS 4**, with ongoing work to support
AmigaOS 3 and multiple graphics systems.

The goal of rVNCd is to provide a fast, flexible, and Amiga-friendly VNC
implementation with minimal overhead and good compatibility with existing
VNC clients.

The server waits for you to start it from the GUI by default. To start
listening when rVNCd launches, set `AutoStart = 1` in the `[SERVER]` section
of `rVNCd.config`.

Run `make -f makefile_archive` with `lha` on your `PATH` to build
`rVNCd.lha` with the `rVNCd` executable, its `rVNCd.info` icon,
the ARexx example, and documentation. Pass `GFX=P96` to package Picasso96
on AmigaOS 4, or `SYS=AOS3` to build `rVNCd_aos3.lha`.
For a startup configuration, copy the included `rVNCd.Config_example`
to `rVNCd.config` beside the executable. An explicit `--config` path
must be readable. rVNCd serves one viewer at a time.

AmigaOS 3 defaults to Picasso96 and MUI. MUI provides start and stop controls
and **Windows → Session Info** for tile counts. It reads settings from the
startup file. A headless build needs `AutoStart = 1` and uses `CX=0`.
On AmigaOS 3, use `Break <process-number> D` to stop the headless server.
The AmigaOS 4 archive enables standalone ARexx and registers rVNCd with
the AmigaOS Application Library. ReAction responds to Hide, Unhide,
Bring to Front, and Quit.

### ReAction feature settings

| Page | Controls |
| --- | --- |
| **Access** | Require TLS, choose the certificate and private key, and allow remote reboot. |
| **Media** | Choose the shared directory and enable each audio direction. |
| **Framebuffer** | Enable RRE, CopyRect, Hextile, Zlib, TRLE, ZRLE, Tight, JPEG in Tight, Rich Cursor, DesktopSize, and LastRect. |
| **Server** | Set the port, name, password, RFB 3.3/3.7/3.8, and **Shader Region Detection**. |

Use **Settings → Save Settings** to retain changes. Take the server offline
and back online to apply them. Shell variables, when set, still override
their matching GUI settings. Either TLS path variable also requires TLS
even when the GUI checkbox is clear.

The server's **DesktopSize** setting controls whether local display-size
changes are reported to viewers. The Amiga controls the screen mode and
rVNCd declines viewer resize requests. On AmigaOS 4 with zlib, the
clipboard settings also apply to negotiated Extended Clipboard text.

---

## Supported VNC Protocols

- VNC protocol **v3.3**
- VNC protocol **v3.7**
- VNC protocol **v3.8**

---

## Authentication

- **None**
  - No authentication required

- **d3des**
  - Weak 8-byte DES-based password (VNC compatible)
  - AmigaOS 4 uses system entropy for the challenge. Classic AmigaOS 3
    still uses the legacy challenge generator.
  - It is recommended to use the built-in **IP list** for security

The AmigaOS 4 archive supports certificate-based VeNCrypt X509Vnc and
X509None over RFB 3.8. To use it, install AmiSSL v6, open **Access**, enable
**Require VeNCrypt TLS**, and select the PEM certificate chain and private key.
Shell and headless setups can use `RVNCD_TLS_CERT` and `RVNCD_TLS_KEY`.
Configure a VNC password to select X509Vnc.

When building the archive, set `AMISSL_CFLAGS` to the AmiSSL SDK include
directory if the headers are outside the compiler's include path.
`TLS=0` builds an archive without AmiSSL support.

---

## Supported Encodings

- **Raw**
  - Uncompressed raw pixel data

- **ZLIB**
  - Raw data compressed using zlib. Requires building with `ZLIB=1`.

- **CopyRect**
  - Reuses an identical tile from an earlier framebuffer update when available.

- **Hextile and TRLE**
  - Encode solid and raw subtiles without a compression library.

- **ZRLE and Tight**
  - Zlib-compressed rectangles and Tight PNG require `ZLIB=1` on AmigaOS 4.
  - Tight supports solid fill, copy, palette and gradient filters, and client-requested
    compression levels. It can also send Tight PNG or uncompressed Tight data when
    the viewer advertises the corresponding extension. AmigaOS 3 supports
    Tight without zlib with compatible viewers.
  - Tight JPEG uses the optional native `jpeg.library` 6.2 from OS4Depot.
    Copy the library from the archive's `usr/Libs` directory to `LIBS:`
    and restart rVNCd. Without it, Tight uses lossless encoding.
    [OS4Depot jpeg.library](https://os4depot.net/?file=library%2Fmisc%2Fjpeg_lib.lha&function=showfile)

- **RRE and CoRRE**
  - Efficient for areas with large regions of the same color  
    (e.g. Shell windows, solid Workbench backdrops)

- **LastRect** *(added in v1.42)*
  - Used to properly terminate framebuffer updates when supported by the client

- **DesktopSize**
  - Reports changed framebuffer dimensions to clients that advertise support.

---

## Cursor Support

- **RichCursor**
  - Cursor image is sent to the client
  - Client handles cursor drawing
  - Custom cursor image up to **64×64 pixels** supported

---

## Graphics Support

- Selected **TrueColor** modes, depending on the graphics backend
- No support for CLUT / pen-based screen modes

The server supports:
- Full screen updates
- Partial updates (only changed areas)

Tile comparison and update logic has been optimized to reduce bandwidth usage.

Shader-Based Dirty Region Detection (Warp3D Nova)
------------------------------------------------

On AmigaOS 4, rVNCd includes an optional GPU-accelerated dirty region detector
(NovaDiff) that offloads frame-to-frame tile comparison to Warp3D Nova
instead of scanning the entire framebuffer on the CPU.

How it works:
1. The current screen is copied in VRAM via BltBitMap into one of two
   offscreen RTG BitMaps and bound directly to texture units 0 and 1 via
   BindBitMapAsTexture().
2. Pass 1 (TileCompare.frag) compares the current and previous frame BitMaps
   in 8x8 pixel blocks into an offscreen render-target texture.
3. Pass 2 (TileReduce.frag) reduces those block flags into one byte per
   VNC tile (tileW x tileH), which is read back to the CPU so only dirty
   tiles are fetched and encoded.
4. NovaDiff runs inside a dedicated child process ("rVNCd : NovaDiff Process")
   with a short timeout. If it does not reply in time (for example, if
   GrimReaper suspends it), rVNCd automatically falls back to CPU strip
   diffing so the VNC session remains responsive.
5. When disabled or unavailable, rVNCd automatically uses the CPU strip/tile
   comparison path.

Known Issue with W3DN_GCN.library V54.20 (GrimReaper DSI):
- W3DN_GCN.library V54.20 (RadeonRX / RadeonHD) may trigger a DSI
  (GetBitMapAttr(NULL, BMA_PIXELFORMAT)) when BindBitMapAsTexture() is used
  with render-to-texture.
- Because NovaDiff runs in its own child process with CPU fallback, the VNC
  screen keeps updating while GrimReaper is shown. You can click "Ignore DSI"
  remotely in GrimReaper, and NovaDiff will immediately resume running at
  full GPU-accelerated speed.

Configuration:
- Enable Shader Region Detection on the Server page (or set
  ShaderRegionDetect = 1 in [SERVER] in rVNCd.config).
- Disabled (0) by default.
- Toggling Shader Region Detection on in the GUI validates all system
  requirements before enabling it and reports an error requester if any
  prerequisite is missing.

Requirements:
- AmigaOS 4 with graphics.library v54+ (GFX=GFX54 build).
- Warp3DNova.library (main interface v1) and a compatible GPU driver
  (e.g., W3DN_GCN.library on RadeonHD SI / RadeonRX).
- GPU Capabilities:
  - W3DN_Q_RENDERTOTEXTURE
  - W3DN_Q_BITMAPASTEXTURE
  - W3DN_Q_MAXTEXUNITS >= 2
  - SPIR-V shader & pipeline support (Fullscreen.vert, TileCompare.frag,
    TileReduce.frag)
  - Renderable RTG BitMap allocation (AllocBitMapTags with
    BMATags_Displayable returning a non-zero BMA_PIXELFORMAT)
- Build-time: glslangValidator (glslang-tools) to regenerate
  gfx_nova/nova_shaders.h if the .vert / .frag shaders are modified.

---

## Clipboard Support

- Clipboard text transfer **both directions**
- Text transfers are limited to 16 MiB
- Uses an Amiga clipboard hook
- Detects **Amiga + C** automatically

---

## Mouse Support

- Left, Middle, Right mouse buttons
- Vertical and horizontal wheel support on AmigaOS 4

---

## Keyboard Handling

- Keyboard input supported
- Remote reboot requires a configured VNC password and **Allow remote
  reboot** on the Access page or `SetEnv RVNCD_ALLOW_REBOOT 1`. It is
  disabled by default.

---

## File Sharing and Audio

AmigaOS 4 rVNCd can share one directory with AmigaOS 4 rVNCc over RFB 3.8.
Configure a VNC password and select an existing directory on the Media
page. Shell and headless setups can set `RVNCD_SHARE_DIR`. The viewer can
list, upload, and download regular files in that directory. Transfers
preserve existing files. The share is disabled by default.

Use the Media page to stream the server's audio input to the viewer or
play the viewer's audio at the server. The matching Shell variables are
`RVNCD_AUDIO_SEND` and `RVNCD_AUDIO_RECEIVE`. Both options are off by
default. Each direction tries
`usb2audio.device` before AHI unit 0. Desktop sound requires a loopback
input exposed by the selected audio device.

### System beeps

- **Bell / Beep forwarding** *(added in v1.42)*
- On AmigaOS 4, Intuition’s `DisplayBeep()` is patched so beeps are sent to the VNC client

---

## GUI, ARexx and Commodity

- Simple GUI for controlling the server
- ARexx interface
- Commodity support for easy access and control

---
