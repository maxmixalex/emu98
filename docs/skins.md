# Calculator skins (.e98skin)

## Version 4 package

Both built-in GII faceplates are generated from `frontend/qt/skins/<model>/skin.xml`
and `style.css`. An `.e98skin` is a ZIP32 archive using **STORE** (uncompressed)
entries. Use the standard-library packer to create a deterministic package:

```sh
python tools/pack_skin.py frontend/qt/skins/fx9860gii my-gii.e98skin
```

The packer refuses an existing output path. Open it via View > Skin > Open skin.
Building the Qt frontend requires Python 3.11 or newer to create the embedded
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
