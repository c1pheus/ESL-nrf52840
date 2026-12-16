#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "led-hsv.h"

bool nvmc_load_color(hsv_color_t *color);


bool nvmc_save_color(hsv_color_t color);

// Second flash page: stores one block of data as is.
// size must be a multiple of 4 and must fit into the page.
bool nvmc_load_blob(void *data, uint32_t size);

bool nvmc_save_blob(const void *data, uint32_t size);
