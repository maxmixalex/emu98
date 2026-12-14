# Screenshots

Actual Emu98 0.2.1 application captures. Select an image to open it at full resolution.

These captures show the earlier application checkpoint, before the [LCD geometry calibration](lcd-geometry.md); the current skin geometry differs.

## Native BASIC debugger

<figure class="emu-screenshot" markdown>
[![BASIC source and scalar debugger](assets/screenshots/basic-debugger.png)](assets/screenshots/basic-debugger.png)
<figcaption>Paused at the third native BASIC statement, with a complex scalar edited in the variables dock.</figcaption>
</figure>

<figure class="emu-screenshot" markdown>
[![BASIC list and matrix debugger](assets/screenshots/basic-arrays.png)](assets/screenshots/basic-arrays.png)
<figcaption>Native list and complex-matrix inspection and editing at the seventh statement.</figcaption>
</figure>

[Debugger guide](debug-workspace.md)

## Complete calculator appearances

<div class="emu-skin-gallery" markdown>

<figure markdown>
[![fx-9860GII](assets/screenshots/calculator.png)](assets/screenshots/calculator.png)
<figcaption>fx-9860GII</figcaption>
</figure>

<figure markdown>
[![fx-9860GII SD](assets/screenshots/calculator-sd.png)](assets/screenshots/calculator-sd.png)
<figcaption>fx-9860GII SD</figcaption>
</figure>

<figure class="emu-skin-wide" markdown>
[![LCD palette manager](assets/screenshots/lcd-palettes.png)](assets/screenshots/lcd-palettes.png)
<figcaption>Native program-list preview in the LCD palette manager.</figcaption>
</figure>

</div>

<div class="emu-skin-gallery" markdown>

<figure markdown>
[![Graph 35+E appearance](assets/screenshots/graph35e.png)](assets/screenshots/graph35e.png)
<figcaption>Graph 35+E</figcaption>
</figure>

<figure markdown>
[![fx-9860G Slim appearance](assets/screenshots/fx9860g-slim.png)](assets/screenshots/fx9860g-slim.png)
<figcaption>fx-9860G Slim</figcaption>
</figure>

</div>

The last two captures show the same native SH4A main menu under two different appearances, not SH3 or Graph-specific firmware qualification.

[Desktop guide](desktop-workbench.md) · [Skin format](skins.md)

## Capture provenance

All images are Qt widget captures from a Linux offscreen run at the `00169af`
native application checkpoint (unchanged by the SDK-only `a96e363` correction).
The BASIC and LCD palette captures use `--self-test-basic-rom`, which creates its
own small native BASIC program with calculator key events and verifies the edits
by subsequent guest execution. The complete calculator appearance captures
use `--self-test` with a synthetic graph pattern written through the emulated
LCD controller. The Graph 35+E and Slim captures come from the passing native `--self-test-rom` skin sweep (36 selectable appearances, all rendered key bounds verified). All three Qt self-tests passed.

The captures are unretouched; fonts and platform decorations may look different
on Windows. No ROM image, personal program archive, private path, or saved state
is included. Appearance examples do not imply hardware compatibility.
