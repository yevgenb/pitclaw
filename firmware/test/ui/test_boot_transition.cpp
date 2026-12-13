// Headless regression check linked against the simulator's LVGL build.
// Include the production screen implementation to create its widgets without SDL.
#include <cassert>
#include <cstdio>
#include "../../src/display/graph_history.h"
#include "../../src/display/ui_init.cpp"
#include "../../src/display/ui_boot_splash.cpp"

static uint16_t test_pixels[480 * 40];
static unsigned flush_count = 0;
static uint32_t test_time_ms = 1;
static bool touch_down = false;
static lv_point_t touch_point = {};
static unsigned swipes = 0;
static int rendered_x = 0;

static void test_flush(lv_display_t* display, const lv_area_t*, uint8_t*) {
    ++flush_count;
    if (pages && lv_display_flush_is_last(display)) rendered_x = lv_obj_get_scroll_x(pages);
    lv_display_flush_ready(display);
}

static void test_touch(lv_indev_t*, lv_indev_data_t* data) {
    data->point = touch_point;
    data->state = touch_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void pump_display(unsigned ms = 300) {
    for (unsigned i = 0; i < ms; i += 10) {
        test_time_ms += 10;
        lv_timer_handler();
    }
}

static void swipe(int dx, int y, Screen destination, int steps = 16) {
    const bool changing_page = destination != ui_get_current_screen();
    const int start = dx > 0 ? 70 : 410;
    touch_point = {start, y};
    touch_down = true;
    pump_display(20);
    int previous = rendered_x;
    unsigned positions = 0;
    for (int i = 1; i <= steps; ++i) {
        touch_point.x = start + dx * i / steps;
        touch_point.y = y + i / 2;
        pump_display(10);
        if (changing_page && previous != rendered_x) {
            // Measure presented frames, not touch events or individual strips.
            assert((previous - rendered_x) * dx > 0);
            assert(abs(rendered_x - previous) <= 2 * abs(dx) / steps);
            previous = rendered_x;
            ++positions;
        }
    }
    if (changing_page) assert(positions >= unsigned(steps / 2));
    touch_down = false;
    pump_display(320);
    assert(ui_get_current_screen() == destination);
    assert(!modal_open(modal_setpoint) && !modal_open(modal_meat));
    assert(!lv_obj_is_scrolling(pages));
    assert(lv_obj_get_scroll_x(pages) == (destination == Screen::SETTINGS ? 0 :
                                          destination == Screen::DASHBOARD ? 480 : 960));
    assert(rendered_x == lv_obj_get_scroll_x(pages));
    ++swipes;
}

int main() {
    lv_init();
    lv_tick_set_cb([]() -> uint32_t { return test_time_ms; });
    auto display = lv_display_create(480, 320);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, test_pixels, nullptr, sizeof(test_pixels),
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, test_flush);
    auto input = lv_indev_create();
    lv_indev_set_type(input, LV_INDEV_TYPE_POINTER);
    lv_indev_set_display(input, display);
    lv_indev_set_read_cb(input, test_touch);
    configure_ui_timers(display, input);

    create_dashboard_screen();
    create_graph_screen();
    create_settings_screen();
    create_setpoint_modal();
    create_meat_target_modal();
    create_confirm_modal();
    ui_graph_init();
    ui_switch_screen(Screen::DASHBOARD);
    pump_display();

    // Blocking startup must not consume the splash's interactive countdown.
    ui_boot_splash_init();
    test_time_ms += 15000;
    ui_boot_splash_restart_timer();
    ui_boot_splash_update();
    assert(ui_boot_splash_is_active());
    pump_display(1990);
    ui_boot_splash_update();
    assert(ui_boot_splash_is_active());
    pump_display(10);
    ui_boot_splash_update();
    assert(!ui_boot_splash_is_active());
    ui_boot_splash_cleanup();
    ui_switch_screen(Screen::DASHBOARD);
    assert(lv_screen_active() != nullptr);
    const unsigned before = flush_count;
    pump_display();
    assert(lv_screen_active() == main_screen);
    assert(flush_count > before);

    // A touch seen before blocking startup must still require a fresh 10s hold.
    ui_boot_splash_init();
    touch_point = {240, 160};
    touch_down = true;
    pump_display(10);
    test_time_ms += 15000;
    ui_boot_splash_restart_timer();
    ui_boot_splash_update();
    assert(!ui_boot_splash_factory_reset_triggered());
    pump_display(9990);
    ui_boot_splash_update();
    assert(!ui_boot_splash_factory_reset_triggered());
    pump_display(10);
    ui_boot_splash_update();
    assert(ui_boot_splash_factory_reset_triggered());
    touch_down = false;
    pump_display(10);
    ui_boot_splash_cleanup();
    ui_switch_screen(Screen::DASHBOARD);

    // Exercise the expensive case, including the first swipe into a full graph.
    for (int i = 0; i < GRAPH_HISTORY_SIZE; ++i)
        ui_graph_add_point(215 + i % 5, 128 + i / 10, 140 + i / 8, 225, false, false, false, i * 5);
    pump_display();
    // Drag from the header, dial, meat cards, settings rows, chart and footer.
    for (int y : {20, 78, 138, 177, 242, 298, 310}) {
        swipe(320, y, Screen::SETTINGS);
        swipe(-320, y, Screen::DASHBOARD);
        swipe(-320, y, Screen::GRAPH);
        assert(plot_valid);
        swipe(320, y, Screen::DASHBOARD);
    }
    swipe(-320, 109, Screen::GRAPH);
    swipe(-320, 109, Screen::GRAPH);
    swipe(320, 109, Screen::DASHBOARD);
    swipe(320, 109, Screen::SETTINGS);
    swipe(320, 109, Screen::SETTINGS);
    swipe(-320, 109, Screen::DASHBOARD);
    // A quick flick can continue to the next page after release.
    swipe(-180, 100, Screen::GRAPH, 6);
    swipe(180, 100, Screen::DASHBOARD, 6);
    // A partial drag can reverse and return home without activating the dial.
    touch_point = {145, 155};
    touch_down = true;
    pump_display(20);
    for (int direction : {1, -1}) {
        for (int i = 0; i < 8; ++i) {
            touch_point.x += 16 * direction;
            pump_display(10);
        }
    }
    pump_display(100);
    touch_down = false;
    pump_display(320);
    assert(rendered_x == 480 && !modal_open(modal_setpoint));
    printf("Splash timing/lifecycle and %u horizontal page swipes passed.\n", swipes);
}
