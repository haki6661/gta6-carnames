# Where GTA 6 takes the displayed vehicle names from, and where to step in

Status: 2026-12-10. **Nothing in here was measured on a console.** What changed since the
first version of 2026-12-09: the executable of this exact build was disassembled on the PC, so
the text lookup is no longer a guess, and the source of three other projects that touch the
same function was read.

Target: PS5, `PPSA38500`, `01.002.001`, image base `0x400000` (same build as
[gta6-blinker](https://github.com/haki6661/gta6-blinker)). Addresses are RVAs unless they say
"runtime"; runtime = RVA + `0x400000`.

Every claim carries one of three marks:

| Mark | Meaning |
|---|---|
| **Read** | read by us in the disassembly of `eboot.bin`, or computed by us from public data |
| **Published** | stated in somebody else's source or documentation, link given, not re-checked by us beyond what the text says |
| **Assumed** | a conclusion, not an observation |

The disassembled file is the 9.00 backport `eboot.bin` of 195,555,354 bytes, SHA-256
`2eaa1883…`. The console runs a sibling of it (the "B6" backport, same size, a few thousand
bytes different). That the addresses hold for the running file is **assumed**; the probe checks
it first (`payload/probe.c`, step 1).

---

## 1. Verdict in short

* A name on screen is an entry in the game's text tables. The key is `joaat` of a label; the
  entry is a small object `{vtable, char *text}` in memory. **Read.**
* All lookups go through one function, `0x1F6B340`, with 144 call sites. **Read.** Three public
  projects already change text there or behind it, on this console or on the Xbox build.
  **Published.**
* The mod needs **no code in the game** to change a name: find the entry, check it is the plain
  kind, and either write the new text over the old one or point the entry at another text.
  That is what this project proposes as the first build (section 5).
* A code hook stays the alternative, with two possible sites (section 5).
* A vehicle is not one label but three, and a make is not one label but two or three
  (section 3). The first version of this document only knew one of each.

---

## 2. The text system

### 2.1 The lookup - Read

Disassembled from `eboot.bin`; the helper scripts are not part of this repository, but every
line below can be re-read with any x86-64 disassembler at the given address.

| What | RVA | Notes |
|---|---|---|
| `text_find(u32 slot[2], u32 hash, bool flag, void *opt)` → entry | `0x1F6B340` | **144** direct calls. Walks the loaded tables from last to first and returns the entry of the first table that has the hash, else 0. Before that it consults a second map that can replace the hash by another one depending on a global flag word (purpose not followed) |
| `table_find(u32 handle, u32 hash)` → entry | `0x8BE9B30` | one table. Exactly **2** calls, both inside `text_find`: at `0x1F6B60F` and `0x1F6B6B6` |
| plain entry, method "get" | `0x8BCDBE0` | `out[0x18] = this[8]; return this[8] != 0` - the text pointer, nothing else |
| entry with variants, method "get" | `0x8BCDC00` | `this[0xC]` = count, `this[0x10]` → array of `0x20`-byte variants, each starting with a `char *`; picks one by a selector byte (gender / number) |
| vtable of the plain entry | `0xA3B7D20` | slot `+0x10` → `0x8BCDBE0` (from the relocation records of the file) |
| vtable of the variant entry | `0xA3B7D80` | slot `+0x10` → `0x8BCDC00` |
| text lock | `0xE76B330` | taken with `0x1050`, released with `0x1000` around every lookup - by `DOES_TEXT_LABEL_EXIST`, by the wrapper below and inside `text_find` itself |
| wrapper `(u64 *slot, u32 hash)` → `char *` | `0x391DC90` | lock, `text_find`, `entry->get`, unlock, returns `out[0x18]` |
| the hash function's lowercase table | `0x9EB82D0` | 256 bytes: `A`-`Z` → `a`-`z`, `\` → `/`, everything else unchanged. Non-ASCII bytes are hashed as they are |

How every caller uses it, the same few instructions each time (for example in
`DOES_TEXT_LABEL_EXIST`, `0x6D10900`):

```
slot = 0xFFFFFFFF00000000            ; "any loaded table"
entry = text_find(&slot, hash, ...)  ; 0x1F6B340
if (entry && entry->vtable[2](entry, 0, &out))   ; +0x10
    text = out.text                  ; out + 0x18
```

**The pool of tables**, as `table_find` reads it:

| Address | Content |
|---|---|
| `0xE76B238` | pointer to the slots |
| `0xE76B240` | u32: bytes per slot |
| `0xE76B244` | u32: number of slots |
| `0xE76B258` | pointer to a bitmap, one bit per slot: loaded or not |

slot → object → map `{u32 groups; u32; u64 group_base}`. A table is an open-addressing hash map
in groups of 16 (a "swiss table"): a group is `0x110` bytes, 16 control bytes followed by 16
slots of `{u32 hash; u32; u64 entry}`. A control byte is `hash & 0x7F` when its slot is used and
has the top bit set when it is empty. The search starts at group `(hash >> 7) & (groups - 1)`
and moves on by one until a group has an empty slot. **It is not a sorted array and there is no
binary search** - that was GTA 5.

### 2.2 What other projects say about the same things - Published

| Project | What it states | How it fits |
|---|---|---|
| [ZiZc3/VI-Patch](https://github.com/ZiZc3/VI-Patch) (PS5, this build), `src/patches.h`, `src/vipatch.c` | calls `0x1F6B340` "the text lookup"; its "Unlock hidden settings" replaces the first 8 bytes (`55 48 89 E5 41 57 41 56`) by a jump to a cave at `0x8F6B880` that compares `esi` with its own hashes and returns its own `{vtable, char *}` entries. For game entries it checks the vtable `0xA3B7D20` and then overwrites the text in place, or swaps the pointer at `+8` to its own buffer (custom radio) | same function, same vtable, same entry layout as read here. It is the proof that both ways - a hook in front of the lookup, and rewriting an entry from a payload - work on this console |
| [bizkut/OpenLeonidaLoader](https://github.com/bizkut/OpenLeonidaLoader) (PS5), `LeonidaMenu/src/offsets.h` | `GAME_LABEL_LOOKUP` at runtime `0x03D1DC90`, called as `(u64 *ctx = 0xFFFFFFFF00000000, u32 hash)` → UTF-8 | that is the wrapper `0x391DC90`; we read that it calls `0x1F6B340` |
| [letilav0/VISE](https://github.com/letilav0/VISE) (Xbox 1.0.2.1), `text_labels.hpp` | a loaded table holds one 16-byte entry per label, a vtable and a pointer to the words; overrides a label by writing the pointer and **re-applies once per second because the game reloads tables**; leaves entries with variants alone | same layout; the reload is the reason a payload has to stay and repeat (section 5) |
| [0x000NULL/vicerpf](https://github.com/0x000NULL/vicerpf), `src/texttable.rs` | on disk a table is a resource with a hash map in groups of 272 bytes, 16 control bytes and 16 slots `{u32 hash, u32 0, u64 value}`, text as NUL-terminated UTF-8 in pages of up to 1 MiB, never deduplicated | 272 = `0x110`: the map in memory is the map in the file with the pointers fixed up |
| [psviethoa/gta6-text-lang](https://github.com/psviethoa/gta6-text-lang) | 13 languages, 579,496 entries in 2,347 tables per language, key = `joaat(lowercase(label))`, labels not stored | used for all counts in section 3 |
| [wisky3107/awesome-gta-vi-localize](https://github.com/wisky3107/awesome-gta-vi-localize), `docs/02-eboot.md` | a Vietnamese patch rebuilds the archives instead and switches the archive signature check off in the executable (runtime `0x8E1285`) | the "replace the table" route exists after all, at the price of rebuilding archives - not pursued here |
| [r00tastic/gta6-turkce-yama](https://github.com/r00tastic/gta6-turkce-yama), [brisoleg/GTA-VI-PS5-Ukrainian-Patch](https://github.com/brisoleg/GTA-VI-PS5-Ukrainian-Patch) | translations for this build as a payload that "replaces text in the memory of the running game"; the Ukrainian one keeps running, can be toggled in game, and asks to reopen menus that were on screen | **no source in either repository** (README and a release file only), so the method is not known. What they describe is what rewriting entries from a resident payload looks like from outside - **assumed** |

### 2.3 What is still assumed

* That **every** screen that shows a vehicle name gets it through `text_find`. 144 call sites
  and one table map per table make another path unlikely, but a screen could keep a copy of a
  text it fetched once (the Ukrainian patch's "close and reopen the menu" points that way).
* That the three text tables with the vehicle names stay loaded, and how often the game
  rebuilds them. VISE says tables are reloaded; how that looks on PS5 is unmeasured.
* That writing a pointer or a short text from outside, without holding the text lock, is safe.
  A pointer is 8 aligned bytes and changes in one step; a text written over a longer one is
  terminated at every moment, because the old terminator stays where it was. VI-Patch does both
  from its payload. Still: unmeasured here.
* That the label hashes taken from the Xbox dump are the same on PS5. The probe compares the
  text behind every hash with the text we expect.

---

## 3. Which labels a vehicle has

Computed from two public files: the English text dump (`en-US.tsv`, psviethoa) and the model
list of [NotHGM/gta6-hash-database](https://github.com/NotHGM/gta6-hash-database)
(`data/game/vehicles.tsv`, 324 models, 294 of them with a display name). **Read** in the sense
of "computed here", on data of the Xbox build.

**A model has up to three labels:**

| Label | Table | Text | Found for |
|---|---|---|---|
| `<model>` | `core/0898` | the name: `Dominator`, `'95 Cheetah` | 291 of 294 named models |
| `VEHICLESPEC_<MODEL>_BASE_SPEC_ITEM` | `core/0922` | the name again | 313 hits, 270 with exactly the display name |
| `PROG_VEHICLES_<MODEL>` | `core/0898` | make and name in one text: `Nagasaki Carbon RS`, `'50 Albany Hermes` | 266 |

The second and third are why "replace `joaat(model)`" would have renamed some screens and left
others. The third is also the only place where a make can be right for a single car, because
there the make is part of the car's own text.

**A make has two or three entries with the same text:** one at `joaat(make without spaces and
hyphens)` in `core/0898` (70 of 76 makes), usually a second one in `core/0898` and a third in
`core/0924` whose labels nobody has published. Six makes have no entry at the expected hash at
all (`Dundreary`, `Emperor`, `Gallivanter`, `Invetero`, `Lure Predator`, `Übermacht`); their
entries are only known by text. `data/makes.csv` lists all of them as `extra_hashes`.

**What the natives do - Read.** `GET_DISPLAY_NAME_FROM_VEHICLE_MODEL` (`0x6DC1510`) and
`GET_MAKE_NAME_FROM_VEHICLE_MODEL` (`0x6DC6680`) both contain their own native hash as an
immediate, so the published addresses are right for this file. Both look the model up and read
the `u32` at `+0x120` of its model info, which the first returns as it is: **a label hash, not a
string**. `_GET_VEHICLE_MAKE_NAME_HASH_FROM_MODEL` (`0x6DB5440`) reads a `u32` at `+0xB4` of
another record. Scripts hand these hashes to the text system; hooking the natives would only
change which label is asked for, and the label would still have to exist.

**No vehicle or make name is in `eboot.bin`.** Searched the whole image for `Dominator`,
`Bravado`, `Vapid`, `Benefactor`, `Übermacht` as NUL-terminated strings: none. **Read.** The
"patch the strings in the executable" route is closed for good.

Things the mod cannot reach by replacing whole entries: a name inside a longer text (a mission
line, an article, the names of special vehicles such as `Status RSX`), and names that are drawn
into textures (badges on the cars, dealer logos).

---

## 4. The three routes, re-judged

| Route | Verdict |
|---|---|
| (a) Rebuild the text table in the archive | possible in principle - a Vietnamese patch does it with the signature check patched out - but it means repacking multi-gigabyte archives and a table of 2.15 MB for 600 short names. Not pursued |
| (b) Change what the lookup returns, at run time | **the route.** Two flavours, see below |
| (c) Patch strings in `eboot.bin` | nothing there to patch |

---

## 5. Where to step in

### Proposal: rewrite the entries, no code in the game

A payload that stays running does, every second or so, for every hash of its table:

1. find the entry the way `table_find` does (read the pool, the map, the group),
2. check `entry->vtable == 0xA7B7D20` (runtime), leave everything else alone,
3. read the text and compare it with the text the table expects (`Dominator`); if it is
   something else, leave it alone - wrong build, wrong language, or already replaced,
4. if the new text is not longer: write it over the old one; otherwise write it once into
   memory of its own and set the pointer at `entry + 8`.

Why this first:

* **No free code bytes needed**, and so no quarrel over the `.text` tail, which is all but full
  (section 4 of [design.md](design.md)).
* **It does not touch `0x1F6B340`**, whose first bytes VI-Patch already replaces when "Unlock
  hidden settings" is on.
* **Every step can be tried with reads first.** The probe does steps 1 to 3 for the whole table
  without writing a byte.
* **It checks before it writes**, per entry. A code hook answers by hash alone.
* It is how VI-Patch renames radio stations on this console and how VISE renames labels on Xbox.

What it costs: the payload has to stay (tables get reloaded), a screen may show the old name
until it is reopened, and it cannot be an XML patch.

### Alternative 1: a hook in front of `table_find`

Redirect the two calls of `0x8BE9B30` inside `text_find` to a cave that compares `esi` with our
hashes and returns our own `{vtable, char *}` entry, else jumps on to `0x8BE9B30`. The rel32 of
the first call (`0x1F6B610`) is at an address divisible by 4 and can be swapped in one write
like the blinker's; the second (`0x1F6B6B7`) is not, so that one needs the game stopped or an
XML patch. Survives every reload, needs no resident payload, **and it is the only form that can
be an XML patch**. Costs code and table in game memory: about 60 bytes of code plus 20 bytes
and a text per hash. The 847 free bytes of the `.text` tail hold roughly twenty makes that way,
not the list.

### Alternative 2: the same hook where VI-Patch has it

A jump at `0x1F6B340` itself, proven in the wild by VI-Patch. With VI-Patch's "Unlock hidden
settings" switched on, that site is already taken and the hook would have to chain behind it.
No advantage over alternative 1 except that it is one site instead of two.

### Not a way: the natives

`0x6DC1510` / `0x6DC6680` return label hashes. A hook there can only make the game ask for a
different existing label.

---

## 6. Data used, and how to reproduce it

| File | Source | In this repository |
|---|---|---|
| `eboot.bin` 01.002.001 (9.00 backport) | your own copy of the game | no |
| `en-US.tsv` (579,496 rows) | `raw.githubusercontent.com/psviethoa/gta6-text-lang/main/en-US.tsv` | no; `tools/carnames.py hashes --dump` reads it |
| `data/game/vehicles.tsv` (324 models) | `NotHGM/gta6-hash-database` | no; model keys and names are merged into `data/vehicles.csv` |
| `src/caves.map` | `ZiZc3/VI-Patch` | no |

The hash, as the game computes it:

```c
uint32_t joaat(const char *s) {
    uint32_t h = 0;
    for (; *s; ++s) {
        uint8_t c = (uint8_t)*s;
        if (c >= 'A' && c <= 'Z') c += 32; else if (c == '\\') c = '/';
        h += c; h += h << 10; h ^= h >> 6;
    }
    h += h << 3; h ^= h >> 11; h += h << 15;
    return h;
}
```

`joaat("dominator") = 0x04CE68AC`, the game's own hash of that model.
