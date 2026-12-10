/* Edge-ring menu: which icon sits at the top, and where each one sits on the circle.
   0 radians is the top, angles grow clockwise. No LVGL, so the sim can test the snap. */
#pragma once

int ring_focus(float pos, int n);                 /* nearest item, wrapping */
float ring_angle(int i, float pos, int n);        /* radians from the top */
