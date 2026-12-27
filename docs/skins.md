# Calculator skins (.e98skin)

<div class="emu-skin-gallery" markdown>

<figure markdown>
[![Complete fx-9860GII appearance](assets/screenshots/calculator.png)](assets/screenshots/calculator.png)
<figcaption>fx-9860GII</figcaption>
</figure>

<figure markdown>
[![Complete fx-9860GII SD appearance](assets/screenshots/calculator-sd.png)](assets/screenshots/calculator-sd.png)
<figcaption>fx-9860GII SD</figcaption>
</figure>

<figure class="emu-skin-wide" markdown>
[![LCD color schemes](assets/screenshots/lcd-palettes.png)](assets/screenshots/lcd-palettes.png)
<figcaption>LCD palette manager</figcaption>
</figure>

</div>

These captures show the actual Qt renderer, including dynamic keycaps, legends and LCD pixels, rather than raw housing SVGs. These captures predate the calibrated LCD geometry change; see [LCD geometry](lcd-geometry.md) for the current dimensions.

## Version 5 SVG packages

The distribution includes 49 XML/SVG pairs under `resources/skins/` and
seven generated GIII skins. The build packages them as `data/skins/*.e98skin` beside
Emu98. User and distributed packages use the same loader. Copy any XML and
SVG pair to a new basename, edit the SVG in a vector editor (for example
Inkscape), adjust the XML coordinates if needed, and pack it:

```sh
python tools/pack_skin.py my-skin.xml my-skin.e98skin
```

The packer reads `my-skin.svg` next to the XML, with optional `my-skin.css`.
Alternatively unpack a skin into a directory and pass that directory to
`pack_skin.py`. The package is ZIP32 STORE, with no executable content:

```text
my-skin.e98skin
  skin.xml
  faceplate.svg
  style.css        # optional, shared color variables only
```

Install through Manage skins or copy the package into the personal
`data/skins/` directory. Earlier built-in selection IDs remain compatible
through aliases to the distributed files. This replaces the experimental,
unreleased `artwork.json` renderer; those intermediate development packages
are not supported by the final v5 format. Released JSON v1–3, XML/CSS v4 and
original template-only v5 `renderer="vector"` skins use the same loading path.
To update an earlier XML package, add the matching `keyboard-layout` attribute
to the root element and repack it. JSON grid skins use the original 50-key layout.

### Geometry and live input (`skin.xml`)

Use the shipped XML as a starting point. Set `version="5"`, `renderer="svg"`,
`name`, `profile`, `keyboard-layout`, `model`, `generation`, `menu-model`, `finish`, `housing`,
`display-marking`, `bottom-marking`, `exam`, `exam-top`, `width`, `height`, and
`keypad-top`. Canvas dimensions are 128–2048 logical pixels. `housing` selects
one of the shared dynamic keycap styles (`gii`, `classic`, `compact`, `slim`)
or `custom` for entirely authored artwork.

Set `keyboard-layout="fx-9860"` for the common portrait layout, including
GIII and the earlier function-key CG models. The horizontal fx-9860G Slim uses `keyboard-layout="fx-9860-slim"`.
Set `keyboard-layout="fx-cg100"` for fx-CG100, GRAPH MATH+ and fx-1AU GRAPH.
Set `keyboard-layout="fx-fd10"` for the 41-key set with side keys.
The ID must match both the package profile and the named keys. It links the
skin to compatible [keyboard shortcuts](desktop-workbench.md#keyboard-shortcuts).
Moving the same key caps to different positions does not require a separate
shortcut set. The emulator still uses the loaded ROM's physical key matrix.

The children are `lcd` (rectangle and on/off/frame colors), `exam-led` (only
if `exam="true"`, with rectangle and `edge` color), `replay`, `colors`, and
`group` elements containing all 50 named keys. The LED rectangle must be above
`keypad-top`; its lit state comes from guest hardware, never from the SVG.
Each key defines its rectangle, role, accessible label, legends, fill and ink.
`paint="artwork"` means that the SVG draws the keycap and label, and the live
Qt button supplies pointer/keyboard input and hover/press feedback. Every key
in `housing="custom"` uses that mode. Otherwise Qt draws the dynamic keycap.

`cap-path` is an optional absolute-coordinate closed contour, expressed as
space-separated `M x y`, `L x y`, `Q cx cy x y`, `C c1x c1y c2x c2y x y`, `Z`.
It must fit the key rectangle. The same contour controls both the hit area
and feedback. The Slim rocker uses four separate curved hit regions. LCD
pixels and hit regions are not inferred from SVG element positions.

### Visible LCD opening and active raster

The `lcd` element's `x`, `y`, `w`, and `h` describe the visible LCD opening.
Optional `active-x`, `active-y`, `active-w`, and `active-h` describe the actual
128 × 64 pixel raster in the same absolute canvas coordinates. Specify all four
or none. The active rectangle must be at least 128 × 64, exactly 2:1, and fully
contained in the opening. For example, the calibrated fx-9860GII uses:

```xml
<lcd x="30" y="74" w="260" h="140"
     active-x="42" active-y="85" active-w="236" active-h="118"
     on="#161e16" off="#d3dcc4" frame="#292d30"/>
```

The inactive margin uses the selected LCD background, including simulated
backlight. Rotation preserves both rectangles. The separated LCD mode still
fits the raster directly to its widget, without the physical glass margin.
Existing v5 packages without the four attributes retain their previous fit
behavior. No change is made to the machine profile or the guest's LCD bytes.
See [LCD geometry](lcd-geometry.md) for the measurement sources and limitations.

### Static drawing (`faceplate.svg`)

Use a self-contained SVG document with the same integer pixel `width` and
`height` as the XML and a `viewBox="0 0 W H"`. For example:

```xml
<svg xmlns="http://www.w3.org/2000/svg" width="360" height="656"
     viewBox="0 0 360 656">
  <rect width="360" height="656" rx="18" fill="#426984"/>
  <rect x="20" y="50" width="320" height="160" rx="8" fill="#202530"/>
  <text x="340" y="34" text-anchor="end" fill="#ffffff" font-size="13">My calculator</text>
</svg>
```

The Qt SVG renderer draws the static housing, silk-screen print and decorative
geometry; native widgets overlay the LCD and keys, including separated keypad
mode. Supported elements include groups, paths, basic shapes, text/tspan,
linear and radial gradients, and local clip definitions. Safe presentation
attributes and inline `style` declarations are accepted. For broad Qt
compatibility, keep the SVG within the static SVG 1.1 subset; the exact
appearance of clipping and fonts depends on the Qt version and installed fonts.
Convert critical text to paths if host-independent lettering is important.
The shipped SVGs contain only vector geometry and text, not embedded pictures
or font files.

Save a plain SVG without editor-specific metadata, linked assets, scripts,
animations, filters, `<use>`/recursive references, imported style sheets,
foreign objects or external images. Paint-server references must refer to
local gradient/clip IDs. The loader validates the XML and SVG before calling
QtSvg. Limits include 1 MiB SVG, 12,000 elements, 48 levels of nesting,
bounded numeric geometry, and the existing 8 MiB package limit. These are
supported-format constraints, not a guarantee of identical rendering by
all SVG viewers.

### Optional CSS palette (`style.css`)

Literal colors are valid and make the SVG directly editable in a vector
editor. To share colors between the live keys and static art, optionally add
one restricted CSS root palette:

```css
:root {
  --shell: #426984;
  --key-ink: #253044;
}
```

Use `var(--shell)` in color attributes of `skin.xml` or `faceplate.svg`,
including inline SVG style declarations. Emu98 resolves these color-only
variables before parsing; no browser stylesheet engine, external references,
selectors or scripts are evaluated. Missing or duplicate variables and
non-hex colors in the palette are errors. Standalone SVG viewers may not
resolve an external palette, so literal-color SVGs remain supported.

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

The root `skin` has `version="4"`, `name`, `model`, `profile`, `keyboard-layout="fx-9860"`,
and `renderer`.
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

The 56 menu entries are appearances, not 56 independently implemented hardware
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
`EMU98_QT_TEST_SKIN_DIRECTORY` to an existing directory to capture the 44
monochrome faceplates. Use `--self-test-cg-rom` for a matching CG model. `--self-test` uses a synthetic LCD; when running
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
The existing offscreen test validates all 56 built-ins and their hit regions,
including representative model-specific legends and shared palettes.

### Exam indicator

Graph 25+E, 35+E and 75+E have a physical exam LED. The unlit lens is static artwork. The live red overlay follows the core's
cycle-timed hardware LED output, using the position defined in `skin.xml`.
Exam mode must be entered and exited by the guest firmware; no host timer
or skin-name heuristic creates pulses. The Roadstar 2.05 ROM was tested
using the native power-off and exam-entry key sequence; it did not enter
the exam dialog in the current machine configuration. A verified exam-model
ROM/board trace is required to establish the output mapping and regress the
full sequence. See [Graph 75+E hardware announcement](https://www.casiopeia.net/forum/viewtopic.php?f=11&t=1703)
and [Cahute hardware identifiers](https://cahute.org/topics/protocols/seven/hardware-identifiers.html).

### CG100

The [fx-CG100](https://www.casio.com/us/scientific-calculators/product.FX-CG100/)
uses a separate 50-key SVG faceplate with a central OK button, a tab pair,
page controls and distinct AC and ON switches. The keys have individual hit
areas, including the two ends of the page rocker. Host bindings are saved
separately. The visible area is 262 by 148 logical units on a 320 by 684
canvas. This geometry is photo-referenced.

### CG retail and regional appearances

The nine earlier CG XML/SVG packages include the standard fx-CG10, fx-CG20,
and fx-CG50; CG10/CG50 School Property finishes; fx-CG20 AU and CN; fx-CG50 AU;
and GRAPH 90+E. School property finishes are grouped under their retail model.
The CG20 CN faceplate includes localized secondary legends, including the soft
keys. These appearances are cosmetic; the selected CG board profile is not
changed, and AU/CN storage capacities, firmware differences and the GRAPH 90+E
exam indicator are not qualified by selecting a skin. Filename hints only
choose variants within the selected board family. The faceplate artwork is
original vector geometry estimated from front-on reference photos, not a scan
or measured CAD model. CG skins do not reproduce the manufacturer's logo.

### Prizm faceplate artwork refinement

The nine independent SVG faceplates are based on the front photographs in
[MyCalcs](https://my.calcs.quest/calculators), including the high-resolution
[CG20 CN](https://cdn.ti-planet.org/wiki/images/1/1e/Casio_fx-CG20CN.png),
[CG50](https://cdn.ti-planet.org/wiki/images/7/7c/Casio_fx-CG50.png) and
[GRAPH 90+E](https://cdn.ti-planet.org/wiki/images/0/01/Casio_Graph_90%2BE_mode_examen.png)
references. The early models have four continuous curved numeric key recesses
with narrow dividers and tapering edge caps. The lower fascia and the inner
face use the same side and bottom curves, preventing the fascia from covering
the silver rim. Pressed/hover outlines follow the numeric cap geometry rather
than an unrelated rectangle. Soft-key centers follow the active LCD raster.

CG50-family artwork uses a staggered, stepped relief unit with subtle
highlight and shadow facets, rather than a triangular mesh. Printed numerals
and mathematical symbols use individual vector geometry; remaining lettering
uses path outlines. AC and the small /ON suffix are independent, top-aligned
legends; A-LOCK, mixed fractions, and fraction/decimal conversion retain
distinct vector notation. GRAPH 90+E uses its light face and regional labels.
No source photograph, raster texture, font file, or manufacturer logo is
included in the packages. Body dimensions and material colors are estimated
from photographs, not physical measurements; regional electronics and exam
behavior remain separate from the artwork.

The early Prizm numeric rows follow a shared progressively narrower five-column
pitch, with individually curved cap outlines and a small inset at the two outer
edges. The SVG and hit rectangles are updated together. The 266 x 150 active
raster is an estimate from the straight-on [Casio fx-CG20 product photograph](https://www.casio.com/jp/scientific-calculators/product.FX-CG20/),
not a physical panel measurement; the six soft-key centers follow this raster.
CG50-family artwork is unchanged by this calibration.

All nine CG vector faceplates use optical legend scaling (83% for primary
key legends, 88% for secondary legends). On early Prizm numeric bands the
legend paths follow the local key-row tangent (6, 3, 0, -3, -6 degrees),
including the modifier symbols. The curved scientific keys retain their
existing key rotation, while adjacent printed legends follow that rotation.
CG50-family keyboard typography remains horizontal. The early F-key cap
outlines are translated with the faceplate and hit rectangles; no controller
geometry or key mapping changes with these optical adjustments.
