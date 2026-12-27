#ifndef SFETCH_LARP_EMBEDDED_H
#define SFETCH_LARP_EMBEDDED_H

#include "../src/platform.h"

typedef struct {
    const char *user;
    const char *hostname;
    const char *os;
    const char *os_id;
    const char *kernel;
    const char *arch;
    const char *shell;
    const char *cpu_model;
    unsigned long uptime;
    unsigned long total_ram;
    unsigned long free_ram;
    int process_count;
    int cpu_cores;
    double cpu_mhz;
    double cpu_temperature;
    SfetchDisk disks[16];
    int disk_count;
    SfetchSwap swap;
    SfetchPackages packages;
    SfetchDisplay display;
    char gpus[8][512];
    int gpu_count;
    SfetchBattery batteries[8];
    int battery_count;
    SfetchChassis chassis;
    char terminal[128];
    char local_ip[512];
    double larp_fps;
    int larp_infinite;
    int larp_frames;
    const char *os_override;
    const char *kernel_override;
    const char *uptime_override;
    const char *cpu_override;
    const char *gpu_override;
    const char *memory_override;
    const char *disk_override;
    const char *swap_override;
    const char *packages_override;
    const char *terminal_override;
    const char *local_ip_override;
    const char *display_override;
    const char *battery_override;
    const char *chassis_override;
    const char *processes_override;
    const char *arch_override;
    const char *shell_override;
    int show_logo;
    int show_header;
    int show_os;
    int show_kernel;
    int show_uptime;
    int show_cpu;
    int show_gpu;
    int show_memory;
    int show_disks;
    int show_swap;
    int show_packages;
    int show_terminal;
    int show_local_ip;
    int show_display;
    int show_battery;
    int show_chassis;
    int show_processes;
    int show_arch;
    int show_shell;
} SfetchLarpInfo;

int sfetch_run_larp(int argc, char **argv, const SfetchLarpInfo *info);

#endif
