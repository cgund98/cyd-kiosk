// LVGL 8.3 configuration. Only the values this firmware depends on are set;
// lv_conf_internal.h fills in every default for anything missing here, so this
// stays readable instead of being a copy of LVGL's 900-line template.
//
// The file is found because platformio.ini sets -DLV_CONF_INCLUDE_SIMPLE and puts
// kiosk/include on the include path.
#pragma once

#define LV_CONF_H 1

// Colour depth has to match what the flush callback hands TFT_eSPI. 16 is RGB565
// and is the only depth the panel takes without a conversion.
#define LV_COLOR_DEPTH 16

// LVGL's own heap. The widgets here are a handful of labels and rectangles per
// tile, so this is smaller than the 32 KB default.
#define LV_MEM_SIZE (24U * 1024U)

// Two draw buffers of 24 lines each are allocated as one buffer in
// board/display.cpp, so this is the partial-refresh path, not full-frame.
#define LV_DISP_DEF_REFR_PERIOD 30
#define LV_INDEV_DEF_READ_PERIOD 30

// The clock-sized font on a tile and the small ones beside it. Only these two are
// compiled in: every extra point size is flash.
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_24 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14

// Nothing here logs to a console, and a widget name costs RAM per object.
#define LV_USE_LOG 0
#define LV_USE_ASSERT_NULL 0
#define LV_USE_ASSERT_MALLOC 0

// Widgets this firmware creates. Everything else is dead weight in flash.
#define LV_USE_LABEL 1
#define LV_USE_BTN 1
#define LV_USE_OBJ 1

// Some grid icons are generated alpha images rather than font glyphs, so the image
// widget is in. An image is drawn at its own size and never rotated or zoomed, so
// nothing here reaches the transform path.
#define LV_USE_IMG 1

// Not used, and each one pulls in code that would otherwise be linked out.
#define LV_USE_ANIMIMG 0
#define LV_USE_CALENDAR 0
#define LV_USE_CHART 0
#define LV_USE_COLORWHEEL 0
#define LV_USE_IMGBTN 0
#define LV_USE_KEYBOARD 0
#define LV_USE_LED 0
#define LV_USE_LIST 0
#define LV_USE_MENU 0
#define LV_USE_METER 0
#define LV_USE_MSGBOX 0
#define LV_USE_SPINBOX 0
#define LV_USE_SPINNER 0
#define LV_USE_SWITCH 0
#define LV_USE_TABLE 0
#define LV_USE_TABVIEW 0
#define LV_USE_TEXTAREA 0
#define LV_USE_TILEVIEW 0
#define LV_USE_WIN 0
