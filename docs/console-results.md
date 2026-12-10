# What the console said

Results of runs on the real thing: PS5, firmware 9.60, GTA 6 `PPSA38500` 01.002.001 (B6
backport), game language German. Raw logs are not in the repository; they contain game text.

## 2026-12-10 - first run of the probe (read only)

`gta6-carnames-probe.elf` (commit `f789aa2`), sent to `elfldr` on port 9021, game 33 seconds
old when it arrived. Run time 26 minutes, the game kept running.

| Question | Answer |
|---|---|
| Is this the build that was disassembled? | **Yes.** All six fingerprints, both vtable slots and both call sites as expected. `text_find` was not hooked (VI-Patch not loaded) |
| The pool of text tables | storage on the heap, stride 16, 2,750 slots, 2,347 of them in use - the number of text tables one language has. **65 hold a loaded table**, 104,062 entries in all |
| Where are the vehicle names? | In two tables only: slot 964 (36,928 entries, the big interface table) and slot 601 (644 entries) |
| Are the hashes of the Xbox-derived list right on PS5? | **Yes.** 911 of 951 are there. The 40 missing ones are all labels that were only found by text in the dump (second labels of makes, a few models); their table is not loaded in free roam |
| Are the texts the expected ones? | 617 yes, 294 no - **because the game is set to German.** German writes the year behind the name (`Hermes (1950)` for `'50 Hermes`, 220 rows) and translates generic names (`Kipplaster` for `Dump`, `MTW` for `APC`, 61 rows) |
| Are all entries of the plain kind? | No: **31 of our labels have variants** in German (`Tempesta`, `Dubsta`, `Neon`, `Bandito (1977)` ...), presumably grammatical forms. The installer leaves those alone for now |
| Where do the texts live? | On the heap, all of them |
| Further labels with one of our names | 63 hashes that the list does not have (`Western Nightblade`, `Pegassi Tempesta` ...). Not added yet |
| Do two entries share a text, or point into another's? | **No**, for none of 880 |
| Do a table's texts lie in one block? | **Yes.** 878 of 880 texts are followed directly by the next text; the entries are one block of 16 bytes each, the texts another. So the game does not free a text on its own - a text pointer turned to our memory is not handed to `free` when the table goes |
| Do tables, entries, texts move while the game runs? | Not in 13 minutes of free roam (300 rounds, 12 sentinels). The one "change" in the log is a slip of the probe (it compared slots in use with tables loaded), fixed since. Missions and cutscenes were not tried |
| Are the free gaps empty? | Yes: `0x8F6B3B1` (847 bytes) and `0xE7C56D0` (2,352 bytes) all zero, and they stayed zero. The nine smaller bss pieces were not looked at |
| Cost of reading | About 4 ms per read through the kernel: 37,000 entries took 3.5 minutes. The installer now reads a table's entries and texts in 64 KiB pieces |

What follows from it:

- The generator takes the old texts from the console (`build/console-names.tsv`, the probe's
  `probe-names.tsv`; not in the repository) and puts a year where the game's language has it:
  `Challenger (1970)` over `Gauntlet Custom (1969)`.
- The risk named for the pointer build - the game freeing our memory - is much smaller than
  feared: texts are not freed one by one.
- Still open: entries with variants, the 63 further labels, what a mission does to the tables,
  the nine small bss gaps, and everything about writing.

## 2026-12-10 - first write: the in-place build

`gta6-carnames-inplace.elf` (commit `c1f0339`, table built from the console's German texts),
sent into the same run of the game, 28 minutes after the probe.

| | |
|---|---|
| First pass | 45 seconds for 69 loaded tables, all read once |
| Our labels seen | 818 |
| Written over the old text | **382**, every one read back as written |
| Failed | 0 |
| Left alone | 407 need a longer text (not part of this build), 29 are entries with variants, 0 had an unexpected text |
| Journal | 382 records |
| Afterwards | the installer stays resident and has had nothing more to write; the console answers, the game runs |

Not yet looked at: which screen shows which name, and the undo.

Seen in the game (Henk): the names are there. With this build a car can read half and half -
`Land Rover Baller`, `Karin Sienna` - because make and model are separate entries and only
the one that fits was written. Expected, and the reason this build is only a first test.

## 2026-12-10 - the undo, then the full build

Same run of the game.

| Step | Result |
|---|---|
| `gta6-carnames-undo.elf` | the installer stopped 13 seconds after the stop file appeared; **382 texts restored**, 0 no longer ours, 0 failed |
| `gta6-carnames.elf` - free memory | all 183 texts written into the bss gaps: every piece, the nine small ones too, was zero |
| `gta6-carnames.elf` - first pass | 43 seconds, 50 loaded tables. **789 names written: 382 over the old text, 407 by turning the text pointer.** 0 failed, 0 with an unexpected text |
| Left alone | 29 entries with variants |

Not yet known: what the screens show, whether the game copes when it drops a table whose
pointers were turned (mission, cutscene, loading a save), and the undo of the pointer build.

Seen in the game (Henk): the full build looks good. The installer has stayed resident and had
nothing more to write. Whether a mission, a cutscene or loading a save was part of that look
is not recorded.

## 2026-12-10 - variants, further labels, and the undo of the pointer build

Same run of the game, the full build still resident.

**The entries with variants** (quick probe, read only): they are German case forms with the
article. An entry has up to four 0x20-byte records, each a text pointer and a form tag
(`01`, `04`, `05`, `0c` at +0xA):

```
Tempesta        dem Tempesta        den Tempesta        zum Tempesta
Nightblade      der Nightblade      die Nightblade      zur Nightblade
```

29 of the 31 are such names. The other two are not vehicles at all: `Swift` was a label found
by text that turns out to be an adjective with four endings here, and one has a single form.
The generator now makes one row per form and keeps the article (`dem Huracán`); the installer
and the undo handle the class with variants.

**The 63 further labels** the first probe run found: 55 added, 1 left out as an ordinary word,
the rest had no single answer.

| Step | Result |
|---|---|
| Undo of the full build | installer stopped at once; **382 texts and 407 pointers restored, all 183 texts of our own cleared**, 0 no longer ours, 0 failed |
| New full build - free memory | 219 texts written; the two newly used bss pieces (`0xE7C5540`, `0xE7C71C0`) were zero as well |
| New full build - first pass | 47 seconds, 58 loaded tables. **958 names written: 471 over the old text, 487 by pointer. 0 left alone, 0 failed** |

Own memory is now 3,989 of 4,036 bytes. That is every free byte of the bss tail; the next
addition needs memory of another kind.

## 2026-12-10 - before the test with gta6-blinker: a collision found by reading, and a slip

- The bss piece `0xE7C5540`-`0xE7C5600`, added an hour earlier, belongs to gta6-blinker: no
  shared map lists it, but the blinker's source reserves `0xE7C5518`-`0xE7C5600` and, when
  measuring, writes a table at `0xE7C5540`. Taken out again. The table was made to fit
  without it (eight model names shortened, two small pieces added): 3,683 of 3,916 bytes.
- The undo that followed was built with the new list of gaps and refused to clear the 20
  texts in the piece that had just left the list ("20 failed"). They stayed in the blinker's
  area for three minutes. The undo now clears any text of ours in the bss tail that still
  holds exactly what the journal says; the next run cleared them (228 texts, 0 failed).
- While the installer was resident it wrote 26 more names in later passes: tables that were
  not loaded at first had appeared. The loop does what it is there for.
- New build installed: 958 names, 0 left alone, 0 failed.
- gta6-blinker loaded beside it: it refused on its own check - "game time counter does not
  run (0 instead of ~300 in 300 ms)", nothing hooked. That is the blinker's test for a paused
  game; it says nothing about the two mods together yet.

## 2026-12-10 - together with gta6-blinker

The car names resident (958 names), then `gta6-blinker.elf` as its repository has it.

| Try | The blinker's answer |
|---|---|
| 1, game paused | refused: game time counter does not run. Nothing written |
| 2, game running | refused: "page 9368000 could not be made executable". Its README knows this as a rare false start; nothing written |
| 3 | **on**: page set, game time runs, indicators hooked |

After that the car-names installer has logged nothing new: no write failed, nothing had to be
written again. The two use different memory - the blinker a text cave and
`0xE7C5520`-`0xE7C5540`, the car names heap texts and the bss pieces of `addresses.h`.
Whether both do their job on screen at the same time is Henk's to see.

## 2026-12-10 - the game switched to English, and one payload for both languages

Henk changed the game's language to English while the German build was resident.

- **The game dropped and reloaded all its text tables with 468 of our pointers turned into
  the bss gaps, and kept running.** That was the open risk of the pointer build.
- The German build then wrote what still fitted: 595 names whose text is the same in both
  languages; 245 had another text, the 114 rows for variants found plain entries.
- Undo: 586 restored, the rest "no longer ours" (their tables were gone), 0 failed.
- The English build, never run before: **805 names written, 9 with another text, 0 failed.**
- A steady pass of that build took about 26 seconds - reading through the kernel runs at
  roughly 100 KB per second, and each pass read the two big tables again. Since then a table
  that has not moved is checked by three of its texts only.
- One payload with both tables (`gta6-carnames.elf`): at the first table with our labels it
  counted 572 fitting rows for English and 443 for German, took the English table, and wrote
  805 names, 0 failed.
