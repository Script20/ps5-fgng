/* xom.h - the game's code hidden (firmware 14.xx retail: execute-only, NPT-XO).
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * On firmware 14.xx a retail game's code cannot be read or written: the debugger call says 0 and copies nothing, and
 * the direct map faults on it. What still works: the game's data pages (read by the debugger, written through the
 * page tables and the direct map), kstuff's remote system call (callIn, 0x500000027), and code run from memory made
 * executable inside the game (kernel_mprotect). So in this mode:
 *   - no read and no write touches an executable page (every write is checked against the page tables first);
 *   - the little stubs that used to live in the code padding live in 16 KiB of anonymous memory mapped in the game
 *     through callIn mmap, written while still data, then made read+executable;
 *   - read-only data pages (the import slots) are opened with callIn mprotect to read-write, locked (a private
 *     copy), written through the direct map, and protected again.
 * The game's code is hidden test: two debugger reads of the first bytes with different fills; unchanged or all zero
 * means hidden (OpenLeonidaMenu's lookAtCode).
 */
#ifndef NG_LOADER_XOM_H
#define NG_LOADER_XOM_H

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

/* the shared code page in the game: its size, and the offsets of the stubs in it */
#define NG_XOM_BYTES 0x4000u
#define NG_XOM_OFF_REG 0x0000u
#define NG_XOM_OFF_FLIP 0x0800u
#define NG_XOM_OFF_APPLY 0x1000u
#define NG_XOM_OFF_PAD 0x1800u
#define NG_XOM_OFF_ALLOC 0x2000u /* the wrapper for the game's big direct-memory allocation (hidden code mode) */

/* 1 when this game's code is hidden (two debugger reads with different fills stay different or are all zero).
 * Cached for the last (pid, base). Read only. */
int ng_xom_hidden(pid_t pid, uint64_t base);

/* 1 when the last ng_xom_hidden/ng_xom_note for this pid found the code hidden */
int ng_xom_is_hidden(pid_t pid);

/* note a game found hidden (version_of) so the access paths never take the raw way into it */
void ng_xom_note_hidden(pid_t pid, uint64_t base);

/* 1 when kstuff's remote system call check (0xffffffff00000027) answers 0 */
int ng_xom_remote_ok(void);

/* End of the executable mapping that starts at base (the code segment), 0 when the map cannot be read.
 * From KERN_PROC_VMMAP; the size tells the game version (the profiles' pad_hi). */
int ng_xom_exec_end(pid_t pid, uint64_t base, uint64_t *size);

/* Creates the 16 KiB anonymous mapping in the game (callIn mmap). 0 = failed, ng_xom_last_why() says why. */
int ng_xom_open(pid_t pid, uint64_t base);

/* Resets the state when a different game pid comes (or the loader is done with it). Never unmaps a sealed page
 * (a game's hook may point into it); an unsealed failed mapping is unmapped best-effort. */
void ng_xom_close_if_other(pid_t pid);
void ng_xom_close(void);

int ng_xom_active(void);
pid_t ng_xom_pid(void);
uint64_t ng_xom_game(void);
int ng_xom_sealed(void);
int ng_xom_region_contains(uint64_t at, size_t n);

/* Writes bytes into the game's code page while it is still data (before ng_xom_seal). The safe data writer. */
int ng_xom_put(uint64_t off, const void *buf, size_t n);

/* Makes the game's code page read+executable (callIn mprotect PROT_READ, then kernel_mprotect PROT_READ|PROT_EXEC)
 * and checks the map entry says read+exec. 0 = ok. */
int ng_xom_seal(void);

/* Writes data bytes into the game through its page tables and the direct map. Never touches an executable page
 * (refused before any access). Writable pages go straight in (after callIn mlock, a private copy for the game);
 * read-only data pages are opened with callIn mprotect PROT_READ|PROT_WRITE, locked, written, and protected
 * PROT_READ again. 0 = all written and read back; -1 = refused/failed, ng_xom_last_why() says why. */
int ng_xom_write(pid_t pid, uint64_t at, const void *buf, size_t n);

const char *ng_xom_last_why(void);

#endif
