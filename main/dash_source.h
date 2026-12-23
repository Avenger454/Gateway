#pragma once
#include "dash_can.h"
#include "telemetry.h"
/* Only normalized CAN2 observations; no CAN1/3 fallback or real accounting. */
dash_values_t dash_source_dynamics(const telemetry_t *ms3,int64_t now);
dash_values_t dash_source_distance(dash_kind_t kind,bool valid,uint64_t distance_mm);
