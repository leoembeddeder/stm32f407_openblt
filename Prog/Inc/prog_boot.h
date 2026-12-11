#ifndef PROG_BOOT_H
#define PROG_BOOT_H

#include <stdint.h>

void ProgBootComInit(void);
void ProgBootComCheckActivationRequest(void);
void ProgBootActivate(void);

#endif /* PROG_BOOT_H */
