# Website maintenance notes

A static site (plain HTML, CSS and JavaScript, no build step) with a holographic field-terminal theme and a start-up intro.

## Files

- `index.html`: the page content (Mission, Must Read, Features, Sync Status, Intel and Download tabs) and the
  early-alpha warning window the Download button opens.
- `style.css`: the look.
- `app.js`: the intro, tabs, sounds, clock and download button.
- `.nojekyll`: tells GitHub Pages to serve the files as they are.

## Put it on GitHub Pages

1. Create a GitHub repository and upload the contents of this folder to its root, or to a `docs/` folder.
2. In the repository, open **Settings → Pages**.
3. Under **Build and deployment**, choose **Deploy from a branch**, pick the branch and the folder (`/root` or `/docs`), and save.
4. After a minute the site is live at `https://<your-username>.github.io/<repository>/`.

## Releases

The build is a GitHub release of this repository (its source is on the `mod-source` branch). For a new build,
set the two links at the top of `app.js`:

```js
const RELEASE_URL = "https://github.com/KonnektorHUN1/mgsv-turned-coop/releases/download/<tag>/<file>.zip";
const RELEASE_PAGE = "https://github.com/KonnektorHUN1/mgsv-turned-coop/releases/tag/<tag>";
```

After changing `style.css` or `app.js`, raise the `?v=` number on their links in `index.html`. GitHub Pages lets
browsers keep the old files for 10 minutes, and a new page with an old style or script looks broken.

The "Operators in the field" counter next to the Download button adds up the download counts of every `.zip`
in this repository's GitHub releases (GitHub API, kept in the browser for 10 minutes). GitHub updates the counts
with a short delay.

With `RELEASE_URL` empty, the Download button says "Coming Soon" again. Also update the build number on the Sync
Status page and the version text on the Download page.

## Preview locally

```
python -m http.server 8765 --directory website
```

Then open http://localhost:8765. Opening `index.html` directly also works in a normal browser.

## Controls

- Any key or the power button starts the intro; Esc or "Skip intro" jumps past it.
- The intro plays once per browser tab; "Reboot" plays it again.
- Q / E or 1–6 switch tabs. "SND" turns all sound on or off.
- Background music: `assets/bgm1.mp3` and `assets/bgm2.mp3` (list in `BGM` at the top of the music part of `app.js`).
  It starts quietly with a random song once the device UI opens and crossfades into the next one near the end.
  The slider in the bottom-right corner sets its volume (remembered in the browser).
- Background clips: the animated GIFs in `assets/bg/` (list in `BG_CLIPS` in `app.js`, with each file's loop length
  in ms, counting frames of 10 ms or less as 100 ms like browsers do, and its size). They appear at random places
  around the device (never behind it; none on screens without room), tinted teal, at most two at a time. Each plays
  once and is faded out just before its last frame, so it never visibly loops. Off for reduced-motion and data-saver
  visitors.
