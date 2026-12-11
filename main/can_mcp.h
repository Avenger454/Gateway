#pragma once
#include <stdbool.h>
#include "esp_err.h"
esp_err_t can_mcp_init(void);
void can_mcp_poll(void);
void can_mcp_report(void);
void can_mcp_regs(void);
void can_mcp_set_log(bool enabled);
