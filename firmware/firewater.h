#ifndef ATK_FIREWATER_H
#define ATK_FIREWATER_H

#include <stdbool.h>

/* 下列接口均由前台调用。 */
void firewater_command(const char *mode);
bool firewater_active(void);
void firewater_poll(void);

#endif
