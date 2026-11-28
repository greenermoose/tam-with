#define _POSIX_C_SOURCE 200809L

#include <cairo.h>
#include <gtk/gtk.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef TAM_WITH_VERSION
#define TAM_WITH_VERSION "0.1.0"
#endif

typedef struct {
    GtkWindow *win;
    GtkLabel *status_lbl;
    GtkLabel *click_lbl;
    GtkLabel *count_lbl;
    GtkLabel *list_sel_lbl;
    GtkLabel *dialog_res_lbl;
    GtkLabel *font_sample_lbl;
    GtkWidget *swatch_area;
    GtkWidget *drawing_area;
    GtkRange *angle_scale;
    GtkProgressBar *pulse_bar;
    GtkSpinner *spinner;
    GdkRGBA swatch_color;
    int clicks;
    double angle_deg;
    gboolean animating;
    gboolean pulsing;
    guint anim_source;
    guint pulse_source;
} AppState;

static void set_status(AppState *st, const char *msg) {
    gtk_label_set_text(st->status_lbl, msg);
}

static void on_btn_clicked(GtkButton *btn, gpointer user_data) {
    AppState *st = (AppState *)user_data;
    const char *name = (const char *)g_object_get_data(G_OBJECT(btn), "btn-name");
    st->clicks++;
    char buf[160];
    snprintf(buf, sizeof(buf), "Button clicks: %d (last: %s)", st->clicks, name ? name : "Button");
    gtk_label_set_text(st->click_lbl, buf);
    snprintf(buf, sizeof(buf), "Clicked %s", name ? name : "Button");
    set_status(st, buf);
}

static void on_toggle_toggled(GtkToggleButton *btn, gpointer user_data) {
    AppState *st = (AppState *)user_data;
    gboolean active = gtk_toggle_button_get_active(btn);
    st->clicks++;
    char buf[160];
    snprintf(buf, sizeof(buf), "Button clicks: %d (last: Toggle [%s])", st->clicks, active ? "ON" : "OFF");
    gtk_label_set_text(st->click_lbl, buf);
    set_status(st, active ? "Toggle button ON" : "Toggle button OFF");
}

static gboolean on_switch_state(GtkSwitch *sw, gboolean state, gpointer user_data) {
    (void)sw;
    AppState *st = (AppState *)user_data;
    set_status(st, state ? "Switch turned ON" : "Switch turned OFF");
    return FALSE;
}

static void on_radio_toggled(GtkCheckButton *btn, gpointer user_data) {
    AppState *st = (AppState *)user_data;
    if (gtk_check_button_get_active(btn)) {
        char buf[128];
        snprintf(buf, sizeof(buf), "Selected radio: %s", gtk_check_button_get_label(btn));
        set_status(st, buf);
    }
}

static void on_slider_changed(GtkRange *range, gpointer user_data) {
    GtkProgressBar *pbar = (GtkProgressBar *)g_object_get_data(G_OBJECT(range), "linked-bar");
    AppState *st = (AppState *)user_data;
    double val = gtk_range_get_value(range);
    if (pbar) {
        gtk_progress_bar_set_fraction(pbar, val / 100.0);
        char txt[32];
        snprintf(txt, sizeof(txt), "%d%%", (int)val);
        gtk_progress_bar_set_text(pbar, txt);
    }
    char buf[64];
    snprintf(buf, sizeof(buf), "Slider value: %d%%", (int)val);
    set_status(st, buf);
}

static void on_dropdown_changed(GObject *obj, GParamSpec *pspec, gpointer user_data) {
    (void)pspec;
    AppState *st = (AppState *)user_data;
    GtkDropDown *dd = GTK_DROP_DOWN(obj);
    GtkStringObject *item = GTK_STRING_OBJECT(gtk_drop_down_get_selected_item(dd));
    if (item) {
        char buf[128];
        snprintf(buf, sizeof(buf), "Dropdown selected: %s", gtk_string_object_get_string(item));
        set_status(st, buf);
    }
}

static void update_text_counts(GtkTextBuffer *buf, gpointer user_data) {
    AppState *st = (AppState *)user_data;
    GtkTextIter start, end;
    gtk_text_buffer_get_bounds(buf, &start, &end);
    char *text = gtk_text_buffer_get_text(buf, &start, &end, FALSE);
    int chars = (int)g_utf8_strlen(text, -1);
    int words = 0;
    gboolean in_word = FALSE;
    for (const char *p = text; *p; p++) {
        if (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r') {
            in_word = FALSE;
        } else if (!in_word) {
            in_word = TRUE;
            words++;
        }
    }
    g_free(text);
    char out[96];
    snprintf(out, sizeof(out), "Characters: %d  |  Words: %d", chars, words);
    gtk_label_set_text(st->count_lbl, out);
}

static void on_list_row_selected(GtkListBox *box, GtkListBoxRow *row, gpointer user_data) {
    (void)box;
    AppState *st = (AppState *)user_data;
    if (!row) return;
    const char *label = (const char *)g_object_get_data(G_OBJECT(row), "item-label");
    if (label) {
        char buf[160];
        snprintf(buf, sizeof(buf), "Selected: %s", label);
        gtk_label_set_text(st->list_sel_lbl, buf);
        snprintf(buf, sizeof(buf), "List item: %s", label);
        set_status(st, buf);
    }
}

static gboolean pulse_tick(gpointer user_data) {
    AppState *st = (AppState *)user_data;
    if (!st->pulsing) return G_SOURCE_REMOVE;
    gtk_progress_bar_pulse(st->pulse_bar);
    return G_SOURCE_CONTINUE;
}

static void on_pulse_toggled(GtkToggleButton *btn, gpointer user_data) {
    AppState *st = (AppState *)user_data;
    st->pulsing = gtk_toggle_button_get_active(btn);
    if (st->pulsing) {
        gtk_spinner_start(st->spinner);
        if (!st->pulse_source) {
            st->pulse_source = g_timeout_add(90, pulse_tick, st);
        }
        set_status(st, "Indeterminate progress & spinner active");
    } else {
        gtk_spinner_stop(st->spinner);
        if (st->pulse_source) {
            g_source_remove(st->pulse_source);
            st->pulse_source = 0;
        }
        gtk_progress_bar_set_fraction(st->pulse_bar, 0.5);
        set_status(st, "Determinate progress (50%)");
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

static void on_canvas_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer user_data) {
    (void)area;
    AppState *st = (AppState *)user_data;

    // Background gradient
    cairo_pattern_t *bg = cairo_pattern_create_linear(0, 0, w, h);
    cairo_pattern_add_color_stop_rgb(bg, 0.0, 24 / 255.0, 30 / 255.0, 42 / 255.0);
    cairo_pattern_add_color_stop_rgb(bg, 1.0, 36 / 255.0, 46 / 255.0, 66 / 255.0);
    cairo_set_source(cr, bg);
    cairo_paint(cr);
    cairo_pattern_destroy(bg);

    // Subtle grid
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
    cairo_show_text(cr, "Cairo 2D");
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
    snprintf(cap, sizeof(cap), "GTK 4 GtkDrawingArea + Cairo  |  angle: %d deg", (int)st->angle_deg);
    cairo_move_to(cr, 16, h - 12);
    cairo_show_text(cr, cap);
}

static void on_swatch_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer user_data) {
    (void)area;
    AppState *st = (AppState *)user_data;
    gdk_cairo_set_source_rgba(cr, &st->swatch_color);
    cairo_rectangle(cr, 0, 0, w, h);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 0.2, 0.2, 0.2);
    cairo_set_line_width(cr, 1.5);
    cairo_rectangle(cr, 0.5, 0.5, w - 1, h - 1);
    cairo_stroke(cr);
}

static gboolean anim_tick(gpointer user_data) {
    AppState *st = (AppState *)user_data;
    if (!st->animating) return G_SOURCE_REMOVE;
    st->angle_deg = fmod(st->angle_deg + 2.0, 360.0);
    gtk_range_set_value(st->angle_scale, st->angle_deg);
    gtk_widget_queue_draw(st->drawing_area);
    return G_SOURCE_CONTINUE;
}

static void on_anim_toggled(GtkCheckButton *chk, gpointer user_data) {
    AppState *st = (AppState *)user_data;
    st->animating = gtk_check_button_get_active(chk);
    if (st->animating && !st->anim_source) {
        st->anim_source = g_timeout_add(33, anim_tick, st);
    } else if (!st->animating && st->anim_source) {
        g_source_remove(st->anim_source);
        st->anim_source = 0;
    }
}

static void on_angle_changed(GtkRange *range, gpointer user_data) {
    AppState *st = (AppState *)user_data;
    st->angle_deg = gtk_range_get_value(range);
    gtk_widget_queue_draw(st->drawing_area);
}

static void on_reset_angle(GtkButton *btn, gpointer user_data) {
    (void)btn;
    AppState *st = (AppState *)user_data;
    st->angle_deg = 25.0;
    gtk_range_set_value(st->angle_scale, 25.0);
    gtk_widget_queue_draw(st->drawing_area);
}

static void preview_file_to_label(AppState *st, const char *prefix, GFile *file) {
    char *path = g_file_get_path(file);
    if (!path) return;
    struct stat sb;
    long sz = (stat(path, &sb) == 0) ? (long)sb.st_size : -1;
    char line[120] = "(unreadable)";
    FILE *fp = fopen(path, "r");
    if (fp) {
        if (fgets(line, sizeof(line), fp)) {
            line[strcspn(line, "\r\n")] = '\0';
        } else {
            snprintf(line, sizeof(line), "(empty)");
        }
        fclose(fp);
    }
    char out[512];
    if (sz >= 0) {
        snprintf(out, sizeof(out), "%s: %s (%ld bytes)\nFirst line: %s", prefix, path, sz, line);
    } else {
        snprintf(out, sizeof(out), "%s: %s", prefix, path);
    }
    gtk_label_set_text(st->dialog_res_lbl, out);
    char sbuf[256];
    snprintf(sbuf, sizeof(sbuf), "%s: %s", prefix, path);
    set_status(st, sbuf);
    g_free(path);
}

static void on_open_done(GObject *src, GAsyncResult *res, gpointer user_data) {
    AppState *st = (AppState *)user_data;
    GFile *f = gtk_file_dialog_open_finish(GTK_FILE_DIALOG(src), res, NULL);
    if (f) {
        preview_file_to_label(st, "Opened", f);
        g_object_unref(f);
    } else {
        set_status(st, "Open file canceled");
    }
}

static void on_save_done(GObject *src, GAsyncResult *res, gpointer user_data) {
    AppState *st = (AppState *)user_data;
    GFile *f = gtk_file_dialog_save_finish(GTK_FILE_DIALOG(src), res, NULL);
    if (f) {
        char *path = g_file_get_path(f);
        char buf[300];
        snprintf(buf, sizeof(buf), "Save destination: %s", path ? path : "(uri)");
        gtk_label_set_text(st->dialog_res_lbl, buf);
        set_status(st, buf);
        g_free(path);
        g_object_unref(f);
    } else {
        set_status(st, "Save file canceled");
    }
}

static void on_folder_done(GObject *src, GAsyncResult *res, gpointer user_data) {
    AppState *st = (AppState *)user_data;
    GFile *f = gtk_file_dialog_select_folder_finish(GTK_FILE_DIALOG(src), res, NULL);
    if (f) {
        char *path = g_file_get_path(f);
        char buf[300];
        snprintf(buf, sizeof(buf), "Selected folder: %s", path ? path : "(uri)");
        gtk_label_set_text(st->dialog_res_lbl, buf);
        set_status(st, buf);
        g_free(path);
        g_object_unref(f);
    } else {
        set_status(st, "Folder selection canceled");
    }
}

static void on_alert_done(GObject *src, GAsyncResult *res, gpointer user_data) {
    AppState *st = (AppState *)user_data;
    int idx = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(src), res, NULL);
    const char *ans = (idx == 1) ? "Yes" : "No";
    char buf[96];
    snprintf(buf, sizeof(buf), "Confirmation dialog response: %s", ans);
    gtk_label_set_text(st->dialog_res_lbl, buf);
    set_status(st, buf);
}

static void on_color_done(GObject *src, GAsyncResult *res, gpointer user_data) {
    AppState *st = (AppState *)user_data;
    GdkRGBA *c = gtk_color_dialog_choose_rgba_finish(GTK_COLOR_DIALOG(src), res, NULL);
    if (c) {
        st->swatch_color = *c;
        gtk_widget_queue_draw(st->swatch_area);
        char *str = gdk_rgba_to_string(c);
        char buf[128];
        snprintf(buf, sizeof(buf), "Picked color: %s", str);
        gtk_label_set_text(st->dialog_res_lbl, buf);
        set_status(st, buf);
        g_free(str);
        gdk_rgba_free(c);
    }
}

static void on_font_done(GObject *src, GAsyncResult *res, gpointer user_data) {
    AppState *st = (AppState *)user_data;
    PangoFontDescription *desc = gtk_font_dialog_choose_font_finish(GTK_FONT_DIALOG(src), res, NULL);
    if (desc) {
        char *fstr = pango_font_description_to_string(desc);
        PangoAttrList *attrs = pango_attr_list_new();
        pango_attr_list_insert(attrs, pango_attr_font_desc_new(desc));
        gtk_label_set_attributes(st->font_sample_lbl, attrs);
        pango_attr_list_unref(attrs);
        char buf[160];
        snprintf(buf, sizeof(buf), "Picked font: %s", fstr);
        gtk_label_set_text(st->dialog_res_lbl, buf);
        set_status(st, buf);
        g_free(fstr);
        pango_font_description_free(desc);
    }
}

static void on_open_clicked(GtkButton *b, gpointer user_data) {
    (void)b;
    AppState *st = (AppState *)user_data;
    GtkFileDialog *dlg = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dlg, "Open File (GTK 4)");
    gtk_file_dialog_open(dlg, st->win, NULL, on_open_done, st);
    g_object_unref(dlg);
}

static void on_save_clicked(GtkButton *b, gpointer user_data) {
    (void)b;
    AppState *st = (AppState *)user_data;
    GtkFileDialog *dlg = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dlg, "Save File (GTK 4)");
    gtk_file_dialog_set_initial_name(dlg, "example.txt");
    gtk_file_dialog_save(dlg, st->win, NULL, on_save_done, st);
    g_object_unref(dlg);
}

static void on_folder_clicked(GtkButton *b, gpointer user_data) {
    (void)b;
    AppState *st = (AppState *)user_data;
    GtkFileDialog *dlg = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dlg, "Select Folder (GTK 4)");
    gtk_file_dialog_select_folder(dlg, st->win, NULL, on_folder_done, st);
    g_object_unref(dlg);
}

static void on_alert_clicked(GtkButton *b, gpointer user_data) {
    (void)b;
    AppState *st = (AppState *)user_data;
    GtkAlertDialog *dlg = gtk_alert_dialog_new("GTK 4 Confirmation");
    gtk_alert_dialog_set_detail(dlg, "Do you like how GTK 4 widgets look on tam-pane?");
    const char *buttons[] = { "No", "Yes", NULL };
    gtk_alert_dialog_set_buttons(dlg, buttons);
    gtk_alert_dialog_set_default_button(dlg, 1);
    gtk_alert_dialog_choose(dlg, st->win, NULL, on_alert_done, st);
    g_object_unref(dlg);
}

static void on_color_clicked(GtkButton *b, gpointer user_data) {
    (void)b;
    AppState *st = (AppState *)user_data;
    GtkColorDialog *dlg = gtk_color_dialog_new();
    gtk_color_dialog_set_title(dlg, "Pick Color (GTK 4)");
    gtk_color_dialog_choose_rgba(dlg, st->win, &st->swatch_color, NULL, on_color_done, st);
    g_object_unref(dlg);
}

static void on_font_clicked(GtkButton *b, gpointer user_data) {
    (void)b;
    AppState *st = (AppState *)user_data;
    GtkFontDialog *dlg = gtk_font_dialog_new();
    gtk_font_dialog_set_title(dlg, "Pick Font (GTK 4)");
    gtk_font_dialog_choose_font(dlg, st->win, NULL, NULL, on_font_done, st);
    g_object_unref(dlg);
}

static GtkWidget *make_frame(const char *title, GtkWidget *child) {
    GtkWidget *frame = gtk_frame_new(title);
    gtk_widget_set_margin_top(child, 8);
    gtk_widget_set_margin_bottom(child, 8);
    gtk_widget_set_margin_start(child, 10);
    gtk_widget_set_margin_end(child, 10);
    gtk_frame_set_child(GTK_FRAME(frame), child);
    return frame;
}

static void on_window_destroy(GtkWidget *w, gpointer user_data) {
    (void)w;
    AppState *st = (AppState *)user_data;
    if (st->anim_source) g_source_remove(st->anim_source);
    if (st->pulse_source) g_source_remove(st->pulse_source);
    g_free(st);
}

static void on_activate(GtkApplication *app, gpointer user_data) {
    (void)user_data;
    AppState *st = g_new0(AppState, 1);
    st->angle_deg = 25.0;
    st->animating = TRUE;
    gdk_rgba_parse(&st->swatch_color, "#3b82f6");

    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_string(css,
        ".banner-box { padding: 8px 12px; border-radius: 6px; background: alpha(@theme_fg_color, 0.06); }"
        ".display-text { font-size: 20px; font-weight: bold; }"
        ".heading-text { font-size: 15px; font-weight: 600; }"
        ".caption-text { font-size: 11px; opacity: 0.72; }"
        ".mono-text { font-family: monospace; font-size: 12px; }"
        ".tbl-hdr { font-weight: bold; padding: 4px 8px; background: alpha(@theme_fg_color, 0.08); }"
        ".tbl-cell { padding: 4px 8px; }"
        ".status-bar { padding: 4px 8px; border-top: 1px solid alpha(@theme_fg_color, 0.15); }");
    gtk_style_context_add_provider_for_display(gdk_display_get_default(),
        GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);

    GtkWidget *win = gtk_application_window_new(app);
    st->win = GTK_WINDOW(win);
    char title[128];
    snprintf(title, sizeof(title), "tam-with — GTK %u.%u.%u",
             gtk_get_major_version(), gtk_get_minor_version(), gtk_get_micro_version());
    gtk_window_set_title(st->win, title);
    gtk_window_set_default_size(st->win, 920, 680);
    g_signal_connect(win, "destroy", G_CALLBACK(on_window_destroy), st);

    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_top(root, 12);
    gtk_widget_set_margin_bottom(root, 8);
    gtk_widget_set_margin_start(root, 14);
    gtk_widget_set_margin_end(root, 14);
    gtk_window_set_child(st->win, root);

    // Top banner
    GtkWidget *banner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_add_css_class(banner, "banner-box");
    GtkWidget *t_lbl = gtk_label_new(NULL);
    char bmarkup[160];
    snprintf(bmarkup, sizeof(bmarkup), "<b><big>%s</big></b>", title);
    gtk_label_set_markup(GTK_LABEL(t_lbl), bmarkup);
    gtk_widget_set_hexpand(t_lbl, TRUE);
    gtk_widget_set_halign(t_lbl, GTK_ALIGN_START);
    GdkDisplay *disp = gdk_display_get_default();
    const char *backend = disp ? G_OBJECT_TYPE_NAME(disp) : "unknown";
    char rmarkup[160];
    snprintf(rmarkup, sizeof(rmarkup), "Backend: <tt>%s</tt>  |  C17", backend);
    GtkWidget *b_lbl = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(b_lbl), rmarkup);
    gtk_box_append(GTK_BOX(banner), t_lbl);
    gtk_box_append(GTK_BOX(banner), b_lbl);
    gtk_box_append(GTK_BOX(root), banner);

    GtkWidget *nb = gtk_notebook_new();
    gtk_widget_set_vexpand(nb, TRUE);
    gtk_box_append(GTK_BOX(root), nb);

    // =========================================================================
    // TAB 1: Buttons & Inputs
    // =========================================================================
    GtkWidget *t1 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_top(t1, 10);
    gtk_widget_set_margin_start(t1, 10);
    gtk_widget_set_margin_end(t1, 10);

    GtkWidget *btn_grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(btn_grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(btn_grid), 10);
    gtk_grid_set_column_homogeneous(GTK_GRID(btn_grid), TRUE);

    GtkWidget *b_std = gtk_button_new_with_label("Standard Button");
    g_object_set_data(G_OBJECT(b_std), "btn-name", (gpointer)"Standard");
    g_signal_connect(b_std, "clicked", G_CALLBACK(on_btn_clicked), st);

    GtkWidget *b_pri = gtk_button_new_with_label("Primary Action");
    gtk_widget_add_css_class(b_pri, "suggested-action");
    g_object_set_data(G_OBJECT(b_pri), "btn-name", (gpointer)"Primary");
    g_signal_connect(b_pri, "clicked", G_CALLBACK(on_btn_clicked), st);

    GtkWidget *b_des = gtk_button_new_with_label("Destructive");
    gtk_widget_add_css_class(b_des, "destructive-action");
    g_object_set_data(G_OBJECT(b_des), "btn-name", (gpointer)"Destructive");
    g_signal_connect(b_des, "clicked", G_CALLBACK(on_btn_clicked), st);

    GtkWidget *b_dis = gtk_button_new_with_label("Disabled");
    gtk_widget_set_sensitive(b_dis, FALSE);

    GtkWidget *b_ico = gtk_button_new();
    GtkWidget *ico_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_halign(ico_box, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(ico_box), gtk_image_new_from_icon_name("emblem-ok-symbolic"));
    gtk_box_append(GTK_BOX(ico_box), gtk_label_new("Icon + Text"));
    gtk_button_set_child(GTK_BUTTON(b_ico), ico_box);
    g_object_set_data(G_OBJECT(b_ico), "btn-name", (gpointer)"Icon + Text");
    g_signal_connect(b_ico, "clicked", G_CALLBACK(on_btn_clicked), st);

    GtkWidget *b_tog = gtk_toggle_button_new_with_label("Toggle Me");
    g_signal_connect(b_tog, "toggled", G_CALLBACK(on_toggle_toggled), st);

    st->click_lbl = GTK_LABEL(gtk_label_new("Button clicks: 0"));
    gtk_widget_set_halign(GTK_WIDGET(st->click_lbl), GTK_ALIGN_START);

    gtk_grid_attach(GTK_GRID(btn_grid), b_std, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(btn_grid), b_pri, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(btn_grid), b_des, 2, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(btn_grid), b_dis, 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(btn_grid), b_ico, 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(btn_grid), b_tog, 2, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(btn_grid), GTK_WIDGET(st->click_lbl), 0, 2, 3, 1);
    gtk_box_append(GTK_BOX(t1), make_frame("Buttons", btn_grid));

    GtkWidget *sel_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_box_set_homogeneous(GTK_BOX(sel_row), TRUE);

    GtkWidget *chk_col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    GtkWidget *c1 = gtk_check_button_new_with_label("Checked option");
    gtk_check_button_set_active(GTK_CHECK_BUTTON(c1), TRUE);
    GtkWidget *c2 = gtk_check_button_new_with_label("Unchecked option");
    GtkWidget *c3 = gtk_check_button_new_with_label("Disabled option");
    gtk_widget_set_sensitive(c3, FALSE);
    GtkWidget *sw_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(sw_row), gtk_label_new("Switch:"));
    GtkWidget *sw = gtk_switch_new();
    g_signal_connect(sw, "state-set", G_CALLBACK(on_switch_state), st);
    gtk_box_append(GTK_BOX(sw_row), sw);
    gtk_box_append(GTK_BOX(chk_col), c1);
    gtk_box_append(GTK_BOX(chk_col), c2);
    gtk_box_append(GTK_BOX(chk_col), c3);
    gtk_box_append(GTK_BOX(chk_col), sw_row);

    GtkWidget *rad_col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    GtkWidget *r1 = gtk_check_button_new_with_label("Wayland Native");
    GtkWidget *r2 = gtk_check_button_new_with_label("Hardware Accelerated");
    GtkWidget *r3 = gtk_check_button_new_with_label("Minimal Footprint");
    gtk_check_button_set_group(GTK_CHECK_BUTTON(r2), GTK_CHECK_BUTTON(r1));
    gtk_check_button_set_group(GTK_CHECK_BUTTON(r3), GTK_CHECK_BUTTON(r1));
    gtk_check_button_set_active(GTK_CHECK_BUTTON(r1), TRUE);
    g_signal_connect(r1, "toggled", G_CALLBACK(on_radio_toggled), st);
    g_signal_connect(r2, "toggled", G_CALLBACK(on_radio_toggled), st);
    g_signal_connect(r3, "toggled", G_CALLBACK(on_radio_toggled), st);
    gtk_box_append(GTK_BOX(rad_col), r1);
    gtk_box_append(GTK_BOX(rad_col), r2);
    gtk_box_append(GTK_BOX(rad_col), r3);

    gtk_box_append(GTK_BOX(sel_row), make_frame("Checkboxes & Switch", chk_col));
    gtk_box_append(GTK_BOX(sel_row), make_frame("Radio Group", rad_col));
    gtk_box_append(GTK_BOX(t1), sel_row);

    GtkWidget *inp_grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(inp_grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(inp_grid), 10);

    GtkWidget *e_txt = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(e_txt), "Type something here...");
    gtk_widget_set_hexpand(e_txt, TRUE);

    GtkWidget *e_pwd = gtk_password_entry_new();
    gtk_password_entry_set_show_peek_icon(GTK_PASSWORD_ENTRY(e_pwd), TRUE);
    gtk_widget_set_hexpand(e_pwd, TRUE);

    GtkWidget *spin = gtk_spin_button_new_with_range(0, 100, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), 42);

    const char *dd_items[] = { "Qt 6 Widgets", "GTK 4", "EFL Elementary", "tam-pane Wayland", NULL };
    GtkWidget *dd = gtk_drop_down_new_from_strings(dd_items);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(dd), 1);
    g_signal_connect(dd, "notify::selected", G_CALLBACK(on_dropdown_changed), st);

    GtkWidget *slider = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1);
    gtk_range_set_value(GTK_RANGE(slider), 65);
    gtk_widget_set_hexpand(slider, TRUE);

    GtkWidget *pbar = gtk_progress_bar_new();
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(pbar), 0.65);
    gtk_progress_bar_set_show_text(GTK_PROGRESS_BAR(pbar), TRUE);
    gtk_progress_bar_set_text(GTK_PROGRESS_BAR(pbar), "65%");
    g_object_set_data(G_OBJECT(slider), "linked-bar", pbar);
    g_signal_connect(slider, "value-changed", G_CALLBACK(on_slider_changed), st);

    gtk_grid_attach(GTK_GRID(inp_grid), gtk_label_new("Text entry:"), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(inp_grid), e_txt, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(inp_grid), gtk_label_new("Password:"), 2, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(inp_grid), e_pwd, 3, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(inp_grid), gtk_label_new("Spinbox:"), 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(inp_grid), spin, 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(inp_grid), gtk_label_new("Dropdown:"), 2, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(inp_grid), dd, 3, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(inp_grid), gtk_label_new("Slider:"), 0, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(inp_grid), slider, 1, 2, 3, 1);
    gtk_grid_attach(GTK_GRID(inp_grid), gtk_label_new("Linked bar:"), 0, 3, 1, 1);
    gtk_grid_attach(GTK_GRID(inp_grid), pbar, 1, 3, 3, 1);
    gtk_box_append(GTK_BOX(t1), make_frame("Inputs, Range & Selection", inp_grid));
    gtk_notebook_append_page(GTK_NOTEBOOK(nb), t1, gtk_label_new("1. Buttons & Inputs"));

    // =========================================================================
    // TAB 2: Text & Typography
    // =========================================================================
    GtkWidget *t2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_top(t2, 10);
    gtk_widget_set_margin_start(t2, 10);
    gtk_widget_set_margin_end(t2, 10);

    GtkWidget *typo_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    GtkWidget *l_disp = gtk_label_new("Display Heading — Crisp Pango Typography");
    gtk_widget_add_css_class(l_disp, "display-text");
    gtk_widget_set_halign(l_disp, GTK_ALIGN_START);
    GtkWidget *l_head = gtk_label_new("Section Heading — Balanced Hierarchy");
    gtk_widget_add_css_class(l_head, "heading-text");
    gtk_widget_set_halign(l_head, GTK_ALIGN_START);
    GtkWidget *l_body = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(l_body),
        "Body copy: Compare kerning, line height, and hinting across Qt 6, GTK 4, and EFL. "
        "Pango markup supports <b>bold</b>, <i>italic</i>, <u>underline</u>, "
        "<span foreground=\"#2563eb\">colored accents</span>, and <tt>inline_code()</tt>.");
    gtk_label_set_wrap(GTK_LABEL(l_body), TRUE);
    gtk_label_set_xalign(GTK_LABEL(l_body), 0.0f);
    GtkWidget *l_cap = gtk_label_new("Caption text — secondary metadata, timestamps, and subtle hints.");
    gtk_widget_add_css_class(l_cap, "caption-text");
    gtk_widget_set_halign(l_cap, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(typo_box), l_disp);
    gtk_box_append(GTK_BOX(typo_box), l_head);
    gtk_box_append(GTK_BOX(typo_box), l_body);
    gtk_box_append(GTK_BOX(typo_box), l_cap);
    gtk_box_append(GTK_BOX(t2), make_frame("Typography Scale & Rich Text", typo_box));

    GtkWidget *ed_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_set_homogeneous(GTK_BOX(ed_row), TRUE);
    gtk_widget_set_vexpand(ed_row, TRUE);

    GtkWidget *ed_col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    GtkWidget *tv = gtk_text_view_new();
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(tv), GTK_WRAP_WORD_CHAR);
    GtkTextBuffer *tbuf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv));
    gtk_text_buffer_set_text(tbuf,
        "Edit this text to test cursor movement, selection, clipboard, and wrapping.\n"
        "Line 2: The quick brown fox jumps over the lazy dog 0123456789.", -1);
    GtkWidget *ed_scr = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(ed_scr, TRUE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(ed_scr), tv);
    st->count_lbl = GTK_LABEL(gtk_label_new(""));
    gtk_widget_set_halign(GTK_WIDGET(st->count_lbl), GTK_ALIGN_START);
    g_signal_connect(tbuf, "changed", G_CALLBACK(update_text_counts), st);
    update_text_counts(tbuf, st);
    gtk_box_append(GTK_BOX(ed_col), ed_scr);
    gtk_box_append(GTK_BOX(ed_col), GTK_WIDGET(st->count_lbl));

    GtkWidget *code_tv = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(code_tv), FALSE);
    gtk_widget_add_css_class(code_tv, "mono-text");
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(code_tv)),
        "/* GTK 4 signal example */\n"
        "GtkWidget *btn = gtk_button_new_with_label(\"Launch\");\n"
        "g_signal_connect(btn, \"clicked\", G_CALLBACK(on_click), NULL);\n", -1);
    GtkWidget *code_scr = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(code_scr, TRUE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(code_scr), code_tv);

    gtk_box_append(GTK_BOX(ed_row), make_frame("Editable Multi-line Text", ed_col));
    gtk_box_append(GTK_BOX(ed_row), make_frame("Read-Only Monospace Code Sample", code_scr));
    gtk_box_append(GTK_BOX(t2), ed_row);
    gtk_notebook_append_page(GTK_NOTEBOOK(nb), t2, gtk_label_new("2. Text & Typography"));

    // =========================================================================
    // TAB 3: Lists & Data
    // =========================================================================
    GtkWidget *t3 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_top(t3, 10);
    gtk_widget_set_margin_start(t3, 10);
    gtk_widget_set_margin_end(t3, 10);

    GtkWidget *lrow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_vexpand(lrow, TRUE);

    GtkWidget *lcol = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    GtkWidget *lbox = gtk_list_box_new();
    const struct { const char *icon; const char *text; } litems[] = {
        { "video-display-symbolic", "tam-pane — Wayland Compositor" },
        { "utilities-terminal-symbolic", "tam-last — Terminal Emulator" },
        { "text-x-generic-symbolic", "tam-view — Markdown & Mermaid Viewer" },
        { "folder-symbolic", "tam-file — File Manager" },
        { "applications-graphics-symbolic", "tam-with — Toolkit Showcase" },
    };
    for (size_t i = 0; i < sizeof(litems) / sizeof(litems[0]); i++) {
        GtkWidget *r = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        gtk_widget_set_margin_top(r, 4);
        gtk_widget_set_margin_bottom(r, 4);
        gtk_widget_set_margin_start(r, 6);
        gtk_box_append(GTK_BOX(r), gtk_image_new_from_icon_name(litems[i].icon));
        gtk_box_append(GTK_BOX(r), gtk_label_new(litems[i].text));
        GtkWidget *row = gtk_list_box_row_new();
        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), r);
        g_object_set_data(G_OBJECT(row), "item-label", (gpointer)litems[i].text);
        gtk_list_box_append(GTK_LIST_BOX(lbox), row);
    }
    g_signal_connect(lbox, "row-selected", G_CALLBACK(on_list_row_selected), st);
    GtkWidget *lscr = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(lscr, TRUE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(lscr), lbox);
    st->list_sel_lbl = GTK_LABEL(gtk_label_new("Selected: (none)"));
    gtk_widget_set_halign(GTK_WIDGET(st->list_sel_lbl), GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(lcol), lscr);
    gtk_box_append(GTK_BOX(lcol), GTK_WIDGET(st->list_sel_lbl));

    GtkWidget *tbl = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(tbl), 2);
    gtk_grid_set_column_spacing(GTK_GRID(tbl), 2);
    const char *rows_data[][3] = {
        { "Toolkit", "Language", "Wayland" },
        { "Qt 6 Widgets", "C++17", "Native (libqwayland)" },
        { "GTK 4", "C17", "Native (GDK Wayland)" },
        { "EFL Elementary", "C17", "ecore_wl2 (wayland_shm)" },
        { "Cairo 2D", "C", "Image / Surface Drawing" },
        { "XDG Portal", "D-Bus", "Native File & Color Pickers" },
    };
    for (int r = 0; r < 6; r++) {
        for (int c = 0; c < 3; c++) {
            GtkWidget *cell = gtk_label_new(rows_data[r][c]);
            gtk_label_set_xalign(GTK_LABEL(cell), 0.0f);
            gtk_widget_set_hexpand(cell, TRUE);
            gtk_widget_add_css_class(cell, r == 0 ? "tbl-hdr" : "tbl-cell");
            gtk_grid_attach(GTK_GRID(tbl), cell, c, r, 1, 1);
        }
    }
    GtkWidget *tscr = gtk_scrolled_window_new();
    gtk_widget_set_hexpand(tscr, TRUE);
    gtk_widget_set_vexpand(tscr, TRUE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(tscr), tbl);

    gtk_widget_set_hexpand(lcol, TRUE);
    gtk_box_append(GTK_BOX(lrow), make_frame("Selectable List", lcol));
    gtk_box_append(GTK_BOX(lrow), make_frame("Multi-Column Data Table", tscr));
    gtk_box_append(GTK_BOX(t3), lrow);

    GtkWidget *prow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    st->pulse_bar = GTK_PROGRESS_BAR(gtk_progress_bar_new());
    gtk_progress_bar_set_fraction(st->pulse_bar, 0.5);
    gtk_widget_set_hexpand(GTK_WIDGET(st->pulse_bar), TRUE);
    gtk_widget_set_valign(GTK_WIDGET(st->pulse_bar), GTK_ALIGN_CENTER);
    st->spinner = GTK_SPINNER(gtk_spinner_new());
    GtkWidget *pbtn = gtk_toggle_button_new_with_label("Toggle Busy Pulse & Spinner");
    g_signal_connect(pbtn, "toggled", G_CALLBACK(on_pulse_toggled), st);
    gtk_box_append(GTK_BOX(prow), GTK_WIDGET(st->pulse_bar));
    gtk_box_append(GTK_BOX(prow), GTK_WIDGET(st->spinner));
    gtk_box_append(GTK_BOX(prow), pbtn);
    gtk_box_append(GTK_BOX(t3), make_frame("Activity & Progress", prow));
    gtk_notebook_append_page(GTK_NOTEBOOK(nb), t3, gtk_label_new("3. Lists & Data"));

    // =========================================================================
    // TAB 4: Graphics & Drawing
    // =========================================================================
    GtkWidget *t4 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_top(t4, 10);
    gtk_widget_set_margin_start(t4, 10);
    gtk_widget_set_margin_end(t4, 10);

    st->drawing_area = gtk_drawing_area_new();
    gtk_widget_set_size_request(st->drawing_area, 520, 290);
    gtk_widget_set_vexpand(st->drawing_area, TRUE);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(st->drawing_area), on_canvas_draw, st, NULL);
    gtk_box_append(GTK_BOX(t4), st->drawing_area);

    GtkWidget *gctrl = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *anim_chk = gtk_check_button_new_with_label("Animate");
    gtk_check_button_set_active(GTK_CHECK_BUTTON(anim_chk), TRUE);
    g_signal_connect(anim_chk, "toggled", G_CALLBACK(on_anim_toggled), st);
    GtkWidget *ascale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 360, 1);
    st->angle_scale = GTK_RANGE(ascale);
    gtk_range_set_value(st->angle_scale, 25.0);
    gtk_widget_set_hexpand(ascale, TRUE);
    g_signal_connect(ascale, "value-changed", G_CALLBACK(on_angle_changed), st);
    GtkWidget *rbtn = gtk_button_new_with_label("Reset Angle");
    g_signal_connect(rbtn, "clicked", G_CALLBACK(on_reset_angle), st);
    gtk_box_append(GTK_BOX(gctrl), anim_chk);
    gtk_box_append(GTK_BOX(gctrl), gtk_label_new("Angle:"));
    gtk_box_append(GTK_BOX(gctrl), ascale);
    gtk_box_append(GTK_BOX(gctrl), rbtn);
    gtk_box_append(GTK_BOX(t4), gctrl);

    GtkWidget *ibar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 20);
    gtk_widget_set_halign(ibar, GTK_ALIGN_CENTER);
    const char *icons[] = {
        "document-open-symbolic", "document-save-symbolic", "folder-symbolic",
        "dialog-information-symbolic", "dialog-warning-symbolic", "user-trash-symbolic"
    };
    for (size_t i = 0; i < sizeof(icons) / sizeof(icons[0]); i++) {
        GtkWidget *im = gtk_image_new_from_icon_name(icons[i]);
        gtk_image_set_pixel_size(GTK_IMAGE(im), 28);
        gtk_box_append(GTK_BOX(ibar), im);
    }
    gtk_box_append(GTK_BOX(t4), make_frame("Standard Theme Icons", ibar));
    st->anim_source = g_timeout_add(33, anim_tick, st);
    gtk_notebook_append_page(GTK_NOTEBOOK(nb), t4, gtk_label_new("4. Graphics"));

    // =========================================================================
    // TAB 5: Dialogs & File Pickers
    // =========================================================================
    GtkWidget *t5 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_top(t5, 10);
    gtk_widget_set_margin_start(t5, 10);
    gtk_widget_set_margin_end(t5, 10);

    GtkWidget *dgrid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(dgrid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(dgrid), 10);
    gtk_grid_set_column_homogeneous(GTK_GRID(dgrid), TRUE);

    GtkWidget *d_open = gtk_button_new_with_label("Open File Picker...");
    GtkWidget *d_save = gtk_button_new_with_label("Save File Picker...");
    GtkWidget *d_dir = gtk_button_new_with_label("Select Folder...");
    GtkWidget *d_alert = gtk_button_new_with_label("Alert / Confirm Dialog...");
    GtkWidget *d_color = gtk_button_new_with_label("Color Picker...");
    GtkWidget *d_font = gtk_button_new_with_label("Font Picker...");
    g_signal_connect(d_open, "clicked", G_CALLBACK(on_open_clicked), st);
    g_signal_connect(d_save, "clicked", G_CALLBACK(on_save_clicked), st);
    g_signal_connect(d_dir, "clicked", G_CALLBACK(on_folder_clicked), st);
    g_signal_connect(d_alert, "clicked", G_CALLBACK(on_alert_clicked), st);
    g_signal_connect(d_color, "clicked", G_CALLBACK(on_color_clicked), st);
    g_signal_connect(d_font, "clicked", G_CALLBACK(on_font_clicked), st);

    gtk_grid_attach(GTK_GRID(dgrid), d_open, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(dgrid), d_save, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(dgrid), d_dir, 2, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(dgrid), d_alert, 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(dgrid), d_color, 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(dgrid), d_font, 2, 1, 1, 1);
    gtk_box_append(GTK_BOX(t5), dgrid);

    GtkWidget *res_col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    st->dialog_res_lbl = GTK_LABEL(gtk_label_new("Click any button above to test GTK 4 async/portal dialogs."));
    gtk_label_set_wrap(st->dialog_res_lbl, TRUE);
    gtk_label_set_xalign(st->dialog_res_lbl, 0.0f);
    st->swatch_area = gtk_drawing_area_new();
    gtk_widget_set_size_request(st->swatch_area, 160, 36);
    gtk_widget_set_halign(st->swatch_area, GTK_ALIGN_START);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(st->swatch_area), on_swatch_draw, st, NULL);
    st->font_sample_lbl = GTK_LABEL(gtk_label_new("Font preview: The quick brown fox jumps over the lazy dog."));
    gtk_label_set_xalign(st->font_sample_lbl, 0.0f);
    gtk_box_append(GTK_BOX(res_col), GTK_WIDGET(st->dialog_res_lbl));
    gtk_box_append(GTK_BOX(res_col), st->swatch_area);
    gtk_box_append(GTK_BOX(res_col), GTK_WIDGET(st->font_sample_lbl));
    gtk_box_append(GTK_BOX(t5), make_frame("Dialog Result", res_col));
    gtk_notebook_append_page(GTK_NOTEBOOK(nb), t5, gtk_label_new("5. Dialogs & Pickers"));

    // Bottom status bar
    st->status_lbl = GTK_LABEL(gtk_label_new("Ready"));
    gtk_label_set_xalign(st->status_lbl, 0.0f);
    gtk_widget_add_css_class(GTK_WIDGET(st->status_lbl), "status-bar");
    gtk_box_append(GTK_BOX(root), GTK_WIDGET(st->status_lbl));

    char init_msg[160];
    snprintf(init_msg, sizeof(init_msg), "Ready — %s (%s)", title, backend);
    set_status(st, init_msg);

    gtk_window_present(st->win);
}

int main(int argc, char **argv) {
    GtkApplication *app = gtk_application_new("org.tamlinux.tamwith.gtk", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(on_activate), NULL);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
