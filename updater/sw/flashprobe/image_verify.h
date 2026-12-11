#ifndef TEI0009_IMAGE_VERIFY_H
#define TEI0009_IMAGE_VERIFY_H

#include "lwip/ip_addr.h"
#include "lwip/netif.h"
#include "manifest.h"

typedef enum {
    IMAGE_VERIFY_OK = 0,
    IMAGE_VERIFY_ERR_FETCH,
    IMAGE_VERIFY_ERR_LENGTH,
    IMAGE_VERIFY_ERR_DIGEST
} image_verify_result_t;

/* Stream one TFTP file through SHA-256. This module has no flash dependency;
   callers cannot write anything before it returns IMAGE_VERIFY_OK. */
image_verify_result_t image_verify_tftp(struct netif *netif,
                                        const ip_addr_t *server,
                                        const char *filename,
                                        const manifest_t *manifest);
const char *image_verify_result_str(image_verify_result_t result);

#endif
