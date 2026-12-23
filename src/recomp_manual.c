/**
 * Manual function overrides and ICALL diagnostics
 *
 * This file provides:
 *   - recomp_lookup_manual()  : intercept specific Xbox VAs with hand-written code
 *   - recomp_icall_fail_log() : log when an indirect call target can't be resolved
 *   - ICALL trace ring buffer  : globals used by the RECOMP_ICALL macro
 *
 * The recomp pipeline generates an auto-dispatch table (recomp_lookup) that
 * resolves most function addresses. recomp_lookup_manual() is called FIRST,
 * giving you a chance to override any function with a custom implementation.
 *
 * Common reasons to add manual overrides:
 *   - Trace a function to understand call flow (wrap the generated version)
 *   - Fix a function the lifter translated incorrectly
 *   - Stub out a function that crashes (return early, set eax to a safe value)
 *   - Redirect a function to a native implementation (e.g., skip CRT init)
 *   - Intercept D3D/audio calls for custom rendering or sound
 */

#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>

/* ── ICALL trace ring buffer ───────────────────────────────── */

/*
 * These globals are written by the RECOMP_ICALL macro (defined in
 * recomp_types.h) every time an indirect call is dispatched. When a
 * crash occurs, the VEH handler or recomp_icall_fail_log() can dump
 * the last 16 call targets to help you trace what happened.
 *
 * The runtime owns them: xbox_kernel defines all three in
 * src/kernel/xbox_memory_layout.c, and recomp_types.h declares them extern.
 * Declare, do not define -- a definition here as well is a duplicate symbol,
 * and a project copied from this template failed to link on all three:
 *
 *   xbox_memory_layout.obj : error LNK2005: g_icall_count already defined
 *                            in recomp_manual.obj
 */
extern volatile uint32_t g_icall_trace[16];
extern volatile uint32_t g_icall_trace_idx;
extern volatile uint64_t g_icall_count;

typedef void (*recomp_func_t)(void);

/* ── Register state (defined in xbox_memory_layout.c) ──────── */

#include "gen/recomp_types.h"   /* thread-local register model (replaces a plain extern) */
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
extern ptrdiff_t g_xbox_mem_offset;


/* ── Manual function overrides ─────────────────────────────── */

/*
 * Return a function pointer to override the given Xbox VA, or NULL
 * to fall through to the auto-generated dispatch table.
 *
 * This is called on every indirect call (RECOMP_ICALL) and every
 * direct call through the dispatch table, so keep it fast. A chain
 * of if-statements on uint32_t compiles to a simple comparison
 * sequence; for large override tables, consider a sorted array
 * with binary search.
 *
 * Examples of common override patterns:
 *
 *   // Trace wrapper: log entry/exit around the generated function
 *   extern void sub_00012345(void);
 *   static void traced_sub_00012345(void) {
 *       fprintf(stderr, "[TRACE] sub_00012345 entered, eax=0x%08X\n", g_eax);
 *       sub_00012345();
 *       fprintf(stderr, "[TRACE] sub_00012345 returned, eax=0x%08X\n", g_eax);
 *   }
 *
 *   // Stub: skip a function entirely (return 0 in eax)
 *   static void stub_00067890(void) {
 *       g_eax = 0;
 *   }
 *
 *   // Fix: replace a broken lifted function with correct C
 *   static void fixed_sub_000ABCDE(void) {
 *       // Read arguments from stack/registers per calling convention
 *       uint32_t arg1 = g_ecx;
 *       uint32_t arg2 = MEM32(g_esp + 4);
 *       // ... correct implementation ...
 *       g_eax = result;
 *   }
 */
static void uc1_trace_reader(void);
recomp_func_t recomp_lookup_manual(uint32_t xbox_va)
{
    static int trace = -1;
    if (trace < 0) trace = getenv("UC1_TRACE_READER") != NULL;
    if (trace && xbox_va == 0x000269C0u) return uc1_trace_reader;
    /*
     * TODO: Add your overrides here. Examples:
     *
     * if (xbox_va == 0x00012345) return traced_sub_00012345;
     * if (xbox_va == 0x00067890) return stub_00067890;
     * if (xbox_va == 0x000ABCDE) return fixed_sub_000ABCDE;
     */

    (void)xbox_va;
    return (recomp_func_t)0;
}

/* ── ICALL failure logging ─────────────────────────────────── */

/*
 * Called when RECOMP_ICALL cannot resolve a target address.
 * This usually means one of:
 *   - A vtable dispatch to an address not in the dispatch table
 *   - A function pointer loaded from uninitialized or corrupt memory
 *   - A kernel thunk address that the bridge doesn't handle
 *
 * During early bring-up you will see many of these. Most are harmless
 * (the ICALL macro pops the dummy return address and continues).
 * Focus on the ones that cause crashes or incorrect behavior.
 */
void recomp_icall_fail_log(uint32_t va)
{
    fprintf(stderr, "[ICALL] Failed to resolve VA 0x%08X (total calls: %llu)\n",
            va, (unsigned long long)g_icall_count);

    /* Dump last 16 call targets from the ring buffer */
    fprintf(stderr, "  Recent ICALL targets:\n");
    for (int i = 0; i < 16; i++) {
        int idx = (g_icall_trace_idx - 16 + i) & 15;
        if (g_icall_trace[idx])
            fprintf(stderr, "    [%2d] 0x%08X\n", i, g_icall_trace[idx]);
    }
    fflush(stderr);
}

/* An indirect call whose target is not code: a null or wild function pointer.
 *
 * Skipping these is right -- calling a data address is worse -- but skipping
 * them *silently* is not. They almost always arrive inside a loop, so the
 * symptom is a hang with no output rather than a diagnosable null vtable call.
 *
 * Rate-limited per address: a spin can produce millions of these, and the
 * useful information is which addresses occur, not how often.
 */
void recomp_icall_not_code_log(uint32_t va)
{
    enum { SLOTS = 16 };
    static uint32_t seen[SLOTS];
    static uint64_t hits[SLOTS];
    static int count;
    int i;

    for (i = 0; i < count; i++)
        if (seen[i] == va)
            break;
    if (i == count) {
        if (count == SLOTS)
            return;
        seen[count] = va;
        hits[count] = 0;
        count++;
    }
    hits[i]++;
    /* Report at 1, 10, 100, 1000 ... rather than once. A single line says a
     * wild pointer was skipped; the progression says it is being skipped in a
     * loop, which is the difference between a curiosity and the reason the
     * title is hung. */
    {
        uint64_t n = hits[i];
        while (n >= 10 && n % 10 == 0)
            n /= 10;
        if (n != 1)
            return;
    }
    fprintf(stderr, "[NULLCALL] ret=%08X arg0=%08X eax=%08X ecx=%08X edx=%08X esi=%08X edi=%08X ebx=%08X"
                    " esp=%08X\n", (unsigned)MEM32(g_esp), (unsigned)MEM32(g_esp+4), (unsigned)g_eax,
            (unsigned)g_ecx, (unsigned)g_edx, (unsigned)g_esi, (unsigned)g_edi, (unsigned)g_ebx, (unsigned)g_esp);
    { uint32_t o = g_esi - 16; int q; if (o < 0x08000000u) { fprintf(stderr, "[NULLOBJ] esi-16:");
      for (q = 0; q < 80; q++) fprintf(stderr, "%s%02X", (q%16==0)?"\n  ":" ", (unsigned)MEM8(o+q));
      fprintf(stderr, "\n"); } }
    fprintf(stderr, "[ICALL] target 0x%08X is not code -- skipped %llu time(s) "
                    "(null or wild function pointer, at call #%llu)\n",
            va, (unsigned long long)hits[i],
            (unsigned long long)g_icall_count);
    fflush(stderr);
}

/* ── Untranslated instructions ───────────────────────────────────────────
 *
 * The lifter emits RECOMP_UNIMPL(text, va) at every instruction it has no
 * translation for, in place of the bare comment it used to leave. The
 * instruction is still a no-op; this only stops the omission being silent.
 * RECOMP_UNIMPL_TRAP=1 aborts at the first hit, at the guest address of the
 * cause rather than wherever the damage surfaces. */
#include <stdlib.h>

int xbox_gdlock_insn(const char *text, uint32_t va);   /* gd1 */
void recomp_unimpl(const char *text, uint32_t va)
{
    if (xbox_gdlock_insn(text, va)) return;   /* gd1: cli/sti */
    static int printed;
    const char *trap = getenv("RECOMP_UNIMPL_TRAP");
    int stop = trap && *trap && *trap != '0';

    if (printed < 50 || stop) {
        printed++;
        fprintf(stderr,
                "[UNIMPL] untranslated instruction REACHED: `%s` at 0x%08X"
                " (a no-op; set RECOMP_UNIMPL_TRAP=1 to stop here)\n",
                text, va);
        fflush(stderr);
    }
    if (stop) abort();
}

/* ── UC1 overrides ───────────────────────────────────────────────────────── */

#include <windows.h>

/* Every round of a spin-wait loop (lift.sh --spin-wait, UC1_SPIN). Nothing
 * game-specific yet: bring-up adds the D3D waits here as it meets them. */
static void uc1_spin_wait_hook(uint32_t va)
{
    (void)va;
    Sleep(0);
}

/* appMemcpy (0x000125C0, cdecl dst, src, count): an MMX block copy whose
 * head and tail jump into unrolled movsb/movsd runs at a computed address
 * (0x00012618 - n, 0x00012794 - n). The lifter turns those jumps into
 * indirect tail calls to addresses that are not functions, and the first
 * one (0x0001278F) ended in KeBugCheck at boot. A forward copy, as the
 * original does; overlap handled the way rep movs would. */
void sub_000125C0(void)
{
    uint32_t dst = MEM32(g_esp + 4), src = MEM32(g_esp + 8), n = MEM32(g_esp + 12);
    uint8_t *base = (uint8_t *)g_xbox_mem_offset;
    if (n) {
        if (dst > src && dst < src + n) {
            uint32_t i;                      /* forward, byte by byte, like rep movsb */
            for (i = 0; i < n; i++)
                base[dst + i] = base[src + i];
        } else {
            memmove(base + dst, base + src, n);
        }
    }
    g_eax = dst;
    g_esp += 4;
}

/* UC1_TRACE_READER=1: every file the engine opens through the Xbox file
 * manager's CreateFileReader (sub_000269C0, thiscall, wide name at esp+4),
 * with the code addresses on the guest stack (bring-up aid). */
extern void sub_000269C0(void);
static void uc1_trace_reader(void)
{
    uint8_t *m = (uint8_t *)g_xbox_mem_offset;
    uint32_t name = MEM32(g_esp + 4), i;
    char buf[260];
    int n = 0, shown = 0;
    while (n < 259 && name && *(uint16_t *)(m + name + 2 * n))
        { buf[n] = (char)*(uint16_t *)(m + name + 2 * n); n++; }
    buf[n] = 0;
    fprintf(stderr, "[READER] %s  chain:", buf);
    for (i = 0; i < 160 && shown < 14; i++) {
        uint32_t v = MEM32(g_esp + 4 * i);
        if (v >= 0x00011000u && v < 0x002C5AC0u) { fprintf(stderr, " %08X", v); shown++; }
    }
    {
        uint32_t fm = MEM32(0x00409760u), k;
        char a[128], b[128];
        for (k = 0; k < 127 && *(uint16_t *)(m + fm + 8 + 2 * k); k++) a[k] = (char)*(uint16_t *)(m + fm + 8 + 2 * k);
        a[k] = 0;
        for (k = 0; k < 127 && *(uint16_t *)(m + fm + 0x2008 + 2 * k); k++) b[k] = (char)*(uint16_t *)(m + fm + 0x2008 + 2 * k);
        b[k] = 0;
        fprintf(stderr, "  fm=%08X trigger='%s' lin='%s' linear=%u save=%u", fm, a, b, MEM32(0x00419948u), MEM32(0x0041994Cu));
    }
    fprintf(stderr, "\n");
    sub_000269C0();
}

/* UC1_D3D_PROBE=1: every 5 s, the D3D device's push-buffer and fence
 * fields, read from a host thread (bring-up aid). */
static DWORD WINAPI uc1_d3d_probe(LPVOID unused)
{
    uint8_t *m = (uint8_t *)g_xbox_mem_offset;
    (void)unused;
    for (;;) {
        uint32_t dev, getp;
        Sleep(5000);
        dev = *(uint32_t *)(m + 0x002DAE28u);
        if (!dev) { fprintf(stderr, "[D3DP] no device yet\n"); continue; }
        getp = *(uint32_t *)(m + dev + 0x34);
        fprintf(stderr, "[D3DP] dev=%08X +0=%08X +4=%08X +8=%08X +30=%08X +34=%08X *(+34)=%08X 21AC=%08X 21B0=%08X 21B4=%08X\n",
                dev, *(uint32_t *)(m + dev), *(uint32_t *)(m + dev + 4), *(uint32_t *)(m + dev + 8),
                *(uint32_t *)(m + dev + 0x30), getp, getp ? *(uint32_t *)(m + getp) : 0,
                *(uint32_t *)(m + dev + 0x21AC), *(uint32_t *)(m + dev + 0x21B0), *(uint32_t *)(m + dev + 0x21B4));
    }
    return 0;
}

/* Called from main.c just before the lifted entry point. */
void uc1_manual_init(void)
{
    extern void (*g_xbox_spin_wait_hook)(uint32_t va);
    g_xbox_spin_wait_hook = uc1_spin_wait_hook;
    {
        extern void uc1_dump_init(void);   /* uc1_dump.c */
        uc1_dump_init();
    }
    if (getenv("UC1_D3D_PROBE"))
        CreateThread(NULL, 0, uc1_d3d_probe, NULL, 0, NULL);
}
