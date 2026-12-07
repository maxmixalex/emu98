# Calculator skins

Use **View → Skin → Open skin…** to load a local `.e98skin` file. Graphite and
Light are built in; their complete editable definitions live in
`frontend/qt/skins/`. The resources describe an experimental SH7305 keyboard,
not a verified reproduction of any particular branded housing.

The JSON version 1 schema contains `version`, `profile`, `name`, `palette` and
`groups`. Set `profile` to `gii-sh4a-experimental` for the current machine.
Copy the bundled Graphite file to start a custom skin. The palette accepts
only `#RRGGBB` values using the names in the example. `lcd_on` and `lcd_off`
must differ. The optional Monochrome LCD action overrides those two colors.

Each group specifies `rows`, `columns` and `keys`. Each key object specifies
`key` (the core logical key identity), `label`, `role`, `row` and `column`;
optional `legend` is a tooltip. Coordinates start at zero. Roles are `function`,
`soft`, `number`, `shift`, `alpha`, `power`, and `execute`. Every one of the 50
physical key identities must occur exactly once. No two keys may occupy the
same cell. Definitions are limited to 64 KiB, eight groups, eight rows/columns
per group and twelve total rows. Labels and tooltips are bounded printable
text. The bundled alpha legends follow the modeled letter-to-key mapping;
SHIFT secondary legends have not been exhaustively verified.

There are no scripts, image imports, external URL lookups, user-supplied style
sheets, or changes to the guest key matrix. Invalid definitions leave the
existing layout intact. The selected local path is stored in window preferences;
missing or invalid saved resources fall back to Graphite. Skin selection is not
part of the emulated machine state or the portable save-state format.
