/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Runs payload/probe.c on the PC against a fake game: a few regions of memory laid out the way
 * the disassembly says GTA 6 lays out its text tables. It proves that the probe's reading of
 * that layout is consistent with itself and that its report says the right things - it proves
 * nothing about the real game. Build and run: tests/run.sh
 *
 * The fake game has two tables. Table A holds every hash of names.h with the expected text,
 * except a few that are deliberately wrong (see below). Table B holds one of them a second
 * time and one hash that is not in names.h but reads like one of our names.
 */
#include "fake.h"
#define WATCH_S 6
#define main probe_main
#include "../payload/probe.c"
#undef main

int main(void)
{
    fake_game();
    const uint64_t base_a = g_base_a, base_b = g_base_b;

    /* Table A: all names. Row 0 is left out, row 1 has another text, row 2 has variants. */
    for (size_t n = 0; n < NAMES_COUNT; ++n) {
        if (n == 0) continue;
        if (n == 1) insert(base_a, 256, NAMES[n].hash, plain_entry("Something else"));
        else if (n == 2) insert(base_a, 256, NAMES[n].hash, variant_entry(NAMES[n].was));
        else insert(base_a, 256, NAMES[n].hash, plain_entry(NAMES[n].was));
    }
    /* Table B: row 3 a second time, and a hash nobody knows with the text of row 3. */
    insert(base_b, 4, NAMES[3].hash, plain_entry(NAMES[3].was));
    uint32_t stranger = 0x12345678;
    for (size_t n = 0; n < NAMES_COUNT; ++n) if (NAMES[n].hash == stranger) ++stranger;
    insert(base_b, 4, stranger, plain_entry(NAMES[3].was));

    /* Row 4's text is shared: a stranger in table A points to the very same bytes, and
     * another one into the middle of row 5's text. */
    {
        struct table ta; struct entry en; uint64_t e2[2];
        pool_read(0); table_head(0, 2, &ta);
        entry_read(0, live_find(0, &ta, NAMES[4].hash), &en);
        e2[0] = VT_PLAIN; e2[1] = en.text;
        insert(base_a, 256, stranger + 1, heap(e2, sizeof(e2)));
        entry_read(0, live_find(0, &ta, NAMES[5].hash), &en);
        e2[1] = en.text + 1;
        insert(base_a, 256, stranger + 2, heap(e2, sizeof(e2)));
    }
    const int rc = probe_main();
    printf("\n---- checks ----\n");
    char want[256];
    expect("GET_DISPLAY_NAME_FROM_VEHICLE_MODEL");
    expect("vtable plain    +0x10");
    expect("calls table_find; rel32 at an address divisible by 4: yes");
    expect("calls table_find; rel32 at an address divisible by 4: no");
    snprintf(want, sizeof(want), "2 tables loaded, %zu entries in total, 0 slots", NAMES_COUNT - 1 + 4);
    expect(want);
    snprintf(want, sizeof(want), "%zu of %zu hashes found, 1 in no loaded table, 1 in more than one table",
             NAMES_COUNT - 1, NAMES_COUNT);
    expect(want);
    snprintf(want, sizeof(want), "texts: %zu as expected, 1 different; entries with variants: 1, of unknown class: 0",
             NAMES_COUNT - 1);
    expect(want);
    snprintf(want, sizeof(want), "%08x in slot 5 also reads \"%s\" and is not in names.h", stranger, NAMES[3].was);
    expect(want);
    expect("points to the same text");
    expect("points into it");
    expect("1 are shared with another entry, 1 have another entry pointing into them");
    expect("0 changes of tables/entries/texts, 0 changes in the gaps; gaps at the start: text 0, bss 0");
    printf("\nprobe returned %d, %d checks failed\n", rc, g_failed);
    return rc != 0 || g_failed != 0;
}
