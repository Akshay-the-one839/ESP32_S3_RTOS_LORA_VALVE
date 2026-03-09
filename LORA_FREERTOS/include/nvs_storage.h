/*
 * =============================================================================
 *  nvs_storage.h  —  NVS load / save / erase for device parameters
 * =============================================================================
 */

#ifndef NVS_STORAGE_H
#define NVS_STORAGE_H

#ifdef __cplusplus
extern "C" {
#endif

/** Load all 5 parameters from NVS into g_* global strings. Call once at boot. */
void nvs_load_parameters(void);

/** Save all 5 parameters to NVS. */
void nvs_save_parameters(const char *dev, const char *tok,
                          const char *s1,  const char *s2,
                          const char *s3);

/** Erase all parameters. Called on long button press before restart. */
void nvs_erase_parameters(void);

#ifdef __cplusplus
}
#endif
#endif /* NVS_STORAGE_H */
