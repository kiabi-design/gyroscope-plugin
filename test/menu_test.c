// Host-side test for the in-game menu logic (no PS4 needed).
// Build & run: make test
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "gyro.h"
#include "menu.h"
#include "pad.h"
#include "platform.h"

// ---- platform stubs ----
static uint32_t g_now = 1000;
static int g_notify_count = 0;
static char g_last_notify[512];
static int g_lightbar_calls = 0;
uint32_t platform_time_ms(void) { return g_now; }
void platform_notify(const char* m) {
    g_notify_count++;
    snprintf(g_last_notify, sizeof(g_last_notify), "%s", m);
    printf("  [toast] %s\n", m);
}
void platform_set_lightbar(int32_t h, uint8_t r, uint8_t g, uint8_t b) { (void)h; (void)r; (void)g; (void)b; g_lightbar_calls++; }

#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); exit(1); } } while (0)

static ScePadData feed(uint32_t buttons, int ms, int* consumed_out) {
    ScePadData d;
    memset(&d, 0, sizeof(d));
    d.connected = true;
    d.buttons = buttons;
    d.leftStick.x = d.leftStick.y = 200;
    d.rightStick.x = d.rightStick.y = 90;
    d.analogButtons.l2 = 255;
    g_now += ms;
    gyro_process_sample(0, &d);
    (void)consumed_out;
    return d;
}

static int is_neutral(const ScePadData* d) {
    return d->buttons == 0 && d->leftStick.x == 128 && d->rightStick.y == 128 && d->analogButtons.l2 == 0;
}

static void tap(uint32_t b) { feed(b, 16, NULL); feed(0, 16, NULL); }

int main(void) {
    const char* path = "/tmp/gyroaim_test.ini";
    // original file WITHOUT trailing newline, with comment + per-title section
    FILE* f = fopen(path, "w");
    fputs("[default]\nSensitivityH = 1.0\nInvertX = true\n; comment\n[CUSA00001]\nSensitivityV = 2.0\nGainRates_H = 0.02 0.05 0.15\nGainValues_H = 80 55 40", f);
    fclose(f);

    GyroProfile p;
    gyro_profile_set_defaults(&p);
    CHECK(gyro_profile_load(path, "CUSA00001", &p));
    CHECK(p.gain_count_h == 3);       // last line w/o newline still parsed
    CHECK(fabsf(p.sensitivity_v - 2.0f) < 1e-6f);
    gyro_state_init(&p);
    menu_init(path, "CUSA00001");

    // second read of the same file must also keep the last line (eof_hack bug)
    GyroProfile p2; gyro_profile_set_defaults(&p2);
    CHECK(gyro_profile_load(path, "CUSA00001", &p2));
    CHECK(p2.gain_count_h == 3);

    // 1. Normal play: game sees data untouched (uncalibrated -> returns early but pad untouched except gyro)
    ScePadData d = feed(SCE_PAD_BUTTON_CROSS, 16, NULL);
    CHECK(d.buttons == SCE_PAD_BUTTON_CROSS && !menu_is_open());

    // 2. Open with R1 + LEFT
    feed(SCE_PAD_BUTTON_R1, 16, NULL);
    d = feed(SCE_PAD_BUTTON_R1 | SCE_PAD_BUTTON_LEFT, 16, NULL);
    CHECK(menu_is_open());
    CHECK(is_neutral(&d));
    int n_after_open = g_notify_count;
    CHECK(n_after_open >= 1);

    // 3. Combo still held must NOT immediately change values (LEFT is held from opening)
    for (int i = 0; i < 100; i++) d = feed(SCE_PAD_BUTTON_R1 | SCE_PAD_BUTTON_LEFT, 16, NULL);
    CHECK(gyro_get_profile().invert_x == p.invert_x);
    CHECK(is_neutral(&d));
    feed(0, 16, NULL);

    // 4. Item 0 = Gyro aim (bool). Down x2 -> Invert Y; toggle with CROSS
    bool before_inv_y = gyro_get_profile().invert_y;
    tap(SCE_PAD_BUTTON_DOWN); tap(SCE_PAD_BUTTON_DOWN);
    tap(SCE_PAD_BUTTON_CROSS);
    CHECK(gyro_get_profile().invert_y == !before_inv_y);

    // 5. Down -> Speed horizontal; RIGHT x3 -> +0.15
    tap(SCE_PAD_BUTTON_DOWN);
    float h0 = gyro_get_profile().sensitivity_h;
    tap(SCE_PAD_BUTTON_RIGHT); tap(SCE_PAD_BUTTON_RIGHT); tap(SCE_PAD_BUTTON_RIGHT);
    CHECK(fabsf(gyro_get_profile().sensitivity_h - (h0 + 0.15f)) < 1e-4f);

    // 6. Hold RIGHT 3 seconds -> auto-repeat increments, clamped at 5.0
    d = feed(SCE_PAD_BUTTON_RIGHT, 16, NULL);
    for (int i = 0; i < 190; i++) d = feed(SCE_PAD_BUTTON_RIGHT, 16, NULL);
    feed(0, 16, NULL);
    CHECK(gyro_get_profile().sensitivity_h > h0 + 1.0f);
    CHECK(gyro_get_profile().sensitivity_h <= 5.0001f);

    // 7. Notification throttling: far fewer toasts than samples
    printf("toasts so far: %d\n", g_notify_count);
    CHECK(g_notify_count < 60);

    // 8. CROSS on a float resets to default (1.0)
    tap(SCE_PAD_BUTTON_CROSS);
    CHECK(fabsf(gyro_get_profile().sensitivity_h - 1.0f) < 1e-4f);

    // 9. Speed vertical -> 0.5 then save for this game
    tap(SCE_PAD_BUTTON_DOWN);
    for (int i = 0; i < 60; i++) tap(SCE_PAD_BUTTON_LEFT);   // clamps at min 0.05
    CHECK(fabsf(gyro_get_profile().sensitivity_v - 0.05f) < 1e-4f);
    tap(SCE_PAD_BUTTON_RIGHT);
    tap(SCE_PAD_BUTTON_SQUARE);

    // check file
    ini_table_s* t = ini_table_create();
    CHECK(ini_table_read_from_file(t, path));
    const char* v = ini_table_get_entry(t, "CUSA00001", "SensitivityV");
    printf("saved CUSA00001 SensitivityV = %s\n", v);
    CHECK(v && fabsf(strtof(v, NULL) - 0.10f) < 1e-3f);
    CHECK(ini_table_get_entry(t, "CUSA00001", "GainValues_H") != NULL);   // untouched keys survive
    CHECK(strcmp(ini_table_get_entry(t, "CUSA00001", "GainValues_H"), "80 55 40") == 0);
    CHECK(ini_table_get_entry(t, "default", "InvertX") != NULL);          // default section untouched
    CHECK(strcmp(ini_table_get_entry(t, "default", "SensitivityH"), "1.0") == 0);
    ini_table_destroy(t);
    FILE* bak = fopen("/tmp/gyroaim_test.ini.menu.bak", "r");
    CHECK(bak != NULL); fclose(bak);

    // 10. Save target = ALL games (go to Save target item, RIGHT), save via item
    for (int i = 0; i < 5; i++) tap(SCE_PAD_BUTTON_DOWN);
    // walk to "Save target" by name via toasts
    for (int guard = 0; guard < 25; guard++) {
        if (strstr(g_last_notify, "Save target")) break;
        tap(SCE_PAD_BUTTON_DOWN);
        g_now += 700; feed(0, 16, NULL);   // let throttled toast flush
    }
    tap(SCE_PAD_BUTTON_RIGHT);
    tap(SCE_PAD_BUTTON_SQUARE);
    t = ini_table_create();
    CHECK(ini_table_read_from_file(t, path));
    CHECK(ini_table_get_entry(t, "default", "SensitivityV") != NULL);
    CHECK(fabsf(strtof(ini_table_get_entry(t, "default", "SensitivityV"), NULL) - 0.10f) < 1e-3f);
    ini_table_destroy(t);

    // 11. Close with CIRCLE; input stays neutral until buttons are released
    d = feed(SCE_PAD_BUTTON_CIRCLE, 16, NULL);
    CHECK(!menu_is_open());
    CHECK(is_neutral(&d));
    d = feed(SCE_PAD_BUTTON_CIRCLE, 16, NULL);
    CHECK(is_neutral(&d));
    d = feed(0, 16, NULL);
    d = feed(SCE_PAD_BUTTON_CROSS, 16, NULL);
    CHECK(d.buttons == SCE_PAD_BUTTON_CROSS);                           // game input back

    // 12. Combo held right after close must not reopen
    feed(SCE_PAD_BUTTON_R1 | SCE_PAD_BUTTON_LEFT, 16, NULL);
    CHECK(menu_is_open());
    feed(0, 16, NULL);
    d = feed(SCE_PAD_BUTTON_TRIANGLE, 16, NULL);
    CHECK(!menu_is_open());
    for (int i = 0; i < 200; i++) d = feed(SCE_PAD_BUTTON_R1 | SCE_PAD_BUTTON_LEFT | SCE_PAD_BUTTON_TRIANGLE, 16, NULL);
    CHECK(!menu_is_open());

    printf("ALL TESTS PASSED\n");
    return 0;
}
