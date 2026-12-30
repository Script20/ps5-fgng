/* xom.c - hidden-code (NPT-XO) support for firmware 14.xx retail games. SPDX-License-Identifier: GPL-3.0-or-later */
#include "xom.h"

#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <sys/user.h>
#include <unistd.h>

#include <ps5/kernel.h>
#include <ps5/mdbg.h>

extern const intptr_t KERNEL_ADDRESS_DMAP_BASE;

/* system call numbers (FreeBSD / PS5) */
#define XSYS_close 6
#define XSYS_getpid 20
#define XSYS_munmap 73
#define XSYS_mprotect 74
#define XSYS_mlock 203
#define XSYS_mmap 477

/* kstuff remote system call (kekcall): 0x500000027 calls syscall nr in process pid; 0xffffffff00000027 checks it */
#define XOM_CALL_IN 0x500000027ull
#define XOM_KEKCALL_CHECK 0xffffffff00000027ull

#define X_BIT_PRESENT 1ull
#define X_BIT_WRITE 2ull
#define X_BIT_USER 4ull
#define X_BIT_LARGE 0x80ull
#define X_BIT_BIT58 (1ull << 58)
#define X_BIT_NX (1ull << 63)
#define X_PLACE 0x000ffffffffff000ull
#define X_PHYS_MAX (1ull << 40)

struct answer {
    uint64_t value;
    int error;
};

static struct answer raw_syscall3(uint64_t nr, uint64_t a, uint64_t b, uint64_t c)
{
    register uint64_t r10 __asm__("r10") = 0;
    register uint64_t r8 __asm__("r8") = 0;
    register uint64_t r9 __asm__("r9") = 0;
    uint64_t v = 0;
    bool failed = false;
    __asm__ volatile("syscall"
                     : "=a"(v), "=@ccc"(failed), "+r"(r10), "+r"(r8), "+r"(r9)
                     : "a"(nr), "D"(a), "S"(b), "d"(c)
                     : "rcx", "r11", "memory");
    struct answer r = { .value = v, .error = failed ? (int)v : 0 };
    return r;
}

static struct answer call_in(pid_t pid, uint64_t nr, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3,
                             uint64_t a4, uint64_t a5)
{
    uint64_t a[6] = { a0, a1, a2, a3, a4, a5 };
    return raw_syscall3(XOM_CALL_IN, (uint32_t)pid, nr, (uint64_t)(uintptr_t)a);
}

static int call_ok(const struct answer *a) { return a->error == 0 && (int64_t)a->value == 0; }

static char last_why[160] = "";
const char *ng_xom_last_why(void) { return last_why[0] ? last_why : "no reason recorded"; }
static void set_why(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void set_why(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(last_why, sizeof last_why, fmt, ap);
    va_end(ap);
}

/* --- hidden code detection --- */
static struct {
    int set;
    pid_t pid;
    uint64_t base;
    int hidden;
} H;

int ng_xom_hidden(pid_t pid, uint64_t base)
{
    if (pid <= 0 || !base)
        return 0;
    if (H.set && H.pid == pid && H.base == base)
        return H.hidden;
    uint8_t a[0x100], b[0x100];
    memset(a, 0xcc, sizeof a);
    memset(b, 0x33, sizeof b);
    const int r1 = mdbg_copyout(pid, (intptr_t)base, a, sizeof a);
    const int r2 = mdbg_copyout(pid, (intptr_t)base, b, sizeof b);
    int all_zero = 1;
    for (size_t i = 0; i < sizeof a; i++)
        if (a[i]) {
            all_zero = 0;
            break;
        }
    const int hidden = r1 == 0 && r2 == 0 && (memcmp(a, b, sizeof a) != 0 || all_zero);
    H.set = 1, H.pid = pid, H.base = base, H.hidden = hidden;
    return hidden;
}

int ng_xom_is_hidden(pid_t pid) { return H.set && H.pid == pid && H.hidden; }

void ng_xom_note_hidden(pid_t pid, uint64_t base)
{
    if (pid > 0 && !(H.set && H.pid == pid && H.hidden))
        H.set = 1, H.pid = pid, H.base = base, H.hidden = 1;
}

int ng_xom_remote_ok(void)
{
    static int checked, ok;
    if (!checked) {
        const struct answer r = raw_syscall3(XOM_KEKCALL_CHECK, 0, 0, 0);
        ok = r.error == 0 && r.value == 0;
        checked = 1;
    }
    return ok;
}

/* --- VMMAP --- */
int ng_xom_exec_end(pid_t pid, uint64_t base, uint64_t *size)
{
    if (pid <= 0 || !base || !size)
        return 0;
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_VMMAP, (int)pid };
    size_t need = 0;
    if (sysctl(mib, 4, NULL, &need, NULL, 0) != 0 || !need)
        return 0;
    need += need / 4;
    uint8_t *buf = malloc(need);
    if (!buf)
        return 0;
    size_t len = need;
    if (sysctl(mib, 4, buf, &len, NULL, 0) != 0) {
        free(buf);
        return 0;
    }
    int found = 0;
    for (size_t o = 0; o + offsetof(struct kinfo_vmentry, kve_protection) + 4 <= len;) {
        const struct kinfo_vmentry *e = (const struct kinfo_vmentry *)(buf + o);
        if (e->kve_structsize < (int)(offsetof(struct kinfo_vmentry, kve_protection) + 4))
            break;
        if (e->kve_start == base && (e->kve_protection & PROT_EXEC) && e->kve_end > e->kve_start) {
            *size = e->kve_end - base;
            found = 1;
            break;
        }
        o += (size_t)e->kve_structsize;
    }
    free(buf);
    return found;
}

/* Protection of the VMA holding `at` from KERN_PROC_VMMAP, -1 when not found. kernel_mprotect (SDK 0.50) only changes
 * the map entry's protection, not the PTEs: an execute fault on the page then faults in the executable PTE through the
 * map entry (the same way the core's region, mapped read-write and then kernel_mprotect'ed, runs). */
static int xom_vma_prot(pid_t pid, uint64_t at)
{
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_VMMAP, (int)pid };
    size_t need = 0;
    if (sysctl(mib, 4, NULL, &need, NULL, 0) != 0 || !need)
        return -1;
    need += need / 4;
    uint8_t *buf = malloc(need);
    if (!buf)
        return -1;
    size_t len = need;
    int prot = -1;
    if (sysctl(mib, 4, buf, &len, NULL, 0) == 0)
        for (size_t o = 0; o + offsetof(struct kinfo_vmentry, kve_protection) + 4 <= len;) {
            const struct kinfo_vmentry *e = (const struct kinfo_vmentry *)(buf + o);
            if (e->kve_structsize < (int)(offsetof(struct kinfo_vmentry, kve_protection) + 4))
                break;
            if (at >= e->kve_start && at < e->kve_end) {
                prot = e->kve_protection;
                break;
            }
            o += (size_t)e->kve_structsize;
        }
    free(buf);
    return prot;
}

/* --- page tables and physical writes --- */
struct xp {
    uint64_t in_all, in_any;
    uint64_t physical, rest;
    int ok;
};

static int tables_of(pid_t pid, uint64_t *cr3, uint64_t *dmap)
{
    const uint64_t proc = (uint64_t)kernel_get_proc(pid);
    uint64_t vm = 0, pml4 = 0;
    if (!proc || kernel_copyout((intptr_t)(proc + KERNEL_OFFSET_PROC_P_VMSPACE), &vm, 8) != 0 || !vm)
        return -1;
    if (kernel_copyout((intptr_t)(vm + KERNEL_OFFSET_VMSPACE_VM_PMAP + 0x20), &pml4, 8) != 0 || !pml4)
        return -2;
    if (kernel_copyout((intptr_t)(vm + KERNEL_OFFSET_VMSPACE_VM_PMAP + 0x28), cr3, 8) != 0 || !*cr3)
        return -3;
    *dmap = pml4 - *cr3;
    if (*dmap != (uint64_t)KERNEL_ADDRESS_DMAP_BASE)
        return -4;
    return 0;
}

/* Walks page tables whose top table is at physical `table`. For a process table (proc=1) each table page is first
 * checked in the kernel's own table (`kpml4`, read through the direct map) and refused when execute-only. */
static int find_page(uint64_t dmap, uint64_t table, uint64_t va, int proc, uint64_t kpml4, struct xp *out)
{
    out->in_all = ~0ull, out->in_any = 0, out->physical = 0, out->rest = 0, out->ok = 0;
    for (int bit = 39; bit >= 12; bit -= 9) {
        const uint64_t idx = (va >> bit) & 511;
        const uint64_t ephys = (table & X_PLACE) + idx * 8;
        if (proc) {
            struct xp kp;
            if (!find_page(dmap, kpml4, dmap + ephys, 0, 0, &kp))
                return 0;
            if (kp.physical != ephys || kp.rest < 8 || (kp.in_any & X_BIT_BIT58))
                return 0;
        }
        uint64_t e = 0;
        if (kernel_copyout((intptr_t)(dmap + ephys), &e, 8) != 0)
            return 0;
        out->in_all &= e;
        out->in_any |= e;
        if (!(e & X_BIT_PRESENT))
            return 0;
        if (bit == 12 || (bit < 39 && (e & X_BIT_LARGE))) {
            const uint64_t sz = 1ull << bit;
            out->physical = (e & X_PLACE & ~(sz - 1)) | (va & (sz - 1));
            out->rest = sz - (va & (sz - 1));
            out->ok = 1;
            return 1;
        }
        table = e;
    }
    return 0;
}

static int page_runnable(const struct xp *p)
{
    return (p->in_any & X_BIT_NX) == 0 || (p->in_any & X_BIT_BIT58) != 0;
}

static int page_data_any(const struct xp *p)
{
    return (p->in_all & (X_BIT_PRESENT | X_BIT_USER)) == (X_BIT_PRESENT | X_BIT_USER) && (p->in_any & X_BIT_NX) != 0 &&
           (p->in_any & X_BIT_BIT58) == 0;
}

static int page_data_rw(const struct xp *p)
{
    return (p->in_all & (X_BIT_PRESENT | X_BIT_WRITE | X_BIT_USER)) ==
               (X_BIT_PRESENT | X_BIT_WRITE | X_BIT_USER) &&
           (p->in_any & X_BIT_NX) != 0 && (p->in_any & X_BIT_BIT58) == 0;
}

/* gives a page protected PROT_READ after a failed/successful write opened it */
static void xom_restore_read(pid_t pid, uint64_t p16)
{
    (void)call_in(pid, XSYS_mprotect, p16, 0x4000, PROT_READ, 0, 0, 0);
}

static int xom_write_piece(pid_t pid, uint64_t cr3, uint64_t dmap, uint64_t kcr3, uint64_t at, const uint8_t *src,
                           size_t k)
{
    struct xp pg;
    if (tables_of(pid, &cr3, &dmap) != 0)
        return set_why("the game's page tables are not where expected"), -1;
    if (!find_page(dmap, cr3, at, 1, kcr3, &pg) || !pg.ok) {
        set_why("page table walk failed at %#llx", (unsigned long long)at);
        return -1;
    }
    if (!page_data_any(&pg) || page_runnable(&pg)) {
        set_why("refused %#llx: the page is executable/XO or not user data", (unsigned long long)at);
        return -1;
    }
    const int opened = !page_data_rw(&pg);
    const uint64_t p16 = at & ~0x3fffULL;
    if (opened) {
        const struct answer p = call_in(pid, XSYS_mprotect, p16, 0x4000, PROT_READ | PROT_WRITE, 0, 0, 0);
        if (!call_ok(&p)) {
            set_why("callIn mprotect RW at %#llx failed (error %d value %lld)", (unsigned long long)p16, p.error,
                    (long long)p.value);
            return -1;
        }
    }
    const struct answer ml = call_in(pid, XSYS_mlock, p16, 0x4000, 0, 0, 0, 0);
    if (!call_ok(&ml)) {
        if (opened)
            xom_restore_read(pid, p16);
        set_why("callIn mlock at %#llx failed (error %d value %lld)", (unsigned long long)p16, ml.error,
                (long long)ml.value);
        return -1;
    }
    if (!find_page(dmap, cr3, at, 1, kcr3, &pg) || !page_data_rw(&pg)) {
        if (opened)
            xom_restore_read(pid, p16);
        set_why("page %#llx is not writable data after the lock", (unsigned long long)at);
        return -1;
    }
    if (pg.rest < k) {
        if (opened)
            xom_restore_read(pid, p16);
        set_why("write crosses a page at %#llx", (unsigned long long)at);
        return -1;
    }
    const uint64_t phys = pg.physical;
    struct xp kp;
    if (!find_page(dmap, kcr3, dmap + phys, 0, 0, &kp) || kp.physical != phys || kp.rest < k ||
        (kp.in_all & X_BIT_WRITE) == 0 || (kp.in_any & X_BIT_BIT58) != 0) {
        if (opened)
            xom_restore_read(pid, p16);
        set_why("the kernel's map of physical %#llx is not writable data", (unsigned long long)phys);
        return -1;
    }
    if (kernel_copyin(src, (intptr_t)(dmap + phys), k) != 0) {
        if (opened)
            xom_restore_read(pid, p16);
        set_why("kernel_copyin to %#llx failed", (unsigned long long)(dmap + phys));
        return -1;
    }
    uint8_t back[0x1000];
    if (kernel_copyout((intptr_t)(dmap + phys), back, k) != 0 || memcmp(back, src, k) != 0) {
        if (opened)
            xom_restore_read(pid, p16);
        set_why("readback of %#llx differs", (unsigned long long)at);
        return -1;
    }
    if (opened) {
        const struct answer p = call_in(pid, XSYS_mprotect, p16, 0x4000, PROT_READ, 0, 0, 0);
        if (!call_ok(&p))
            set_why("written, but restoring PROT_READ at %#llx failed", (unsigned long long)p16);
    }
    return 0;
}

int ng_xom_write(pid_t pid, uint64_t at, const void *buf, size_t n)
{
    if (pid <= 0 || !buf || !n) {
        set_why("empty write");
        return -1;
    }
    uint64_t cr3 = 0, dmap = 0, kcr3 = 0, kdmap = 0;
    if (tables_of(pid, &cr3, &dmap) != 0)
        return set_why("the game's page tables were not found"), -1;
    if (tables_of(getpid(), &kcr3, &kdmap) != 0 || kdmap != dmap)
        return set_why("the loader's page tables were not found"), -1;
    const uint8_t *p = buf;
    while (n) {
        size_t k = 0x1000 - (size_t)(at & 0xfff);
        if (k > n)
            k = n;
        if (xom_write_piece(pid, cr3, dmap, kcr3, at, p, k) != 0)
            return -1;
        at += k, p += k, n -= k;
    }
    return 0;
}

/* --- the game's anonymous code page --- */
static struct {
    int active, sealed;
    pid_t pid;
    uint64_t base, game;
} X;

int ng_xom_active(void) { return X.active && X.game != 0; }
pid_t ng_xom_pid(void) { return X.active ? X.pid : 0; }
uint64_t ng_xom_game(void) { return X.active ? X.game : 0; }
int ng_xom_sealed(void) { return X.active && X.sealed; }

int ng_xom_region_contains(uint64_t at, size_t n)
{
    if (!X.active || !X.game || at + n < at)
        return 0;
    return at >= X.game && at + n <= X.game + NG_XOM_BYTES;
}

void ng_xom_close(void)
{
    if (X.active && X.game && !X.sealed)
        (void)call_in(X.pid, XSYS_munmap, X.game, NG_XOM_BYTES, 0, 0, 0, 0);
    memset(&X, 0, sizeof X);
}

void ng_xom_close_if_other(pid_t pid)
{
    if (X.active && X.pid != pid)
        ng_xom_close();
}

int ng_xom_open(pid_t pid, uint64_t base)
{
    if (X.active && X.pid == pid && X.game)
        return 1;
    if (X.active)
        ng_xom_close();
    memset(last_why, 0, sizeof last_why);
    if (pid <= 0 || !base) {
        set_why("no game base");
        return 0;
    }
    if (!ng_xom_remote_ok()) {
        set_why("kstuff's remote system call is not available on this console");
        return 0;
    }
    const struct answer m = call_in(pid, XSYS_mmap, 0, NG_XOM_BYTES, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON,
                                    (uint64_t)-1, 0);
    if (m.error || (int64_t)m.value <= 0) {
        set_why("callIn mmap in the game failed (error %d, value %#llx)", m.error, (unsigned long long)m.value);
        return 0;
    }
    const uint64_t addr = m.value;
    if (addr < 0x10000 || addr >= 0x0000800000000000ull || (addr & 0x3fff)) {
        set_why("callIn mmap returned %#llx, not an aligned user address", (unsigned long long)addr);
        return 0;
    }
    X.active = 1, X.sealed = 0, X.pid = pid, X.base = base, X.game = addr;
    return 1;
}

int ng_xom_put(uint64_t off, const void *buf, size_t n)
{
    if (!X.active || X.sealed) {
        set_why(X.sealed ? "the code page is already executable" : "no code page");
        return -1;
    }
    if (off > NG_XOM_BYTES || n > NG_XOM_BYTES - off) {
        set_why("stub does not fit the code page");
        return -1;
    }
    return ng_xom_write(X.pid, X.game + off, buf, n);
}

int ng_xom_seal(void)
{
    if (!X.active)
        return set_why("no code page"), -1;
    if (X.sealed)
        return 0;
    memset(last_why, 0, sizeof last_why);
    const struct answer p = call_in(X.pid, XSYS_mprotect, X.game, NG_XOM_BYTES, PROT_READ, 0, 0, 0);
    if (!call_ok(&p))
        return set_why("callIn mprotect PROT_READ failed (error %d, value %lld)", p.error, (long long)p.value), -1;
    if (kernel_mprotect(X.pid, (intptr_t)X.game, NG_XOM_BYTES, PROT_READ | PROT_EXEC) != 0)
        return set_why("kernel_mprotect PROT_READ|PROT_EXEC failed"), -1;
    /* kernel_mprotect changes the map entry's protection, not the page's NX bit (PTE): the map entry is what makes
     * the execute fault of the first call resolve to an executable page. Check the map entry says read+exec. */
    const int prot = xom_vma_prot(X.pid, X.game);
    if (prot < 0 || (prot & (PROT_READ | PROT_EXEC)) != (PROT_READ | PROT_EXEC))
        return set_why("the code page's map entry is not read+exec after mprotect (protection %d, %#x)", prot, prot), -1;
    X.sealed = 1;
    return 0;
}
