#include "crash.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_private/panic_internal.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <string.h>

#define CRASH_MAGIC 0xC0A5C002u

RTC_NOINIT_ATTR static struct {
    uint32_t magic, n, armed;
    uint32_t crashes, heap, dma, big;
    char stage[16], task[16], reason[16];
    char text[280];
} pip_crash;

static char report[420] = "ещё не читали";
static TaskHandle_t lvgl_h;
static int skip_ble;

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

static void rtc_ready(void)
{
    if (pip_crash.magic == CRASH_MAGIC) return;
    memset(&pip_crash, 0, sizeof pip_crash);
    pip_crash.magic = CRASH_MAGIC;
    pip_crash.armed = 1;
}

void crash_stage(const char *stage)
{
    rtc_ready();
    snprintf(pip_crash.stage, sizeof pip_crash.stage, "%s", stage ? stage : "");
    pip_crash.heap = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    pip_crash.dma = heap_caps_get_free_size(MALLOC_CAP_DMA);
    pip_crash.big = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
    const char *name = pcTaskGetName(NULL);
    snprintf(pip_crash.task, sizeof pip_crash.task, "%s", name ? name : "");
}

void crash_boot(void)
{
    rtc_ready();
    esp_reset_reason_t r = esp_reset_reason();
    skip_ble = 0;
    /* 1.6.5 only skipped BLE when the stage began with "ble". This crash happened on stage "face",
       before the deferred start, so the guard never armed. Any panic before "run" skips BLE once. */
    if (crashed(r) && strcmp(pip_crash.stage, "run") && strcmp(pip_crash.stage, "nobic")) {
        skip_ble = 1;
        pip_crash.crashes++;
    } else if (r == ESP_RST_POWERON) {
        pip_crash.crashes = 0;
    }
    if (crashed(r) && pip_crash.text[0])
        snprintf(report, sizeof report, "%s %s %s ram %u dma %u блок %u%s%s",
                 reason_name(r), pip_crash.stage[0] ? pip_crash.stage : "-",
                 pip_crash.task[0] ? pip_crash.task : "-",
                 (unsigned)pip_crash.heap, (unsigned)pip_crash.dma, (unsigned)pip_crash.big,
                 pip_crash.text[0] ? " " : "", pip_crash.text);
    else
        snprintf(report, sizeof report, "%s", reason_name(r));
    ESP_LOGW("crash", "прошлый сбой: %s", report);
    pip_crash.armed = 1;
    crash_stage("boot");
}

int crash_skip_ble(void) { return skip_ble; }
const char *pip_crash_text(void) { return report; }
void pip_lvgl_task(void *handle) { lvgl_h = handle; }
int pip_lvgl_stack_free(void)
{
    return lvgl_h ? (int)(uxTaskGetStackHighWaterMark(lvgl_h) * sizeof(StackType_t)) : -1;
}

void esp_eh_frame_generated_step(uint32_t pc, uint32_t sp)
{
    char piece[20];
    int k;
    rtc_ready();
    if (pip_crash.armed) {
        pip_crash.n = 0;
        pip_crash.text[0] = 0;
        pip_crash.armed = 0;
        pip_crash.heap = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
        pip_crash.dma = heap_caps_get_free_size(MALLOC_CAP_DMA);
        pip_crash.big = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
        const char *name = pcTaskGetName(NULL);
        snprintf(pip_crash.task, sizeof pip_crash.task, "%s", name ? name : "");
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
