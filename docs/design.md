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
  alone (`--mismatch skip`, 21 vehicles; decided 2026-12-10: they stay out). `prefix` writes `Buick Riviera` as the model name,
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
| `--level medium`, English list as it is (`--console none`) | 840 | 20.0 KB | 400 | 440 rows, 178 texts, 3,103 bytes |
| `--level medium`, fitted to the German console (2026-12-10) | 984 | 24.6 KB | 484 | 500 rows (163 shared), 219 texts, **3,989 bytes** |

"Shared" rows point into the end of another text in own memory: `'65 Riviera` into
`Buick '65 Riviera`. They do not point into a text that was written over an old one: that
buffer belongs to the game and can go away with its table.

These numbers move with every correction of the data; run the generator for the current ones.

## The installer

Written, built and tested on the PC against a fake game (`tests/test_install.c`); **not yet
run on a console**. Three payloads, all from `payload/`:

| Payload | What |
|---|---|
| `gta6-carnames-inplace.elf` | writes only the texts that fit over the old one. No pointer is changed, no free memory used. The one to try first |
| `gta6-carnames.elf` | all rows: the longer texts go into the bss gaps and the entry's text pointer is turned to them |
| `gta6-carnames-undo.elf` | stops the installer and takes back every write from the journal |

The installer (`install.c`) finds GTA 6, waits out the grace period and checks the load
address like the probe, then:

1. Takes the lock on `/data/gta6-carnames/running` (one installer at a time) and checks the
   fingerprints of the table lookup, the two entry getters and the two vtable slots. Any
   difference: it writes nothing and says so. `text_find` itself may be hooked - VI-Patch
   does that - since this payload neither calls nor patches it.
2. Opens the journal for this run of the game (`/data/gta6-carnames/journal.bin`).
3. Puts the longer texts into the bss gaps. Each place must hold zeros or already our text;
   if one holds anything else, no pointer is changed in this run (the in-place rows still are).
4. One pass: every loaded table, every row of `install.h`. An entry is touched only when it is
   of the plain class and its text is exactly the row's old text. A text that fits is written
   over the old one, terminator included; a longer one is reached by writing the pointer at
   `entry + 8`. A table is done in two steps: all its writes are journalled and synced to
   disk, then every entry is looked at again, written, and read back. A write that fails
   three times is given up; it is journalled once.
5. Looks again every 5 seconds, because the game loads and drops text tables, until the game
   ends or the undo payload asks it to stop. A table that has not moved and holds none of our
   labels is not read again; once in 60 passes everything is. It notifies once, after the
   first pass.

The undo (`undo.c`) waits for the installer's lock, then walks the journal backwards. It does
not trust the journal's addresses: it looks every label up again in the tables loaded now and
restores only when that entry is still the one the record describes and still holds what was
written. The texts in the bss gaps are zeroed last, and
only when no pointer was left turned to them. Restarting the game undoes everything anyway:
nothing is written to disk in the game's folder.

`journal.h` holds the project's only write function. The probe does not include it.

Known gaps, for the console to decide ([measurement-plan.md](measurement-plan.md)):

- **A pointer into the bss gaps may be freed by the game** when it drops a table. Measured
  2026-12-10: a table's texts are one block, not single allocations, so this is unlikely
  ([console-results.md](console-results.md)). Not yet tried by writing.
- Writing happens without the game's text lock (`0xE76B330`). A reader can see a half-written
  text for one frame; whether anything worse can happen is not known.
- Entries with variants: handled since 2026-12-10 (one row per form, the article stays).
- A pointer is eight bytes written through the kernel, not guaranteed in one piece: a reader
  could catch it half-written. The only cure without code in the game would be to stop the
  game for the moment of the write (`SIGSTOP`); not built, not measured.
- Whether two entries can share one text buffer. Then writing over one text changes both.
  The probe measures it (step 4b), and whether a table's texts lie in one block.
- An independent review (2026-12-10) found nine defects in the first version; all are fixed
  and covered by `tests/test_install.c`, see the commit history.

## Where longer texts live

| Place | Size | Good for | Catch |
|---|---|---|---|
| over the old text | - | every text that is not longer | none known. That the text pages are writable is taken from VI-Patch, which writes there |
| bss gap `0xE7C56D0`-`0xE7C6000` | 2,352 bytes | the `high` build alone (1,807 bytes) | nobody claims it in VI-Patch's `src/caves.map` today; zero-initialised, so read it before use |
| the remaining bss gaps | 1,684 bytes in eleven pieces | together with the big one 4,036 bytes - the German build needs 3,989 of them. Earlier figure, for nine pieces, 3,780 bytes: the `medium` build (3,103 bytes, 677 left) and `medium --mismatch keep` (3,340) | pieces of 80 to 280 bytes between other mods' blocks (`BSS_GAPS` in `addresses.h`); no text is longer than a piece, the generator packs them to check. A new VI-Patch mod may claim one |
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
