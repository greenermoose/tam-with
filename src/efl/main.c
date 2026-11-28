#define _POSIX_C_SOURCE 200809L

#include <Elementary.h>
#include <cairo.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef TAM_WITH_VERSION
#define TAM_WITH_VERSION "0.1.0"
#endif

typedef struct {
    Evas_Object *win;
    Evas_Object *pages[5];
    Evas_Object *status_lbl;
    Evas_Object *click_lbl;
    Evas_Object *count_lbl;
    Evas_Object *list_sel_lbl;
    Evas_Object *linked_bar;
    Evas_Object *pulse_bar;
    Evas_Object *wheel_bar;
    Evas_Object *canvas_img;
    Evas_Object *angle_slider;
    Evas_Object *dialog_res_lbl;
    Evas_Object *swatch_rect;
    Evas_Object *font_sample_lbl;
    Evas_Object *active_inwin;
    Ecore_Timer *anim_timer;
    int clicks;
    int radio_val;
    double angle_deg;
    Eina_Bool animating;
    Eina_Bool pulsing;
    int fs_mode; /* 0 = open, 1 = save, 2 = folder */
    int swatch_r, swatch_g, swatch_b;
} AppState;

static void set_status(AppState *st, const char *msg) {
    elm_object_text_set(st->status_lbl, msg);
}

static void show_page(AppState *st, int idx) {
    for (int i = 0; i < 5; i++) {
        if (i == idx) evas_object_show(st->pages[i]);
        else evas_object_hide(st->pages[i]);
    }
}

static void on_tab_selected(void *data, Evas_Object *obj, void *event_info) {
    (void)obj;
    (void)event_info;
    int idx = (int)(intptr_t)evas_object_data_get(obj, "sel-idx");
    (void)idx;
    AppState *st = (AppState *)data;
    Elm_Object_Item *it = (Elm_Object_Item *)event_info;
    int page = (int)(intptr_t)elm_object_item_data_get(it);
    show_page(st, page);
}

static void on_btn_clicked(void *data, Evas_Object *obj, void *event_info) {
    (void)event_info;
    AppState *st = (AppState *)data;
    const char *name = (const char *)evas_object_data_get(obj, "btn-name");
    st->clicks++;
    char buf[160];
    snprintf(buf, sizeof(buf), "Button clicks: %d (last: %s)", st->clicks, name ? name : "Button");
    elm_object_text_set(st->click_lbl, buf);
    snprintf(buf, sizeof(buf), "Clicked %s", name ? name : "Button");
    set_status(st, buf);
}

static void on_switch_changed(void *data, Evas_Object *obj, void *event_info) {
    (void)event_info;
    AppState *st = (AppState *)data;
    Eina_Bool on = elm_check_state_get(obj);
    set_status(st, on ? "Switch turned ON" : "Switch turned OFF");
}

static void on_radio_changed(void *data, Evas_Object *obj, void *event_info) {
    (void)event_info;
    AppState *st = (AppState *)data;
    const char *lbl = elm_object_text_get(obj);
    char buf[128];
    snprintf(buf, sizeof(buf), "Selected radio: %s", lbl ? lbl : "");
    set_status(st, buf);
}

static void on_slider_changed(void *data, Evas_Object *obj, void *event_info) {
    (void)event_info;
    AppState *st = (AppState *)data;
    double val = elm_slider_value_get(obj);
    elm_progressbar_value_set(st->linked_bar, val / 100.0);
    char buf[64];
    snprintf(buf, sizeof(buf), "Slider value: %d%%", (int)val);
    set_status(st, buf);
}

static void on_hoversel_item(void *data, Evas_Object *obj, void *event_info) {
    AppState *st = (AppState *)data;
    Elm_Object_Item *it = (Elm_Object_Item *)event_info;
    const char *txt = elm_object_item_text_get(it);
    elm_object_text_set(obj, txt);
    char buf[128];
    snprintf(buf, sizeof(buf), "Dropdown selected: %s", txt ? txt : "");
    set_status(st, buf);
}

static void on_multi_entry_changed(void *data, Evas_Object *obj, void *event_info) {
    (void)event_info;
    AppState *st = (AppState *)data;
    const char *markup = elm_entry_entry_get(obj);
    char *plain = elm_entry_markup_to_utf8(markup ? markup : "");
    int chars = plain ? (int)strlen(plain) : 0;
    int words = 0;
    Eina_Bool in_word = EINA_FALSE;
    if (plain) {
        for (const char *p = plain; *p; p++) {
            if (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r') {
                in_word = EINA_FALSE;
            } else if (!in_word) {
                in_word = EINA_TRUE;
                words++;
            }
        }
        free(plain);
    }
    char buf[96];
    snprintf(buf, sizeof(buf), "Characters: %d  |  Words: %d", chars, words);
    elm_object_text_set(st->count_lbl, buf);
}

static void on_list_selected(void *data, Evas_Object *obj, void *event_info) {
    (void)obj;
    AppState *st = (AppState *)data;
    Elm_Object_Item *it = (Elm_Object_Item *)event_info;
    const char *txt = elm_object_item_text_get(it);
    if (txt) {
        char buf[160];
        snprintf(buf, sizeof(buf), "Selected: %s", txt);
        elm_object_text_set(st->list_sel_lbl, buf);
        snprintf(buf, sizeof(buf), "List item: %s", txt);
        set_status(st, buf);
    }
}

static void on_pulse_toggle(void *data, Evas_Object *obj, void *event_info) {
    (void)obj;
    (void)event_info;
    AppState *st = (AppState *)data;
    st->pulsing = !st->pulsing;
    elm_progressbar_pulse_set(st->pulse_bar, st->pulsing);
    elm_progressbar_pulse(st->pulse_bar, st->pulsing);
    elm_progressbar_pulse(st->wheel_bar, st->pulsing);
    if (!st->pulsing) {
        elm_progressbar_value_set(st->pulse_bar, 0.5);
        set_status(st, "Determinate progress (50%)");
    } else {
        set_status(st, "Indeterminate progress & wheel active");
    }
}

static void draw_rounded_rect(cairo_t *cr, double x, double y, double w, double h, double r) {
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2.0, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2.0);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2.0, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3.0 * M_PI / 2.0);
    cairo_close_path(cr);
}

static void render_canvas(AppState *st) {
    if (!st->canvas_img) return;
    int w = 0, h = 0;
    evas_object_geometry_get(st->canvas_img, NULL, NULL, &w, &h);
    if (w < 64) w = 640;
    if (h < 64) h = 300;

    evas_object_image_colorspace_set(st->canvas_img, EVAS_COLORSPACE_ARGB8888);
    evas_object_image_alpha_set(st->canvas_img, EINA_TRUE);
    evas_object_image_size_set(st->canvas_img, w, h);

    unsigned char *pixels = (unsigned char *)evas_object_image_data_get(st->canvas_img, EINA_TRUE);
    if (!pixels) return;

    int stride = cairo_format_stride_for_width(CAIRO_FORMAT_ARGB32, w);
    cairo_surface_t *surf = cairo_image_surface_create_for_data(
        pixels, CAIRO_FORMAT_ARGB32, w, h, stride);
    cairo_t *cr = cairo_create(surf);

    // Background gradient
    cairo_pattern_t *bg = cairo_pattern_create_linear(0, 0, w, h);
    cairo_pattern_add_color_stop_rgb(bg, 0.0, 24 / 255.0, 30 / 255.0, 42 / 255.0);
    cairo_pattern_add_color_stop_rgb(bg, 1.0, 36 / 255.0, 46 / 255.0, 66 / 255.0);
    cairo_set_source(cr, bg);
    cairo_paint(cr);
    cairo_pattern_destroy(bg);

    // Grid
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.08);
    cairo_set_line_width(cr, 1.0);
    for (int x = 24; x < w; x += 24) {
        cairo_move_to(cr, x, 0);
        cairo_line_to(cr, x, h);
    }
    for (int y = 24; y < h; y += 24) {
        cairo_move_to(cr, 0, y);
        cairo_line_to(cr, w, y);
    }
    cairo_stroke(cr);

    // Rounded rect with linear gradient
    draw_rounded_rect(cr, 24, 24, 180, 110, 14);
    cairo_pattern_t *cg = cairo_pattern_create_linear(24, 24, 204, 134);
    cairo_pattern_add_color_stop_rgb(cg, 0.0, 72 / 255.0, 149 / 255.0, 239 / 255.0);
    cairo_pattern_add_color_stop_rgb(cg, 1.0, 67 / 255.0, 97 / 255.0, 238 / 255.0);
    cairo_set_source(cr, cg);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(cg);
    cairo_set_source_rgb(cr, 210 / 255.0, 230 / 255.0, 1.0);
    cairo_set_line_width(cr, 2.0);
    cairo_stroke(cr);

    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 13.0);
    cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
    cairo_move_to(cr, 38, 52);
    cairo_show_text(cr, "Evas + Cairo");
    cairo_move_to(cr, 38, 72);
    cairo_show_text(cr, "Rounded Rect");
    cairo_move_to(cr, 38, 92);
    cairo_show_text(cr, "+ Linear Gradient");

    // Radial gradient sphere
    cairo_pattern_t *rg = cairo_pattern_create_radial(274, 66, 6, 290, 82, 52);
    cairo_pattern_add_color_stop_rgb(rg, 0.0, 1.0, 230 / 255.0, 140 / 255.0);
    cairo_pattern_add_color_stop_rgb(rg, 0.55, 247 / 255.0, 127 / 255.0, 0.0);
    cairo_pattern_add_color_stop_rgb(rg, 1.0, 158 / 255.0, 42 / 255.0, 43 / 255.0);
    cairo_set_source(cr, rg);
    cairo_arc(cr, 290, 82, 46, 0, 2.0 * M_PI);
    cairo_fill(cr);
    cairo_pattern_destroy(rg);

    // Alpha-blended overlapping circles
    cairo_set_source_rgba(cr, 239 / 255.0, 71 / 255.0, 111 / 255.0, 0.62);
    cairo_arc(cr, 74, 205, 36, 0, 2.0 * M_PI);
    cairo_fill(cr);
    cairo_set_source_rgba(cr, 6 / 255.0, 214 / 255.0, 160 / 255.0, 0.62);
    cairo_arc(cr, 112, 205, 36, 0, 2.0 * M_PI);
    cairo_fill(cr);
    cairo_set_source_rgba(cr, 1.0, 209 / 255.0, 102 / 255.0, 0.62);
    cairo_arc(cr, 93, 175, 36, 0, 2.0 * M_PI);
    cairo_fill(cr);

    // Cubic Bezier curve
    cairo_set_source_rgb(cr, 114 / 255.0, 239 / 255.0, 221 / 255.0);
    cairo_set_line_width(cr, 4.0);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(cr, 185, 235);
    cairo_curve_to(cr, 240, 145, 315, 270, 380, 175);
    cairo_stroke(cr);

    // Animated rotating star
    cairo_save(cr);
    cairo_translate(cr, w - 115.0, h / 2.0);
    cairo_rotate(cr, st->angle_deg * M_PI / 180.0);
    for (int i = 0; i < 12; i++) {
        double r = (i % 2 == 0) ? 58.0 : 26.0;
        double a = i * M_PI / 6.0;
        if (i == 0) cairo_move_to(cr, cos(a) * r, sin(a) * r);
        else cairo_line_to(cr, cos(a) * r, sin(a) * r);
    }
    cairo_close_path(cr);
    cairo_set_source_rgba(cr, 181 / 255.0, 23 / 255.0, 158 / 255.0, 0.75);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 247 / 255.0, 37 / 255.0, 133 / 255.0);
    cairo_set_line_width(cr, 2.5);
    cairo_stroke(cr);
    cairo_restore(cr);

    // Footer caption
    cairo_select_font_face(cr, "Monospace", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 11.5);
    cairo_set_source_rgb(cr, 210 / 255.0, 220 / 255.0, 235 / 255.0);
    char cap[128];
    snprintf(cap, sizeof(cap), "EFL Evas_Object + Cairo  |  angle: %d deg", (int)st->angle_deg);
    cairo_move_to(cr, 16, h - 12);
    cairo_show_text(cr, cap);

    cairo_destroy(cr);
    cairo_surface_destroy(surf);
    evas_object_image_data_set(st->canvas_img, pixels);
    evas_object_image_data_update_add(st->canvas_img, 0, 0, w, h);
}

static void on_canvas_resize(void *data, Evas *e, Evas_Object *obj, void *event_info) {
    (void)e;
    (void)obj;
    (void)event_info;
    render_canvas((AppState *)data);
}

static Eina_Bool on_anim_tick(void *data) {
    AppState *st = (AppState *)data;
    if (!st->animating) return ECORE_CALLBACK_RENEW;
    st->angle_deg = fmod(st->angle_deg + 2.0, 360.0);
    elm_slider_value_set(st->angle_slider, st->angle_deg);
    render_canvas(st);
    return ECORE_CALLBACK_RENEW;
}

static void on_anim_chk_changed(void *data, Evas_Object *obj, void *event_info) {
    (void)event_info;
    AppState *st = (AppState *)data;
    st->animating = elm_check_state_get(obj);
}

static void on_angle_slider_changed(void *data, Evas_Object *obj, void *event_info) {
    (void)event_info;
    AppState *st = (AppState *)data;
    st->angle_deg = elm_slider_value_get(obj);
    render_canvas(st);
}

static void on_reset_angle(void *data, Evas_Object *obj, void *event_info) {
    (void)obj;
    (void)event_info;
    AppState *st = (AppState *)data;
    st->angle_deg = 25.0;
    elm_slider_value_set(st->angle_slider, 25.0);
    render_canvas(st);
}

static void close_inwin(AppState *st) {
    if (st->active_inwin) {
        evas_object_del(st->active_inwin);
        st->active_inwin = NULL;
    }
}

static void on_fileselector_done(void *data, Evas_Object *obj, void *event_info) {
    (void)obj;
    AppState *st = (AppState *)data;
    const char *selected = (const char *)event_info;
    if (selected && selected[0] != '\0') {
        char out[512];
        if (st->fs_mode == 0) {
            struct stat sb;
            long sz = (stat(selected, &sb) == 0) ? (long)sb.st_size : -1;
            char line[100] = "(unreadable)";
            FILE *fp = fopen(selected, "r");
            if (fp) {
                if (fgets(line, sizeof(line), fp)) {
                    line[strcspn(line, "\r\n")] = '\0';
                } else {
                    snprintf(line, sizeof(line), "(empty)");
                }
                fclose(fp);
            }
            snprintf(out, sizeof(out), "Opened: %s (%ld bytes)<br/>First line: %s",
                     selected, sz, line);
        } else if (st->fs_mode == 1) {
            snprintf(out, sizeof(out), "Save destination: %s", selected);
        } else {
            snprintf(out, sizeof(out), "Selected folder: %s", selected);
        }
        elm_object_text_set(st->dialog_res_lbl, out);
        char sbuf[256];
        snprintf(sbuf, sizeof(sbuf), "File selector picked: %s", selected);
        set_status(st, sbuf);
    } else {
        set_status(st, "File selector canceled");
    }
    close_inwin(st);
}

static void open_fileselector_inwin(AppState *st, int mode) {
    close_inwin(st);
    st->fs_mode = mode;

    Evas_Object *inwin = elm_win_inwin_add(st->win);
    st->active_inwin = inwin;

    Evas_Object *fs = elm_fileselector_add(inwin);
    elm_fileselector_expandable_set(fs, EINA_TRUE);
    elm_fileselector_is_save_set(fs, mode == 1 ? EINA_TRUE : EINA_FALSE);
    elm_fileselector_folder_only_set(fs, mode == 2 ? EINA_TRUE : EINA_FALSE);
    const char *home = getenv("HOME");
    elm_fileselector_path_set(fs, home ? home : "/");
    evas_object_size_hint_weight_set(fs, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
    evas_object_size_hint_align_set(fs, EVAS_HINT_FILL, EVAS_HINT_FILL);
    evas_object_smart_callback_add(fs, "done", on_fileselector_done, st);
    evas_object_show(fs);

    elm_win_inwin_content_set(inwin, fs);
    elm_win_inwin_activate(inwin);
}

static void on_open_file_btn(void *data, Evas_Object *obj, void *ev) {
    (void)obj; (void)ev;
    open_fileselector_inwin((AppState *)data, 0);
}
static void on_save_file_btn(void *data, Evas_Object *obj, void *ev) {
    (void)obj; (void)ev;
    open_fileselector_inwin((AppState *)data, 1);
}
static void on_folder_btn(void *data, Evas_Object *obj, void *ev) {
    (void)obj; (void)ev;
    open_fileselector_inwin((AppState *)data, 2);
}

static void on_popup_choice(void *data, Evas_Object *obj, void *ev) {
    (void)ev;
    AppState *st = (AppState *)data;
    const char *ans = (const char *)evas_object_data_get(obj, "popup-ans");
    Evas_Object *popup = (Evas_Object *)evas_object_data_get(obj, "popup-obj");
    char buf[96];
    snprintf(buf, sizeof(buf), "Confirmation dialog response: %s", ans ? ans : "OK");
    elm_object_text_set(st->dialog_res_lbl, buf);
    set_status(st, buf);
    if (popup) evas_object_del(popup);
}

static void on_alert_btn(void *data, Evas_Object *obj, void *ev) {
    (void)obj; (void)ev;
    AppState *st = (AppState *)data;
    Evas_Object *popup = elm_popup_add(st->win);
    elm_object_part_text_set(popup, "title,text", "EFL Confirmation");
    elm_object_text_set(popup, "Do you like how EFL Elementary widgets look on tam-pane?");

    Evas_Object *no_btn = elm_button_add(popup);
    elm_object_text_set(no_btn, "No");
    evas_object_data_set(no_btn, "popup-ans", (void *)"No");
    evas_object_data_set(no_btn, "popup-obj", popup);
    evas_object_smart_callback_add(no_btn, "clicked", on_popup_choice, st);
    elm_object_part_content_set(popup, "button1", no_btn);

    Evas_Object *yes_btn = elm_button_add(popup);
    elm_object_text_set(yes_btn, "Yes");
    evas_object_data_set(yes_btn, "popup-ans", (void *)"Yes");
    evas_object_data_set(yes_btn, "popup-obj", popup);
    evas_object_smart_callback_add(yes_btn, "clicked", on_popup_choice, st);
    elm_object_part_content_set(popup, "button2", yes_btn);

    evas_object_show(popup);
}

static void on_color_changed(void *data, Evas_Object *obj, void *ev) {
    (void)ev;
    AppState *st = (AppState *)data;
    int r = 0, g = 0, b = 0, a = 255;
    elm_colorselector_color_get(obj, &r, &g, &b, &a);
    st->swatch_r = r;
    st->swatch_g = g;
    st->swatch_b = b;
    evas_object_color_set(st->swatch_rect, r, g, b, 255);
    char buf[96];
    snprintf(buf, sizeof(buf), "Picked color: #%02x%02x%02x", r, g, b);
    elm_object_text_set(st->dialog_res_lbl, buf);
    set_status(st, buf);
}

static void on_close_inwin_btn(void *data, Evas_Object *obj, void *ev) {
    (void)obj; (void)ev;
    close_inwin((AppState *)data);
}

static void on_color_btn(void *data, Evas_Object *obj, void *ev) {
    (void)obj; (void)ev;
    AppState *st = (AppState *)data;
    close_inwin(st);
    Evas_Object *inwin = elm_win_inwin_add(st->win);
    st->active_inwin = inwin;

    Evas_Object *bx = elm_box_add(inwin);
    Evas_Object *cs = elm_colorselector_add(bx);
    elm_colorselector_color_set(cs, st->swatch_r, st->swatch_g, st->swatch_b, 255);
    evas_object_size_hint_weight_set(cs, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
    evas_object_size_hint_align_set(cs, EVAS_HINT_FILL, EVAS_HINT_FILL);
    evas_object_smart_callback_add(cs, "changed", on_color_changed, st);
    elm_box_pack_end(bx, cs);
    evas_object_show(cs);

    Evas_Object *ok = elm_button_add(bx);
    elm_object_text_set(ok, "Done");
    evas_object_smart_callback_add(ok, "clicked", on_close_inwin_btn, st);
    elm_box_pack_end(bx, ok);
    evas_object_show(ok);

    evas_object_show(bx);
    elm_win_inwin_content_set(inwin, bx);
    elm_win_inwin_activate(inwin);
}

static void on_font_item(void *data, Evas_Object *obj, void *ev) {
    AppState *st = (AppState *)data;
    Elm_Object_Item *it = (Elm_Object_Item *)ev;
    const char *spec = elm_object_item_text_get(it);
    elm_object_text_set(obj, spec);
    char markup[256];
    snprintf(markup, sizeof(markup),
             "<font=%s>Font preview: The quick brown fox jumps over the lazy dog.</font>",
             spec ? spec : "Sans");
    elm_object_text_set(st->font_sample_lbl, markup);
    char buf[128];
    snprintf(buf, sizeof(buf), "Picked font: %s", spec ? spec : "Sans");
    elm_object_text_set(st->dialog_res_lbl, buf);
    set_status(st, buf);
}

static Evas_Object *make_frame(Evas_Object *parent, const char *title, Evas_Object *content) {
    Evas_Object *fr = elm_frame_add(parent);
    elm_object_text_set(fr, title);
    elm_object_content_set(fr, content);
    evas_object_size_hint_weight_set(fr, EVAS_HINT_EXPAND, 0.0);
    evas_object_size_hint_align_set(fr, EVAS_HINT_FILL, EVAS_HINT_FILL);
    evas_object_show(content);
    evas_object_show(fr);
    return fr;
}

EAPI_MAIN int elm_main(int argc, char **argv) {
    (void)argc;
    (void)argv;

    AppState *st = (AppState *)calloc(1, sizeof(AppState));
    st->angle_deg = 25.0;
    st->animating = EINA_TRUE;
    st->swatch_r = 59;
    st->swatch_g = 130;
    st->swatch_b = 246;

    elm_policy_set(ELM_POLICY_QUIT, ELM_POLICY_QUIT_LAST_WINDOW_CLOSED);

    char title[128];
    snprintf(title, sizeof(title), "tam-with — EFL %d.%d.%d",
             EFL_VERSION_MAJOR, EFL_VERSION_MINOR, EFL_VERSION_MICRO);

    Evas_Object *win = elm_win_util_standard_add("tam-with-efl", title);
    st->win = win;
    elm_win_autodel_set(win, EINA_TRUE);

    Evas_Object *root = elm_box_add(win);
    elm_box_padding_set(root, 8, 8);
    evas_object_size_hint_weight_set(root, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
    elm_win_resize_object_add(win, root);
    evas_object_show(root);

    // Top banner
    Evas_Object *banner = elm_box_add(win);
    elm_box_horizontal_set(banner, EINA_TRUE);
    evas_object_size_hint_weight_set(banner, EVAS_HINT_EXPAND, 0.0);
    evas_object_size_hint_align_set(banner, EVAS_HINT_FILL, 0.5);

    Evas_Object *t_lbl = elm_label_add(win);
    char bmarkup[224];
    snprintf(bmarkup, sizeof(bmarkup), "<font_size=16><b>%s (Elementary)</b></font_size>", title);
    elm_object_text_set(t_lbl, bmarkup);
    evas_object_size_hint_weight_set(t_lbl, EVAS_HINT_EXPAND, 0.0);
    evas_object_size_hint_align_set(t_lbl, 0.0, 0.5);
    elm_box_pack_end(banner, t_lbl);
    evas_object_show(t_lbl);

    const char *eng = getenv("ELM_ENGINE");
    Evas_Object *e_lbl = elm_label_add(win);
    char emarkup[160];
    snprintf(emarkup, sizeof(emarkup), "Backend: %s  |  C17", eng ? eng : "default");
    elm_object_text_set(e_lbl, emarkup);
    elm_box_pack_end(banner, e_lbl);
    evas_object_show(e_lbl);
    elm_box_pack_end(root, banner);
    evas_object_show(banner);

    // Tab bar (Elm_Toolbar)
    Evas_Object *tb = elm_toolbar_add(win);
    elm_toolbar_shrink_mode_set(tb, ELM_TOOLBAR_SHRINK_SCROLL);
    elm_toolbar_select_mode_set(tb, ELM_OBJECT_SELECT_MODE_ALWAYS);
    evas_object_size_hint_weight_set(tb, EVAS_HINT_EXPAND, 0.0);
    evas_object_size_hint_align_set(tb, EVAS_HINT_FILL, 0.0);
    const char *tab_names[5] = {
        "1. Buttons & Inputs", "2. Text & Typography",
        "3. Lists & Data", "4. Graphics", "5. Dialogs & Pickers"
    };
    Elm_Object_Item *first_tab = NULL;
    for (int i = 0; i < 5; i++) {
        Elm_Object_Item *it = elm_toolbar_item_append(tb, NULL, tab_names[i], on_tab_selected, st);
        elm_object_item_data_set(it, (void *)(intptr_t)i);
        if (i == 0) first_tab = it;
    }
    elm_box_pack_end(root, tb);
    evas_object_show(tb);

    // Stacked page container
    Evas_Object *stack = elm_table_add(win);
    evas_object_size_hint_weight_set(stack, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
    evas_object_size_hint_align_set(stack, EVAS_HINT_FILL, EVAS_HINT_FILL);
    elm_box_pack_end(root, stack);
    evas_object_show(stack);

    for (int i = 0; i < 5; i++) {
        st->pages[i] = elm_box_add(win);
        elm_box_padding_set(st->pages[i], 8, 8);
        evas_object_size_hint_weight_set(st->pages[i], EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
        evas_object_size_hint_align_set(st->pages[i], EVAS_HINT_FILL, EVAS_HINT_FILL);
        elm_table_pack(stack, st->pages[i], 0, 0, 1, 1);
    }

    // =========================================================================
    // TAB 1: Buttons & Inputs
    // =========================================================================
    {
        Evas_Object *p = st->pages[0];
        Evas_Object *bgrid = elm_table_add(win);
        elm_table_padding_set(bgrid, 8, 8);
        elm_table_homogeneous_set(bgrid, EINA_TRUE);
        evas_object_size_hint_weight_set(bgrid, EVAS_HINT_EXPAND, 0.0);
        evas_object_size_hint_align_set(bgrid, EVAS_HINT_FILL, EVAS_HINT_FILL);

        const char *bnames[6] = {
            "Standard Button", "Primary Action", "Destructive",
            "Disabled", "Icon + Text", "Toggle Me"
        };
        for (int i = 0; i < 6; i++) {
            Evas_Object *b = elm_button_add(win);
            elm_object_text_set(b, bnames[i]);
            if (i == 3) elm_object_disabled_set(b, EINA_TRUE);
            if (i == 4) {
                Evas_Object *ic = elm_icon_add(win);
                elm_icon_standard_set(ic, "home");
                elm_object_part_content_set(b, "icon", ic);
                evas_object_show(ic);
            }
            evas_object_data_set(b, "btn-name", (void *)bnames[i]);
            evas_object_smart_callback_add(b, "clicked", on_btn_clicked, st);
            evas_object_size_hint_weight_set(b, EVAS_HINT_EXPAND, 0.0);
            evas_object_size_hint_align_set(b, EVAS_HINT_FILL, 0.5);
            elm_table_pack(bgrid, b, i % 3, i / 3, 1, 1);
            evas_object_show(b);
        }
        st->click_lbl = elm_label_add(win);
        elm_object_text_set(st->click_lbl, "Button clicks: 0");
        evas_object_size_hint_align_set(st->click_lbl, 0.0, 0.5);
        elm_table_pack(bgrid, st->click_lbl, 0, 2, 3, 1);
        evas_object_show(st->click_lbl);
        elm_box_pack_end(p, make_frame(win, "Buttons", bgrid));

        Evas_Object *srow = elm_box_add(win);
        elm_box_horizontal_set(srow, EINA_TRUE);
        elm_box_homogeneous_set(srow, EINA_TRUE);
        elm_box_padding_set(srow, 10, 0);
        evas_object_size_hint_weight_set(srow, EVAS_HINT_EXPAND, 0.0);
        evas_object_size_hint_align_set(srow, EVAS_HINT_FILL, EVAS_HINT_FILL);

        Evas_Object *ccol = elm_box_add(win);
        Evas_Object *c1 = elm_check_add(win);
        elm_object_text_set(c1, "Checked option");
        elm_check_state_set(c1, EINA_TRUE);
        evas_object_size_hint_align_set(c1, 0.0, 0.5);
        Evas_Object *c2 = elm_check_add(win);
        elm_object_text_set(c2, "Unchecked option");
        evas_object_size_hint_align_set(c2, 0.0, 0.5);
        Evas_Object *c3 = elm_check_add(win);
        elm_object_text_set(c3, "Disabled option");
        elm_object_disabled_set(c3, EINA_TRUE);
        evas_object_size_hint_align_set(c3, 0.0, 0.5);
        Evas_Object *sw = elm_check_add(win);
        elm_object_style_set(sw, "toggle");
        elm_object_text_set(sw, "Switch:");
        elm_object_part_text_set(sw, "on", "ON");
        elm_object_part_text_set(sw, "off", "OFF");
        evas_object_size_hint_align_set(sw, 0.0, 0.5);
        evas_object_smart_callback_add(sw, "changed", on_switch_changed, st);
        elm_box_pack_end(ccol, c1); evas_object_show(c1);
        elm_box_pack_end(ccol, c2); evas_object_show(c2);
        elm_box_pack_end(ccol, c3); evas_object_show(c3);
        elm_box_pack_end(ccol, sw); evas_object_show(sw);

        Evas_Object *rcol = elm_box_add(win);
        const char *rlabels[3] = { "Wayland Native", "Hardware Accelerated", "Minimal Footprint" };
        Evas_Object *rgroup = NULL;
        for (int i = 0; i < 3; i++) {
            Evas_Object *rb = elm_radio_add(win);
            elm_radio_state_value_set(rb, i);
            elm_object_text_set(rb, rlabels[i]);
            if (rgroup) elm_radio_group_add(rb, rgroup);
            else rgroup = rb;
            elm_radio_value_pointer_set(rb, &st->radio_val);
            evas_object_size_hint_align_set(rb, 0.0, 0.5);
            evas_object_smart_callback_add(rb, "changed", on_radio_changed, st);
            elm_box_pack_end(rcol, rb);
            evas_object_show(rb);
        }
        elm_box_pack_end(srow, make_frame(win, "Checkboxes & Switch", ccol));
        elm_box_pack_end(srow, make_frame(win, "Radio Group", rcol));
        elm_box_pack_end(p, srow);
        evas_object_show(srow);

        Evas_Object *igrid = elm_table_add(win);
        elm_table_padding_set(igrid, 8, 6);
        evas_object_size_hint_weight_set(igrid, EVAS_HINT_EXPAND, 0.0);
        evas_object_size_hint_align_set(igrid, EVAS_HINT_FILL, EVAS_HINT_FILL);

        Evas_Object *l1 = elm_label_add(win); elm_object_text_set(l1, "Text entry:");
        Evas_Object *e1 = elm_entry_add(win);
        elm_entry_single_line_set(e1, EINA_TRUE);
        elm_entry_scrollable_set(e1, EINA_TRUE);
        elm_object_part_text_set(e1, "guide", "Type something here...");
        evas_object_size_hint_weight_set(e1, EVAS_HINT_EXPAND, 0.0);
        evas_object_size_hint_align_set(e1, EVAS_HINT_FILL, 0.5);

        Evas_Object *l2 = elm_label_add(win); elm_object_text_set(l2, "Password:");
        Evas_Object *e2 = elm_entry_add(win);
        elm_entry_single_line_set(e2, EINA_TRUE);
        elm_entry_password_set(e2, EINA_TRUE);
        elm_entry_scrollable_set(e2, EINA_TRUE);
        elm_object_part_text_set(e2, "guide", "Secret password...");
        evas_object_size_hint_weight_set(e2, EVAS_HINT_EXPAND, 0.0);
        evas_object_size_hint_align_set(e2, EVAS_HINT_FILL, 0.5);

        Evas_Object *l3 = elm_label_add(win); elm_object_text_set(l3, "Spinbox:");
        Evas_Object *sp = elm_spinner_add(win);
        elm_spinner_min_max_set(sp, 0, 100);
        elm_spinner_value_set(sp, 42);
        evas_object_size_hint_align_set(sp, EVAS_HINT_FILL, 0.5);

        Evas_Object *l4 = elm_label_add(win); elm_object_text_set(l4, "Dropdown:");
        Evas_Object *hs = elm_hoversel_add(win);
        elm_hoversel_hover_parent_set(hs, win);
        elm_object_text_set(hs, "EFL Elementary");
        elm_hoversel_item_add(hs, "Qt 6 Widgets", NULL, ELM_ICON_NONE, on_hoversel_item, st);
        elm_hoversel_item_add(hs, "GTK 4", NULL, ELM_ICON_NONE, on_hoversel_item, st);
        elm_hoversel_item_add(hs, "EFL Elementary", NULL, ELM_ICON_NONE, on_hoversel_item, st);
        elm_hoversel_item_add(hs, "tam-pane Wayland", NULL, ELM_ICON_NONE, on_hoversel_item, st);
        evas_object_size_hint_align_set(hs, EVAS_HINT_FILL, 0.5);

        Evas_Object *l5 = elm_label_add(win); elm_object_text_set(l5, "Slider:");
        Evas_Object *sl = elm_slider_add(win);
        elm_slider_min_max_set(sl, 0, 100);
        elm_slider_value_set(sl, 65);
        elm_slider_unit_format_set(sl, "%1.0f%%");
        evas_object_size_hint_weight_set(sl, EVAS_HINT_EXPAND, 0.0);
        evas_object_size_hint_align_set(sl, EVAS_HINT_FILL, 0.5);
        evas_object_smart_callback_add(sl, "changed", on_slider_changed, st);

        Evas_Object *l6 = elm_label_add(win); elm_object_text_set(l6, "Linked bar:");
        st->linked_bar = elm_progressbar_add(win);
        elm_progressbar_value_set(st->linked_bar, 0.65);
        evas_object_size_hint_weight_set(st->linked_bar, EVAS_HINT_EXPAND, 0.0);
        evas_object_size_hint_align_set(st->linked_bar, EVAS_HINT_FILL, 0.5);

        elm_table_pack(igrid, l1, 0, 0, 1, 1); evas_object_show(l1);
        elm_table_pack(igrid, e1, 1, 0, 1, 1); evas_object_show(e1);
        elm_table_pack(igrid, l2, 2, 0, 1, 1); evas_object_show(l2);
        elm_table_pack(igrid, e2, 3, 0, 1, 1); evas_object_show(e2);
        elm_table_pack(igrid, l3, 0, 1, 1, 1); evas_object_show(l3);
        elm_table_pack(igrid, sp, 1, 1, 1, 1); evas_object_show(sp);
        elm_table_pack(igrid, l4, 2, 1, 1, 1); evas_object_show(l4);
        elm_table_pack(igrid, hs, 3, 1, 1, 1); evas_object_show(hs);
        elm_table_pack(igrid, l5, 0, 2, 1, 1); evas_object_show(l5);
        elm_table_pack(igrid, sl, 1, 2, 3, 1); evas_object_show(sl);
        elm_table_pack(igrid, l6, 0, 3, 1, 1); evas_object_show(l6);
        elm_table_pack(igrid, st->linked_bar, 1, 3, 3, 1); evas_object_show(st->linked_bar);
        elm_box_pack_end(p, make_frame(win, "Inputs, Range & Selection", igrid));
    }

    // =========================================================================
    // TAB 2: Text & Typography
    // =========================================================================
    {
        Evas_Object *p = st->pages[1];
        Evas_Object *tbox = elm_box_add(win);
        Evas_Object *ld = elm_label_add(win);
        elm_object_text_set(ld, "<font_size=20><b>Display Heading — Evas Textblock Typography</b></font_size>");
        evas_object_size_hint_align_set(ld, 0.0, 0.5);
        Evas_Object *lh = elm_label_add(win);
        elm_object_text_set(lh, "<font_size=15><b>Section Heading — Balanced Hierarchy</b></font_size>");
        evas_object_size_hint_align_set(lh, 0.0, 0.5);
        Evas_Object *lb = elm_label_add(win);
        elm_label_line_wrap_set(lb, ELM_WRAP_WORD);
        elm_object_text_set(lb,
            "Body copy: Compare kerning, line height, and hinting across Qt 6, GTK 4, and EFL. "
            "Elementary markup supports <b>bold</b>, <i>italic</i>, "
            "<color=#60a5fa>colored accents</color>, and <font=Monospace>inline_code()</font>.");
        evas_object_size_hint_weight_set(lb, EVAS_HINT_EXPAND, 0.0);
        evas_object_size_hint_align_set(lb, EVAS_HINT_FILL, 0.5);
        Evas_Object *lc = elm_label_add(win);
        elm_object_text_set(lc, "<font_size=10><color=#9ca3af>Caption text — secondary metadata, timestamps, and subtle hints.</color></font_size>");
        evas_object_size_hint_align_set(lc, 0.0, 0.5);
        elm_box_pack_end(tbox, ld); evas_object_show(ld);
        elm_box_pack_end(tbox, lh); evas_object_show(lh);
        elm_box_pack_end(tbox, lb); evas_object_show(lb);
        elm_box_pack_end(tbox, lc); evas_object_show(lc);
        elm_box_pack_end(p, make_frame(win, "Typography Scale & Rich Text", tbox));

        Evas_Object *erow = elm_box_add(win);
        elm_box_horizontal_set(erow, EINA_TRUE);
        elm_box_homogeneous_set(erow, EINA_TRUE);
        elm_box_padding_set(erow, 10, 0);
        evas_object_size_hint_weight_set(erow, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
        evas_object_size_hint_align_set(erow, EVAS_HINT_FILL, EVAS_HINT_FILL);

        Evas_Object *ecol = elm_box_add(win);
        evas_object_size_hint_weight_set(ecol, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
        evas_object_size_hint_align_set(ecol, EVAS_HINT_FILL, EVAS_HINT_FILL);
        Evas_Object *me = elm_entry_add(win);
        elm_entry_scrollable_set(me, EINA_TRUE);
        elm_entry_line_wrap_set(me, ELM_WRAP_MIXED);
        elm_entry_entry_set(me,
            "Edit this text to test cursor movement, selection, clipboard, and wrapping.<br/>"
            "Line 2: The quick brown fox jumps over the lazy dog 0123456789.");
        evas_object_size_hint_weight_set(me, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
        evas_object_size_hint_align_set(me, EVAS_HINT_FILL, EVAS_HINT_FILL);
        evas_object_smart_callback_add(me, "changed", on_multi_entry_changed, st);
        st->count_lbl = elm_label_add(win);
        evas_object_size_hint_align_set(st->count_lbl, 0.0, 0.5);
        on_multi_entry_changed(st, me, NULL);
        elm_box_pack_end(ecol, me); evas_object_show(me);
        elm_box_pack_end(ecol, st->count_lbl); evas_object_show(st->count_lbl);

        Evas_Object *ce = elm_entry_add(win);
        elm_entry_scrollable_set(ce, EINA_TRUE);
        elm_entry_editable_set(ce, EINA_FALSE);
        elm_entry_entry_set(ce,
            "<font=Monospace>/* EFL Elementary callback example */<br/>"
            "Evas_Object *btn = elm_button_add(win);<br/>"
            "elm_object_text_set(btn, \"Launch\");<br/>"
            "evas_object_smart_callback_add(btn, \"clicked\", on_click, NULL);</font>");
        evas_object_size_hint_weight_set(ce, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
        evas_object_size_hint_align_set(ce, EVAS_HINT_FILL, EVAS_HINT_FILL);

        Evas_Object *fr1 = make_frame(win, "Editable Multi-line Text", ecol);
        Evas_Object *fr2 = make_frame(win, "Read-Only Monospace Code Sample", ce);
        evas_object_size_hint_weight_set(fr1, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
        evas_object_size_hint_weight_set(fr2, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
        elm_box_pack_end(erow, fr1);
        elm_box_pack_end(erow, fr2);
        elm_box_pack_end(p, erow);
        evas_object_show(erow);
    }

    // =========================================================================
    // TAB 3: Lists & Data
    // =========================================================================
    {
        Evas_Object *p = st->pages[2];
        Evas_Object *lrow = elm_box_add(win);
        elm_box_horizontal_set(lrow, EINA_TRUE);
        elm_box_homogeneous_set(lrow, EINA_TRUE);
        elm_box_padding_set(lrow, 10, 0);
        evas_object_size_hint_weight_set(lrow, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
        evas_object_size_hint_align_set(lrow, EVAS_HINT_FILL, EVAS_HINT_FILL);

        Evas_Object *lcol = elm_box_add(win);
        Evas_Object *lst = elm_list_add(win);
        evas_object_size_hint_weight_set(lst, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
        evas_object_size_hint_align_set(lst, EVAS_HINT_FILL, EVAS_HINT_FILL);
        const struct { const char *icon; const char *label; } litems[] = {
            { "home", "tam-pane — Wayland Compositor" },
            { "apps", "tam-last — Terminal Emulator" },
            { "file", "tam-view — Markdown & Mermaid Viewer" },
            { "folder", "tam-file — File Manager" },
            { "edit", "tam-with — Toolkit Showcase" },
        };
        for (size_t i = 0; i < sizeof(litems) / sizeof(litems[0]); i++) {
            Evas_Object *ic = elm_icon_add(win);
            elm_icon_standard_set(ic, litems[i].icon);
            elm_list_item_append(lst, litems[i].label, ic, NULL, on_list_selected, st);
        }
        elm_list_go(lst);
        st->list_sel_lbl = elm_label_add(win);
        elm_object_text_set(st->list_sel_lbl, "Selected: (none)");
        evas_object_size_hint_align_set(st->list_sel_lbl, 0.0, 0.5);
        elm_box_pack_end(lcol, lst); evas_object_show(lst);
        elm_box_pack_end(lcol, st->list_sel_lbl); evas_object_show(st->list_sel_lbl);

        Evas_Object *tbl = elm_table_add(win);
        elm_table_padding_set(tbl, 10, 6);
        const char *rows_data[][3] = {
            { "<b>Toolkit</b>", "<b>Language</b>", "<b>Wayland</b>" },
            { "Qt 6 Widgets", "C++17", "Native (libqwayland)" },
            { "GTK 4", "C17", "Native (GDK Wayland)" },
            { "EFL Elementary", "C17", "ecore_wl2 (wayland_shm)" },
            { "Cairo 2D", "C", "Image / Surface Drawing" },
            { "Elm_Fileselector", "C", "In-Toolkit Picker" },
        };
        for (int r = 0; r < 6; r++) {
            for (int c = 0; c < 3; c++) {
                Evas_Object *cell = elm_label_add(win);
                elm_object_text_set(cell, rows_data[r][c]);
                evas_object_size_hint_align_set(cell, 0.0, 0.5);
                elm_table_pack(tbl, cell, c, r, 1, 1);
                evas_object_show(cell);
            }
        }

        Evas_Object *fr1 = make_frame(win, "Selectable List", lcol);
        Evas_Object *fr2 = make_frame(win, "Multi-Column Data Table", tbl);
        evas_object_size_hint_weight_set(fr1, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
        evas_object_size_hint_weight_set(fr2, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
        elm_box_pack_end(lrow, fr1);
        elm_box_pack_end(lrow, fr2);
        elm_box_pack_end(p, lrow);
        evas_object_show(lrow);

        Evas_Object *prow = elm_box_add(win);
        elm_box_horizontal_set(prow, EINA_TRUE);
        elm_box_padding_set(prow, 10, 0);
        st->pulse_bar = elm_progressbar_add(win);
        elm_progressbar_value_set(st->pulse_bar, 0.5);
        evas_object_size_hint_weight_set(st->pulse_bar, EVAS_HINT_EXPAND, 0.0);
        evas_object_size_hint_align_set(st->pulse_bar, EVAS_HINT_FILL, 0.5);
        st->wheel_bar = elm_progressbar_add(win);
        elm_object_style_set(st->wheel_bar, "wheel");
        elm_progressbar_pulse_set(st->wheel_bar, EINA_TRUE);
        Evas_Object *pbtn = elm_button_add(win);
        elm_object_text_set(pbtn, "Toggle Busy Pulse & Wheel");
        evas_object_smart_callback_add(pbtn, "clicked", on_pulse_toggle, st);
        elm_box_pack_end(prow, st->pulse_bar); evas_object_show(st->pulse_bar);
        elm_box_pack_end(prow, st->wheel_bar); evas_object_show(st->wheel_bar);
        elm_box_pack_end(prow, pbtn); evas_object_show(pbtn);
        elm_box_pack_end(p, make_frame(win, "Activity & Progress", prow));
    }

    // =========================================================================
    // TAB 4: Graphics & Drawing
    // =========================================================================
    {
        Evas_Object *p = st->pages[3];
        st->canvas_img = evas_object_image_filled_add(evas_object_evas_get(win));
        evas_object_size_hint_min_set(st->canvas_img, 520, 290);
        evas_object_size_hint_weight_set(st->canvas_img, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
        evas_object_size_hint_align_set(st->canvas_img, EVAS_HINT_FILL, EVAS_HINT_FILL);
        evas_object_event_callback_add(st->canvas_img, EVAS_CALLBACK_RESIZE, on_canvas_resize, st);
        elm_box_pack_end(p, st->canvas_img);
        evas_object_show(st->canvas_img);

        Evas_Object *gctrl = elm_box_add(win);
        elm_box_horizontal_set(gctrl, EINA_TRUE);
        elm_box_padding_set(gctrl, 8, 0);
        evas_object_size_hint_weight_set(gctrl, EVAS_HINT_EXPAND, 0.0);
        evas_object_size_hint_align_set(gctrl, EVAS_HINT_FILL, 0.5);

        Evas_Object *achk = elm_check_add(win);
        elm_object_text_set(achk, "Animate");
        elm_check_state_set(achk, EINA_TRUE);
        evas_object_smart_callback_add(achk, "changed", on_anim_chk_changed, st);

        st->angle_slider = elm_slider_add(win);
        elm_object_text_set(st->angle_slider, "Angle:");
        elm_slider_min_max_set(st->angle_slider, 0, 360);
        elm_slider_value_set(st->angle_slider, 25);
        elm_slider_unit_format_set(st->angle_slider, "%1.0f deg");
        evas_object_size_hint_weight_set(st->angle_slider, EVAS_HINT_EXPAND, 0.0);
        evas_object_size_hint_align_set(st->angle_slider, EVAS_HINT_FILL, 0.5);
        evas_object_smart_callback_add(st->angle_slider, "changed", on_angle_slider_changed, st);

        Evas_Object *rbtn = elm_button_add(win);
        elm_object_text_set(rbtn, "Reset Angle");
        evas_object_smart_callback_add(rbtn, "clicked", on_reset_angle, st);

        elm_box_pack_end(gctrl, achk); evas_object_show(achk);
        elm_box_pack_end(gctrl, st->angle_slider); evas_object_show(st->angle_slider);
        elm_box_pack_end(gctrl, rbtn); evas_object_show(rbtn);
        elm_box_pack_end(p, gctrl);
        evas_object_show(gctrl);

        Evas_Object *ibar = elm_box_add(win);
        elm_box_horizontal_set(ibar, EINA_TRUE);
        elm_box_padding_set(ibar, 18, 0);
        const char *icons[] = { "home", "folder", "file", "apps", "edit", "delete" };
        for (size_t i = 0; i < sizeof(icons) / sizeof(icons[0]); i++) {
            Evas_Object *ic = elm_icon_add(win);
            elm_icon_standard_set(ic, icons[i]);
            evas_object_size_hint_min_set(ic, 28, 28);
            elm_box_pack_end(ibar, ic);
            evas_object_show(ic);
        }
        elm_box_pack_end(p, make_frame(win, "Standard Theme Icons", ibar));
        st->anim_timer = ecore_timer_add(0.033, on_anim_tick, st);
    }

    // =========================================================================
    // TAB 5: Dialogs & File Pickers
    // =========================================================================
    {
        Evas_Object *p = st->pages[4];
        Evas_Object *dgrid = elm_table_add(win);
        elm_table_padding_set(dgrid, 10, 10);
        elm_table_homogeneous_set(dgrid, EINA_TRUE);
        evas_object_size_hint_weight_set(dgrid, EVAS_HINT_EXPAND, 0.0);
        evas_object_size_hint_align_set(dgrid, EVAS_HINT_FILL, EVAS_HINT_FILL);

        struct { const char *lbl; Evas_Smart_Cb cb; } dbtns[] = {
            { "Open File Picker...", on_open_file_btn },
            { "Save File Picker...", on_save_file_btn },
            { "Select Folder...", on_folder_btn },
            { "Alert / Confirm Dialog...", on_alert_btn },
            { "Color Picker...", on_color_btn },
        };
        for (int i = 0; i < 5; i++) {
            Evas_Object *b = elm_button_add(win);
            elm_object_text_set(b, dbtns[i].lbl);
            evas_object_smart_callback_add(b, "clicked", dbtns[i].cb, st);
            evas_object_size_hint_weight_set(b, EVAS_HINT_EXPAND, 0.0);
            evas_object_size_hint_align_set(b, EVAS_HINT_FILL, 0.5);
            elm_table_pack(dgrid, b, i % 3, i / 3, 1, 1);
            evas_object_show(b);
        }

        Evas_Object *fhs = elm_hoversel_add(win);
        elm_hoversel_hover_parent_set(fhs, win);
        elm_object_text_set(fhs, "Font Picker...");
        elm_hoversel_item_add(fhs, "Sans", NULL, ELM_ICON_NONE, on_font_item, st);
        elm_hoversel_item_add(fhs, "Serif", NULL, ELM_ICON_NONE, on_font_item, st);
        elm_hoversel_item_add(fhs, "Monospace", NULL, ELM_ICON_NONE, on_font_item, st);
        evas_object_size_hint_weight_set(fhs, EVAS_HINT_EXPAND, 0.0);
        evas_object_size_hint_align_set(fhs, EVAS_HINT_FILL, 0.5);
        elm_table_pack(dgrid, fhs, 2, 1, 1, 1);
        evas_object_show(fhs);

        elm_box_pack_end(p, dgrid);
        evas_object_show(dgrid);

        Evas_Object *rcol = elm_box_add(win);
        elm_box_padding_set(rcol, 0, 8);
        st->dialog_res_lbl = elm_label_add(win);
        elm_label_line_wrap_set(st->dialog_res_lbl, ELM_WRAP_CHAR);
        elm_object_text_set(st->dialog_res_lbl, "Click any button above to test EFL in-toolkit pickers & dialogs.");
        evas_object_size_hint_weight_set(st->dialog_res_lbl, EVAS_HINT_EXPAND, 0.0);
        evas_object_size_hint_align_set(st->dialog_res_lbl, EVAS_HINT_FILL, 0.5);

        st->swatch_rect = evas_object_rectangle_add(evas_object_evas_get(win));
        evas_object_color_set(st->swatch_rect, st->swatch_r, st->swatch_g, st->swatch_b, 255);
        evas_object_size_hint_min_set(st->swatch_rect, 160, 36);
        evas_object_size_hint_align_set(st->swatch_rect, 0.0, 0.5);

        st->font_sample_lbl = elm_label_add(win);
        elm_object_text_set(st->font_sample_lbl, "Font preview: The quick brown fox jumps over the lazy dog.");
        evas_object_size_hint_align_set(st->font_sample_lbl, 0.0, 0.5);

        elm_box_pack_end(rcol, st->dialog_res_lbl); evas_object_show(st->dialog_res_lbl);
        elm_box_pack_end(rcol, st->swatch_rect); evas_object_show(st->swatch_rect);
        elm_box_pack_end(rcol, st->font_sample_lbl); evas_object_show(st->font_sample_lbl);
        elm_box_pack_end(p, make_frame(win, "Dialog Result", rcol));
    }

    // Bottom status bar
    st->status_lbl = elm_label_add(win);
    evas_object_size_hint_weight_set(st->status_lbl, EVAS_HINT_EXPAND, 0.0);
    evas_object_size_hint_align_set(st->status_lbl, 0.0, 0.5);
    elm_box_pack_end(root, st->status_lbl);
    evas_object_show(st->status_lbl);

    char init_msg[160];
    snprintf(init_msg, sizeof(init_msg), "Ready — %s (%s)", title, eng ? eng : "default");
    set_status(st, init_msg);

    elm_toolbar_item_selected_set(first_tab, EINA_TRUE);
    show_page(st, 0);

    evas_object_resize(win, 920, 680);
    evas_object_show(win);
    render_canvas(st);

    elm_run();

    if (st->anim_timer) ecore_timer_del(st->anim_timer);
    free(st);
    return 0;
}
ELM_MAIN()
