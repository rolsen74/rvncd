# LibVNCClient and UltraVNC Viewer compatibility

## Implemented

- rVNCd now negotiates CoRRE (encoding 4) using the existing RRE setting. Both RRE variants use cropped source coordinates, fall back to Raw when their payload would be larger, and track separate tile counts. [Negotiation](src/NewEncoding_Msg.c#L168) · [RRE encoder](src/NewBuffer_RRE_16.c)
- A host test exercised cropped RRE and CoRRE pixels, subrectangle coordinates, and buffer limits for 8-, 16-, and 32-bit input. LibVNCClient received and decoded both encoding IDs from the rebuilt AmigaOS 4 archive over a live connection.

## Remaining gaps

| Area | rVNCd coverage and gaps |
| --- | --- |
| Shared framebuffer encodings | Raw, CopyRect, RRE, CoRRE, Hextile, Zlib, Tight, TRLE, and ZRLE are implemented. Ultra/UltraZip, ZlibHex, ZYWRLE, and UltraVNC’s additional compressed encodings are absent. Both viewers can request supported alternatives. |
| Clipboard and file transfer | Standard text clipboard is supported. AmigaOS 4 builds with zlib also negotiate Extended Clipboard for text. AmigaOS 4 also supports UltraVNC V2 file listing, uploads, and downloads in the configured ShareDir. Native rich clipboard formats and recursive or delta file transfers remain open. |
| Cursor and display | RichCursor, DesktopSize, and single-display ExtendedDesktopSize are implemented. The server's DesktopSize setting controls layout reports. The Amiga owns the screen mode and the server rejects viewer resize requests. XCursor and multi-monitor layout negotiation remain open. |
| Connection options | The server offers standard VNC authentication and AmigaOS 4 VeNCrypt X509 modes. When an UltraVNC share is enabled, the viewer can negotiate the UltraVNC capability and then complete the configured authentication. UltraVNC DSM, MS-Logon, server-initiated reverse connections, and Repeater Mode II registration are absent. |
| LibVNC capability discovery | The server does not emit LibVNCServer’s SupportedMessages, SupportedEncodings, or ServerIdentity pseudo-rectangles. |

[rVNCd documentation](README.md) · [LibVNC protocol support](https://github.com/LibVNC/libvncserver#rfb-protocol-support-status) · [LibVNCClient capability requests](https://github.com/LibVNC/libvncserver/blob/LibVNCServer-0.9.15/src/libvncclient/rfbclient.c) · [UltraVNC viewer options](https://uvnc.com/docs/ultravnc-viewer/52-ultravnc-viewer-commandline-parameters.html) · [UltraVNC 1.8.3.2 release notes](https://uvnc.com/downloads/ultravnc/175-ultravnc-1-8-3-2.html)

Unknown client message types currently trigger a read of whatever data is available instead of parsing a known message length. An unsupported message can therefore consume a valid message queued after it. Any future viewer extensions need explicit handling and tests for message framing. [Client message dispatch](src/_VNC_v37.c#L20)

## Runtime verification

LibVNCClient 0.9.15 completed RFB 3.8 VNC-password sessions with Tight in 16-bit and 32-bit modes, ZRLE, Zlib, Hextile, RRE, and Raw. Packet capture confirmed each requested encoding and RichCursor. The RRE session also received Raw for tiles where RRE would be larger. The harness sent key and pointer events and a standard clipboard message and received a non-uniform framebuffer. AmigaOS clipboard contents were outside the test. A separate pass traced wire IDs for CoRRE and RRE on the rebuilt server.

LibVNCClient also established VeNCrypt 0.2 with X509Vnc (subtype 261), using the test certificate as its trust anchor, and decoded Tight rectangles over TLS.

UltraVNC Viewer 1.8.3.2, running under Wine, authenticated to rVNCd, read the desktop geometry, and sent its pixel format and encoding preferences. It stalled before sending a framebuffer update request. The same viewer and runtime stalled at the same stage against LibVNCServer 0.9.15. UltraVNC framebuffer rendering requires a test in a working Windows environment or a Wine setup that can render against the reference server.

Both release archives were rebuilt and passed `lha t`. AmigaOS 3 guest execution was outside these runtime tests.

## Server-controlled display and Extended Clipboard

The existing `[SERVER] DesktopSize` setting controls whether rVNCd reports the Amiga's display layout. ExtendedDesktopSize viewers receive a single-display layout and an explicit policy rejection for resize requests. The Amiga retains control of its screen mode. [Layout updates](src/NewBuffer_Update.c) · [Resize request framing](src/_VNC_C_UpdateRequest.c)

An AmigaOS 4 QEMU session received the 1280×720 layout, requested 640×480, received the policy rejection, and continued receiving pixels. Extended Clipboard text passed Caps, Notify, Request, Peek, and Provide round trips through the Amiga clipboard. The test also verified that a malformed zlib stream preserved clipboard contents and that legacy ClientCutText still worked. The clipboard bridge converts between UTF-8 on the wire and Latin-1 in the Amiga CHRS chunk. [Receive](src/_VNC_F_Clipboard.c) · [Send](src/_Net_Send_ClipBoard.c)

Both archives passed `lha t` after the display and clipboard changes.

## UltraVNC file transfer

AmigaOS 4 exposes the configured `ShareDir` as the viewer's `C:\` drive after password authentication. The V2 wire protocol supports listing regular files, downloading them, and uploading new files. Both raw and zlib-compressed upload packets are accepted. Uploads become visible after the declared bytes arrive and the transfer finishes. Cancellation and disconnect discard incomplete uploads. [Server implementation](sys_aos4/RFB_UltraFile.c) · [UltraVNC file transfer protocol](https://github.com/ultravnc/UltraVNC/blob/main/rfb/rfbproto.h)

The rebuilt AmigaOS 4 archive passed a QEMU wire test for security negotiation, directory entries, byte-for-byte transfers, and rejection of path traversal, overwrites, and incomplete uploads. UltraVNC Viewer 1.8.3.2 under Wine selected the UltraVNC security continuation and completed VNC authentication. Packet capture stopped at SetEncodings, before the viewer made any file-transfer request. Both release archives passed `lha t`.
