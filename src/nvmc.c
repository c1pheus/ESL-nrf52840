#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "nrfx_nvmc.h"
#include "nvmc.h"

//i think that a first avaliable adress in flash
#define NVMC_STORAGE_ADDR   0x000D0000
#define NVMC_PAGE_SIZE      4096

/* hsv_color_t is exactly one 32-bit word, so it is written to flash as is.
 * The page is used as a log: every save goes to the next erased word and the
 * page is erased only when it is full (once per 1024 saves). */
#define RECORD_COUNT        (NVMC_PAGE_SIZE / sizeof(hsv_color_t))
#define ERASED_WORD         0xFFFFFFFF
#define HEADER_MAGIC        0x48535631      //our magic word which is header for our flash-written HSV
#define FIRST_SLOT          1

static const hsv_color_t *const g_page = (const hsv_color_t *)NVMC_STORAGE_ADDR;
static const uint32_t *const g_header = (const uint32_t *)NVMC_STORAGE_ADDR;

static bool         g_scanned   = false;
static bool         g_have_last = false;
static hsv_color_t  g_last;
static uint32_t     g_free_slot = 0;

static bool is_valid(const hsv_color_t *c)
{
    return (c->hue_tenths <= 3600) &&
           (c->saturation <= 100) &&
           (c->value <= 100);
}

static bool is_erased(const hsv_color_t *c)
{
    uint32_t word;

    memcpy(&word, c, sizeof(word));

    return word == ERASED_WORD;
}

static bool flash_erase_page(void)
{
    if (nrfx_nvmc_page_erase(NVMC_STORAGE_ADDR) != NRFX_SUCCESS)
    {
        return false;
    }

    while (!nrfx_nvmc_write_done_check())
    {
    }

    return true;
}

static void flash_write_word(uint32_t slot, uint32_t word)
{
    nrfx_nvmc_word_write(NVMC_STORAGE_ADDR + slot * sizeof(uint32_t), word);

    while (!nrfx_nvmc_write_done_check())
    {
    }
}
static void flash_write_color(uint32_t slot, hsv_color_t color)
{
    uint32_t word;

    memcpy(&word, &color, sizeof(word));

    flash_write_word(slot, word);
}

static void scan_page(void)
{
    g_have_last = false;
    g_free_slot = RECORD_COUNT;
    g_scanned = true;

    if (*g_header != HEADER_MAGIC)
    {
        return;
    }

    for (uint32_t slot = FIRST_SLOT; slot < RECORD_COUNT; ++slot)
    {
        if (is_erased(&g_page[slot]))
        {
            g_free_slot = slot;
            break;
        }

        if (is_valid(&g_page[slot]))
        {
            g_last = g_page[slot];
            g_have_last = true;
        }
    }
}

bool nvmc_load_color(hsv_color_t *color)
{
    if (!g_scanned)
    {
        scan_page();
    }

    if (g_have_last && (color != NULL))
    {
        *color = g_last;
    }

    return g_have_last;
}

bool nvmc_save_color(hsv_color_t color)
{
    if (!g_scanned)
    {
        scan_page();
    }

    //IF THE COLOUR ARE SAME DO NOTHING
    if (g_have_last && (memcmp(&g_last, &color, sizeof(color)) == 0))
    {
        return false;
    }

   //if the page is full, erasing it!
    if ((*g_header != HEADER_MAGIC) || (g_free_slot >= RECORD_COUNT))
    {
        if (!flash_erase_page())
        {
            return false;
        }

        flash_write_word(0, HEADER_MAGIC);
        g_free_slot = FIRST_SLOT;
    }

    flash_write_color(g_free_slot, color);

    if (memcmp(&g_page[g_free_slot], &color, sizeof(color)) != 0)
    {
        scan_page();
        return false;
    }

    g_last = color;
    g_have_last = true;
    ++g_free_slot;

    return true;
}
