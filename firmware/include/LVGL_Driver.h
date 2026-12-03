#pragma once

#include <lvgl.h>
#include "lv_conf.h"
#include <esp_heap_caps.h>
#include "Display_ST7701.h"
#include "Touch_CST820.h"

#define LCD_WIDTH                    ESP_PANEL_LCD_WIDTH
#define LCD_HEIGHT                   ESP_PANEL_LCD_HEIGHT
#define LVGL_TICK_PERIOD_MS          2

extern lv_disp_drv_t disp_drv;

void Lvgl_Init(void);
void Lvgl_Loop(void);
