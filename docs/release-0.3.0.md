# Emu98 0.3.0

This version brings the GIII workbench to main. The fx-9750GIII (default,
Sakura Pink and white), fx-9860GIII and Graph 35+E II use their native board
descriptors. See [GIII setup](giii-development.md) for the supported 3.50 and
3.71 images, virtual unit creation, USB storage and exam-mode controls.

## Desktop

- The seven localized skin groups separate classic, SH3, SH4 and GIII models.
  The CG and two ClassPad groups are reserved. The direction pad uses the same
  geometry for pointer input and highlighting.
- The screen follows the native contrast control. Palette blending approximates
  the LCD response. Raw VRAM, frame hashes and monochrome dumps stay unchanged.
- Use **Keyboard** to send a startup chord or record, replay, import, rename
  and remove keyboard macros. See [the workbench guide](desktop-workbench.md).
- Drop native files including G1M onto a running calculator to open the
  import preview. GII storage management can also export live main-memory
  programs and alpha memory. Refresh the snapshot after changing guest data.
- SD skin selection uses the OS descriptor. Automatic skin selection follows
  each opened image even if the previous image used a manual override.

## fx-FD10 Pro

The experimental SH4A path accepts a full 4 MiB image with a CASIOWIN 01.00
header, the FD10 OS descriptor and the documented checksum through 0x22fff7.
It uses the 38-key surveying faceplate and its own logical key set. The
layout test uses a synthetic image. Native boot, key matrix wiring and
surveying applications still require a matching retail dump. Do not use
a renamed GII image to test this board.

Firmware is not included. No release tag is required for testing a CI build.
