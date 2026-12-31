# Website maintenance notes

A static page (plain HTML, CSS and a little JavaScript, no build step), served by GitHub Pages from this repository.

- `index.html`: all the text and the drawn title picture (SVG).
- `style.css`: the look. Colors are at the top.
- `app.js`: the buttons that copy a Discord name.
- `assets/logo.png`: the logo, also the browser tab icon.
- `.nojekyll`: tells GitHub Pages to serve the files as they are.

The sections `#mustread`, `#status`, `#download`, `#features`, `#hq` and `#intel` are linked from elsewhere (README, Discord):
keep their names.

## New release

The download buttons load the setup straight from the GitHub release: tag `v1.0-rc`, file `MGSV-Turned-Coop-Setup.exe`.
While `<body class="soon">` in `index.html` has the word `soon`, the buttons say "Coming January 5-6". Take it out once the
release is public and the link works.

For a later version change the tag in the links, the version in the `#download` section, and Must read and Sync status.

After changing `style.css` or `app.js`, raise the `?v=` number on their links in `index.html`: browsers keep old files for
10 minutes, and a new page with an old style looks broken.

## Preview

```
python -m http.server 8765 --directory website
```

Then open http://localhost:8765.
