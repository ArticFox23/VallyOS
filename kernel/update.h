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
/* Persist the returned state atomically before booting the selected slot. */
int vki_stage(vki_state *state,vally_u32 version,vally_u8 slot);
int vki_select(vki_state *state);
int vki_confirm(vki_state *state,vally_u8 booted_slot);
#endif
