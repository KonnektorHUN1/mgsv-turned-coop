# Dynamite Modernized: website

A static site (plain HTML, CSS and JavaScript, no build step) with a holographic field-terminal theme and a start-up intro.

## Files

- `index.html`: the page content (Mission, Features, Intel and Download tabs).
- `style.css`: the look.
- `app.js`: the intro, tabs, sounds, clock and download button.
- `.nojekyll`: tells GitHub Pages to serve the files as they are.

## Put it on GitHub Pages

1. Create a GitHub repository and upload the contents of this folder to its root, or to a `docs/` folder.
2. In the repository, open **Settings → Pages**.
3. Under **Build and deployment**, choose **Deploy from a branch**, pick the branch and the folder (`/root` or `/docs`), and save.
4. After a minute the site is live at `https://<your-username>.github.io/<repository>/`.

## When the mod is released

Open `app.js` and set the link at the top:

```js
const RELEASE_URL = "https://github.com/<you>/<repo>/releases/latest";
```

The Download button then becomes a real link and stops saying "Coming Soon".

## Preview locally

```
python -m http.server 8765 --directory website
```

Then open http://localhost:8765. Opening `index.html` directly also works in a normal browser.

## Controls

- Any key or the power button starts the intro; Esc or "Skip intro" jumps past it.
- The intro plays once per browser tab; "Reboot" plays it again.
- Q / E or 1–4 switch tabs. "SND" turns the sound blips on or off.
