# Workshop material for QM Core

| File | Use |
| --- | --- |
| `thumbnail.png` | Workbench project thumbnail (Project Settings), 512x512 |
| `preview.png` | Workshop preview image, 1920x1080, under the 2 MB limit |
| `features.png` | Workshop screenshot: what QM does |
| `next.png` | Workshop screenshot: coming in 1.9.1 (planned features marked) |
| `QM_Core.en.txt`, `QM_Core.de.txt` | summary and description |

The images are built from `src/*.html`: the locker lid in `src/lid.png` and `src/lid_center.png` is cut from an in-game
screenshot (6 December 2026, HUD on, so only the lid is used); the QUARTERMASTER stencil in `src/stencil.png` is cut from
`QM_Core/Assets/QM/Locker/Data/QM_Locker_decal_A.png` and `_BCR.png`; font JetBrains Mono (installed system-wide). Render them again with:

```
cd docs/workshop/src
for f in preview features next; do
  brave --headless=new --hide-scrollbars --allow-file-access-from-files --window-size=1920,1080 \
    --screenshot=../$f.png "file://$PWD/$f.html"
done
brave --headless=new --hide-scrollbars --allow-file-access-from-files --window-size=512,512 \
  --screenshot=../thumbnail.png "file://$PWD/thumbnail.html"
```

To do: a sharper HUD-off screenshot of the whole locker for the preview, and in-game screenshots of the deploy menu with
roles and the arsenal with the filter.
