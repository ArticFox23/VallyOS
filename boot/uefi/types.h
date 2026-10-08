#ifndef VALLY_TYPES_H
#define VALLY_TYPES_H

typedef unsigned char  u8;
typedef unsigned short u16;
typedef unsigned int   u32;
typedef unsigned long long u64;

typedef u64 usize;
typedef u64 efi_status;
typedef u16 efi_char16;

#ifdef __x86_64__
#define EFIAPI __attribute__((ms_abi))
#else
#define EFIAPI
#endif

#endif