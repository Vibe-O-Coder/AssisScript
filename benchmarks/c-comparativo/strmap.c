/* Tabela com chave de texto, sondagem linear e FNV-1a, como StringMap. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
typedef struct { char *key; size_t len; long value; } Entry;
static Entry *slots; static size_t cap = 16, count;
static uint64_t fnv(const char *s, size_t n) { uint64_t h = 0xcbf29ce484222325ULL; for (size_t i = 0; i < n; i++) h = (h ^ (unsigned char)s[i]) * 0x100000001b3ULL; return h; }
static Entry *find(const char *k, size_t n) {
    size_t i = fnv(k, n) & (cap - 1);
    while (slots[i].key && !(slots[i].len == n && !memcmp(slots[i].key, k, n))) i = (i + 1) & (cap - 1);
    return &slots[i];
}
static void grow(void) {
    Entry *old = slots; size_t oc = cap; cap *= 2; slots = calloc(cap, sizeof *slots);
    for (size_t i = 0; i < oc; i++) if (old[i].key) *find(old[i].key, old[i].len) = old[i];
    free(old);
}
int main(void) {
    slots = calloc(cap, sizeof *slots); char buf[32]; long total = 0;
    for (int r = 0; r < 5; r++) for (long i = 0; i < 200000; i++) {
        int n = snprintf(buf, sizeof buf, "chave-%ld", i * 7919 % 200000);
        Entry *e = find(buf, n);
        if (!e->key) { if ((count + 1) * 4 > cap * 3) { grow(); e = find(buf, n); } e->key = memcpy(malloc(n), buf, n); e->len = n; e->value = 0; count++; }
        e->value += i;
    }
    for (size_t i = 0; i < cap; i++) if (slots[i].key) total += slots[i].value % 1000;
    printf("%zu %ld\n", count, total); return 0;
}
