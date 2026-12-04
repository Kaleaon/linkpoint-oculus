# M5.3 — avatar appearance / wearables (Dec 4, 2026)

The logic half of M5.3: the shell-side wearable slots and outfit
state the VR panel drives. `AvatarAppearance`
(`include/linkpoint_oculus/xr_appearance.h`,
`src/xr_appearance.cpp`).

## What it does

- **Wearable slots** — SL's classic fifteen: four body parts
  (shape, skin, hair, eyes) and eleven clothing slots (shirt,
  pants, shoes, skirt, jacket, gloves, socks, underpants,
  undershirt, alpha, tattoo). One wearable per slot; wearing
  into an occupied slot replaces the occupant, SL behaviour
  (kRemoved for the occupant, then kWorn). Attachments are NOT
  here — attach points live in the inventory browser (M5.2);
  appearance is what the avatar wears, not what it holds.
- **Wear rules** — wear() refuses an invalid wearable, the same
  id already worn in this slot, and the same id worn in another
  slot (one item, one slot — the grid would never hand the
  shell the same wearable twice). remove_slot() / remove_item()
  take a wearable off. A refused call leaves the worn set, the
  outfits, and the bake flag untouched.
- **Outfits** — named snapshots of the worn set. save_outfit()
  snapshots the current set (duplicate names and the cap —
  default 64 — refused); apply_outfit() makes the worn set
  exactly the snapshot, emitting kRemoved / kWorn per changed
  slot in slot order, then a kOutfitApplied record; applying
  the outfit already worn is a no-op success (only the applied
  record, bake flag untouched). remove_outfit() forgets one.
  Saved outfits are snapshots: later wears don't change them.
- **Bake flag** — any wear / remove / apply that changes the
  worn set marks the appearance dirty (needs_bake()); the
  baked texture upload is the core's job once the lp_*
  appearance surface exists, and mark_baked() clears the flag
  when the core reports the bake done.

## What it does not do

- No `lp_*` appearance surface exists in linkpoint-base yet —
  the worn set is the shell-side state the core calls will
  feed when that surface lands (follow-up, not a blocker); the
  shell invents no appearance protocol. Wear / remove / apply
  only *record* the request as events; the grid-side effect is
  the core's job.
- No rendering: the Filament leg drawing the avatar and the
  baked-appearance upload are the Windows-gated next chunks.
- No inventory coupling: the inventory browser's wear() (M5.2)
  and this module's wear() converge when the lp_* surface
  lands; until then they are separate shell-side states.

## Verification

probe_harness: 998 checks, 0 failures (63 new) — direct
`g++ -Wall -Wextra` clean, CMake build + ctest clean. Covers
slot names / body-part split, wearable + config validity, wear
into empty slots, same-id refusals, replace-on-wear events,
remove by slot and by id, the bake flag, outfit save /
duplicate / cap / snapshot isolation, apply ordering and the
no-op re-apply, and outfit removal.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET and
UNVERIFIED-AGAINST-REAL-DLL until a Windows + Rift run proves
it against live grid data.
