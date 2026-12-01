#ifndef RETRODE3_CORE_SAVE_V1_H
#define RETRODE3_CORE_SAVE_V1_H

/* Optional, read-only cartridge save ABI. ROM/Flash ABIs are unchanged.
 * The common host owns file paths, output publication, CRC and progress.
 * A core never advertises a supported save merely from a header flag.
 */
#include "retrode3/core_operations_v3.h"

#define RETRODE3_CORE_SAVE_ABI_V1 1u
/* Bounded parallel save memory (SRAM and reviewed FRAM). */
#define RETRODE3_SAVE_MAX_BYTES_V1 (1024u * 1024u)

#ifdef __cplusplus
extern "C" {
#endif

enum retrode3_save_kind_v1 {
    RETRODE3_SAVE_NONE_V1 = 0,
    RETRODE3_SAVE_SRAM_V1 = 1,
    RETRODE3_SAVE_FRAM_V1 = 2
};

typedef struct retrode3_save_plan_v1 {
    uint32_t struct_size;
    uint32_t kind;
    uint32_t size_bytes; /* exact packed save size, no ROM header */
} retrode3_save_plan_v1;

/* Plan and read are called in the same core session, with the host's
 * shared bus lock and read hardware scope held. Both must validate the
 * selection against current cartridge identity and approved geometry.
 * Plan must not write cartridge memory or issue Flash/EEPROM commands.
 * Read may only use reviewed read-enable / mapping register operations;
 * it must keep save RAM write-protected where the hardware permits it
 * and restore the safe mapper state on success, failure and cancellation.
 * A header flag alone is never authorization for a register operation.
 */
typedef int (*retrode3_save_plan_read_v1_fn)(
    const retrode3_selection_v3 *, retrode3_save_plan_v1 *,
    char *error, size_t error_capacity);
typedef int (*retrode3_save_read_v1_fn)(
    const retrode3_selection_v3 *, const retrode3_save_plan_v1 *,
    const retrode3_host_io_v1 *, char *error, size_t error_capacity);

typedef struct retrode3_core_save_operations_v1 {
    uint32_t abi_version;
    uint32_t struct_size;
    retrode3_save_plan_read_v1_fn plan_read;
    retrode3_save_read_v1_fn read_save;
} retrode3_core_save_operations_v1;

typedef const retrode3_core_save_operations_v1 *
    (*retrode3_core_get_save_operations_v1_fn)(void);

/* Optional separate restore ABI: existing read-only modules remain binary
 * compatible. The host must persist two matching backups before calling
 * restore; the core must revalidate its original plan and cartridge.
 */
typedef int (*retrode3_save_restore_v1_fn)(
    const retrode3_selection_v3 *, const retrode3_save_plan_v1 *,
    const void *bytes, size_t count, void *context,
    retrode3_core_cancel_v1_fn cancelled,
    char *error, size_t error_capacity);
/* Optional extension, preserving the original v1 prefix and callback.
 * Report cumulative successfully written packed bytes; nonzero stops writing.
 * Hosts must test struct_size before accessing the appended field.
 */
typedef int (*retrode3_save_progress_v1_fn)(void *context, size_t bytes_done);
typedef int (*retrode3_save_restore_progress_v1_fn)(
    const retrode3_selection_v3 *, const retrode3_save_plan_v1 *,
    const void *bytes, size_t count, void *context,
    retrode3_core_cancel_v1_fn cancelled, retrode3_save_progress_v1_fn progress,
    char *error, size_t error_capacity);
typedef struct retrode3_core_save_restore_v1 {
    uint32_t abi_version;
    uint32_t struct_size;
    retrode3_save_restore_v1_fn restore;
    retrode3_save_restore_progress_v1_fn restore_progress;
} retrode3_core_save_restore_v1;
#define RETRODE3_SAVE_RESTORE_V1_MIN_SIZE offsetof(retrode3_core_save_restore_v1, restore_progress)
typedef const retrode3_core_save_restore_v1 *
    (*retrode3_core_get_save_restore_v1_fn)(void);

/* Validate metadata without cartridge I/O. A successful validation
 * does not authorize hardware access. Host must also require exact
 * output length and an approved core/selection.
 */
static inline int retrode3_save_plan_valid_v1(const retrode3_save_plan_v1 *p)
{
    return p && p->struct_size == sizeof(*p) &&
           (p->kind == RETRODE3_SAVE_SRAM_V1 || p->kind == RETRODE3_SAVE_FRAM_V1) &&
           p->size_bytes != 0 &&
           p->size_bytes <= RETRODE3_SAVE_MAX_BYTES_V1;
}

#ifdef __cplusplus
}
#endif
#endif
