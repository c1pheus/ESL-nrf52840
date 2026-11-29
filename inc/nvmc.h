#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "led-hsv.h"

bool nvmc_load_color(hsv_color_t *color);


bool nvmc_save_color(hsv_color_t color);
