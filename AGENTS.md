# Project instructions

- Keep the application implementation in `main.py`, with clear protocol, shared-state, worker, GUI and entry-point sections. Tests may live in `tests/`.
- Use PyQt5. All serial, socket, port discovery, camera capture and JPEG processing must run in dedicated QThreads; never block the GUI on I/O or thread shutdown.
- UART is fixed at 115200 / 8N1. Validate XOR checksum and six finite angles. Preserve the documented protocol and the 500 ms control watchdog.
- Motion is latched off after watchdog/E-stop. Keep manual Slave rearm and latest-value mailboxes; never replay queued motion commands or clear E-stop on heartbeat.
- Keep Vietnamese user documentation and GUI text clear. Update README when wire protocols or operator flows change.
- Run the relevant protocol/integration tests. For GUI or packaging changes, also run GUI and frozen EXE smoke tests. Real UDP loopback tests require network access in a restricted sandbox.
- User explicitly requested: after completing changes, commit and push to `origin` on the private GitHub repo `hieu08012005/robot-6dof-controller`. Do not leave a finished commit unpushed. Do not store tokens, local environments, build output or logs in Git.
