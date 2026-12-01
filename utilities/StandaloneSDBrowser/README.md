# Standalone SD Browser for Cardputer ADV

A read-only local SD card browser, separate from the parent firmware. It does not start network services, execute files, or modify SD contents.

## Controls

- W/S or arrow keys: move selection.
- Enter: open a directory or view file details.
- Backspace/Delete/Esc: return to parent directory or exit details.
- F: edit a case-insensitive filename substring or extension filter; Enter applies, Esc cancels. Clear the filter to display all files. Directories remain visible.
- R: remount SD and refresh the current directory.

Lists are capped at 256 matching entries per directory; the display indicates truncation.

## Build

Use PlatformIO with the configuration in this directory:

```sh
pio run -d utilities/StandaloneSDBrowser
```

The GitHub Actions workflow builds only this standalone sketch and publishes an application binary on successful compilation. The app binary is not a full factory image. Do not flash it to offset 0x0. Verify compatibility with the installed launcher and partition layout before installation.

## Testing checklist

Test a FAT32 card, nested directories, empty folders, mixed case names, long names, filters with no matches, more than 256 entries, keyboard movement, and SD removal/remount. No hardware testing or successful firmware build has been confirmed yet.

Hardware references:
- https://docs.m5stack.com/en/arduino/m5cardputer/sdcard
- https://docs.m5stack.com/en/core/Cardputer-Adv
