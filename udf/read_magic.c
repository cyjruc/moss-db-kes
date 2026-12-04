#include <stdio.h>
#include <dlfcn.h>
int main(int argc, char** argv) {
    if (argc < 2) { printf("usage: %s <so>\n", argv[0]); return 1; }
    void* h = dlopen(argv[1], RTLD_LAZY);
    if (!h) { printf("dlopen fail: %s\n", dlerror()); return 1; }
    const unsigned char* (*fn)(void) = (const unsigned char*(*)(void))dlsym(h, "Pg_magic_func");
    if (!fn) { printf("no Pg_magic_func: %s\n", dlerror()); return 1; }
    const unsigned char* p = fn();
    printf("raw bytes (48): ");
    for (int i=0;i<48;i++) printf("%02x ", p[i]);
    printf("\n");
    printf("int[0] len        = %d\n", *(int*)(p+0));
    printf("int[1] version    = %d\n", *(int*)(p+4));
    printf("int[2] funcmaxargs= %d\n", *(int*)(p+8));
    printf("int[3] indexmaxk  = %d\n", *(int*)(p+12));
    printf("int[4] namedatalen= %d\n", *(int*)(p+16));
    printf("byte[20] float8bv = %d\n", (int)p[20]);
    printf("int[24] abi_extra = %d\n", *(int*)(p+24));
    printf("int[28] ??        = %d\n", *(int*)(p+28));
    printf("int[32] ??        = %d\n", *(int*)(p+32));
    return 0;
}
