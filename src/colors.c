#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "colors.h"
#include "nvmc.h"

// The whole table is stored in flash as one block
typedef struct
{
    uint32_t count;
    named_color_t items[COLORS_MAX_COUNT];
} color_table_t;

_Static_assert((sizeof(color_table_t) % 4) == 0,
               "flash is written by 32-bit words");

static color_table_t g_table;

static int find_index(const char *name)
{
    for (uint32_t i = 0; i < g_table.count; ++i)
    {
        if (strcmp(g_table.items[i].name, name) == 0)
        {
            return (int)i;
        }
    }

    return -1;
}

static colors_status_t save_table(void)
{
    if (!nvmc_save_blob(&g_table, sizeof(g_table)))
    {
        return COLORS_ERR_FLASH;
    }

    return COLORS_OK;
}

void colors_init(void)
{
    if (!nvmc_load_blob(&g_table, sizeof(g_table)) ||
        (g_table.count > COLORS_MAX_COUNT))
    {
        memset(&g_table, 0, sizeof(g_table));
        return;
    }

    //names must always be terminated, even if flash contains garbage
    for (uint32_t i = 0; i < g_table.count; ++i)
    {
        g_table.items[i].name[COLOR_NAME_MAX_LEN] = '\0';
    }
}

colors_status_t colors_add(const char *name, hsv_color_t hsv)
{
    if (find_index(name) >= 0)
    {
        return COLORS_ERR_EXISTS;
    }

    if (g_table.count >= COLORS_MAX_COUNT)
    {
        return COLORS_ERR_FULL;
    }

    named_color_t *item = &g_table.items[g_table.count];

    memset(item, 0, sizeof(*item));
    strncpy(item->name, name, COLOR_NAME_MAX_LEN);
    item->hsv = hsv;
    ++g_table.count;

    return save_table();
}

colors_status_t colors_delete(const char *name)
{
    int index = find_index(name);

    if (index < 0)
    {
        return COLORS_ERR_NOT_FOUND;
    }

    //move the next colors one position back
    for (uint32_t i = (uint32_t)index; (i + 1) < g_table.count; ++i)
    {
        g_table.items[i] = g_table.items[i + 1];
    }

    --g_table.count;
    memset(&g_table.items[g_table.count], 0, sizeof(g_table.items[0]));

    return save_table();
}

colors_status_t colors_find(const char *name, hsv_color_t *hsv)
{
    int index = find_index(name);

    if (index < 0)
    {
        return COLORS_ERR_NOT_FOUND;
    }

    *hsv = g_table.items[index].hsv;

    return COLORS_OK;
}

uint32_t colors_count(void)
{
    return g_table.count;
}

const named_color_t *colors_at(uint32_t index)
{
    if (index >= g_table.count)
    {
        return NULL;
    }

    return &g_table.items[index];
}
