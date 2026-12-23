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

The page says "Coming soon" and has no download. The last version with a working download button, warning and counter
is commit `7b88b5c`. When a build is out, change in `index.html`:

1. "Coming soon" in the menu, the title and the `#download` section: link the release zip and its page;
2. Must read: the first line, step 1 of Install and whatever works differently;
3. Sync status: the four lists.

After changing `style.css` or `app.js`, raise the `?v=` number on their links in `index.html`: browsers keep old files for
10 minutes, and a new page with an old style looks broken.

## Preview

```
python -m http.server 8765 --directory website
```

Then open http://localhost:8765.
