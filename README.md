# gta6-carnames

Real make and model names instead of the invented ones, for **GTA 6** on a jailbroken PS5:
`Ford Mustang` where the game says `Vapid Dominator`.

| | |
|---|---|
| Game version | **01.002.001** (`PPSA38500`) - all addresses are fixed, other versions do not work |
| Console | PS5 with jailbreak and `elfldr` (port 9021) |
| Status | 10.12.2026 - **it works on one console: 958 names written into a running German game, and taken back again ([results](docs/console-results.md)).** Tried in free roam only; missions, cutscenes and loading a save have not been tried. Early version - save your game first |

![A walk across a car park: the vehicle card shows Land Rover Range Rover, Toyota RAV4, Mercedes G-Class, Chevrolet Suburban, Porsche Macan](screenshots/demo.gif)

A walk across a car park, German game, recorded on the console (cropped, 5 frames a second).

| | |
|---|---|
| ![BMW '85 E30 M3 in the vehicle card](screenshots/bmw-e30-m3.jpg) | ![Toyota Tundra in the vehicle card](screenshots/toyota-tundra.jpg) |
| ![Chevrolet '98 Express in the vehicle card](screenshots/chevrolet-express.jpg) | ![Dodge Challenger Demon in the vehicle card](screenshots/dodge-challenger-demon.jpg) |

Screenshots from the console, English game, v0.2.0.

## Download and use

Take the files from the [releases page](https://github.com/haki6661/gta6-carnames/releases):

| File | For |
|---|---|
| `gta6-carnames.elf` | the mod. Holds a table for **English** and one for **German** and takes the one that fits the running game |
| `gta6-carnames-undo.elf` | takes every change back |
| `gta6-carnames-probe.elf` | changes nothing; checks the game and writes a report (for another language, or when something does not work) |

1. **Save your game.** The mod writes into a running game.
2. Start GTA 6, load your save, and wait two minutes - a freshly started game is left alone.
3. Send the file to the PS5, port 9021, with whatever you send payloads with:
   `nc <PS5-IP> 9021 < gta6-carnames.elf`
4. After about a minute a notification says how many names were written. The payload stays
   loaded and looks every few seconds for text the game has loaded since.

**From the console itself, with PS5 Payload Manager:** add this address under *Custom
Sources* and run "GTA 6 Real Car Names" from the list (the undo and
[gta6-blinker](https://github.com/haki6661/gta6-blinker) are in it too). The list follows the
format other projects publish for Payload Manager; it has not been tried on a console yet.

```text
https://raw.githubusercontent.com/haki6661/gta6-carnames/master/payloads.json
```

Since v0.2.1 the mod notices a change of the game's language and takes the other table (tested on the PC only so far). If names are missing afterwards: send the undo, then the mod again.

To go back: send `gta6-carnames-undo.elf`, or restart the game. Nothing is written to disk
in the game's folder, so **after every start of the game the payload has to be sent again.**

What you need, and what was tested:

| | Needed | Tested |
|---|---|---|
| Game | GTA 6 **01.002.001** (`PPSA38500`). The payload checks the code it relies on and writes nothing into any other build | the B6 backport of 01.002.001 |
| Firmware | any on which your jailbreak runs `elfldr` and the game above - the mod itself knows nothing about the firmware | **9.60 only** |
| Language | German or English. In another language most texts differ and are left alone | both, on the same console |
| Other mods | - | loads beside [gta6-blinker](https://github.com/haki6661/gta6-blinker). VI-Patch and CheatRunner: not tried |

Where it keeps its texts: in thirteen free pieces at the end of the game's bss, 3,916 bytes,
listed in [`payload/addresses.h`](payload/addresses.h). They are filed with the modding
scene's shared map, `src/caves.map` of VI-Patch, in
[ZiZc3/VI-Patch#249](https://github.com/ZiZc3/VI-Patch/pull/249) (open).

Known limits: about 20 vehicles whose real brand is not the brand of their make keep their
game name; a make's name can still be the old one on a screen nobody has looked at; a name is
somebody's identification by looks, not a fact (see [data/README.md](data/README.md)). If the
game crashes, restart it - everything is gone then - and please open an issue with
`/data/gta6-carnames/install.log`.

## Where it stands

**Known, read from the game's executable** ([docs/name-source.md](docs/name-source.md)):

* A name on screen is an entry in the game's text tables, found by a hash of its label. All
  lookups go through one function (`0x1F6B340`, 144 call sites); an entry is a small object
  with a pointer to the text.
* A vehicle has up to three such labels and a make two or three. All of them have to be
  replaced, or some screens keep the old name.
* No vehicle name is stored in `eboot.bin`.

**Proposed** ([docs/design.md](docs/design.md)): no code in the game at all. A payload finds
the entries and rewrites their text, checks before every write that the entry holds the text
it expects, and keeps a journal so it can undo. Other projects change text on this console the
same way. An XML patch is possible only as a much smaller thing (about twenty makes).

**Run on a console** ([docs/console-results.md](docs/console-results.md))**:** the installer, an in-place-only variant of it for the
first try, and the undo ([docs/design.md](docs/design.md#the-installer)). Missions, cutscenes and loading a save have not been tried.

**Open, and only a console can tell** ([docs/measurement-plan.md](docs/measurement-plan.md)):
whether the running game matches what was read, which screen uses which label, whether the
tables stay where they are while you play, how a longer name looks on the HUD.

**The name list is a collection, not a fact.** Rockstar names no real cars. Every match in
`data/` is somebody's identification by looks, with its source and a level of confidence, and
none of it was checked in the game. See [data/README.md](data/README.md).

## What is here

| Path | What |
|---|---|
| [`data/vehicles.csv`](data/vehicles.csv) | one row per vehicle model of the game: its key, name and make in the game, the real make and model, confidence, source, and the label hashes |
| [`data/makes.csv`](data/makes.csv) | one row per make of the game: the real brand chosen for it, how the choice came about, and the label hashes |
| [`data/unmatched.csv`](data/unmatched.csv) | rows of the source lists that match no model of the game; not used |
| [`tools/carnames.py`](tools/carnames.py) | computes the hashes and builds the replacement table |
| [`payload/probe.c`](payload/probe.c) | **read-only** payload: checks every address and every row of the table against the running game |
| [`payload/install.c`](payload/install.c), [`undo.c`](payload/undo.c), [`journal.h`](payload/journal.h) | the installer that writes the names, the payload that takes them back, and the journal between them. **Built and tested on the PC only** |
| [`payload/common.h`](payload/common.h), [`tables.h`](payload/tables.h), [`addresses.h`](payload/addresses.h) | finding the game, reading its memory and its text tables, no write function; every address the project uses |
| [`tests/`](tests) | runs the probe, the installer and the undo on the PC against a fake game laid out like the real one (`tests/run.sh`) |
| [`docs/`](docs) | the findings, the design, the measurement plan, the review of the name list |

## Building

Needs Python 3 and, for the payload, the
[ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk) under WSL or Linux.

```sh
python3 tools/carnames.py selftest
python3 tools/carnames.py gen                     # payload/names.h and build/names.bin
payload/build_wsl.sh                            # the same, then the four payloads in payload/
tests/run.sh                                    # probe, installer and undo against a fake game, on the PC
```

`--level medium` is the default: names that two independent sources agree on, plus the
plausible ones. `high` takes only the former, `low` everything. `--mismatch skip|keep|prefix` says what happens to a car
whose real brand is not the one chosen for its make; see the design. `--console <probe-names.tsv>` fits
the old texts to what a console really has (another game language); `--common-words keep`
also replaces labels that were only found by their text when that text is an ordinary word.

To recompute the hashes after changing the data:

```sh
python3 tools/carnames.py hashes                     # from the keys alone
python3 tools/carnames.py hashes --dump en-US.tsv    # and check them against the public text dump
```

The text dump is not part of this repository
([psviethoa/gta6-text-lang](https://github.com/psviethoa/gta6-text-lang)).

## The probe

`payload/gta6-carnames-probe.elf` includes only `common.h` and `tables.h`, which cannot write. Sent to a
running GTA 6 it checks the addresses, lists the loaded text tables, looks up every row of the
table and compares the text, searches for further labels with the same text, looks whether entries share a text, and then watches
for ten minutes whether anything moves. It writes `/data/gta6-carnames/probe.log` and
`probe-names.tsv`. What to do in the game meanwhile is in the measurement plan.

## Not affiliated

An independent hobby project, not connected to Rockstar Games, Take-Two Interactive or any
vehicle manufacturer. The names of real makes and models belong to their owners and are used
here only to say which real vehicle a fictional one resembles. No game files and no game text
are part of this repository.

## Reuse it - gladly

**Build this in wherever you like.** Into your own trainer, a mod menu, a bigger mod
collection, rewritten or in pieces. The name list, the label hashes, the layout of the game's
text tables and the way to change a text without code in the game are here to be copied -
finding them out was the work, not the copying.

**A mention would be nice.** No obligation, no form; one line in the readme or in the credits
is enough. A pointer back to this project helps the next person who looks for the same thing.

So that this holds legally and is not only meant kindly, the parts you would build in are
under **MIT**:

| Part | Licence | What it means |
|---|---|---|
| [`data/`](data) - the name list, the short names, the common words | **MIT** ([LICENSE.MIT](LICENSE.MIT)) | take the list into anything, closed or open |
| [`tools/carnames.py`](tools/carnames.py), [`payload/addresses.h`](payload/addresses.h), [`payload/tables.h`](payload/tables.h) | **MIT** | the generator, the addresses, and reading the game's text tables. They include no foreign header |
| The findings: addresses, table layout, entry classes, label names | **free** | facts cannot be licensed |
| `payload/install.c`, `undo.c`, `probe.c`, `common.h`, `journal.h`, `tests/` | **GPL-3.0-or-later** ([LICENSE](LICENSE)) | the payloads. They include `<ps5/kernel.h>` of the ps5-payload-dev SDK, which is GPL-3 itself. Whoever copies this part inherits the GPL; whoever takes the list or the knowledge does not |

The name list itself rests on public lists by others; their sources are named row by row in
`data/vehicles.csv` and in [data/README.md](data/README.md).

## Licence

Two licences, by part - see the table above.
