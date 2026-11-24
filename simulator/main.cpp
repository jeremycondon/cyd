// Mac preview of the device screens. Keys: 1-3 screen, T theme, N no data, A sample alert, Q quit.
// `--shots DIR` writes a BMP of every screen in both themes and exits.
#include <SDL2/SDL.h>
#include <lvgl.h>

#include <cmath>
#include <string>

#include "rack.hpp"

static constexpr int W = 320, H = 240;
static uint16_t frame[W * H];
static uint8_t draw_buf[W * 40 * 2];

static void flush(lv_display_t* d, const lv_area_t* a, uint8_t* px) {
  auto* src = reinterpret_cast<uint16_t*>(px);
  for (int y = a->y1; y <= a->y2; y++)
    for (int x = a->x1; x <= a->x2; x++) frame[y * W + x] = *src++;
  lv_display_flush_ready(d);
}

static Model sample(bool alert) {
  Model m;
  m.host = "tank";
  m.cpu = 34.2f, m.mem = 61.0f, m.load1 = 0.8f, m.uptime_s = 1209600.f;
  m.rx_bps = 1200000.f, m.tx_bps = 80000.f;
  m.disks = {{"/data", alert ? 96.f : 78.f}, {"/", 71.f}, {"/mnt/backup-archive", 42.f}, {"/boot", 18.f}};
  for (int i = 0; i < 30; i++) {
    m.trend_cpu.push_back(30 + 18 * std::sin(i * .5f) + (i % 7) * 3);
    m.trend_mem.push_back(58 + i * .1f);
  }
  m.trend_cpu[12].reset();
  if (alert) m.alerts = {{"disks", true, "/data 96%"}};
  return m;
}

static int mouse_x, mouse_y;
static bool mouse_down;
static Package pkg = make_package();
static const Theme* theme = pkg.theme;

static void show(int i, bool alert) {  // i < 0: no data
  lv_obj_t* s = lv_screen_active();
  lv_obj_clean(s);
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

  // Headless check that a tap on the sun switches theme and a tap elsewhere does not.
  if (argc == 2 && std::string(argv[1]) == "--check") {
    auto tap = [](int x, int y) {
      mouse_x = x, mouse_y = y;
      for (bool down : {true, false}) {
        mouse_down = down;
        for (int i = 0; i < 10; i++) lv_timer_handler(), SDL_Delay(12);
      }
    };
    show(0, false);
    tap(160, 100);
    if (theme != kThemes[0]) return 1;
    for (size_t i = 1; i <= kThemeCount; i++) {
      tap(296, 22);
      if (theme != kThemes[i % kThemeCount]) return 2;
    }
    return 0;
  }

  if (argc == 3 && std::string(argv[1]) == "--shots") {
    for (const Theme* t : kThemes) {
      theme = t;
      auto save = [&](const std::string& n) {
        SDL_SaveBMP(surface(), (std::string(argv[2]) + "/" + t->name + "-" + n + ".bmp").c_str());
      };
      for (size_t i = 0; i < pkg.screens.size(); i++) show(i, false), save(pkg.screens[i].id);
      show(0, true), save("overview-alert");
      show(2, true), save("disks-alert");
      show(-1, false), save("nodata");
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
