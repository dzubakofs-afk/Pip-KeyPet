#pragma once
/* Last reset, and the panic backtrace if the chip died. Kept in RTC memory across the reboot. */
void crash_boot(void);
void crash_stage(const char *stage);
int crash_skip_ble(void);
const char *pip_crash_text(void);
int pip_lvgl_stack_free(void); /* high water mark, bytes left; -1 if the task is not up */
void pip_lvgl_task(void *handle);
