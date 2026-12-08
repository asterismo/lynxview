/* viewer.c - la ventana: menús, barra de herramientas, atajos, abrir,
 * guardar, deshacer y la navegación por la carpeta
 *
 * Cada ventana muestra una sola imagen. Se pueden abrir todas las que
 * quieras (Ctrl+N, o lanzar el programa de nuevo).
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 * Licencia: GNU GPL v3 o posterior. Ver COPYING.
 */
#include <string.h>
#include <glib/gstdio.h>
#include "lynxview.h"
#include "tbstyle.h"

#define UNDO_MAX_BYTES ((gsize)320 * 1024 * 1024)

enum { N_NONE = 0, N_IMG = 1, N_SEL = 2, N_UNDO = 4, N_REDO = 8, N_FILE = 16, N_MOD = 32 };

typedef struct {
    const char     *id, *label, *stock;
    guint           k1;
    GdkModifierType m1;
    guint           k2;
    GdkModifierType m2;
    guint           k3;
    GdkModifierType m3;
    int             need;
    void          (*fn)(Viewer *v);
} Action;

static GList   *viewers;
static gboolean clipboard_used;
static char    *last_dir;

/* ---------- declaraciones de las acciones ---------- */
static void act_open(Viewer *v);
static void act_toolbar_compact(Viewer *v);
static void act_new_window(Viewer *v);
static void act_save(Viewer *v);
static void act_save_as(Viewer *v);
static void act_reload(Viewer *v);
static void act_trash(Viewer *v);
static void act_info(Viewer *v);
static void act_close(Viewer *v);
static void act_quit(Viewer *v);
static void act_undo(Viewer *v);
static void act_redo(Viewer *v);
static void act_copy(Viewer *v);
static void act_paste(Viewer *v);
static void act_select_all(Viewer *v);
static void act_deselect(Viewer *v);
static void act_ratio(Viewer *v);
static void act_ratio_next(Viewer *v);
static void act_crop(Viewer *v);
static void act_prefs(Viewer *v);
static void act_rot_l(Viewer *v);
static void act_rot_r(Viewer *v);
static void act_flip_h(Viewer *v);
static void act_flip_v(Viewer *v);
static void act_resize(Viewer *v);
static void act_autocolor(Viewer *v);
static void act_autolevels(Viewer *v);
static void act_gray(Viewer *v);
static void act_negative(Viewer *v);
static void act_zoom_in(Viewer *v);
static void act_zoom_out(Viewer *v);
static void act_zoom_100(Viewer *v);
static void act_zoom_fit(Viewer *v);
static void act_fullscreen(Viewer *v);
static void act_prev(Viewer *v);
static void act_next(Viewer *v);
static void act_save_all(Viewer *v);
static int  ask_save_all(Viewer *v, gboolean include_current);
static int  viewer_leave(Viewer *v);
static int  viewer_leave_to(Viewer *v, const char *path);
static void act_prev10(Viewer *v);
static void act_next10(Viewer *v);
static void act_first(Viewer *v);
static void act_last(Viewer *v);
static void act_shortcuts(Viewer *v);
static void act_about(Viewer *v);
static void act_sidebar(Viewer *v);
static void act_wb_auto(Viewer *v);
static void act_wb_pick(Viewer *v);
static void act_sharpen(Viewer *v);
static void act_sharpen_dlg(Viewer *v);
static void act_blur(Viewer *v);
static void act_blur_dlg(Viewer *v);
static void act_adjust(Viewer *v);
static void act_bc(Viewer *v);
static void act_gamma(Viewer *v);
static void act_saturation(Viewer *v);
static void act_levels(Viewer *v);
static void sync_ratio(Viewer *v);
static void act_thumbs(Viewer *v);
static void act_sort(Viewer *v);

#define C GDK_CONTROL_MASK
#define S GDK_SHIFT_MASK

/* Todas las funciones tienen atajo. Teclas al estilo IrfanView donde
 * se puede (R, L, Ctrl+Y, Ctrl+R, Mayús+U, Espacio, Retroceso…). */
static const Action actions[] = {
    { "open",       N_("_Open…"),                  GTK_STOCK_OPEN,     GDK_KEY_o, 0, GDK_KEY_o, C, 0, 0, N_NONE, act_open },
    { "new_window", N_("_New Window"),           GTK_STOCK_NEW,      GDK_KEY_n, C, 0, 0, 0, 0, N_NONE, act_new_window },
    { "save",       N_("_Save (overwrites)"),   GTK_STOCK_SAVE,     GDK_KEY_s, C, 0, 0, 0, 0, N_IMG, act_save },
    { "save_as",    N_("Save _As…"),           GTK_STOCK_SAVE_AS,  GDK_KEY_s, C | S, GDK_KEY_s, 0, 0, 0, N_IMG, act_save_as },
    { "save_all",   N_("Save A_ll Modified"),  LYNX_STOCK_SAVE_ALL, GDK_KEY_a, C | S, 0, 0, 0, 0, N_MOD, act_save_all },
    { "reload",     N_("_Reload from Disk"),      GTK_STOCK_REVERT_TO_SAVED, GDK_KEY_F5, 0, 0, 0, 0, 0, N_FILE, act_reload },
    { "info",       N_("_Information"),             GTK_STOCK_INFO,     GDK_KEY_i, 0, 0, 0, 0, 0, N_IMG, act_info },
    { "trash",      N_("Move to _Trash"),    GTK_STOCK_DELETE,   GDK_KEY_Delete, 0, GDK_KEY_KP_Delete, 0, 0, 0, N_FILE, act_trash },
    { "close",      N_("_Close Window"),          GTK_STOCK_CLOSE,    GDK_KEY_w, C, 0, 0, 0, 0, N_NONE, act_close },
    { "quit",       N_("_Quit (all windows)"), GTK_STOCK_QUIT,  GDK_KEY_q, C, GDK_KEY_q, 0, 0, 0, N_NONE, act_quit },

    { "undo",       N_("_Undo"),                GTK_STOCK_UNDO,     GDK_KEY_z, C, 0, 0, 0, 0, N_UNDO, act_undo },
    { "redo",       N_("_Redo"),                 GTK_STOCK_REDO,     GDK_KEY_z, C | S, 0, 0, 0, 0, N_REDO, act_redo },
    { "copy",       N_("_Copy"),                  GTK_STOCK_COPY,     GDK_KEY_c, C, 0, 0, 0, 0, N_IMG, act_copy },
    { "paste",      N_("_Paste"),                   GTK_STOCK_PASTE,    GDK_KEY_v, C, 0, 0, 0, 0, N_NONE, act_paste },
    { "select_all", N_("Select _All"),        LYNX_STOCK_SELECT_ALL, GDK_KEY_a, C, 0, 0, 0, 0, N_IMG, act_select_all },
    { "deselect",   N_("_Deselect"),     GTK_STOCK_CLEAR,    GDK_KEY_d, C, 0, 0, 0, 0, N_SEL, act_deselect },
    { "ratio",      N_("_Fixed Aspect Ratio"),         NULL,               GDK_KEY_p, 0, 0, 0, 0, 0, N_NONE, act_ratio },
    { "ratio_next", N_("Next Aspect _Ratio"),   NULL,               GDK_KEY_p, S, 0, 0, 0, 0, N_NONE, act_ratio_next },
    { "crop",       N_("Cro_p to Selection"), LYNX_STOCK_CROP,     GDK_KEY_y, C, GDK_KEY_x, C, 0, 0, N_SEL, act_crop },
    { "prefs",      N_("Pr_eferences…"),           GTK_STOCK_PREFERENCES, GDK_KEY_p, C, 0, 0, 0, 0, N_NONE, act_prefs },

    { "rot_l",      N_("Rotate _Left"),    LYNX_STOCK_ROTATE_LEFT,  GDK_KEY_l, 0, 0, 0, 0, 0, N_IMG, act_rot_l },
    { "rot_r",      N_("Rotate _Right"),      LYNX_STOCK_ROTATE_RIGHT, GDK_KEY_r, 0, 0, 0, 0, 0, N_IMG, act_rot_r },
    { "flip_h",     N_("Flip _Horizontally"),      LYNX_STOCK_FLIP_H,   GDK_KEY_h, 0, 0, 0, 0, 0, N_IMG, act_flip_h },
    { "flip_v",     N_("Flip _Vertically"),        LYNX_STOCK_FLIP_V,   GDK_KEY_v, 0, 0, 0, 0, 0, N_IMG, act_flip_v },
    { "resize",     N_("Re_size…"),         LYNX_STOCK_RESIZE,   GDK_KEY_r, C, 0, 0, 0, 0, N_IMG, act_resize },
    { "autocolor",  N_("Auto _Color Correction"), LYNX_STOCK_AUTOCOLOR, GDK_KEY_u, S, 0, 0, 0, 0, N_IMG, act_autocolor },
    { "autolevels", N_("Auto _Levels (keeps the colors)"), LYNX_STOCK_AUTOLEVELS, GDK_KEY_l, S, 0, 0, 0, 0, N_IMG, act_autolevels },
    { "wb_auto",    N_("Auto _White Balance"), LYNX_STOCK_WB_AUTO, GDK_KEY_w, S, 0, 0, 0, 0, N_IMG, act_wb_auto },
    { "wb_pick",    N_("White Balance with a Cl_ick"), LYNX_STOCK_WB_PICK, GDK_KEY_w, 0, 0, 0, 0, 0, N_IMG, act_wb_pick },
    { "adjust",     N_("_Brightness, Contrast, Gamma and Saturation…"), LYNX_STOCK_ADJUST, GDK_KEY_g, S, 0, 0, 0, 0, N_IMG, act_adjust },
    { "bc",         N_("Brightness and C_ontrast…"), NULL, GDK_KEY_c, S, 0, 0, 0, 0, N_IMG, act_bc },
    { "gamma",      N_("_Gamma…"), NULL, GDK_KEY_g, C | S, 0, 0, 0, 0, N_IMG, act_gamma },
    { "saturation", N_("_Saturation…"), NULL, GDK_KEY_u, C | S, 0, 0, 0, 0, N_IMG, act_saturation },
    { "levels",     N_("Le_vels (Stretch)…"), NULL, GDK_KEY_l, C, 0, 0, 0, 0, N_IMG, act_levels },
    { "sharpen",    N_("S_harpen"), LYNX_STOCK_SHARPEN, GDK_KEY_s, S, 0, 0, 0, 0, N_IMG, act_sharpen },
    { "sharpen_dlg",N_("Sharpen with Se_ttings…"), NULL, GDK_KEY_s, C | GDK_MOD1_MASK, 0, 0, 0, 0, N_IMG, act_sharpen_dlg },
    { "blur",       N_("Bl_ur"), LYNX_STOCK_BLUR, GDK_KEY_b, S, 0, 0, 0, 0, N_IMG, act_blur },
    { "blur_dlg",   N_("Blur with Setti_ngs…"), NULL, GDK_KEY_b, C | GDK_MOD1_MASK, 0, 0, 0, 0, N_IMG, act_blur_dlg },
    { "gray",       N_("_Grayscale"),        LYNX_STOCK_GRAY,     GDK_KEY_g, C, 0, 0, 0, 0, N_IMG, act_gray },
    { "negative",   N_("Ne_gative"),                LYNX_STOCK_NEGATIVE, GDK_KEY_i, C | S, 0, 0, 0, 0, N_IMG, act_negative },

    { "zoom_in",    N_("Zoom _In"),                 GTK_STOCK_ZOOM_IN,  GDK_KEY_plus, 0, GDK_KEY_KP_Add, 0, GDK_KEY_equal, 0, N_IMG, act_zoom_in },
    { "zoom_out",   N_("Zoom _Out"),                  GTK_STOCK_ZOOM_OUT, GDK_KEY_minus, 0, GDK_KEY_KP_Subtract, 0, 0, 0, N_IMG, act_zoom_out },
    { "zoom_100",   N_("_Actual Size (100 %)"),     GTK_STOCK_ZOOM_100, GDK_KEY_1, 0, GDK_KEY_KP_Divide, 0, GDK_KEY_h, C, N_IMG, act_zoom_100 },
    { "zoom_fit",   N_("_Fit to Window"),    GTK_STOCK_ZOOM_FIT, GDK_KEY_f, 0, GDK_KEY_KP_Multiply, 0, GDK_KEY_0, 0, N_IMG, act_zoom_fit },
    { "sidebar",    N_("Folder _Sidebar"), GTK_STOCK_INDEX, GDK_KEY_F9, 0, 0, 0, 0, 0, N_NONE, act_sidebar },
    { "thumbs",     N_("_Thumbnails in the Sidebar"), NULL, GDK_KEY_t, 0, 0, 0, 0, 0, N_NONE, act_thumbs },
    { "sort_name",  N_("Sort by _Name (otherwise newest first)"), NULL, GDK_KEY_o, S, 0, 0, 0, 0, N_NONE, act_sort },
    { "toolbar_compact", N_("_Compact Toolbar"), NULL, TBSTYLE_KEY, TBSTYLE_MODS, 0, 0, 0, 0, N_NONE, act_toolbar_compact },
    { "fullscreen", N_("_Fullscreen"),       GTK_STOCK_FULLSCREEN, GDK_KEY_Return, 0, GDK_KEY_F11, 0, GDK_KEY_KP_Enter, 0, N_NONE, act_fullscreen },
    { "prev",       N_("_Previous Image"),         GTK_STOCK_GO_BACK,  GDK_KEY_BackSpace, 0, GDK_KEY_Up, 0, 0, 0, N_FILE, act_prev },
    { "next",       N_("_Next Image"),        GTK_STOCK_GO_FORWARD, GDK_KEY_space, 0, GDK_KEY_Down, 0, 0, 0, N_FILE, act_next },
    { "prev10",     N_("_Back 10 Images"),      NULL, GDK_KEY_Page_Up, 0, GDK_KEY_KP_Page_Up, 0, 0, 0, N_FILE, act_prev10 },
    { "next10",     N_("_Forward 10 Images"),   NULL, GDK_KEY_Page_Down, 0, GDK_KEY_KP_Page_Down, 0, 0, 0, N_FILE, act_next10 },
    { "first",      N_("Fi_rst in Folder"),   GTK_STOCK_GOTO_FIRST, GDK_KEY_Home, 0, 0, 0, 0, 0, N_FILE, act_first },
    { "last",       N_("La_st in Folder"),    GTK_STOCK_GOTO_LAST, GDK_KEY_End, 0, 0, 0, 0, 0, N_FILE, act_last },

    { "shortcuts",  N_("_Keyboard Shortcuts"),       GTK_STOCK_HELP,     GDK_KEY_F1, 0, 0, 0, 0, 0, N_NONE, act_shortcuts },
    { "about",      N_("_About LynxView"),       GTK_STOCK_ABOUT,    GDK_KEY_F1, S, 0, 0, 0, 0, N_NONE, act_about },
};
#define N_ACTIONS ((int)G_N_ELEMENTS(actions))

static const char *menu_file[]  = { "open", "new_window", "-", "save", "save_as", "save_all", "reload", "-",
                                    "info", "trash", "-", "close", "quit", NULL };
static const char *menu_edit[]  = { "undo", "redo", "-", "copy", "paste", "-", "select_all",
                                    "deselect", "ratio", "ratio_next", "crop", "-", "prefs", NULL };
static const char *menu_image[] = { "rot_l", "rot_r", "flip_h", "flip_v", "-", "resize", "-",
                                    "gray", "negative", NULL };
static const char *menu_adjust[] = { "autocolor", "autolevels", "wb_auto", "wb_pick", "-",
                                     "bc", "gamma", "saturation", "levels", "adjust", "-",
                                     "sharpen", "sharpen_dlg", "blur", "blur_dlg", NULL };
static const char *menu_view[]  = { "zoom_in", "zoom_out", "zoom_100", "zoom_fit", "-",
                                    "fullscreen", "toolbar_compact", "-", "sidebar", "thumbs", "sort_name", "-",
                                    "prev", "next", "prev10", "next10", "first", "last", NULL };
static const char *menu_help[]  = { "shortcuts", "about", NULL };
static const char *menu_popup[] = { "crop", "copy", "deselect", "-", "rot_l", "rot_r", "-",
                                    "save", "save_as", "-", "zoom_fit", "zoom_100",
                                    "fullscreen", "-", "info", "open", NULL };
static const char *toolbar_items[] = { "open", "save", "save_as", "save_all", "-", "sidebar", "prev", "next", "-",
                                       "zoom_in", "zoom_out", "zoom_100", "zoom_fit", "fullscreen", "-",
                                       "rot_l", "rot_r", "flip_h", "flip_v", "-",
                                       "RATIO", "crop", "-", "resize", "autocolor", "autolevels", "wb_auto",
                                       "adjust", "sharpen", "-",
                                       "undo", "redo", "-", "info", NULL };

/* La barra normal lleva solo los botones principales, con un nombre corto
 * abajo, y de un solo clic: los que abren un diálogo con ajustes (tamaño,
 * brillo y contraste, información...) quedan en los menús. La compacta (Ctrl+Alt+H)
 * lleva todos, solo con el ícono. Con más de treinta botones con nombre,
 * la barra no entraría en la ventana. */
static const struct { const char *id, *label; } toolbar_named[] = {
    { "open", N_("Open") }, { "save", N_("Save") },
    { "prev", N_("Previous") }, { "next", N_("Next") },
    { "zoom_fit", N_("Fit") }, { "zoom_100", N_("100 %") }, { "fullscreen", N_("Full Screen") },
    { "rot_l", N_("Rotate Left") }, { "rot_r", N_("Rotate Right") },
    { "crop", N_("Crop") }, { "autocolor", N_("Auto Color") }, { "autolevels", N_("Levels") },
    { "sharpen", N_("Sharpen") },
    { "undo", N_("Undo") },
};

static int
action_index(const char *id)
{
    int i;
    for (i = 0; i < N_ACTIONS; i++)
        if (g_str_equal(actions[i].id, id))
            return i;
    g_error("acción desconocida: %s", id);
    return -1;
}

static gboolean
action_enabled(Viewer *v, int i)
{
    int n = actions[i].need;
    if ((n & N_IMG) && !v->pix)
        return FALSE;
    if ((n & N_SEL) && !(v->pix && v->has_sel))
        return FALSE;
    if ((n & N_UNDO) && !v->undo)
        return FALSE;
    if ((n & N_REDO) && !v->redo)
        return FALSE;
    if ((n & N_FILE) && !v->path)
        return FALSE;
    if ((n & N_MOD) && !(g_hash_table_size(v->pending) ||
                         (v->pix && v->pix != v->saved_pix && v->path)))
        return FALSE;
    return TRUE;
}

static void
run_action(Viewer *v, int i)
{
    if (action_enabled(v, i))
        actions[i].fn(v);
}

static char *
plain_label(const char *label)
{
    GString    *s = g_string_new(NULL);
    const char *p;
    for (p = label; *p; p++)
        if (*p != '_')
            g_string_append_c(s, *p);
    return g_string_free(s, FALSE);
}

static char *
keys_text(const Action *a)
{
    GString *s = g_string_new(NULL);
    guint    k[3] = { a->k1, a->k2, a->k3 };
    guint    m[3] = { a->m1, a->m2, a->m3 };
    int      i;
    for (i = 0; i < 3; i++) {
        char *l;
        if (!k[i])
            continue;
        l = gtk_accelerator_get_label(k[i], m[i]);
        if (s->len)
            g_string_append(s, "  ·  ");
        g_string_append(s, l);
        g_free(l);
    }
    return g_string_free(s, FALSE);
}

/* ---------- estado y barra de estado ---------- */

static gboolean
is_modified(Viewer *v)
{
    return v->pix && v->pix != v->saved_pix;
}

static char *
display_name(Viewer *v)
{
    if (!v->path)
        return g_strdup(v->pix ? _("Pasted from the clipboard") : "");
    return g_filename_display_basename(v->path);
}

static int
position_of(Viewer *v, gboolean *found)
{
    char *base;
    int   i;

    *found = FALSE;
    if (!v->path || !v->files)
        return 0;
    base = g_path_get_basename(v->path);
    for (i = 0; i < v->nfiles; i++) {
        if (g_str_equal(v->files[i].name, base)) {
            *found = TRUE;
            v->last_pos = i;
            g_free(base);
            return i;
        }
    }
    g_free(base);
    /* el archivo ya no está (se borró o renombró): seguir desde donde estaba */
    return CLAMP(v->last_pos, 0, v->nfiles);
}

/* relee la carpeta si cambió; solo nombres, fechas y tamaños */
static void
dir_ensure(Viewer *v)
{
    if (!v->dir)
        return;
    if (!v->files || dir_mtime(v->dir) != v->dir_mtime) {
        free_entries(v->files, v->nfiles);
        v->files = list_images(v->dir, prefs.sort, &v->nfiles, &v->dir_mtime);
        sidebar_fill(v);
    }
}

static void
set_dir(Viewer *v, char *dir)   /* se queda con dir */
{
    if (dir && v->dir && g_str_equal(dir, v->dir)) {
        g_free(dir);
        return;
    }
    free_entries(v->files, v->nfiles);
    v->files = NULL;
    v->nfiles = 0;
    v->last_pos = 0;
    g_free(v->dir);
    v->dir = dir;
    g_hash_table_remove_all(v->thumb_cache);
    thumbs_clear(v->thumbs);
    if (!dir)
        sidebar_fill(v);
}

void
viewer_set_sort(Viewer *v, int sort)
{
    GList *l;
    prefs.sort = sort;
    prefs_save();
    for (l = viewers; l; l = l->next) {
        Viewer *w = l->data;
        free_entries(w->files, w->nfiles);
        w->files = NULL;
        w->nfiles = 0;
        dir_ensure(w);
        sidebar_sync(w);
        sync_ratio(w);
        viewer_refresh(w);
    }
    viewer_message(v, sort == SORT_DATE ? _("Order: newest first") : _("Order: by name"));
}

static void
update_title(Viewer *v)
{
    char *name = display_name(v), *t;
    if (v->pix)
        t = g_strdup_printf("%s%s — %s", is_modified(v) ? "*" : "", name, LYNX_NAME);
    else
        t = g_strdup(LYNX_NAME);
    gtk_window_set_title(GTK_WINDOW(v->win), t);
    g_free(t);
    g_free(name);
}

static void
update_status(Viewer *v)
{
    char     *name, *fmt, *size, *t;
    gboolean  found;
    int       pos;

    if (!v->pix) {
        gtk_label_set_text(GTK_LABEL(v->st_file), _("No image"));
        gtk_label_set_text(GTK_LABEL(v->st_info), "");
        gtk_label_set_text(GTK_LABEL(v->st_zoom), "");
        gtk_label_set_text(GTK_LABEL(v->st_sel), "");
        gtk_label_set_text(GTK_LABEL(v->st_pix), "");
        return;
    }
    name = display_name(v);
    pos = position_of(v, &found);
    if (found && v->nfiles > 0)
        t = g_strdup_printf("%s   %d/%d", name, pos + 1, v->nfiles);
    else
        t = g_strdup(name);
    gtk_label_set_text(GTK_LABEL(v->st_file), t);
    g_free(t);
    g_free(name);

    fmt = format_display_name(v->format);
    size = v->file_size > 0 ? g_format_size(v->file_size) : g_strdup("—");
    t = g_strdup_printf("%d × %d   %s   %s%s", gdk_pixbuf_get_width(v->pix),
                        gdk_pixbuf_get_height(v->pix), fmt, size,
                        is_modified(v) ? _("   modified") : "");
    gtk_label_set_text(GTK_LABEL(v->st_info), t);
    g_free(t);
    g_free(size);
    g_free(fmt);

    t = g_strdup_printf("%.4g %%%s", v->zoom * 100,
                        v->zmode == ZM_MANUAL ? "" : _(" (fitted)"));
    gtk_label_set_text(GTK_LABEL(v->st_zoom), t);
    g_free(t);
}

static int
gcd(int a, int b)
{
    while (b) {
        int t = a % b;
        a = b;
        b = t;
    }
    return a;
}

void
viewer_update_selection(Viewer *v)
{
    char *t;
    if (!v->pix || !v->has_sel) {
        gtk_label_set_text(GTK_LABEL(v->st_sel), "");
    } else {
        int g = gcd(v->sw, v->sh), a = v->sw / MAX(g, 1), b = v->sh / MAX(g, 1);
        char *r = (a <= 32 && b <= 32) ? g_strdup_printf("%d:%d", a, b)
                                       : g_strdup_printf("%.3f", (double)v->sw / v->sh);
        t = g_strdup_printf(_("Sel. %d × %d  at %d, %d  (%s)"), v->sw, v->sh, v->sx, v->sy, r);
        gtk_label_set_text(GTK_LABEL(v->st_sel), t);
        g_free(t);
        g_free(r);
    }
    gtk_widget_set_visible(gtk_widget_get_parent(v->st_sel), v->pix && v->has_sel);
    viewer_refresh(v);
}

void
viewer_update_pixel(Viewer *v, int x, int y, gboolean inside)
{
    char *t;
    if (!inside || !v->pix) {
        gtk_label_set_text(GTK_LABEL(v->st_pix), "");
        return;
    }
    {
        int           n = gdk_pixbuf_get_n_channels(v->pix);
        const guchar *p = gdk_pixbuf_get_pixels(v->pix) +
                          (gsize)y * gdk_pixbuf_get_rowstride(v->pix) + (gsize)x * n;
        if (n == 4)
            t = g_strdup_printf("%d, %d   R %d  G %d  B %d  A %d", x, y, p[0], p[1], p[2], p[3]);
        else
            t = g_strdup_printf("%d, %d   R %d  G %d  B %d", x, y, p[0], p[1], p[2]);
    }
    gtk_label_set_text(GTK_LABEL(v->st_pix), t);
    g_free(t);
}

static void
update_actions(Viewer *v)
{
    int     i;
    GSList *l;
    for (i = 0; i < N_ACTIONS; i++)
        for (l = v->act_widgets[i]; l; l = l->next)
            gtk_widget_set_sensitive(l->data, action_enabled(v, i));
}

void
viewer_refresh(Viewer *v)
{
    gboolean mod = v->path && is_modified(v);
    update_title(v);
    update_status(v);
    update_actions(v);
    /* la actual pasó a modificada (o se guardó): sube o baja en la lista */
    if (mod != v->side_cur_mod) {
        v->side_cur_mod = mod;
        sidebar_fill(v);
    }
}

static gboolean
msg_clear(gpointer data)
{
    Viewer *v = data;
    gtk_statusbar_pop(GTK_STATUSBAR(v->statusbar), 1);
    v->msg_timeout = 0;
    return FALSE;
}

void
viewer_message(Viewer *v, const char *fmt, ...)
{
    va_list ap;
    char   *t;
    va_start(ap, fmt);
    t = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    gtk_statusbar_pop(GTK_STATUSBAR(v->statusbar), 1);
    gtk_statusbar_push(GTK_STATUSBAR(v->statusbar), 1, t);
    g_free(t);
    if (v->msg_timeout)
        g_source_remove(v->msg_timeout);
    v->msg_timeout = g_timeout_add_seconds(5, msg_clear, v);
}

void
viewer_redraw_all(void)
{
    GList *l;
    for (l = viewers; l; l = l->next) {
        Viewer *v = l->data;
        canvas_drop_cache(v);
        canvas_layout(v);
        gtk_widget_queue_draw(v->area);
        viewer_refresh(v);
    }
}

static void
busy(Viewer *v, gboolean on)
{
    static GdkCursor *watch;
    GdkWindow        *w = gtk_widget_get_window(v->win);
    if (!w)
        return;
    if (!watch)
        watch = gdk_cursor_new(GDK_WATCH);
    gdk_window_set_cursor(w, on ? watch : NULL);
    if (on)
        gdk_flush();
}

/* ---------- imagen actual ---------- */

static void
free_stack(GSList **l)
{
    g_slist_free_full(*l, g_object_unref);
    *l = NULL;
}

static void
clear_image(Viewer *v)
{
    free_stack(&v->undo);
    free_stack(&v->redo);
    if (v->pix)
        g_object_unref(v->pix);
    if (v->saved_pix)
        g_object_unref(v->saved_pix);
    v->pix = v->saved_pix = NULL;
    g_free(v->path);
    g_free(v->format);
    g_free(v->icc);
    v->path = v->format = v->icc = NULL;
    v->file_size = 0;
    v->has_sel = FALSE;
    v->drag = DRAG_NONE;
    v->pick_wb = FALSE;
    canvas_drop_cache(v);
}

static void
size_window(Viewer *v)
{
    GdkScreen     *scr = gtk_window_get_screen(GTK_WINDOW(v->win));
    GdkRectangle   g;
    GtkRequisition r1, r2, r3;
    int            px, py, mon, w, h, chrome;

    gdk_display_get_pointer(gdk_screen_get_display(scr), NULL, &px, &py, NULL);
    mon = gdk_screen_get_monitor_at_point(scr, px, py);
    gdk_screen_get_monitor_geometry(scr, mon, &g);
    /* todavía no se mostró la ventana: sin esto miden cero */
    gtk_widget_show_all(v->menubar);
    gtk_widget_show_all(v->toolbar);
    gtk_widget_show_all(v->statusbar);
    gtk_widget_size_request(v->menubar, &r1);
    /* ancho natural de la barra: que no se escondan íconos en la flecha */
    gtk_toolbar_set_show_arrow(GTK_TOOLBAR(v->toolbar), FALSE);
    gtk_widget_size_request(v->toolbar, &r2);
    gtk_toolbar_set_show_arrow(GTK_TOOLBAR(v->toolbar), TRUE);
    gtk_widget_size_request(v->statusbar, &r3);
    chrome = r1.height + r2.height + r3.height + 12;
    w = gdk_pixbuf_get_width(v->pix) + 4 +
        (prefs.side_shown && !v->fullscreen ? prefs.side_width + 6 : 0);
    h = gdk_pixbuf_get_height(v->pix) + chrome;
    w = CLAMP(MAX(w, r2.width + 8), MIN(640, g.width), (int)(g.width * 0.92));
    h = CLAMP(h, MIN(480, g.height), (int)(g.height * 0.92) - 30);
    if (gtk_widget_get_visible(v->win))
        gtk_window_resize(GTK_WINDOW(v->win), w, h);
    else
        gtk_window_set_default_size(GTK_WINDOW(v->win), w, h);
    v->sized = TRUE;
}

static void
start_preload(Viewer *v)
{
    gboolean found;
    int      pos, next;
    char    *p;

    if (!v->files || v->nfiles < 2)
        return;
    pos = position_of(v, &found);
    if (!found)
        return;
    next = (pos + (v->nav_dir < 0 ? -1 : 1) + v->nfiles) % v->nfiles;
    p = g_build_filename(v->dir, v->files[next].name, NULL);
    preload_start(v->pre, p);
    g_free(p);
}

static void finish_install(Viewer *v, const char *path);

static void
install_image(Viewer *v, LoadedImage *li, const char *path)
{
    clear_image(v);
    v->pix = li->pix;
    v->saved_pix = g_object_ref(li->pix);
    v->format = li->format;
    v->icc = li->icc;
    v->file_size = li->size;
    memset(li, 0, sizeof *li);
    finish_install(v, path);
}

/* ---------- cambios pendientes de otras imágenes ---------- */

typedef struct {
    GdkPixbuf *pix, *saved;
    GSList    *undo, *redo;
    char      *format, *icc;
    gint64     file_size;
} Pending;

static void
pending_free(gpointer data)
{
    Pending *p = data;
    if (p->pix)
        g_object_unref(p->pix);
    if (p->saved)
        g_object_unref(p->saved);
    free_stack(&p->undo);
    free_stack(&p->redo);
    g_free(p->format);
    g_free(p->icc);
    g_free(p);
}

/* la imagen actual, con sus cambios y su deshacer, pasa a la lista de
 * pendientes; el visor queda vacío, listo para abrir otra */
static void
stash_current(Viewer *v)
{
    Pending *p = g_new0(Pending, 1);
    p->pix = v->pix;
    p->saved = v->saved_pix;
    p->undo = v->undo;
    p->redo = v->redo;
    p->format = v->format;
    p->icc = v->icc;
    p->file_size = v->file_size;
    v->pix = v->saved_pix = NULL;
    v->undo = v->redo = NULL;
    v->format = v->icc = NULL;
    g_hash_table_replace(v->pending, g_strdup(v->path), p);
}

/* vuelve a abrir una imagen pendiente tal como se dejó */
static void
install_pending(Viewer *v, Pending *p, const char *path)
{
    clear_image(v);
    v->pix = p->pix;
    v->saved_pix = p->saved;
    v->undo = p->undo;
    v->redo = p->redo;
    v->format = p->format;
    v->icc = p->icc;
    v->file_size = p->file_size;
    g_free(p);
    finish_install(v, path);
    viewer_refresh(v);
}

static gboolean
side_visible(Viewer *v)
{
    return v->side && gtk_widget_get_visible(v->side) && !v->fullscreen;
}

gboolean
viewer_entry_modified(Viewer *v, const char *name)
{
    char    *p;
    gboolean r;
    if (!v->dir)
        return FALSE;
    p = g_build_filename(v->dir, name, NULL);
    r = g_hash_table_contains(v->pending, p) ||
        (v->path && is_modified(v) && g_str_equal(p, v->path));
    g_free(p);
    return r;
}

static void
finish_install(Viewer *v, const char *path)
{
    char *dir;

    v->path = path ? g_strdup(path) : NULL;
    v->zmode = ZM_AUTO;
    gtk_adjustment_set_value(v->hadj, 0);
    gtk_adjustment_set_value(v->vadj, 0);

    dir = path ? g_path_get_dirname(path) : NULL;
    set_dir(v, dir);
    if (v->dir) {
        g_free(last_dir);
        last_dir = g_strdup(v->dir);
    }
    dir_ensure(v);
    if (!v->sized)
        size_window(v);
    canvas_layout(v);
    gtk_widget_queue_draw(v->area);
    viewer_update_selection(v);
    sidebar_sync(v);
    start_preload(v);
}

static gboolean
open_file(Viewer *v, const char *path, gboolean quiet)
{
    char       *abs = g_canonicalize_filename(path, NULL);
    LoadedImage li;
    GError     *err = NULL;

    {
        gpointer key, val;
        if (g_hash_table_lookup_extended(v->pending, abs, &key, &val)) {
            g_hash_table_steal(v->pending, abs);
            g_free(key);
            install_pending(v, val, abs);
            g_free(abs);
            return TRUE;
        }
    }
    busy(v, TRUE);
    if (!preload_take(v->pre, abs, &li) && !image_load(abs, &li, &err)) {
        char *name = g_filename_display_basename(abs);
        busy(v, FALSE);
        if (quiet) {
            viewer_message(v, _("Could not open %s"), name);
        } else {
            char *t = g_strdup_printf(_("Could not open “%s”"), name);
            dialog_error(v->win, t, err ? err->message : NULL);
            g_free(t);
        }
        if (err)
            g_error_free(err);
        g_free(name);
        g_free(abs);
        return FALSE;
    }
    install_image(v, &li, abs);
    busy(v, FALSE);
    g_free(abs);
    return TRUE;
}

gboolean
viewer_open(Viewer *v, const char *path)
{
    return open_file(v, path, FALSE);
}

void
viewer_set_image(Viewer *v, GdkPixbuf *pix, const char *title)
{
    LoadedImage li = { g_object_ref(pix), NULL, NULL, 0 };
    install_image(v, &li, NULL);
    /* algo pegado todavía no está en disco: cuenta como modificado */
    g_object_unref(v->saved_pix);
    v->saved_pix = NULL;
    viewer_refresh(v);
    if (title)
        viewer_message(v, "%s", title);
}

static void
push_undo(Viewer *v)
{
    GSList *l;
    gsize   total = 0;
    int     i = 0;

    v->undo = g_slist_prepend(v->undo, g_object_ref(v->pix));
    free_stack(&v->redo);
    /* límite de memoria: siempre queda al menos un paso */
    for (l = v->undo; l; l = l->next, i++) {
        GdkPixbuf *p = l->data;
        total += (gsize)gdk_pixbuf_get_rowstride(p) * gdk_pixbuf_get_height(p);
        if (i > 0 && total > UNDO_MAX_BYTES) {
            GSList *rest = l->next;
            l->next = NULL;
            g_slist_free_full(rest, g_object_unref);
            break;
        }
    }
}

static void
apply(Viewer *v, GdkPixbuf *np, gboolean geometry, const char *msg)
{
    if (!np)
        return;
    push_undo(v);
    g_object_unref(v->pix);
    v->pix = np;
    if (geometry) {
        v->has_sel = FALSE;
        if (v->zmode == ZM_MANUAL)
            v->zmode = ZM_AUTO;
    }
    canvas_drop_cache(v);
    canvas_layout(v);
    gtk_widget_queue_draw(v->area);
    viewer_update_selection(v);
    if (msg)
        viewer_message(v, "%s", msg);
}

/* ---------- navegación por la carpeta ---------- */

static void
nav(Viewer *v, int which)
{
    gboolean found;
    int      pos, target, step, tries;
    char    *p;

    if (!v->path || !v->dir)
        return;
    dir_ensure(v);
    if (v->nfiles == 0)
        return;
    pos = position_of(v, &found);
    switch (which) {
    case 1:  target = found ? pos + 1 : pos; break;
    case -1: target = pos - 1; break;
    case -2: target = 0; break;
    default: target = v->nfiles - 1; break;
    }
    step = (which == 1 || which == -2) ? 1 : -1;
    if (target >= v->nfiles) {
        target = 0;
        viewer_message(v, _("Back to the first one in the folder"));
    } else if (target < 0) {
        target = v->nfiles - 1;
        viewer_message(v, _("Back to the last one in the folder"));
    }
    if (found && target == pos)
        return;
    if (!viewer_leave(v))
        return;
    v->nav_dir = step;
    for (tries = 0; tries < v->nfiles; tries++) {
        gboolean ok;
        p = g_build_filename(v->dir, v->files[target].name, NULL);
        ok = open_file(v, p, TRUE);
        g_free(p);
        if (ok)
            break;
        target = (target + step + v->nfiles) % v->nfiles;
    }
}

/* salto de varias imágenes (Re Pág / Av Pág): sin dar la vuelta, se
 * detiene en la primera o la última */
static void
nav_jump(Viewer *v, int n)
{
    gboolean found;
    int      pos, target, step, tries;
    char    *p;

    if (!v->path || !v->dir)
        return;
    dir_ensure(v);
    if (v->nfiles == 0)
        return;
    pos = position_of(v, &found);
    if (!found && n > 0)
        pos--;                      /* el archivo ya no está: pos es el siguiente */
    target = CLAMP(pos + n, 0, v->nfiles - 1);
    if (found && target == pos) {
        viewer_message(v, "%s", n > 0 ? _("This is the last one in the folder")
                                      : _("This is the first one in the folder"));
        return;
    }
    if (!viewer_leave(v))
        return;
    step = n > 0 ? 1 : -1;
    v->nav_dir = step;
    for (tries = 0; tries < v->nfiles && target >= 0 && target < v->nfiles; tries++) {
        gboolean ok;
        p = g_build_filename(v->dir, v->files[target].name, NULL);
        ok = open_file(v, p, TRUE);
        g_free(p);
        if (ok)
            break;
        target += step;
    }
}

static void act_prev10(Viewer *v) { nav_jump(v, -LYNX_PAGE_STEP); }
static void act_next10(Viewer *v) { nav_jump(v, LYNX_PAGE_STEP); }
static void act_prev(Viewer *v)  { nav(v, -1); }
static void act_next(Viewer *v)  { nav(v, 1); }
static void act_first(Viewer *v) { nav(v, -2); }
static void act_last(Viewer *v)  { nav(v, 2); }

/* ---------- archivo ---------- */

static void
on_update_preview(GtkFileChooser *fc, GtkWidget *img)
{
    char      *f = gtk_file_chooser_get_preview_filename(fc);
    GdkPixbuf *p = NULL;
    if (f && g_file_test(f, G_FILE_TEST_IS_REGULAR))
        p = gdk_pixbuf_new_from_file_at_size(f, 200, 200, NULL);
    gtk_image_set_from_pixbuf(GTK_IMAGE(img), p);
    gtk_file_chooser_set_preview_widget_active(fc, p != NULL);
    if (p)
        g_object_unref(p);
    g_free(f);
}

static void
add_filters(GtkFileChooser *fc)
{
    GtkFileFilter *f = gtk_file_filter_new();
    gtk_file_filter_set_name(f, _("Images"));
    gtk_file_filter_add_pixbuf_formats(f);
    gtk_file_chooser_add_filter(fc, f);
    f = gtk_file_filter_new();
    gtk_file_filter_set_name(f, _("All files"));
    gtk_file_filter_add_pattern(f, "*");
    gtk_file_chooser_add_filter(fc, f);
}

static void
act_open(Viewer *v)
{
    GtkWidget *d = gtk_file_chooser_dialog_new(_("Open Image"), GTK_WINDOW(v->win),
        GTK_FILE_CHOOSER_ACTION_OPEN, GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
        GTK_STOCK_OPEN, GTK_RESPONSE_ACCEPT, NULL);
    GtkWidget *prev = gtk_image_new();
    GSList    *files, *l;

    gtk_file_chooser_set_select_multiple(GTK_FILE_CHOOSER(d), TRUE);
    add_filters(GTK_FILE_CHOOSER(d));
    if (v->dir || last_dir)
        gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(d), v->dir ? v->dir : last_dir);
    /* vista previa solo del archivo marcado; nada de miniaturas de toda la carpeta */
    gtk_widget_set_size_request(prev, 210, -1);
    gtk_file_chooser_set_preview_widget(GTK_FILE_CHOOSER(d), prev);
    g_signal_connect(d, "update-preview", G_CALLBACK(on_update_preview), prev);

    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) {
        files = gtk_file_chooser_get_filenames(GTK_FILE_CHOOSER(d));
        gtk_widget_destroy(d);
        for (l = files; l; l = l->next) {
            if (l == files && viewer_leave_to(v, l->data)) {
                open_file(v, l->data, FALSE);
            } else if (l != files) {
                Viewer *n = viewer_new();
                if (viewer_open(n, l->data))
                    viewer_show(n);
                else
                    gtk_widget_destroy(n->win);
            }
        }
        g_slist_free_full(files, g_free);
        return;
    }
    gtk_widget_destroy(d);
}

static void
act_new_window(Viewer *v)
{
    viewer_show(viewer_new());
}

static gboolean
save_to(Viewer *v, const char *path, const char *format)
{
    GError  *err = NULL;
    GStatBuf st;
    char    *name;

    busy(v, TRUE);
    if (!image_save(v->pix, path, format, v->icc, prefs.jpeg_quality, &err)) {
        busy(v, FALSE);
        dialog_error(v->win, _("Could not save the image"), err ? err->message : NULL);
        if (err)
            g_error_free(err);
        return FALSE;
    }
    busy(v, FALSE);
    preload_forget(v->pre, path);
    if (v->saved_pix)
        g_object_unref(v->saved_pix);
    v->saved_pix = g_object_ref(v->pix);
    if (!v->path || !g_str_equal(v->path, path)) {
        g_free(v->path);
        v->path = g_strdup(path);
        set_dir(v, g_path_get_dirname(path));
    }
    if (!v->format || !g_str_equal(v->format, format)) {
        g_free(v->format);
        v->format = g_strdup(format);
    }
    v->file_size = g_stat(path, &st) == 0 ? (gint64)st.st_size : 0;
    dir_ensure(v);
    sidebar_sync(v);
    viewer_refresh(v);
    name = g_filename_display_basename(path);
    viewer_message(v, _("Saved: %s"), name);
    g_free(name);
    return TRUE;
}

static void
act_save_as(Viewer *v)
{
    GtkWidget  *d = gtk_file_chooser_dialog_new(_("Save Image As"), GTK_WINDOW(v->win),
        GTK_FILE_CHOOSER_ACTION_SAVE, GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
        GTK_STOCK_SAVE, GTK_RESPONSE_ACCEPT, NULL);
    GtkWidget  *hint;
    char       *name, *fn;
    const char *fmt;

    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(d), TRUE);
    if (v->dir || last_dir)
        gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(d), v->dir ? v->dir : last_dir);
    if (v->path) {
        name = g_filename_display_basename(v->path);
    } else {
        name = g_strdup("imagen.png");
    }
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(d), name);
    g_free(name);
    hint = gtk_label_new(_("The format comes from the extension: .jpg, .png, .bmp, .tif, .ico…"));
    gtk_file_chooser_set_extra_widget(GTK_FILE_CHOOSER(d), hint);

    while (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) {
        fn = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d));
        if (!fn)
            continue;
        fmt = format_for_filename(fn);
        if (!fmt && !strchr(strrchr(fn, '/') ? strrchr(fn, '/') : fn, '.')) {
            /* sin extensión: la del formato actual, o PNG */
            const char *f0 = (v->format && format_is_writable(v->format)) ? v->format : "png";
            char       *fn2 = g_strdup_printf("%s.%s", fn, format_default_ext(f0));
            g_free(fn);
            fn = fn2;
            fmt = format_for_filename(fn);
        }
        if (!fmt) {
            dialog_error(d, _("I can't save with that extension"),
                         _("Use .jpg, .png, .bmp, .tif or .ico."));
            g_free(fn);
            continue;
        }
        {
            char    *nd = g_path_get_dirname(fn);
            gboolean other = !v->dir || !g_str_equal(nd, v->dir);
            g_free(nd);
            if (other && g_hash_table_size(v->pending) && !ask_save_all(v, FALSE)) {
                g_free(fn);
                continue;
            }
        }
        {
            char *f = g_strdup(fmt);
            gboolean ok = save_to(v, fn, f);
            g_free(f);
            g_free(fn);
            if (ok)
                break;
        }
    }
    gtk_widget_destroy(d);
}

static void
act_save(Viewer *v)
{
    char *name, *t;
    if (!v->path || !v->format || !format_is_writable(v->format)) {
        if (v->path)
            viewer_message(v, _("%s cannot be written: choose another format"),
                           v->format ? v->format : _("That format"));
        act_save_as(v);
        return;
    }
    if (!is_modified(v)) {
        viewer_message(v, _("There are no changes to save"));
        return;
    }
    if (prefs.confirm_overwrite) {
        name = g_filename_display_basename(v->path);
        t = g_strdup_printf(_("Overwrite “%s”?"), name);
        if (!dialog_confirm(v->win, t, _("The original file is replaced by the modified image."),
                            GTK_STOCK_SAVE)) {
            g_free(t);
            g_free(name);
            return;
        }
        g_free(t);
        g_free(name);
    }
    save_to(v, v->path, v->format);
}

/* guarda una imagen pendiente sin abrirla; los errores se juntan en errors */
static gboolean
save_pending(Viewer *v, const char *path, Pending *p, GString *errors)
{
    GError *err = NULL;
    char   *name = g_filename_display_basename(path);

    if (!p->format || !format_is_writable(p->format)) {
        g_string_append_printf(errors, _("%s: that format cannot be written "
                                         "(open it and use Save As)\n"), name);
        g_free(name);
        return FALSE;
    }
    if (!image_save(p->pix, path, p->format, p->icc, prefs.jpeg_quality, &err)) {
        g_string_append_printf(errors, "%s: %s\n", name, err ? err->message : "");
        if (err)
            g_error_free(err);
        g_free(name);
        return FALSE;
    }
    preload_forget(v->pre, path);
    g_free(name);
    return TRUE;
}

/* guarda todas las modificadas: las pendientes y la actual */
static gboolean
save_all_modified(Viewer *v, gboolean include_current)
{
    GString *errors = g_string_new(NULL);
    GList   *keys, *l;
    guint    saved = 0;
    gboolean ok;

    busy(v, TRUE);
    keys = g_hash_table_get_keys(v->pending);
    for (l = keys; l; l = l->next) {
        char *k = g_strdup(l->data);
        if (save_pending(v, k, g_hash_table_lookup(v->pending, k), errors)) {
            g_hash_table_remove(v->pending, k);
            saved++;
        }
        g_free(k);
    }
    g_list_free(keys);
    busy(v, FALSE);
    if (include_current && v->path && is_modified(v)) {
        if (v->format && format_is_writable(v->format)) {
            if (save_to(v, v->path, v->format))
                saved++;
            else
                g_string_append_printf(errors, "%s\n", v->path);
        } else {
            char *name = g_filename_display_basename(v->path);
            g_string_append_printf(errors, _("%s: that format cannot be written "
                                             "(open it and use Save As)\n"), name);
            g_free(name);
        }
    }
    dir_ensure(v);
    sidebar_fill(v);
    viewer_refresh(v);
    ok = errors->len == 0;
    if (!ok)
        dialog_error(v->win, _("Some images could not be saved"), errors->str);
    else if (saved)
        viewer_message(v, ngettext("%u image saved", "%u images saved", saved), saved);
    g_string_free(errors, TRUE);
    return ok;
}

static guint
count_modified(Viewer *v, gboolean include_current)
{
    return g_hash_table_size(v->pending) +
           (include_current && v->path && is_modified(v) ? 1 : 0);
}

static void
act_save_all(Viewer *v)
{
    guint n = count_modified(v, TRUE);
    if (!n) {
        viewer_message(v, _("There are no changes to save"));
        return;
    }
    if (prefs.confirm_overwrite) {
        char *t = g_strdup_printf(ngettext("Overwrite %u modified image?",
                                           "Overwrite %u modified images?", n), n);
        gboolean go = dialog_confirm(v->win, t,
                                     _("The original files are replaced by the modified images."),
                                     GTK_STOCK_SAVE);
        g_free(t);
        if (!go)
            return;
    }
    save_all_modified(v, TRUE);
}

/* el botón de guardar de una fila de la barra lateral */
void
viewer_save_entry(Viewer *v, const char *name)
{
    char    *path, *dn, *t;
    Pending *p;
    GString *errors;

    if (!v->dir)
        return;
    path = g_build_filename(v->dir, name, NULL);
    if (v->path && g_str_equal(path, v->path)) {
        g_free(path);
        act_save(v);
        return;
    }
    p = g_hash_table_lookup(v->pending, path);
    if (!p) {
        g_free(path);
        return;
    }
    dn = g_filename_display_basename(path);
    if (prefs.confirm_overwrite) {
        t = g_strdup_printf(_("Overwrite “%s”?"), dn);
        if (!dialog_confirm(v->win, t, _("The original file is replaced by the modified image."),
                            GTK_STOCK_SAVE)) {
            g_free(t);
            g_free(dn);
            g_free(path);
            return;
        }
        g_free(t);
    }
    errors = g_string_new(NULL);
    if (save_pending(v, path, p, errors)) {
        g_hash_table_remove(v->pending, path);
        dir_ensure(v);
        sidebar_fill(v);
        viewer_refresh(v);
        viewer_message(v, _("Saved: %s"), dn);
    } else {
        dialog_error(v->win, _("Could not save the image"), errors->str);
    }
    g_string_free(errors, TRUE);
    g_free(dn);
    g_free(path);
}

/* Pregunta qué hacer con todas las modificadas (al cerrar o al cambiar de
 * carpeta). 1 seguir, 0 cancelar */
static int
ask_save_all(Viewer *v, gboolean include_current)
{
    GtkWidget *d;
    GString   *names = g_string_new(NULL);
    GList     *keys, *l;
    guint      n, shown = 0;
    int        r;

    if (include_current && !v->path && !dialog_ask_save(v)) {   /* algo pegado */
        g_string_free(names, TRUE);
        return 0;
    }
    n = count_modified(v, include_current);
    if (!n) {
        g_string_free(names, TRUE);
        return 1;
    }
    if (include_current && v->path && is_modified(v)) {
        char *b = g_filename_display_basename(v->path);
        g_string_append_printf(names, "• %s\n", b);
        g_free(b);
        shown++;
    }
    keys = g_hash_table_get_keys(v->pending);
    for (l = keys; l && shown < 10; l = l->next, shown++) {
        char *b = g_filename_display_basename(l->data);
        g_string_append_printf(names, "• %s\n", b);
        g_free(b);
    }
    g_list_free(keys);
    if (n > shown)
        g_string_append_printf(names, ngettext("…and %u more\n", "…and %u more\n", n - shown),
                               n - shown);
    g_string_append(names, "\n");
    g_string_append(names, _("If you don't save them, the changes will be lost."));

    gtk_window_present(GTK_WINDOW(v->win));
    d = gtk_message_dialog_new(GTK_WINDOW(v->win), GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING,
                               GTK_BUTTONS_NONE,
                               ngettext("Save the changes to %u image?",
                                        "Save the changes to %u images?", n), n);
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s", names->str);
    gtk_dialog_add_buttons(GTK_DIALOG(d), _("_Discard All"), GTK_RESPONSE_REJECT,
                           GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
                           _("Save A_ll"), GTK_RESPONSE_ACCEPT, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_ACCEPT);
    r = gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    g_string_free(names, TRUE);
    if (r == GTK_RESPONSE_REJECT) {
        g_hash_table_remove_all(v->pending);
        sidebar_fill(v);
        viewer_refresh(v);
        return 1;
    }
    if (r == GTK_RESPONSE_ACCEPT)
        return save_all_modified(v, include_current) ? 1 : 0;
    return 0;
}

/* Antes de pasar a otra imagen de la misma carpeta: con la barra lateral a
 * la vista, los cambios quedan pendientes en la lista; si no, se pregunta */
static int
viewer_leave(Viewer *v)
{
    if (v->path && v->pix && is_modified(v) && side_visible(v)) {
        stash_current(v);
        return 1;
    }
    return dialog_ask_save(v);
}

/* Antes de abrir path, que puede estar en otra carpeta */
static int
viewer_leave_to(Viewer *v, const char *path)
{
    char    *d = path ? g_path_get_dirname(path) : NULL;
    gboolean same = d && v->dir && g_str_equal(d, v->dir);
    g_free(d);
    if (same)
        return viewer_leave(v);
    if (g_hash_table_size(v->pending))
        return ask_save_all(v, TRUE);
    return dialog_ask_save(v);
}

/* Antes de cerrar la ventana */
static int
viewer_close_ok(Viewer *v)
{
    if (g_hash_table_size(v->pending))
        return ask_save_all(v, TRUE);
    return dialog_ask_save(v);
}

static void
act_reload(Viewer *v)
{
    char *p;
    if (is_modified(v) &&
        !dialog_confirm(v->win, _("Discard the changes and reload?"),
                        _("The image is read again from disk."), GTK_STOCK_REVERT_TO_SAVED))
        return;
    p = g_strdup(v->path);
    preload_forget(v->pre, p);
    open_file(v, p, FALSE);
    g_free(p);
}

static void
act_trash(Viewer *v)
{
    GFile   *f;
    GError  *err = NULL;
    char    *name = g_filename_display_basename(v->path), *t, *p;
    gboolean found;
    int      pos;

    t = g_strdup_printf(_("Move “%s” to the trash?"), name);
    if (!dialog_confirm(v->win, t, _("It can be restored from the desktop trash."),
                        GTK_STOCK_DELETE)) {
        g_free(t);
        g_free(name);
        return;
    }
    g_free(t);
    f = g_file_new_for_path(v->path);
    if (!g_file_trash(f, NULL, &err)) {
        dialog_error(v->win, _("Could not move it to the trash"), err->message);
        g_error_free(err);
        g_object_unref(f);
        g_free(name);
        return;
    }
    g_object_unref(f);
    preload_forget(v->pre, v->path);
    dir_ensure(v);
    pos = position_of(v, &found);
    if (v->nfiles == 0) {
        clear_image(v);
        sidebar_sync(v);
        canvas_layout(v);
        gtk_widget_queue_draw(v->area);
        viewer_update_selection(v);
    } else {
        int i, n = v->nfiles;
        for (i = 0; i < n; i++) {
            p = g_build_filename(v->dir, v->files[(MIN(pos, n - 1) + i) % n].name, NULL);
            /* la imagen borrada ya no cuenta como modificada */
            if (v->saved_pix)
                g_object_unref(v->saved_pix);
            v->saved_pix = g_object_ref(v->pix);
            if (open_file(v, p, TRUE)) {
                g_free(p);
                break;
            }
            g_free(p);
        }
    }
    viewer_message(v, _("%s was moved to the trash"), name);
    g_free(name);
}

static void act_info(Viewer *v) { dialog_info(v); }

static void
act_close(Viewer *v)
{
    if (viewer_close_ok(v))
        gtk_widget_destroy(v->win);
}

static void
act_quit(Viewer *v)
{
    GList *l, *copy = g_list_copy(viewers);
    for (l = copy; l; l = l->next) {
        Viewer *w = l->data;
        if (is_modified(w) || g_hash_table_size(w->pending)) {
            gtk_window_present(GTK_WINDOW(w->win));
            if (!viewer_close_ok(w)) {
                g_list_free(copy);
                return;
            }
        }
    }
    for (l = copy; l; l = l->next)
        gtk_widget_destroy(((Viewer *)l->data)->win);
    g_list_free(copy);
}

/* ---------- editar ---------- */

static void
act_undo(Viewer *v)
{
    GSList *l = v->undo;
    v->redo = g_slist_prepend(v->redo, v->pix);
    v->pix = l->data;
    v->undo = g_slist_delete_link(v->undo, l);
    v->has_sel = FALSE;
    canvas_drop_cache(v);
    canvas_layout(v);
    viewer_update_selection(v);
    viewer_message(v, _("Undone"));
}

static void
act_redo(Viewer *v)
{
    GSList *l = v->redo;
    v->undo = g_slist_prepend(v->undo, v->pix);
    v->pix = l->data;
    v->redo = g_slist_delete_link(v->redo, l);
    v->has_sel = FALSE;
    canvas_drop_cache(v);
    canvas_layout(v);
    viewer_update_selection(v);
    viewer_message(v, _("Redone"));
}

static void
act_copy(Viewer *v)
{
    GdkPixbuf *p = v->has_sel ? op_crop(v->pix, v->sx, v->sy, v->sw, v->sh)
                              : g_object_ref(v->pix);
    gtk_clipboard_set_image(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD), p);
    clipboard_used = TRUE;
    viewer_message(v, v->has_sel ? _("Selection %d × %d copied to the clipboard")
                                 : _("Image %d × %d copied to the clipboard"),
                   gdk_pixbuf_get_width(p), gdk_pixbuf_get_height(p));
    g_object_unref(p);
}

static void
act_paste(Viewer *v)
{
    GdkPixbuf *p = gtk_clipboard_wait_for_image(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD));
    Viewer    *t = v;

    if (!p) {
        viewer_message(v, _("The clipboard has no image"));
        return;
    }
    if (v->pix || g_hash_table_size(v->pending))   /* no perder la carpeta */
        t = viewer_new();
    viewer_set_image(t, p, _("Pasted from the clipboard: Ctrl+S to save it"));
    if (t != v)
        viewer_show(t);
    g_object_unref(p);
}

static void act_select_all(Viewer *v) { canvas_select_all(v); }

static void
act_deselect(Viewer *v)
{
    v->has_sel = FALSE;
    gtk_widget_queue_draw(v->area);
    viewer_update_selection(v);
}

static void
sync_ratio(Viewer *v)
{
    v->syncing = TRUE;
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(v->ratio_check), prefs.ratio_on);
    gtk_combo_box_set_active(GTK_COMBO_BOX(v->ratio_combo), prefs.ratio_idx);
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(v->mi_ratio), prefs.ratio_on);
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(v->mi_side), prefs.side_shown);
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(v->mi_thumbs), prefs.thumbs);
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(v->mi_sort[0]), prefs.sort == SORT_NAME);
    v->side_syncing = TRUE;
    gtk_combo_box_set_active(GTK_COMBO_BOX(v->side_sort), prefs.sort == SORT_NAME);
    v->side_syncing = FALSE;
    v->syncing = FALSE;
}

static void
ratio_changed(Viewer *v)
{
    GList *l;
    for (l = viewers; l; l = l->next)
        sync_ratio(l->data);
    canvas_fit_selection_to_ratio(v);
    prefs_save();
    if (prefs.ratio_on)
        viewer_message(v, _("Fixed aspect ratio: %s"), _(lynx_ratios[prefs.ratio_idx].label));
    else
        viewer_message(v, _("Free selection"));
}

static void
act_ratio(Viewer *v)
{
    prefs.ratio_on = !prefs.ratio_on;
    ratio_changed(v);
}

static void
act_ratio_next(Viewer *v)
{
    if (prefs.ratio_on)
        prefs.ratio_idx = (prefs.ratio_idx + 1) % lynx_n_ratios;
    prefs.ratio_on = TRUE;
    ratio_changed(v);
}

static void
on_ratio_check(GtkToggleButton *b, Viewer *v)
{
    if (v->syncing)
        return;
    prefs.ratio_on = gtk_toggle_button_get_active(b);
    ratio_changed(v);
}

static void
on_ratio_menu(GtkCheckMenuItem *mi, Viewer *v)
{
    if (v->syncing)
        return;
    prefs.ratio_on = gtk_check_menu_item_get_active(mi);
    ratio_changed(v);
}

static void
on_ratio_combo(GtkComboBox *c, Viewer *v)
{
    if (v->syncing || gtk_combo_box_get_active(c) < 0)
        return;
    prefs.ratio_idx = gtk_combo_box_get_active(c);
    prefs.ratio_on = TRUE;    /* elegir una proporción ya la activa */
    ratio_changed(v);
}

static void
act_crop(Viewer *v)
{
    int  w = v->sw, h = v->sh;
    char msg[96];
    g_snprintf(msg, sizeof msg, _("Cropped to %d × %d  ·  Ctrl+S saves over the original"), w, h);
    apply(v, op_crop(v->pix, v->sx, v->sy, v->sw, v->sh), TRUE, msg);
    v->zmode = ZM_AUTO;
    canvas_layout(v);
    viewer_refresh(v);
}

static void act_prefs(Viewer *v) { dialog_prefs(v); }

/* ---------- imagen ---------- */

static void act_rot_l(Viewer *v)  { apply(v, op_rotate(v->pix, FALSE), TRUE, NULL); }
static void act_rot_r(Viewer *v)  { apply(v, op_rotate(v->pix, TRUE), TRUE, NULL); }
static void act_flip_h(Viewer *v) { apply(v, op_flip(v->pix, TRUE), FALSE, NULL); }
static void act_flip_v(Viewer *v) { apply(v, op_flip(v->pix, FALSE), FALSE, NULL); }

static void
act_resize(Viewer *v)
{
    int           w, h;
    GdkInterpType interp;
    char          msg[64];
    if (!dialog_resize(v, &w, &h, &interp))
        return;
    busy(v, TRUE);
    g_snprintf(msg, sizeof msg, _("New size: %d × %d"), w, h);
    apply(v, op_resize(v->pix, w, h, interp), TRUE, msg);
    busy(v, FALSE);
}

static void
heavy(Viewer *v, GdkPixbuf *(*fn)(GdkPixbuf *), const char *msg)
{
    busy(v, TRUE);
    apply(v, fn(v->pix), FALSE, msg);
    busy(v, FALSE);
}

static void act_wb_auto(Viewer *v) { heavy(v, op_auto_white_balance, _("Auto white balance")); }

static void
wb_from_rect(Viewer *v, int x, int y, int w, int h)
{
    double r, g, b;
    char   msg[96];
    op_mean_rgb(v->pix, x, y, w, h, &r, &g, &b);
    g_snprintf(msg, sizeof msg, _("White balance from RGB %.0f, %.0f, %.0f"), r, g, b);
    busy(v, TRUE);
    apply(v, op_white_balance(v->pix, r, g, b), FALSE, msg);
    busy(v, FALSE);
}

/* con selección usa su promedio; si no, espera un clic en algo neutro */
static void
act_wb_pick(Viewer *v)
{
    if (v->has_sel) {
        wb_from_rect(v, v->sx, v->sy, v->sw, v->sh);
        return;
    }
    v->pick_wb = TRUE;
    viewer_message(v, _("Click on something that should be white or gray  (Esc cancels)"));
}

void
viewer_wb_at(Viewer *v, int x, int y)
{
    v->pick_wb = FALSE;
    gdk_window_set_cursor(gtk_widget_get_window(v->area), NULL);
    wb_from_rect(v, x - 3, y - 3, 7, 7);      /* promedio de 7×7: no toma un píxel con ruido */
}

static GdkPixbuf *fx_unsharp(GdkPixbuf *p, const double *a) { return op_unsharp(p, a[0] / 100, a[1], (int)a[2]); }
static GdkPixbuf *fx_blur(GdkPixbuf *p, const double *a)    { return op_blur(p, a[0]); }
static GdkPixbuf *fx_adjust(GdkPixbuf *p, const double *a)
{
    return op_adjust(p, (int)a[0], (int)a[1], a[2], (int)a[3]);
}

static double sharpen_vals[3] = { 60, 1.0, 2 };   /* cantidad %, radio, umbral */
static double blur_vals[1]    = { 1.5 };
static double adjust_vals[4]  = { 0, 0, 1.0, 0 };
static double bc_vals[2], gamma_vals[1], sat_vals[1], levels_vals[3];

static GdkPixbuf *fx_bc(GdkPixbuf *p, const double *a)  { return op_adjust(p, (int)a[0], (int)a[1], 1.0, 0); }
static GdkPixbuf *fx_gamma(GdkPixbuf *p, const double *a) { return op_adjust(p, 0, 0, a[0], 0); }
static GdkPixbuf *fx_sat(GdkPixbuf *p, const double *a)   { return op_adjust(p, 0, 0, 1.0, (int)a[0]); }
static GdkPixbuf *fx_levels(GdkPixbuf *p, const double *a)
{
    return op_levels(p, (int)a[0], (int)a[1], a[2]);
}

/* un diálogo de un ajuste con vista previa de toda la imagen */
static void
run_adjust(Viewer *v, const char *title, const char *hint, const FxParam *ps, int np,
           double *vals, FxFn fn, const char *done)
{
    if (!dialog_effect(v, title, hint, ps, np, vals, fn, FALSE))
        return;
    busy(v, TRUE);
    apply(v, fn(v->pix, vals), FALSE, done);
    busy(v, FALSE);
}

static void
act_bc(Viewer *v)
{
    static const FxParam ps[] = {
        { N_("_Brightness:"), -100, 100, 1, 0 },
        { N_("_Contrast:"), -100, 100, 1, 0 },
    };
    bc_vals[0] = bc_vals[1] = 0;
    run_adjust(v, _("Brightness and Contrast"), NULL, ps, 2, bc_vals, fx_bc,
               _("Brightness and contrast applied"));
}

static void
act_gamma(Viewer *v)
{
    static const FxParam ps[] = { { N_("_Gamma:"), 0.1, 5, 0.01, 2 } };
    gamma_vals[0] = 1.0;
    run_adjust(v, _("Gamma"), _("Above 1 lightens the midtones, below 1 darkens them."),
               ps, 1, gamma_vals, fx_gamma, _("Gamma applied"));
}

static void
act_saturation(Viewer *v)
{
    static const FxParam ps[] = { { N_("_Saturation:"), -100, 100, 1, 0 } };
    sat_vals[0] = 0;
    run_adjust(v, _("Saturation"), _("-100 leaves the image in gray."), ps, 1, sat_vals,
               fx_sat, _("Saturation applied"));
}

static void
act_levels(Viewer *v)
{
    static const FxParam ps[] = {
        { N_("_Black point:"), 0, 254, 1, 0 },
        { N_("_White point:"), 1, 255, 1, 0 },
        { N_("_Gamma:"), 0.1, 5, 0.01, 2 },
    };
    int lo, hi;
    op_auto_level_limits(v->pix, &lo, &hi);     /* arranca con lo automático */
    levels_vals[0] = lo;
    levels_vals[1] = hi;
    levels_vals[2] = 1.0;
    run_adjust(v, _("Levels"),
               _("Stretches the tones: the black point becomes black and the white point "
                 "white. It starts with the automatic values."),
               ps, 3, levels_vals, fx_levels, _("Levels applied"));
}

static void
act_sharpen(Viewer *v)
{
    busy(v, TRUE);
    /* enfoque suave y típico, para mejorar un poco; se puede repetir */
    apply(v, op_unsharp(v->pix, 0.5, 0.8, 2), FALSE, _("Sharpened  (Ctrl+Alt+S to adjust)"));
    busy(v, FALSE);
}

static void
act_sharpen_dlg(Viewer *v)
{
    static const FxParam ps[] = {
        { N_("_Amount (%):"), 0, 500, 5, 0 },
        { N_("_Radius (px):"), 0.3, 10, 0.1, 1 },
        { N_("_Threshold:"), 0, 50, 1, 0 },
    };
    if (!dialog_effect(v, _("Sharpen"), _("Unsharp mask. The preview is a crop at 100 %."),
                       ps, 3, sharpen_vals, fx_unsharp, TRUE))
        return;
    busy(v, TRUE);
    apply(v, fx_unsharp(v->pix, sharpen_vals), FALSE, _("Sharpened"));
    busy(v, FALSE);
}

static void
act_blur(Viewer *v)
{
    busy(v, TRUE);
    apply(v, op_blur(v->pix, 1.0), FALSE, _("Blurred  (Ctrl+Alt+B to adjust)"));
    busy(v, FALSE);
}

static void
act_blur_dlg(Viewer *v)
{
    static const FxParam ps[] = { { N_("_Radius (px):"), 0.3, 30, 0.1, 1 } };
    if (!dialog_effect(v, _("Blur"), _("Gaussian blur. The preview is a crop at 100 %."),
                       ps, 1, blur_vals, fx_blur, TRUE))
        return;
    busy(v, TRUE);
    apply(v, fx_blur(v->pix, blur_vals), FALSE, _("Blurred"));
    busy(v, FALSE);
}

static void
act_adjust(Viewer *v)
{
    static const FxParam ps[] = {
        { N_("_Brightness:"), -100, 100, 1, 0 },
        { N_("_Contrast:"), -100, 100, 1, 0 },
        { N_("_Gamma:"), 0.1, 5, 0.01, 2 },
        { N_("_Saturation:"), -100, 100, 1, 0 },
    };
    adjust_vals[0] = adjust_vals[1] = adjust_vals[3] = 0;   /* siempre arranca neutro */
    adjust_vals[2] = 1.0;
    if (!dialog_effect(v, _("Brightness, Contrast, Gamma and Saturation"), NULL,
                       ps, 4, adjust_vals, fx_adjust, FALSE))
        return;
    busy(v, TRUE);
    apply(v, fx_adjust(v->pix, adjust_vals), FALSE, _("Color adjustments applied"));
    busy(v, FALSE);
}

static void act_autocolor(Viewer *v)  { heavy(v, op_auto_color, _("Auto color correction")); }
static void act_autolevels(Viewer *v) { heavy(v, op_auto_levels, _("Auto levels")); }
static void act_gray(Viewer *v)       { heavy(v, op_grayscale, _("Grayscale")); }
static void act_negative(Viewer *v)   { heavy(v, op_negative, _("Negative")); }

/* ---------- ver ---------- */

static void act_zoom_in(Viewer *v)  { canvas_set_zoom(v, canvas_step_zoom(v->zoom, 1), -1, -1); }
static void act_zoom_out(Viewer *v) { canvas_set_zoom(v, canvas_step_zoom(v->zoom, -1), -1, -1); }
static void act_zoom_100(Viewer *v) { canvas_set_zoom(v, 1.0, -1, -1); }

static void
act_zoom_fit(Viewer *v)
{
    v->zmode = ZM_FIT;
    canvas_layout(v);
    viewer_refresh(v);
}

void
viewer_zoom_fit(Viewer *v)
{
    act_zoom_fit(v);
}

void
viewer_toggle_fullscreen(Viewer *v)
{
    v->fullscreen = !v->fullscreen;
    if (v->fullscreen) {
        gtk_widget_hide(v->menubar);
        gtk_widget_hide(v->toolbar);
        gtk_widget_hide(v->statusbar);
        if (prefs.side_shown) {
            prefs.side_width = gtk_paned_get_position(GTK_PANED(v->paned));
            gtk_widget_hide(v->side);
        }
        gtk_window_fullscreen(GTK_WINDOW(v->win));
    } else {
        gtk_window_unfullscreen(GTK_WINDOW(v->win));
        gtk_widget_show(v->menubar);
        gtk_widget_show(v->toolbar);
        gtk_widget_show(v->statusbar);
        if (prefs.side_shown) {
            gtk_widget_show(v->side);
            gtk_paned_set_position(GTK_PANED(v->paned), prefs.side_width);
            sidebar_fill(v);
        }
    }
    canvas_layout(v);
}

static void act_fullscreen(Viewer *v) { viewer_toggle_fullscreen(v); }

static gboolean
on_window_state(GtkWidget *w, GdkEventWindowState *ev, Viewer *v)
{
    gboolean fs = (ev->new_window_state & GDK_WINDOW_STATE_FULLSCREEN) != 0;
    if ((ev->changed_mask & GDK_WINDOW_STATE_FULLSCREEN) && fs != v->fullscreen)
        viewer_toggle_fullscreen(v);   /* el gestor de ventanas lo cambió */
    return FALSE;
}

static void
act_sidebar(Viewer *v)
{
    prefs.side_shown = !prefs.side_shown;
    if (!v->fullscreen)
        sidebar_show(v, prefs.side_shown);
    sync_ratio(v);
    prefs_save();
}

static void
act_thumbs(Viewer *v)
{
    GList *l;
    prefs.thumbs = !prefs.thumbs;
    prefs_save();
    for (l = viewers; l; l = l->next) {
        sync_ratio(l->data);
        sidebar_toggle_thumbs(l->data);
    }
    if (!prefs.side_shown)
        viewer_message(v, "%s", prefs.thumbs ? _("Thumbnails on: they show in the sidebar (F9)")
                                             : _("Thumbnails off"));
    else
        viewer_message(v, "%s", prefs.thumbs ? _("Thumbnails on") : _("Thumbnails off"));
}

static void
act_sort(Viewer *v)
{
    viewer_set_sort(v, prefs.sort == SORT_NAME ? SORT_DATE : SORT_NAME);
    sync_ratio(v);
}

gboolean
viewer_open_entry(Viewer *v, const char *name)
{
    char    *p;
    gboolean ok;
    if (!v->dir || !viewer_leave(v)) {
        sidebar_sync(v);          /* vuelve a marcar la imagen actual */
        return FALSE;
    }
    p = g_build_filename(v->dir, name, NULL);
    ok = open_file(v, p, FALSE);
    g_free(p);
    if (!ok)
        sidebar_sync(v);
    return ok;
}

/* ---------- ayuda ---------- */

GArray *
viewer_shortcut_rows(void)
{
    static const char *extra[][2] = {
        { N_("Scroll the zoomed image sideways / previous and next"), "←  →" },
        { N_("Scroll the zoomed image"), N_("Ctrl+arrows") },
        { N_("Move the selection 1 pixel at a time"), N_("Shift+arrows") },
        { N_("Move the selection 10 pixels at a time"), N_("Ctrl+Shift+arrows") },
        { N_("Deselect · leave fullscreen · close"), "Esc" },
        { N_("Select a rectangle"), N_("Drag with the left button") },
        { N_("Move or stretch the selection"), N_("Drag inside, or from the handles and edges") },
        { N_("Scroll the image"), N_("Drag with the middle or right button") },
        { N_("Zoom in or out where the pointer is"), N_("Mouse wheel") },
        { N_("Scroll horizontally"), N_("Shift+wheel") },
        { N_("Fit to the window"), N_("Double click") },
        { N_("Menu with the most used actions"), N_("Right click") },
    };
    GArray *rows = g_array_new(FALSE, FALSE, sizeof(ShortcutRow));
    int     i;

    for (i = 0; i < N_ACTIONS; i++) {
        ShortcutRow r = { _(actions[i].label), keys_text(&actions[i]) };
        g_array_append_val(rows, r);
    }
    for (i = 0; i < (int)G_N_ELEMENTS(extra); i++) {
        ShortcutRow r = { _(extra[i][0]), g_strdup(_(extra[i][1])) };
        g_array_append_val(rows, r);
    }
    return rows;
}

static void
act_shortcuts(Viewer *v)
{
    GArray *rows = viewer_shortcut_rows();
    guint   i;
    dialog_shortcuts(v, rows);
    for (i = 0; i < rows->len; i++)
        g_free(g_array_index(rows, ShortcutRow, i).keys);
    g_array_free(rows, TRUE);
}

static void act_about(Viewer *v) { dialog_about(v); }

/* ---------- teclado ---------- */

static gboolean
key_match(guint kv, GdkModifierType st, guint key, GdkModifierType mods)
{
    gunichar uc;
    if (!key)
        return FALSE;
    if (gdk_keyval_to_lower(kv) == key && st == mods)
        return TRUE;
    /* símbolos que según el teclado llevan Mayús (+, *, =): se ignora Mayús */
    uc = gdk_keyval_to_unicode(key);
    if (kv == key && uc && !g_unichar_isalpha(uc) && !(mods & GDK_SHIFT_MASK) &&
        (st & ~GDK_SHIFT_MASK) == mods)
        return TRUE;
    return FALSE;
}

static gboolean
on_key(GtkWidget *w, GdkEventKey *ev, Viewer *v)
{
    GdkModifierType st = ev->state & (GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_MOD1_MASK);
    guint           kv = ev->keyval;
    int             i, dx = 0, dy = 0;

    if (kv == GDK_KEY_Escape && st == 0) {
        if (v->pick_wb) {
            v->pick_wb = FALSE;
            gdk_window_set_cursor(gtk_widget_get_window(v->area), NULL);
            viewer_message(v, "%s", _("White balance cancelled"));
        } else if (v->drag != DRAG_NONE) {
            v->sx = v->m_sx;
            v->sy = v->m_sy;
            v->sw = v->m_sw;
            v->sh = v->m_sh;
            if (v->drag == DRAG_NEW)
                v->has_sel = FALSE;
            v->drag = DRAG_NONE;
            gtk_widget_queue_draw(v->area);
            viewer_update_selection(v);
        } else if (v->has_sel) {
            act_deselect(v);
        } else if (v->fullscreen) {
            viewer_toggle_fullscreen(v);
        } else {
            act_close(v);
        }
        return TRUE;
    }

    switch (kv) {
    case GDK_KEY_Left:  case GDK_KEY_KP_Left:  dx = -1; break;
    case GDK_KEY_Right: case GDK_KEY_KP_Right: dx = 1;  break;
    case GDK_KEY_Up:    case GDK_KEY_KP_Up:    dy = -1; break;
    case GDK_KEY_Down:  case GDK_KEY_KP_Down:  dy = 1;  break;
    }
    if (dx || dy) {
        if (st & GDK_MOD1_MASK)
            return FALSE;
        if (v->has_sel && (st & GDK_SHIFT_MASK)) {
            int step = (st & GDK_CONTROL_MASK) ? 10 : 1;
            canvas_nudge_selection(v, dx * step, dy * step);
            return TRUE;
        }
        if (dy && st == 0) {
            /* arriba y abajo recorren la carpeta (y la lista lateral) */
            run_action(v, action_index(dy > 0 ? "next" : "prev"));
        } else if (st & GDK_CONTROL_MASK) {
            /* Ctrl+flechas: mover la imagen ampliada */
            if (dx && canvas_overflows(v, TRUE))
                canvas_scroll_by(v, dx * 60, 0);
            else if (dy && canvas_overflows(v, FALSE))
                canvas_scroll_by(v, 0, dy * 60);
        } else if (dx && canvas_overflows(v, TRUE)) {
            canvas_scroll_by(v, dx * 60, 0);
        } else if (dx && st == 0) {
            run_action(v, action_index(dx > 0 ? "next" : "prev"));
        }
        return TRUE;
    }

    for (i = 0; i < N_ACTIONS; i++) {
        const Action *a = &actions[i];
        if (key_match(kv, st, a->k1, a->m1) || key_match(kv, st, a->k2, a->m2) ||
            key_match(kv, st, a->k3, a->m3)) {
            run_action(v, i);
            return TRUE;
        }
    }
    return FALSE;
}

/* ---------- construcción de la ventana ---------- */

static void
on_item(GtkWidget *w, Viewer *v)
{
    run_action(v, GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "lynx-action")));
}

static void
register_widget(Viewer *v, int i, GtkWidget *w)
{
    v->act_widgets[i] = g_slist_prepend(v->act_widgets[i], w);
}

static gboolean
check_state(Viewer *v, const char *id)
{
    if (g_str_equal(id, "sidebar"))
        return prefs.side_shown;
    if (g_str_equal(id, "thumbs"))
        return prefs.thumbs;
    return prefs.sort == SORT_NAME;
}

static void
on_check_item(GtkCheckMenuItem *mi, Viewer *v)
{
    int i = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(mi), "lynx-action"));
    if (v->syncing)
        return;
    if (gtk_check_menu_item_get_active(mi) != check_state(v, actions[i].id))
        run_action(v, i);
}

static GtkAccelGroup *
display_accels(void)
{
    static GtkAccelGroup *g;
    if (!g)
        g = gtk_accel_group_new();
    return g;
}

static void
fill_menu(Viewer *v, GtkWidget *menu, const char **ids, gboolean popup)
{
    int k;
    for (k = 0; ids[k]; k++) {
        const Action *a;
        GtkWidget    *item;
        int           i;

        if (g_str_equal(ids[k], "-")) {
            gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
            continue;
        }
        i = action_index(ids[k]);
        a = &actions[i];
        if (g_str_equal(a->id, "toolbar_compact") && !popup) {
            /* la maneja tbstyle.c, igual en toda la familia */
            item = gtk_check_menu_item_new_with_mnemonic(_(a->label));
            tbstyle_watch(item);
        } else if (g_str_equal(a->id, "ratio") && !popup) {
            item = gtk_check_menu_item_new_with_mnemonic(_(a->label));
            v->mi_ratio = item;
            g_signal_connect(item, "toggled", G_CALLBACK(on_ratio_menu), v);
        } else if (!popup && (g_str_equal(a->id, "sidebar") || g_str_equal(a->id, "thumbs") ||
                              g_str_equal(a->id, "sort_name"))) {
            item = gtk_check_menu_item_new_with_mnemonic(_(a->label));
            if (g_str_equal(a->id, "sidebar"))
                v->mi_side = item;
            else if (g_str_equal(a->id, "thumbs"))
                v->mi_thumbs = item;
            else
                v->mi_sort[0] = item;
            g_object_set_data(G_OBJECT(item), "lynx-action", GINT_TO_POINTER(i));
            g_signal_connect(item, "toggled", G_CALLBACK(on_check_item), v);
        } else {
            item = gtk_image_menu_item_new_with_mnemonic(_(a->label));
            if (a->stock)
                gtk_image_menu_item_set_image(GTK_IMAGE_MENU_ITEM(item),
                    gtk_image_new_from_stock(a->stock, GTK_ICON_SIZE_MENU));
            g_object_set_data(G_OBJECT(item), "lynx-action", GINT_TO_POINTER(i));
            g_signal_connect(item, "activate", G_CALLBACK(on_item), v);
        }
        /* el atajo solo se muestra: este grupo no va enganchado a la
         * ventana. Las teclas las atiende on_key, así funcionan también
         * en pantalla completa con el menú oculto */
        if (a->k1)
            gtk_widget_add_accelerator(item, "activate", display_accels(), a->k1, a->m1,
                                       GTK_ACCEL_VISIBLE);
        register_widget(v, i, item);
        gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    }
}

static GtkWidget *
build_menubar(Viewer *v)
{
    static const struct { const char *title; const char **ids; } menus[] = {
        { N_("_File"), menu_file }, { N_("_Edit"), menu_edit }, { N_("_Image"), menu_image },
        { N_("A_djust"), menu_adjust }, { N_("_View"), menu_view }, { N_("_Help"), menu_help },
    };
    GtkWidget *bar = gtk_menu_bar_new();
    guint      k;

    for (k = 0; k < G_N_ELEMENTS(menus); k++) {
        GtkWidget *m = gtk_menu_new(), *top;
        fill_menu(v, m, menus[k].ids, FALSE);
        top = gtk_menu_item_new_with_mnemonic(_(menus[k].title));
        gtk_menu_item_set_submenu(GTK_MENU_ITEM(top), m);
        gtk_menu_shell_append(GTK_MENU_SHELL(bar), top);
    }
    v->popup = gtk_menu_new();
    fill_menu(v, v->popup, menu_popup, TRUE);
    gtk_widget_show_all(v->popup);
    return bar;
}

void
viewer_popup(Viewer *v, GdkEventButton *ev)
{
    update_actions(v);
    gtk_menu_popup(GTK_MENU(v->popup), NULL, NULL, NULL, NULL, ev->button, ev->time);
}

static GtkToolItem *
ratio_tool_item(Viewer *v)
{
    GtkToolItem *it = gtk_tool_item_new();
    GtkWidget   *box = gtk_hbox_new(FALSE, 2);
    int          i;

    v->ratio_check = gtk_check_button_new_with_label(_("Aspect ratio"));
    gtk_widget_set_tooltip_text(v->ratio_check,
        _("Force the aspect ratio of the selection (P). Shift+P goes to the next one"));
    v->ratio_combo = gtk_combo_box_new_text();
    for (i = 0; i < lynx_n_ratios; i++)
        gtk_combo_box_append_text(GTK_COMBO_BOX(v->ratio_combo), _(lynx_ratios[i].label));
    gtk_widget_set_tooltip_text(v->ratio_combo,
        _("Aspect ratio of the selection: the image's own, square, 4:3, 3:2, 16:9…"));
    /* que no se queden con el foco: las teclas siempre van al visor */
    gtk_widget_set_can_focus(v->ratio_check, FALSE);
    gtk_combo_box_set_focus_on_click(GTK_COMBO_BOX(v->ratio_combo), FALSE);
    gtk_widget_set_can_focus(v->ratio_combo, FALSE);
    g_signal_connect(v->ratio_check, "toggled", G_CALLBACK(on_ratio_check), v);
    g_signal_connect(v->ratio_combo, "changed", G_CALLBACK(on_ratio_combo), v);
    gtk_box_pack_start(GTK_BOX(box), v->ratio_check, FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(box), v->ratio_combo, FALSE, FALSE, 0);
    {
        GtkWidget *al = gtk_alignment_new(0.5, 0.5, 0, 0);
        gtk_container_add(GTK_CONTAINER(al), box);
        gtk_container_add(GTK_CONTAINER(it), al);
    }
    return it;
}

static GtkWidget *
build_toolbar(Viewer *v)
{
    GtkWidget *tb = gtk_toolbar_new();
    int        k;

    GtkToolItem *sep = NULL;      /* separador que espera un botón con nombre después */
    gboolean     named = FALSE;   /* ya hubo un botón con nombre */

    for (k = 0; toolbar_items[k]; k++) {
        GtkToolItem  *it;
        const Action *a;
        char         *lab, *keys, *tip;
        int           i;
        guint         n;

        if (g_str_equal(toolbar_items[k], "-")) {
            /* en la normal, un separador queda solo si hay botones con
             * nombre antes y después, y sin otro separador en el medio */
            it = gtk_separator_tool_item_new();
            if (named && !sep)
                sep = it;
            else
                tbstyle_compact_only(it);
            gtk_toolbar_insert(GTK_TOOLBAR(tb), it, -1);
            continue;
        }
        if (g_str_equal(toolbar_items[k], "RATIO")) {
            it = ratio_tool_item(v);
            tbstyle_compact_only(it);   /* en la normal, en Editar → Proporción */
            gtk_toolbar_insert(GTK_TOOLBAR(tb), it, -1);
            continue;
        }
        i = action_index(toolbar_items[k]);
        a = &actions[i];
        it = gtk_tool_button_new_from_stock(a->stock);
        lab = plain_label(_(a->label));
        keys = keys_text(a);
        tip = g_strdup_printf("%s  (%s)", lab, keys);
        gtk_tool_button_set_label(GTK_TOOL_BUTTON(it), lab);
        gtk_widget_set_tooltip_text(GTK_WIDGET(it), tip);
        for (n = 0; n < G_N_ELEMENTS(toolbar_named); n++)
            if (g_str_equal(toolbar_named[n].id, a->id))
                break;
        if (n < G_N_ELEMENTS(toolbar_named)) {
            gtk_tool_button_set_label(GTK_TOOL_BUTTON(it), _(toolbar_named[n].label));
            named = TRUE;
            sep = NULL;   /* el separador de antes queda */
        } else {
            tbstyle_compact_only(it);
        }
        gtk_widget_set_can_focus(gtk_bin_get_child(GTK_BIN(it)), FALSE);
        g_object_set_data(G_OBJECT(it), "lynx-action", GINT_TO_POINTER(i));
        g_signal_connect(it, "clicked", G_CALLBACK(on_item), v);
        register_widget(v, i, GTK_WIDGET(it));
        gtk_toolbar_insert(GTK_TOOLBAR(tb), it, -1);
        g_free(tip);
        g_free(keys);
        g_free(lab);
    }
    if (sep)   /* el último, sin nada con nombre después */
        tbstyle_compact_only(sep);
    tbstyle_add(tb);   /* normal o compacta (Ctrl+Alt+H) */
    return tb;
}

static void
act_toolbar_compact(Viewer *v)
{
    tbstyle_set(!tbstyle_compact());
}

static GtkWidget *
status_cell(GtkWidget *bar, GtkWidget **label, int chars, int pos)
{
    GtkWidget *f = gtk_frame_new(NULL);
    *label = gtk_label_new(NULL);
    gtk_misc_set_alignment(GTK_MISC(*label), 0, 0.5);
    gtk_misc_set_padding(GTK_MISC(*label), 4, 0);
    if (chars > 0)
        gtk_label_set_width_chars(GTK_LABEL(*label), chars);
    gtk_label_set_ellipsize(GTK_LABEL(*label), PANGO_ELLIPSIZE_MIDDLE);
    gtk_frame_set_shadow_type(GTK_FRAME(f), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(f), *label);
    gtk_box_pack_start(GTK_BOX(bar), f, FALSE, FALSE, 0);
    gtk_box_reorder_child(GTK_BOX(bar), f, pos);
    return f;
}

static GtkWidget *
build_statusbar(Viewer *v)
{
    GtkWidget *bar = gtk_statusbar_new();
    GtkWidget *f;

    status_cell(bar, &v->st_file, 22, 0);
    status_cell(bar, &v->st_info, 36, 1);
    status_cell(bar, &v->st_zoom, 17, 2);
    gtk_label_set_ellipsize(GTK_LABEL(v->st_zoom), PANGO_ELLIPSIZE_NONE);
    f = status_cell(bar, &v->st_sel, 0, 3);
    gtk_widget_set_no_show_all(f, TRUE);
    gtk_widget_show(v->st_sel);
    status_cell(bar, &v->st_pix, 30, 4);
    gtk_label_set_ellipsize(GTK_LABEL(v->st_sel), PANGO_ELLIPSIZE_NONE);
    return bar;
}

static void
on_drop(GtkWidget *w, GdkDragContext *ctx, gint x, gint y, GtkSelectionData *sd,
        guint info, guint time, Viewer *v)
{
    char **uris = gtk_selection_data_get_uris(sd);
    int    i, opened = 0;

    for (i = 0; uris && uris[i]; i++) {
        char *fn = g_filename_from_uri(uris[i], NULL, NULL);
        if (!fn)
            continue;
        if (opened == 0) {
            if (viewer_leave_to(v, fn) && open_file(v, fn, FALSE))
                opened++;
        } else {
            Viewer *n = viewer_new();
            if (viewer_open(n, fn)) {
                viewer_show(n);
                opened++;
            } else {
                gtk_widget_destroy(n->win);
            }
        }
        g_free(fn);
    }
    g_strfreev(uris);
    gtk_drag_finish(ctx, opened > 0, FALSE, time);
}

static gboolean
on_delete(GtkWidget *w, GdkEvent *ev, Viewer *v)
{
    return !viewer_close_ok(v);
}

static void
on_destroy(GtkWidget *w, Viewer *v)
{
    int i;

    viewers = g_list_remove(viewers, v);
    if (prefs.side_shown && !v->fullscreen && v->side && gtk_widget_get_visible(v->side)) {
        prefs.side_width = gtk_paned_get_position(GTK_PANED(v->paned));
        prefs_save();
    }
    if (v->msg_timeout)
        g_source_remove(v->msg_timeout);
    clear_image(v);
    g_hash_table_destroy(v->pending);
    preload_free(v->pre);
    sidebar_destroy(v);
    free_entries(v->files, v->nfiles);
    g_free(v->dir);
    for (i = 0; i < N_ACTIONS_MAX; i++)
        g_slist_free(v->act_widgets[i]);
    gtk_widget_destroy(v->popup);
    g_free(v);

    if (!viewers && gtk_main_level() > 0) {
        /* que lo copiado siga disponible después de cerrar */
        if (clipboard_used)
            gtk_clipboard_store(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD));
        gtk_main_quit();
    }
}

Viewer *
viewer_new(void)
{
    Viewer    *v = g_new0(Viewer, 1);
    GtkWidget *vbox;

    g_assert(N_ACTIONS <= N_ACTIONS_MAX);
    v->zoom = 1.0;
    v->zmode = ZM_AUTO;
    v->nav_dir = 1;
    v->pre = preload_new();
    v->pending = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, pending_free);

    v->win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(v->win), LYNX_NAME);
    gtk_window_set_default_size(GTK_WINDOW(v->win), 820, 600);
    gtk_window_set_role(GTK_WINDOW(v->win), "lynxview");

    vbox = gtk_vbox_new(FALSE, 0);
    v->menubar = build_menubar(v);
    v->toolbar = build_toolbar(v);
    v->statusbar = build_statusbar(v);
    gtk_box_pack_start(GTK_BOX(vbox), v->menubar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), v->toolbar, FALSE, FALSE, 0);
    v->paned = gtk_hpaned_new();
    gtk_paned_pack1(GTK_PANED(v->paned), sidebar_new(v), FALSE, FALSE);
    gtk_paned_pack2(GTK_PANED(v->paned), canvas_new(v), TRUE, FALSE);
    if (prefs.side_shown) {
        gtk_widget_show(v->side);
        gtk_paned_set_position(GTK_PANED(v->paned), prefs.side_width);
    }
    gtk_box_pack_start(GTK_BOX(vbox), v->paned, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), v->statusbar, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(v->win), vbox);

    gtk_drag_dest_set(v->win, GTK_DEST_DEFAULT_ALL, NULL, 0, GDK_ACTION_COPY);
    gtk_drag_dest_add_uri_targets(v->win);
    g_signal_connect(v->win, "drag-data-received", G_CALLBACK(on_drop), v);
    g_signal_connect(v->win, "key-press-event", G_CALLBACK(on_key), v);
    g_signal_connect(v->win, "delete-event", G_CALLBACK(on_delete), v);
    g_signal_connect(v->win, "destroy", G_CALLBACK(on_destroy), v);
    g_signal_connect(v->win, "window-state-event", G_CALLBACK(on_window_state), v);

    viewers = g_list_append(viewers, v);
    sync_ratio(v);
    viewer_refresh(v);
    viewer_update_selection(v);
    return v;
}

void
viewer_show(Viewer *v)
{
    gtk_widget_show_all(v->win);
    gtk_widget_grab_focus(v->area);
    canvas_layout(v);
}

/* para los diálogos */
gboolean
viewer_is_modified(Viewer *v)
{
    return is_modified(v);
}

gboolean
viewer_save(Viewer *v)
{
    act_save(v);
    return !is_modified(v);
}

