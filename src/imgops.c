/* imgops.c - operaciones sobre la imagen
 *
 * Todas devuelven una imagen nueva: la anterior queda intacta para
 * poder deshacer sin copiar nada de más.
 *
 * Copyright (C) 2026 Sculptor Astro Soft
 * Licencia: GNU GPL v3 o posterior. Ver COPYING.
 */
#include <string.h>
#include "lynxview.h"

GdkPixbuf *
op_rotate(GdkPixbuf *p, gboolean clockwise)
{
    return gdk_pixbuf_rotate_simple(p, clockwise ? GDK_PIXBUF_ROTATE_CLOCKWISE
                                                 : GDK_PIXBUF_ROTATE_COUNTERCLOCKWISE);
}

GdkPixbuf *
op_flip(GdkPixbuf *p, gboolean horizontal)
{
    return gdk_pixbuf_flip(p, horizontal);
}

GdkPixbuf *
op_crop(GdkPixbuf *p, int x, int y, int w, int h)
{
    GdkPixbuf *sub, *out;
    int        iw = gdk_pixbuf_get_width(p), ih = gdk_pixbuf_get_height(p);

    x = CLAMP(x, 0, iw - 1);
    y = CLAMP(y, 0, ih - 1);
    w = CLAMP(w, 1, iw - x);
    h = CLAMP(h, 1, ih - y);
    sub = gdk_pixbuf_new_subpixbuf(p, x, y, w, h);
    out = gdk_pixbuf_copy(sub);   /* memoria propia, compacta */
    g_object_unref(sub);
    return out;
}

GdkPixbuf *
op_resize(GdkPixbuf *p, int w, int h, GdkInterpType interp)
{
    return gdk_pixbuf_scale_simple(p, MAX(w, 1), MAX(h, 1), interp);
}

/* Histograma por canal y límites con un 0,5 % recortado en cada punta,
 * como hacen IrfanView y la mayoría de los "auto-niveles". */
static void
channel_limits(const guint *hist, guint64 total, int *lo, int *hi)
{
    guint64 cut = total / 200, acc = 0;
    int     i;

    for (i = 0, acc = 0; i < 255; i++) {
        acc += hist[i];
        if (acc > cut)
            break;
    }
    *lo = i;
    for (i = 255, acc = 0; i > 0; i--) {
        acc += hist[i];
        if (acc > cut)
            break;
    }
    *hi = i;
    if (*hi <= *lo) {           /* imagen plana: no tocar */
        *lo = 0;
        *hi = 255;
    }
}

static void
build_lut(guchar *lut, int lo, int hi)
{
    int i;
    for (i = 0; i < 256; i++) {
        int v = (i - lo) * 255 / (hi - lo);
        lut[i] = (guchar)CLAMP(v, 0, 255);
    }
}

static GdkPixbuf *
apply_luts(GdkPixbuf *p, guchar lut[3][256])
{
    GdkPixbuf *out = gdk_pixbuf_copy(p);
    int        w = gdk_pixbuf_get_width(out), h = gdk_pixbuf_get_height(out);
    int        n = gdk_pixbuf_get_n_channels(out), rs = gdk_pixbuf_get_rowstride(out);
    guchar    *px = gdk_pixbuf_get_pixels(out);
    int        x, y;

    for (y = 0; y < h; y++) {
        guchar *q = px + (gsize)y * rs;
        for (x = 0; x < w; x++, q += n) {
            q[0] = lut[0][q[0]];
            q[1] = lut[1][q[1]];
            q[2] = lut[2][q[2]];
        }
    }
    return out;
}

/* Corrección automática de color: estira cada canal por separado
 * (saca dominantes de color). */
GdkPixbuf *
op_auto_color(GdkPixbuf *p)
{
    guint        hist[3][256];
    guchar       lut[3][256];
    int          w = gdk_pixbuf_get_width(p), h = gdk_pixbuf_get_height(p);
    int          n = gdk_pixbuf_get_n_channels(p), rs = gdk_pixbuf_get_rowstride(p);
    const guchar *px = gdk_pixbuf_get_pixels(p);
    int          x, y, c, lo, hi;

    memset(hist, 0, sizeof hist);
    for (y = 0; y < h; y++) {
        const guchar *q = px + (gsize)y * rs;
        for (x = 0; x < w; x++, q += n) {
            hist[0][q[0]]++;
            hist[1][q[1]]++;
            hist[2][q[2]]++;
        }
    }
    for (c = 0; c < 3; c++) {
        channel_limits(hist[c], (guint64)w * h, &lo, &hi);
        build_lut(lut[c], lo, hi);
    }
    return apply_luts(p, lut);
}

/* Niveles automáticos: la misma curva en los tres canales, a partir del
 * brillo; mejora el contraste sin cambiar los colores. */
GdkPixbuf *
op_auto_levels(GdkPixbuf *p)
{
    guint        hist[256];
    guchar       lut[3][256];
    int          w = gdk_pixbuf_get_width(p), h = gdk_pixbuf_get_height(p);
    int          n = gdk_pixbuf_get_n_channels(p), rs = gdk_pixbuf_get_rowstride(p);
    const guchar *px = gdk_pixbuf_get_pixels(p);
    int          x, y, lo, hi;

    memset(hist, 0, sizeof hist);
    for (y = 0; y < h; y++) {
        const guchar *q = px + (gsize)y * rs;
        for (x = 0; x < w; x++, q += n) {
            int mn = MIN(q[0], MIN(q[1], q[2]));
            int mx = MAX(q[0], MAX(q[1], q[2]));
            hist[mn]++;          /* así el recorte no satura ningún canal */
            hist[mx]++;
        }
    }
    channel_limits(hist, (guint64)w * h * 2, &lo, &hi);
    build_lut(lut[0], lo, hi);
    memcpy(lut[1], lut[0], 256);
    memcpy(lut[2], lut[0], 256);
    return apply_luts(p, lut);
}

GdkPixbuf *
op_grayscale(GdkPixbuf *p)
{
    GdkPixbuf *out = gdk_pixbuf_copy(p);
    int        w = gdk_pixbuf_get_width(out), h = gdk_pixbuf_get_height(out);
    int        n = gdk_pixbuf_get_n_channels(out), rs = gdk_pixbuf_get_rowstride(out);
    guchar    *px = gdk_pixbuf_get_pixels(out);
    int        x, y;

    for (y = 0; y < h; y++) {
        guchar *q = px + (gsize)y * rs;
        for (x = 0; x < w; x++, q += n) {
            /* Rec. 601 en enteros */
            guchar l = (guchar)((q[0] * 299 + q[1] * 587 + q[2] * 114 + 500) / 1000);
            q[0] = q[1] = q[2] = l;
        }
    }
    return out;
}

GdkPixbuf *
op_negative(GdkPixbuf *p)
{
    GdkPixbuf *out = gdk_pixbuf_copy(p);
    int        w = gdk_pixbuf_get_width(out), h = gdk_pixbuf_get_height(out);
    int        n = gdk_pixbuf_get_n_channels(out), rs = gdk_pixbuf_get_rowstride(out);
    guchar    *px = gdk_pixbuf_get_pixels(out);
    int        x, y;

    for (y = 0; y < h; y++) {
        guchar *q = px + (gsize)y * rs;
        for (x = 0; x < w; x++, q += n) {
            q[0] = 255 - q[0];
            q[1] = 255 - q[1];
            q[2] = 255 - q[2];
        }
    }
    return out;
}
