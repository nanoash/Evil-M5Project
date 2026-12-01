# SD File Browser (Cardputer ADV)

A standalone, local, read-only SD card browsing sketch. It does not modify the main firmware, network features, or existing files.

## Controls

| Key | Action |
|---|---|
| J / K | Move down / up |
| Enter | Open highlighted directory |
| H or Backspace | Go to parent directory |
| F | Cycle All, TXT, MD, HTML, JSON, CSV, BIN filters |
| R | Refresh directory or retry mounting |

Directories remain visible with every filter. Entries are sorted folders-first, case-insensitively. Selected files show size; the current path appears at the top. Listings are capped at 512 matching entries per directory; narrow the filter or use smaller folders when the limit is shown.

## Build

Open `SDFileBrowser.ino` independently in Arduino IDE, select Cardputer ADV with an up-to-date M5Stack board package and M5Cardputer library, and compile. The SD SPI pin assignment follows M5Stack's Cardputer ADV documentation (SCK 40, MISO 39, MOSI 14, CS 12). Use a FAT32 card. Do not flash a bare application binary at address zero; use the appropriate installer or board upload procedure.

## Hardware validation (pending)

- Verify startup and mounting with a FAT32 card.
- Browse three nested folders and return to root.
- Confirm folders remain visible when filtering `.html` and mixed-case extensions.
- Verify alphabetical order, long-name clipping, empty folders, and the entry cap.
- Confirm card contents remain unchanged after browsing.

This sketch has not been compiled or tested on hardware in this session. It is not an integrated file picker or a ready-to-flash binary.
