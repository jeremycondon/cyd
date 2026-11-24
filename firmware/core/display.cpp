#include "display.hpp"

#include <Arduino.h>
#include <lvgl.h>

#include "board.hpp"

namespace {
constexpr int kWidth = 320, kHeight = 240, kLines = 24;
BoardDisplay gfx;
DMA_ATTR uint8_t buffer[kWidth * kLines * 2];

void flush(lv_display_t* d, const lv_area_t* a, uint8_t* px) {
  gfx.startWrite();
  gfx.pushImageDMA(a->x1, a->y1, lv_area_get_width(a), lv_area_get_height(a),
                   reinterpret_cast<lgfx::rgb565_t*>(px));
  gfx.waitDMA();
  gfx.endWrite();
  lv_display_flush_ready(d);
}

void read_touch(lv_indev_t*, lv_indev_data_t* data) {
  int32_t x, y;
  if (gfx.getTouch(&x, &y)) {
    data->point.x = constrain(x, 0, kWidth - 1);
    data->point.y = constrain(y, 0, kHeight - 1);
    data->state = LV_INDEV_STATE_PRESSED;
  } else {
    data->state = LV_INDEV_STATE_RELEASED;
  }
}

uint32_t tick() { return millis(); }
}  // namespace

void display_begin() {
  gfx.init();
  gfx.setRotation(BoardDisplay::kRotation);
  lv_init();
  lv_tick_set_cb(tick);
  lv_display_t* d = lv_display_create(kWidth, kHeight);
  lv_display_set_color_format(d, LV_COLOR_FORMAT_RGB565);
  lv_display_set_buffers(d, buffer, nullptr, sizeof(buffer), LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(d, flush);
  lv_indev_t* in = lv_indev_create();
  lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(in, read_touch);
}

void display_brightness(int percent) {
  gfx.setBrightness(max(6, percent * percent * 255 / 10000));  // squared: even steps to the eye
}

void display_poll() { lv_timer_handler(); }
