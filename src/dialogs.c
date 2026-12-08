/* dialogs.c - cambiar tamaño, información, preferencias, atajos,
 * acerca de, y las preguntas de siempre
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 * Licencia: GNU GPL v3 o posterior. Ver COPYING.
 */
#include <math.h>
#include <glib/gstdio.h>
#include "lynxview.h"

void
dialog_error(GtkWidget *parent, const char *title, const char *detail)
{
    GtkWidget *d = gtk_message_dialog_new(parent ? GTK_WINDOW(gtk_widget_get_toplevel(parent)) : NULL,
                                          GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR,
                                          GTK_BUTTONS_CLOSE, "%s", title);
    if (detail)
        gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s", detail);
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
}

gboolean
dialog_confirm(GtkWidget *parent, const char *title, const char *detail, const char *ok_stock)
{
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(parent), GTK_DIALOG_MODAL,
                                          GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE, "%s", title);
    int        r;
    if (detail)
        gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s", detail);
    gtk_dialog_add_buttons(GTK_DIALOG(d), GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
                           ok_stock, GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_OK);
    r = gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    return r == GTK_RESPONSE_OK;
}

int
dialog_ask_save(Viewer *v)
{
    GtkWidget *d;
    char      *name;
    int        r;

    if (!viewer_is_modified(v))
        return 1;
    name = v->path ? g_filename_display_basename(v->path) : g_strdup(_("the pasted image"));
    d = gtk_message_dialog_new(GTK_WINDOW(v->win), GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING,
                               GTK_BUTTONS_NONE, _("Save the changes to “%s”?"), name);
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d),
        _("If you don't save them, they will be lost."));
    gtk_dialog_add_buttons(GTK_DIALOG(d), _("_Discard"), GTK_RESPONSE_REJECT,
                           GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
                           GTK_STOCK_SAVE, GTK_RESPONSE_ACCEPT, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_ACCEPT);
    r = gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    g_free(name);
    if (r == GTK_RESPONSE_REJECT)
        return 1;
    if (r == GTK_RESPONSE_ACCEPT)
        return viewer_save(v) ? 1 : 0;
    return 0;
}

/* ---------- cambiar tamaño ---------- */

typedef struct {
    GtkWidget *w, *h, *pct, *keep;
    int        iw, ih;
    gboolean   busy;
} ResizeDlg;

static void
rz_from(ResizeDlg *r, GtkWidget *src)
{
    double w, h, p;
    if (r->busy)
        return;
    r->busy = TRUE;
    w = gtk_spin_button_get_value(GTK_SPIN_BUTTON(r->w));
    h = gtk_spin_button_get_value(GTK_SPIN_BUTTON(r->h));
    p = gtk_spin_button_get_value(GTK_SPIN_BUTTON(r->pct));
    if (src == r->pct) {
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(r->w), floor(r->iw * p / 100 + 0.5));
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(r->h), floor(r->ih * p / 100 + 0.5));
    } else if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(r->keep))) {
        if (src == r->w) {
            gtk_spin_button_set_value(GTK_SPIN_BUTTON(r->h), floor(w * r->ih / r->iw + 0.5));
            gtk_spin_button_set_value(GTK_SPIN_BUTTON(r->pct), w * 100.0 / r->iw);
        } else if (src == r->h) {
            gtk_spin_button_set_value(GTK_SPIN_BUTTON(r->w), floor(h * r->iw / r->ih + 0.5));
            gtk_spin_button_set_value(GTK_SPIN_BUTTON(r->pct), h * 100.0 / r->ih);
        }
    }
    r->busy = FALSE;
}

static void rz_changed(GtkSpinButton *s, ResizeDlg *r) { rz_from(r, GTK_WIDGET(s)); }
static void rz_keep(GtkToggleButton *b, ResizeDlg *r)  { rz_from(r, r->w); }

static GtkWidget *
row_label(GtkWidget *table, const char *text, int row)
{
    GtkWidget *l = gtk_label_new_with_mnemonic(text);
    gtk_misc_set_alignment(GTK_MISC(l), 0, 0.5);
    gtk_table_attach(GTK_TABLE(table), l, 0, 1, row, row + 1, GTK_FILL, 0, 0, 0);
    return l;
}

gboolean
dialog_resize(Viewer *v, int *ow, int *oh, GdkInterpType *interp)
{
    static int last_method = 2;
    ResizeDlg  r = { 0 };
    GtkWidget *d, *t, *method, *l;
    gboolean   ok = FALSE;

    r.iw = gdk_pixbuf_get_width(v->pix);
    r.ih = gdk_pixbuf_get_height(v->pix);
    d = gtk_dialog_new_with_buttons(_("Resize"), GTK_WINDOW(v->win), GTK_DIALOG_MODAL,
                                    GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
                                    GTK_STOCK_OK, GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_OK);
    t = gtk_table_new(6, 2, FALSE);
    gtk_table_set_row_spacings(GTK_TABLE(t), 6);
    gtk_table_set_col_spacings(GTK_TABLE(t), 12);
    gtk_container_set_border_width(GTK_CONTAINER(t), 12);

    {
        char *s = g_strdup_printf(_("Current size: <b>%d × %d</b> px"), r.iw, r.ih);
        l = gtk_label_new(NULL);
        gtk_label_set_markup(GTK_LABEL(l), s);
        gtk_misc_set_alignment(GTK_MISC(l), 0, 0.5);
        gtk_table_attach(GTK_TABLE(t), l, 0, 2, 0, 1, GTK_FILL, 0, 0, 0);
        g_free(s);
    }
    r.w = gtk_spin_button_new_with_range(1, 65535, 1);
    r.h = gtk_spin_button_new_with_range(1, 65535, 1);
    r.pct = gtk_spin_button_new_with_range(0.1, 1000, 1);
    gtk_spin_button_set_digits(GTK_SPIN_BUTTON(r.pct), 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(r.w), r.iw);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(r.h), r.ih);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(r.pct), 100);
    gtk_entry_set_activates_default(GTK_ENTRY(r.w), TRUE);
    gtk_entry_set_activates_default(GTK_ENTRY(r.h), TRUE);
    gtk_entry_set_activates_default(GTK_ENTRY(r.pct), TRUE);
    gtk_label_set_mnemonic_widget(GTK_LABEL(row_label(t, _("_Width (px):"), 1)), r.w);
    gtk_label_set_mnemonic_widget(GTK_LABEL(row_label(t, _("_Height (px):"), 2)), r.h);
    gtk_label_set_mnemonic_widget(GTK_LABEL(row_label(t, _("_Percentage:"), 3)), r.pct);
    gtk_table_attach(GTK_TABLE(t), r.w, 1, 2, 1, 2, GTK_FILL | GTK_EXPAND, 0, 0, 0);
    gtk_table_attach(GTK_TABLE(t), r.h, 1, 2, 2, 3, GTK_FILL | GTK_EXPAND, 0, 0, 0);
    gtk_table_attach(GTK_TABLE(t), r.pct, 1, 2, 3, 4, GTK_FILL | GTK_EXPAND, 0, 0, 0);
    r.keep = gtk_check_button_new_with_mnemonic(_("_Keep the aspect ratio"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(r.keep), TRUE);
    gtk_table_attach(GTK_TABLE(t), r.keep, 0, 2, 4, 5, GTK_FILL, 0, 0, 0);
    method = gtk_combo_box_new_text();
    gtk_combo_box_append_text(GTK_COMBO_BOX(method), _("Fast (nearest neighbor)"));
    gtk_combo_box_append_text(GTK_COMBO_BOX(method), _("Bilinear"));
    gtk_combo_box_append_text(GTK_COMBO_BOX(method), _("High quality"));
    gtk_combo_box_set_active(GTK_COMBO_BOX(method), last_method);
    gtk_label_set_mnemonic_widget(GTK_LABEL(row_label(t, _("_Method:"), 5)), method);
    gtk_table_attach(GTK_TABLE(t), method, 1, 2, 5, 6, GTK_FILL | GTK_EXPAND, 0, 0, 0);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(d))), t, TRUE, TRUE, 0);

    g_signal_connect(r.w, "value-changed", G_CALLBACK(rz_changed), &r);
    g_signal_connect(r.h, "value-changed", G_CALLBACK(rz_changed), &r);
    g_signal_connect(r.pct, "value-changed", G_CALLBACK(rz_changed), &r);
    g_signal_connect(r.keep, "toggled", G_CALLBACK(rz_keep), &r);
    gtk_widget_show_all(d);
    gtk_widget_grab_focus(r.pct);

    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_OK) {
        gtk_spin_button_update(GTK_SPIN_BUTTON(r.w));
        gtk_spin_button_update(GTK_SPIN_BUTTON(r.h));
        *ow = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(r.w));
        *oh = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(r.h));
        last_method = gtk_combo_box_get_active(GTK_COMBO_BOX(method));
        *interp = last_method == 0 ? GDK_INTERP_NEAREST
                : last_method == 1 ? GDK_INTERP_BILINEAR : GDK_INTERP_HYPER;
        ok = (*ow != r.iw || *oh != r.ih);
    }
    gtk_widget_destroy(d);
    return ok;
}

/* ---------- información ---------- */

static void
info_row(GtkWidget *t, int row, const char *key, const char *val)
{
    GtkWidget *k = gtk_label_new(NULL), *l = gtk_label_new(val);
    char      *m = g_markup_printf_escaped("<b>%s</b>", key);
    gtk_label_set_markup(GTK_LABEL(k), m);
    g_free(m);
    gtk_misc_set_alignment(GTK_MISC(k), 1, 0);
    gtk_misc_set_alignment(GTK_MISC(l), 0, 0);
    gtk_label_set_selectable(GTK_LABEL(l), TRUE);
    gtk_label_set_line_wrap(GTK_LABEL(l), TRUE);
    gtk_table_attach(GTK_TABLE(t), k, 0, 1, row, row + 1, GTK_FILL, GTK_FILL, 0, 0);
    gtk_table_attach(GTK_TABLE(t), l, 1, 2, row, row + 1, GTK_FILL | GTK_EXPAND, GTK_FILL, 0, 0);
}

void
dialog_info(Viewer *v)
{
    GtkWidget *d, *t;
    int        w = gdk_pixbuf_get_width(v->pix), h = gdk_pixbuf_get_height(v->pix), row = 0;
    char      *s;
    GStatBuf   st;

    d = gtk_dialog_new_with_buttons(_("Image information"), GTK_WINDOW(v->win),
                                    GTK_DIALOG_DESTROY_WITH_PARENT,
                                    GTK_STOCK_CLOSE, GTK_RESPONSE_CLOSE, NULL);
    t = gtk_table_new(10, 2, FALSE);
    gtk_table_set_row_spacings(GTK_TABLE(t), 4);
    gtk_table_set_col_spacings(GTK_TABLE(t), 12);
    gtk_container_set_border_width(GTK_CONTAINER(t), 12);

    if (v->path) {
        char *b = g_filename_display_basename(v->path);
        char *dn = g_path_get_dirname(v->path);
        char *du = g_filename_display_name(dn);
        info_row(t, row++, _("File"), b);
        info_row(t, row++, _("Folder"), du);
        g_free(b);
        g_free(dn);
        g_free(du);
    } else {
        info_row(t, row++, _("Source"), _("Clipboard (not saved)"));
    }
    s = format_display_name(v->format);
    info_row(t, row++, _("Format"), s);
    g_free(s);
    s = g_strdup_printf(_("%d × %d pixels  (%.2f megapixels)"), w, h, w * (double)h / 1e6);
    info_row(t, row++, _("Dimensions"), s);
    g_free(s);
    s = g_strdup_printf(_("%d bits per channel, %s"), gdk_pixbuf_get_bits_per_sample(v->pix),
                        gdk_pixbuf_get_has_alpha(v->pix) ? _("RGB with transparency") : "RGB");
    info_row(t, row++, _("Color"), s);
    g_free(s);
    info_row(t, row++, _("ICC profile"),
             v->icc ? _("Yes (kept when saving as JPEG, PNG or TIFF)") : _("No"));
    if (v->path && g_stat(v->path, &st) == 0) {
        GDateTime *dt = g_date_time_new_from_unix_local(st.st_mtime);
        char      *sz = g_format_size_full(st.st_size, G_FORMAT_SIZE_LONG_FORMAT);
        char      *ds = g_date_time_format(dt, "%d/%m/%Y %H:%M:%S");
        info_row(t, row++, _("Size on disk"), sz);
        info_row(t, row++, _("Modified"), ds);
        g_free(sz);
        g_free(ds);
        g_date_time_unref(dt);
    }
    s = g_strdup_printf("%.4g %%", v->zoom * 100);
    info_row(t, row++, _("Zoom"), s);
    g_free(s);
    info_row(t, row++, _("Unsaved changes"), viewer_is_modified(v) ? _("Yes") : _("No"));
    if (v->has_sel) {
        s = g_strdup_printf("%d × %d en (%d, %d)", v->sw, v->sh, v->sx, v->sy);
        info_row(t, row++, _("Selection"), s);
        g_free(s);
    }
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(d))), t, TRUE, TRUE, 0);
    gtk_widget_set_size_request(d, 420, -1);
    gtk_widget_show_all(d);
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
}

/* ---------- preferencias ---------- */

void
dialog_prefs(Viewer *v)
{
    GtkWidget *d, *t, *q, *conf, *enl, *wheel, *bg, *l;

    d = gtk_dialog_new_with_buttons(_("LynxView Preferences"), GTK_WINDOW(v->win),
                                    GTK_DIALOG_MODAL, GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
                                    GTK_STOCK_OK, GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_OK);
    t = gtk_table_new(5, 2, FALSE);
    gtk_table_set_row_spacings(GTK_TABLE(t), 8);
    gtk_table_set_col_spacings(GTK_TABLE(t), 12);
    gtk_container_set_border_width(GTK_CONTAINER(t), 12);

    q = gtk_spin_button_new_with_range(1, 100, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(q), prefs.jpeg_quality);
    l = row_label(t, _("_JPEG quality when saving:"), 0);
    gtk_label_set_mnemonic_widget(GTK_LABEL(l), q);
    gtk_table_attach(GTK_TABLE(t), q, 1, 2, 0, 1, GTK_FILL, 0, 0, 0);

    wheel = gtk_combo_box_new_text();
    gtk_combo_box_append_text(GTK_COMBO_BOX(wheel), _("Zoom in and out"));
    gtk_combo_box_append_text(GTK_COMBO_BOX(wheel), _("Previous and next image"));
    gtk_combo_box_set_active(GTK_COMBO_BOX(wheel), prefs.wheel);
    l = row_label(t, _("Mouse _wheel:"), 1);
    gtk_label_set_mnemonic_widget(GTK_LABEL(l), wheel);
    gtk_table_attach(GTK_TABLE(t), wheel, 1, 2, 1, 2, GTK_FILL, 0, 0, 0);

    bg = gtk_color_button_new_with_color(&prefs.bg);
    l = row_label(t, _("_Background color:"), 2);
    gtk_label_set_mnemonic_widget(GTK_LABEL(l), bg);
    gtk_table_attach(GTK_TABLE(t), bg, 1, 2, 2, 3, GTK_FILL, 0, 0, 0);

    enl = gtk_check_button_new_with_mnemonic(_("_Enlarge small images to fill the window"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(enl), prefs.enlarge);
    gtk_table_attach(GTK_TABLE(t), enl, 0, 2, 3, 4, GTK_FILL, 0, 0, 0);
    conf = gtk_check_button_new_with_mnemonic(_("_Ask before overwriting with Save (Ctrl+S)"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(conf), prefs.confirm_overwrite);
    gtk_table_attach(GTK_TABLE(t), conf, 0, 2, 4, 5, GTK_FILL, 0, 0, 0);

    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(d))), t, TRUE, TRUE, 0);
    gtk_widget_show_all(d);
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_OK) {
        prefs.jpeg_quality = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(q));
        prefs.wheel = gtk_combo_box_get_active(GTK_COMBO_BOX(wheel)) == 1 ? WHEEL_NAV : WHEEL_ZOOM;
        gtk_color_button_get_color(GTK_COLOR_BUTTON(bg), &prefs.bg);
        prefs.enlarge = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(enl));
        prefs.confirm_overwrite = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(conf));
        prefs_save();
        viewer_redraw_all();
    }
    gtk_widget_destroy(d);
}

/* ---------- atajos (F1) ---------- */

void
dialog_shortcuts(Viewer *v, GArray *rows)
{
    GtkWidget         *d, *sw, *tv;
    GtkListStore      *ls = gtk_list_store_new(2, G_TYPE_STRING, G_TYPE_STRING);
    GtkCellRenderer   *r;
    GtkTreeIter        it;
    guint              i;

    for (i = 0; i < rows->len; i++) {
        ShortcutRow *row = &g_array_index(rows, ShortcutRow, i);
        GString     *lab = g_string_new(NULL);
        const char  *p;
        for (p = row->label; *p; p++)
            if (*p != '_')
                g_string_append_c(lab, *p);
        gtk_list_store_append(ls, &it);
        gtk_list_store_set(ls, &it, 0, lab->str, 1, row->keys, -1);
        g_string_free(lab, TRUE);
    }
    d = gtk_dialog_new_with_buttons(_("Keyboard shortcuts — LynxView"), GTK_WINDOW(v->win),
                                    GTK_DIALOG_DESTROY_WITH_PARENT,
                                    GTK_STOCK_CLOSE, GTK_RESPONSE_CLOSE, NULL);
    tv = gtk_tree_view_new_with_model(GTK_TREE_MODEL(ls));
    g_object_unref(ls);
    gtk_tree_view_set_rules_hint(GTK_TREE_VIEW(tv), TRUE);
    gtk_tree_view_set_search_column(GTK_TREE_VIEW(tv), 0);
    r = gtk_cell_renderer_text_new();
    gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(tv), -1, _("Action"), r, "text", 0, NULL);
    r = gtk_cell_renderer_text_new();
    g_object_set(r, "weight", PANGO_WEIGHT_BOLD, NULL);
    gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(tv), -1, _("Shortcut"), r, "text", 1, NULL);
    sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sw), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sw), tv);
    gtk_container_set_border_width(GTK_CONTAINER(sw), 8);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(d))), sw, TRUE, TRUE, 0);
    gtk_window_set_default_size(GTK_WINDOW(d), 640, 560);
    gtk_widget_show_all(d);
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
}

/* ---------- acerca de ---------- */

void
dialog_about(Viewer *v)
{
    /* toda la información en el recuadro principal, igual en los cinco
     * programas: sin botones de créditos ni de licencia */
    char *info = g_strdup_printf("%s\n%s", "Copyright © 2026 Santiago Roland Alvarez (@asterismo)",
                                 _("License: GNU GPL version 3 or later"));
    gtk_show_about_dialog(GTK_WINDOW(v->win),
        "program-name", LYNX_NAME,
        "version", LYNX_VERSION,
        "logo-icon-name", "lynxview",
        "comments", _("Lightweight GTK2 image viewer.\n"
                      "One image per window, fast, with everything at hand from the keyboard."),
        "copyright", info,
        "website", "https://github.com/asterismo",
        "website-label", "github.com/asterismo",
        NULL);
    g_free(info);
}

/* ---------- efecto con vista previa ---------- */

typedef struct {
    Viewer        *v;
    GtkWidget     *img, *compare;
    GtkAdjustment *adj[8];
    int            np;
    double        *vals;
    FxFn           fn;
    GdkPixbuf     *sample;      /* el pedazo de imagen que se previsualiza */
    guint          idle;
} FxDlg;

static gboolean
fx_preview_idle(gpointer data)
{
    FxDlg *f = data;
    double tmp[8];
    int    i;

    f->idle = 0;
    if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(f->compare))) {
        gtk_image_set_from_pixbuf(GTK_IMAGE(f->img), f->sample);
    } else {
        GdkPixbuf *out;
        for (i = 0; i < f->np; i++)
            tmp[i] = gtk_adjustment_get_value(f->adj[i]);
        out = f->fn(f->sample, tmp);
        gtk_image_set_from_pixbuf(GTK_IMAGE(f->img), out);
        g_object_unref(out);
    }
    return FALSE;
}

static void
fx_changed(GtkWidget *w, FxDlg *f)
{
    if (!f->idle)
        f->idle = g_idle_add(fx_preview_idle, f);
}

/* El pedazo a previsualizar: para enfocar y suavizar, un recorte al 100 %
 * del centro de la selección o de lo que se ve; para el color, la imagen
 * entera achicada. */
static GdkPixbuf *
fx_sample(Viewer *v, gboolean crop, int pw, int ph)
{
    int iw = gdk_pixbuf_get_width(v->pix), ih = gdk_pixbuf_get_height(v->pix);
    if (crop) {
        int cx, cy, w = MIN(pw, iw), h = MIN(ph, ih), x, y;
        GdkPixbuf *sub, *out;
        if (v->has_sel) {
            cx = v->sx + v->sw / 2;
            cy = v->sy + v->sh / 2;
        } else {
            canvas_view_center(v, &cx, &cy);
        }
        x = CLAMP(cx - w / 2, 0, iw - w);
        y = CLAMP(cy - h / 2, 0, ih - h);
        sub = gdk_pixbuf_new_subpixbuf(v->pix, x, y, w, h);
        out = gdk_pixbuf_copy(sub);
        g_object_unref(sub);
        return out;
    } else {
        double s = MIN(1.0, MIN((double)pw / iw, (double)ph / ih));
        return gdk_pixbuf_scale_simple(v->pix, MAX(1, (int)(iw * s)), MAX(1, (int)(ih * s)),
                                       GDK_INTERP_BILINEAR);
    }
}

gboolean
dialog_effect(Viewer *v, const char *title, const char *hint, const FxParam *params, int np,
              double *vals, FxFn fn, gboolean crop_preview)
{
    FxDlg      f = { 0 };
    GtkWidget *d, *box, *t, *frame, *reset;
    gboolean   ok = FALSE;
    int        i, r;

    f.v = v;
    f.np = np;
    f.vals = vals;
    f.fn = fn;
    f.sample = fx_sample(v, crop_preview, 420, 300);

    d = gtk_dialog_new_with_buttons(title, GTK_WINDOW(v->win), GTK_DIALOG_MODAL, NULL, NULL);
    reset = gtk_dialog_add_button(GTK_DIALOG(d), _("_Neutral values"), 1);
    gtk_dialog_add_buttons(GTK_DIALOG(d), GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
                           GTK_STOCK_APPLY, GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_OK);
    gtk_widget_set_visible(reset, !crop_preview);
    box = gtk_vbox_new(FALSE, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 10);

    frame = gtk_frame_new(NULL);
    gtk_frame_set_shadow_type(GTK_FRAME(frame), GTK_SHADOW_IN);
    f.img = gtk_image_new();
    gtk_widget_set_size_request(f.img, 420, 300);
    gtk_container_add(GTK_CONTAINER(frame), f.img);
    gtk_box_pack_start(GTK_BOX(box), frame, TRUE, TRUE, 0);
    f.compare = gtk_check_button_new_with_mnemonic(_("Show the _original"));
    gtk_box_pack_start(GTK_BOX(box), f.compare, FALSE, FALSE, 0);
    if (hint) {
        GtkWidget *l = gtk_label_new(hint);
        gtk_misc_set_alignment(GTK_MISC(l), 0, 0.5);
        gtk_box_pack_start(GTK_BOX(box), l, FALSE, FALSE, 0);
    }

    t = gtk_table_new(np, 2, FALSE);
    gtk_table_set_row_spacings(GTK_TABLE(t), 4);
    gtk_table_set_col_spacings(GTK_TABLE(t), 10);
    for (i = 0; i < np && i < 8; i++) {
        GtkWidget *l = gtk_label_new_with_mnemonic(_(params[i].label)), *sc;
        f.adj[i] = GTK_ADJUSTMENT(gtk_adjustment_new(vals[i], params[i].min, params[i].max,
                                                     params[i].step, params[i].step * 10, 0));
        sc = gtk_hscale_new(f.adj[i]);
        gtk_scale_set_digits(GTK_SCALE(sc), params[i].digits);
        gtk_scale_set_value_pos(GTK_SCALE(sc), GTK_POS_RIGHT);
        gtk_widget_set_size_request(sc, 300, -1);
        gtk_misc_set_alignment(GTK_MISC(l), 0, 0.5);
        gtk_label_set_mnemonic_widget(GTK_LABEL(l), sc);
        gtk_table_attach(GTK_TABLE(t), l, 0, 1, i, i + 1, GTK_FILL, GTK_FILL, 0, 0);
        gtk_table_attach(GTK_TABLE(t), sc, 1, 2, i, i + 1, GTK_FILL | GTK_EXPAND, GTK_FILL, 0, 0);
        g_signal_connect(f.adj[i], "value-changed", G_CALLBACK(fx_changed), &f);
    }
    gtk_box_pack_start(GTK_BOX(box), t, FALSE, FALSE, 0);
    g_signal_connect(f.compare, "toggled", G_CALLBACK(fx_changed), &f);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(d))), box, TRUE, TRUE, 0);
    gtk_widget_show_all(box);
    fx_preview_idle(&f);

    while ((r = gtk_dialog_run(GTK_DIALOG(d))) == 1) {   /* valores neutros */
        for (i = 0; i < np; i++) {
            double neutral = (params[i].min < 0 && params[i].max > 0) ? 0
                           : CLAMP(1.0, params[i].min, params[i].max);
            gtk_adjustment_set_value(f.adj[i], neutral);
        }
    }
    if (r == GTK_RESPONSE_OK) {
        for (i = 0; i < np; i++)
            vals[i] = gtk_adjustment_get_value(f.adj[i]);
        ok = TRUE;
    }
    if (f.idle)
        g_source_remove(f.idle);
    gtk_widget_destroy(d);
    g_object_unref(f.sample);
    return ok;
}
