#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/utsname.h>

#define LEN 1024
#define MAXROWS 128
#define MAXART 1024

static volatile sig_atomic_t stop = 0;
static void on_ctrl_c(int sig) { (void)sig; stop = 1; }

static char path[LEN];

/* first line of a command's output */
static void run(const char *cmd, char *out, size_t n) {
    out[0] = 0;
    FILE *p = popen(cmd, "r");
    if (!p) return;
    if (fgets(out, n, p)) out[strcspn(out, "\r\n")] = 0;
    pclose(p);
}

static const char *env(const char *name) {
    const char *v = getenv(name);
    return v ? v : "";
}

static void field(FILE *f, const char *key, const char *value) {
    fprintf(f, "%s=%s\n", key, value[0] ? value : "unknown");
}

static void command_field(FILE *f, const char *key, const char *cmd) {
    char out[LEN];
    run(cmd, out, sizeof out);
    field(f, key, out);
}

static void create_config(void) {
    char dir[LEN], host[256] = "localhost";
    snprintf(dir, sizeof dir, "%s/.config", env("HOME"));
    mkdir(dir, 0755);
    snprintf(dir, sizeof dir, "%s/.config/larp-fetch", env("HOME"));
    mkdir(dir, 0755);

    FILE *f = fopen(path, "w");
    if (!f) { perror(path); exit(1); }

    struct utsname u;
    uname(&u);
    gethostname(host, sizeof host - 1);
    const char *user = getenv("USER");

    fputs("# larpfetch config. edit anything you want.\n"
    "# lines are shown in this order. delete a line to hide it.\n"
    "# add your own like:  Rizz=over 9000\n"
    "# Uptime=auto and Memory=auto stay live. type over them to larp.\n\n", f);
    fprintf(f, "title=%s@%s\n", user ? user : "user", host);
    fputs("# colors: red green yellow blue magenta cyan white\ncolor=cyan\n"
    "# a name from the logos folder (arch) or a path to a .txt file\nlogo=\n\n", f);

    command_field(f, "OS", ". /etc/os-release 2>/dev/null; echo \"${PRETTY_NAME:-Linux} $(uname -m)\"");
    command_field(f, "Host", "cat /sys/devices/virtual/dmi/id/product_name 2>/dev/null");
    field(f, "Kernel", u.release);
    field(f, "Uptime", "auto");
    command_field(f, "Packages",
                  "if command -v pacman >/dev/null; then echo \"$(pacman -Qq | wc -l) (pacman)\";"
                  "elif command -v dpkg-query >/dev/null; then echo \"$(dpkg-query -f '.\\n' -W | wc -l) (dpkg)\";"
                  "elif command -v rpm >/dev/null; then echo \"$(rpm -qa | wc -l) (rpm)\";"
                  "elif command -v apk >/dev/null; then echo \"$(apk info | wc -l) (apk)\";"
                  "elif command -v brew >/dev/null; then echo \"$(ls $(brew --cellar) | wc -l) (brew)\"; fi 2>/dev/null");
    const char *shell = env("SHELL");
    const char *slash = strrchr(shell, '/');
    field(f, "Shell", slash ? slash + 1 : shell);
    field(f, "DE", env("XDG_CURRENT_DESKTOP"));
    field(f, "Terminal", getenv("TERM_PROGRAM") ? env("TERM_PROGRAM") : env("TERM"));
    command_field(f, "CPU", "grep -m1 'model name' /proc/cpuinfo | sed 's/.*: //'");
    command_field(f, "GPU", "lspci 2>/dev/null | grep -Ei 'vga|3d|display' | sed 's/.*: //' | paste -sd ',' -");
    field(f, "Memory", "auto");
    fputs("\n# extras: delete the # in front of a line to turn it on\n", f);
    command_field(f, "#Resolution", "cat /sys/class/drm/*/modes 2>/dev/null | head -n1");
    command_field(f, "#Session", "echo \"$XDG_SESSION_TYPE\"");
    command_field(f, "#Theme", "gsettings get org.gnome.desktop.interface gtk-theme 2>/dev/null | tr -d \"'\"");
    command_field(f, "#Icons", "gsettings get org.gnome.desktop.interface icon-theme 2>/dev/null | tr -d \"'\"");
    command_field(f, "#Font", "gsettings get org.gnome.desktop.interface font-name 2>/dev/null | tr -d \"'\"");
    command_field(f, "#Disk", "df -h / | awk 'NR==2{print $3\" / \"$2\" (\"$5\")\"}'");
    command_field(f, "#Swap", "free -h 2>/dev/null | awk '/^Swap/{print $3\" / \"$2}'");
    command_field(f, "#Motherboard", "cat /sys/devices/virtual/dmi/id/board_name 2>/dev/null");
    command_field(f, "#BIOS", "cat /sys/devices/virtual/dmi/id/bios_version 2>/dev/null");
    command_field(f, "#Battery", "cat /sys/class/power_supply/BAT*/capacity 2>/dev/null | head -n1 | sed 's/$/%/'");
    command_field(f, "#Locale", "echo \"$LANG\"");
    command_field(f, "#LocalIP", "ip route get 1.1.1.1 2>/dev/null | sed -n 's/.*src \\([^ ]*\\).*/\\1/p'");
    fclose(f);
}

static void live_uptime(char *out, size_t n) {
    long s = 0;
    FILE *f = fopen("/proc/uptime", "r");
    if (f) { if (fscanf(f, "%ld", &s) != 1) s = 0; fclose(f); }
    snprintf(out, n, "%ldd %ldh %ldm", s / 86400, s / 3600 % 24, s / 60 % 60);
}

static void live_memory(char *out, size_t n) {
    char line[256];
    long total = 0, avail = 0;
    FILE *f = fopen("/proc/meminfo", "r");
    if (f) {
        while (fgets(line, sizeof line, f)) {
            sscanf(line, "MemTotal: %ld", &total);
            sscanf(line, "MemAvailable: %ld", &avail);
        }
        fclose(f);
    }
    snprintf(out, n, "%.1f GiB / %.1f GiB", (total - avail) / 1048576.0, total / 1048576.0);
}

static void show(int animated) {
    static char keys[MAXROWS][LEN], vals[MAXROWS][LEN], art[MAXART][LEN];
    char title[LEN] = "", color[LEN] = "cyan", logo[LEN] = "", line[LEN];
    int rows = 0, lines = 0, width = 0;

    FILE *f = fopen(path, "r");
    if (!f) { perror(path); exit(1); }
    while (fgets(line, sizeof line, f) && rows < MAXROWS) {
        line[strcspn(line, "\r\n")] = 0;
        char *eq = strchr(line, '=');
        if (line[0] == '#' || !eq) continue;
        *eq = 0;
        char *val = eq + 1;
        if (!strcmp(line, "title")) snprintf(title, sizeof title, "%s", val);
        else if (!strcmp(line, "color")) snprintf(color, sizeof color, "%s", val);
        else if (!strcmp(line, "logo")) snprintf(logo, sizeof logo, "%s", val);
        else {
            snprintf(keys[rows], LEN, "%s", line);
            if (!strcmp(val, "auto") && !strcmp(line, "Uptime")) live_uptime(vals[rows], LEN);
            else if (!strcmp(val, "auto") && !strcmp(line, "Memory")) live_memory(vals[rows], LEN);
            else snprintf(vals[rows], LEN, "%s", val);
            rows++;
        }
    }
    fclose(f);

    if (logo[0]) {
        char full[LEN * 2];
        if (logo[0] == '~') snprintf(full, sizeof full, "%s%s", env("HOME"), logo + 1);
        else if (strchr(logo, '/')) snprintf(full, sizeof full, "%s", logo);
        else snprintf(full, sizeof full, "%s/.config/larp-fetch/logos/%s.txt", env("HOME"), logo);
        if ((f = fopen(full, "r"))) {
            while (lines < MAXART && fgets(art[lines], LEN, f)) {
                art[lines][strcspn(art[lines], "\r\n")] = 0;
                lines++;
            }
            fclose(f);
        }
    }
    if (!lines) {
        const char *def[] = {
            " _        _    ____  ____  ",
            "| |      / \\  |  _ \\|  _ \\ ",
            "| |     / _ \\ | |_) | |_) |",
            "| |___ / ___ \\|  _ <|  __/ ",
            "|_____/_/   \\_\\_| \\_\\_|    ",
        };
        for (; lines < 5; lines++) snprintf(art[lines], LEN, "%s", def[lines]);
    }
    /* a line that is just === starts a new frame. no === means static */
    int first[MAXROWS] = {0}, size[MAXROWS] = {0}, frames = 1, height = 0;
    for (int i = 0; i < lines; i++) {
        if (!strcmp(art[i], "===")) {
            if (size[frames - 1] && frames < MAXROWS) first[frames++] = i + 1;
            else if (!size[frames - 1]) first[frames - 1] = i + 1;
            continue;
        }
        size[frames - 1]++;
        if (size[frames - 1] > height) height = size[frames - 1];
        if ((int)strlen(art[i]) > width) width = strlen(art[i]);
    }
    if (frames > 1 && !size[frames - 1]) frames--;
    const char *names[] = {"red", "green", "yellow", "blue", "magenta", "cyan", "white"};
    char on[16] = "", off[8] = "";
    if (isatty(1)) {
        int code = 36;
        for (int i = 0; i < 7; i++)
            if (!strcmp(color, names[i])) code = 31 + i;
            snprintf(on, sizeof on, "\033[1;%dm", code);
        strcpy(off, "\033[0m");
    }

    int total = rows + 2 > height ? rows + 2 : height;
    int loop = animated && frames > 1 && isatty(1);
    if (loop) {
        signal(SIGINT, on_ctrl_c);
        printf("\033[?25l\033[?7l"); /* hide cursor, no line wrap */
    }

    putchar('\n');
    for (int frame = 0; !stop; frame = (frame + 1) % frames) {
        for (int i = 0; i < total; i++) {
            const char *a = i < size[frame] ? art[first[frame] + i] : "";
            printf("%s%-*s%s   ", on, width, a, off);
            if (i == 0) printf("%s%s%s", on, title, off);
            else if (i == 1) for (size_t j = 0; j < strlen(title); j++) putchar('-');
            else if (i - 2 < rows) printf("%s%s%s: %s", on, keys[i - 2], off, vals[i - 2]);
            putchar('\n');
        }
        if (!loop) break;
        fflush(stdout);
        usleep(250000);
        if (!stop) printf("\033[%dA", total); /* jump back up and redraw */
    }
    if (loop) printf("\033[?25h\033[?7h");
    putchar('\n');
}

int main(int argc, char **argv) {
    snprintf(path, sizeof path, "%s/.config/larp-fetch/config.txt", env("HOME"));
    int reset = 0, animated = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--reset")) reset = 1;
        if (!strcmp(argv[i], "--animated")) animated = 1;
    }
    if (reset) {
        char bak[LEN + 8];
        snprintf(bak, sizeof bak, "%s.bak", path);
        rename(path, bak);
    }
    if (reset || access(path, F_OK) != 0) create_config();
    show(animated);
    return 0;
}
