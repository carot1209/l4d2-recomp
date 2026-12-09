// Plafond d'images par seconde sur iOS (runtime/ios/power_ios.m).
#pragma once
#include <stdint.h>

// Plafond voulu : P2_IOS_MAX_FPS (30, 40, 60 par défaut, 120), ramené à 30
// au plus en mode économie d'énergie ou téléphone chaud (état thermique
// « sérieux » ou « critique ») si l'économie automatique est active
// (P2_IOS_POWER_SAVE, 1 par défaut). Lu au lancement par le rendu Metal
// (present.maxFps de mtld3d, fixé à l'initialisation) ; suivi en cours de
// partie par le limiteur du rendu OpenGL (gl_ios.m).
int rt_ios_max_fps(void);
// Suit les changements d'état thermique et du mode économie d'énergie (une
// fois, n'importe quel thread). metal : le changement ne s'appliquera qu'au
// prochain lancement (le journal le dit).
void rt_ios_power_watch(int metal);
// Log current physical memory footprint, Jetsam headroom, guest mmap, GL stats, and VM tags (iOS).
void rt_ios_log_memory(const char *tag);
// Nonzero when last sampled footprint > 1 GiB or Jetsam headroom < 400 MiB.
int rt_ios_memory_high(void);
// Cumulative GL upload counters from gl_ios.m (bytes).
void rt_ios_gl_mem_stats(uint64_t *tex, uint64_t *comp_tex, uint64_t *buf);
