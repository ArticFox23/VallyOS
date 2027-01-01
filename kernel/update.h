#ifndef VALLY_UPDATE_H
#define VALLY_UPDATE_H
#include "boot_info.h"
#define VUS_MANIFEST_BYTES 44U
#define VUS_SIGNATURE_BYTES 64U
/* Signed bytes: VUS1, version LE32, image length LE32, SHA-256. Signature is
   ECDSA P-256 r||s. The caller must supply a provisioned, trusted public key. */
int vus_verify(const vally_u8 manifest[VUS_MANIFEST_BYTES],const vally_u8 signature[VUS_SIGNATURE_BYTES],
               const vally_u8 public_key[65],const void *image,vally_u32 length,vally_u32 minimum_version);
typedef struct {vally_u32 confirmed_version,candidate_version;vally_u8 confirmed_slot,candidate_slot,trial;} vki_state;
/* Monotonic build number baked into every kernel at compile time (CI passes the run number). */
#ifndef VALLY_BUILD_VERSION
#define VALLY_BUILD_VERSION 0U
#endif
#define VUS_STATE_MAGIC 0x31535556U
/* Stored in a UEFI variable so the boot code can read it before the OS starts.
   Slot 0/1 are the two on-disk update images (VUS0.*, VUS1.*); when `installed`
   is 0 the kernel on the boot media (ISO) is the confirmed system. */
typedef struct {
    vally_u32 magic,confirmed_version,candidate_version;
    vally_u8 confirmed_slot,candidate_slot,trial,installed;
} vus_boot_state;
/* Persist the returned state atomically before booting the selected slot. */
int vki_stage(vki_state *state,vally_u32 version,vally_u8 slot);
int vki_select(vki_state *state);
int vki_confirm(vki_state *state,vally_u8 booted_slot);
#endif
