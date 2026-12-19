# Workshop material for QM Core

| File | Use |
| --- | --- |
| `thumbnail.png` | Workbench project thumbnail (Project Settings), 512x512 |
| `preview.png` | Workshop preview image, 1920x1080, under the 2 MB limit |
| `features.png` | Workshop screenshot: what QM does |
| `next.png` | Workshop screenshot: coming in 1.9.1 (planned features marked) |
| `showcase-1-intro.png` … `showcase-5-roadmap.png` | Series of five posts for the official Arma Discord (#enf_showcase), from `src/showcase/` |
| `release-1.9.1-1-gamemaster.png` … `release-1.9.1-4-next.png` | Workshop screenshots and Discord posts for 1.9.1, from `src/release-1.9.1/` (in-game shots from the dev server, 10 December 2026, in `src/release-1.9.1/shots/`) |
| `release-1.9.2-1-save.png` | Workshop screenshot and Discord post for 1.9.2: Save and close saves, from `src/release-1.9.2/1-save.html` (in-game shots from the dev server, 10 December 2026, in `src/release-1.9.2/shots/`) |
| `release-1.9.2-next.png` | Workshop screenshot for 1.9.2: coming in 1.9.3, from `src/release-1.9.2/next.html` |
| `release-1.9.6-1-roles-off.png`, `release-1.9.6-2-gm-tools.png`, `release-1.9.6-next.png` | Workshop screenshots and Discord post for 1.9.6 (QM roles optional, GM tools, next feature release), from `src/release-1.9.6/` (in-game shots from the dev server, 10 December 2026, in `src/release-1.9.6/shots/`) |
| `release-1.9.7-1-uniforms.png`, `release-1.9.7-2-base-kit.png`, `release-1.9.7-3-loadouts.png`, `release-1.9.7-next.png` | Workshop screenshots and Discord post for 1.9.7 (uniforms of any faction, base kit without roles, loadouts, next feature release), from `src/release-1.9.7/` (in-game shots from the group test server, 11 December 2026, in `src/release-1.9.7/shots/`) |
| `release-1.9.10-1-ammo.png`, `release-1.9.10-2-loadouts.png`, `release-1.9.10-3-arsenal.png`, `release-1.9.10-next.png` | Workshop screenshots and Discord post for 1.9.10 (ammo for the team, loadouts for several factions and roles, arsenal item selection with review page, next feature release), from `src/release-1.9.10/` (in-game shots from the Fsch test server, 18 and 19 December 2026, in `src/release-1.9.10/shots/`) |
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
for f in 1-gamemaster 2-locker 3-arsenal 4-next; do
  brave --headless=new --hide-scrollbars --allow-file-access-from-files --window-size=1920,1080 \
    --screenshot=../release-1.9.1-$f.png "file://$PWD/release-1.9.1/$f.html"
done
brave --headless=new --hide-scrollbars --allow-file-access-from-files --window-size=1920,1080 \
  --screenshot=../release-1.9.2-next.png "file://$PWD/release-1.9.2/next.html"
brave --headless=new --hide-scrollbars --allow-file-access-from-files --window-size=1920,1080 \
  --screenshot=../release-1.9.2-1-save.png "file://$PWD/release-1.9.2/1-save.html"
for f in 1-roles-off 2-gm-tools next; do
  brave --headless=new --hide-scrollbars --allow-file-access-from-files --window-size=1920,1080 \
    --screenshot="$PWD/../release-1.9.6-$f.png" "file://$PWD/release-1.9.6/$f.html"
done
for f in 1-uniforms 2-base-kit 3-loadouts next; do
  brave --headless=new --hide-scrollbars --allow-file-access-from-files --window-size=1920,1080 \
    --screenshot="$PWD/../release-1.9.7-$f.png" "file://$PWD/release-1.9.7/$f.html"
done
for f in 1-ammo 2-loadouts 3-arsenal next; do
  brave --headless=new --hide-scrollbars --allow-file-access-from-files --window-size=1920,1080 \
    --screenshot="$PWD/../release-1.9.10-$f.png" "file://$PWD/release-1.9.10/$f.html"
done
for f in 1-intro 2-roles 3-arsenal 4-locker 5-roadmap; do
  brave --headless=new --hide-scrollbars --allow-file-access-from-files --window-size=1920,1080 \
    --screenshot=../showcase-$f.png "file://$PWD/showcase/$f.html"
done
```

To do: a sharper HUD-off screenshot of the whole locker for the preview, and in-game screenshots of the deploy menu with
roles and the arsenal with the filter.
