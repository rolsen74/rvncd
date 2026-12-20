# rVNCd process lifecycle review

## Findings

- **High.** NetSend can decrement `UserCount` without having incremented it. Either initial buffer allocation can fail before the increment, but the worker still enters teardown and decrements the counter. Starting from zero leaves the count at −1, so later checks for zero clients and the last disconnect give the wrong result. [Allocation and registration](src/_Net_Send.c#L343) · [Teardown](src/_Net_Send.c#L563) · [Failure path](src/_Net_Send.c#L701)
- **High.** NetSend can exit on a client disconnect while the server is registering a stop request. The worker reads `NetSend_Exit` and clears `NetSend_Task` without synchronizing with the requester. A host-side test ran the stop routine with a simulated disconnect at this point and observed a signal to the cleared task pointer. [Worker transition](src/_Net_Send.c#L694) · [Stop request and retry](src/_Net_Send.c#L826)
- **Medium.** NetRead, GfxRead, WatchDog, and ShellBuf also retry stop signals using their task pointers without checking whether the worker has cleared them. A worker still in cleanup at the retry boundary can therefore receive a signal through a null pointer. The listener's stop routine already guards this case. [NetRead](src/_Net_Read.c#L781) · [GfxRead](src/_Gfx_Read.c#L1031) · [WatchDog](src/_WatchDog.c#L318) · [ShellBuf](src/Shell_Process.c#L275) · [Listener](src/Server.c#L833)

## Process inventory

The source check found six worker processes. For each worker it verified the order of startup, running, stop transition, cleanup, the final stopped state, and acknowledgement. This check examines the lifecycle code and cannot establish that every blocking operation will return on AmigaOS.

| Worker | Started by | Stopped by |
| --- | --- | --- |
| ShellBuf | Application startup | Application shutdown or startup rollback |
| Server | Application autostart, GUI, or ARexx | Stop Server, restart, or application shutdown |
| GfxRead | Server initialization | Server cleanup |
| NetSend | Listener after accepting a client | Session end or server cleanup |
| NetRead | NetSend initialization | NetSend cleanup |
| WatchDog | NetSend initialization when enabled | NetSend cleanup |

The application owns the workers through the main loop and teardown. [Application lifecycle](src/rVNCd.c#L265)

## Runtime verification

The AmigaOS 4.1 QEMU guest ran the executable from `rVNCd.lha` with the send watchdog enabled. It accepted an authenticated VNC session, then accepted a second after the first disconnected. ARexx Stop closed the active connection and listener. ARexx Start reopened the listener and accepted a new authenticated session. ARexx Quit closed the active connection and listener, and the guest shell printed the exit marker after application cleanup returned.

Both release archives passed `lha t`. The AmigaOS 3 runtime and native startup failure paths remain unverified.

## Fix verification

NetSend now records whether startup added the client to `UserCount` and decrements only for a registered client. A host-side test exercised both initial allocation failures, a failure after registration, and normal cleanup. Each case restored the client count and released the allocated buffers. [NetSend startup and cleanup](src/_Net_Send.c#L299)

All six workers now use the same stop and cleanup routines. The stop requester registers its completion waiter under the same scheduler protection the worker uses to clear its task pointer. Retry signals require a live pointer. Host-side tests covered joining cleanup already in progress, skipping a cleared pointer, and retrying a live task. [Stop and cleanup routines](src/Server.c#L795)

Both archives were rebuilt and passed `lha t`. The rebuilt AmigaOS 4.1 executable passed the watchdog-enabled disconnect, reconnect, Stop, Start, and Quit sequence in QEMU. The guest shell confirmed that application cleanup returned. AmigaOS 3 runtime testing remains open.
