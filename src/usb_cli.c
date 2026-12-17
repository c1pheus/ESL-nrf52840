#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "sdk_config.h"

#if ESTC_USB_CLI_ENABLED

#include "app_error.h"
#include "app_usbd.h"
#include "nrf_drv_clock.h"
#include "nrf_drv_usbd.h"
#include "nrf_cli_cdc_acm.h"

#include "cli_commands.h"
#include "colors.h"
#include "usb_cli.h"

#define PROMPT              "> "

#define LINE_SIZE           64      //longest command + null determinant. Longest command is like add_rgb_color 255 255 255, so we have a reserve here
#define RX_CHUNK_SIZE       64
#define ECHO_SIZE           (RX_CHUNK_SIZE * 3)     //backspace is echoed as 3 characters
#define TX_CHUNK_SIZE       64      //one USB packet
#define PRINT_SIZE          128
#define TX_RETRY_COUNT      200000  //If TX/RX of usb is busy we'll wait TX_RETRY_COUNT ms'

#define KEY_BACKSPACE       0x08 //codes of picocom
#define KEY_DELETE          0x7F //codes of picocom
//SDK transport here
NRF_CLI_CDC_ACM_DEF(g_transport);

static nrf_cli_transport_t const *const g_cli = &g_transport.transport;

static char g_line[LINE_SIZE];
static uint8_t g_line_length = 0;
static bool g_line_overflow = false;
static bool g_skip_lf = false;

static char g_echo[ECHO_SIZE];
static size_t g_echo_length = 0;


static void usbd_event_handler(app_usbd_event_type_t event)
{
    switch (event)
    {
        case APP_USBD_EVT_STOPPED:
            app_usbd_disable();
            break;

        case APP_USBD_EVT_POWER_DETECTED:
            if (!nrf_drv_usbd_is_enabled())
            {
                app_usbd_enable();
            }
            break;

        case APP_USBD_EVT_POWER_REMOVED:
            app_usbd_stop();
            break;

        case APP_USBD_EVT_POWER_READY:
            app_usbd_start();
            break;

        default:
            break;
    }
}
static void transport_event_handler(nrf_cli_transport_evt_t event, void *context)
{
    (void)event;
    (void)context;
}
//!!!!!!!!! VERY VERY IMPOTANT we need to initializes the USB BEFORE log_init().
void usb_cli_init(void)
{
    static const app_usbd_config_t usbd_config =
    {
        .ev_state_proc = usbd_event_handler
    };

    //the USB  needs the clock driver
    ret_code_t err_code = nrf_drv_clock_init();

    if (err_code != NRF_ERROR_MODULE_ALREADY_INITIALIZED)
    {
        APP_ERROR_CHECK(err_code);
    }

    APP_ERROR_CHECK(app_usbd_init(&usbd_config));
}

void usb_cli_start(void)
{
    colors_init();

    APP_ERROR_CHECK(g_cli->p_api->init(g_cli, NULL, transport_event_handler, NULL));

    //the log has already added its port, so the CLI becomes the second one
    app_usbd_class_inst_t const *cli_class = app_usbd_cdc_acm_class_inst_get(&nrf_cli_cdc_acm);

    APP_ERROR_CHECK(app_usbd_class_append(cli_class));

    //USB is enabled and started from usbd_event_handler() when the cable is connected
    APP_ERROR_CHECK(app_usbd_power_events_enable());
}


static void tx_write_chunk(const char *data, size_t length)
{
    /* USB reads the data after write() returned, so the buffer must not change
     * until the transfer is done. Two buffers are used one after another:
     * the next write() is accepted only when the previous transfer is finished. */
    static char buffers[2][TX_CHUNK_SIZE];
    static uint8_t current = 0;

    char *buffer = buffers[current];
    size_t written = 0;

    memcpy(buffer, data, length);
    current ^= 1;

    for (uint32_t i = 0; (written == 0) && (i < TX_RETRY_COUNT); ++i)
    {
        //USB events (including "transfer is done") are handled here, not in interrupts
        while (app_usbd_event_queue_process())
        {
        }

        if (g_cli->p_api->write(g_cli, buffer, length, &written) != NRF_SUCCESS)
        {
            return;
        }
    }
}

static void tx_write(const char *data, size_t length)
{
    while (length > 0)
    {
        size_t chunk = (length > TX_CHUNK_SIZE) ? TX_CHUNK_SIZE : length;

        tx_write_chunk(data, chunk);

        data += chunk;
        length -= chunk;
    }
}

void usb_cli_print(const char *format, ...)
{
    char text[PRINT_SIZE];
    va_list args;

    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);

    tx_write(text, strlen(text));
}


static void echo_add(char symbol)
{
    g_echo[g_echo_length] = symbol;
    ++g_echo_length;
}

static void echo_flush(void)
{
    tx_write(g_echo, g_echo_length);
    g_echo_length = 0;
}

static void end_of_line(void)
{
    echo_add('\r');
    echo_add('\n');
    echo_flush();

    if (g_line_overflow)
    {
        usb_cli_print("Unknown command!\r\n");
    }
    else
    {
        g_line[g_line_length] = '\0';
        cli_execute(g_line);
    }

    g_line_length = 0;
    g_line_overflow = false;

    usb_cli_print(PROMPT);
}

static void backspace(void)
{
    if (g_line_length > 0)
    {
        --g_line_length;

        //move the cursor back, erase the symbol with a space, move back again
        echo_add('\b');
        echo_add(' ');
        echo_add('\b');
    }
}

static void handle_byte(uint8_t byte)
{
    if ((byte == '\r') || (byte == '\n'))
    {
        bool second_part_of_enter = (byte == '\n') && g_skip_lf;

        g_skip_lf = (byte == '\r');

        if (!second_part_of_enter)
        {
            end_of_line();
        }

        return;
    }

    g_skip_lf = false;

    if ((byte == KEY_BACKSPACE) || (byte == KEY_DELETE))
    {
        backspace();
    }
    else if ((byte >= ' ') && (byte <= '~'))
    {
        if (g_line_length < (LINE_SIZE - 1))
        {
            g_line[g_line_length] = (char)byte;
            ++g_line_length;
            echo_add((char)byte);
        }
        else
        {
            g_line_overflow = true;
        }
    }
    //all other bytes (escape sequences, Ctrl+key, non-ASCII) are ignored
}

void usb_cli_process(void)
{
    uint8_t rx[RX_CHUNK_SIZE];
    size_t count;

    while (app_usbd_event_queue_process())
    {
    }

    do
    {
        count = 0;

        if (g_cli->p_api->read(g_cli, rx, sizeof(rx), &count) != NRF_SUCCESS)
        {
            return;
        }

        for (size_t i = 0; i < count; ++i)
        {
            handle_byte(rx[i]);
        }

        echo_flush();
    }
    while (count == sizeof(rx));
}

#endif
