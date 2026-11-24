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

static Package pkg = make_package();
static const Theme* theme = pkg.theme;

static void show(int i, bool alert) {  // i < 0: no data
  lv_obj_t* s = lv_screen_active();
  lv_obj_clean(s);
  lv_obj_set_style_bg_color(s, lv_color_hex(theme->bg), 0);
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

  if (argc == 3 && std::string(argv[1]) == "--shots") {
    for (const Theme* t : {&kDarkTheme, &kAmberTheme}) {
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
  int current = 0;
  bool alert = false;
  show(current, alert);
  for (bool run = true; run;) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_QUIT) run = false;
      if (e.type != SDL_KEYDOWN) continue;
      int k = e.key.keysym.sym;
      if (k == SDLK_q) run = false;
      if (k >= SDLK_1 && k < SDLK_1 + (int)pkg.screens.size()) current = k - SDLK_1;
      if (k == SDLK_n) current = -1;
      if (k == SDLK_a) alert = !alert;
      if (k == SDLK_t) theme = theme == &kDarkTheme ? &kAmberTheme : &kDarkTheme;
      show(current, alert);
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
