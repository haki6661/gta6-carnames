/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The addresses of GTA 6 01.002.001 this project uses. No SDK header, no code: the payloads
 * get it through common.h, the host test (tests/) directly.
 */
#ifndef ADDRESSES_H
#define ADDRESSES_H

#define TITLE_ID "PPSA38500"
#define COMM     "eboot.bin"
#define OUT_DIR  "/data/gta6-carnames"

/* All addresses absolute. GTA 6 01.002.001 loads at a fixed 0x400000; that is checked. */
#define IMG_BASE 0x00400000ULL

/* ---- The text system, read from the disassembly of eboot.bin 01.002.001 (docs/name-source.md).
 * Nothing of this was measured on a console yet; the probe checks every one of them. ---- */

/* entry *text_find(u32 slot[2], u32 hash, bool flag, void *opt): walks the loaded text tables,
 * returns the entry object of the first table that has the hash. 144 call sites. */
#define TEXT_FIND        (IMG_BASE + 0x1F6B340ULL)
/* entry *table_find(u32 table_handle, u32 hash): one table. Called from TEXT_FIND only. */
#define TABLE_FIND       (IMG_BASE + 0x8BE9B30ULL)
#define TABLE_FIND_CALL1 (IMG_BASE + 0x1F6B60FULL) /* the two calls of TABLE_FIND inside TEXT_FIND */
#define TABLE_FIND_CALL2 (IMG_BASE + 0x1F6B6B6ULL)
/* bool entry->get(this, u8 selector, out *o): fills o, the text pointer goes to o+0x18.
 * Slot +0x10 of the two entry classes. */
#define ENTRY_GET_PLAIN   (IMG_BASE + 0x8BCDBE0ULL)
#define ENTRY_GET_VARIANT (IMG_BASE + 0x8BCDC00ULL)
#define VT_PLAIN          (IMG_BASE + 0xA3B7D20ULL) /* vtable of the plain entry: {vt, char *text} */
#define VT_VARIANT        (IMG_BASE + 0xA3B7D80ULL) /* vtable of the entry with variants */
#define VT_SLOT_GET       0x10

/* The pool of loaded text tables, as TABLE_FIND reads it. */
#define POOL_STORAGE (IMG_BASE + 0xE76B238ULL) /* u64: base of the slots */
#define POOL_STRIDE  (IMG_BASE + 0xE76B240ULL) /* u32: bytes per slot; a slot starts with a pointer */
#define POOL_COUNT   (IMG_BASE + 0xE76B244ULL) /* u32: number of slots */
#define POOL_ALIVE   (IMG_BASE + 0xE76B258ULL) /* u64: bitmap, one bit per slot */

/* A table is an open-addressing map in groups of 16 ("swiss table"):
 *   slot -> object -> map { u32 groups (power of two); u32 ?; u64 group_base }
 *   group (0x110 bytes): 16 control bytes, then 16 x { u32 hash; u32 ?; u64 entry }
 *   control byte = hash & 0x7F when used, sign bit set when empty
 *   start group = (hash >> 7) & (groups - 1), then +1 until a group has an empty control byte */
#define GROUP_SIZE   0x110
#define GROUP_SLOTS  16
#define PLAIN_TEXT   0x08  /* plain entry: char *text */
#define VAR_COUNT    0x0C  /* variant entry: u32 count */
#define VAR_ARRAY    0x10  /* variant entry: pointer to count x 0x20 bytes, each starting with char *text */
#define VAR_SIZE     0x20

/* The two vehicle natives. Read: both look the model up and take the u32 at +0x120 of its
 * model info - a label hash, not a string. Kept here so the probe can fingerprint them. */
#define NATIVE_DISPLAY_NAME (IMG_BASE + 0x6DC1510ULL)
#define NATIVE_MAKE_NAME    (IMG_BASE + 0x6DC6680ULL)

/* Free memory this mod would use if it ever needs code in the game (shared map: src/caves.map
 * in ZiZc3/VI-Patch). The probe only looks whether it is zero and stays zero. */
#define GAP_TEXT     (IMG_BASE + 0x8F6B3B1ULL)
#define GAP_TEXT_LEN 0x34F                       /* up to 0x8F6B700, 847 bytes */
#define GAP_BSS      (IMG_BASE + 0xE7C56D0ULL)
#define GAP_BSS_LEN  0x930                       /* up to 0xE7C6000, 2352 bytes */
/* Every free piece of the bss tail that no mod in VI-Patch's caves.map and not the blinker
 * claims, biggest first: RVA and length. 3,916 bytes in thirteen pieces.
 * NOT among them: 0xE7C5518-0xE7C5600. No map lists it, but gta6-blinker keeps its state at
 * 0xE7C5520 and, when measuring, a table at 0xE7C5540 - it treats the whole gap as its own. */
#define BSS_GAPS { {0xE7C56D0, 2352}, {0xE7C6C10, 176}, {0xE7C6F88, 120}, {0xE7C70F0, 144}, \
                   {0xE7C7210, 176}, {0xE7C7450, 176}, {0xE7C7BE8, 280}, {0xE7C7D5C, 164}, \
                   {0xE7C7F30, 80},  {0xE7C7F90, 112}, {0xE7C71C0, 64}, {0xE7C7ED8, 40}, \
                   {0xE7C6F60, 32} }

/* Do not touch a freshly started GTA 6: in gta6-phone it died three times about 37 s after
 * start when memory was read too early. */
#define GRACE_S 120

#endif /* ADDRESSES_H */
