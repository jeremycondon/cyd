#include <Arduino.h>
#include <lvgl.h>

#include "display.hpp"

static lv_obj_t* dot;

static void bar(int i, uint32_t rgb, const char* name, bool dark_text) {
  lv_obj_t* o = lv_obj_create(lv_screen_active());
  lv_obj_remove_style_all(o);
  lv_obj_set_size(o, 64, 240);
  lv_obj_set_pos(o, i * 64, 0);
  lv_obj_set_style_bg_color(o, lv_color_hex(rgb), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_t* l = lv_label_create(o);
  lv_label_set_text(l, name);
  lv_obj_set_style_text_color(l, dark_text ? lv_color_black() : lv_color_white(), 0);
  lv_obj_center(l);
}

static void on_touch(lv_event_t*) {
  lv_point_t p;
  lv_indev_get_point(lv_indev_active(), &p);
  lv_obj_set_pos(dot, p.x - 5, p.y - 5);
  Serial.printf("DOT %d %d\n", (int)p.x, (int)p.y);
}

void setup() {
  Serial.begin(115200);
  display_begin();
  bar(0, 0xFF0000, "RED", false);
  bar(1, 0x00FF00, "GREEN", true);
  bar(2, 0x0000FF, "BLUE", false);
  bar(3, 0xFFFFFF, "WHITE", true);
  bar(4, 0x000000, "BLACK", false);
  lv_obj_t* tl = lv_label_create(lv_screen_active());
  lv_label_set_text(tl, "TOP LEFT");
  lv_obj_set_style_text_color(tl, lv_color_white(), 0);
  dot = lv_obj_create(lv_screen_active());
  lv_obj_remove_style_all(dot);
  lv_obj_set_size(dot, 10, 10);
  lv_obj_set_style_radius(dot, 5, 0);
  lv_obj_set_style_bg_color(dot, lv_color_hex(0xFF00FF), 0);
  lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
  lv_obj_set_clickable(dot, false);
  lv_obj_t* top = lv_layer_top();
  lv_obj_set_clickable(top, true);
  lv_obj_add_event_cb(top, on_touch, LV_EVENT_PRESSING, nullptr);
  Serial.println("READY");
}

void loop() {
  display_poll();
  delay(5);
}
