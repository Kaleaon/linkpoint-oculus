# M5 inventory in VR — browse / wear / rez (Dec 4, 2026)

The M5.2 chunk: browsing the wearer's inventory from a VR panel,
wearing clothes, attaching objects, and rezzing objects in-world.
Logic half only — nothing here calls OpenXR, nothing renders,
nothing talks to the grid.

## What landed

- `include/linkpoint_oculus/xr_inventory.h` + `src/xr_inventory.cpp`:
  - `InventoryItem`: id (grid UUID string, non-empty, <= 128 chars,
    unique within a browser), name (non-empty, <= 128 chars), type,
    parent_id (empty = root level). Types mirror SL's inventory
    types: folder, object, clothing, bodypart, texture, script,
    notecard, landmark, gesture, sound, animation, callingcard,
    other. Only folders contain children, only clothing / bodyparts
    wear, only objects attach or rez.
  - `InventoryBrowser`: the tree (a flat id → item map; the tree
    is derived from parent_id) plus the current folder plus the
    worn / attached sets. Every mutating call clears `events()`
    first and then pushes that call's events, so `events()` always
    reads as "what this call did". A refused call leaves the tree,
    the navigation, and the worn / attached sets untouched.
  - **Tree:** `add_item` (parent must exist and be a folder, or
    empty for root level; duplicate ids and the `max_items` cap
    refused), `children_of` (folders first, then name ascending,
    id breaks ties — the panel list), `path_to` (breadcrumb names
    from the root down), `move_item` (into itself or one of its own
    descendants refused; moving a folder moves its whole subtree;
    moving to the parent it already has is a silent no-op),
    `remove_item` (a folder drops its whole subtree; anything worn
    or attached inside is unworn / detached silently, covered by
    the one removal event; navigation falls back to the root when
    the current folder was removed).
  - **Navigation:** `open_folder` / `go_up` / `go_root`,
    `visible_items()` is the current folder's children. Going up
    or to the root emits `kFolderOpened` for the folder landed on
    (empty id for the root); already at the root both are silent
    no-ops.
  - **Wear:** `wear()` takes clothing and body parts on
    (already-worn refused, wear order kept in `worn_items()`),
    `detach()` takes a worn wearable or an attached object off,
    `attach()` puts an object on a numbered point 1–40 (SL's
    classic attachment points) — attaching to an occupied point
    detaches the occupant first, SL behaviour, and moving an
    already-attached object to a new point emits detach + attach;
    the same point is a refusal.
  - **Rez:** `rez()` requests an in-world copy of an object and
    records nothing beyond the event — the inventory item stays,
    the core executes the rez once the `lp_*` surface exists.
  - `InventoryConfig`: `max_items` (default 4096, in [1, 65536]).
- Harness: 69 new checks (859 total, 0 failures) — item + config
  validity, cap refusal, duplicate / unknown-parent / non-folder
  parent refusals, children ordering (folders first, name order),
  breadcrumbs, move (ok / no-op / self / descendant / non-folder
  / unknown), navigation (open / up / root / silent no-ops /
  panel list), wear (types, already-worn, order), attach (range,
  occupant replacement, point move, same-point refusal),
  detach (worn / attached / refusals), rez (object only, item
  stays), subtree removal (unwears inside, resets navigation),
  refused calls leave state alone, event + type names.
- The harness caught a real bug before landing: `remove_item`
  decided whether the current folder sat inside the removed
  subtree *after* erasing the items, so the path lookup could
  never find them and navigation never fell back to the root.
  The check now runs against the collected subtree list before
  the erase.

## What this does NOT do (next chunks, all gated)

- **Filament / Win32 leg (Windows-gated):** drawing the VR
  inventory panel and feeding the real trigger / squeeze actions
  from the Touch controllers, plus the mirror-window inventory
  list the panel is browsed from.
- **Inventory feed + execution (base-gated):** no `lp_*`
  inventory surface exists in linkpoint-base yet — the tree is
  the shell-side state the core calls will feed when that surface
  lands, and wear / attach / rez only *request* the grid-side
  effect. The shell invents no inventory protocol.
- **Appearance (M5.3, follow-up):** baked appearance, outfit
  changes, and which wearable slots stack vs replace live in the
  appearance chunk, not here — this module wears one item at a
  time and lets the core enforce SL's slot rules.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: no MSVC build, no
runtime, no Rift on this VM. UNVERIFIED-AGAINST-REAL-DLL: the
tree proven only against the harness, never against live grid
inventory.
