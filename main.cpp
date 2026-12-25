// Menu de APKs para PS4 (homebrew, OpenOrbis). Só lista os arquivos; não executa APKs.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <errno.h>
#include <dirent.h>
#include <sys/stat.h>
#include <orbis/libkernel.h>
#include <orbis/VideoOut.h>

#define W 1920
#define H 1080
#define BASE "/data/AndroidMenu"
#define APPS BASE "/APP"

static uint32_t *fb[2];
static char names[10][256];
static int total, erro;

static void rect(uint32_t *p, int x, int y, int w, int h, uint32_t c) {
    for (int j = y; j < y + h && j < H; j++)
        for (int i = x; i < x + w && i < W; i++) p[j * W + i] = c;
}

// fonte 5x7: um byte por coluna
static const uint64_t DIG[10] = {0x3E5149453E,0x00427F4000,0x4261514946,0x2141454B31,0x1814127F10,
    0x2745454539,0x3C4A494930,0x0171090503,0x3649494936,0x064949291E};
static const uint64_t LET[26] = {0x7E1111117E,0x7F49494936,0x3E41414122,0x7F4141221C,0x7F49494941,
    0x7F09090901,0x3E4149497A,0x7F0808087F,0x00417F4100,0x2040413F01,0x7F08142241,0x7F40404040,
    0x7F020C027F,0x7F0408107F,0x3E4141413E,0x7F09090906,0x3E4151215E,0x7F09192946,0x4649494931,
    0x01017F0101,0x3F4040403F,0x1F2040201F,0x3F4038403F,0x6314081463,0x0708700807,0x6151494543};

static void text(uint32_t *p, int x, int y, const char *s, int k, int max) {
    for (int n = 0; s[n] && n < max; n++, x += 6 * k) {
        char c = s[n];
        if (c >= 'a' && c <= 'z') c -= 32;
        uint64_t g = 0;
        if (c >= '0' && c <= '9') g = DIG[c - '0'];
        else if (c >= 'A' && c <= 'Z') g = LET[c - 'A'];
        else if (c == '.') g = 0x0060600000;
        else if (c == '/') g = 0x2010080402;
        else if (c != ' ') g = 0x0808080808; // outros viram traço
        for (int col = 0; col < 5; col++) {
            int bits = (g >> (8 * (4 - col))) & 0xFF;
            for (int row = 0; row < 7; row++)
                if (bits & (1 << row)) rect(p, x + col * k, y + row * k, k, k, 0xFFFFFFFF);
        }
    }
}

static void scan() {
    total = 0; erro = 0;
    mkdir(BASE, 0777);
    mkdir(APPS, 0777);
    DIR *d = opendir(APPS);
    if (!d) { erro = errno; return; }
    struct dirent *e;
    while ((e = readdir(d)) && total < 10) {
        size_t n = strlen(e->d_name);
        if (n > 4 && !strcasecmp(e->d_name + n - 4, ".apk"))
            snprintf(names[total++], 256, "%.*s", (int)(n - 4), e->d_name);
    }
    closedir(d);
}

static void draw(uint32_t *p) {
    rect(p, 0, 0, W, H, 0xFF101420);
    text(p, 80, 60, "MEUS APKS", 8, 20);
    if (erro) {
        char m[64];
        snprintf(m, sizeof m, "ERRO %d AO ABRIR " APPS, erro);
        text(p, 80, 200, m, 4, 60);
    } else if (!total) {
        text(p, 80, 200, "COLOQUE APKS EM " APPS, 4, 60);
    }
    for (int i = 0; i < total; i++) {
        int x = 80 + (i % 5) * 360, y = 220 + (i / 5) * 400;
        rect(p, x, y, 320, 320, 0xFF2E7D5B);
        char ini[2] = {names[i][0], 0};
        text(p, x + 110, y + 90, ini, 20, 1);
        text(p, x, y + 340, names[i], 3, 17);
    }
}

int main() {
    int video = sceVideoOutOpen(0xFF, 0, 0, NULL);
    if (video < 0) return 1;

    size_t one = (size_t)W * H * 4;
    one = (one + 0x1FFFFF) & ~(size_t)0x1FFFFF;
    off_t off = 0;
    void *mem = NULL;
    if (sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), one * 2, 0x200000, 3, &off) < 0) return 1;
    if (sceKernelMapDirectMemory(&mem, one * 2, 0x33, 0, off, 0x200000) < 0) return 1;
    fb[0] = (uint32_t *)mem;
    fb[1] = (uint32_t *)((char *)mem + one);

    OrbisVideoOutBufferAttribute attr;
    sceVideoOutSetBufferAttribute(&attr, 0x80000000, 1, 0, W, H, W);
    void *bufs[2] = {fb[0], fb[1]};
    if (sceVideoOutRegisterBuffers(video, 0, bufs, 2, &attr) < 0) return 1;

    for (int frame = 0;; frame++) {
        scan(); // relê a pasta a cada 3 s
        int i = frame & 1;
        draw(fb[i]);
        sceVideoOutSubmitFlip(video, i, 1, frame);
        sceKernelUsleep(3000000);
    }
}
