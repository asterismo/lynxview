/* lynxview.h - LynxView: visor de imágenes liviano en GTK2
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 *
 * Este programa es software libre: podés redistribuirlo y/o modificarlo
 * bajo los términos de la Licencia Pública General GNU publicada por la
 * Free Software Foundation, versión 3 o (a tu elección) cualquier
 * versión posterior. Se distribuye SIN NINGUNA GARANTÍA. Ver COPYING.
 */
#ifndef LYNXVIEW_H
#define LYNXVIEW_H

#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>
#include <libintl.h>

/* Traducciones (gettext). Los textos del código están en inglés; el
 * español y los demás idiomas están en po/. */
#define GETTEXT_PACKAGE "lynxview"
#define _(s)  gettext(s)
#define N_(s) (s)

#define LYNX_NAME    "LynxView"
#define LYNX_VERSION "0.3.0"
#define LYNX_PAGE_STEP 10      /* imágenes que salta Re Pág / Av Pág */
#define LYNX_URL     "https://github.com/asterismo/lynxview"

#define N_ACTIONS_MAX 64

/* Colores de la familia (PelicanMail, RhinoChat) */
#define LYNX_DARK   0x2B2D42
#define LYNX_ORANGE 0xFF9F1C
#define LYNX_RED    0xE63946
#define LYNX_BLUE   0x457B9D

typedef enum { ZM_AUTO, ZM_FIT, ZM_MANUAL } ZoomMode;
enum { DRAG_NONE, DRAG_NEW, DRAG_MOVE, DRAG_RESIZE, DRAG_PAN };

typedef struct {
    GdkPixbuf *pix;
    char      *format;   /* nombre gdk-pixbuf: "jpeg", "png"… */
    char      *icc;      /* perfil ICC en base64, o NULL */
    gint64     size;     /* bytes en disco */
} LoadedImage;

typedef struct _Preload Preload;
typedef struct _Thumbs  Thumbs;

typedef struct {
    char  *name;     /* nombre en disco (sin carpeta) */
    gint64 mtime;
    gint64 size;
} FileEntry;

enum { SORT_DATE, SORT_NAME };

typedef struct {
    /* widgets */
    GtkWidget     *win, *menubar, *toolbar, *table, *area, *hscroll, *vscroll;
    GtkWidget     *paned, *side, *side_tree, *side_label, *side_sort;
    GtkListStore  *side_store;
    GHashTable    *side_rows;     /* nombre -> GtkTreeIter */
    GHashTable    *thumb_cache;   /* "nombre\nmtime" -> GdkPixbuf */
    Thumbs        *thumbs;
    guint          side_gen, thumb_idle, scroll_idle;
    gboolean       side_syncing;
    GtkWidget     *mi_side, *mi_thumbs, *mi_sort[2];
    GtkWidget     *statusbar, *st_file, *st_info, *st_zoom, *st_pix, *st_sel, *st_msg;
    GtkWidget     *ratio_check, *ratio_combo, *mi_ratio, *popup;
    GtkAdjustment *hadj, *vadj;
    GSList        *act_widgets[N_ACTIONS_MAX];
    gboolean       syncing;
    guint          msg_timeout;

    /* imagen */
    char      *path;        /* NULL si vino del portapapeles */
    char      *format;
    char      *icc;
    gint64     file_size;
    GdkPixbuf *pix;
    GdkPixbuf *saved_pix;   /* la que coincide con el disco */
    GSList    *undo, *redo;

    /* vista */
    double           zoom;
    ZoomMode         zmode;
    cairo_surface_t *cache; /* imagen ya escalada al zoom actual */
    int              ox, oy;
    gboolean         fullscreen, sized;
    gboolean         pick_wb;   /* esperando el clic del balance de blancos */

    /* selección (coordenadas de imagen) */
    gboolean has_sel;
    int      sx, sy, sw, sh;
    int      drag, handle, button;
    gboolean moved;
    double   press_x, press_y, pan_h0, pan_v0;
    int      ax, ay;                 /* ancla fija al estirar */
    int      m_sx, m_sy, m_sw, m_sh; /* selección al apretar */

    /* carpeta: solo nombres de archivo, nunca miniaturas */
    char      *dir;
    FileEntry *files;
    int        nfiles, last_pos;
    gint64   dir_mtime;
    int      nav_dir;
    Preload *pre;

    /* cambios sin guardar de otras imágenes de la carpeta (con la barra
     * lateral a la vista no se pregunta al pasar de una a otra):
     * ruta absoluta -> Pending */
    GHashTable        *pending;
    gboolean           side_cur_mod;   /* la actual figura como modificada */
    GtkTreeViewColumn *side_save_col;
} Viewer;

typedef struct {
    int      jpeg_quality;
    gboolean confirm_overwrite;
    gboolean enlarge;     /* ampliar imágenes chicas al ajustar */
    GdkColor bg;
    gboolean ratio_on;
    int      ratio_idx;
    gboolean side_shown;  /* barra lateral (apagada por defecto) */
    gboolean thumbs;      /* miniaturas en la barra lateral */
    int      sort;        /* SORT_DATE (recientes primero) o SORT_NAME */
    int      side_width;
} Prefs;

typedef struct { const char *label; int a, b; } RatioDef;

extern Prefs          prefs;
extern const RatioDef lynx_ratios[];
extern const int      lynx_n_ratios;

/* prefs.c */
void prefs_load(void);
void prefs_save(void);

/* icons.c */
void icons_register(void);
#define LYNX_STOCK_ROTATE_LEFT  "lynx-rotate-left"
#define LYNX_STOCK_ROTATE_RIGHT "lynx-rotate-right"
#define LYNX_STOCK_FLIP_H       "lynx-flip-h"
#define LYNX_STOCK_FLIP_V       "lynx-flip-v"
#define LYNX_STOCK_CROP         "lynx-crop"
#define LYNX_STOCK_RESIZE       "lynx-resize"
#define LYNX_STOCK_AUTOCOLOR    "lynx-autocolor"
#define LYNX_STOCK_AUTOLEVELS   "lynx-autolevels"
#define LYNX_STOCK_GRAY         "lynx-gray"
#define LYNX_STOCK_NEGATIVE     "lynx-negative"
#define LYNX_STOCK_SELECT_ALL   "lynx-select-all"
#define LYNX_STOCK_WB_AUTO      "lynx-wb-auto"
#define LYNX_STOCK_WB_PICK      "lynx-wb-pick"
#define LYNX_STOCK_SHARPEN      "lynx-sharpen"
#define LYNX_STOCK_BLUR         "lynx-blur"
#define LYNX_STOCK_ADJUST       "lynx-adjust"
#define LYNX_STOCK_SAVE_ALL     "lynx-save-all"

/* imgops.c: cada operación devuelve una imagen nueva, nunca toca la original */
GdkPixbuf *op_rotate(GdkPixbuf *p, gboolean clockwise);
GdkPixbuf *op_flip(GdkPixbuf *p, gboolean horizontal);
GdkPixbuf *op_crop(GdkPixbuf *p, int x, int y, int w, int h);
GdkPixbuf *op_resize(GdkPixbuf *p, int w, int h, GdkInterpType interp);
GdkPixbuf *op_auto_color(GdkPixbuf *p);
GdkPixbuf *op_auto_levels(GdkPixbuf *p);
void       op_auto_level_limits(GdkPixbuf *p, int *lo, int *hi);
GdkPixbuf *op_levels(GdkPixbuf *p, int black, int white, double gamma);
GdkPixbuf *op_grayscale(GdkPixbuf *p);
GdkPixbuf *op_negative(GdkPixbuf *p);
GdkPixbuf *op_auto_white_balance(GdkPixbuf *p);
GdkPixbuf *op_white_balance(GdkPixbuf *p, double r, double g, double b);
void       op_mean_rgb(GdkPixbuf *p, int x, int y, int w, int h,
                       double *r, double *g, double *b);
GdkPixbuf *op_adjust(GdkPixbuf *p, int bright, int contrast, double gamma, int sat);
GdkPixbuf *op_blur(GdkPixbuf *p, double sigma);
GdkPixbuf *op_unsharp(GdkPixbuf *p, double amount, double sigma, int threshold);

/* fileio.c */
gboolean    image_load(const char *path, LoadedImage *li, GError **err);
void        loaded_image_clear(LoadedImage *li);
gboolean    image_save(GdkPixbuf *p, const char *path, const char *format,
                       const char *icc, int quality, GError **err);
gboolean    format_is_writable(const char *format);
const char *format_for_filename(const char *name);
const char *format_default_ext(const char *format);
char       *format_display_name(const char *format);
gboolean    is_image_name(const char *name);
FileEntry  *list_images(const char *dir, int sort, int *n, gint64 *mtime);
void        free_entries(FileEntry *e, int n);
gint64      dir_mtime(const char *dir);

Preload    *preload_new(void);
void        preload_free(Preload *pre);
void        preload_start(Preload *pre, const char *path);
gboolean    preload_take(Preload *pre, const char *path, LoadedImage *li);
void        preload_forget(Preload *pre, const char *path);

/* thumbs.c: miniaturas en un hilo, con el caché estándar ~/.cache/thumbnails */
#define THUMB_SIZE 40
Thumbs  *thumbs_new(void (*deliver)(gpointer data, const char *path, GdkPixbuf *pix),
                    gpointer data);
void     thumbs_free(Thumbs *t);
void     thumbs_clear(Thumbs *t);
void     thumbs_request(Thumbs *t, const char *path, gint64 mtime);

/* sidebar.c */
GtkWidget *sidebar_new(Viewer *v);
void       sidebar_fill(Viewer *v);
void       sidebar_sync(Viewer *v);
void       sidebar_show(Viewer *v, gboolean show);
void       sidebar_update_thumbs(Viewer *v);
void       sidebar_toggle_thumbs(Viewer *v);
void       sidebar_destroy(Viewer *v);
gboolean   viewer_open_entry(Viewer *v, const char *name);
void       viewer_set_sort(Viewer *v, int sort);

/* canvas.c */
GtkWidget *canvas_new(Viewer *v);
void       canvas_layout(Viewer *v);
void       canvas_drop_cache(Viewer *v);
void       canvas_set_zoom(Viewer *v, double z, double cx, double cy);
double     canvas_step_zoom(double z, int dir);
void       canvas_scroll_by(Viewer *v, double dx, double dy);
gboolean   canvas_overflows(Viewer *v, gboolean horizontal);
double     canvas_ratio(Viewer *v);
void       canvas_fit_selection_to_ratio(Viewer *v);
void       canvas_select_all(Viewer *v);
void       canvas_nudge_selection(Viewer *v, int dx, int dy);
void       canvas_view_center(Viewer *v, int *x, int *y);

/* viewer.c */
Viewer  *viewer_new(void);
gboolean viewer_open(Viewer *v, const char *path);
void     viewer_show(Viewer *v);
void     viewer_set_image(Viewer *v, GdkPixbuf *pix, const char *title);
void     viewer_refresh(Viewer *v);
void     viewer_update_pixel(Viewer *v, int x, int y, gboolean inside);
void     viewer_update_selection(Viewer *v);
void     viewer_message(Viewer *v, const char *fmt, ...) G_GNUC_PRINTF(2, 3);
void     viewer_popup(Viewer *v, GdkEventButton *ev);
void     viewer_toggle_fullscreen(Viewer *v);
void     viewer_zoom_fit(Viewer *v);
void     viewer_redraw_all(void);
gboolean viewer_is_modified(Viewer *v);
gboolean viewer_save(Viewer *v);   /* TRUE si quedó guardada */
gboolean viewer_entry_modified(Viewer *v, const char *name);
void     viewer_save_entry(Viewer *v, const char *name);
void     viewer_wb_at(Viewer *v, int x, int y);

/* dialogs.c */
int      dialog_ask_save(Viewer *v);          /* 1 seguir, 0 cancelar */
gboolean dialog_resize(Viewer *v, int *w, int *h, GdkInterpType *interp);
void     dialog_info(Viewer *v);
void     dialog_prefs(Viewer *v);
void     dialog_about(Viewer *v);

/* diálogo genérico de efecto con parámetros y vista previa */
typedef GdkPixbuf *(*FxFn)(GdkPixbuf *src, const double *vals);
typedef struct {
    const char *label;
    double      min, max, step;
    int         digits;
} FxParam;
gboolean dialog_effect(Viewer *v, const char *title, const char *hint,
                       const FxParam *params, int np, double *vals, FxFn fn,
                       gboolean crop_preview);
void     dialog_error(GtkWidget *parent, const char *title, const char *detail);
gboolean dialog_confirm(GtkWidget *parent, const char *title, const char *detail,
                        const char *ok_stock);

/* lista de atajos para F1 */
typedef struct { const char *label; char *keys; } ShortcutRow;
GArray  *viewer_shortcut_rows(void);
void     dialog_shortcuts(Viewer *v, GArray *rows);

#endif
