# Focus Guard

A minimal Windows desktop utility that helps you stay focused by clearing distracting background processes.

## What it does

- **Enable Focus Mode** — starts a background monitor that removes known distraction processes and keeps them from coming back.
- **Disable Focus Mode** — stops the monitor and attempts to restore the previous state by relaunching the managed application.
- **Exit** — asks for confirmation if Focus Mode is still on, then quits.

The UI is deliberately simple: one status line, one detail line, two buttons.

## Requirements

- Windows 7 or later (x64)
- MinGW-w64 (g++ 8+ recommended)
- `windres` (part of binutils, shipped with MinGW-w64)

## Build

From the project root:

```
windres app.rc -O coff -o app_res.o
g++ -g -static -mwindows -municode main.cpp ctrlman.cpp app_res.o -o FocusGuard.exe
```

If you use VS Code, `.vscode/tasks.json` is included. Press `Ctrl+Shift+B` and pick **build GUI (UAC, static)**.

### A note on UAC

`app.manifest` requests `requireAdministrator` so the program can terminate processes it does not own. If you only want to read the code or run it without UAC prompts, change the manifest to `asInvoker` — but process termination will be limited to processes owned by the current user.

## Project layout

```
main.cpp        window, buttons, state machine, monitor thread
ctrlman.h       declarations for process / path helpers
ctrlman.cpp     process enumeration, registry lookup, directory scan, relaunch
app.rc          embeds app.manifest as RT_MANIFEST
app.manifest    UAC elevation request
.vscode/        build task
```

## How it finds the managed application

When a process is terminated, its full path is recorded via `QueryFullProcessImageNameW`. On **Disable**, the program tries to relaunch it in this order:

1. The cached path from the last termination.
2. The `InstallLocation` from the uninstall registry key.
3. The service `ImagePath` entry.
4. A recursive scan of `C:\Program Files` and `C:\Program Files (x86)`.
5. A shallow scan of fixed drives.

If none of these succeed, the UI stays in the "On" state so you can retry.

## License

MIT. See LICENSE.

## Disclaimer

This software is provided for educational and personal productivity purposes. Use it at your own risk. The authors are not responsible for any consequences arising from its use, including violation of institutional policies.
