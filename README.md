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


### AmigaOS 3 compression build

Supply an unpacked, unconfigured zlib source directory to build the classic
archive with Zlib, ZRLE, compressed Tight, TightPNG, and Extended Clipboard.
The build links the in-memory zlib code into the executable.

```sh
make -f makefile_archive SYS=AOS3 ZLIB_SRC=/path/to/zlib
```

A standalone classic build without `ZLIB_SRC` supports Tight Without Zlib
and classic clipboard text. Pass `ZLIB=0` to package that build. On
AmigaOS 4, compressed encodings and Extended Clipboard use the system's
`z.library`.

| Feature | AmigaOS 3 | AmigaOS 4 |
| --- | --- | --- |
| Compressed framebuffer and Extended Clipboard | Build with `ZLIB_SRC` | `z.library` |
| Vertical and horizontal wheel | NewMouse-compatible applications | Native wheel events |
| Tight JPEG | Unavailable | Optional `jpeg.library` |
| VeNCrypt TLS | Unavailable | AmiSSL v6 |
| rVNC sharing, UltraVNC file transfer and audio | Unavailable | Supported |
| System bell forwarding | Unavailable | Intuition beep hook |
| Desktop controls | MUI and configuration file | ReAction and Application Library |

On AmigaOS 4, enable **Multicore Enabled** in ReAction or set
`MulticoreEnabled = 1` under `[SERVER]` to opt into parallel screen tile
comparison. Restart the server to apply the setting. The server uses its
single-task capture path when it cannot start at least two workers.

### ReAction feature settings

| Page | Controls |
| --- | --- |
| **Access** | Require TLS, choose the certificate and private key, and allow remote reboot. |
| **Media** | Choose the shared directory and enable each audio direction. |
| **Framebuffer** | Enable RRE, CopyRect, Hextile, Zlib, TRLE, ZRLE, Tight, JPEG in Tight, Rich Cursor, DesktopSize, and LastRect. |
| **Server** | Set the port, name, and password, and enable RFB 3.3, 3.7, 3.8, and multicore capture. |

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
  - Zlib-compressed rectangles and Tight PNG require a zlib-enabled build.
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

### Experimental Warp3D Nova capture

For an AmigaOS 4 Graphics v54 build, install the Warp3D Nova SDK and add its
include directory when packaging an experimental build.

```sh
make -f makefile_archive SYS=AOS4 NOVA=1 NOVA_CFLAGS=-I/path/to/nova/include
```

Enable **Shader Region Detection** on the ReAction Server page or set
`ShaderRegionDetect = 1` under `[SERVER]`, then restart the server. CPU
capture remains the default. The graphics reader falls back to CPU capture
after a GPU command times out and refreshes the framebuffer when GPU capture
resumes. A graphics command still running at shutdown must return before
rVNCd can release its resources. The feature branch reports that the
W3DN_GCN.library V54.20 driver can fault during bitmap texture rendering.

---

## Clipboard Support

- Clipboard text transfer **both directions**
- Text transfers are limited to 16 MiB
- Uses an Amiga clipboard hook
- Detects **Amiga + C** automatically

---

## Mouse Support

- Left, Middle, Right mouse buttons
- Vertical and horizontal wheel support. AmigaOS 3 uses NewMouse raw-key events.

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
