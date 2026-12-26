#pragma once
#include <LovyanGFX.hpp>
#include "settings.h"

class CYDDisplay : public lgfx::LGFX_Device {
  lgfx::Bus_SPI bus;
#if CYD_ST7789
  lgfx::Panel_ST7789 panel;
#else
  lgfx::Panel_ILI9341 panel;
#endif
  lgfx::Light_PWM light;
public:
  CYDDisplay() {
    auto b = bus.config();
    b.spi_host = SPI2_HOST;
    b.spi_mode = 0;
    b.freq_write = 40000000;
    b.freq_read = 16000000;
    b.spi_3wire = false;
    b.use_lock = true;
    b.dma_channel = SPI_DMA_CH_AUTO;
    b.pin_sclk = 14; b.pin_mosi = 13; b.pin_miso = 12; b.pin_dc = 2;
    bus.config(b);
    panel.setBus(&bus);

    auto p = panel.config();
    p.pin_cs = 15; p.pin_rst = -1; p.pin_busy = -1;
    p.memory_width = 240; p.memory_height = 320;
    p.panel_width = 240; p.panel_height = 320;
    p.offset_x = 0; p.offset_y = 0;
#if CYD_ST7789
    p.offset_rotation = 0;
#else
    p.offset_rotation = 2;
#endif
    p.readable = false;
p.invert = SCREEN_INVERT;
    p.rgb_order = SCREEN_RGB_ORDER;
    p.dlen_16bit = false; p.bus_shared = false;
    panel.config(p);

    auto l = light.config();
    l.pin_bl = 21; l.invert = false; l.freq = 12000; l.pwm_channel = 7;
    light.config(l);
    panel.setLight(&light);
    setPanel(&panel);
  }
};
