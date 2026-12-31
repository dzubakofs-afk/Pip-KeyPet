/* What the board glue in main.c shares with ble.c. */
#pragma once
#include <stdbool.h>

void ui_lock(void);   /* LVGL is not thread-safe: every touch of the UI from another task goes inside */
void ui_unlock(void);
extern int tz_min;    /* local time zone, minutes east of UTC; the iPhone sets it */

void settings_save_later(void);
void settings_ui_later(int theme, int menu); /* restyle on the LVGL task, not on the Bluetooth command task */
void ble_start(void); /* the iPhone link: ANCS notifications and calls, AMS music, CTS time */
void ble_hold(int err); /* Bluetooth stays off; the screen shows the error */
void ble_quiet(bool quiet); /* every link down and no advertising (saving energy while asleep); false: back on air */
void batlog_dump(void (*out)(const char *)); /* the battery log as "@B seq uptime_s mV % flags lit%" rows, then "@B end" */
void batlog_clear(void);

void debug_start(void);
void settings_save(void);       /* power, features, brightness, privacy, phone os into NVS */
void settings_factory(void);     /* screen and sound settings back to the defaults; the pet and the bonds stay */
void ble_nus_send(const char *s); /* Nordic UART line to the companion (or Gadgetbridge) */
void ble_doze(bool asleep); /* slower advertising and a longer connection interval while the screen is dark */
void piplink_line(const char *line); /* a "P1 {json}" command from that link */
void piplink_note(const char *mood, const char *react, int bat, int charging); /* snapshot only */
void piplink_flush(void); /* send a change, from the UI task, not from the sensor task */
void settings_bright(int pct);  /* the panel's full brightness, 10..100 */
int settings_brightness(void);
void debug_line(char *line);              /* a command line from the BLE debug link (queued for the debug task) */
bool ble_debug_on(void);
void ble_debug_send(const char *s, int n); /* to the BLE debug page */
 /* the USB debug link: status out, commands in (tools/pipdebug.py) */
bool board_dark(void);   /* the glass is off: the debug task may sleep unless a USB host is on the port */
bool board_usb(void);    /* VBUS on the charger: a cable is in, serial or just power */
void board_nudge(void);  /* screen, USB or a debug command: wake the sleeping board tasks */
void board_find_flash(void); /* pulse the glass while Pip is being searched for; does not wait for the panel */
void board_find_flash_stop(void); /* touch or the end of the search: restore the saved brightness */
void debug_nudge(void);
