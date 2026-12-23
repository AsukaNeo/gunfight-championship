/*
 * The asset dump's capture side: a snapshot of the guest's memory, taken
 * while no game code runs, for tools/uc1dump to walk.
 *
 * F8 in the game window, or UC1_DUMP_AFTER=<seconds>[,<seconds>...] after
 * start, writes
 * dump\<yyyymmdd-hhmmss>\ in the working folder (UC1_DUMP_DIR names
 * another parent):
 *   memory.bin   every committed, readable guest page, back to back
 *   regions.txt  "<guest va> <bytes> <offset in memory.bin>" per range
 *
 * The host thread joins the guest CPU first (xbox_GuestCpuJoin), so the
 * game's threads are parked between instructions it would run anyway: the
 * object table, the names and every object are as the engine left them.
 * Interrupt work on the timer thread can still touch sound and GPU state,
 * which the dump does not read.
 *
 * Everything written is from the player's own copy of the game: the dump
 * folder is never committed or shipped.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

extern ptrdiff_t g_xbox_mem_offset;
extern void xbox_GuestCpuJoin(void);
extern void xbox_GuestCpuPart(void);
extern int xbox_GuestCpuOn(void);
extern int xbox_FramebufferKeyPresses(int vk);

static int uc1_snapshot(void)
{
    char parent[MAX_PATH], dir[MAX_PATH], path[MAX_PATH];
    const char *p = getenv("UC1_DUMP_DIR");
    SYSTEMTIME st;
    FILE *mem, *idx;
    uint8_t *base = (uint8_t *)g_xbox_mem_offset;
    uint64_t va = 0x10000, off = 0, total = 0;
    int regions = 0;
    DWORD t0;

    snprintf(parent, sizeof parent, "%s", p && *p ? p : "dump");
    CreateDirectoryA(parent, NULL);
    GetLocalTime(&st);
    snprintf(dir, sizeof dir, "%s\\%04u%02u%02u-%02u%02u%02u", parent, st.wYear, st.wMonth,
             st.wDay, st.wHour, st.wMinute, st.wSecond);
    CreateDirectoryA(dir, NULL);
    snprintf(path, sizeof path, "%s\\memory.bin", dir);
    mem = fopen(path, "wb");
    snprintf(path, sizeof path, "%s\\regions.txt", dir);
    idx = fopen(path, "w");
    if (!mem || !idx) {
        fprintf(stderr, "[DUMP] cannot write to %s\n", dir);
        if (mem) fclose(mem);
        if (idx) fclose(idx);
        return 0;
    }

    t0 = GetTickCount();
    if (xbox_GuestCpuOn())
        xbox_GuestCpuJoin();
    while (va < 0x100000000ull) {
        MEMORY_BASIC_INFORMATION mbi;
        uint8_t *host = base + va;
        uint64_t end;
        if (!VirtualQuery(host, &mbi, sizeof mbi))
            break;
        end = (uint64_t)((uint8_t *)mbi.BaseAddress + mbi.RegionSize - base);
        if (end <= va)
            break;
        if (mbi.State == MEM_COMMIT
                && !(mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD))
                && (mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY
                                   | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE))) {
            uint64_t n = (end > 0x100000000ull ? 0x100000000ull : end) - va;
            /* NV2A, APU and other device apertures are trapped or zero:
             * nothing of the engine's lives there. */
            /* Main RAM, the extended VMA (0x74000000..) and the contiguous
             * window (0x80000000, 64 MB). The toolkit's RAM mirror views
             * (0x04000000..0x74000000, 0x88000000) and the tiled alias
             * (0xF0000000) repeat those bytes; the device apertures above
             * are trapped or zero. */
            if (va < 0x04000000ull || (va >= 0x74000000ull && va < 0x84000000ull)) {
                fwrite(host, 1, (size_t)n, mem);
                fprintf(idx, "%08llX %llX %llX\n", (unsigned long long)va,
                        (unsigned long long)n, (unsigned long long)off);
                off += n;
                total += n;
                regions++;
            }
        }
        va = end;
    }
    if (xbox_GuestCpuOn())
        xbox_GuestCpuPart();
    fclose(mem);
    fclose(idx);
    fprintf(stderr, "[DUMP] %s: %d ranges, %llu MB in %lu ms\n", dir, regions,
            (unsigned long long)(total >> 20), (unsigned long)(GetTickCount() - t0));
    return 1;
}

/* UC1_DUMP_AFTER: seconds after start, or several separated by commas
 * ("40,60,90"): one snapshot each. UC1_DUMP_EXIT quits after the last. */
static DWORD WINAPI uc1_dump_thread(LPVOID unused)
{
    const char *after = getenv("UC1_DUMP_AFTER");
    DWORD start = GetTickCount(), due[16];
    int n = 0, next = 0;
    (void)unused;
    while (after && *after && n < 16) {
        char *end;
        double secs = strtod(after, &end);
        if (end == after)
            break;
        due[n++] = (DWORD)(secs * 1000.0);
        after = *end == ',' ? end + 1 : end;
    }
    for (;;) {
        Sleep(100);
        if (xbox_FramebufferKeyPresses(VK_F8) > 0)
            uc1_snapshot();
        if (next < n && GetTickCount() - start >= due[next]) {
            next++;
            uc1_snapshot();
            if (next == n && getenv("UC1_DUMP_EXIT")) {
                fprintf(stderr, "[DUMP] done; exiting (UC1_DUMP_EXIT)\n");
                fflush(stderr);
                TerminateProcess(GetCurrentProcess(), 0);
            }
        }
    }
    return 0;
}

void uc1_dump_init(void)
{
    CreateThread(NULL, 0, uc1_dump_thread, NULL, 0, NULL);
}
