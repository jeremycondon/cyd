// Mac preview of the device screens. Keys: 1-6 screen, F finished, W waiting, T theme, N no data, A sample alert, Q quit.
// `--shots DIR` writes a BMP of every screen in both themes and exits.
#include <SDL2/SDL.h>
#include <lvgl.h>

#include <cmath>
#include <string>

#include "brightness.hpp"
#include "desk.hpp"
#include "notice.hpp"

static constexpr int W = 320, H = 240;
static uint16_t frame[W * H];
static uint8_t draw_buf[W * 40 * 2];

static void flush(lv_display_t* d, const lv_area_t* a, uint8_t* px) {
  auto* src = reinterpret_cast<uint16_t*>(px);
  for (int y = a->y1; y <= a->y2; y++)
    for (int x = a->x1; x <= a->x2; x++) frame[y * W + x] = *src++;
  lv_display_flush_ready(d);
}

static size_t dns_count = 2;  // the shots also draw a single Pi-hole

static Model sample(bool alert) {
  Model m;
  m.host = "tank";
  m.cpu = 34.2f, m.mem = 61.0f, m.load1 = 0.8f, m.uptime_s = 1209600.f;
  m.rx_bps = 1200000.f, m.tx_bps = 80000.f;
  m.read_bps = 4200000.f, m.write_bps = 900000.f;
  m.disks = {{"tank", alert ? 96.f : 64.f}, {"backups/timemachine", 34.f, true}, {"media/movies", 17.f, true}, {"media/tv", 10.f, true}, {"/", 20.f}};
  for (int i = 0; i < 30; i++) {
    m.trend_cpu.push_back(30 + 18 * std::sin(i * .5f) + (i % 7) * 3);
    m.trend_mem.push_back(58 + i * .1f);
  }
  for (int i = 0; i < 30; i++) {
    m.trend_rx.push_back(1.2e6f + 8e5f * std::sin(i * .6f));
    m.trend_tx.push_back(4e5f + 3e5f * std::cos(i * .4f));
    m.trend_read.push_back(i > 18 && i < 23 ? 9e6f : 1e6f);
    m.trend_write.push_back(6e5f + 5e5f * std::sin(i * .3f));
  }
  m.trend_cpu[12].reset();
  Claude c;
  c.state = alert ? "waiting" : "running", c.running = 1, c.waiting = alert;
  c.five_pct = 42.f, c.five_reset_s = 7800.f, c.week_pct = 84.f, c.week_reset_s = 190000.f, c.age_s = 240.f;
  m.claude = c;
  DnsServer d1{"dns1", true, 1.3f, 15.5f, 2.8f, 12.f}, d2{"dns2", !alert, 3.2f, 9.8f, 0.9f, 17.f};
  for (int i = 0; i < 30; i++) {
    d1.trend_qps.push_back(2.5f + 1.5f * std::sin(i * .5f));
    d2.trend_qps.push_back(0.8f + 0.4f * std::cos(i * .7f));
  }
  m.dns = {d1, d2};
  m.dns.resize(dns_count);
  if (alert) m.alerts = {{"disks", true, "tank 96%"}, {"dns", true, "dns2 down"}};
  return m;
}

static int mouse_x, mouse_y;
static bool mouse_down;
static Package pkg = desk_package();
static const Theme* theme = pkg.theme;

static void show(int i, bool alert) {  // i < 0: no data
  lv_obj_t* s = lv_screen_active();
  lv_obj_clean(s);
  brightness_theme(*theme);
  lv_obj_set_style_bg_color(s, lv_color_hex(theme->bg), 0);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
  lv_obj_set_scrollbar_mode(s, LV_SCROLLBAR_MODE_OFF);
  if (i < 0) {
    no_data_create(s, *theme);
    no_data_update("can't reach server", 75, true);
  } else {
    pkg.screens[i].create(s, *theme);
    pkg.screens[i].update(sample(alert));
  }
  lv_refr_now(nullptr);
}

static int current = 0;
static bool alert_on = false;
static void toggle() {
  theme = next_theme(theme);
  show(current, alert_on);
}

static int index_of(const std::string& id) {
  for (size_t i = 0; i < pkg.screens.size(); i++)
    if (id == pkg.screens[i].id) return i;
  return 0;
}

static SDL_Surface* surface() {
  return SDL_CreateRGBSurfaceWithFormatFrom(frame, W, H, 16, W * 2, SDL_PIXELFORMAT_RGB565);
}

int main(int argc, char** argv) {
  lv_init();
  lv_tick_set_cb([]() -> uint32_t { return SDL_GetTicks(); });
  lv_display_t* d = lv_display_create(W, H);
  lv_display_set_color_format(d, LV_COLOR_FORMAT_RGB565);
  lv_display_set_buffers(d, draw_buf, nullptr, sizeof(draw_buf), LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(d, flush);
  lv_indev_t* in = lv_indev_create();
  lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(in, [](lv_indev_t*, lv_indev_data_t* data) {
    data->point = {mouse_x, mouse_y};
    data->state = mouse_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
  });
  set_theme_toggle(toggle);
  notice_create([] { notice_show(Notice::None, *theme); });
  static int brightness = 50, saves = 0;
  brightness_create(50, [](int p, bool done) { brightness = p, saves += done; });

  // Headless check that a tap on the sun switches theme and a tap elsewhere does not.
  if (argc == 2 && std::string(argv[1]) == "--check") {
    auto tap = [](int x, int y) {
      mouse_x = x, mouse_y = y;
      for (bool down : {true, false}) {
        mouse_down = down;
        for (int i = 0; i < 10; i++) lv_timer_handler(), SDL_Delay(12);
      }
    };
    show(index_of("overview"), false);
    current = index_of("overview");
    tap(160, 100);
    if (theme != kThemes[0]) return 1;
    for (size_t i = 1; i <= kThemeCount; i++) {
      tap(296, 22);
      if (theme != kThemes[i % kThemeCount]) return 2;
    }
    // Left edge: a touch only shows the slider, a drag changes it, and it hides again.
    if (brightness_visible()) return 3;
    tap(10, 120);
    if (!brightness_visible() || brightness != 50 || saves) return 4;
    auto drag = [&](int y0, int y1) {
      mouse_x = 10, mouse_down = true;
      for (int i = 0; i <= 10; i++) {
        mouse_y = y0 + (y1 - y0) * i / 10;
        for (int n = 0; n < 4; n++) lv_timer_handler(), SDL_Delay(12);
      }
      mouse_down = false;
      for (int n = 0; n < 10; n++) lv_timer_handler(), SDL_Delay(12);
    };
    drag(180, 120);
    if (brightness != 80 || saves != 1) return 5;
    drag(20, 239);
    if (brightness != kMinBrightness) return 6;
    for (int n = 0; n < 160; n++) lv_timer_handler(), SDL_Delay(12);
    return brightness_visible() ? 7 : 0;
  }

  if (argc == 3 && std::string(argv[1]) == "--shots") {
    for (const Theme* t : kThemes) {
      theme = t;
      auto save = [&](const std::string& n) {
        SDL_SaveBMP(surface(), (std::string(argv[2]) + "/" + t->name + "-" + n + ".bmp").c_str());
      };
      for (size_t i = 0; i < pkg.screens.size(); i++) show(i, false), save(pkg.screens[i].id);
      show(index_of("overview"), true), save("overview-alert");
      show(index_of("disks"), true), save("disks-alert");
      show(index_of("dns"), true), save("dns-alert");
      dns_count = 1, show(index_of("dns"), false), save("dns-one"), dns_count = 2;
      show(-1, false), save("nodata");
      notice_show(Notice::Waiting, *theme), show(1, false), save("waiting");
      notice_show(Notice::Finished, *theme), show(0, false), save("finished");
      notice_show(Notice::None, *theme);
      show(index_of("overview"), false);
      mouse_x = 10, mouse_y = 120, mouse_down = true;
      for (int n = 0; n < 10; n++) lv_timer_handler(), SDL_Delay(12);
      save("brightness");
      mouse_down = false;
      for (int n = 0; n < 170; n++) lv_timer_handler(), SDL_Delay(12);
    }
    return 0;
  }

  SDL_Init(SDL_INIT_VIDEO);
  SDL_Window* w = SDL_CreateWindow("CYD", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W * 2, H * 2, 0);
  SDL_Renderer* r = SDL_CreateRenderer(w, -1, 0);
  SDL_Texture* tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, W, H);
  show(current, alert_on);
  for (bool run = true; run;) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_QUIT) run = false;
      if (e.type == SDL_MOUSEMOTION) mouse_x = e.motion.x / 2, mouse_y = e.motion.y / 2;
      if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
        mouse_down = e.type == SDL_MOUSEBUTTONDOWN;
        mouse_x = e.button.x / 2, mouse_y = e.button.y / 2;
      }
      if (e.type != SDL_KEYDOWN) continue;
      int k = e.key.keysym.sym;
      if (k == SDLK_q) run = false;
      if (k >= SDLK_1 && k < SDLK_1 + (int)pkg.screens.size()) current = k - SDLK_1;
      if (k == SDLK_f) notice_show(Notice::Finished, *theme);
      if (k == SDLK_w) notice_show(Notice::Waiting, *theme);
      if (k == SDLK_n) current = -1;
      if (k == SDLK_a) alert_on = !alert_on;
      if (k == SDLK_t) theme = next_theme(theme);
      show(current, alert_on);
    }
    lv_timer_handler();
    SDL_UpdateTexture(tex, nullptr, frame, W * 2);
    SDL_RenderCopy(r, tex, nullptr, nullptr);
    SDL_RenderPresent(r);
    SDL_Delay(16);
  }
  SDL_Quit();
  return 0;
}
