# Design

Status: 2026-12-10. A plan, not a description of something that runs: only the generator and
the read-only probe exist. The numbers come from `tools/carnames.py gen` on the data in this
repository; the facts about the game come from [name-source.md](name-source.md).

## What gets replaced

A name is not one entry. Per vehicle and per make the table carries every label that shows the
name, each with the text the game is expected to have there and the text to put instead:

| Kind | Labels | Old text | New text |
|---|---|---|---|
| model name | `<model>`, `VEHICLESPEC_<MODEL>_BASE_SPEC_ITEM`, plus labels found by text only | `Dominator` | `Mustang` |
| make | `<make>` (no spaces, no hyphens), plus one or two labels found by text only | `Vapid` | `Ford` |
| make and model | `PROG_VEHICLES_<MODEL>` | `Vapid Dominator` | `Ford Mustang` |

Three rules that follow from how the game stores it:

* **A make is one text for all its cars.** `Albany` covers Cadillacs, two Buicks and a Mercury.
  `data/makes.csv` picks one brand per make by majority and says how sure that is. A car of
  another brand than its make would read `Cadillac Riviera`; by default such cars are left
  alone (`--mismatch skip`, 27 vehicles). `prefix` writes `Buick Riviera` as the model name,
  `keep` writes `Riviera`. Only the make-and-model label is always right, because there the
  make is part of the car's own text.
* **A model that is called like its make** (`Seashark`, `Clarion`, `Bombora`, `Airgator`,
  `Calder`, `Willard`) shares its label with the make. The make row decides it.
* **Only whole entries.** A name inside a longer text and a name in a texture stay as they are.

## The table

`tools/carnames.py gen` writes two things from `data/vehicles.csv` and `data/makes.csv`:

**`payload/names.h`** - every row there is, as a C array, for the probe. It only reads, so it
gets all levels and all vehicles.

**`build/names.bin`** - what an installer would carry, filtered by `--level` and `--mismatch`:

```
header   "CARN", u16 version = 1, u16 rows, u32 offset of the strings, u32 size of the file
row      u32 hash, u16 offset of the old text, u16 offset of the new text      (8 bytes)
strings  NUL-terminated UTF-8, each distinct text once
```

Rows are sorted by hash and a hash occurs once. If two sources want different texts for one
hash the generator stops; a label known by name beats the same hash found by text.

| Build | Rows | `names.bin` | Fit over the old text | Need memory of their own |
|---|---|---|---|---|
| `--level high` | 434 | 10.3 KB | 186 (+112 shared) | 136 rows, 85 texts, 1,751 bytes |
| `--level medium` (default) | 859 | 20.1 KB | 375 (+212) | 272 rows, 165 texts, **3,289 bytes** |
| `--level medium --mismatch keep` | 938 | 22.2 KB | 406 (+245) | 287 rows, 179 texts, 3,610 bytes |

"Shared" rows point into the end of a text that was written in place: `Mustang` into the
`Ford Mustang` that replaced `Vapid Dominator`.

These numbers move with every correction of the data; run the generator for the current ones.

## The installer (not written yet)

A payload that stays running, in the pattern of gta6-blinker's `main.c`: find GTA 6, wait out
the grace period, check the load address, then check the same fingerprints as the probe and
refuse on any difference. After that, once a second:

1. Read the pool and, for each row, find the entry (as `payload/probe.c` does).
2. Skip the entry unless its vtable is the plain one and its text equals the row's old text.
   An entry that already has the new text is done.
3. If the new text is not longer than the old one, write it over the old one, terminator
   included. Otherwise place it once in own memory and write the pointer at `entry + 8`.
4. Log every write as address, old bytes, new bytes to `/data/gta6-carnames/journal`.

Loading the payload a second time undoes the journal in reverse order and removes it - "load
once switches on, load again switches off", as with the blinker. Restarting the game undoes
everything anyway: nothing is written to disk in the game's folder.

What the measurements still have to decide: the repeat interval, whether writing without the
text lock is safe (alternative: write only while the lock word at `0xE76B330` reads free), and
what happens to entries with variants. See [measurement-plan.md](measurement-plan.md).

## Where longer texts live

| Place | Size | Good for | Catch |
|---|---|---|---|
| over the old text | - | every text that is not longer | none known. That the text pages are writable is taken from VI-Patch, which writes there |
| bss gap `0xE7C56D0`-`0xE7C6000` | 2,352 bytes | the `high` build alone (1,751 bytes) | nobody claims it in VI-Patch's `src/caves.map` today; zero-initialised, so read it before use |
| the remaining bss gaps | 1,428 bytes in nine pieces | together with the big one 3,780 bytes: the `medium` build (3,289 bytes, 491 left) and `medium --mismatch keep` (3,610) | pieces of 80 to 280 bytes between other mods' blocks (`BSS_GAPS` in `addresses.h`); no text is longer than a piece, the generator packs them to check. A new VI-Patch mod may claim one |
| a block mapped into the game | as needed | the `medium` build and anything bigger | needs code run inside the game once to call `mmap`. VI-Patch does that with a 127-byte one-shot loader and keeps `0xE800000`-`0xE840000`; a block of our own would have to sit elsewhere |

So: **the build is `medium`** (decided 2026-12-10: the plausible names go in too) **and
lives in the bss gaps, still without code in the game.** That works because a model name is
the end of its own make+model text: `Riviera` points into `Buick Riviera`, so each pair
costs one text.

What a name looks like on screen: the game's leading model year is kept (`'65 Buccaneer`
becomes `'65 Riviera`, with the real car's own year where the list names exactly one), the
make+model text has the make first (`Buick '65 Riviera`, so the name stays its end), and a
vehicle of a make without a brand carries its brand in the name (`Learjet 45`). The `display`
column sets the model part by hand where the list has a description instead of a name. Only `low`, or a much longer list, would need the mapped block.

## The XML patch as a second way

An XML patch writes bytes into the executable at start and nothing else. It cannot find heap
entries, so it cannot use the proposal above; it needs the code hook (alternative 1 in
name-source.md): the two calls of `table_find` redirected to a cave that answers for our
hashes with entries of its own.

Cost per hash: 4 bytes of hash, 16 bytes of entry, the text. Free code bytes: 847 at
`0x8F6B3B1` and 622 at `0x8F6B992`. That is room for the cave and **about twenty makes with
their two or three hashes each - no models.** A useful small thing ("Ford instead of Vapid on
the HUD"), not the mod. It comes after the payload, if at all.

## Living with the other mods

| Mod | What it uses | Conflict with the proposal (no code) | Conflict with the code hook |
|---|---|---|---|
| gta6-blinker | text `0x8F6A940`-`0x8F6AB60`, `0x8F6AFE0`-`0x8F6B000`; bss `0xE7C5520`-`0xE7C5540`; call at `0x6C7C1FB` | none | none; but `0x8F6B3B1`-`0x8F6B700` is where the blinker would move if its claim (VI-Patch PR #244) is refused - settle that first |
| gta6-phone (ncall) | text `0x8F69880`, same call site as the blinker | none | none |
| VI-Patch, "Unlock hidden settings" | replaces the first 8 bytes of `0x1F6B340`; caves `0x8F69400`, `0x8F6B880` | none: its hook answers for its own hashes before the tables are searched, ours are not among them | none at `table_find`'s call sites; a hook at `0x1F6B340` itself would collide |
| VI-Patch, "Custom radio" | rewrites the text of some entries | none unless a hash is the same; it is not | none |
| CheatRunner | text `0x8F69300`-`0x8F6A7B0` | none | none, the gap is above it |
| ViceTuner, LPZ Framegen, vice-mod-menu-ps5, rawaim | large parts of the text tail wholesale | none | **yes** - same bytes, as for every mod in that area |
| GTA VI TR, the Ukrainian translation | every text of the game | **yes**: two mods writing the same entries. Whichever writes last wins, and each one's "is this the text I expect" check fails on the other's | yes |

The one row that matters for the proposal is the last: **not together with a translation.**
With a translated game the old texts are not the English ones and the check in step 2 keeps
the mod from doing anything - which is the right failure.

## Languages

Not looked at yet. Names should be the same in all 13 languages wherever they are names, and
generic ones (`Bus`, `Trailer`, `Ambulance`) are not replaced anyway - but that is an
expectation, and the make-and-model label may be built differently elsewhere. Until the other
language dumps are compared, the mod is for an English game; in any other language the text
check simply skips what differs.
