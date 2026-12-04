#include <stdio.h>
#include <dlfcn.h>
int main(int argc, char** argv) {
    if (argc < 2) { printf("usage: %s <so>\n", argv[0]); return 1; }
    void* h = dlopen(argv[1], RTLD_LAZY);
    if (!h) { printf("dlopen fail: %s\n", dlerror()); return 1; }
    const unsigned char* (*fn)(void) = (const unsigned char*(*)(void))dlsym(h, "Pg_magic_func");
    if (!fn) { printf("no Pg_magic_func: %s\n", dlerror()); return 1; }
    const unsigned char* p = fn();
    int n = *(int*)p;  /* 第一个 int 就是 len = KES 的 sizeof(Pg_magic_struct) */
    printf("struct len (KES sizeof) = %d bytes\n", n);
    printf("raw[0..%d]: ", n < 64 ? n : 64);
    for (int i=0; i<(n<64?n:64); i++) printf("%02x ", p[i]);
    printf("\n");
    for (int i=0; i+4<=n && i<64; i+=4)
        printf("  int[%2d] = %d (0x%08x)\n", i, *(int*)(p+i), *(int*)(p+i));
    return 0;
}
