# Calculator skins (.e98skin)

## Version 5 vector packages

All 35 shipped appearances are generated from independent XML and artwork JSON
files in `resources/skins/`. The build packs these into `data/skins/*.e98skin`
beside Emu98; Manage skins discovers them using the same loader as user
resources. Copy the two source files with the same new basename, edit their
contents, and pack the XML:

```sh
python tools/pack_skin.py my-skin.xml my-skin.e98skin
```

The packer includes `my-skin.artwork.json` as `artwork.json` when present.
Install through Manage skins or place the package in the user's `data/skins/`.
The source of a resource determines its built-in/user classification; it does
not grant special rendering privileges. The shared named-key interface is used
for every v5 package. Previous built-in paths and saved skin selections remain
compatible through aliases to the distributed files.

### Geometry and live input (`skin.xml`)

The `skin` root has `version="5"`, `renderer="layered"`, `name`, `profile`,
`model`, `generation`, `menu-model`, `finish`, `housing`, `display-marking`,
`bottom-marking`, `exam`, `exam-top`, `width`, `height`, and `keypad-top`.
With layered artwork, the canvas is freely sized (128–2048 logical pixels in
each dimension). The `housing` value selects a standard live keycap style
(`gii`, `classic`, `compact`, `slim`), or `custom` for fully authored key art.
The root contains `lcd` (position, size, on/off/frame colors), `replay`
(bounds), `colors` (legacy/standard cap colors), and `group` elements holding
all 50 named keys. Each key specifies its rectangle, role, accessible label,
legends, fill and ink. Standard keycap outlines may be overridden by
`cap-path`. A key with `paint="artwork"` is drawn by the authored artwork and
its live Qt button supplies pointer input and hover/press feedback only. All
keys in `housing="custom"` must use this mode. The directional keys and their
optional hit contours remain independent of any hardware model.

`cap-path` uses a space-separated closed absolute-coordinate contour:
`M x y`, `L x y`, `Q cx cy x y`, `C c1x c1y c2x c2y x y`, and `Z`. It must
fit its key rectangle. These contours control both input and visual feedback.
The original v5 `renderer="vector"` template-only packages (only `skin.xml`)
remain readable, with their original geometry requirements.

### Layered artwork (`artwork.json`)

All shipped housings, static printed legends and exam-lamp positions now use
the same bounded, non-executable drawing language. The JSON root contains
`"format": "e98artwork"`, `"version": 1`, and an ordered `commands` array.
Coordinates are in logical skin pixels. For example:

```json
{
  "format": "e98artwork",
  "version": 1,
  "commands": [
    {"op": "fill", "rect": [0, 0, 360, 656], "value": "#426984"},
    {"op": "pen", "value": null},
    {"op": "brush", "value": "#202530"},
    {"op": "rounded-rect", "rect": [12, 20, 336, 170], "radii": [12, 12]},
    {"op": "text", "rect": [20, 8, 320, 25], "text": "My calculator",
     "color": "#FFFFFF", "pixels": 13, "bold": true, "align": "right"}
  ]
}
```

Supported operations:

| Operation | Fields (besides `op`) |
| --- | --- |
| `save`, `restore` | Balanced painter state stack. |
| `transform` | `matrix`: six affine values `[m11,m12,m21,m22,dx,dy]`. |
| `clip`, `path` | `d`: arrays `['M',x,y]`, `['L',x,y]`, `['Q',cx,cy,x,y]`, `['C',c1x,c1y,c2x,c2y,x,y]`, `['Z']`; optional `winding` boolean. Clipping intersects the current clip. |
| `pen` | `value`: null (no stroke), or object with `color`, `width`, optional `cap` (`flat`, `square`, `round`) and `join` (`miter`, `bevel`, `round`). |
| `brush` | `value`: null, solid color or gradient. |
| `rect`, `ellipse` | `rect`: `[x,y,width,height]`. |
| `rounded-rect` | `rect`, `radii`: `[rx,ry]`. |
| `line` | `points`: `[x1,y1,x2,y2]`. |
| `fill` | `rect`, `value` brush. |
| `text` | `rect`, `text`, `color`, `pixels`; optional `align` (`left`, `center`, `right`) and `bold`, `italic`, `serif`. |
| `runs` | `rect`, `color`, `pixels`, `runs`: independent objects with `text`, `scale`, optional `bold`, `italic`, `top`. |
| `lamp` | `rect`, `edge` color. Must occur exactly once for a skin with `exam="true"`; reflects the actual guest lamp, never changes it. |

A color is `#RRGGBB`, `#AARRGGBB`, or a 16-bit `[red,green,blue,alpha]`
array. A gradient brush is an object with `type` (`linear` or `radial`),
`points` (`[x1,y1,x2,y2]` or `[cx,cy,r,fx,fy,fr]`), and `stops` (ascending
`[position,color]` pairs between 0 and 1). The ordered drawing operations
can use any combination of shapes and text without machine-specific drawing
code. Body and legend colors in `artwork.json` are literal; edit them there
when recoloring a layered skin. The XML still controls the LCD colors and
standard dynamic keycaps. Fully custom key art uses the same drawing language.

The artwork is limited to 512 KiB, 1,024 operations, a 16-level state stack,
256 path segments and 32 gradient stops per shape; no scripts, network
resources, arbitrary Qt object deserialization, or external file references
are allowed. The renderer parses and validates once on loading the skin.
Legacy housing code remains available only to earlier template skins; shipped
layered skins use the data-driven faceplate renderer, with shared dynamic
keycap primitives. The v5 package contains `skin.xml` and `artwork.json`.

## Version 4 package (compatibility)

The legacy GII packages are generated from `frontend/qt/skins/<model>/skin.xml`
and `style.css` for compatibility tests and authoring examples. External
version 4 image packages can supply fully composed PNG artwork. An `.e98skin` is a ZIP32 archive using **STORE** (uncompressed)
entries. Use the standard-library packer to create a deterministic package:

```sh
python tools/pack_skin.py frontend/qt/skins/fx9860gii my-gii.e98skin
```

The packer refuses an existing output path. Import it via View > Skin > Manage skins.
Building the Qt frontend requires Python 3.11 or newer to create the distributed
packages; Python is not required to run the distributed GUI.
Legacy JSON versions 1–3 remain readable, but the two grid defaults have been removed.

```text
my-gii.e98skin
  skin.xml
  style.css
  assets/face.png       # optional for vector; required for image renderer
  assets/key-label.ttf  # optional for image labels
```

### XML layout

The root `skin` has `version="4"`, `name`, `model`, `profile`, and `renderer`.
The supported profile is `gii-sh4a-experimental`. `gii-vector` uses the existing
GII vector housing at 320 x 656, with LCD rectangle (32,80,256,128). Both GII variants
use this renderer. `image` uses a custom PNG background; specify `width`, `height`,
`keypad-top`, `background="assets/face.png"`, and optional `labels="true"` and
`font="assets/key-label.ttf"`. Image canvas coordinates are independent of GII.
Dimensions are 128–2048 pixels; the PNG must have exactly that size. The LCD
rectangle has a 2:1 aspect ratio, at least 128 x 64, above the keypad cut line.

The first child is `<lcd x="32" y="80" w="256" h="128"/>`, followed by groups
with `rows` and `columns`. Each `key` has `id`, `label`, `role`, `row`, `column`,
`x`, `y`, `w`, `h`, and optional `legend`, `shift_legend`, `alpha_legend`.
Use either complete bundled layout as a template: all 50 physical key identities
must appear exactly once, rectangles cannot overlap, and keys must be within the
keypad area. In image mode buttons use transparent hit regions over the artwork
and draw a press/hover overlay. `labels="true"` draws the labels with a supplied
font or the default sans-serif preference. The font must be TTF or OTF under assets;
it is loaded for the lifetime of that faceplate. Provide your own licensed artwork
and font assets; Emu98 does not redistribute manufacturer logos or host font files.

### CSS palette

`style.css` contains a single `:root { --body: #c8c7c5; ... }` block with color-only
custom properties. Copy the complete palette from the built-in style.css and edit
individual values. It is a restricted CSS syntax, not a browser or arbitrary Qt
stylesheet engine. No external URLs, selectors, scripts or filesystem references
are evaluated. Foreground/background presets remain separately configurable in UI.

### Validation and limits

The loader never extracts files onto the host filesystem. It checks ZIP directory
and local header consistency, CRC32, unique safe relative paths, maximum 32 members,
8 MiB total archive size, 64 KiB XML and 16 KiB CSS, image dimensions, optional
1 MiB font and complete non-overlapping key mapping. Compression, encrypted ZIP,
ZIP64, descriptors and XML DTDs are rejected. ZIP STORE avoids a decompression
dependency, simplifies resource limits, and is sufficient for the small XML/CSS
layouts and already-compressed PNGs.
Fonts may benefit from DEFLATE in future; the format remains standard ZIP.
Use the provided packer rather than an archiver's default compression mode.

`emu98-qt --validate-skin PATH` runs an offscreen-compatible load/layout check.
Changing a skin never changes the running guest's machine profile or LCD data.
The SD variant is appearance only, not native SD hardware support. Fonts supplied
by the host are selected with Arimo/Liberation Sans/Arial and
Tinos/Liberation Serif/Times New Roman fallbacks, unless an image package specifies
its own label font.

## Built-in model appearances

The 35 menu entries are appearances, not 35 independently implemented hardware
profiles. View > Skin groups them by SH3 and SH4A, then by physical model;
colour/finish variants are nested under their model (e.g. SH4A > fx-9750GII >
Pink). All previous built-in paths and per-ROM settings remain compatible. A firmware
family cannot identify a physical case colour, so use manual selection when needed. All retain the common 50-key GII input map and unchanged guest LCD.
They share a renderer only where the physical case family is shared:

| Case family | Examples | Geometry |
| --- | --- | --- |
| GII | fx-9860GII, AU PLUS, Graph 75/95 | Existing 320 × 656 vector body and dark inset |
| Entry | fx-7400GII, fx-9750GII, Graph 25/35 | 320 × 662 independently traced case, near-parallel lower rails, thin perimeter trim, model-specific 220 × 119, 232 × 132 glass |
| First-generation 9860 | fx-9860G/AU/SD, Graph 85/85SD | 326 × 656 nearly rectangular silver display cap, stepped base junction and curved bottom bumper, 262 × 147 glass |
| Slim | fx-9860G Slim | 400 × 504 open clamshell, separate lid, hinge, low-profile keypad and four-way control |

The front proportions, colours, legends and key locations are original vector
reconstructions informed by frontal photographs and the published hardware key
layout (below). They are not photographic reproductions or measured CAD models.
SH3 and SH4 designations distinguish the selection names; the same front may
be shared across revisions. The Slim-only HELP and LIGHT caps are visual, not
additional guest inputs, and exam-lamp artwork does not indicate a real exam
mode. Built-in faceplates reserve blank brand areas for the future Emu98 logo.
No manufacturer logo, photo, font file or firmware is bundled.

Visual references (for review; these images are not distributed):

- [CASIO hardware guide, key layout, p. E-5](https://www.casio.com/content/dam/casio/global/support/manuals/calculators/pdf/004-en/f/fx-9860GII_Hard_EN.pdf)
- [CASIO Education fx-9750GII](https://education.casio.co.uk/calculator/fx-9750gii/)
- [CASIO fx-9860G support product image](https://www.casio.com/jp/scientific-calculators/support.FX-9860G/)
- [CASIO fx-9860G Slim product photograph](https://www.casio-intl.com/asia/en/calc/products/fx-9860GSlim/)
- [Graph 35 series appearance references](https://www.planet-casio.com/Fr/infos/series-g35%2B)

The Qt self-test checks distinct housing/LCD/key geometries, selected printed
legends, every physical identity, logical non-overlap, widget containment,
split LCD/keypad switching and preservation of guest state. Set
`EMU98_QT_TEST_SKIN_DIRECTORY` to an existing directory to capture all 35
actual faceplates. `--self-test` uses a synthetic LCD; when running
`--self-test-rom` with the documented local test ROM the same optional capture
records the real booted menu. Public CI does not require or distribute that ROM.

## Automatic appearance matching

By default, opening a ROM (including the startup ROM, recent list and acquisition
wizard) selects an appearance. The ROM information dialog exposes the hardware
family identifier and suggested appearance with an evidence label. When the
ROM wizard installs or reuses its companion through DataTrans, the already
validated, non-unique device family ID is stored locally against the completed
raw backup digest. It takes precedence over ambiguous firmware records, and
is never written into the ROM or stored as a device serial number. The core
scans boot and OS regions for structured native information records (8-byte
Gy identifier, reserved zero bytes and processor vendor string), not arbitrary
user-storage strings. Recognized BIOS region bytes and a validated boot date
provide additional approximate hints. Conflicting records in one region are
ignored. Device-mode identifiers give a family estimate; shared bootcode IDs
and upgraded OSes do not establish the original retail product. An explicit
model/variant in a filename is used only as an unverified fallback when the
structured device-mode identifier is absent; unknown models use the standard
GII appearance. Color, SD slot, exact hardware revision, and physical CPU may
not be recoverable from a full ROM alone. Appearance matching does not alter
firmware admission or the selected virtual hardware profile.

Use View > Skin > Automatic (match ROM) to forget the current ROM's manual
choice and recompute. A manual choice (including custom packages) is remembered
locally by the complete backup digest, so reopening or renaming the same ROM
retains its appearance without applying it to unrelated ROMs. Turn off automatic
matching in Preferences > General to keep the globally chosen skin instead.
A stale custom package falls back to the inferred built-in appearance.

Reference: [Cahute Protocol 7 hardware identifiers](https://cahute.org/topics/protocols/seven/hardware-identifiers.html),
[Casiopeia BIOS specializer research](https://www.casiopeia.net/forum/viewtopic.php?p=13948).
These are compatibility hints, not unique product identification.

### Reference-traced casing revision

The entry and classic designs are independent full-front outlines, with
separate outer rails, parting lines, display glass and measured key banks.
Reference frontal proportions are approximately 235 × 486 pixels for the
9750GII and 251 × 502 for the original 9860G; the open Slim reference is
approximately 374 × 507. These are estimates from product images, not CAD
or caliper measurements. The entry family has a coloured one-piece keypad
face with narrow side grip ridges, not a GII-style dark keypad insert. The
classic silver upper moulding ends at sloped shoulders above a dark
wraparound base. The Slim has separate hinge shoulders and a curved four-part rocker.
The taller measured glass is filled with the chosen LCD background; the
128 × 64 guest raster retains its 2:1 aspect ratio. Existing GII geometry,
ROM matching and accessible key identities are unchanged.

Additional frontal reference photographs (not included in the distribution):

- [CASIO fx-9750GII](https://www.casio.com/intl/scientific-calculators/product.FX-9750GII/)
- [CASIO Australia classic fx-9860G photo](https://www.shopcasio.shriro.com.au/pages/casio-calculators-brand-history)
- [Open Slim frontal reference](https://republicpowen.weebly.com/blog/casio-fx-9860g-slim)
- [Graph 25+E front](https://www.casio-education.fr/produits/graph-25e/)
- [Graph 35+E front](https://www.cultura.com/p-calculatrice-graphique-casio-lycee-graph-35-e-mode-examen-4971850094197.html)

### Independent finish and brand refinement

All four fx-9750GII finishes (Default, Pink, White and School Property)
share the 232 × 132 display pocket, curved soft-key bank and physical
keypad geometry used by the earlier pink, white and yellow-rail artwork.
The default retains its dark body and light rail; the colour variants
retain their original finishes and School Property marking. The model
and generation hierarchy, stable appearance identifiers and saved
preferences are unchanged. The artwork remains an approximation of
frontal references, not measured CAD. The 7400GII and Graph 25 family
retain their narrower glass surround. The original 9860G, AU, SD, GII and
Slim appearances retain their own geometry and finish.

### Model-specific printing and reference review

The built-in artwork distinguishes the entry-level 7400/9750 and Graph 25
legends from the full 9860 keypad. Unsupported fraction-template, graph
clipboard and undo markings are omitted, and the 7400/Graph 25 Mat legend
is absent. French Graph variants retain their own inverse-trigonometric
and fraction labels. Key identities are independent of these printed marks.
A-LOCK, fraction and mixed-number conversion marks, AC/ON, USB POWER
GRAPHIC 2 and LIGHT are composed from separate text runs or vector shapes,
not approximated by a single text string. Pink finishes explicitly select
contrasting key and case lettering. Closely related regional variants share
nominal finishes where differences in reference photographs are consistent
with lighting rather than different plastics.

The open Slim has its own lid, hinge shoulders, lower shell and rocker
geometry. Its four separate, rounded caps sit in a silver oval well around
a fixed REPLAY bridge. Their curved outlines also control pointer hit testing
and pressed/hover feedback; the central bridge and gaps are not keys. The proportions are estimated from perspective-corrected product
references, including the oblique photograph in [MyCalcs](https://my.calcs.quest/calculators).
These are not physically measured dimensions. HELP and LIGHT remain artwork,
not new guest key mappings. Reference photos are not embedded in the skins.
The existing offscreen test validates all 35 built-ins and their hit regions,
including representative model-specific legends and shared palettes.

### Exam indicator

Graph 25+E, 35+E and 75+E have a physical exam LED. The lens is artwork only
at present, and stays unlit. Exam mode must be entered and exited by the
guest firmware. Do not derive a blinking lamp from the skin name, a host
timer, or a guessed firmware flag. A future hardware observation should
follow the validated board output and preserve its emulated-clock timing,
including when the guest display is off. The Roadstar 2.05 ROM was tested
using the native power-off and exam-entry key sequence; it did not enter
the exam dialog in the current machine configuration. A verified exam-model
ROM/board trace is required to establish the output mapping and regress the
full sequence. See [Graph 75+E hardware announcement](https://www.casiopeia.net/forum/viewtopic.php?f=11&t=1703)
and [Cahute hardware identifiers](https://cahute.org/topics/protocols/seven/hardware-identifiers.html).
