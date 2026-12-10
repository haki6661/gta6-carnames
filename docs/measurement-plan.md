# Measurement plan

What has to be measured on the console before the mod gets its first writing build, in the
order that makes each step safe for the next. Status 2026-12-10: **none of it has been done.**

Rules that apply to all of it, taken over from gta6-blinker:

* One session at the console at a time.
* Read first. A step that writes comes only after the step that reads the same place.
* GTA 6 has to be running for at least two minutes before anything reads its memory
  (the payloads wait by themselves).
* Game language **English** for the first run: the expected texts in the table are English.

## Step 1 - one run of the probe (read only, about 13 minutes)

**Tool:** `payload/gta6-carnames-probe.elf`, sent to `elfldr` on port 9021. It includes only
`common.h`, which has no write function.

**What you do in the game:** start GTA 6, load the save, wait two minutes, send the payload.
When the notification "watching for 10 min" appears, play through these, in any order, and note
the time of each on a piece of paper:

1. get into a car on the street and wait for the name at the bottom right,
2. get out, get into a second car of another make,
3. open the phone and the vehicle app,
4. open the compendium, vehicles page,
5. open a dealer website,
6. go to the garage or the vehicle menu of a safehouse,
7. pause menu, map, back,
8. if it is quick to reach: start a mission or a cutscene, so the game loads other text tables.

**What comes back:** `/data/gta6-carnames/probe.log` and `probe-names.tsv`. Fetch both.

**What it answers:**

| # | Question | Where in the log | If the answer is no |
|---|---|---|---|
| 1.1 | Is the running `eboot.bin` the build that was disassembled? | step 1: six fingerprints, two vtable slots, two call sites. Only the table lookup, the two entry getters and the vtable slots stop the probe; a hooked `text_find` (VI-Patch) is reported and tolerated | stop. Every address is off; re-read them from the file the console really runs (the B6 `eboot.bin`) |
| 1.2 | Is the pool of text tables where the code says? How many tables are loaded? | step 2 | stop, look at the four pool words by hand |
| 1.3 | Is every hash of the table there, and is the text behind it the expected one? | step 3 and the TSV | hashes that are absent or read differently are dropped from the table or corrected. This is the check of the Xbox-derived hash list against PS5 |
| 1.4 | Are all entries of the plain kind `{vtable, char *}`? | step 3, "entries with variants / of unknown class" | entries with variants need their own handling (pointer in the variant array) |
| 1.5 | Where do the texts live - heap or image? | TSV, column `region` | - |
| 1.6 | Which further hashes carry one of our names? | step 4 | add them to `extra_hashes` |
| 1.6b | Do two entries ever share one text, or point into another's? Do the texts of a table lie in one block? | step 4b | shared: the installer must not write over that text (both entries would change) - such rows go by pointer or are dropped. One block per table means the game does not free texts one by one, which makes a pointer into our own memory safe to leave behind |
| 1.7 | Do tables, entries and text pointers stay put while playing? When do they move? | step 5, with your notes of the times | tells how often the installer has to repeat, and whether a screen reloads a table |
| 1.8 | Are the free gaps (`0x8F6B3B1`, 847 bytes; `0xE7C56D0`, 2,352 bytes) zero, and do they stay zero? | step 6 | pick another gap before anything is written there |

## Step 2 - the first write: the in-place build

Only after step 1 is clean. **Tool:** `payload/gta6-carnames-inplace.elf`. It writes only the
texts that are not longer than the ones they replace; it changes no pointer and uses no free
memory. `gta6-carnames-undo.elf` takes it back; so does restarting the game.

1. Send the in-place build. The notification says how many names were written and how many
   were left alone; `/data/gta6-carnames/install.log` has the numbers per reason.
2. Look at every screen from step 1 and write down where a name is the real one and where
   the game's. **This is the measurement that maps a label to a screen** - no dump can tell.
   `Vapid` should read `Ford` (`joaat("vapid") = 0xD425FE2C`), `Dominator` should read `Mustang`.
3. Send the undo. Every name must be the game's again, on every screen.
4. Then the full build, `gta6-carnames.elf`, which also turns pointers to the bss gaps for
   the longer texts (`Mercedes-Benz` in place of `Benefactor`). Then the undo again.

**What it answers:** which screen reads which label; whether a screen keeps an old copy until
it is reopened; whether the HUD scales or cuts a longer name (`Mercedes-Benz` in place of
`Benefactor`); whether the game survives both kinds of write.

## Step 3 - how long a replacement lives

With one name replaced: save, load, fast travel, start and end a mission, die, change the
language in the settings and change it back. After each, look whether the name is still the
new one, and read the entry again with the probe. Gives the repeat interval of the installer
and the list of events after which it has to run again.

## Step 4 - together with the other mods

The installer of step 2 with gta6-blinker hooked in, then with VI-Patch's XML ("Unlock hidden
settings" on and off), then with CheatRunner. The proposal touches neither code nor caves, so
the expected result is "nothing happens" - it still has to be seen once, above all with
VI-Patch's own text hook active.

## Only if the code hook is wanted (an XML build)

* Count how often `table_find` runs per second and from how many threads - the blinker's
  measuring block (`asm/messer.S`) does that for a call site, pointed at `0x1F6B60F`.
* Find out whether the second call site (`0x1F6B6B6`, rel32 not aligned) is ever reached in
  normal play; if it is not, one redirected call is enough.
