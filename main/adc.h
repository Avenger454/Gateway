#pragma once
#include "driver/i2c_master.h"
esp_err_t adc_init(i2c_master_bus_handle_t bus);
esp_err_t adc_read(unsigned channel, double *volts);
