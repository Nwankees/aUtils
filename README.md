# aUtils

aUtils is a C++23 Windows CLI for USB device inspection and fast local file utilities. It currently detects USB devices from Windows metadata, with Android-specific capabilities currently in progress. It renders a descriptor-style view, monitors connect/disconnect events, indexes files in parallel, searches the index, and verifies file transfers.

## Run

```powershell
build\autils.exe
```

Running without arguments opens the interactive menu. Direct commands also work:

```powershell
build\autils.exe devices
build\autils.exe inspect
build\autils.exe monitor
build\autils.exe index .
build\autils.exe search name:README
build\autils.exe transfer README.md README.copy.md
```

## Features

- USB device discovery from Windows-visible metadata
- Capability detection for MTP, ADB, RNDIS, MIDI, vendor, and related interfaces
- Descriptor-style device tree output
- Device connect/disconnect monitoring
- Parallel file indexing with SHA-256 hashes
- JSON index stored in `.autils/index.json`
- Search by `name:`, `type:`, and `size>`
- Verified file copy with checkpoint support
- Timing and throughput output

## Notes

Phone storage shown in File Explorer through MTP is not a normal filesystem path, so indexing currently works on regular Windows paths such as `C:\...` or `D:\...`. I plan to implement Direct MTP storage browsing in the future.
