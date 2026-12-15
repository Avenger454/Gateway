#pragma once
#include "driver/i2c_master.h"
#include <stdbool.h>
bool settings_rate_valid(unsigned rate);
esp_err_t settings_load(i2c_master_bus_handle_t bus,unsigned *rate);
esp_err_t settings_save(unsigned rate);

esp_err_t settings_load_mcp(i2c_master_bus_handle_t bus,unsigned rates[2]);
esp_err_t settings_save_mcp(const unsigned rates[2]);

esp_err_t settings_load_timing(unsigned *profile,unsigned *sjw);
esp_err_t settings_save_timing(unsigned profile,unsigned sjw);
