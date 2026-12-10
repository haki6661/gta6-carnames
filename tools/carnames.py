#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Builds the replacement table of gta6-carnames from data/vehicles.csv and data/makes.csv.

  python tools/carnames.py hashes [--dump en-US.tsv]
      Recomputes the label hashes in both CSV files. With --dump (the public English text dump
      of the game, psviethoa/gta6-text-lang - not part of this repository) it also checks every
      hash against the dump and fills extra_hashes: further labels that carry exactly the same
      text and whose names nobody knows.

  python tools/carnames.py gen [--level high|medium|low] [--mismatch keep|prefix|skip]
      Writes payload/names.h (for the probe: every row, whatever its level) and
      build/names.bin (for the installer: only rows of the chosen level and better),
      and prints what the table costs.

  python tools/carnames.py selftest

The hash is the game's own: joaat over the bytes, with A-Z lowered and '\\' turned into '/'
(the 256-byte table at RVA 0x9EB82D0 of eboot.bin 01.002.001 does exactly that and nothing
else, so non-ASCII bytes are hashed as they are).
"""
import argparse
import collections
import csv
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VEHICLES = os.path.join(ROOT, "data", "vehicles.csv")
MAKES = os.path.join(ROOT, "data", "makes.csv")
SHORT = os.path.join(ROOT, "data", "short-names.csv")
COMMON = os.path.join(ROOT, "data", "common-words.txt")
TEXT_MAX = 160          # payload/tables.h
NAMES_H = os.path.join(ROOT, "payload", "names.h")
NAMES_BIN = os.path.join(ROOT, "build", "names.bin")
INSTALL_H = os.path.join(ROOT, "payload", "install.h")
CONSOLE = os.path.join(ROOT, "build", "console-names.tsv")
IMG_BASE = 0x400000

LEVELS = {"high": 0, "medium": 1, "low": 2}
KIND_NAME, KIND_MAKE, KIND_PROG = 0, 1, 2
# Tables of the dump that hold interface text for vehicles. Extra hashes are only taken from
# these, so a mission line that happens to read "Bravado" is left alone.
UI_TABLES = {("core", "0898"), ("core", "0922"), ("core", "0924")}
# A name that occurs more often than this is a word, not a name ("Trailer", "Bus").
MAX_SAME_TEXT = 6
# Free bss gaps the installer could keep longer strings in (docs/design.md): the big one
# first, then the pieces between other mods' blocks. Same list as BSS_GAPS in addresses.h.
BSS_GAPS = [(0xE7C56D0, 2352), (0xE7C6C10, 176), (0xE7C6F88, 120), (0xE7C70F0, 144),
            (0xE7C7210, 176), (0xE7C7450, 176), (0xE7C7BE8, 280), (0xE7C7D5C, 164),
            (0xE7C7F30, 80), (0xE7C7F90, 112), (0xE7C71C0, 64), (0xE7C7ED8, 40), (0xE7C6F60, 32)]
POOL_BYTES = BSS_GAPS[0][1]


def pack(texts):
    """Longest text first into the first gap that still has room.
    Returns {text: RVA of its first byte}, or None when they do not fit."""
    free = [[rva, n] for rva, n in BSS_GAPS]
    at = {}
    for t in sorted(texts, key=lambda t: (-len(t.encode("utf-8")), t)):
        n = len(t.encode("utf-8")) + 1
        for f in free:
            if n <= f[1]:
                at[t] = f[0]
                f[0] += n
                f[1] -= n
                break
        else:
            return None
    return at


def joaat(text):
    h = 0
    for b in text.encode("utf-8"):
        if 0x41 <= b <= 0x5A:
            b += 0x20
        elif b == 0x5C:
            b = 0x2F
        h = (h + b) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    h = (h + (h << 15)) & 0xFFFFFFFF
    return h


def hx(h):
    return "%08x" % h


def read_csv(path):
    with open(path, encoding="utf-8", newline="") as f:
        r = csv.DictReader(f)
        return r.fieldnames, list(r)


def write_csv(path, fields, rows):
    with open(path, "w", encoding="utf-8", newline="") as f:
        w = csv.DictWriter(f, fieldnames=fields, lineterminator="\n")
        w.writeheader()
        w.writerows(rows)


def make_label(make):
    """The label of a make is its name without spaces and hyphens: 'Del Perro' -> 'delperro'."""
    return re.sub(r"[ \-]", "", make).lower()


def prog_text(make, name):
    """The text of PROG_VEHICLES_<MODEL>: make and name, a leading year stays in front."""
    m = re.match(r"^('\d\d) (.+)$", name)
    if not make:
        return name
    return "%s %s %s" % (m.group(1), make, m.group(2)) if m else "%s %s" % (make, name)


def model_year(game_name, real_model):
    """"'65" for a game name that starts with a year, else ''. The real car's own year wins
    when the list names exactly one ('1970 Challenger' under the '69 Gauntlet)."""
    if not re.match(r"^'\d\d ", game_name):
        return ""
    m = re.match(r"^(19|20)(\d\d) ", real_model)
    return "'" + (m.group(2) if m else game_name[1:3])


def clean_model(real_model):
    """'Camaro (6th gen)' -> 'Camaro', '1967 Mustang' -> 'Mustang': brackets and model years
    are remarks for the reader of the list, not part of the name on screen."""
    name = re.sub(r"\s*\([^)]*\)", "", real_model)
    name = re.sub(r"^(19|20)\d\d(\s*[-–]\s*\d\d(\d\d)?)?\+?\s+", "", name.strip())
    return name.strip()


def load_dump(path):
    by_hash = collections.defaultdict(list)
    by_text = collections.defaultdict(list)
    with open(path, encoding="utf-8", newline="") as f:
        r = csv.reader(f, delimiter="\t", quoting=csv.QUOTE_NONE)
        head = next(r)
        col = {n: i for i, n in enumerate(head)}
        for x in r:
            row = (x[col["group"]], x[col["table"]], x[col["hash"]], x[col["text"]])
            by_hash[row[2]].append(row)
            if (row[0], row[1]) in UI_TABLES:
                by_text[row[3]].append(row)
    return by_hash, by_text


def extra_for(text, known, by_text):
    """Hashes in the interface tables with exactly this text that are not known yet."""
    same = by_text.get(text, [])
    if not text or len(same) > MAX_SAME_TEXT:
        return []
    return sorted({r[2] for r in same} - set(known))


def cmd_hashes(args):
    vf, vehicles = read_csv(VEHICLES)
    mf, makes = read_csv(MAKES)
    dump = load_dump(args.dump) if args.dump else None
    stats = collections.Counter()
    make_names = {m["game_make"] for m in makes}

    for v in vehicles:
        key = v["model_key"]
        v["name_hash"] = hx(joaat(key))
        v["spec_hash"] = hx(joaat("vehiclespec_%s_base_spec_item" % key))
        v["prog_hash"] = hx(joaat("prog_vehicles_%s" % key))
        if not dump:
            continue
        by_hash, by_text = dump
        name = v["game_name"]
        for col, want in (("name_hash", name), ("spec_hash", name),
                          ("prog_hash", v.get("prog_text") or prog_text(v["game_make"], name))):
            texts = [r[3] for r in by_hash.get(v[col], [])]
            if not texts:
                stats[col + " absent"] += 1
                v[col] = ""                     # the label does not exist for this model
            elif want in texts:
                stats[col + " ok"] += 1
            else:
                stats[col + " other text"] += 1
                if col == "prog_hash":
                    v["prog_text"] = texts[0]   # keep what the game really says
                elif col == "spec_hash":
                    v["spec_text"] = texts[0]   # a second name: 'Airboat 09' for the Airgator
                else:
                    print("  %s %s: dump has %r, CSV says %r" % (key, col, texts[0], want))
        known = [v["name_hash"], v["spec_hash"], v["prog_hash"]]
        # A model that is called like a make ('Seashark') shares its text with the make's
        # entries; nobody can tell those apart by text, so it gets no extra hashes.
        v["extra_hashes"] = "" if name in make_names else " ".join(extra_for(name, known, by_text))

    for m in makes:
        m["label_hash"] = hx(joaat(make_label(m["game_make"])))
        if not dump:
            continue
        by_hash, by_text = dump
        texts = [r[3] for r in by_hash.get(m["label_hash"], [])]
        if m["game_make"] in texts:
            stats["make label ok"] += 1
        else:
            stats["make label not at joaat(make)"] += 1
            m["label_hash"] = ""
        m["extra_hashes"] = " ".join(extra_for(m["game_make"], [m["label_hash"]], by_text))

    write_csv(VEHICLES, vf, vehicles)
    write_csv(MAKES, mf, makes)
    print("%d vehicles, %d makes written" % (len(vehicles), len(makes)))
    for k in sorted(stats):
        print("  %-34s %d" % (k, stats[k]))


def build_rows(mismatch, cut=2, common="keep"):
    """Every replacement as (hash, kind, level, was, now), one per hash.
    cut: the level the table is built for - a make whose own row is not part of the table
    counts as a make without a brand. common: "skip" leaves labels alone that were only found
    by their text when that text is an ordinary word (data/common-words.txt)."""
    _, vehicles = read_csv(VEHICLES)
    _, makes = read_csv(MAKES)
    real_of = {m["game_make"]: m for m in makes}
    rows, skipped = [], collections.Counter()
    short = {r["long"]: r["short"] for r in read_csv(SHORT)[1]} if os.path.exists(SHORT) else {}
    words = set()
    if common == "skip" and os.path.exists(COMMON):
        with open(COMMON, encoding="utf-8") as f:
            words = {l.strip() for l in f if l.strip() and not l.startswith("#")}

    def sh(brand):                      # "Mercedes" for "Mercedes-Benz": the form people say
        return short.get(brand, brand)

    for m in makes:
        if not m["real_make"]:
            skipped["make without a real brand"] += 1
            continue
        level = LEVELS[m["confidence"]]
        for n, h in enumerate([m["label_hash"]] + m["extra_hashes"].split()):
            if h:
                rows.append((int(h, 16), KIND_MAKE, level, m["game_make"], sh(m["real_make"]), n > 0))

    for v in vehicles:
        model = v.get("display") or clean_model(v["real_model"])   # "display" overrides by hand
        if not model or not v["real_make"]:
            skipped["vehicle without a real model"] += 1
            continue
        level = LEVELS[v["confidence"]]
        mk = real_of.get(v["game_make"])
        brand = mk["real_make"] if mk and LEVELS[mk["confidence"]] <= cut else ""
        # A make without a brand - or one whose brand is too uncertain to be in this table -
        # keeps its game text, so the name has to carry the brand: "Learjet 45", not
        # "Buckingham 45". A name set by hand is taken as it is.
        if not brand and not v.get("display"):
            model = "%s %s" % (sh(v["real_make"]), model)
        # The game writes the model year in front ("'65 Buccaneer"); the real name keeps
        # that habit, with the real car's year where the list gives exactly one.
        year = model_year(v["game_name"], v["real_model"])
        differs = bool(brand) and brand != v["real_make"]
        if differs and mismatch == "skip":
            skipped["vehicle of another brand than its make"] += 1
            continue
        # The make is one text for all its cars. A car of another brand would read
        # "Cadillac Riviera"; "prefix" makes that "Cadillac Buick Riviera" at least honest.
        name = "%s %s" % (sh(v["real_make"]), model) if differs and mismatch == "prefix" else model
        if year:
            name = "%s %s" % (year, name)
        game = v["game_name"]
        if game in real_of:
            # Called like a make: joaat(model) IS the make's label. The make row decides it.
            skipped["model name that is also a make name (make+model text still replaced)"] += 1
        else:
            for n, h in enumerate([v["name_hash"]] + v["extra_hashes"].split()):
                if h:
                    rows.append((int(h, 16), KIND_NAME, level, game, name, n > 0))
        if v["spec_hash"] and (game not in real_of or v.get("spec_text")):
            rows.append((int(v["spec_hash"], 16), KIND_NAME, level, v.get("spec_text") or game, name, False))
        if v["prog_hash"]:
            was = v.get("prog_text") or prog_text(v["game_make"], game)
            # Make first, then the year: "Buick '65 Riviera". The game has the year in front
            # ("'65 Albany Buccaneer"), but this way the name "'65 Riviera" is the end of
            # this text and the two share one string.
            if not brand and not v.get("display"):
                full = "%s %s" % (year, model) if year else model      # brand is in the name
            else:
                full = "%s %s" % (sh(v["real_make"]), "%s %s" % (year, model) if year else model)
            rows.append((int(v["prog_hash"], 16), KIND_PROG, level, was, full, False))

    # One hash, one answer. Two rows for the same hash with different texts are an error in
    # the data; the same text twice is just a duplicate.
    # A hash that is known by its label beats the same hash found by text only (r[5]).
    # Two rows that both found the hash by text and want different things: nobody can say
    # which is right, so the hash is left alone.
    seen, clashes, unsure = {}, [], set()
    for r in sorted(rows, key=lambda r: (r[0], r[5], r[1:5])):
        if r[5] and r[3] in words:
            skipped["label found by text only, and the text is an ordinary word"] += 1
            continue
        old = seen.get(r[0])
        if old is None:
            seen[r[0]] = r
        elif old[3:5] != r[3:5] and not r[5]:
            clashes.append((old, r))
        elif old[3:5] != r[3:5] and old[5]:
            unsure.add(r[0])
    for h in unsure:
        del seen[h]
        skipped["label found by text only, with two different answers"] += 1
    return [r[:5] for r in sorted(seen.values())], skipped, clashes


def side_file(path, what):
    """console-variants.tsv / console-extra.tsv next to console-names.tsv, if they are there.
    variants: {hash: {index: text}} - the forms of an entry with variants ("dem Tempesta").
    extra:    {hash: text} - further labels the probe found carrying one of our texts."""
    side = os.path.join(os.path.dirname(path), "console-%s.tsv" % what)
    got = {}
    if os.path.exists(side):
        with open(side, encoding="utf-8", newline="") as f:
            for r in csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE):
                if what == "variants":
                    got.setdefault(int(r["hash"], 16), {})[int(r["index"])] = r["text"]
                else:
                    got[int(r["hash"], 16)] = r["text"]
    return got


def with_variants(rows, path, words):
    """Adds the console's further labels, and splits a row whose entry has variants into one
    row per form: the article stays, the name changes ("dem Tempesta" -> "dem Huracan").
    Returns the rows and {(hash, old text): index of the variant}."""
    stats = collections.Counter()
    by_was = collections.defaultdict(set)
    for h, kind, level, was, now in rows:
        by_was[was].add((kind, level, now))
    known = {r[0] for r in rows}
    for h, text in sorted(side_file(path, "extra").items()):
        answers = by_was.get(text, set())
        if h in known or len({a[2] for a in answers}) != 1:
            continue
        if text in words:
            stats["further label left alone: its text is an ordinary word"] += 1
            continue
        kind, level, now = sorted(answers)[0]
        rows.append((h, kind, level, text, now))
        stats["further label of the console added"] += 1
    variants = side_file(path, "variants")
    out, index = [], {}
    for h, kind, level, was, now in sorted(rows):
        forms = variants.get(h)
        if not forms:
            out.append((h, kind, level, was, now))
            continue
        # Is this entry really the vehicle? Its bare form must be a text another label of
        # ours has too - "Swift" was found by text and is an adjective with four endings here.
        if forms.get(0) != was or (kind, level, now) not in by_was.get(was, ()) or len(by_was[was]) != 1:
            stats["entry with variants that is not this name, left alone"] += 1
            continue
        for i, text in sorted(forms.items()):
            if not text.endswith(was):
                stats["variant that does not end in the name, left alone"] += 1
                continue
            out.append((h, kind, level, text, text[:len(text) - len(was)] + now))
            index[(h, text)] = i
            stats["variant of an entry"] += 1
    return out, index, stats


def as_console(rows, path):
    """Fits the rows to what a console really has (probe-names.tsv of payload/probe.c).
    The hash lists come from an English text dump; a game set to another language has other
    texts under the same hashes - German writes "Hermes (1950)" for "'50 Hermes" and
    "Kipplaster" for "Dump". The installer only touches an entry that holds exactly the
    expected old text, so the old text is taken from the console, and a year in front of the
    new text moves to where that language has it."""
    have = {}
    with open(path, encoding="utf-8", newline="") as f:
        for r in csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE):
            if r["class"] == "plain" and r["text"]:
                have.setdefault(int(r["hash"], 16), r["text"])
    # An entry with variants: its first variant is the bare name, and stands for the entry here.
    for h, forms in side_file(path, "variants").items():
        if 0 in forms:
            have.setdefault(h, forms[0])
    out, stats = [], collections.Counter()
    for h, kind, level, was, now in rows:
        text = have.get(h)
        if text is None:
            stats["not on the console as a plain entry (kept as in the list)"] += 1
        elif text == was:
            stats["same text"] += 1
        else:
            m = re.search(r" \(((?:19|20)\d\d)\)$", text)
            y = re.search(r"(?:^| )'(\d\d) ", now)
            if m and y:
                yy = y.group(1)
                year = m.group(1) if m.group(1)[2:] == yy else ("20" if int(yy) <= 26 else "19") + yy
                now = (now[:y.start()] + " " + now[y.end():]).strip() + " (%s)" % year
                stats["year moved behind the name"] += 1
            elif m and not re.search(r"\(\d{4}\)$", now):
                now = "%s (%s)" % (now, m.group(1))
                stats["year added behind the name"] += 1
            else:
                stats["other text in this language"] += 1
            was = text
        out.append((h, kind, level, was, now))
    if stats["year moved behind the name"]:
        # This language writes the year behind the name; names that carry a year of their own
        # ("'15 Suburban", set by hand) follow.
        for i, (h, kind, level, was, now) in enumerate(out):
            y = re.search(r"(?:^| )'(\d\d) ", now)
            if y:
                yy = y.group(1)
                now = (now[:y.start()] + " " + now[y.end():]).strip() + " (%s%s)" % ("20" if int(yy) <= 26 else "19", yy)
                out[i] = (h, kind, level, was, now)
    return out, stats


def c_string(s):
    out = []
    for b in s.encode("utf-8"):
        if b in (0x22, 0x5C):
            out.append("\\" + chr(b))
        elif 0x20 <= b < 0x7F:
            out.append(chr(b))
        else:
            out.append('\\x%02x""' % b)      # "" ends the escape before a following hex digit
    return '"' + "".join(out) + '"'


def edition(args, console, idx, name):
    """One table: the list as it is (console None) or fitted to a console's texts.
    Prints what it costs and returns its part of install.h."""
    # The probe gets every row there is; it only reads, and a row too many costs nothing.
    every, _, clashes = build_rows("keep")
    rows, skipped, more = build_rows(args.mismatch, LEVELS[args.level], args.common_words)
    clashes += more
    for a, b in clashes:
        print("CLASH %08x: %r -> %r  and  %r -> %r" % (a[0], a[3], a[4], b[3], b[4]))
    if clashes:
        sys.exit("fix the data first: %d hashes have two different answers" % len(clashes))

    variant_of = {}
    print("== %s" % name)
    if console:
        every, _ = as_console(every, console)
        rows, cs = as_console(rows, console)
        print("console   texts taken from %s" % os.path.relpath(console, ROOT))
        words = set()
        if args.common_words == "skip" and os.path.exists(COMMON):
            with open(COMMON, encoding="utf-8") as f:
                words = {l.strip() for l in f if l.strip() and not l.startswith("#")}
        rows, variant_of, vs = with_variants(rows, console, words)
        cs.update(vs)
        for why, n in sorted(cs.items()):
            print("          %d x %s" % (n, why))
    os.makedirs(os.path.dirname(NAMES_BIN), exist_ok=True)
    # names.h, for the probe: from the last table, so a probe sent with the build knows the
    # texts of the console the build was fitted to.
    with open(NAMES_H, "w", encoding="utf-8", newline="\n") as f:
        f.write("/* Generated by tools/carnames.py gen from the CSV files in data - do not edit by hand.\n"
                " * Every row of the data, whatever its level: the probe only reads. */\n"
                "#ifndef NAMES_H\n#define NAMES_H\n#include <stddef.h>\n#include <stdint.h>\n"
                "struct name_row {\n"
                "    uint32_t hash;      /* joaat of the label */\n"
                "    uint8_t  kind;      /* 0 model name, 1 make, 2 make and model in one text */\n"
                "    uint8_t  level;     /* 0 high, 1 medium, 2 low */\n"
                "    const char *was;    /* the text the game is expected to have */\n"
                "    const char *now;    /* the text the mod would put there */\n"
                "};\n"
                "static const struct name_row NAMES[] = {\n")
        for h, kind, level, was, now in every:
            f.write("    {0x%08xu, %d, %d, %s, %s},\n" % (h, kind, level, c_string(was), c_string(now)))
        f.write("};\n#define NAMES_COUNT (sizeof(NAMES) / sizeof(NAMES[0]))\n#endif\n")

    # names.bin: header, rows sorted by hash, then the strings.
    #   header  "CARN", u16 version = 1, u16 rows, u32 offset of the strings, u32 size of the file
    #   row     u32 hash, u16 offset of "was", u16 offset of "now"   (offsets into the strings)
    #   strings NUL-terminated UTF-8, each distinct string once
    cut = LEVELS[args.level]
    for r in rows:
        for t in r[3:5]:
            if len(t.encode("utf-8")) >= TEXT_MAX - 1:
                sys.exit("text of %08x is too long for the payload's buffers: %r" % (r[0], t))
    chosen = [r for r in rows if r[2] <= cut and r[3] != r[4]]     # "Kayak" stays "Kayak"
    pool, offs = bytearray(), {}

    def put(s):
        if s not in offs:
            offs[s] = len(pool)
            pool.extend(s.encode("utf-8") + b"\0")
        return offs[s]

    body = b"".join(struct.pack("<IHH", h, put(was), put(now)) for h, _, _, was, now in chosen)
    if len(pool) > 0xFFFF:
        sys.exit("strings are %d bytes, the 16-bit offsets do not reach that far" % len(pool))
    head = struct.pack("<4sHHII", b"CARN", 1, len(chosen), 16 + len(body), 16 + len(body) + len(pool))
    with open(NAMES_BIN, "wb") as f:
        f.write(head + body + bytes(pool))

    # What it costs in the game. A text that is not longer than the one it replaces is
    # written over it; a longer one needs memory of its own, once per distinct text. A text
    # that is the end of another text in own memory points into that one: "'65 Riviera" into
    # "Buick '65 Riviera". (Not into a text written in place: that buffer is the game's and
    # can go away with its table.)
    def size(t):
        return len(t.encode("utf-8"))
    longer = {now for _, _, _, was, now in chosen if size(now) > size(was)}
    inner = {t: max((p for p in longer if p != t and p.endswith(t)), key=size, default=None) for t in longer}
    inner = {t: p for t, p in inner.items() if p}
    whole = longer - set(inner)
    pool_need = sum(size(t) + 1 for t in whole)
    at = pack(whole)
    kinds = collections.Counter(r[1] for r in chosen)
    print("names.h   %d rows (all levels, every vehicle)" % len(every))
    print("names.bin %d rows at level %s and better: %d model names, %d makes, %d make+model"
          % (len(chosen), args.level, kinds[KIND_NAME], kinds[KIND_MAKE], kinds[KIND_PROG]))
    print("          %d bytes: 16 header + %d rows + %d strings" % (16 + len(body) + len(pool), len(body), len(pool)))
    in_place = sum(1 for r in chosen if size(r[4]) <= size(r[3]))
    tail = sum(1 for r in chosen if size(r[4]) > size(r[3]) and r[4] in inner)
    print("in place  %d rows fit over the old text" % in_place)
    print("shared    %d rows point into the end of another text in own memory" % tail)
    total = sum(n for _, n in BSS_GAPS)
    if at is None:
        where = "DOES NOT FIT the bss gaps of %d" % total
    elif pool_need <= POOL_BYTES:
        where = "fits the big bss gap of %d" % POOL_BYTES
    else:
        where = "fits the %d bss gaps of %d together, %d left" % (len(BSS_GAPS), total, total - pool_need)
    print("own memory %d rows need it: %d distinct texts, %d bytes - %s"
          % (len(chosen) - in_place - tail, len(whole), pool_need, where))

    # install.h: what the installer writes. Addresses are absolute (image base 0x400000).
    def own(now, was):
        if size(now) <= size(was) or at is None:
            return 0
        if now in at:
            return IMG_BASE + at[now]
        parent = inner[now]
        while parent in inner:              # the end of an end
            parent = inner[parent]
        return IMG_BASE + at[parent] + size(parent) - size(now)
    out = ["static const struct pool_text POOL_%d[] = {\n" % idx]
    for t, rva in sorted((at or {}).items(), key=lambda x: x[1]):
        out.append("    {0x%xULL, %s},\n" % (IMG_BASE + rva, c_string(t)))
    if not at:
        out.append("    {0, \"\"},\n")
    out.append("};\nstatic const struct install_row INSTALL_%d[] = {\n" % idx)
    for h, kind, _, was, now in chosen:
        out.append("    {0x%08xu, %d, %s, %s, 0x%xULL, %d},\n"
                   % (h, kind, c_string(was), c_string(now), own(now, was), variant_of.get((h, was), -1)))
    out.append("};\n")
    for why, n in sorted(skipped.items()):
        print("skipped   %d x %s" % (n, why))
    return dict(name=name, text="".join(out), rows=len(chosen), pool=len(at or {}), fits=0 if at is None else 1)


def cmd_gen(args):
    # --console may be given several times: one table each, all in one payload, and the
    # payload takes the one that fits the running game. "none" is the English list as it is;
    # "German=path/console-names.tsv" a table fitted to that console, with a name for the log.
    asked = args.console or (["none", "console=" + CONSOLE] if os.path.exists(CONSOLE) else ["none"])
    eds = []
    for i, c in enumerate(asked):
        if c == "none":
            eds.append(edition(args, None, i, "English"))
        else:
            name, _, path = c.rpartition("=")
            eds.append(edition(args, path, i, name or "console"))
    with open(INSTALL_H, "w", encoding="utf-8", newline="\n") as f:
        f.write("/* Generated by tools/carnames.py gen --level %s --mismatch %s - do not edit by hand.\n"
                " * The rows the installer writes, and where the longer texts go: one table per\n"
                " * language the payload knows. */\n"
                "#ifndef INSTALL_H\n#define INSTALL_H\n#include <stddef.h>\n#include <stdint.h>\n"
                "#define INSTALL_WHAT \"%s, %s\"\n"
                "struct pool_text { uint64_t addr; const char *text; };\n"
                "struct install_row {\n"
                "    uint32_t hash;      /* joaat of the label */\n"
                "    uint8_t  kind;      /* 0 model name, 1 make, 2 make and model in one text */\n"
                "    const char *was;    /* the text the game must have, else the row is left alone */\n"
                "    const char *now;    /* the text to put there */\n"
                "    uint64_t own;       /* 0: written over the old text; else: where the new text lives */\n"
                "    int8_t   variant;   /* -1: a plain entry; else: this variant of an entry with variants */\n"
                "};\n" % (args.level, args.mismatch, args.level, args.mismatch))
        for e in eds:
            f.write(e["text"])
        f.write("struct edition {\n"
                "    const char *name;\n"
                "    int fits;           /* 0: the longer texts do not fit the free memory */\n"
                "    const struct pool_text *pool; size_t pool_n;\n"
                "    const struct install_row *rows; size_t rows_n;\n"
                "};\nstatic const struct edition EDITIONS[] = {\n")
        for i, e in enumerate(eds):
            f.write("    {%s, %d, POOL_%d, %d, INSTALL_%d, %d},\n" % (c_string(e["name"]), e["fits"], i, e["pool"], i, e["rows"]))
        f.write("};\n#define EDITION_COUNT %d\n#define INSTALL_MAX %d\n#endif\n"
                % (len(eds), max(e["rows"] for e in eds)))


def cmd_selftest(_):
    # joaat("dominator") is the model hash of the game, published and re-measured against the dump.
    assert joaat("dominator") == 0x04CE68AC, hex(joaat("dominator"))
    assert joaat("Dominator") == joaat("dominator")
    assert joaat("a\\b") == joaat("a/b")
    assert joaat("cheetah2") == 0x0D4E5F4D and joaat("eboost") == 0x015E402D
    assert make_label("Del Perro") == "delperro" and make_label("Mer-Can") == "mercan"
    assert prog_text("Albany", "'50 Hermes") == "'50 Albany Hermes"
    assert prog_text("Nagasaki", "Carbon RS") == "Nagasaki Carbon RS"
    assert clean_model("Camaro (6th gen)") == "Camaro"
    assert clean_model("1994-96 Impala SS") == "Impala SS" and clean_model("1967 Mustang (x)") == "Mustang"
    assert clean_model("300 (2nd gen, LD)") == "300" and clean_model("(L460)") == ""
    assert c_string("Huracán") == '"Hurac\\xc3""\\xa1""n"'
    print("selftest ok")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)
    h = sub.add_parser("hashes")
    h.add_argument("--dump", help="path to en-US.tsv of psviethoa/gta6-text-lang")
    h.set_defaults(fn=cmd_hashes)
    g = sub.add_parser("gen")
    g.add_argument("--level", choices=list(LEVELS), default="medium")
    g.add_argument("--mismatch", choices=["keep", "prefix", "skip"], default="skip")
    g.add_argument("--common-words", choices=["keep", "skip"], default="skip")
    g.add_argument("--console", action="append",
                   help="a table per use: 'none' for the English list as it is, or "
                        "[Name=]path/console-names.tsv for one fitted to that console. "
                        "Default: none, and build/console-names.tsv if it is there")
    g.set_defaults(fn=cmd_gen)
    sub.add_parser("selftest").set_defaults(fn=cmd_selftest)
    args = p.parse_args()
    args.fn(args)


if __name__ == "__main__":
    main()
