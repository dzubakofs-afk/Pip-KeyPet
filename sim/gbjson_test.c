#include "gbjson.h"
#include "study_rx.h"
#include <stdio.h>
#include <string.h>
int main(void)
{
    char d[80], note[80];
    int add = 0, n;
    const char *mos = "\"\\u041c\\u043e\\u0441\\u043a\\u0432\\u0430, \\u0420\\u043e\\u0441\\u0441\\u0438\\u044f\"";
    const char *cloud = "\"\\u041e\\u0431\\u043b\\u0430\\u0447\\u043d\\u043e\"";
    const char *study = "\"\\u0423\\u0447\\u0451\\u0431\\u0430: \\u0442\\u0435\\u0441\\u0442\"";
    const char *grin = "\"\\uD83D\\uDE00\""; /* U+1F600 */
    if (!gb_json_str(mos, d, sizeof d) || strcmp(d, "Москва, Россия")) {
        fprintf(stderr, "city [%s]\n", d); return 1;
    }
    if (!gb_json_str(cloud, d, sizeof d) || strcmp(d, "Облачно")) {
        fprintf(stderr, "txt [%s]\n", d); return 1;
    }
    if (!gb_json_str(study, d, sizeof d) || strcmp(d, "Учёба: тест")) {
        fprintf(stderr, "study [%s]\n", d); return 1;
    }
    n = study_from_notify(d, "", note, sizeof note, &add);
    if (n < 0 || strcmp(note, "тест") || add) { fprintf(stderr, "tag [%s] n=%d\n", note, n); return 1; }
    if (gb_json_str(grin, d, sizeof d) != 4 || (unsigned char)d[0] != 0xF0 || (unsigned char)d[1] != 0x9F) {
        fprintf(stderr, "emoji %d %02x %02x\n", (int)strlen(d), (unsigned char)d[0], (unsigned char)d[1]); return 1;
    }
    if (gb_json_str("\"a\\nb\\t\\\"c\\\\\"", d, sizeof d) < 6 || d[1] != '\n' || d[3] != '\t') {
        fprintf(stderr, "esc\n"); return 1;
    }
    /* four Cyrillic letters need 8 bytes; a 6-byte buffer keeps one letter and the NUL */
    if (gb_json_str(cloud, d, 3) != 2) { fprintf(stderr, "cut %d [%s]\n", (int)strlen(d), d); return 1; }
    puts("gbjson_test ok");
    return 0;
}
