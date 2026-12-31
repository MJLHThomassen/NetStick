// The mock stick has one task, so it doesn't have to wait for others.
#pragma once

#define portMAX_DELAY     0
#define pdMS_TO_TICKS(MS) (MS)
