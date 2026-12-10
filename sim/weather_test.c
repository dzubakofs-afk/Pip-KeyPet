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
    weather_clock(20);
    if (!weather_apply("{\"t\":\"weather\",\"temp\":267,\"hum\":91,\"code\":804,\"txt\":\"\\u041e\\u0431\\u043b\\u0430\\u0447\\u043d\\u043e\",\"wind\":4.6,\"wdir\":20,\"loc\":\"\\u041c\\u043e\\u0441\\u043a\\u0432\\u0430, \\u0420\\u043e\\u0441\\u0441\\u0438\\u044f\",\"hi\":268,\"lo\":264}"))
        return 1;
    g = weather_get();
    if (g->temp_c != -6 || strcmp(g->loc, "Москва, Россия") || strcmp(g->txt, "Облачно")) {
        fprintf(stderr, "esc t=%d loc=%s txt=%s\n", g->temp_c, g->loc, g->txt); return 1;
    }
    if (weather_is_rain()) { fprintf(stderr, "cloud is not rain\n"); return 1; }
    weather_clock(200000);
    weather_apply("{\"t\":\"weather\",\"temp\":290,\"hum\":80,\"code\":500,\"txt\":\"rain\",\"wind\":1,\"wdir\":0,\"loc\":\"A\",\"hi\":291,\"lo\":288}");
    if (!weather_is_rain()) { fprintf(stderr, "500\n"); return 1; }
    weather_apply("{\"t\":\"weather\",\"temp\":290,\"hum\":80,\"code\":301,\"txt\":\"drizzle\",\"wind\":1,\"wdir\":0,\"loc\":\"A\",\"hi\":291,\"lo\":288}");
    if (!weather_is_rain()) { fprintf(stderr, "301\n"); return 1; }
    weather_apply("{\"t\":\"weather\",\"temp\":290,\"hum\":80,\"code\":211,\"txt\":\"thunder\",\"wind\":1,\"wdir\":0,\"loc\":\"A\",\"hi\":291,\"lo\":288}");
    if (!weather_is_rain()) { fprintf(stderr, "211\n"); return 1; }
    weather_apply("{\"t\":\"weather\",\"temp\":265,\"hum\":80,\"code\":601,\"txt\":\"rain\",\"wind\":1,\"wdir\":0,\"loc\":\"A\",\"hi\":268,\"lo\":260}");
    if (weather_is_rain()) { fprintf(stderr, "snow blocked\n"); return 1; }
    weather_apply("{\"t\":\"weather\",\"temp\":270,\"hum\":80,\"code\":0,\"txt\":\"морось\",\"wind\":1,\"wdir\":0,\"loc\":\"A\",\"hi\":271,\"lo\":268}");
    if (!weather_is_rain()) { fprintf(stderr, "text\n"); return 1; }
    weather_clock(200000 + 4 * 3600);
    if (weather_is_rain()) { fprintf(stderr, "stale rain\n"); return 1; }
    puts("weather_test ok");
    return 0;
}
