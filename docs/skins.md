# Calculator skins

Two independently drawn physical faceplates, **fx-9860GII** (silver/charcoal)
and **fx-9860GII SD** (light silver/navy), follow the reference hardware.
The geometry is based on the front-view key layout on page E-5 of the [CASIO
Hardware User’s Guide](https://www.casio.com/content/dam/casio/global/support/manuals/calculators/pdf/004-en/f/fx-9860GII_Hard_EN.pdf)
and the manufacturer's [standard model](https://www.casio.com/intl/scientific-calculators/product.FX-9860GII/)
and [SD model](https://www.casio.com/intl/scientific-calculators/product.FX-9860GIISD/) photographs.
The artwork is drawn with Qt vector paths; OEM photographs, bitmaps and logo
artwork are not distributed. Only descriptive model names are rendered; the
manufacturer wordmark is not reproduced. Emu98 is an independent emulator, not an official CASIO product.
Minor pictographic key legends and the molded surface remain approximations.

Choose **View → Skin** to select either GII variant, the legacy Legacy Graphite/Light
grid styles, or open a local `.e98skin` file. The SD variant is an appearance
option, not a new machine profile or a claim of native FAT mount support.
Existing versions 1 and 2 definitions remain valid. Previously saved default
Legacy Graphite preferences migrate to the standard faceplate once; custom skins and
explicit later selections remain unchanged.

The physical faceplate scales as one unit, keeping the LCD, legends and keys in
proportion. It uses nearest-neighbor LCD display scaling, including fractional
sizes when necessary. Raw screenshots and all Agent LCD interfaces are still
128 × 64. The legacy grid skins keep integer LCD scaling.

## Editable definitions

The JSON version 1 schema contains `version`, `profile`, `name`, `palette` and
`groups`. Set `profile` to `gii-sh4a-experimental` for the current machine.
The palette accepts only `#RRGGBB` values using the names in the examples.
`lcd_on` and `lcd_off` must differ. The Monochrome LCD action overrides those colors.

Each group specifies `rows`, `columns` and `keys`. Each key object specifies
`key` (the core logical key identity), `label`, `role`, `row` and `column`;
optional `legend` is a tooltip. Coordinates start at zero. Roles are `function`,
`soft`, `number`, `shift`, `alpha`, `power`, and `execute`. Every one of the 50
physical key identities must occur exactly once. No two keys may occupy the
same cell. Definitions are limited to 64 KiB, eight groups, eight rows/columns
per group and twelve total rows. Labels and tooltips are bounded printable text.

Version 2 uses the same group structure and adds the `rect` field (four integer
logical coordinates `[x,y,width,height]` in a 320 × 656 GII faceplate). The four
physical directions use role `replay`, with separate non-overlapping hit areas
inside the circular pad. Key rectangles must be within the keypad and may not
overlap. Optional `shift_legend` and `alpha_legend` are printed above the keys
and shown in the tooltip. Version 2 currently draws the previous GII housing geometry.

Version 3 retains the same 320 × 656 logical coordinate space but uses revised
key locations, a narrower lower shell, a separate screen recess and smaller
concave REPLAY pad. It adds a `model` field (`fx-9860GII` or `fx-9860GII SD`)
and `side_rail` and `soft_ink` palette entries. The LCD occupies
`[32,80,256,128]` and the REPLAY pad `[202,297,74,74]`; the keypad bounds
are `[38,252,244,363]`. Use either bundled GII definition as the template.
The two variants share the same 50 physical key identities and guest profile.
Qt tests validate both variants and capture both real rendered faceplates.

There are no scripts, image imports, external URL lookups, user-supplied style
sheets, or changes to the guest key matrix. Invalid definitions leave the
existing layout intact. Missing or invalid saved resources fall back to the
silver faceplate. Skin selection is not part of the emulated machine state or
the portable save-state format.

## Printed typography

The faceplate uses Arimo or Liberation Sans for the key and secondary legends,
with Arial and Helvetica as compatible installed-font fallbacks. Model names
use Tinos/Liberation Serif (or Times New Roman/Times) in italic. Arimo and
Liberation Sans are open-font alternatives to Arial; Tinos/Liberation Serif
match Times-style metrics. These are visual approximations, not an identified
OEM typeface. Font preference is limited to faceplate paint operations; normal
Qt widgets and the guest bitmap LCD are unchanged. Narrow labels are fitted
horizontally before reducing height, and font state cannot leak between labels.
No font files are bundled; install an open family locally if desired.

References: https://github.com/googlefonts/Arimo and
https://github.com/liberationfonts/liberation-fonts.

The bundled grid resources are retired; existing external version-1 skin definitions remain readable for migration.
