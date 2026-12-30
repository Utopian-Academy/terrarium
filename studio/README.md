# Living World Studio

`index.html` is the whole Studio: one page that works offline, with the
Terrarium engine inside it. It plays any of the nine worlds through 44
instruments and eight drum kits, shows the world cell by cell, saves mixes, and
exports a minute of stereo WAV.

It isn't on a website yet. Open the file in a browser to use it.

## Checking it

    cd studio/test && npm ci && npm test

This runs the page itself with a real Web Audio renderer: every instrument, kit,
palette and mixer control, live playing, saved and damaged mixes, all nine
worlds, and the exported WAV files. It isn't a browser. The page was also used by
hand in Chromium on December 30: playing, palettes, sliders, mute, a saved mix
after reopening, the cell explorer, fullscreen, a WAV render and a narrow
window. Firefox, Safari and a real phone are still to do.

## What's missing

The engine inside the page was compiled to WebAssembly from Terrarium
`4928c621`. The small C++ wrapper behind its `terra_*` functions isn't in this
repository yet, so nobody can rebuild the page from source. Until it is, the
Studio's sky world keeps the turning clouds that the desktop and Pi apps no
longer have. Its music isn't affected.
