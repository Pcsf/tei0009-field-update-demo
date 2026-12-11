#ifndef TEI0009_UPDATE_PIPELINE_H
#define TEI0009_UPDATE_PIPELINE_H

#include "lwip/ip_addr.h"
#include "lwip/netif.h"
#include "manifest.h"

typedef enum {
    UPDATE_PIPELINE_OK = 0,
    UPDATE_PIPELINE_STAGED,
    UPDATE_PIPELINE_SKIPPED,
    UPDATE_PIPELINE_ERR_ARGUMENT,
    UPDATE_PIPELINE_ERR_POLICY,
    UPDATE_PIPELINE_ERR_NETWORK_VERIFY,
    UPDATE_PIPELINE_ERR_STAGING,
    UPDATE_PIPELINE_ERR_STAGING_FETCH,
    UPDATE_PIPELINE_ERR_STAGING_HASH,
    UPDATE_PIPELINE_ERR_ORDER,
    UPDATE_PIPELINE_ERR_INVALIDATE,
    UPDATE_PIPELINE_ERR_EPCQ_ERASE,
    UPDATE_PIPELINE_ERR_EPCQ_PROGRAM,
    UPDATE_PIPELINE_ERR_EPCQ_READBACK,
    UPDATE_PIPELINE_ERR_COMMIT
} update_pipeline_result_t;

update_pipeline_result_t update_pipeline_run(struct netif *netif,
                                             const ip_addr_t *server,
                                             const manifest_t *manifest,
                                             int force);
const char *update_pipeline_result_string(update_pipeline_result_t result);

#endif
