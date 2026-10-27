# Project instructions

- Keep the application implementation in `main.py`, with clear protocol, shared-state, worker, GUI and entry-point sections. Tests may live in `tests/`.
- Use PyQt5. All serial, socket, port discovery, camera capture and JPEG processing must run in dedicated QThreads; never block the GUI on I/O or thread shutdown.
- UART is fixed at 115200 / 8N1. Validate XOR checksum and six finite angles. Preserve the documented protocol and the 500 ms control watchdog.
- The separate `--uart-move` screen uses `MOVE J0 J1 J2 J3 J4 J5 J6 J7 stepDelay\n`, seven bounded integer robotAngles and J2=J1. It must never mix NMEA DAT/HB/EMG into that UART. Its firmware stop behavior is not defined by this protocol. Do not send on connect/reconnect; cancel pending/debounced commands on disconnect. Realtime edits debounce 100 ms; explicit presets and reset send one full pose immediately.
- Keep the user's original HTML model embedded/compressed in `main.py`; apply the readable viewer extension at load, including the illustrative J7 gripper. Do not edit the source HTML outside this project. Check native WebGL + loopback UART in source and frozen MOVE smoke tests.
- Motion is latched off after watchdog/E-stop. Keep manual Slave rearm and latest-value mailboxes; never replay queued motion commands or clear E-stop on heartbeat.
- Keep Vietnamese user documentation and GUI text clear. Update README when wire protocols or operator flows change.
- Run the relevant protocol/integration tests. For GUI or packaging changes, also run GUI and frozen EXE smoke tests. Real UDP loopback tests require network access in a restricted sandbox.
- User explicitly requested: after completing changes, commit and push to `origin` on the private GitHub repo `hieu08012005/robot-6dof-controller`. Do not leave a finished commit unpushed. Do not store tokens, local environments, build output or logs in Git.
