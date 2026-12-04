/* MGSV Turned Co-op — site script */
(() => {
  "use strict";

  // Download link of the current build. Empty = the button says "Coming Soon".
  const RELEASE_URL = "https://github.com/KonnektorHUN1/mgsv-turned-coop/releases/download/v0.1.0-alpha/MGSV-Turned-Coop-v0.1.0-alpha.zip";
  const RELEASE_PAGE = "https://github.com/KonnektorHUN1/mgsv-turned-coop/releases/tag/v0.1.0-alpha";

  const $ = (s, el = document) => el.querySelector(s);
  const $$ = (s, el = document) => [...el.querySelectorAll(s)];
  const body = document.body;
  const reduceMotion = matchMedia("(prefers-reduced-motion: reduce)").matches;

  /* ---------------- sound (tiny synth blips, no files) ---------------- */
  let actx = null;
  let muted = localStorage.getItem("dm-muted") === "1";
  const muteBtn = $("#mute");
  const syncMute = () => {
    muteBtn.textContent = muted ? "SND OFF" : "SND ON";
    muteBtn.setAttribute("aria-pressed", String(muted));
  };
  syncMute();
  muteBtn.addEventListener("click", () => {
    muted = !muted;
    localStorage.setItem("dm-muted", muted ? "1" : "0");
    syncMute();
    applyBgmVolume();
    blip(1200, 0.04);
  });
  function initAudio() {
    if (actx) return;
    try { actx = new (window.AudioContext || window.webkitAudioContext)(); } catch { actx = null; }
  }
  function blip(freq = 900, dur = 0.05, type = "square", vol = 0.025, slideTo = 0) {
    if (muted || !actx) return;
    const t = actx.currentTime;
    const o = actx.createOscillator();
    const g = actx.createGain();
    o.type = type;
    o.frequency.setValueAtTime(freq, t);
    if (slideTo) o.frequency.exponentialRampToValueAtTime(slideTo, t + dur);
    g.gain.setValueAtTime(vol, t);
    g.gain.exponentialRampToValueAtTime(0.0001, t + dur);
    o.connect(g).connect(actx.destination);
    o.start(t);
    o.stop(t + dur + 0.02);
  }

  /* ---------------- sound effects (mp3) ---------------- */
  const SFX = {
    select: "assets/idroid_select.mp3", // switching tabs
  };
  const sfxCache = {};
  for (const [name, src] of Object.entries(SFX)) {
    const a = new Audio(src);
    a.preload = "auto";
    sfxCache[name] = a;
  }
  function playSfx(name, volume = 0.85) {
    if (muted || !sfxCache[name]) return;
    const a = sfxCache[name].cloneNode(); // a fresh copy so quick repeats can overlap
    a.volume = volume;
    a.play().catch(() => {});
  }

  /* ---------------- background music (device UI only) ---------------- */
  // Starts quietly with a random song once the device UI is open. Near the end of a song the next one
  // fades in while the current one fades out. The corner slider sets the level; SND OFF silences it too.
  const BGM = ["assets/bgm1.mp3", "assets/bgm2.mp3"];
  const BGM_CROSSFADE = 8;   // seconds the songs overlap at the end
  const BGM_FADE_IN = 3;     // seconds for the very first song to come up
  const BGM_DEFAULT = 0.10;  // slider position (0..1) on the first visit
  const bgmSlider = $("#bgm-vol");
  let bgmLevel = parseFloat(localStorage.getItem("dm-bgm-v2"));
  if (!(bgmLevel >= 0 && bgmLevel <= 1)) bgmLevel = BGM_DEFAULT;
  bgmSlider.value = String(Math.round(bgmLevel * 100));
  const tracks = BGM.map((src) => {
    const a = new Audio();
    a.preload = "none";
    a.src = src;
    return { a, gain: 0, target: 0, rate: 1 };
  });
  let bgmCur = -1;
  let bgmState = "off"; // off | starting | on
  let bgmLast = 0;

  function applyBgmVolume() {
    // squared so the low end of the slider stays quiet
    const level = muted ? 0 : bgmLevel * bgmLevel;
    for (const t of tracks) t.a.volume = Math.min(1, Math.max(0, level * t.gain));
  }
  function bgmStartTrack(i, fadeSeconds) {
    const t = tracks[i];
    t.a.preload = "auto";
    t.a.currentTime = 0;
    t.gain = 0;
    t.target = 1;
    t.rate = 1 / fadeSeconds;
    applyBgmVolume();
    tracks[(i + 1) % tracks.length].a.preload = "auto"; // next song ready for the crossfade
    return t.a.play();
  }
  function bgmTick() {
    const now = performance.now();
    const dt = bgmLast ? Math.min(0.5, (now - bgmLast) / 1000) : 0;
    bgmLast = now;
    if (bgmState !== "on") return;
    for (const t of tracks) {
      if (t.gain === t.target) continue;
      const step = t.rate * dt;
      t.gain = t.gain < t.target ? Math.min(t.target, t.gain + step) : Math.max(t.target, t.gain - step);
      if (t.gain === 0 && t.target === 0) t.a.pause();
    }
    const cur = tracks[bgmCur].a;
    if (tracks.length > 1 && cur.duration && cur.currentTime >= cur.duration - BGM_CROSSFADE) bgmNext();
    applyBgmVolume();
  }
  function bgmNext() {
    const old = tracks[bgmCur];
    old.target = 0;
    old.rate = 1 / BGM_CROSSFADE;
    bgmCur = (bgmCur + 1) % tracks.length;
    bgmStartTrack(bgmCur, BGM_CROSSFADE).catch(() => {});
  }
  tracks.forEach((t, i) => t.a.addEventListener("ended", () => {
    if (bgmState !== "on") return;
    if (i === bgmCur) { // a song ended without a crossfade (single song or unknown length): go on
      if (tracks.length > 1) bgmNext(); else bgmStartTrack(i, 0.5).catch(() => {});
    }
  }));
  setInterval(bgmTick, 100); // a timer, not animation frames, so fades keep going in background tabs

  function startBgm() {
    if (bgmState !== "off") return;
    bgmState = "starting";
    bgmCur = Math.floor(Math.random() * tracks.length);
    bgmStartTrack(bgmCur, BGM_FADE_IN)
      .then(() => { bgmState = "on"; bgmLast = performance.now(); })
      .catch(() => { bgmState = "off"; bgmWaitForGesture(); }); // autoplay blocked: start on the first click/key
  }
  function bgmWaitForGesture() {
    const go = () => {
      window.removeEventListener("pointerdown", go, true);
      window.removeEventListener("keydown", go, true);
      startBgm();
    };
    window.addEventListener("pointerdown", go, true);
    window.addEventListener("keydown", go, true);
  }
  bgmSlider.addEventListener("input", () => {
    bgmLevel = Number(bgmSlider.value) / 100;
    localStorage.setItem("dm-bgm-v2", String(bgmLevel));
    applyBgmVolume();
  });

  /* ---------------- background clips (animated GIFs behind the device) ---------------- */
  // Once the device UI is open, clips appear one by one at random places AROUND the device (never behind
  // it), tinted to the background's teal. Each plays exactly once: it fades in as it starts and is fully
  // faded out just before its last frame, so the loop back to the start is never seen.
  // ms = length of one loop (summed frame delays; measured from the files).
  const BG_CLIPS = [
    { src: "assets/bg/bg1.gif", ms: 2200, w: 500, h: 244 },
    { src: "assets/bg/bg2.gif", ms: 3900, w: 480, h: 254 },
    { src: "assets/bg/bg3.gif", ms: 3310, w: 480, h: 263 },
    { src: "assets/bg/bg4.gif", ms: 2170, w: 188, h: 200 },
    { src: "assets/bg/bg5.gif", ms: 2600, w: 498, h: 249 },
    { src: "assets/bg/bg6.webp", ms: 2800, w: 540, h: 540 },
    { src: "assets/bg/bg7.gif", ms: 5000, w: 220, h: 123 },
    { src: "assets/bg/bg8.gif", ms: 6460, w: 480, h: 221 },
    { src: "assets/bg/bg9.gif", ms: 1400, w: 400, h: 225 },
    { src: "assets/bg/bg10.gif", ms: 2280, w: 540, h: 248 },
    { src: "assets/bg/bg11.gif", ms: 2300, w: 220, h: 113 },
  ];
  const CLIP_FADE_IN = 600;     // ms, at most (short clips use a share of their length)
  const CLIP_FADE_OUT = 900;    // ms, at most
  const CLIP_END_EARLY = 150;   // ms: fully hidden this long before the clip's end (timing slack)
  const CLIP_MARGIN = 14;       // px kept free around the device
  const CLIP_MIN_W = 130;       // px: smaller gaps get no clip
  const CLIP_MAX = 2;           // at most this many on screen at once
  const CLIP_GAP = [1500, 4500]; // ms between one clip appearing and the next
  const clipLayer = $("#clips");
  const clipBlobs = new Map();  // src -> Blob, so a replay restarts at frame 1 without downloading again
  const clipsOn = [];           // rectangles of clips on screen
  let clipBag = [];
  let clipsStarted = false;
  let clipTimer = 0;

  const rand = (a, b) => a + Math.random() * (b - a);
  function nextClip() {
    if (!clipBag.length) {
      clipBag = BG_CLIPS.slice().sort(() => Math.random() - 0.5); // every clip once, then reshuffle
      if (clipsOn.some((c) => c.clip === clipBag[0])) clipBag.push(clipBag.shift());
    }
    return clipBag.shift();
  }
  function placeClip(clip) {
    // a random spot in the free space left, right, above or below the device, not overlapping a clip
    // already showing; null if the screen has no room (e.g. phones, where the device fills the screen)
    const d = $("#device").getBoundingClientRect();
    const vw = innerWidth, vh = innerHeight, m = CLIP_MARGIN;
    const zones = [
      { x: 0, y: 0, w: d.left - m, h: vh },
      { x: d.right + m, y: 0, w: vw - d.right - m, h: vh },
      { x: 0, y: 0, w: vw, h: d.top - m },
      { x: 0, y: d.bottom + m, w: vw, h: vh - d.bottom - m },
    ].filter((z) => z.w >= CLIP_MIN_W && z.h >= CLIP_MIN_W * 0.5);
    for (let i = 0; i < 16 && zones.length; i++) {
      const z = zones[(Math.random() * zones.length) | 0];
      const scale = Math.min(rand(0.7, 1.1), z.w / clip.w, z.h / clip.h);
      const w = Math.round(clip.w * scale), h = Math.round(clip.h * scale);
      if (w < CLIP_MIN_W) continue;
      const r = { x: z.x + rand(0, z.w - w), y: z.y + rand(0, z.h - h), w, h };
      if (!clipsOn.some((o) => r.x < o.x + o.w && o.x < r.x + r.w && r.y < o.y + o.h && o.y < r.y + r.h)) return r;
    }
    return null;
  }
  async function clipUrl(clip) {
    let blob = clipBlobs.get(clip.src);
    if (!blob) {
      const res = await fetch(clip.src);
      if (!res.ok) throw new Error(res.status);
      blob = await res.blob();
      clipBlobs.set(clip.src, blob);
    }
    return URL.createObjectURL(blob); // a fresh URL = the animation starts from its first frame
  }
  async function showClip() {
    const clip = nextClip();
    const spot = placeClip(clip);
    if (!spot) { clipBag.unshift(clip); return; }
    const { w, h } = spot;
    const entry = { ...spot, clip };
    clipsOn.push(entry);
    let url = "";
    const img = new Image();
    try {
      url = await clipUrl(clip);
      img.src = url;
      await img.decode();
    } catch {
      clipsOn.splice(clipsOn.indexOf(entry), 1);
      if (url) URL.revokeObjectURL(url);
      return;
    }
    img.className = "clip";
    img.alt = "";
    // one play only: fade in over the first part, fade out so it is invisible before the last frame
    const visible = clip.ms - CLIP_END_EARLY;
    const fin = Math.round(Math.min(CLIP_FADE_IN, visible * 0.22));
    const fout = Math.round(Math.min(CLIP_FADE_OUT, visible * 0.35));
    img.style.cssText = `left:${spot.x}px;top:${spot.y}px;width:${w}px;height:${h}px;--fin:${fin}ms;--fout:${fout}ms`;
    clipLayer.appendChild(img);
    requestAnimationFrame(() => {
      // the animation starts with the first paint of this fresh image, so time from here
      img.classList.add("on");
      setTimeout(() => img.classList.remove("on"), visible - fout);
      setTimeout(() => {
        img.remove();
        URL.revokeObjectURL(url);
        clipsOn.splice(clipsOn.indexOf(entry), 1);
      }, visible + 50);
    });
  }
  function clipLoop() {
    clipTimer = setTimeout(clipLoop, rand(CLIP_GAP[0], CLIP_GAP[1]));
    if (document.hidden || clipsOn.length >= CLIP_MAX) return;
    showClip();
  }
  function startBgClips() {
    if (clipsStarted || reduceMotion || navigator.connection?.saveData) return;
    clipsStarted = true;
    clipTimer = setTimeout(clipLoop, 1200);
  }

  /* ---------------- boot sequence ---------------- */
  const LINES = [
    { t: "CO-OP LINK // FIELD TERMINAL  v0.17", cls: "big" },
    { t: "MGSV TURNED CO-OP  ·  UNOFFICIAL FAN BUILD", cls: "dim" },
    { t: "" },
    { t: "POWER CELL", v: "98%" },
    { t: "HOLO PROJECTOR", v: "OK" },
    { t: "CALIBRATING EMITTER", v: "OK" },
    { t: "LOADING TERRAIN DATA", v: "OK" },
    { t: "GAME BUILD", v: "LATEST" },
    { t: "SYNC CHANNEL", v: "OPEN" },
    { t: "SEARCHING FOR PARTNER", v: "1 SIGNAL", amb: true },
    { t: "HANDSHAKE", v: "OK" },
    { t: "" },
    { t: "LINK ESTABLISHED. WELCOME BACK, OPERATOR.", cls: "amb", horror: true },
  ];
  const DOTS = 38;
  let skipping = false;
  let finished = false;
  let started = false;

  const wait = (ms) => new Promise((r) => setTimeout(r, skipping ? 0 : ms));

  async function typeInto(el, text, speed) {
    for (const ch of text) {
      if (skipping) { el.textContent += text.slice(el.textContent.length); return; }
      el.textContent += ch;
      if (ch !== " " && Math.random() < 0.35) blip(2400 + Math.random() * 800, 0.012, "square", 0.008);
      await wait(speed);
    }
  }

  /* ---------------- horror sequence (plays with the intro audio) ---------------- */
  // Seconds into intro.mp3 when the red static starts (0 = as soon as the audio starts).
  const HORROR_START = 0;
  const INTRO_AUDIO = "assets/intro.mp3";
  // Scripted moments, in seconds into intro.mp3. When the audio ends, the device turns back on.
  const CUE_SHUTOFF = 9;   // device shuts off (black screen)
  const CUE_VTEXT = 10;    // huge red "V HAS COME TO" appears
  const CUE_SHUTOFF2 = 12; // the text shuts off (black again)
  const FALLBACK_LENGTH = 14; // used only if the audio can't play

  let introAudio = null;
  let stopHorror = null;

  const favicon = $("#favicon");
  const baseTitle = document.title;
  const baseIcon = favicon.href;
  const svgIcon = (inner) => "data:image/svg+xml," + encodeURIComponent(
    `<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 32 32'>${inner}</svg>`);
  const RED_ICONS = [
    svgIcon("<rect width='32' height='32' fill='#140000'/><path d='M7 6l9 21 9-21' fill='none' stroke='#ff1414' stroke-width='4'/>"),
    svgIcon("<path d='M16 2 29 9.5v13L16 30 3 22.5v-13Z' fill='#200' stroke='#ff1414' stroke-width='2'/><path d='M10 12l6 4-6 4M22 12l-6 4 6 4' fill='none' stroke='#ff5a4a' stroke-width='2'/>"),
    svgIcon("<rect width='32' height='32' fill='#ff1414'/><path d='M7 6l9 21 9-21' fill='none' stroke='#000' stroke-width='4'/>"),
    svgIcon("<rect width='32' height='32' fill='#000'/><rect y='9' width='32' height='4' fill='#ff1414'/><rect y='20' width='20' height='2' fill='#800'/>"),
  ];
  const TITLE_WORDS = ["WELCOME BACK", "OPERATOR", "SIGNAL LOST", "C O - O P", "V", "NO SIGNAL", "WELCOME BACK, OPERATOR"];
  const NOISE = "▓▒░█#%&@V";
  const corrupt = (s, p) => [...s].map((c) => (Math.random() < p ? NOISE[(Math.random() * NOISE.length) | 0] : c)).join("");

  function prepareIntroAudio() {
    if (introAudio) return;
    introAudio = new Audio(INTRO_AUDIO);
    introAudio.preload = "auto";
    introAudio.load();
  }

  // Plays the intro audio and runs the red static effect until it ends. Resolves when done.
  function playHorror() {
    return new Promise((resolve) => {
      const audio = introAudio;
      const horror = $("#horror");
      const vfield = $("#vfield");
      const canvas = $("#static");
      const ctx = canvas.getContext("2d");
      const img = ctx.createImageData(canvas.width, canvas.height);
      const timers = [];
      let raf = 0;
      let visualsOn = false;
      let done = false;

      // TV static: random grey pixels with a red cast
      let last = 0;
      const drawStatic = (t) => {
        raf = requestAnimationFrame(drawStatic);
        if (t - last < 40) return;
        last = t;
        const d = img.data;
        for (let i = 0; i < d.length; i += 4) {
          const v = (Math.random() * 255) | 0;
          d[i] = v; d[i + 1] = v * 0.25; d[i + 2] = v * 0.25; d[i + 3] = 255;
        }
        ctx.putImageData(img, 0, 0);
      };

      // random red V marks
      const spawnV = () => {
        const v = document.createElement("span");
        v.className = "hv";
        v.textContent = "V";
        const size = 12 + Math.random() ** 2 * 70;
        const life = 0.35 + Math.random() * 1.1;
        v.style.left = Math.random() * 100 + "%";
        v.style.top = Math.random() * 100 + "%";
        v.style.fontSize = size.toFixed(0) + "px";
        v.style.rotate = (Math.random() * 30 - 15).toFixed(1) + "deg";
        v.style.setProperty("--life", life.toFixed(2) + "s");
        vfield.appendChild(v);
        setTimeout(() => v.remove(), life * 1000 + 50);
        timers.push(setTimeout(spawnV, 60 + Math.random() * 220));
      };

      // glitching browser tab: title and icon
      const glitchTab = () => {
        const word = TITLE_WORDS[(Math.random() * TITLE_WORDS.length) | 0];
        document.title = Math.random() < 0.15 ? "​" : corrupt(word, 0.35);
        favicon.href = RED_ICONS[(Math.random() * RED_ICONS.length) | 0];
        timers.push(setTimeout(glitchTab, 70 + Math.random() * 180));
      };

      // occasional black-out / invert frames
      const flashes = () => {
        const cls = Math.random() < 0.6 ? "flash" : "invert";
        horror.classList.add(cls);
        setTimeout(() => horror.classList.remove(cls), 40 + Math.random() * 90);
        blip(60 + Math.random() * 80, 0.08, "sawtooth", 0.02);
        timers.push(setTimeout(flashes, 250 + Math.random() * 900));
      };

      const startVisuals = () => {
        if (visualsOn || done) return;
        visualsOn = true;
        body.classList.add("horror");
        raf = requestAnimationFrame(drawStatic);
        spawnV(); glitchTab(); flashes();
      };

      // ---- scripted cues (seconds into the audio) ----
      const crt = $("#crt");
      const vtext = $("#vtext");
      const powerDown = (targets, after) => {
        blip(1800, 0.25, "sine", 0.04, 60);
        targets.forEach((el) => el.classList.add("crt-off"));
        timers.push(setTimeout(() => {
          targets.forEach((el) => el.classList.remove("crt-off"));
          after();
        }, 380));
      };
      const CUES = [
        { at: CUE_SHUTOFF, run: () => powerDown([$("#boot"), horror], () => body.classList.add("blackout")) },
        { at: CUE_VTEXT, run: () => {
          crt.classList.add("show-text");
          vtext.classList.add("crt-on");
          blip(70, 0.6, "sawtooth", 0.05, 40);
        } },
        { at: CUE_SHUTOFF2, run: () => powerDown([vtext], () => crt.classList.remove("show-text")) },
      ];
      let cueIdx = 0;
      let fallbackStart = 0; // set when the audio can't play: cues then run on a plain timer
      const now = () => (fallbackStart ? (performance.now() - fallbackStart) / 1000 : audio.currentTime);
      let cueRaf = 0;
      const cueLoop = () => {
        if (done) return;
        const t = now();
        while (cueIdx < CUES.length && t >= CUES[cueIdx].at) CUES[cueIdx++].run();
        if (fallbackStart && t >= FALLBACK_LENGTH) { end(); return; }
        cueRaf = requestAnimationFrame(cueLoop);
      };
      // rAF pauses in background tabs; keep cues moving there too
      const cueTimer = setInterval(() => { if (!done) { const t = now(); while (cueIdx < CUES.length && t >= CUES[cueIdx].at) CUES[cueIdx++].run(); if (fallbackStart && t >= FALLBACK_LENGTH) end(); } }, 100);

      const end = () => {
        if (done) return;
        done = true;
        timers.forEach(clearTimeout);
        clearInterval(cueTimer);
        cancelAnimationFrame(raf);
        cancelAnimationFrame(cueRaf);
        if (audio) { audio.pause(); audio.removeEventListener("timeupdate", onTime); }
        body.classList.add("cut"); // hide the boot screen at once, no fade back to it
        body.classList.remove("horror", "blackout");
        crt.classList.remove("show-text");
        vtext.classList.remove("crt-on", "crt-off");
        horror.classList.remove("flash", "invert", "crt-off");
        $("#boot").classList.remove("crt-off");
        vfield.replaceChildren();
        document.title = baseTitle;
        favicon.href = baseIcon;
        stopHorror = null;
        resolve();
      };
      stopHorror = end;

      const onTime = () => { if (audio.currentTime >= HORROR_START) startVisuals(); };
      const useFallback = () => {
        if (fallbackStart || done) return;
        fallbackStart = performance.now() - (audio && audio.currentTime ? audio.currentTime * 1000 : 0);
        startVisuals();
      };

      if (!audio) { useFallback(); cueRaf = requestAnimationFrame(cueLoop); return; }
      audio.muted = muted;
      audio.currentTime = 0;
      audio.addEventListener("ended", end, { once: true });
      audio.addEventListener("error", useFallback, { once: true });
      if (HORROR_START > 0) audio.addEventListener("timeupdate", onTime);
      else startVisuals();
      audio.play().catch(useFallback);
      cueRaf = requestAnimationFrame(cueLoop);
      // safety net in case "ended" never arrives
      timers.push(setTimeout(() => { if (!fallbackStart) end(); }, (FALLBACK_LENGTH + 4) * 1000));
    });
  }

  async function runBoot() {
    if (started) return;
    started = true;
    initAudio();
    prepareIntroAudio();
    body.classList.add("powering");
    await wait(450);

    body.classList.add("beam-on");
    blip(220, 0.6, "sine", 0.05, 660);
    await wait(650);

    body.classList.add("frame-on");
    blip(1400, 0.08, "triangle", 0.03);
    await wait(850);

    const log = $("#bootlog");
    const bar = $(".bootbar i");
    let i = 0;
    let horrorDone = null;
    for (const line of LINES) {
      if (finished) return;
      if (line.horror) horrorDone = playHorror();
      const row = document.createElement("div");
      if (line.cls) row.className = line.cls;
      log.appendChild(row);
      row.classList.add("caret");
      if (line.v) {
        const label = document.createElement("span");
        row.appendChild(label);
        await typeInto(label, line.t + " ", 14);
        const dots = document.createElement("span");
        dots.className = "dim";
        row.appendChild(dots);
        await typeInto(dots, ".".repeat(Math.max(3, DOTS - line.t.length)), 4);
        await wait(90 + Math.random() * 160);
        const val = document.createElement("span");
        val.className = line.amb ? "amb" : "ok";
        val.textContent = " " + line.v;
        row.appendChild(val);
        blip(line.amb ? 660 : 1320, 0.06, "square", 0.02);
      } else {
        await typeInto(row, line.t, line.cls === "big" ? 22 : 12);
      }
      row.classList.remove("caret");
      i++;
      bar.style.width = Math.round((i / LINES.length) * 100) + "%";
      await wait(line.t ? 70 : 120);
    }
    if (horrorDone) await horrorDone;
    if (finished) return;
    blip(880, 0.12, "triangle", 0.04, 1760);
    await wait(500);
    finish();
  }

  function finish() {
    if (finished) return;
    finished = true;
    skipping = true;
    if (stopHorror) stopHorror();
    if (introAudio) introAudio.pause();
    startBgm();
    startBgClips();
    body.classList.remove("booting");
    body.classList.add("ready");
    sessionStorage.setItem("dm-booted", "1");
    setTimeout(() => $('[role="tab"][aria-selected="true"]').focus({ preventScroll: true }), 50);
  }

  function powerOn() { runBoot(); }

  $("#power").addEventListener("click", powerOn);
  $("#skip").addEventListener("click", () => { initAudio(); finish(); });
  document.addEventListener("keydown", (e) => {
    if (!body.classList.contains("booting")) return;
    if (e.key === "Escape") { finish(); return; }
    if (!started && !e.ctrlKey && !e.metaKey && !e.altKey && e.key !== "Tab") { e.preventDefault(); powerOn(); }
  });

  $("#replay").addEventListener("click", () => {
    sessionStorage.removeItem("dm-booted");
    location.reload();
  });

  // Returning in the same tab, or reduced-motion users: go straight to the device.
  if (sessionStorage.getItem("dm-booted") === "1" || reduceMotion) finish();

  /* ---------------- tabs ---------------- */
  const tabs = $$('[role="tab"]');
  function select(tab, focus = true) {
    if (!tab || tab.getAttribute("aria-selected") === "true") return;
    tabs.forEach((t) => {
      const on = t === tab;
      t.setAttribute("aria-selected", String(on));
      t.tabIndex = on ? 0 : -1;
      const panel = document.getElementById(t.getAttribute("aria-controls"));
      panel.hidden = !on;
      if (on) {
        panel.classList.remove("enter");
        void panel.offsetWidth; // restart animation
        panel.classList.add("enter");
        $(".screen").scrollTop = 0;
      }
    });
    if (focus) tab.focus({ preventScroll: true });
    if (focus) playSfx("select");
    history.replaceState(null, "", "#" + tab.id.replace("tab-", ""));
  }
  tabs.forEach((t) => t.addEventListener("click", () => select(t)));
  $$("[data-goto]").forEach((b) => b.addEventListener("click", (e) => {
    e.preventDefault();
    select($("#tab-" + b.dataset.goto));
  }));

  function cycle(dir) {
    const i = tabs.findIndex((t) => t.getAttribute("aria-selected") === "true");
    select(tabs[(i + dir + tabs.length) % tabs.length]);
  }
  document.addEventListener("keydown", (e) => {
    if (!body.classList.contains("ready") || e.ctrlKey || e.metaKey || e.altKey) return;
    const k = e.key.toLowerCase();
    if (k === "q") cycle(-1);
    else if (k === "e") cycle(1);
    else if (k.length === 1 && k >= "1" && k <= String(tabs.length)) select(tabs[+k - 1]);
    else if (document.activeElement?.getAttribute("role") === "tab") {
      if (k === "arrowright") { e.preventDefault(); cycle(1); }
      if (k === "arrowleft") { e.preventDefault(); cycle(-1); }
    }
  });

  const fromHash = () => {
    const t = $("#tab-" + location.hash.slice(1));
    if (t) select(t, false);
  };
  fromHash();
  window.addEventListener("hashchange", fromHash);

  /* ---------------- download button ---------------- */
  const toast = $("#toast");
  let toastTimer;
  function showToast(msg) {
    toast.textContent = msg;
    toast.classList.add("show");
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => toast.classList.remove("show"), 2200);
  }
  const dl = $("#dl");
  const warn = $("#warn");
  let warnReturn = null;
  function openWarn() {
    initAudio();
    warnReturn = document.activeElement;
    warn.hidden = false;
    body.classList.add("modal-open");
    blip(520, 0.12, "square", 0.03, 260);
    setTimeout(() => blip(520, 0.12, "square", 0.03, 260), 180);
    $("#warn-read").focus();
  }
  function closeWarn() {
    if (warn.hidden) return;
    warn.hidden = true;
    body.classList.remove("modal-open");
    if (warnReturn) warnReturn.focus({ preventScroll: true });
  }
  $("#warn-close").addEventListener("click", closeWarn);
  warn.addEventListener("click", (e) => { if (e.target === warn) closeWarn(); });
  $("#warn-read").addEventListener("click", () => { closeWarn(); select($("#tab-mustread")); });
  $("#warn-dl").href = RELEASE_URL || "#";
  $("#warn-dl").addEventListener("click", () => { setTimeout(closeWarn, 100); });
  document.addEventListener("keydown", (e) => {
    if (warn.hidden) return;
    if (e.key === "Escape") { e.preventDefault(); closeWarn(); return; }
    if (e.key === "Tab") { // keep focus inside the window
      const f = $$("button, a[href]", warn);
      const first = f[0], last = f[f.length - 1];
      if (e.shiftKey && document.activeElement === first) { e.preventDefault(); last.focus(); }
      else if (!e.shiftKey && document.activeElement === last) { e.preventDefault(); first.focus(); }
    }
    e.stopImmediatePropagation(); // no tab switching behind the window
  }, true);

  /* ---------------- HQ: contact window ---------------- */
  const contact = $("#contact");
  const ctCopy = $("#ct-copy");
  let ctReturn = null;
  function openContact(card) {
    initAudio();
    ctReturn = card;
    $("#ct-role").textContent = card.dataset.role.toUpperCase();
    $("#ct-name").textContent = card.dataset.name;
    $("#ct-discord").textContent = card.dataset.discord;
    ctCopy.textContent = "COPY";
    contact.hidden = false;
    body.classList.add("modal-open");
    blip(1320, 0.06, "square", 0.02);
    ctCopy.focus();
  }
  function closeContact() {
    if (contact.hidden) return;
    contact.hidden = true;
    body.classList.remove("modal-open");
    if (ctReturn) ctReturn.focus({ preventScroll: true });
  }
  $$(".crew-card").forEach((c) => c.addEventListener("click", () => openContact(c)));
  $("#ct-close").addEventListener("click", closeContact);
  contact.addEventListener("click", (e) => { if (e.target === contact) closeContact(); });
  ctCopy.addEventListener("click", async () => {
    const name = $("#ct-discord").textContent;
    let ok = false;
    try { await navigator.clipboard.writeText(name); ok = true; } catch {
      // older browsers / no permission: select the name so the visitor can copy it
      const range = document.createRange();
      range.selectNodeContents($("#ct-discord"));
      const sel = getSelection();
      sel.removeAllRanges();
      sel.addRange(range);
    }
    ctCopy.textContent = ok ? "COPIED" : "SELECTED";
    blip(ok ? 1760 : 880, 0.05, "triangle", 0.02);
  });
  document.addEventListener("keydown", (e) => {
    if (contact.hidden) return;
    if (e.key === "Escape") { e.preventDefault(); closeContact(); return; }
    if (e.key === "Tab") {
      const f = $$("button", contact);
      const first = f[0], last = f[f.length - 1];
      if (e.shiftKey && document.activeElement === first) { e.preventDefault(); last.focus(); }
      else if (!e.shiftKey && document.activeElement === last) { e.preventDefault(); first.focus(); }
    }
    e.stopImmediatePropagation();
  }, true);

  if (RELEASE_URL) {
    dl.classList.add("live");
    dl.querySelector(".dl-soon").hidden = true;
    dl.addEventListener("click", openWarn);
    dl.addEventListener("mouseenter", () => blip(700, 0.04, "triangle", 0.02));
    const note = $("#dl-note");
    note.textContent = "v0.1.0-alpha · Windows · ";
    const rel = document.createElement("a");
    rel.href = RELEASE_PAGE;
    rel.target = "_blank";
    rel.rel = "noopener";
    rel.textContent = "release page and checksum";
    note.appendChild(rel);
  } else {
    dl.addEventListener("click", () => {
      initAudio();
      blip(180, 0.18, "square", 0.03, 120);
      showToast("SUPPLY DROP NOT AVAILABLE — COMING SOON");
    });
    dl.addEventListener("mouseenter", () => blip(700, 0.04, "triangle", 0.02));
  }

  /* ---------------- download counter ("operators in the field") ---------------- */
  // Sum of the download counts of every .zip in this repository's GitHub releases. GitHub's public API
  // allows 60 requests an hour per visitor, so the number is kept in the browser for 10 minutes.
  const RELEASES_API = "https://api.github.com/repos/KonnektorHUN1/mgsv-turned-coop/releases?per_page=100";
  const COUNT_KEY = "dm-dlcount";
  const COUNT_TTL = 10 * 60 * 1000;
  const fcBox = $("#field-count");
  const fcNum = $("#fc-num");
  function showCount(n) {
    fcBox.hidden = false;
    const fmt = (v) => Math.round(v).toLocaleString("en-US");
    fcNum.textContent = fmt(n);
    fcBox.dataset.n = String(n);
  }
  function countUp() {
    // quick count-up each time the Download tab opens; always ends on the real number
    const n = Number(fcBox.dataset.n);
    if (!(n >= 2) || reduceMotion || document.hidden) return;
    const fmt = (v) => Math.round(v).toLocaleString("en-US");
    const t0 = performance.now(), dur = 900;
    const step = (t) => {
      const k = Math.min(1, (t - t0) / dur);
      fcNum.textContent = fmt(n * (1 - (1 - k) ** 3));
      if (k < 1) requestAnimationFrame(step);
    };
    requestAnimationFrame(step);
    setTimeout(() => { fcNum.textContent = fmt(n); }, dur + 100);
  }
  new MutationObserver(() => { if (!$("#p-download").hidden) countUp(); })
    .observe($("#p-download"), { attributes: true, attributeFilter: ["hidden"] });
  async function loadCount() {
    let cached = null;
    try { cached = JSON.parse(localStorage.getItem(COUNT_KEY)); } catch { cached = null; }
    if (cached && Date.now() - cached.t < COUNT_TTL) { showCount(cached.n); return; }
    try {
      const res = await fetch(RELEASES_API, { headers: { Accept: "application/vnd.github+json" } });
      if (!res.ok) throw new Error(res.status);
      const releases = await res.json();
      const n = releases.flatMap((r) => r.assets || [])
        .filter((a) => /\.zip$/i.test(a.name))
        .reduce((sum, a) => sum + (a.download_count || 0), 0);
      localStorage.setItem(COUNT_KEY, JSON.stringify({ n, t: Date.now() }));
      showCount(n);
    } catch {
      if (cached) showCount(cached.n); // offline or rate-limited: last known number; otherwise stay hidden
    }
  }
  if (RELEASE_URL) loadCount();

  /* ---------------- clock ---------------- */
  const clock = $("#clock");
  const pad = (n) => String(n).padStart(2, "0");
  const tickClock = () => {
    const d = new Date();
    clock.textContent = `${pad(d.getHours())}:${pad(d.getMinutes())}:${pad(d.getSeconds())}`;
  };
  tickClock();
  setInterval(tickClock, 1000);

  /* ---------------- hologram tilt ---------------- */
  const device = $("#device");
  if (!reduceMotion && matchMedia("(pointer: fine)").matches) {
    let raf = 0;
    window.addEventListener("mousemove", (e) => {
      if (!body.classList.contains("ready")) return;
      cancelAnimationFrame(raf);
      raf = requestAnimationFrame(() => {
        const dx = e.clientX / innerWidth - 0.5;
        const dy = e.clientY / innerHeight - 0.5;
        device.style.transform = `perspective(1600px) rotateX(${(-dy * 3).toFixed(2)}deg) rotateY(${(dx * 4).toFixed(2)}deg)`;
      });
    });
    document.addEventListener("mouseleave", () => { device.style.transform = ""; });
  }
})();
