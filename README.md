# Prompt Decorator (Geode mod for Geometry Dash)

Send a level and a prompt, wait while an AI decorates it in the editor, then preview and choose
whether you like it. UI palette: purple (#8B5CF6) on a light dark blue panel (#304296).

## Getting the .geode file
A `.geode` is a zip that contains the **compiled** mod (`.dll` for Windows, etc.) plus `mod.json`,
so it has to be built with the Geode toolchain. This project is the source. Two ways to build it:

**A. In the cloud (nothing to install)**
1. Make a GitHub repo and upload this folder's contents (`CMakeLists.txt`, `mod.json`, `src/`,
   `.github/`) so they sit at the repo root.
2. Open the repo's **Actions** tab -> **Build .geode** -> **Run workflow**.
3. When it finishes (about 10 minutes), open the run and download **Build Output**. Inside is
   `yourname.prompt-decorator.geode` for Windows, macOS, iOS and Android.
4. Put it in your Geode `mods` folder (Windows: `geode\mods` inside your GD folder) and restart GD.

**B. Locally:** install the Geode CLI and SDK v5.11.2, set `GEODE_SDK`, run `geode build`; the
`.geode` appears in the `build` folder.

## Game versions
`mod.json` sets `gd` to `*` on every platform, so it is accepted on both **GD 2.208 and 2.2081**
(Geode 5.x supports both). The `geode` field is `5.11.2`: your Geode must be **5.11.2 or newer within
5.x**; check the version at the top of Geode's mod list. If the mod still does not appear, open the
mod list and look for it under "failed to load", or check `geode/logs`; the reason is listed there.

## Build notes (Geode v5.11.2)
Written for **Geode v5.11.2** (C++23, set in `CMakeLists.txt`). v5 API notes already applied:
`Popup` is non-templated and `Popup::init(w, h, bg, bgRect)`; web requests use
`async::TaskHolder<web::WebResponse>` with `.spawn(...)`; callbacks are `geode::Function`
(move-only), and nothing here copies a callback. Edit `id` and `developer` in `mod.json` first.
In GD: Geode -> this mod -> settings, paste your Anthropic API key.

## The flow
1. **Get the level.** Open a level in your own editor, or open a *downloaded* online level's page.
   On a downloaded level, **AI Decorate** asks you to download it first, and only works if the
   creator allows copies (it uses GD's own copy button, so GD's copy rules apply).
2. **Send.** Pick a theme or type a prompt, choose density, press **Send**. For a downloaded level,
   GD asks to copy it to your editor; confirm and the copy opens in the editor.
3. **Wait.** A wait screen shows what the AI found in your level (length, object count, height),
   its 3-line plan, and which step it is on. Cancel any time.
4. **Preview.** The decoration is placed in the editor and a purple bar appears at the top:
   - **Love it**: saves the level.
   - **Change it**: type what to change ("more lava, less clutter at the end"); it removes the
     attempt and redoes it with your notes.
   - **Not for me**: removes everything it placed.
   The editor stays usable under the bar, so scroll and zoom to inspect before choosing.

## Preset themes
Hell, Space, Dungeon, Fire, Water, Ocean, Galaxy, Realistic, Cartoony, Goofy.
Tapping a chip fills the text box (you can edit it) and sends a style guide to the model covering
composition, scale, rotation and color habits. Tap it again to clear. Edit `src/Themes.hpp` to tweak.

## Sprite catalog (so the AI can see)
Press **Sprites** in the popup, then **Build Catalog** (one time, a few minutes).
- Every decoration object is drawn into 1024px contact sheets (8x8 cells, ID printed under each).
- Each sheet goes to a vision model (setting: Catalog Model, default a small cheap one) which
  returns a short description per ID. Sizes in blocks come from the real sprites.
- Cached in the mod's save folder as `sprite-catalog.json`, keyed to your GD version and the ID
  list. It checkpoints after each sheet, so Cancel then Resume works.
- Decorating then sends `id|WxH|description` lines instead of bare IDs, and pieces that would pile
  on top of each other (by cataloged size) are skipped.
- To rebuild from scratch, delete `sprite-catalog.json` from the save folder.

Without a catalog the mod still works, using bare IDs.

## How decorating works
- Reads non-decoration, non-trigger objects (id, x, y in grid units, sampled to ~400).
- Asks a small model for a 3-line plan, then the main model for placements:
  `{"o":[[id,x,y,rot,scale,flip,color],...]}`.
- Drops any ID that GD does not classify as `GameObjectType::Decoration` (or that has no catalog
  entry), anything within 0.8 block of gameplay, and anything crowding another piece.
- The whole pass is one undo entry.

## Privacy / cost
Decorating sends only object IDs and positions (no level name or creator). The catalog build sends
images of GD's own decoration sprites, never your levels. A decorate run with the catalog sends
roughly 10-15k input tokens; the catalog build is ~15 small image requests. The API key is stored
in plain text in the mod's save data.
