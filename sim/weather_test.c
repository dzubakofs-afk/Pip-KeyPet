#include "weather.h"
#include <stdio.h>
#include <string.h>
int main(void)
{
    const weather_disk_t *g;
    weather_disk_t copy;
    weather_clock(1);
    if (weather_apply("{\"t\":\"notify\"}")) { fprintf(stderr, "not weather\n"); return 1; }
    if (!weather_apply("{\"t\":\"weather\",\"temp\":286,\"hum\":55,\"code\":800,\"txt\":\"clear\",\"wind\":3.5,\"wdir\":90,\"loc\":\"Almaty\",\"hi\":290,\"lo\":280}")) {
        fprintf(stderr, "parse\n"); return 1;
    }
    g = weather_get();
    if (g->temp_c != 13 || g->hi_c != 17 || g->lo_c != 7 || g->hum != 55 || g->wind_x10 != 35 || g->code != 800) {
        fprintf(stderr, "fields t=%d hi=%d lo=%d hum=%d wind=%d\n", g->temp_c, g->hi_c, g->lo_c, g->hum, g->wind_x10);
        return 1;
    }
    if (strcmp(g->loc, "Almaty") || weather_kind() != WX_CLEAR || weather_feel() != FEEL_SUN || weather_stale()) {
        fprintf(stderr, "kind %d feel %d\n", weather_kind(), weather_feel()); return 1;
    }
    weather_clock(1 + 4 * 3600);
    if (!weather_stale() || weather_feel() != FEEL_NONE) { fprintf(stderr, "stale\n"); return 1; }
    if (weather_export(&copy, sizeof copy) != (int)sizeof copy) return 1;
    weather_clock(10);
    weather_apply("{\"t\":\"weather\",\"temp\":265,\"hum\":80,\"code\":601,\"txt\":\"snow\",\"wind\":1,\"wdir\":0,\"loc\":\"Astana\",\"hi\":268,\"lo\":260}");
    if (weather_feel() != FEEL_FROST) { fprintf(stderr, "frost %d\n", weather_feel()); return 1; }
    puts("weather_test ok");
    return 0;
}
