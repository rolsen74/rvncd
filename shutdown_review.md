# Server shutdown review

## Findings

- **High.** The server worker completed cleanup without publishing `PROCESS_Stopped`. A later Quit, Stop Server, or Restart Server could wait indefinitely for the worker to leave `PROCESS_Stopping`. Startup failures could leave it in `PROCESS_Starting` for the same reason. The worker now publishes `PROCESS_Stopped` after cleanup on both paths, before notifying the GUI and signaling the waiting task. [Worker teardown](src/Server.c#L675)
- **High.** The worker could clear its task pointer or read the shutdown waiter while the caller was registering that waiter. Stop registration and the worker's transition to `PROCESS_Stopping` now use the same scheduler protection. Retry signals use that protection and require a live task pointer. [Stop registration and retry](src/Server.c#L792)

## Verification

- A host-side harness exercised the stop routine with mocked Exec calls. It covered an already stopped server, a normal stop with delayed cleanup, a second stop after cleanup, and joining a shutdown already in progress. It also checked that the retry never signaled a cleared task pointer.
- The AmigaOS 4 and AmigaOS 3 release archives rebuilt and passed `lha t`.
- Native shutdown with an active VNC client remains unverified.
