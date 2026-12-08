/* imgops.c - operaciones sobre la imagen
 *
 * Todas devuelven una imagen nueva: la anterior queda intacta para
 * poder deshacer sin copiar nada de más.
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 * Licencia: GNU GPL v3 o posterior. Ver COPYING.
 */
#include <math.h>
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

/* Puntos negro y blanco que usarían los niveles automáticos */
void
op_auto_level_limits(GdkPixbuf *p, int *lo, int *hi)
{
    guint        hist[256];
    int          w = gdk_pixbuf_get_width(p), h = gdk_pixbuf_get_height(p);
    int          n = gdk_pixbuf_get_n_channels(p), rs = gdk_pixbuf_get_rowstride(p);
    const guchar *px = gdk_pixbuf_get_pixels(p);
    int          x, y;

    memset(hist, 0, sizeof hist);
    for (y = 0; y < h; y++) {
        const guchar *q = px + (gsize)y * rs;
        for (x = 0; x < w; x++, q += n) {
            hist[MIN(q[0], MIN(q[1], q[2]))]++;
            hist[MAX(q[0], MAX(q[1], q[2]))]++;
        }
    }
    channel_limits(hist, (guint64)w * h * 2, lo, hi);
}

/* Niveles a mano: lleva black a 0 y white a 255 (estira el histograma) y
 * aplica la gamma a los tonos medios; la misma curva en los tres canales */
GdkPixbuf *
op_levels(GdkPixbuf *p, int black, int white, double gamma)
{
    guchar lut[3][256];
    int    i;

    black = CLAMP(black, 0, 254);
    white = CLAMP(white, black + 1, 255);
    if (gamma < 0.05)
        gamma = 0.05;
    for (i = 0; i < 256; i++) {
        double t = (double)(i - black) / (white - black);
        t = CLAMP(t, 0.0, 1.0);
        lut[0][i] = (guchar)(pow(t, 1.0 / gamma) * 255.0 + 0.5);
    }
    memcpy(lut[1], lut[0], 256);
    memcpy(lut[2], lut[0], 256);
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

/* ---------- balance de blancos ---------- */

/* promedio RGB de un rectángulo, sin los píxeles quemados ni los negros */
void
op_mean_rgb(GdkPixbuf *p, int x0, int y0, int w, int h, double *r, double *g, double *b)
{
    int           n = gdk_pixbuf_get_n_channels(p), rs = gdk_pixbuf_get_rowstride(p);
    int           iw = gdk_pixbuf_get_width(p), ih = gdk_pixbuf_get_height(p);
    const guchar *px = gdk_pixbuf_get_pixels(p);
    double        sr = 0, sg = 0, sb = 0;
    gint64        cnt = 0;
    int           x, y, step;

    x0 = CLAMP(x0, 0, iw - 1);
    y0 = CLAMP(y0, 0, ih - 1);
    w = CLAMP(w, 1, iw - x0);
    h = CLAMP(h, 1, ih - y0);
    /* en imágenes grandes alcanza con una muestra pareja */
    step = MAX(1, (int)sqrt((double)w * h / 4e6));
    for (y = y0; y < y0 + h; y += step) {
        const guchar *q = px + (gsize)y * rs + (gsize)x0 * n;
        for (x = 0; x < w; x += step, q += (gsize)n * step) {
            int mx = MAX(q[0], MAX(q[1], q[2])), mn = MIN(q[0], MIN(q[1], q[2]));
            if (mx >= 250 || mn <= 4)
                continue;
            sr += q[0];
            sg += q[1];
            sb += q[2];
            cnt++;
        }
    }
    if (cnt == 0) {       /* todo quemado o negro: usar todo igual */
        for (y = y0; y < y0 + h; y += step) {
            const guchar *q = px + (gsize)y * rs + (gsize)x0 * n;
            for (x = 0; x < w; x += step, q += (gsize)n * step) {
                sr += q[0];
                sg += q[1];
                sb += q[2];
                cnt++;
            }
        }
    }
    *r = sr / MAX(cnt, 1);
    *g = sg / MAX(cnt, 1);
    *b = sb / MAX(cnt, 1);
}

/* Lleva el color (r, g, b) a un gris del mismo brillo. */
GdkPixbuf *
op_white_balance(GdkPixbuf *p, double r, double g, double b)
{
    guchar lut[3][256];
    double m = (r + g + b) / 3, gain[3];
    int    c, i;

    gain[0] = r > 0.5 ? m / r : 1;
    gain[1] = g > 0.5 ? m / g : 1;
    gain[2] = b > 0.5 ? m / b : 1;
    for (c = 0; c < 3; c++) {
        gain[c] = CLAMP(gain[c], 0.25, 4.0);
        for (i = 0; i < 256; i++)
            lut[c][i] = (guchar)CLAMP((int)(i * gain[c] + 0.5), 0, 255);
    }
    return apply_luts(p, lut);
}

/* "Mundo gris": supone que el promedio de la escena es neutro. Corrige
 * solo el color; el contraste queda igual. */
GdkPixbuf *
op_auto_white_balance(GdkPixbuf *p)
{
    double r, g, b;
    op_mean_rgb(p, 0, 0, gdk_pixbuf_get_width(p), gdk_pixbuf_get_height(p), &r, &g, &b);
    return op_white_balance(p, r, g, b);
}

/* ---------- brillo, contraste, gamma, saturación ---------- */

GdkPixbuf *
op_adjust(GdkPixbuf *p, int bright, int contrast, double gamma, int sat)
{
    GdkPixbuf *out;
    guchar     lut[256];
    double     cf = contrast >= 0 ? 1 + contrast / 100.0 * 2 : 1 + contrast / 100.0;
    double     sf = 1 + sat / 100.0;
    int        w, h, n, rs, x, y, i;
    guchar    *px;

    for (i = 0; i < 256; i++) {
        double v = i / 255.0;
        v = (v - 0.5) * cf + 0.5 + bright / 200.0;
        v = CLAMP(v, 0, 1);
        v = pow(v, 1.0 / CLAMP(gamma, 0.05, 10));
        lut[i] = (guchar)CLAMP((int)(v * 255 + 0.5), 0, 255);
    }
    out = gdk_pixbuf_copy(p);
    w = gdk_pixbuf_get_width(out);
    h = gdk_pixbuf_get_height(out);
    n = gdk_pixbuf_get_n_channels(out);
    rs = gdk_pixbuf_get_rowstride(out);
    px = gdk_pixbuf_get_pixels(out);
    for (y = 0; y < h; y++) {
        guchar *q = px + (gsize)y * rs;
        for (x = 0; x < w; x++, q += n) {
            int r = lut[q[0]], g = lut[q[1]], b = lut[q[2]];
            if (sat != 0) {
                double l = 0.299 * r + 0.587 * g + 0.114 * b;
                r = (int)(l + (r - l) * sf + 0.5);
                g = (int)(l + (g - l) * sf + 0.5);
                b = (int)(l + (b - l) * sf + 0.5);
            }
            q[0] = (guchar)CLAMP(r, 0, 255);
            q[1] = (guchar)CLAMP(g, 0, 255);
            q[2] = (guchar)CLAMP(b, 0, 255);
        }
    }
    return out;
}

/* ---------- desenfoque y enfoque ---------- */

/* Gaussiano separable. Con sigma chico se hace exacto; con sigma grande
 * se aproxima con tres pasadas de caja, que cuestan lo mismo para
 * cualquier radio. Solo toca R, G y B; la transparencia queda igual. */

static void
gauss_line(const guchar *src, guchar *dst, int len, int stride, int n,
           const int *k, int kr)
{
    int i, c, j;
    for (i = 0; i < len; i++) {
        int acc[3] = { 0, 0, 0 };
        if (i >= kr && i + kr < len) {          /* interior: sin bordes */
            const guchar *s = src + (gsize)(i - kr) * stride;
            for (j = 0; j <= 2 * kr; j++, s += stride) {
                acc[0] += k[j] * s[0];
                acc[1] += k[j] * s[1];
                acc[2] += k[j] * s[2];
            }
        } else {
            for (j = -kr; j <= kr; j++) {
                const guchar *s = src + (gsize)CLAMP(i + j, 0, len - 1) * stride;
                for (c = 0; c < 3; c++)
                    acc[c] += k[j + kr] * s[c];
            }
        }
        for (c = 0; c < 3; c++)
            dst[(gsize)i * stride + c] = (guchar)((acc[c] + (1 << 13)) >> 14);
    }
    (void)n;
}

static void
box_line(const guchar *src, guchar *dst, int len, int stride, int r)
{
    int c, i, w = 2 * r + 1;
    for (c = 0; c < 3; c++) {
        int acc = 0;
        for (i = -r - 1; i < r; i++)
            acc += src[(gsize)CLAMP(i, 0, len - 1) * stride + c];
        for (i = 0; i < len; i++) {
            acc += src[(gsize)MIN(i + r, len - 1) * stride + c];
            acc -= src[(gsize)MAX(i - r - 1, 0) * stride + c];
            dst[(gsize)i * stride + c] = (guchar)((acc + w / 2) / w);
        }
    }
}

/* una pasada (horizontal y después vertical) del filtro. La vertical
 * también recorre la memoria por filas, que es mucho más rápido. */
static void
blur_pass(GdkPixbuf *img, guchar *line, gboolean gauss, const int *k, int kr, int box_r)
{
    int     w = gdk_pixbuf_get_width(img), h = gdk_pixbuf_get_height(img);
    int     n = gdk_pixbuf_get_n_channels(img), rs = gdk_pixbuf_get_rowstride(img);
    guchar *px = gdk_pixbuf_get_pixels(img);
    gsize   rowlen = (gsize)w * n;
    guchar *src;
    int     x, y, c;

    for (y = 0; y < h; y++) {
        guchar *row = px + (gsize)y * rs;
        memcpy(line, row, rowlen);
        if (gauss)
            gauss_line(line, row, w, n, n, k, kr);
        else
            box_line(line, row, w, n, box_r);
    }

    /* copia compacta de la imagen para leer mientras se escribe */
    src = g_malloc(rowlen * h);
    for (y = 0; y < h; y++)
        memcpy(src + rowlen * y, px + (gsize)y * rs, rowlen);
    if (gauss) {
        int *acc = g_new(int, rowlen);
        for (y = 0; y < h; y++) {
            guchar *out = px + (gsize)y * rs;
            int     j;
            memset(acc, 0, rowlen * sizeof(int));
            for (j = -kr; j <= kr; j++) {
                const guchar *r = src + rowlen * CLAMP(y + j, 0, h - 1);
                int           kk = k[j + kr];
                for (x = 0; x < w * n; x++)
                    acc[x] += kk * r[x];
            }
            for (x = 0; x < w; x++)
                for (c = 0; c < 3; c++)
                    out[x * n + c] = (guchar)((acc[x * n + c] + (1 << 13)) >> 14);
        }
        g_free(acc);
    } else {
        int *acc = g_new0(int, rowlen), wdt = 2 * box_r + 1, i;
        for (i = -box_r - 1; i < box_r; i++) {
            const guchar *r = src + rowlen * CLAMP(i, 0, h - 1);
            for (x = 0; x < w * n; x++)
                acc[x] += r[x];
        }
        for (y = 0; y < h; y++) {
            const guchar *add = src + rowlen * MIN(y + box_r, h - 1);
            const guchar *sub = src + rowlen * MAX(y - box_r - 1, 0);
            guchar       *out = px + (gsize)y * rs;
            for (x = 0; x < w * n; x++)
                acc[x] += add[x] - sub[x];
            for (x = 0; x < w; x++)
                for (c = 0; c < 3; c++)
                    out[x * n + c] = (guchar)((acc[x * n + c] + wdt / 2) / wdt);
        }
        g_free(acc);
    }
    g_free(src);
}

GdkPixbuf *
op_blur(GdkPixbuf *p, double sigma)
{
    GdkPixbuf *out = gdk_pixbuf_copy(p);
    int        w = gdk_pixbuf_get_width(p), h = gdk_pixbuf_get_height(p);
    int        n = gdk_pixbuf_get_n_channels(p);
    guchar    *buf;

    if (sigma < 0.2)
        return out;
    buf = g_malloc((gsize)MAX(w, h) * n * 2);
    if (sigma <= 2.0) {
        int    kr = (int)ceil(sigma * 3), k[64], i, sum = 0;
        double ws[64], tot = 0;
        kr = MIN(kr, 31);
        for (i = -kr; i <= kr; i++)
            tot += ws[i + kr] = exp(-(i * i) / (2 * sigma * sigma));
        for (i = 0; i <= 2 * kr; i++)
            sum += k[i] = (int)(ws[i] / tot * 16384 + 0.5);
        k[kr] += 16384 - sum;            /* que sume exacto */
        blur_pass(out, buf, TRUE, k, kr, 0);
    } else {
        /* tres cajas equivalen casi a un gaussiano (Wells, 1986) */
        double wi = sqrt(12 * sigma * sigma / 3 + 1);
        int    wl = (int)floor(wi), i;
        if (wl % 2 == 0)
            wl--;
        {
            int wu = wl + 2;
            int m = (int)floor((12 * sigma * sigma - 3 * wl * wl - 12 * wl - 9) / (-4.0 * wl - 4) + 0.5);
            for (i = 0; i < 3; i++)
                blur_pass(out, buf, FALSE, NULL, 0, ((i < m ? wl : wu) - 1) / 2);
        }
    }
    g_free(buf);
    return out;
}

/* Máscara de enfoque: original + cantidad × (original − desenfocada),
 * solo donde la diferencia supera el umbral (así no realza el ruido). */
GdkPixbuf *
op_unsharp(GdkPixbuf *p, double amount, double sigma, int threshold)
{
    GdkPixbuf *blur = op_blur(p, sigma), *out = gdk_pixbuf_copy(p);
    int        w = gdk_pixbuf_get_width(p), h = gdk_pixbuf_get_height(p);
    int        n = gdk_pixbuf_get_n_channels(p);
    int        rs = gdk_pixbuf_get_rowstride(out), rb = gdk_pixbuf_get_rowstride(blur);
    guchar    *po = gdk_pixbuf_get_pixels(out), *pb = gdk_pixbuf_get_pixels(blur);
    int        x, y, c, a = (int)(amount * 256 + 0.5);

    for (y = 0; y < h; y++) {
        guchar *q = po + (gsize)y * rs, *s = pb + (gsize)y * rb;
        for (x = 0; x < w; x++, q += n, s += n) {
            for (c = 0; c < 3; c++) {
                int d = q[c] - s[c];
                if (ABS(d) > threshold) {
                    int v = q[c] + ((d * a) >> 8);
                    q[c] = (guchar)CLAMP(v, 0, 255);
                }
            }
        }
    }
    g_object_unref(blur);
    return out;
}
