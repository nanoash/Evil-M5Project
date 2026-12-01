# Cardputer SD Browser

Standalone, read-only Arduino sketch for the M5Stack Cardputer ADV. It does not modify or launch any other firmware module.

## Controls
- J/K: move down/up
- Enter: open directory or view file metadata
- Del: parent directory or close details
- F: enter a case-insensitive filename filter, Enter to apply
- R: refresh the current directory

Folders remain visible when filtering. Folders sort before files, alphabetically within each group. The list is bounded to 256 matching entries to protect ESP32 memory. The browser does not write, execute, or serve files.

## Build status
Source only; not compiled or hardware-tested. Open CardputerSDBrowser.ino separately in Arduino IDE with the current M5Stack board package and M5Cardputer library supporting ADV. Use a separate sketch directory; do not combine this sketch with the upstream sketches. Board and SD pin references: https://docs.m5stack.com/en/core/Cardputer-Adv and https://docs.m5stack.com/en/arduino/m5cardputer/sdcard .

## Acceptance checks
Use a spare FAT32 SD card. Confirm empty folders, nested navigation, long filenames, case-insensitive filtering, folder visibility while filtering, root back navigation, missing SD handling, and large-directory limit. Verify no files change. A firmware binary and Launcher-compatible packaging require a successful build and testing.
