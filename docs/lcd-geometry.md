# Calibrated LCD geometry (G / GII)

The LCD controller still produces 128 × 64 monochrome pixels. A skin now
distinguishes the visible LCD opening from the smaller active pixel raster.
Neither rectangle represents the complete LCD module, including its hidden
glass or connectors. Dimensions below use the artwork's logical coordinate
system; the desktop does not assume a calibrated monitor DPI.

## Reference measurements

| Family | Active display (mm) | Nominal body width (mm) | Artwork width | Evidence |
| --- | ---: | ---: | ---: | --- |
| fx-9860G / SD / Graph 85 | 67.44 × 33.71 | 92.5 | 326 | CASIO 2008 catalogue; original product dimensions |
| fx-9860GII / SD / Graph 75 / 95 | about 67.4 × 33.7 | 91.5 | 320 | CASIO catalogue and hardware manual; Graph 75+E measured at 67 × 34 |
| fx-9750GII | about 59.75 × 29.87 | 87.5 | 320 | 2.63-inch diagonal comparison specification, assuming 2:1 raster |
| Graph 35+ / +E | about 58.5 × 29 | 87.5 | 320 | community measurement of Graph 35+E |
| fx-7400GII / Graph 25+ | about 54.5 × 27 | 87.5 | 320 | Graph 25+E measurement and estimated fx-7400GII front-photo proportions |
| fx-9860G Slim | about 72 × 36 | 122 | 400 | community comparison measurement and CASIO hardware manual |

The active width in canvas coordinates is the physical active width divided
by the nominal body width, multiplied by the canvas width, rounded to the
nearest even integer. Height is half of the width. The canvas widths are
approximate front-view body widths. The visible openings and their locations
are estimates from the front-view references and existing artwork, not
caliper measurements of the hidden LCD module.

| Skin family | Visible opening (x, y, w, h) | Active raster (x, y, w, h) | Built-in variants |
| --- | --- | --- | ---: |
| Classic | 32, 66, 262, 147 | 44, 80, 238, 119 | 5 |
| GII large | 30, 74, 260, 140 | 42, 85, 236, 118 | 14 |
| fx-9750GII | 44, 65, 232, 132 | 51, 76, 218, 109 | 8 |
| fx-7400GII / Graph 25 | 51, 72, 218, 118 | 60, 81, 200, 100 | 4 |
| Graph 35 | 45, 65, 230, 132 | 53, 77, 214, 107 | 4 |
| Slim | 68, 43, 264, 140 | 82, 54, 236, 118 | 1 |

Related regional and colour variants inherit the appropriate family geometry.
The grouping is an approximation, not evidence that every hardware revision
uses the same LCD part. The former compact opening was shared across the
7400, 9750 and Graph 25/35 families; their active rasters are now distinct.
Slim has a larger physical raster despite a similar artwork raster width,
because its housing is wider.

## References

- [CASIO 2008 scientific calculator catalogue](https://www.javys.biz/casio/ec/catalog/Scitific-calculators0804.pdf#page=3).
- [CASIO 2012–2013 international catalogue](https://www.casio-calculator.com/Download/Catalogue/2012-2013%20International/2012-2013English.pdf#page=4).
- [CASIO fx-9860G product information](https://edu.casio.com/products/graphic/fx9860g/).
- [CASIO fx-9860GII series hardware manual](https://support.casio.com/pdf/004/fx-9860GII_Hard_E.pdf#page=12).
- [CASIO fx-9860G Slim hardware manual](https://support.casio.com/pdf/004/fx9860G_Slim_Hard_Eng.pdf#page=11).
- [Graphing calculator comparison sheet (archived copy)](https://device.report/m/769c4f38a4e469d411d5480b87e33bce3f0bfc74a60cf4a98d66270cbcca8dab.pdf).
- [TI-Planet: Graph 25+E, 35+E and 75+E active display measurements](https://tiplanet.org/forum/viewtopic.php?p=233796).
- [TI-Planet: Slim comparison, November 2023 archive](https://tiplanet.org/forum/newspage.php?archive=11_2023).
- [CASIO fx-7400GII front-view photograph](https://www.casio-intl.com/asia/en/calc/products/images/fx-7400GII.jpg).

## Validation

The package tests check all 36 rectangles and reject partial, out-of-bounds
or non-2:1 active geometry. Legacy v5 skin loading remains supported.
The Qt synthetic self-test exercises actual widget painting, four rotations,
separated LCD mode and preservation of guest LCD bytes.

## CG geometry (refined front-view calibration)

The CG10/20, CG50 and CG100 v5 vector skins retain all 396 x 224 panel pixels,
including pixels outside the 384 x 216 stock-OS viewport. Their nominal
320-unit body width represents the approximately 89 mm device width. The
266 x 150 active field maps the OS viewport to approximately 3.24 inches
diagonal; the 278 x 166 opening and bezel placement are front-view
estimates, not measured panel assembly dimensions.

| Skin | Canvas | Opening (x, y, w, h) | Full panel (x, y, w, h) |
| --- | --- | --- | --- |
| fx-CG10 / fx-CG20 (all variants) | 320 x 674 | 21, 68, 278, 166 | 27, 77, 266, 150 |
| fx-CG50 / GRAPH 90+E (all variants) | 320 x 678 | 21, 76, 278, 166 | 27, 85, 266, 150 |
| fx-CG100 | 320 x 684 | 25, 78, 270, 156 | 29, 82, 262, 148 |

The six soft key centers align to the six 64-pixel OS soft-menu cells.
References: [CASIO CG comparison](https://edu.casio.com/products/cg/comchart.html),
[fx-CG50](https://www.casio.com/us/scientific-calculators/product.FX-CG50/),
[fx-CG20](https://www.casio.com/jp/scientific-calculators/product.FX-CG20/),
[Prizm display documentation](https://prizm.cemetech.net/Technical_Documentation/Display/).
