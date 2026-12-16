#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "led-hsv.h"

#define COLORS_MAX_COUNT    10
#define COLOR_NAME_MAX_LEN  15

typedef struct
{
    char name[COLOR_NAME_MAX_LEN + 1];
    hsv_color_t hsv;
} named_color_t;

typedef enum
{
    COLORS_OK = 0,
    COLORS_ERR_FULL,
    COLORS_ERR_EXISTS,
    COLORS_ERR_NOT_FOUND,
    COLORS_ERR_FLASH
} colors_status_t;


void colors_init(void);

colors_status_t colors_add(const char *name, hsv_color_t hsv);

colors_status_t colors_delete(const char *name);

colors_status_t colors_find(const char *name, hsv_color_t *hsv);

uint32_t colors_count(void);

const named_color_t *colors_at(uint32_t index);
