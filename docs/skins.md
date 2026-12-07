# Calculator skins

The default **fx-9860GII (Silver)** faceplate is independently drawn with Qt vector
paths and real interactive buttons. The silhouette, screen recess, key positions,
colors and SHIFT/ALPHA legends follow the silver GII housing and the [official
software guide, chapter 1, key table](https://www.casio.com/content/dam/casio/global/support/manuals/calculators/pdf/004-en/f/fx-9860GII_Soft_v209_EN.pdf).
The artwork does not embed OEM photographs, bitmaps or logos. This is an original
approximation of that hardware, not a pixel-perfect scan or evidence of another
supported machine model. Minor pictographic key legends use text equivalents.

Choose **View → Skin** to select the silver faceplate, the legacy Graphite/Light
grid styles, or open a local `.e98skin` file. Existing version 1 definitions remain
valid. Previously saved default Graphite preferences migrate to the faceplate
once; custom skins and explicit later selections remain unchanged.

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
and shown in the tooltip. Use `fx9860gii.e98skin` as a template for the additional
palette fields. Version 2 currently draws the GII housing only.

There are no scripts, image imports, external URL lookups, user-supplied style
sheets, or changes to the guest key matrix. Invalid definitions leave the
existing layout intact. Missing or invalid saved resources fall back to the
silver faceplate. Skin selection is not part of the emulated machine state or
the portable save-state format.
