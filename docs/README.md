# 🌐 Kryonux website

Static site published at https://wh1laye.github.io/Kryonux/ and https://kryonux.pages.dev/.

## 🗺️ Pages

| Path | Page |
| :--- | :--- |
| `/` | Home |
| `handbook/`, `handbook/en/` | Handbook (Russian and English) |
| `releases/` | Releases |
| `news/` | News |
| `compare/` | Comparison with other distributions |
| `hardware/` | Hardware compatibility |
| `status/` | Build status |
| `security/` | Security model |
| `forum/` | Forum |

## 📚 Content

The handbook (`handbook/`, `handbook/en/`) covers installation, recovery with `kryonux-rescue`, kpkg architecture (overlays, cache, sandbox, rollback), the recipe guide and the `kryntal` shell (Flow, Context, Recovery, fallback). `releases/` lists artifacts, verification, recovery and known issues; `hardware/` has the supported hardware table.

## 🌍 Languages

Pages are written in Russian. English is provided by `i18n.js` dictionaries, and the handbook has a separate English page in `handbook/en/`.

## 🎨 Assets

`logo.svg`, `logo.png`, `icon.svg`, `favicon.ico`, `apple-touch-icon.png`, `og.png` and the icons in `icons/`.

## ✅ Checks

```sh
node tools/test-site.js
```

## 📜 License

Copyright © 2026 The Kryonux Project. Licensed under GNU GPLv3.
