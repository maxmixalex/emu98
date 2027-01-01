# Emu98 0.3.0 “Aperture”

This version brings the GIII workbench to main. The fx-9750GIII (default,
Sakura Pink and white), fx-9860GIII and Graph 35+E II use their native board
descriptors. See [GIII setup](giii-development.md) for the supported 3.50 and
3.71 images, CLI image preparation, USB storage and exam-mode controls.

## Desktop

- **Tools > Program editor** opens Casio BASIC, MicroPython and Lua in tabs,
  including files opened from storage. The Python workspace follows the
  calculator interpreter through calls, line stops and exceptions.
- [Lua 5.4 scripts](manual/lua.en.md) support key input, emulated time,
  CPU and memory inspection, display checks and assertions. Choose the
  current calculator or an isolated copy for each run. The Lua scripts
  panel shows progress, output, pause and stop controls.
- Copy, paste and import share conflict choices for files and folders.
  Storage verification after a VHD edit checks the modified sectors and
  compares files against the calculator's post-ejection storage.

- The seven localized skin groups separate classic, SH3, SH4 and GIII models.
  The CG and two ClassPad groups are reserved. The direction pad uses the same
  geometry for pointer input and highlighting.
- The screen follows the native contrast control. Palette blending approximates
  the LCD response. Raw VRAM, frame hashes and monochrome dumps stay unchanged.
- Use **Tools > Lua scripts** to record input or execute a saved script.
  **Emulation > Exit examination
  mode** restores pre-exam data on SH4A GII and GIII. See [the workbench guide](desktop-workbench.md).
- Drop native files including G1M onto a running calculator to open the
  import preview. GII storage management can also export live main-memory
  programs and alpha memory. On GII SH4A, drop a G1M onto Main memory to
  import a batch of normal BASIC programs over the virtual LINK connection.
- Windows VHD staging waits for FAT readiness and retries transient locks.
  An isolated Windows test exercises both apply and discard using real
  drive letters and synthetic FAT12 images.
- SD skin selection uses the OS descriptor. Automatic skin selection follows
  each opened image even if the previous image used a manual override.

## fx-FD10 Pro

Open an FD10 Pro 1.00 dump or the 0x260000-byte boot and OS archive
directly. Emu98 verifies all three archive sections and supplies the erased
flash tail in memory. The 38 front keys and 3 side keys have separate KEYSC
contacts. The new [FD10 workflow](desktop-workbench.md#fd10-pro-controls)
covers native startup, USB Flash, SD and CASIO's ANGLE program.

Firmware is not included. No release tag is required for testing a CI build.
