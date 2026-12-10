// Plafond d'images par seconde et économie d'énergie automatique (power_ios.h).
#include <TargetConditionals.h>
#if TARGET_OS_IPHONE
#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#include <mach/mach.h>
#include <mach/vm_statistics.h>
#include <os/proc.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "env_ios.h"
#include "power_ios.h"

extern uint32_t rt_vm_mapped_bytes(void);
extern uint64_t rt_gl_mirror_bytes(void);   // runtime/gl.c : miroirs invités des tampons mappés

enum { POWER_SAVE_FPS = 30 };
static _Atomic int cap;   // 0 : pas encore calculé
static int metal_renderer;

static int requested(void) { return rt_ios_env_int("P2_IOS_MAX_FPS", 60, 1); }
// Raison de brider la cadence, ou NULL.
static const char *power_reason(void) {
    if (!rt_ios_env_flag("P2_IOS_POWER_SAVE", 1)) return NULL;
    NSProcessInfo *info = NSProcessInfo.processInfo;
    if (info.lowPowerModeEnabled) return "mode économie d'énergie";
    if (info.thermalState == NSProcessInfoThermalStateCritical) return "état thermique critique";
    if (info.thermalState == NSProcessInfoThermalStateSerious) return "état thermique sérieux";
    return NULL;
}
static int update(int launch) {
    int wanted = requested(), value = wanted;
    const char *why = power_reason();
    if (why && value > POWER_SAVE_FPS) value = POWER_SAVE_FPS;
    int old = atomic_exchange(&cap, value);
    if (old == value) return value;
    if (launch && value == wanted) return value;
    if (value < wanted)
        fprintf(stderr, "[ios] économie d'énergie (%s) : %d i/s au lieu de %d%s\n", why, value, wanted,
                launch || !metal_renderer ? "" : " au prochain lancement (Metal : plafond fixé au démarrage)");
    else
        fprintf(stderr, "[ios] économie d'énergie terminée : %d i/s%s\n", value,
                metal_renderer ? " au prochain lancement (Metal)" : "");
    return value;
}

int rt_ios_max_fps(void) {
    int value = atomic_load(&cap);
    return value ? value : update(1);
}

static _Atomic int mem_high;

int rt_ios_memory_high(void) {
    return atomic_load_explicit(&mem_high, memory_order_relaxed);
}

static const char *vm_tag_name(unsigned tag) {
    switch (tag) {
    case 0: return "untagged";
    case 240: return "guest_vm";
#ifdef VM_MEMORY_MALLOC
    case VM_MEMORY_MALLOC: return "malloc";
#endif
#ifdef VM_MEMORY_MALLOC_SMALL
    case VM_MEMORY_MALLOC_SMALL: return "malloc_small";
#endif
#ifdef VM_MEMORY_MALLOC_LARGE
    case VM_MEMORY_MALLOC_LARGE: return "malloc_large";
#endif
#ifdef VM_MEMORY_MALLOC_HUGE
    case VM_MEMORY_MALLOC_HUGE: return "malloc_huge";
#endif
#ifdef VM_MEMORY_MALLOC_TINY
    case VM_MEMORY_MALLOC_TINY: return "malloc_tiny";
#endif
#ifdef VM_MEMORY_MALLOC_LARGE_REUSABLE
    case VM_MEMORY_MALLOC_LARGE_REUSABLE: return "malloc_reusable";
#endif
#ifdef VM_MEMORY_MALLOC_LARGE_REUSED
    case VM_MEMORY_MALLOC_LARGE_REUSED: return "malloc_reused";
#endif
#ifdef VM_MEMORY_MALLOC_NANO
    case VM_MEMORY_MALLOC_NANO: return "malloc_nano";
#endif
#ifdef VM_MEMORY_MALLOC_MEDIUM
    case VM_MEMORY_MALLOC_MEDIUM: return "malloc_medium";
#endif
#ifdef VM_MEMORY_STACK
    case VM_MEMORY_STACK: return "stack";
#endif
#ifdef VM_MEMORY_DYLIB
    case VM_MEMORY_DYLIB: return "dylib";
#endif
#ifdef VM_MEMORY_DYLD
    case VM_MEMORY_DYLD: return "dyld";
#endif
#ifdef VM_MEMORY_IOKIT
    case VM_MEMORY_IOKIT: return "iokit";
#endif
#ifdef VM_MEMORY_IOSURFACE
    case VM_MEMORY_IOSURFACE: return "iosurface";
#endif
#ifdef VM_MEMORY_IOACCELERATOR
    case VM_MEMORY_IOACCELERATOR: return "ioaccel";
#endif
    default: return "tag";
    }
}

static void log_vm_tags(void) {
    uint64_t by_tag[256] = {0};
    vm_address_t addr = 0;
    vm_size_t size = 0;
    natural_t depth = 0;
    while (1) {
        vm_region_submap_info_data_64_t sub;
        mach_msg_type_number_t count = VM_REGION_SUBMAP_INFO_COUNT_64;
        kern_return_t kr = vm_region_recurse_64(
            mach_task_self(), &addr, &size, &depth,
            (vm_region_recurse_info_t)&sub, &count);
        if (kr != KERN_SUCCESS) break;
        if (sub.is_submap) {
            ++depth;
            continue;
        }
        uint64_t dirty = (uint64_t)(sub.pages_dirtied + sub.pages_swapped_out) * (uint64_t)vm_page_size;
        if (dirty) by_tag[sub.user_tag & 0xffu] += dirty;
        if (size == 0 || addr + size < addr) break;
        addr += size;
    }
    unsigned top[6];
    int n = 0;
    for (int k = 0; k < 6; ++k) {
        unsigned best = 0;
        uint64_t best_val = 0;
        for (unsigned t = 0; t < 256; ++t) {
            if (by_tag[t] <= best_val) continue;
            int seen = 0;
            for (int j = 0; j < n; ++j) if (top[j] == t) { seen = 1; break; }
            if (!seen) { best = t; best_val = by_tag[t]; }
        }
        if (!best_val) break;
        top[n++] = best;
    }
    if (!n) return;
    fprintf(stderr, "[ios] vm-tags:");
    for (int i = 0; i < n; ++i) {
        unsigned t = top[i];
        fprintf(stderr, " %s(%u)=%.1fM", vm_tag_name(t), t, (double)by_tag[t] / (1024.0 * 1024.0));
    }
    fprintf(stderr, "\n");
}

void rt_ios_log_memory(const char *tag) {
    task_vm_info_data_t info;
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    double footprint_mb = -1.0;
    if (task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&info, &count) == KERN_SUCCESS)
        footprint_mb = (double)info.phys_footprint / (1024.0 * 1024.0);
    double avail_mb = (double)os_proc_available_memory() / (1024.0 * 1024.0);
    double guest_mmap_mb = (double)rt_vm_mapped_bytes() / (1024.0 * 1024.0);
    uint64_t gl_tex = 0, gl_comp = 0, gl_buf = 0;
    rt_ios_gl_mem_stats(&gl_tex, &gl_comp, &gl_buf);
    int high = (footprint_mb > 1024.0) || (avail_mb > 0.0 && avail_mb < 400.0);
    atomic_store_explicit(&mem_high, high, memory_order_relaxed);
    fprintf(stderr,
            "[ios] memory (%s): footprint=%.1f MiB, available=%.1f MiB, guest_mmap=%.1f MiB, "
            "gl_tex=%.1f MiB, gl_comp=%.1f MiB, gl_buf=%.1f MiB, gl_mirror=%.1f MiB\n",
            tag ? tag : "tick", footprint_mb, avail_mb, guest_mmap_mb,
            (double)gl_tex / (1024.0 * 1024.0),
            (double)gl_comp / (1024.0 * 1024.0),
            (double)gl_buf / (1024.0 * 1024.0),
            (double)rt_gl_mirror_bytes() / (1024.0 * 1024.0));
    if (high || (tag && strstr(tag, "warning"))) log_vm_tags();
    fflush(stderr);
}

void rt_ios_power_watch(int metal) {
    static atomic_flag done = ATOMIC_FLAG_INIT;
    if (atomic_flag_test_and_set(&done)) return;
    metal_renderer = metal;
    rt_ios_max_fps();
    rt_ios_log_memory("startup");
    // Notifications postées sur un thread quelconque : update n'écrit qu'un atomique et le journal.
    NSNotificationCenter *center = NSNotificationCenter.defaultCenter;
    for (NSNotificationName name in @[NSProcessInfoThermalStateDidChangeNotification, NSProcessInfoPowerStateDidChangeNotification])
        [center addObserverForName:name object:nil queue:nil usingBlock:^(NSNotification *n) { (void)n; update(0); }];
    [center addObserverForName:UIApplicationDidReceiveMemoryWarningNotification object:nil queue:nil usingBlock:^(NSNotification *n) {
        (void)n;
        rt_ios_log_memory("memory-warning");
    }];
}
#endif
