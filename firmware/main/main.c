/*
 * nd01_game — ND01 Final Project firmware entry (ESP32-S3 WS28P).
 */
#include "bsp.h"

#include "app.h"

void app_main(void)
{
    bsp_init();
    app_start();
}
