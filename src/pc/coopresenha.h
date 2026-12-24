#pragma once
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
void coopresenha_init(void);
void coopresenha_open(void);
void coopresenha_close(void);
void coopresenha_shutdown(void);
void coopresenha_disconnect(void);
bool coopresenha_is_connected(void);
const char* coopresenha_get_status(void);
void coopresenha_update(void);
#ifdef __cplusplus
}
#endif
