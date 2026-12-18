# TamaPoke web installer

A one-click page that flashes the firmware and loads the sprites from the browser
(Chrome/Edge), with no Arduino or drivers. It uses
[ESP Web Tools](https://esphome.github.io/esp-web-tools/) to flash and **Web
Serial** to push the sprites to the SD with the firmware's `PUT` protocol (the
same one as `tools/send_sd.py`).

## Contents

- `index.html` — the page (flashing + sprite loader).
- `manifest.json` — ESP Web Tools config (points at the firmware).
- `firmware/bootloader.bin`, `partitions.bin`, `boot_app0.bin`, `app.bin` — what
  the installer flashes, each at its own offset. They skip the NVS
  (`0x9000`–`0xE000`), so updating keeps the saved Pokémon.
- `firmware/tamapoke.bin` — combined firmware for flashing by hand at `0x0`.
  **It overwrites the NVS with `0xFF`, so it wipes the save**: don't point an
  update manifest at it.
- `oppdater.html` + `update.json` — USB update for a watch that already runs
  TamaPoke. It writes `firmware/boot_app0.bin` at `0xE000` and `firmware/app.bin`
  at `0x10000` only, with erase disabled, so NVS (`0x9000`–`0xE000`) and the
  FAT partition stay. Copy the Arduino sketch `.bin` (the file esptool writes
  at `0x10000`, not the merged image) over `web/firmware/app.bin`.
- `sprites.pak` — all the sprites in one bundle (TPAK), so the page sends them in
  one click. **Generated** by `tools/pack_bundle.py` (gitignored by default — see
  *Hosting the sprites* below).

## Regenerate

After changing the firmware or the sprites:

```bash
bash tools/build_web.sh        # recompiles -> firmware/*.bin AND rebuilds sprites.pak
```

## Test locally

Web Serial and ESP Web Tools need a **secure context**: `https://` or
`http://localhost`. To test:

```bash
cd web && python3 -m http.server 8000
# open http://localhost:8000 in Chrome/Edge
```

## End-user flow

1. **Install TamaPoke** → flashes the firmware (pick the USB port). The page does
   not erase the flash, so a pet already saved in NVS stays.
2. **Connect board** + **Load sprites** → downloads `sprites.pak` and copies it to
   the microSD over USB (progress bar, ~8–10 min). Close the step-1 install tab
   first: only one program can use the port at a time.
3. Restart (PWR button) → choose your starter and play.

A hidden "pick them manually" option lets advanced users send their own `.bin`.

## Hosting the sprites

`sprites.pak` is ~58 MB and **gitignored** so it doesn't bloat the repo. To make
the one-click sprite loader work on a real deployment, pick one:

- **Commit it** — add `web/sprites.pak` to git and serve it from Pages. Simple,
  but doubles the repo's sprite size.
- **Release asset** — attach `sprites.pak` to a GitHub Release and change the
  `fetch('sprites.pak')` URL in `index.html` to the release URL (keeps the repo
  small; watch out for CORS on the asset host).

All sprites are from PMD SpriteCollab, CC BY-NC (non-commercial sharing with
attribution is allowed); see [`../CREDITS.md`](../CREDITS.md).

## Deploy (GitHub Pages)

1. Repo settings → Pages → serve from `main`, folder `/web` (or move `web/` to
   `docs/`). Pages gives HTTPS automatically.
2. URL ends up at `https://<user>.github.io/<repo>/`.

> **Pages on private repos** needs GitHub Pro/Team. If you make the repo
> **public** to use Pages for free, decide about the sprites first (see above and
> CREDITS).

## Update a watch that already has a pet

`oppdater.html` (Norwegian) flashes only `firmware/app.bin` at `0x10000` and
`firmware/boot_app0.bin` at `0xE000`. `new_install_prompt_erase` is false, so
NVS (`0x9000`) is not erased. Copy the Arduino sketch `.bin` (the file written
at `0x10000`, not the merged `firmware/tamapoke.bin`) over `firmware/app.bin`
before publishing the page.

## Limitations

- Desktop **Chrome/Edge** only (Web Serial isn't in Firefox/Safari).
