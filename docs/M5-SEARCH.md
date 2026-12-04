# M5 search / directory + landmarks (Dec 4, 2026)

The M5.5 chunk: finding people, places, and events, and keeping
the wearer's landmarks for teleport. Logic half only — nothing
here calls OpenXR, nothing renders, nothing talks to the grid.

## What landed

- `include/linkpoint_oculus/xr_search.h` + `src/xr_search.cpp`:
  - `DirectoryEntry`: id (grid UUID string, non-empty, <= 128
    chars, unique within a directory), name (non-empty, <= 128
    chars), kind (person / place / event), description (<= 512
    chars, may be empty), region (<= 128 chars, may be empty),
    and an optional position (x, y in [0, 256], z in [-4096,
    4096], all finite) — a place the core has not resolved a
    position for yet is listed, not teleported to.
  - `SearchDirectory`: the entry list plus the last search's
    results. `search()` takes an ASCII case-insensitive
    substring query; `search_kind()` restricts it to one kind.
    An empty or whitespace-only query is refused — the directory
    is far too big to "list everything" — and so is a query past
    `max_query_chars`. A refused search leaves `results()`
    exactly as the previous search left them.
  - **Ranking:** name matches rank above description-only
    matches; within a rank, name ascending, id breaks ties.
    `results()` is capped at `max_results` (default 50) and is a
    snapshot: entries added or removed after a search do not
    change it until the next search, so the panel never shifts
    under the wearer's hand.
  - `SearchConfig`: `max_entries` (default 10000, in [1,
    65536]), `max_results` (default 50, in [1, 500]),
    `max_query_chars` (default 128, in [1, 512]).
  - `Landmark`: id (non-empty, <= 128 chars, unique within a
    store), name (non-empty, <= 128 chars, unique within a
    store — the panel lists by name), region (non-empty, <= 128
    chars), position (same ranges as a directory position).
  - `LandmarkStore`: `add_landmark` (duplicate id or name
    refused, cap refused), `remove_landmark` (unknown id
    refused), `rename_landmark` (unknown id, empty / over-long
    name, or a name another landmark holds refused; renaming to
    the name it already has is a silent no-op), `landmark()` /
    `landmark_named()` lookups (a miss is a normal false, not an
    error), `landmarks()` (name ascending, id breaks ties), and
    `teleport_target()` — the landmark's position, the feet
    position the AvatarRig teleports to (unknown id refused,
    `out` left alone; NULL output refused).
  - `LandmarkConfig`: `max_landmarks` (default 256, in [1,
    4096]).
- Harness: 76 new checks (935 total, 0 failures) — entry +
  landmark + config validity (empty / over-long fields, unknown
  kind, position ranges, non-finite z, a place without a
  position accepted), add / remove / duplicate / cap, ranking
  (name before description-only, name order, case-insensitive,
  kind filter, no-match is empty results not an error), query
  refusals (empty, whitespace-only, over-long — results
  untouched), result cap (best-ranked kept) + snapshot semantics
  (add / remove after a search invisible until re-search),
  landmark store (duplicate id / name, cap, name-order listing,
  rename ok / duplicate / same-name no-op / unknown / empty,
  lookups by id and by name, has_landmark), teleport target
  (position returned, unknown id refused with `out` untouched,
  NULL output refused).

## What this does NOT do (next chunks, all gated)

- **Filament / Win32 leg (Windows-gated):** drawing the VR
  search panel and the landmark list, and feeding the real
  trigger / squeeze actions from the Touch controllers.
- **Search feed + teleport execution (base-gated):** no `lp_*`
  search surface exists in linkpoint-base yet — the directory is
  the shell-side state the core calls will feed when that
  surface lands, and a search result is never executed here:
  teleporting to a place result waits on the core's teleport
  surface, and teleporting to a landmark only *records* the
  target — the rig move and the grid-side agent update are the
  core's job once that surface exists. The shell invents no
  search protocol.
- **Appearance (M5.3, follow-up):** wearable slots + outfit
  state live in the appearance chunk, not here.

## Labels

UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET: no MSVC build, no
runtime, no Rift on this VM. UNVERIFIED-AGAINST-REAL-DLL: the
search proven only against the harness, never against live grid
directory data.
