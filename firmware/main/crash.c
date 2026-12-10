#include "crash.h"
#include "esp_attr.h"
#include "esp_private/panic_internal.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <string.h>

#define CRASH_MAGIC 0xC0A5C001u

RTC_NOINIT_ATTR static struct {
    uint32_t magic, n, armed;
    char text[360];
} pip_crash;

static char report[420] = "ещё не читали";
static TaskHandle_t lvgl_h;

static const char *reason_name(esp_reset_reason_t r)
{
    switch (r) {
    case ESP_RST_POWERON: return "питание";
    case ESP_RST_PANIC: return "паника";
    case ESP_RST_INT_WDT: return "сторож прерываний";
    case ESP_RST_TASK_WDT: return "сторож задач";
    case ESP_RST_WDT: return "сторож";
    case ESP_RST_BROWNOUT: return "просадка питания";
    case ESP_RST_SW: return "перезапуск";
    case ESP_RST_DEEPSLEEP: return "глубокий сон";
    case ESP_RST_USB: return "usb";
    default: return "неизвестно";
    }
}

static int crashed(esp_reset_reason_t r)
{
    return r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT || r == ESP_RST_BROWNOUT;
}

void crash_boot(void)
{
    esp_reset_reason_t r = esp_reset_reason();
    if (pip_crash.magic == CRASH_MAGIC && pip_crash.text[0] && crashed(r))
        snprintf(report, sizeof report, "%s:%s", reason_name(r), pip_crash.text);
    else
        snprintf(report, sizeof report, "%s", reason_name(r));
    pip_crash.armed = 1; /* the next panic overwrites the backtrace */
}

const char *pip_crash_text(void) { return report; }
void pip_lvgl_task(void *handle) { lvgl_h = handle; }
int pip_lvgl_stack_free(void)
{
    return lvgl_h ? (int)(uxTaskGetStackHighWaterMark(lvgl_h) * sizeof(StackType_t)) : -1;
}

/* Called once per frame while the panic handler prints the backtrace. Also keep the UART line. */
void esp_eh_frame_generated_step(uint32_t pc, uint32_t sp)
{
    char piece[20];
    int k;
    if (pip_crash.magic != CRASH_MAGIC || pip_crash.armed) {
        pip_crash.magic = CRASH_MAGIC;
        pip_crash.n = 0;
        pip_crash.text[0] = 0;
        pip_crash.armed = 0;
    }
    k = snprintf(piece, sizeof piece, " 0x%08x", (unsigned)pc);
    if (k > 0 && pip_crash.n + (unsigned)k < sizeof pip_crash.text) {
        memcpy(pip_crash.text + pip_crash.n, piece, (size_t)k);
        pip_crash.n += (unsigned)k;
        pip_crash.text[pip_crash.n] = 0;
    }
    panic_print_str(" 0x");
    panic_print_hex((int)pc);
    panic_print_str(":0x");
    panic_print_hex((int)sp);
}
