# gta6-carnames

Real make and model names instead of the invented ones, for **GTA 6** on a jailbroken PS5:
`Ford Mustang` where the game says `Vapid Dominator`.

| | |
|---|---|
| Game version | **01.002.001** (`PPSA38500`) - all addresses are fixed, other versions do not work |
| Console | PS5 with jailbreak and `elfldr` (port 9021) |
| Status | 10.12.2026 - **the read-only probe has run on a console ([results](docs/console-results.md)); nothing has been written to a game yet.** There is a name list, a generator for the replacement table, a payload that only reads, and an installer with undo that has only been tested on the PC against a fake game |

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

**Written, not yet run on a console** (the probe has, see [docs/console-results.md](docs/console-results.md))**:** the installer, an in-place-only variant of it for the
first try, and the undo ([docs/design.md](docs/design.md#the-installer)). Nothing in this
repository has touched a running game so far.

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

## Licence

GPL-3.0-or-later, see [LICENSE](LICENSE). The payloads include headers of the ps5-payload-sdk,
which is under the same licence.
