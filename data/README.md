# The name data

Which real vehicle each fictional vehicle of Grand Theft Auto VI resembles, and under which
text labels the game keeps its name. Data only.

**Rockstar never names the real vehicles.** Every match here is a community identification by
design, collected from fan sites. Nothing was checked in the game. Treat `confidence` as what
it is: a count of sources that agree, not a measurement.

## Files

| File | Rows | What |
|---|---|---|
| `vehicles.csv` | one per vehicle model of the game | the real vehicle, and the model's label hashes |
| `makes.csv` | one per make of the game | the real brand chosen for the make, and the make's label hashes |
| `unmatched.csv` | rows of the source list that match no model of the game | kept for reference, not used by anything |

All three: UTF-8, LF, one header row, comma separated, fields with commas or quotes quoted.

The first version of this data (2026-12-09) was the source list as it came: 320 rows by display
name. It is now keyed by the **model key of the game**, because that is what the labels are
made of, and because the source list and the game do not agree on what exists: the list has
police, taxi and custom variants the game does not have as models of their own, and the game
has models no list mentions.

## `vehicles.csv`

| Column | Meaning |
|---|---|
| `model_key` | the game's internal model name (`dominator`, `cheetah2`). Its `joaat` is the label of the display name |
| `game_make` | the fictional make, as the game's model list has it. Empty for vehicles without one |
| `game_name` | the display name, as the game's model list has it: year first (`'95 Cheetah`) |
| `class` | class label of the source list; not Rockstar's classification |
| `real_make` | real manufacturer. Empty if unknown |
| `real_model` | real model as the source describes it, remarks included (`Camaro (6th gen)`, `1967 Mustang`). The generator strips brackets and leading years for the name on screen |
| `display` | optional, not present by default: add this column to set the name on screen by hand |
| `confidence` | `high`: two or more independent sources agree on one real vehicle. `medium`: one source, or several candidates. `low`: no model identified, or only derived, or no source row at all |
| `match` | how the source row was tied to the model: `exact` (same make and name), `name without year`, `second name or model key`, `no source row` |
| `source_url` | the page the row was taken from |
| `notes` | other candidates, disagreements between sources, differences between the source list and the game |
| `name_hash` | `joaat(model_key)` - label of the display name. Empty when the public text dump has no such label |
| `spec_hash` | `joaat("vehiclespec_<model_key>_base_spec_item")` - a second label with the name |
| `prog_hash` | `joaat("prog_vehicles_<model_key>")` - label with make and name in one text |
| `spec_text` | text of the second label when it is **not** the display name: the Airgator is `Airboat 09` there |
| `prog_text` | text of the third label when it is not simply make + name |
| `extra_hashes` | further labels in the interface tables (`core/0898`, `0922`, `0924`) with exactly the display name, whose label names nobody knows. Space separated. Empty for names that are also a make or occur more than six times |

## `makes.csv`

| Column | Meaning |
|---|---|
| `game_make` | the fictional make |
| `real_make` | the real brand that replaces it. One per make, because the game has one text per make. Empty when there is no basis |
| `confidence` | `high`: at least four fifths of the make's identified vehicles are of this brand, at least two vehicles, at least one of them `high`. `medium`: two thirds, or a single vehicle. `low`: no clear majority - not replaced unless you ask for `--level low` |
| `vehicles` | how many models the make has |
| `votes` | the real brands of its vehicles with their counts (vehicles of confidence `low` do not vote) |
| `notes` | why the confidence is what it is |
| `label_hash` | `joaat` of the make without spaces and hyphens. Empty for the six makes whose entry is not at that hash |
| `extra_hashes` | further labels with exactly the make as text |

## Hashes

`joaat` as the game computes it: over the UTF-8 bytes, `A`-`Z` lowered, `\` turned into `/`,
nothing else changed. `tools/carnames.py hashes` recomputes the three label columns from the
keys; with `--dump` it checks them against the public English text dump and fills the columns
that only the dump can give (`spec_text`, `prog_text`, `extra_hashes`, and whether a label
exists at all). The dump is of the **Xbox** build 1.0.2.1; that the PS5 build has the same
labels is assumed until the probe has compared them in the running game.

## Sources

Primary source for the real vehicles:

- Atlas GTA 6, "Cars and their real-life equivalents": https://atlasgta6.com/vehicles/real-life
  and the per-vehicle pages in `source_url`. Atlas aggregates GTABase, GTA6Guide.fr, Retrogems,
  The Tab, Supercar Blondie, Beebom, gta6motors.com and others; the sites it cites per row are
  in `notes`.

Cross-checked against TheBestMods, The Tab, PakWheels, DR CustoM and gta6vehicles.org (the
last only as supporting evidence).

Source for the model keys, display names and makes of the game:

- [NotHGM/gta6-hash-database](https://github.com/NotHGM/gta6-hash-database),
  `data/game/vehicles.tsv` (324 models).

Source for the label texts the hashes were checked against:

- [psviethoa/gta6-text-lang](https://github.com/psviethoa/gta6-text-lang), `en-US.tsv`.
