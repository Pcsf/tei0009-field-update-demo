#include "update_pipeline.h"

#include <stdio.h>
#include <string.h>

#include "asmi.h"
#include "bootstate.h"
#include "flash_encoding.h"
#include "image_verify.h"
#include "net_pump.h"
#include "sha256.h"
#include "staging_flash.h"
#include "tftp_client.h"

#define UPDATE_FILENAME       "update.bin"
#define APPLICATION_ADDR      0x00100000u
#define APPLICATION_CEIL      0x001f0000u
#define APPLICATION_CAPACITY  (APPLICATION_CEIL - APPLICATION_ADDR)
#define EPCQ_ERASE_BYTES      65536u
#define HASH_CHUNK_BYTES       512u

#ifndef PIPELINE_STAGE_ONLY
#define PIPELINE_STAGE_ONLY 0
#endif

#ifndef PIPELINE_PAUSE_BEFORE_COMMIT
#define PIPELINE_PAUSE_BEFORE_COMMIT 0
#endif

#ifndef APPLICATION_ERASE_PASSES
#define APPLICATION_ERASE_PASSES 1
#endif

#ifndef ASMI_POWER_CUT_TRACE
#define ASMI_POWER_CUT_TRACE 0
#endif

#ifndef APPLICATION_PROGRAM_REPEATS
#define APPLICATION_PROGRAM_REPEATS 1
#endif

typedef struct {
    unsigned int next_offset;
    staging_flash_result_t flash_result;
} staging_sink_t;

static int digest_equal(const unsigned char *a, const unsigned char *b)
{
    return memcmp(a, b, SHA256_DIGEST_LEN) == 0;
}

static int staging_sink(void *arg, uint32_t offset, const uint8_t *data,
                        uint16_t length)
{
    staging_sink_t *sink = (staging_sink_t *)arg;

    if (sink == 0 || offset != sink->next_offset) {
        return -1;
    }
    sink->flash_result = staging_flash_program(offset, data, length);
    if (sink->flash_result != STAGING_FLASH_OK) {
        return -1;
    }
    sink->next_offset += length;
    return 0;
}

static staging_flash_result_t erase_staging(struct netif *netif,
                                             unsigned int length)
{
    unsigned int span = (length + STAGING_FLASH_SECTOR_BYTES - 1u) &
                        ~(STAGING_FLASH_SECTOR_BYTES - 1u);
    unsigned int offset = 0u;

    while (offset < span) {
        unsigned int chunk = STAGING_FLASH_BLOCK_BYTES;
        staging_flash_result_t result;

        if (chunk > span - offset) {
            chunk = STAGING_FLASH_SECTOR_BYTES;
        }
        result = staging_flash_erase(offset, chunk);
        if (result != STAGING_FLASH_OK) {
            return result;
        }
        offset += chunk;
        net_pump(netif);
    }
    return STAGING_FLASH_OK;
}

static staging_flash_result_t hash_staging(struct netif *netif,
                                            unsigned int length,
                                            unsigned char digest[32])
{
    unsigned char data[HASH_CHUNK_BYTES];
    sha256_ctx_t sha;
    unsigned int offset = 0u;

    sha256_init(&sha);
    while (offset < length) {
        unsigned int chunk = length - offset;
        staging_flash_result_t result;

        if (chunk > sizeof(data)) {
            chunk = sizeof(data);
        }
        result = staging_flash_read(offset, data, chunk);
        if (result != STAGING_FLASH_OK) {
            return result;
        }
        sha256_update(&sha, data, chunk);
        offset += chunk;
        net_pump(netif);
    }
    sha256_final(&sha, digest);
    return STAGING_FLASH_OK;
}

/* Hash the logical RPD bytes. EPCQ stores each byte bit-reversed at its ASMI
   boundary, while staging and the manifest use network byte order unchanged. */
static int hash_application(struct netif *netif, unsigned int length,
                            unsigned char digest[32])
{
    unsigned char data[HASH_CHUNK_BYTES];
    sha256_ctx_t sha;
    unsigned int offset = 0u;

    sha256_init(&sha);
    while (offset < length) {
        unsigned int chunk = length - offset;
        unsigned int i;

        if (chunk > sizeof(data)) {
            chunk = sizeof(data);
        }
        if (asmi_read(APPLICATION_ADDR + offset, data, chunk) != 0) {
            return -1;
        }
        for (i = 0u; i < chunk; i++) {
            data[i] = flash_encoding_reverse(data[i]);
        }
        sha256_update(&sha, data, chunk);
        offset += chunk;
        net_pump(netif);
    }
    sha256_final(&sha, digest);
    return 0;
}

static update_pipeline_result_t commit(boot_state_t *state,
                                       unsigned int version)
{
    state->slot = BOOT_SLOT_APPLICATION;
    state->attempts = 0u;
    state->reason = BOOT_REASON_NONE;
    state->installed_version = version;
    return bootstate_write(state) == 0 ? UPDATE_PIPELINE_OK
                                       : UPDATE_PIPELINE_ERR_COMMIT;
}

static update_pipeline_result_t program_application(struct netif *netif,
                                                     unsigned int length)
{
    unsigned char data[STAGING_FLASH_PAGE_BYTES];
    unsigned int span = (length + EPCQ_ERASE_BYTES - 1u) &
                        ~(EPCQ_ERASE_BYTES - 1u);
    unsigned int offset;
    unsigned int pass;
    unsigned int repeat;

    asmi_clear_refused();
    for (pass = 0u; pass < APPLICATION_ERASE_PASSES; pass++) {
        for (offset = 0u; offset < span; offset += EPCQ_ERASE_BYTES) {
#if ASMI_POWER_CUT_TRACE
            printf("fault injection: application erase begin %lu:%06lx\n",
                   (unsigned long)pass,
                   (unsigned long)(APPLICATION_ADDR + offset));
#endif
            if (asmi_erase(APPLICATION_ADDR + offset) != 0 || asmi_refused()) {
                return UPDATE_PIPELINE_ERR_EPCQ_ERASE;
            }
#if ASMI_POWER_CUT_TRACE
            printf("fault injection: application erase complete %lu:%06lx\n",
                   (unsigned long)pass,
                   (unsigned long)(APPLICATION_ADDR + offset));
#endif
            net_pump(netif);
        }
    }

    puts("pipeline [install]: erase complete; programming");

    for (offset = 0u; offset < length; offset += sizeof(data)) {
        unsigned int chunk = length - offset;
        unsigned int i;
        staging_flash_result_t result;

        if (chunk > sizeof(data)) {
            chunk = sizeof(data);
        }
        result = staging_flash_read(offset, data, chunk);
        if (result != STAGING_FLASH_OK) {
            return UPDATE_PIPELINE_ERR_STAGING;
        }
        for (i = 0u; i < chunk; i++) {
            data[i] = flash_encoding_reverse(data[i]);
        }
#if ASMI_POWER_CUT_TRACE
        printf("fault injection: application program begin %06lx\n",
               (unsigned long)(APPLICATION_ADDR + offset));
#endif
        for (repeat = 0u; repeat < APPLICATION_PROGRAM_REPEATS; repeat++) {
            if (asmi_write(APPLICATION_ADDR + offset, data, chunk) != 0 ||
                asmi_refused()) {
                return UPDATE_PIPELINE_ERR_EPCQ_PROGRAM;
            }
        }
#if ASMI_POWER_CUT_TRACE
        printf("fault injection: application program complete %06lx\n",
               (unsigned long)(APPLICATION_ADDR + offset));
#endif
        net_pump(netif);
    }
    return UPDATE_PIPELINE_OK;
}

update_pipeline_result_t update_pipeline_run(struct netif *netif,
                                             const ip_addr_t *server,
                                             const manifest_t *manifest,
                                             int force)
{
    boot_state_t state;
    boot_state_status_t state_status;
    manifest_policy_t policy;
    image_verify_result_t verified;
    staging_flash_result_t staging_result;
    staging_sink_t sink;
    tftp_result_t fetched;
    unsigned char digest[SHA256_DIGEST_LEN];
    unsigned char id[3];
    uint32_t fetched_length = 0u;
    unsigned int epcq_erases_before;
    unsigned int epcq_writes_before;
    update_pipeline_result_t result;

    if (netif == 0 || server == 0 || manifest == 0 ||
        manifest->length == 0u || manifest->length > APPLICATION_CAPACITY) {
        return UPDATE_PIPELINE_ERR_ARGUMENT;
    }

    epcq_erases_before = asmi_erase_attempts();
    epcq_writes_before = asmi_write_attempts();

    state_status = bootstate_read(&state);
    if (state_status != BOOT_STATE_OK) {
        puts("pipeline: current boot state is not usable");
        return UPDATE_PIPELINE_ERR_POLICY;
    }
    policy = manifest_version_policy(manifest->version,
                                     state.installed_version, force);
    if (policy == MANIFEST_DOWNGRADE_REFUSED) {
        puts("pipeline [policy]: downgrade refused; flash untouched");
        return UPDATE_PIPELINE_ERR_POLICY;
    }

    /* A golden record can be the durable half of an interrupted commit. Hash
       that slot even when the manifest is newer than the recorded version. */
    if (policy == MANIFEST_SAME || state.slot == BOOT_SLOT_GOLDEN) {
        puts("pipeline [reconcile]: hashing installed EPCQ slot");
        if (hash_application(netif, manifest->length, digest) == 0 &&
            digest_equal(digest, manifest->digest)) {
            if (state.slot == BOOT_SLOT_APPLICATION &&
                state.installed_version == manifest->version) {
                puts("pipeline [reconcile]: digest and record match; skipped");
                return UPDATE_PIPELINE_SKIPPED;
            }
            puts("pipeline [reconcile]: bytes match but record is stale; committing");
            return commit(&state, manifest->version);
        }
        puts("pipeline [reconcile]: slot digest differs; reinstalling");
    }

    /* First pass: integrity and exact length are proven with no flash accessor
       in image_verify.c. No staging or EPCQ write may move above this call. */
    puts("pipeline [verify-network]: GET and hash before any flash write");
    verified = image_verify_tftp(netif, server, UPDATE_FILENAME, manifest);
    if (verified != IMAGE_VERIFY_OK) {
        printf("pipeline: %s; all flash untouched\n",
               image_verify_result_str(verified));
        return UPDATE_PIPELINE_ERR_NETWORK_VERIFY;
    }

    staging_result = staging_flash_init(id);
    if (staging_result != STAGING_FLASH_OK) {
        return UPDATE_PIPELINE_ERR_STAGING;
    }
    printf("pipeline [stage]: IS25LP128F %02x:%02x:%02x, erase %lu bytes\n",
           id[0], id[1], id[2], (unsigned long)manifest->length);
    staging_result = erase_staging(netif, manifest->length);
    if (staging_result != STAGING_FLASH_OK) {
        printf("pipeline: staging erase: %s\n",
               staging_flash_result_string(staging_result));
        return UPDATE_PIPELINE_ERR_STAGING;
    }

    sink.next_offset = 0u;
    sink.flash_result = STAGING_FLASH_OK;
    fetched = tftp_get(netif, server, UPDATE_FILENAME, manifest->length,
                       staging_sink, &sink, &fetched_length);
    if (fetched != TFTP_OK || fetched_length != manifest->length) {
        printf("pipeline: staging fetch: %s, length %lu\n",
               tftp_result_str(fetched), (unsigned long)fetched_length);
        return UPDATE_PIPELINE_ERR_STAGING_FETCH;
    }

    puts("pipeline [verify-stage]: read back and hash external flash");
    staging_result = hash_staging(netif, manifest->length, digest);
    if (staging_result != STAGING_FLASH_OK ||
        !digest_equal(digest, manifest->digest)) {
        puts("pipeline: staging read-back digest mismatch; EPCQ untouched");
        return UPDATE_PIPELINE_ERR_STAGING_HASH;
    }
    if (asmi_erase_attempts() != epcq_erases_before ||
        asmi_write_attempts() != epcq_writes_before) {
        puts("pipeline: ORDER VIOLATION - EPCQ touched before staging verified");
        return UPDATE_PIPELINE_ERR_ORDER;
    }

#if PIPELINE_STAGE_ONLY
    puts("pipeline: staging-only acceptance stop; EPCQ counters unchanged");
    return UPDATE_PIPELINE_STAGED;
#endif

    /* Safety boundary: from here onward every failure leaves the record aimed
       at golden. This durable write must precede the first application erase. */
    puts("pipeline [invalidate]: point durable boot state at golden");
    state.slot = BOOT_SLOT_GOLDEN;
    state.attempts = 0u;
    state.reason = BOOT_REASON_NONE;
    if (bootstate_write(&state) != 0) {
        return UPDATE_PIPELINE_ERR_INVALIDATE;
    }

    puts("pipeline [install]: erase and program EPCQ application slot");
    result = program_application(netif, manifest->length);
    if (result != UPDATE_PIPELINE_OK) {
        return result;
    }

    puts("pipeline [verify-EPCQ]: read back logical bytes and hash");
    if (hash_application(netif, manifest->length, digest) != 0) {
        return UPDATE_PIPELINE_ERR_EPCQ_READBACK;
    }
    if (!digest_equal(digest, manifest->digest)) {
        puts("pipeline: EPCQ digest mismatch; slot remains invalid");
        return UPDATE_PIPELINE_ERR_EPCQ_READBACK;
    }

#if PIPELINE_PAUSE_BEFORE_COMMIT
    puts("fault injection: verified application held before commit");
    for (;;) {
        net_pump(netif);
    }
#endif

    puts("pipeline [commit]: slot application, attempts 0, manifest version");
    return commit(&state, manifest->version);
}

const char *update_pipeline_result_string(update_pipeline_result_t result)
{
    switch (result) {
        case UPDATE_PIPELINE_OK:                return "installed and committed";
        case UPDATE_PIPELINE_STAGED:            return "staged and verified";
        case UPDATE_PIPELINE_SKIPPED:           return "already installed and verified";
        case UPDATE_PIPELINE_ERR_ARGUMENT:      return "invalid image length or argument";
        case UPDATE_PIPELINE_ERR_POLICY:        return "version or boot-state policy refused";
        case UPDATE_PIPELINE_ERR_NETWORK_VERIFY:return "pre-write network verification failed";
        case UPDATE_PIPELINE_ERR_STAGING:       return "staging flash operation failed";
        case UPDATE_PIPELINE_ERR_STAGING_FETCH: return "staging transfer failed";
        case UPDATE_PIPELINE_ERR_STAGING_HASH:  return "staging read-back verification failed";
        case UPDATE_PIPELINE_ERR_ORDER:         return "pipeline ordering tripwire fired";
        case UPDATE_PIPELINE_ERR_INVALIDATE:    return "slot invalidation failed";
        case UPDATE_PIPELINE_ERR_EPCQ_ERASE:    return "EPCQ application erase failed";
        case UPDATE_PIPELINE_ERR_EPCQ_PROGRAM:  return "EPCQ application program failed";
        case UPDATE_PIPELINE_ERR_EPCQ_READBACK: return "EPCQ read-back verification failed";
        case UPDATE_PIPELINE_ERR_COMMIT:        return "verified slot commit failed";
        default:                                return "unknown pipeline result";
    }
}
