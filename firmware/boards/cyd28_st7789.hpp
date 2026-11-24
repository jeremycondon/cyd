#pragma once
// 2.8" CYD, landscape with USB on the left.
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

// LovyanGFX's stock ST7789 and ILI9341 startup lists both leave this panel white.
// Reset, wake and display-on work; the reset also clears a bad state after a warm reboot.
struct PanelMinimalInit : public lgfx::Panel_ST7789 {
 protected:
  const uint8_t* getInitCommands(uint8_t listno) const override {
    static constexpr uint8_t list0[] = {
        CMD_SWRESET, 0 + CMD_INIT_DELAY, 150,
        CMD_SLPOUT,  0 + CMD_INIT_DELAY, 150,
        CMD_DISPON,  0,
        0xFF, 0xFF,
    };
    return listno == 0 ? list0 : nullptr;
  }
};

class BoardDisplay : public lgfx::LGFX_Device {
  PanelMinimalInit panel_;
  lgfx::Bus_SPI bus_;
  lgfx::Light_PWM light_;
  lgfx::Touch_XPT2046 touch_;

 public:
  static constexpr int kRotation = 7;  // landscape, USB left; 4-7 are mirrored and this panel needs it

  BoardDisplay() {
    auto b = bus_.config();
    b.spi_host = HSPI_HOST;
    b.freq_write = 40000000;
    b.freq_read = 16000000;
    b.pin_sclk = 14;
    b.pin_mosi = 13;
    b.pin_miso = 12;
    b.pin_dc = 2;
    b.dma_channel = SPI_DMA_CH_AUTO;
    bus_.config(b);
    panel_.setBus(&bus_);

    auto p = panel_.config();
    p.pin_cs = 15;
    p.pin_rst = -1;
    p.pin_busy = -1;
    p.panel_width = 240;
    p.panel_height = 320;
    p.invert = false;
    p.rgb_order = false;
    p.readable = true;
    p.bus_shared = false;
    panel_.config(p);

    auto l = light_.config();
    l.pin_bl = 21;
    l.freq = 12000;
    l.pwm_channel = 7;
    light_.config(l);
    panel_.setLight(&light_);

    auto t = touch_.config();
    t.spi_host = VSPI_HOST;
    t.freq = 1000000;
    t.pin_sclk = 25;
    t.pin_mosi = 32;
    t.pin_miso = 39;
    t.pin_cs = 33;
    t.pin_int = 36;
    t.bus_shared = false;
    // Both axes run opposite to / along the portrait panel as measured on unit 1.
    t.x_min = 3650;
    t.x_max = 450;
    t.y_min = 300;
    t.y_max = 3850;
    t.offset_rotation = 4;  // touch is not mirrored, so undo the panel mirror
    touch_.config(t);
    panel_.setTouch(&touch_);

    setPanel(&panel_);
  }
};
