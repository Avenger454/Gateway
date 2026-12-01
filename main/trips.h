#pragma once
#include "storage.h"
typedef struct { totals_t baseline[2]; } trips_t;
esp_err_t trips_init(i2c_master_bus_handle_t bus);
esp_err_t trips_load(trips_t *t,const totals_t *current);
esp_err_t trips_save(const trips_t *t);
esp_err_t trips_reset(trips_t *t,unsigned index,const totals_t *current);
totals_t trips_value(const trips_t *t,unsigned index,const totals_t *current);

esp_err_t trips_recover(trips_t *t,const totals_t *current);
