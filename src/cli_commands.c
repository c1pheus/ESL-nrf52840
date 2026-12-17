#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include "nvmc.h"

#include "cli_commands.h"
#include "colors.h"
#include "led-hsv.h"
#include "usb_cli.h"

#define MAX_WORDS       6       //Name of commands and up to 5 arguments

#define RGB_MAX         255
#define HUE_MAX         360
#define PERCENT_MAX     100

typedef bool (*command_handler_t)(char *args[]);

typedef struct
{
    const char *name;
    uint8_t args_count;
    command_handler_t handler;
} command_t;

static bool parse_number(const char *text, uint32_t max, uint32_t *value)
{
    uint32_t result = 0;

    if (*text == '\0')
    {
        return false;
    }

    for (; *text != '\0'; ++text)
    {
        if ((*text < '0') || (*text > '9'))
        {
            return false;
        }

        result = (result * 10) + (uint32_t)(*text - '0');

        if (result > max)
        {
            return false;
        }
    }

    *value = result;

    return true;
}

// returns -1 if there are too many words.
static int split_line(char *line, char *words[])
{
    int count = 0;
    char *p = line;

    while (*p != '\0')
    {
        while (*p == ' ')
        {
            *p = '\0';
            ++p;
        }

        if (*p == '\0')
        {
            break;
        }

        if (count == MAX_WORDS)
        {
            return -1;
        }

        words[count] = p;
        ++count;

        while ((*p != '\0') && (*p != ' '))
        {
            ++p;
        }
    }

    return count;
}

// 0..255 -> 0..100 with rounding. Inside the device colors are in percent.
static uint8_t byte_to_percent(uint32_t value)
{
    return (uint8_t)(((value * 100) + (RGB_MAX / 2)) / RGB_MAX);
}

static bool parse_rgb(char *args[], hsv_color_t *hsv)
{
    uint32_t red;
    uint32_t green;
    uint32_t blue;

    if (!parse_number(args[0], RGB_MAX, &red) ||
        !parse_number(args[1], RGB_MAX, &green) ||
        !parse_number(args[2], RGB_MAX, &blue))
    {
        return false;
    }

    rgb_color_t rgb;

    rgb.red = byte_to_percent(red);
    rgb.green = byte_to_percent(green);
    rgb.blue = byte_to_percent(blue);

    *hsv = rgb_to_hsv(rgb);

    return true;
}

static bool parse_hsv(char *args[], hsv_color_t *hsv)
{
    uint32_t hue;
    uint32_t saturation;
    uint32_t value;

    if (!parse_number(args[0], HUE_MAX, &hue) ||
        !parse_number(args[1], PERCENT_MAX, &saturation) ||
        !parse_number(args[2], PERCENT_MAX, &value))
    {
        return false;
    }

    hsv->hue_tenths = (uint16_t)(hue * 10);
    hsv->saturation = (uint8_t)saturation;
    hsv->value = (uint8_t)value;

    return true;
}

// Prints the error and returns false if the name is not good
static bool check_name(const char *name)
{
    if (strlen(name) > COLOR_NAME_MAX_LEN)
    {
        usb_cli_print("Colour name is too long! :( (max %u characters)\r\n",
                      (unsigned int)COLOR_NAME_MAX_LEN);
        return false;
    }

    return true;
}

static void print_colors_status(colors_status_t status, const char *name)
{
    switch (status)
    {
        case COLORS_ERR_FULL:
            usb_cli_print("Colour list is full! (max %u)\r\n",
                          (unsigned int)COLORS_MAX_COUNT);
            break;

        case COLORS_ERR_EXISTS:
            usb_cli_print("Your colour %s already exists!\r\n", name);
            break;

        case COLORS_ERR_NOT_FOUND:
            usb_cli_print("Colour %s not found!\r\n", name);
            break;

        case COLORS_ERR_FLASH:
            usb_cli_print("Failed to write colors into flash!\r\n");
            break;

        case COLORS_OK:
        default:
            break;
    }
}

// common part of all add_*_color commands
static void add_color(const char *name, hsv_color_t hsv)
{
    if (!check_name(name))
    {
        return;
    }

    colors_status_t status = colors_add(name, hsv);

    if (status == COLORS_OK)
    {
        usb_cli_print("Colour %s saved!\r\n", name);
    }
    else
    {
        print_colors_status(status, name);
    }
}
//save colour into flash after command
static void set_color(hsv_color_t hsv)
{
    hsv_set_current(hsv);

    if (!nvmc_save_color(hsv_get_current()))
    {
        usb_cli_print("can't write current colour into flash!\r\n");
    }
}
static bool cmd_rgb(char *args[])
{
    hsv_color_t hsv;

    if (!parse_rgb(args, &hsv))
    {
        return false;
    }

    set_color(hsv);
    usb_cli_print("Colour succesfuly set to R=%s G=%s B=%s\r\n", args[0], args[1], args[2]);

    return true;
}

static bool cmd_hsv(char *args[])
{
    hsv_color_t hsv;

    if (!parse_hsv(args, &hsv))
    {
        return false;
    }

    set_color(hsv);
    usb_cli_print("Colour succesfully set to H=%s S=%s V=%s\r\n", args[0], args[1], args[2]);

    return true;
}

static bool cmd_help(char *args[])
{
    (void)args;

    usb_cli_print("ESL NRF Command Module\r\n");
    usb_cli_print("List of supported commands:\r\n");
    usb_cli_print("  RGB <red> <green> <blue>   - set color, each value 0..255\r\n");
    usb_cli_print("  HSV <hue> <sat> <value>    - set color, hue 0..360, sat and value 0..100\r\n");
    usb_cli_print("  add_rgb_color <r> <g> <b> <name> - save color by name\r\n");
    usb_cli_print("  add_hsv_color <h> <s> <v> <name> - save color by name\r\n");
    usb_cli_print("  add_current_color <name>   - save current color by name\r\n");
    usb_cli_print("  del_color <name>           - delete saved color\r\n");
    usb_cli_print("  apply_color <name>         - set saved color\r\n");
    usb_cli_print("  list_colors                - show saved colors\r\n");
    usb_cli_print("  help                       - show this text :)\r\n");

    return true;
}

static bool cmd_add_rgb_color(char *args[])
{
    hsv_color_t hsv;

    if (!parse_rgb(args, &hsv))
    {
        return false;
    }

    add_color(args[3], hsv);

    return true;
}

static bool cmd_add_hsv_color(char *args[])
{
    hsv_color_t hsv;

    if (!parse_hsv(args, &hsv))
    {
        return false;
    }

    add_color(args[3], hsv);

    return true;
}

static bool cmd_add_current_color(char *args[])
{
    add_color(args[0], hsv_get_current());

    return true;
}

static bool cmd_del_color(char *args[])
{
    colors_status_t status = colors_delete(args[0]);

    if (status == COLORS_OK)
    {
        usb_cli_print("Colour %s deleted.\r\n", args[0]);
    }
    else
    {
        print_colors_status(status, args[0]);
    }

    return true;
}

static bool cmd_apply_color(char *args[])
{
    hsv_color_t hsv;
    colors_status_t status = colors_find(args[0], &hsv);

    if (status == COLORS_OK)
    {
         set_color(hsv);
        usb_cli_print("Colour %s applied!\r\n", args[0]);
    }
    else
    {
        print_colors_status(status, args[0]);
    }

    return true;
}

static bool cmd_list_colors(char *args[])
{
    (void)args;

    if (colors_count() == 0)
    {
        usb_cli_print("No saved colours :(\r\n");
        return true;
    }

    for (uint32_t i = 0; i < colors_count(); ++i)
    {
        const named_color_t *color = colors_at(i);

        usb_cli_print("%u. %s: H=%u.%u S=%u V=%u\r\n",
                      (unsigned int)(i + 1),
                      color->name,
                      (unsigned int)(color->hsv.hue_tenths / 10),
                      (unsigned int)(color->hsv.hue_tenths % 10),
                      (unsigned int)color->hsv.saturation,
                      (unsigned int)color->hsv.value);
    }

    return true;
}

static const command_t g_commands[] =
{
    {"RGB",               3, cmd_rgb},
    {"HSV",               3, cmd_hsv},
    {"help",              0, cmd_help},
    {"add_rgb_color",     4, cmd_add_rgb_color},
    {"add_hsv_color",     4, cmd_add_hsv_color},
    {"add_current_color", 1, cmd_add_current_color},
    {"del_color",         1, cmd_del_color},
    {"apply_color",       1, cmd_apply_color},
    {"list_colors",       0, cmd_list_colors},
};

#define COMMANDS_COUNT (sizeof(g_commands) / sizeof(g_commands[0]))

void cli_execute(char *line)
{
    char *words[MAX_WORDS];
    int words_count = split_line(line, words);
    if (words_count == 0)
    {
        return;
    }
    for (int i = 0; (words_count > 0) && (i < (int)COMMANDS_COUNT); ++i)
    {
//note: not case sensitive!
        if ((strcasecmp(words[0], g_commands[i].name) == 0) &&
            ((words_count - 1) == g_commands[i].args_count))
        {
            if (g_commands[i].handler(&words[1]))
            {
                return;
            }

            break;
        }
    }

    usb_cli_print("Unknown command!\r\n");
}
