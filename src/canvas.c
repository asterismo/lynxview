/* canvas.c - el área donde se dibuja la imagen: zoom, desplazamiento,
 * selección rectangular con proporción fija
 *
 * Para que sea rápido solo se escala lo que se ve: con zoom chico la
 * imagen reducida queda en un caché; con zoom grande se escala en el
 * momento solo la parte expuesta.
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 * Licencia: GNU GPL v3 o posterior. Ver COPYING.
 */
#include <math.h>
#include "lynxview.h"

#define CACHE_MAX_PIX (12 * 1024 * 1024)
#define HANDLE_HIT    7
#define MIN_ZOOM      (1.0 / 64)
#define MAX_ZOOM      64.0

static GdkCursor *cur_handle[8], *cur_move, *cur_cross, *cur_pan, *cur_pick;

/* ---------- geometría ---------- */

static void
img_size(Viewer *v, int *w, int *h)
{
    *w = gdk_pixbuf_get_width(v->pix);
    *h = gdk_pixbuf_get_height(v->pix);
}

static void
scaled_size(Viewer *v, int *W, int *H)
{
    int w, h;
    img_size(v, &w, &h);
    *W = MAX(1, (int)floor(w * v->zoom + 0.5));
    *H = MAX(1, (int)floor(h * v->zoom + 0.5));
}

/* escala real en cada eje (exacta respecto al tamaño dibujado) */
static void
scale_xy(Viewer *v, double *zx, double *zy)
{
    int w, h, W, H;
    img_size(v, &w, &h);
    scaled_size(v, &W, &H);
    *zx = (double)W / w;
    *zy = (double)H / h;
}

static void
area_size(Viewer *v, int *aw, int *ah)
{
    GtkAllocation a;
    gtk_widget_get_allocation(v->area, &a);
    *aw = MAX(1, a.width);
    *ah = MAX(1, a.height);
}

static void
compute_origin(Viewer *v)
{
    int aw, ah, W, H;
    if (!v->pix)
        return;
    area_size(v, &aw, &ah);
    scaled_size(v, &W, &H);
    v->ox = W <= aw ? (aw - W) / 2 : -(int)gtk_adjustment_get_value(v->hadj);
    v->oy = H <= ah ? (ah - H) / 2 : -(int)gtk_adjustment_get_value(v->vadj);
}

void
canvas_drop_cache(Viewer *v)
{
    if (v->cache) {
        cairo_surface_destroy(v->cache);
        v->cache = NULL;
    }
}

static void
set_scrollbar(GtkWidget *sb, gboolean show)
{
    if (show && !gtk_widget_get_visible(sb))
        gtk_widget_show(sb);
    else if (!show && gtk_widget_get_visible(sb))
        gtk_widget_hide(sb);
}

void
canvas_layout(Viewer *v)
{
    int    aw, ah, w, h, W, H;
    double z;

    if (!v->pix) {
        set_scrollbar(v->hscroll, FALSE);
        set_scrollbar(v->vscroll, FALSE);
        return;
    }
    area_size(v, &aw, &ah);
    img_size(v, &w, &h);
    if (v->zmode != ZM_MANUAL && aw > 8 && ah > 8) {
        z = MIN((double)aw / w, (double)ah / h);
        if (v->zmode == ZM_AUTO && !prefs.enlarge && z > 1.0)
            z = 1.0;
        z = CLAMP(z, MIN_ZOOM, MAX_ZOOM);
        if (fabs(z - v->zoom) > 1e-9) {
            v->zoom = z;
            canvas_drop_cache(v);
            viewer_refresh(v);
        }
    }
    scaled_size(v, &W, &H);
    gtk_adjustment_configure(v->hadj,
        CLAMP(gtk_adjustment_get_value(v->hadj), 0, MAX(0, W - aw)),
        0, MAX(W, aw), 40, aw * 0.9, aw);
    gtk_adjustment_configure(v->vadj,
        CLAMP(gtk_adjustment_get_value(v->vadj), 0, MAX(0, H - ah)),
        0, MAX(H, ah), 40, ah * 0.9, ah);
    if (v->fullscreen) {
        set_scrollbar(v->hscroll, FALSE);
        set_scrollbar(v->vscroll, FALSE);
    } else {
        set_scrollbar(v->hscroll, W > aw);
        set_scrollbar(v->vscroll, H > ah);
    }
    compute_origin(v);
    gtk_widget_queue_draw(v->area);
}

gboolean
canvas_overflows(Viewer *v, gboolean horizontal)
{
    int aw, ah, W, H;
    if (!v->pix)
        return FALSE;
    area_size(v, &aw, &ah);
    scaled_size(v, &W, &H);
    return horizontal ? W > aw : H > ah;
}

void
canvas_scroll_by(Viewer *v, double dx, double dy)
{
    GtkAdjustment *a[2] = { v->hadj, v->vadj };
    double         d[2] = { dx, dy };
    int            i;
    for (i = 0; i < 2; i++) {
        double up = gtk_adjustment_get_upper(a[i]) - gtk_adjustment_get_page_size(a[i]);
        gtk_adjustment_set_value(a[i], CLAMP(gtk_adjustment_get_value(a[i]) + d[i], 0, MAX(0, up)));
    }
}

static const double zoom_steps[] = {
    1.0/64, 1.0/48, 1.0/32, 1.0/24, 1.0/16, 1.0/12, 1.0/8, 1.0/6, 1.0/4,
    1.0/3, 1.0/2, 2.0/3, 1, 1.5, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64
};

double
canvas_step_zoom(double z, int dir)
{
    int i, n = G_N_ELEMENTS(zoom_steps);
    if (dir > 0) {
        for (i = 0; i < n; i++)
            if (zoom_steps[i] > z * 1.001)
                return zoom_steps[i];
        return MAX_ZOOM;
    }
    for (i = n - 1; i >= 0; i--)
        if (zoom_steps[i] < z * 0.999)
            return zoom_steps[i];
    return MIN_ZOOM;
}

/* Cambia el zoom dejando quieto el punto de la imagen que está bajo
 * (cx, cy) en pantalla; con cx < 0 usa el centro de la ventana. */
void
canvas_set_zoom(Viewer *v, double z, double cx, double cy)
{
    int    aw, ah, W, H;
    double zx, zy, ix, iy;

    if (!v->pix)
        return;
    area_size(v, &aw, &ah);
    if (cx < 0) {
        cx = aw / 2.0;
        cy = ah / 2.0;
    }
    compute_origin(v);
    scale_xy(v, &zx, &zy);
    ix = (cx - v->ox) / zx;
    iy = (cy - v->oy) / zy;

    v->zoom = CLAMP(z, MIN_ZOOM, MAX_ZOOM);
    v->zmode = ZM_MANUAL;
    canvas_drop_cache(v);
    scaled_size(v, &W, &H);
    scale_xy(v, &zx, &zy);
    gtk_adjustment_configure(v->hadj, CLAMP(ix * zx - cx, 0, MAX(0, W - aw)),
                             0, MAX(W, aw), 40, aw * 0.9, aw);
    gtk_adjustment_configure(v->vadj, CLAMP(iy * zy - cy, 0, MAX(0, H - ah)),
                             0, MAX(H, ah), 40, ah * 0.9, ah);
    canvas_layout(v);
    viewer_refresh(v);
}

/* ---------- dibujo ---------- */

static cairo_surface_t *
pixbuf_to_surface(GdkPixbuf *pb)
{
    int              w = gdk_pixbuf_get_width(pb), h = gdk_pixbuf_get_height(pb);
    int              n = gdk_pixbuf_get_n_channels(pb), rs = gdk_pixbuf_get_rowstride(pb);
    const guchar    *src = gdk_pixbuf_get_pixels(pb);
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, w, h);
    guchar          *dst;
    int              ds, x, y;

    cairo_surface_flush(s);
    dst = cairo_image_surface_get_data(s);
    ds = cairo_image_surface_get_stride(s);
    for (y = 0; y < h; y++) {
        guint32      *row = (guint32 *)(dst + (gsize)y * ds);
        const guchar *p = src + (gsize)y * rs;
        for (x = 0; x < w; x++, p += n)
            row[x] = 0xff000000u | ((guint32)p[0] << 16) | ((guint32)p[1] << 8) | p[2];
    }
    cairo_surface_mark_dirty(s);
    return s;
}

/* Escala la porción (rx, ry, rw, rh) de la imagen ya ampliada/reducida.
 * Con transparencia, la compone sobre un damero. */
static GdkPixbuf *
render_scaled(Viewer *v, int rx, int ry, int rw, int rh)
{
    GdkPixbuf    *dst = gdk_pixbuf_new(GDK_COLORSPACE_RGB, FALSE, 8, rw, rh);
    double        zx, zy;
    GdkInterpType interp;

    scale_xy(v, &zx, &zy);
    /* desde 2x se ven los píxeles tal cual: útil para revisar enfoque */
    if (zx >= 2.0 || fabs(zx - 1.0) < 1e-9)
        interp = GDK_INTERP_NEAREST;
    else
        interp = GDK_INTERP_BILINEAR;
    if (gdk_pixbuf_get_has_alpha(v->pix))
        gdk_pixbuf_composite_color(v->pix, dst, 0, 0, rw, rh, -rx, -ry, zx, zy,
                                   interp, 255, rx, ry, 8, 0x9a9a9a, 0x6e6e6e);
    else
        gdk_pixbuf_scale(v->pix, dst, 0, 0, rw, rh, -rx, -ry, zx, zy, interp);
    return dst;
}

static void
set_rgb(cairo_t *cr, guint32 c)
{
    cairo_set_source_rgb(cr, ((c >> 16) & 255) / 255.0, ((c >> 8) & 255) / 255.0,
                         (c & 255) / 255.0);
}

static void
sel_screen(Viewer *v, double *x, double *y, double *w, double *h)
{
    double zx, zy;
    scale_xy(v, &zx, &zy);
    *x = v->ox + v->sx * zx;
    *y = v->oy + v->sy * zy;
    *w = v->sw * zx;
    *h = v->sh * zy;
}

/* manijas: 0 sup-izq, 1 arriba, 2 sup-der, 3 derecha,
 *          4 inf-der, 5 abajo, 6 inf-izq, 7 izquierda */
static void
handle_pos(Viewer *v, int i, double *hx, double *hy)
{
    double x, y, w, h;
    static const double fx[8] = { 0, .5, 1, 1, 1, .5, 0, 0 };
    static const double fy[8] = { 0, 0, 0, .5, 1, 1, 1, .5 };
    sel_screen(v, &x, &y, &w, &h);
    *hx = x + fx[i] * w;
    *hy = y + fy[i] * h;
}

static void
draw_selection(Viewer *v, cairo_t *cr)
{
    double x, y, w, h, hx, hy;
    int    W, H, i;

    if (!v->has_sel)
        return;
    scaled_size(v, &W, &H);
    sel_screen(v, &x, &y, &w, &h);
    cairo_save(cr);
    /* oscurecer lo que queda afuera */
    cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);
    cairo_rectangle(cr, v->ox, v->oy, W, H);
    cairo_rectangle(cr, x, y, w, h);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.5);
    cairo_fill(cr);

    /* tercios mientras se arrastra, para encuadrar */
    if (v->drag == DRAG_NEW || v->drag == DRAG_RESIZE || v->drag == DRAG_MOVE) {
        cairo_set_source_rgba(cr, 1, 1, 1, 0.35);
        cairo_set_line_width(cr, 1);
        for (i = 1; i < 3; i++) {
            cairo_move_to(cr, floor(x + w * i / 3) + .5, y);
            cairo_line_to(cr, floor(x + w * i / 3) + .5, y + h);
            cairo_move_to(cr, x, floor(y + h * i / 3) + .5);
            cairo_line_to(cr, x + w, floor(y + h * i / 3) + .5);
        }
        cairo_stroke(cr);
    }
    /* borde naranja con trazos blancos encima: se ve en cualquier fondo */
    cairo_set_line_width(cr, 1);
    cairo_rectangle(cr, floor(x) + .5, floor(y) + .5, MAX(1, floor(w) - 1), MAX(1, floor(h) - 1));
    set_rgb(cr, LYNX_ORANGE);
    cairo_stroke_preserve(cr);
    {
        double dash[] = { 4, 4 };
        cairo_set_dash(cr, dash, 2, 0);
        cairo_set_source_rgba(cr, 1, 1, 1, 0.6);
        cairo_stroke(cr);
        cairo_set_dash(cr, NULL, 0, 0);
    }
    if (w >= 24 && h >= 24) {
        for (i = 0; i < 8; i++) {
            handle_pos(v, i, &hx, &hy);
            cairo_rectangle(cr, floor(hx) - 3.5, floor(hy) - 3.5, 7, 7);
            cairo_set_source_rgb(cr, 1, 1, 1);
            cairo_fill_preserve(cr);
            set_rgb(cr, LYNX_ORANGE);
            cairo_stroke(cr);
        }
    }
    cairo_restore(cr);
}

static void
draw_hint(Viewer *v, cairo_t *cr)
{
    PangoLayout          *lay = gtk_widget_create_pango_layout(v->area, NULL);
    PangoFontDescription *fd = pango_font_description_from_string("Sans 11");
    int                   aw, ah, tw, th;

    area_size(v, &aw, &ah);
    pango_layout_set_font_description(lay, fd);
    pango_layout_set_alignment(lay, PANGO_ALIGN_CENTER);
    pango_layout_set_markup(lay,
        _("<b>LynxView</b>\n\nOpen an image with <b>O</b> or drag it here\n"
          "<small>F1: keyboard shortcuts</small>"), -1);
    pango_layout_get_pixel_size(lay, &tw, &th);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.55);
    cairo_move_to(cr, (aw - tw) / 2, (ah - th) / 2);
    pango_cairo_show_layout(cr, lay);
    pango_font_description_free(fd);
    g_object_unref(lay);
}

static gboolean
on_expose(GtkWidget *w, GdkEventExpose *ev, Viewer *v)
{
    cairo_t *cr = gdk_cairo_create(gtk_widget_get_window(w));
    int      W, H;

    gdk_cairo_region(cr, ev->region);
    cairo_clip(cr);
    if (v->fullscreen)
        cairo_set_source_rgb(cr, 0, 0, 0);
    else
        gdk_cairo_set_source_color(cr, &prefs.bg);
    cairo_paint(cr);

    if (!v->pix) {
        draw_hint(v, cr);
        cairo_destroy(cr);
        return TRUE;
    }
    compute_origin(v);
    scaled_size(v, &W, &H);
    if ((gint64)W * H <= CACHE_MAX_PIX) {
        if (!v->cache) {
            GdkPixbuf *pb = render_scaled(v, 0, 0, W, H);
            v->cache = pixbuf_to_surface(pb);
            g_object_unref(pb);
        }
        cairo_set_source_surface(cr, v->cache, v->ox, v->oy);
        cairo_rectangle(cr, v->ox, v->oy, W, H);
        cairo_fill(cr);
    } else {
        GdkRectangle *rects, img = { v->ox, v->oy, W, H }, r;
        int           n, i;
        gdk_region_get_rectangles(ev->region, &rects, &n);
        for (i = 0; i < n; i++) {
            if (gdk_rectangle_intersect(&rects[i], &img, &r)) {
                GdkPixbuf       *pb = render_scaled(v, r.x - v->ox, r.y - v->oy, r.width, r.height);
                cairo_surface_t *s = pixbuf_to_surface(pb);
                cairo_set_source_surface(cr, s, r.x, r.y);
                cairo_rectangle(cr, r.x, r.y, r.width, r.height);
                cairo_fill(cr);
                cairo_surface_destroy(s);
                g_object_unref(pb);
            }
        }
        g_free(rects);
    }
    draw_selection(v, cr);
    cairo_destroy(cr);
    return TRUE;
}

/* ---------- selección ---------- */

double
canvas_ratio(Viewer *v)
{
    const RatioDef *r;
    if (!prefs.ratio_on || !v->pix)
        return 0;
    r = &lynx_ratios[CLAMP(prefs.ratio_idx, 0, lynx_n_ratios - 1)];
    if (r->a == 0)
        return (double)gdk_pixbuf_get_width(v->pix) / gdk_pixbuf_get_height(v->pix);
    return (double)r->a / r->b;
}

static void
screen_to_image(Viewer *v, double x, double y, double *ix, double *iy)
{
    double zx, zy;
    scale_xy(v, &zx, &zy);
    *ix = (x - v->ox) / zx;
    *iy = (y - v->oy) / zy;
}

/* rectángulo desde el ancla (ax, ay) hasta el puntero, con proporción r
 * si r > 0, sin salirse de la imagen */
static void
rect_from_anchor(Viewer *v, double px, double py, double r)
{
    int    iw, ih, W, H, availw, availh;
    double dx, dy, w, h;

    img_size(v, &iw, &ih);
    dx = px - v->ax;
    dy = py - v->ay;
    w = fabs(dx);
    h = fabs(dy);
    availw = dx >= 0 ? iw - v->ax : v->ax;
    availh = dy >= 0 ? ih - v->ay : v->ay;
    if (r > 0) {
        if (w / r >= h)
            h = w / r;
        else
            w = h * r;
        if (w > availw) {
            w = availw;
            h = w / r;
        }
        if (h > availh) {
            h = availh;
            w = h * r;
        }
        W = MIN((int)floor(w + 0.5), availw);
        H = (int)floor(W / r + 0.5);
        if (H > availh) {
            H = availh;
            W = MIN((int)floor(H * r + 0.5), availw);
        }
    } else {
        W = MIN((int)floor(w + 0.5), availw);
        H = MIN((int)floor(h + 0.5), availh);
    }
    v->sw = W;
    v->sh = H;
    v->sx = dx >= 0 ? v->ax : v->ax - W;
    v->sy = dy >= 0 ? v->ay : v->ay - H;
}

/* estirar desde una manija lateral: con proporción fija, el otro eje
 * crece centrado */
static void
rect_from_edge(Viewer *v, double px, double py, double r)
{
    int      iw, ih;
    gboolean vert = (v->handle == 1 || v->handle == 5);

    img_size(v, &iw, &ih);
    if (vert) {
        double dy = py - v->ay, h = fabs(dy);
        int    avail = dy >= 0 ? ih - v->ay : v->ay, H, W;
        double cx = v->m_sx + v->m_sw / 2.0;
        H = MIN((int)floor(h + 0.5), avail);
        if (r > 0) {
            W = (int)floor(H * r + 0.5);
            if (W > iw) {
                W = iw;
                H = MIN((int)floor(W / r + 0.5), avail);
            }
            v->sx = CLAMP((int)floor(cx - W / 2.0 + 0.5), 0, iw - W);
            v->sw = W;
        } else {
            v->sx = v->m_sx;
            v->sw = v->m_sw;
        }
        v->sh = H;
        v->sy = dy >= 0 ? v->ay : v->ay - H;
    } else {
        double dx = px - v->ax, w = fabs(dx);
        int    avail = dx >= 0 ? iw - v->ax : v->ax, W, H;
        double cy = v->m_sy + v->m_sh / 2.0;
        W = MIN((int)floor(w + 0.5), avail);
        if (r > 0) {
            H = (int)floor(W / r + 0.5);
            if (H > ih) {
                H = ih;
                W = MIN((int)floor(H * r + 0.5), avail);
            }
            v->sy = CLAMP((int)floor(cy - H / 2.0 + 0.5), 0, ih - H);
            v->sh = H;
        } else {
            v->sy = v->m_sy;
            v->sh = v->m_sh;
        }
        v->sw = W;
        v->sx = dx >= 0 ? v->ax : v->ax - W;
    }
}

void
canvas_fit_selection_to_ratio(Viewer *v)
{
    double r = canvas_ratio(v), cx, cy;
    int    iw, ih, w, h;

    if (!v->has_sel || r <= 0)
        return;
    img_size(v, &iw, &ih);
    w = v->sw;
    h = v->sh;
    if ((double)w / h > r)
        w = MAX(1, (int)floor(h * r + 0.5));
    else
        h = MAX(1, (int)floor(w / r + 0.5));
    cx = v->sx + v->sw / 2.0;
    cy = v->sy + v->sh / 2.0;
    v->sw = MIN(w, iw);
    v->sh = MIN(h, ih);
    v->sx = CLAMP((int)floor(cx - v->sw / 2.0 + 0.5), 0, iw - v->sw);
    v->sy = CLAMP((int)floor(cy - v->sh / 2.0 + 0.5), 0, ih - v->sh);
    gtk_widget_queue_draw(v->area);
    viewer_update_selection(v);
}

void
canvas_select_all(Viewer *v)
{
    int iw, ih;
    if (!v->pix)
        return;
    img_size(v, &iw, &ih);
    v->sx = v->sy = 0;
    v->sw = iw;
    v->sh = ih;
    v->has_sel = TRUE;
    canvas_fit_selection_to_ratio(v);   /* con proporción: la mayor centrada */
    gtk_widget_queue_draw(v->area);
    viewer_update_selection(v);
}

void
canvas_nudge_selection(Viewer *v, int dx, int dy)
{
    int iw, ih;
    if (!v->has_sel)
        return;
    img_size(v, &iw, &ih);
    v->sx = CLAMP(v->sx + dx, 0, iw - v->sw);
    v->sy = CLAMP(v->sy + dy, 0, ih - v->sh);
    gtk_widget_queue_draw(v->area);
    viewer_update_selection(v);
}

/* punto de la imagen que está en el centro de la ventana */
void
canvas_view_center(Viewer *v, int *x, int *y)
{
    int    aw, ah, iw, ih;
    double ix, iy;
    area_size(v, &aw, &ah);
    img_size(v, &iw, &ih);
    compute_origin(v);
    screen_to_image(v, aw / 2.0, ah / 2.0, &ix, &iy);
    *x = CLAMP((int)ix, 0, iw - 1);
    *y = CLAMP((int)iy, 0, ih - 1);
}

static int
hit_handle(Viewer *v, double mx, double my)
{
    double hx, hy;
    int    i;
    if (!v->has_sel)
        return -1;
    for (i = 0; i < 8; i++) {
        handle_pos(v, i, &hx, &hy);
        if (fabs(mx - hx) <= HANDLE_HIT && fabs(my - hy) <= HANDLE_HIT)
            return i;
    }
    return -1;
}

static int
hit_edge(Viewer *v, double mx, double my)
{
    double x, y, w, h;
    if (!v->has_sel)
        return -1;
    sel_screen(v, &x, &y, &w, &h);
    if (my > y && my < y + h) {
        if (fabs(mx - x) <= 4)
            return 7;
        if (fabs(mx - (x + w)) <= 4)
            return 3;
    }
    if (mx > x && mx < x + w) {
        if (fabs(my - y) <= 4)
            return 1;
        if (fabs(my - (y + h)) <= 4)
            return 5;
    }
    return -1;
}

static gboolean
inside_sel(Viewer *v, double mx, double my)
{
    double x, y, w, h;
    if (!v->has_sel)
        return FALSE;
    sel_screen(v, &x, &y, &w, &h);
    return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

static void
init_cursors(void)
{
    static const GdkCursorType t[8] = {
        GDK_TOP_LEFT_CORNER, GDK_TOP_SIDE, GDK_TOP_RIGHT_CORNER, GDK_RIGHT_SIDE,
        GDK_BOTTOM_RIGHT_CORNER, GDK_BOTTOM_SIDE, GDK_BOTTOM_LEFT_CORNER, GDK_LEFT_SIDE
    };
    int i;
    if (cur_move)
        return;
    for (i = 0; i < 8; i++)
        cur_handle[i] = gdk_cursor_new(t[i]);
    cur_move = gdk_cursor_new(GDK_FLEUR);
    cur_cross = gdk_cursor_new(GDK_CROSSHAIR);
    cur_pan = gdk_cursor_new(GDK_HAND1);
    cur_pick = gdk_cursor_new(GDK_TARGET);
}

static void
update_cursor(Viewer *v, double mx, double my)
{
    GdkWindow *win = gtk_widget_get_window(v->area);
    GdkCursor *c = NULL;
    int        h;

    if (!win)
        return;
    if (v->drag == DRAG_PAN && v->moved)
        c = cur_pan;
    else if (v->drag == DRAG_MOVE)
        c = cur_move;
    else if (v->drag == DRAG_RESIZE)
        c = cur_handle[v->handle];
    else if (v->pick_wb)
        c = cur_pick;
    else if (v->pix) {
        h = hit_handle(v, mx, my);
        if (h < 0)
            h = hit_edge(v, mx, my);
        if (h >= 0)
            c = cur_handle[h];
        else if (inside_sel(v, mx, my))
            c = cur_move;
        else
            c = cur_cross;
    }
    gdk_window_set_cursor(win, c);
}

static void
begin_resize(Viewer *v, int h)
{
    int x0 = v->sx, y0 = v->sy, x1 = v->sx + v->sw, y1 = v->sy + v->sh;
    v->drag = DRAG_RESIZE;
    v->handle = h;
    switch (h) {   /* el ancla es el lado o la esquina opuesta */
    case 0: v->ax = x1; v->ay = y1; break;
    case 1: v->ax = x0; v->ay = y1; break;
    case 2: v->ax = x0; v->ay = y1; break;
    case 3: v->ax = x0; v->ay = y0; break;
    case 4: v->ax = x0; v->ay = y0; break;
    case 5: v->ax = x0; v->ay = y0; break;
    case 6: v->ax = x1; v->ay = y0; break;
    case 7: v->ax = x1; v->ay = y0; break;
    }
}

static gboolean
on_press(GtkWidget *w, GdkEventButton *ev, Viewer *v)
{
    double ix, iy;
    int    iw, ih, h;

    gtk_widget_grab_focus(w);
    if (!v->pix) {
        if (ev->button == 3)
            viewer_popup(v, ev);
        return TRUE;
    }
    if (ev->type == GDK_2BUTTON_PRESS) {
        if (ev->button == 1 && !inside_sel(v, ev->x, ev->y)) {
            v->drag = DRAG_NONE;
            viewer_toggle_fullscreen(v);
        }
        return TRUE;
    }
    if (ev->type != GDK_BUTTON_PRESS)
        return TRUE;
    compute_origin(v);
    if (v->pick_wb && ev->button == 1) {      /* clic para el balance de blancos */
        screen_to_image(v, ev->x, ev->y, &ix, &iy);
        img_size(v, &iw, &ih);
        if (ix >= 0 && iy >= 0 && ix < iw && iy < ih)
            viewer_wb_at(v, (int)ix, (int)iy);
        return TRUE;
    }
    v->press_x = ev->x;
    v->press_y = ev->y;
    v->moved = FALSE;
    v->button = ev->button;
    v->m_sx = v->sx;
    v->m_sy = v->sy;
    v->m_sw = v->sw;
    v->m_sh = v->sh;

    if (ev->button == 1) {
        h = hit_handle(v, ev->x, ev->y);
        if (h < 0)
            h = hit_edge(v, ev->x, ev->y);
        if (h >= 0) {
            begin_resize(v, h);
        } else if (inside_sel(v, ev->x, ev->y)) {
            v->drag = DRAG_MOVE;
        } else {
            img_size(v, &iw, &ih);
            screen_to_image(v, ev->x, ev->y, &ix, &iy);
            v->ax = CLAMP((int)floor(ix + 0.5), 0, iw);
            v->ay = CLAMP((int)floor(iy + 0.5), 0, ih);
            v->drag = DRAG_NEW;
        }
    } else if (ev->button == 2 || ev->button == 3) {
        v->drag = DRAG_PAN;
        v->pan_h0 = gtk_adjustment_get_value(v->hadj);
        v->pan_v0 = gtk_adjustment_get_value(v->vadj);
    }
    update_cursor(v, ev->x, ev->y);
    return TRUE;
}

static gboolean
on_motion(GtkWidget *w, GdkEventMotion *ev, Viewer *v)
{
    double ix, iy, zx, zy, r;
    int    iw, ih, mx, my;

    if (!v->pix)
        return TRUE;
    compute_origin(v);
    img_size(v, &iw, &ih);
    screen_to_image(v, ev->x, ev->y, &ix, &iy);
    mx = (int)floor(ix);
    my = (int)floor(iy);
    viewer_update_pixel(v, mx, my, mx >= 0 && my >= 0 && mx < iw && my < ih);

    if (v->drag == DRAG_NONE) {
        update_cursor(v, ev->x, ev->y);
        return TRUE;
    }
    if (!v->moved && fabs(ev->x - v->press_x) < 3 && fabs(ev->y - v->press_y) < 3)
        return TRUE;
    v->moved = TRUE;
    r = canvas_ratio(v);
    ix = CLAMP(ix, 0, iw);
    iy = CLAMP(iy, 0, ih);

    switch (v->drag) {
    case DRAG_PAN:
        gtk_adjustment_set_value(v->hadj, CLAMP(v->pan_h0 - (ev->x - v->press_x), 0,
            MAX(0, gtk_adjustment_get_upper(v->hadj) - gtk_adjustment_get_page_size(v->hadj))));
        gtk_adjustment_set_value(v->vadj, CLAMP(v->pan_v0 - (ev->y - v->press_y), 0,
            MAX(0, gtk_adjustment_get_upper(v->vadj) - gtk_adjustment_get_page_size(v->vadj))));
        update_cursor(v, ev->x, ev->y);
        return TRUE;
    case DRAG_NEW:
        rect_from_anchor(v, ix, iy, r);
        v->has_sel = TRUE;
        break;
    case DRAG_RESIZE:
        if (v->handle % 2 == 0)
            rect_from_anchor(v, ix, iy, r);
        else
            rect_from_edge(v, ix, iy, r);
        break;
    case DRAG_MOVE:
        scale_xy(v, &zx, &zy);
        v->sx = CLAMP(v->m_sx + (int)floor((ev->x - v->press_x) / zx + 0.5), 0, iw - v->sw);
        v->sy = CLAMP(v->m_sy + (int)floor((ev->y - v->press_y) / zy + 0.5), 0, ih - v->sh);
        break;
    }
    gtk_widget_queue_draw(v->area);
    viewer_update_selection(v);
    return TRUE;
}

static gboolean
on_release(GtkWidget *w, GdkEventButton *ev, Viewer *v)
{
    int drag = v->drag;

    if ((int)ev->button != v->button)
        return TRUE;
    v->drag = DRAG_NONE;
    if (drag == DRAG_PAN && !v->moved && ev->button == 3)
        viewer_popup(v, ev);
    if (drag == DRAG_NEW && !v->moved)
        v->has_sel = FALSE;           /* clic suelto: quita la selección */
    if ((drag == DRAG_NEW || drag == DRAG_RESIZE) && (v->sw < 2 || v->sh < 2))
        v->has_sel = FALSE;
    update_cursor(v, ev->x, ev->y);
    gtk_widget_queue_draw(v->area);
    viewer_update_selection(v);
    return TRUE;
}

static gboolean
on_leave(GtkWidget *w, GdkEventCrossing *ev, Viewer *v)
{
    viewer_update_pixel(v, 0, 0, FALSE);
    return FALSE;
}

static gboolean
on_scroll(GtkWidget *w, GdkEventScroll *ev, Viewer *v)
{
    int dir;
    if (!v->pix)
        return TRUE;
    dir = (ev->direction == GDK_SCROLL_UP || ev->direction == GDK_SCROLL_LEFT) ? 1 : -1;
    if (prefs.wheel == WHEEL_NAV && !(ev->state & GDK_CONTROL_MASK)) {
        viewer_nav_wheel(v, -dir);
        return TRUE;
    }
    if (ev->state & GDK_SHIFT_MASK) {           /* Mayús+rueda: desplazar */
        canvas_scroll_by(v, -dir * 60, 0);
        return TRUE;
    }
    compute_origin(v);
    canvas_set_zoom(v, canvas_step_zoom(v->zoom, dir), ev->x, ev->y);
    return TRUE;
}

static void
on_alloc(GtkWidget *w, GtkAllocation *a, Viewer *v)
{
    canvas_layout(v);
}

static void
on_adj(GtkAdjustment *a, Viewer *v)
{
    compute_origin(v);
    gtk_widget_queue_draw(v->area);
}

GtkWidget *
canvas_new(Viewer *v)
{
    GtkWidget *t = gtk_table_new(2, 2, FALSE);

    init_cursors();
    v->area = gtk_drawing_area_new();
    gtk_widget_set_can_focus(v->area, TRUE);
    gtk_widget_set_double_buffered(v->area, TRUE);
    gtk_widget_add_events(v->area, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK |
                          GDK_POINTER_MOTION_MASK |
                          GDK_SCROLL_MASK | GDK_LEAVE_NOTIFY_MASK | GDK_KEY_PRESS_MASK);
    gtk_widget_set_size_request(v->area, 160, 120);

    v->hadj = GTK_ADJUSTMENT(gtk_adjustment_new(0, 0, 1, 40, 100, 1));
    v->vadj = GTK_ADJUSTMENT(gtk_adjustment_new(0, 0, 1, 40, 100, 1));
    v->hscroll = gtk_hscrollbar_new(v->hadj);
    v->vscroll = gtk_vscrollbar_new(v->vadj);
    gtk_widget_set_no_show_all(v->hscroll, TRUE);
    gtk_widget_set_no_show_all(v->vscroll, TRUE);

    gtk_table_attach(GTK_TABLE(t), v->area, 0, 1, 0, 1,
                     GTK_EXPAND | GTK_FILL, GTK_EXPAND | GTK_FILL, 0, 0);
    gtk_table_attach(GTK_TABLE(t), v->vscroll, 1, 2, 0, 1, GTK_FILL, GTK_EXPAND | GTK_FILL, 0, 0);
    gtk_table_attach(GTK_TABLE(t), v->hscroll, 0, 1, 1, 2, GTK_EXPAND | GTK_FILL, GTK_FILL, 0, 0);

    g_signal_connect(v->area, "expose-event", G_CALLBACK(on_expose), v);
    g_signal_connect(v->area, "button-press-event", G_CALLBACK(on_press), v);
    g_signal_connect(v->area, "button-release-event", G_CALLBACK(on_release), v);
    g_signal_connect(v->area, "motion-notify-event", G_CALLBACK(on_motion), v);
    g_signal_connect(v->area, "leave-notify-event", G_CALLBACK(on_leave), v);
    g_signal_connect(v->area, "scroll-event", G_CALLBACK(on_scroll), v);
    g_signal_connect(v->area, "size-allocate", G_CALLBACK(on_alloc), v);
    g_signal_connect(v->hadj, "value-changed", G_CALLBACK(on_adj), v);
    g_signal_connect(v->vadj, "value-changed", G_CALLBACK(on_adj), v);
    v->table = t;
    return t;
}
