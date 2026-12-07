# Workshop material for QM Core

| File | Use |
| --- | --- |
| `thumbnail.png` | Workbench project thumbnail (Project Settings), 512x512 |
| `preview.png` | Workshop preview image, 1920x1080, under the 2 MB limit |
| `features.png` | Workshop screenshot: what QM does |
| `QM_Core.en.txt`, `QM_Core.de.txt` | summary and description |

The images are drawn from `src/*.html`: the locker in `src/crate.svg`, the QUARTERMASTER stencil in `src/stencil.png`
(cut from `QM_Core/Assets/QM/Locker/Data/QM_Locker_decal_A.png` and `_BCR.png`), font JetBrains Mono (installed
system-wide). Render them again with:

```
cd docs/workshop/src
for f in preview features; do
  brave --headless=new --hide-scrollbars --allow-file-access-from-files --window-size=1920,1080 \
    --screenshot=../$f.png "file://$PWD/$f.html"
done
brave --headless=new --hide-scrollbars --allow-file-access-from-files --window-size=512,512 \
  --screenshot=../thumbnail.png "file://$PWD/thumbnail.html"
```

In-game screenshots (locker in the world, deploy menu with roles, arsenal with the filter) are still to come.
