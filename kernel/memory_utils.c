#include "memory_utils.h"

void *vally_memset(void *destination, vally_u8 value, vally_u64 size) {
    vally_u8 *bytes = (vally_u8 *)destination;
    for (vally_u64 i = 0; i < size; ++i) bytes[i] = value;
    return destination;
}

void *vally_memcpy(void *destination, const void *source, vally_u64 size) {
    vally_u8 *out = (vally_u8 *)destination;
    const vally_u8 *in = (const vally_u8 *)source;
    for (vally_u64 i = 0; i < size; ++i) out[i] = in[i];
    return destination;
}

/* Freestanding C runtime support required by compiler-generated initialization. */
void *memcpy(void *destination, const void *source, vally_u64 size) {
    volatile vally_u8 *out = (volatile vally_u8 *)destination;
    const volatile vally_u8 *in = (const volatile vally_u8 *)source;
    for (vally_u64 i = 0; i < size; ++i) out[i] = in[i];
    return destination;
}

void *memset(void *destination, int value, vally_u64 size) {
    volatile vally_u8 *bytes = (volatile vally_u8 *)destination;
    for (vally_u64 i = 0; i < size; ++i) bytes[i] = (vally_u8)value;
    return destination;
}

int memcmp(const void *left,const void *right,vally_u64 size) {
    const vally_u8 *a=(const vally_u8 *)left,*b=(const vally_u8 *)right;
    for(vally_u64 i=0;i<size;++i)if(a[i]!=b[i])return a[i]<b[i]?-1:1;
    return 0;
}
void *memmove(void *destination,const void *source,vally_u64 size) {
    vally_u8 *out=(vally_u8 *)destination;const vally_u8 *in=(const vally_u8 *)source;
    if(out<in){for(vally_u64 i=0;i<size;++i)out[i]=in[i];}
    else if(out>in){while(size) {--size;out[size]=in[size];}}
    return destination;
}
vally_u64 strlen(const char *text) {
    vally_u64 size=0;while(text[size])++size;return size;
}
