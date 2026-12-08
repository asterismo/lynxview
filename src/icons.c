/* icons.c - íconos propios para lo que GTK2 no trae de stock (rotar,
 * voltear, recortar…). Se dibujan con cairo en cada tamaño que pide
 * el tema, así salen nítidos en el menú (16 px) y en la barra (24 px).
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 * Licencia: GNU GPL v3 o posterior. Ver COPYING.
 */
#include <math.h>
#include "lynxview.h"

typedef void (*DrawFn)(cairo_t *cr);

static void
rgb(cairo_t *cr, guint32 c)
{
    cairo_set_source_rgb(cr, ((c >> 16) & 255) / 255.0, ((c >> 8) & 255) / 255.0,
                         (c & 255) / 255.0);
}

#define INK 0x3A3D52   /* un poco más claro que el fondo de la familia */

/* Flecha circular antihoraria con una "foto" en el medio */
static void
draw_rotate_left(cairo_t *cr)
{
    double cx = 12, cy = 13, r = 8;
    rgb(cr, INK);
    cairo_rectangle(cr, 8.5, 9.5, 7, 7);
    cairo_fill(cr);
    rgb(cr, LYNX_ORANGE);
    cairo_set_line_width(cr, 2.2);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_arc(cr, cx, cy, r, -M_PI / 2 + 0.25, M_PI * 1.12);
    cairo_stroke(cr);
    cairo_move_to(cr, cx - 4.5, cy - r);
    cairo_line_to(cr, cx + 1.2, cy - r - 4);
    cairo_line_to(cr, cx + 1.2, cy - r + 4);
    cairo_close_path(cr);
    cairo_fill(cr);
}

static void
draw_rotate_right(cairo_t *cr)
{
    cairo_translate(cr, 24, 0);
    cairo_scale(cr, -1, 1);
    draw_rotate_left(cr);
}

static void
draw_flip_h(cairo_t *cr)
{
    double dash[] = { 2, 1.6 };
    rgb(cr, INK);
    cairo_move_to(cr, 10, 5);
    cairo_line_to(cr, 10, 19);
    cairo_line_to(cr, 2.5, 19);
    cairo_close_path(cr);
    cairo_fill(cr);
    cairo_set_line_width(cr, 1.5);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_move_to(cr, 14, 5);
    cairo_line_to(cr, 14, 19);
    cairo_line_to(cr, 21.5, 19);
    cairo_close_path(cr);
    cairo_stroke(cr);
    rgb(cr, LYNX_ORANGE);
    cairo_set_line_width(cr, 1.6);
    cairo_set_dash(cr, dash, 2, 0);
    cairo_move_to(cr, 12, 2);
    cairo_line_to(cr, 12, 22);
    cairo_stroke(cr);
}

static void
draw_flip_v(cairo_t *cr)
{
    cairo_translate(cr, 12, 12);
    cairo_rotate(cr, M_PI / 2);
    cairo_scale(cr, 1, -1);
    cairo_translate(cr, -12, -12);
    draw_flip_h(cr);
}

static void
draw_crop(cairo_t *cr)
{
    cairo_set_line_width(cr, 2.6);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_SQUARE);
    rgb(cr, INK);
    cairo_move_to(cr, 7, 2.5);
    cairo_line_to(cr, 7, 17);
    cairo_line_to(cr, 21.5, 17);
    cairo_stroke(cr);
    rgb(cr, LYNX_ORANGE);
    cairo_move_to(cr, 2.5, 7);
    cairo_line_to(cr, 17, 7);
    cairo_line_to(cr, 17, 21.5);
    cairo_stroke(cr);
}

static void
draw_resize(cairo_t *cr)
{
    double dash[] = { 2, 1.5 };
    rgb(cr, INK);
    cairo_set_line_width(cr, 1.4);
    cairo_set_dash(cr, dash, 2, 0);
    cairo_rectangle(cr, 3.5, 3.5, 17, 17);
    cairo_stroke(cr);
    cairo_set_dash(cr, NULL, 0, 0);
    rgb(cr, LYNX_ORANGE);
    cairo_rectangle(cr, 3, 12.5, 8.5, 8.5);
    cairo_fill(cr);
    rgb(cr, INK);
    cairo_set_line_width(cr, 2);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(cr, 12.5, 11.5);
    cairo_line_to(cr, 18.5, 5.5);
    cairo_move_to(cr, 13.5, 5.5);
    cairo_line_to(cr, 18.5, 5.5);
    cairo_line_to(cr, 18.5, 10.5);
    cairo_stroke(cr);
}

static void
sparkle(cairo_t *cr, double x, double y, double s)
{
    cairo_move_to(cr, x, y - s);
    cairo_line_to(cr, x + s * .3, y - s * .3);
    cairo_line_to(cr, x + s, y);
    cairo_line_to(cr, x + s * .3, y + s * .3);
    cairo_line_to(cr, x, y + s);
    cairo_line_to(cr, x - s * .3, y + s * .3);
    cairo_line_to(cr, x - s, y);
    cairo_line_to(cr, x - s * .3, y - s * .3);
    cairo_close_path(cr);
    cairo_fill(cr);
}

/* varita mágica con chispas de tres colores */
static void
draw_autocolor(cairo_t *cr)
{
    rgb(cr, INK);
    cairo_set_line_width(cr, 2.6);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(cr, 3.5, 20.5);
    cairo_line_to(cr, 13, 11);
    cairo_stroke(cr);
    rgb(cr, LYNX_ORANGE);
    sparkle(cr, 16.5, 7.5, 5);
    rgb(cr, LYNX_RED);
    sparkle(cr, 21, 14, 2.6);
    rgb(cr, LYNX_BLUE);
    sparkle(cr, 9.5, 3.5, 2.6);
}

/* histograma con flechas que lo estiran */
static void
draw_autolevels(cairo_t *cr)
{
    static const double hgt[5] = { 4, 9, 13, 8, 5 };
    int i;
    rgb(cr, INK);
    for (i = 0; i < 5; i++)
        cairo_rectangle(cr, 5 + i * 3, 16 - hgt[i], 2.4, hgt[i]);
    cairo_fill(cr);
    rgb(cr, LYNX_ORANGE);
    cairo_set_line_width(cr, 1.8);
    cairo_move_to(cr, 3, 20);
    cairo_line_to(cr, 21, 20);
    cairo_stroke(cr);
    cairo_move_to(cr, 1, 20);
    cairo_line_to(cr, 4.5, 17.5);
    cairo_line_to(cr, 4.5, 22.5);
    cairo_close_path(cr);
    cairo_move_to(cr, 23, 20);
    cairo_line_to(cr, 19.5, 17.5);
    cairo_line_to(cr, 19.5, 22.5);
    cairo_close_path(cr);
    cairo_fill(cr);
}

static void
draw_gray(cairo_t *cr)
{
    cairo_arc(cr, 12, 12, 8.5, 0, 2 * M_PI);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_fill_preserve(cr);
    rgb(cr, INK);
    cairo_set_line_width(cr, 1.5);
    cairo_stroke(cr);
    cairo_arc(cr, 12, 12, 8.5, M_PI / 2, M_PI * 1.5);
    cairo_close_path(cr);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 0.55, 0.55, 0.58);
    cairo_rectangle(cr, 12, 9, 4, 6);
    cairo_fill(cr);
}

static void
draw_negative(cairo_t *cr)
{
    rgb(cr, INK);
    cairo_set_line_width(cr, 1.5);
    cairo_rectangle(cr, 3.75, 4.75, 16.5, 14.5);
    cairo_stroke(cr);
    cairo_rectangle(cr, 4, 5, 8, 14);
    cairo_fill(cr);
    rgb(cr, LYNX_ORANGE);
    cairo_arc(cr, 8, 12, 2.6, 0, 2 * M_PI);
    cairo_fill(cr);
    rgb(cr, LYNX_BLUE);
    cairo_arc(cr, 16, 12, 2.6, 0, 2 * M_PI);
    cairo_fill(cr);
}

static void
draw_select_all(cairo_t *cr)
{
    double dash[] = { 2, 1.6 };
    rgb(cr, INK);
    cairo_set_line_width(cr, 1.4);
    cairo_set_dash(cr, dash, 2, 0);
    cairo_rectangle(cr, 3.5, 5.5, 17, 13);
    cairo_stroke(cr);
    cairo_set_dash(cr, NULL, 0, 0);
    rgb(cr, LYNX_ORANGE);
    cairo_rectangle(cr, 2, 4, 3.5, 3.5);
    cairo_rectangle(cr, 18.5, 4, 3.5, 3.5);
    cairo_rectangle(cr, 2, 16.5, 3.5, 3.5);
    cairo_rectangle(cr, 18.5, 16.5, 3.5, 3.5);
    cairo_fill(cr);
}

/* mitad azul y mitad naranja, con el gris neutro al medio */
static void
draw_wb_base(cairo_t *cr)
{
    cairo_rectangle(cr, 3, 6, 8, 13);
    rgb(cr, LYNX_BLUE);
    cairo_fill(cr);
    cairo_rectangle(cr, 13, 6, 8, 13);
    rgb(cr, LYNX_ORANGE);
    cairo_fill(cr);
    cairo_rectangle(cr, 10, 4, 4, 17);
    cairo_set_source_rgb(cr, 0.86, 0.87, 0.9);
    cairo_fill_preserve(cr);
    rgb(cr, INK);
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);
}

static void
draw_wb_auto(cairo_t *cr)
{
    draw_wb_base(cr);
    cairo_set_source_rgb(cr, 1, 1, 1);
    sparkle(cr, 19.5, 5.5, 4.5);
    rgb(cr, INK);
    sparkle(cr, 19.5, 5.5, 2.2);
}

/* gotero */
static void
draw_wb_pick(cairo_t *cr)
{
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    rgb(cr, INK);
    cairo_set_line_width(cr, 5);
    cairo_move_to(cr, 15, 9);
    cairo_line_to(cr, 19.5, 4.5);
    cairo_stroke(cr);
    cairo_set_line_width(cr, 2.6);
    cairo_move_to(cr, 12, 7);
    cairo_line_to(cr, 17, 12);
    cairo_stroke(cr);
    cairo_set_line_width(cr, 3);
    rgb(cr, LYNX_ORANGE);
    cairo_move_to(cr, 14, 10);
    cairo_line_to(cr, 5, 19);
    cairo_stroke(cr);
    cairo_arc(cr, 4.5, 19.5, 2, 0, 2 * M_PI);
    cairo_set_source_rgb(cr, 0.86, 0.87, 0.9);
    cairo_fill_preserve(cr);
    rgb(cr, INK);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);
}

/* triángulo con un borde nítido y otro difuso */
static void
draw_sharpen(cairo_t *cr)
{
    cairo_move_to(cr, 12, 3);
    cairo_line_to(cr, 21.5, 20.5);
    cairo_line_to(cr, 2.5, 20.5);
    cairo_close_path(cr);
    rgb(cr, INK);
    cairo_fill(cr);
    cairo_move_to(cr, 12, 3);
    cairo_line_to(cr, 21.5, 20.5);
    cairo_line_to(cr, 12, 20.5);
    cairo_close_path(cr);
    rgb(cr, LYNX_ORANGE);
    cairo_fill(cr);
}

/* gota con aureolas */
static void
draw_blur(cairo_t *cr)
{
    int i;
    for (i = 3; i >= 1; i--) {
        cairo_arc(cr, 12, 14, 3.2 + i * 2.2, 0, 2 * M_PI);
        cairo_set_source_rgba(cr, 0x45 / 255.0, 0x7B / 255.0, 0x9D / 255.0, 0.18 + 0.08 * (3 - i));
        cairo_fill(cr);
    }
    cairo_move_to(cr, 12, 6);
    cairo_curve_to(cr, 12, 6, 7.5, 12, 7.5, 15);
    cairo_curve_to(cr, 7.5, 18, 9.5, 19.5, 12, 19.5);
    cairo_curve_to(cr, 14.5, 19.5, 16.5, 18, 16.5, 15);
    cairo_curve_to(cr, 16.5, 12, 12, 6, 12, 6);
    rgb(cr, LYNX_BLUE);
    cairo_fill(cr);
}

/* sol: brillo y contraste */
static void
draw_adjust(cairo_t *cr)
{
    int i;
    rgb(cr, LYNX_ORANGE);
    cairo_set_line_width(cr, 2);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    for (i = 0; i < 8; i++) {
        double a = i * M_PI / 4;
        cairo_move_to(cr, 12 + cos(a) * 8, 12 + sin(a) * 8);
        cairo_line_to(cr, 12 + cos(a) * 10.5, 12 + sin(a) * 10.5);
    }
    cairo_stroke(cr);
    cairo_arc(cr, 12, 12, 6, 0, 2 * M_PI);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_fill_preserve(cr);
    rgb(cr, INK);
    cairo_set_line_width(cr, 1.4);
    cairo_stroke(cr);
    cairo_arc(cr, 12, 12, 6, M_PI / 2, M_PI * 1.5);
    cairo_close_path(cr);
    cairo_fill(cr);
}

static GdkPixbuf *
render(DrawFn fn, int size)
{
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, size, size);
    cairo_t         *cr = cairo_create(s);
    GdkPixbuf       *pb;
    guchar          *src, *dst;
    int              ss, ds, x, y;

    cairo_scale(cr, size / 24.0, size / 24.0);
    fn(cr);
    cairo_destroy(cr);
    cairo_surface_flush(s);

    /* ARGB premultiplicado (cairo) -> RGBA (gdk-pixbuf) */
    pb = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, size, size);
    src = cairo_image_surface_get_data(s);
    ss = cairo_image_surface_get_stride(s);
    dst = gdk_pixbuf_get_pixels(pb);
    ds = gdk_pixbuf_get_rowstride(pb);
    for (y = 0; y < size; y++) {
        guint32 *in = (guint32 *)(src + (gsize)y * ss);
        guchar  *out = dst + (gsize)y * ds;
        for (x = 0; x < size; x++, out += 4) {
            guint32 p = in[x];
            guint   a = p >> 24;
            if (a == 0) {
                out[0] = out[1] = out[2] = out[3] = 0;
                continue;
            }
            out[0] = (((p >> 16) & 255) * 255 + a / 2) / a;
            out[1] = (((p >> 8) & 255) * 255 + a / 2) / a;
            out[2] = ((p & 255) * 255 + a / 2) / a;
            out[3] = a;
        }
    }
    cairo_surface_destroy(s);
    return pb;
}

/* disquete: cuerpo con la esquina cortada, etiqueta y obturador */
static void
floppy(cairo_t *cr, double x, double y, double s, guint32 body)
{
    rgb(cr, body);
    cairo_move_to(cr, x, y);
    cairo_line_to(cr, x + s * 0.78, y);
    cairo_line_to(cr, x + s, y + s * 0.22);
    cairo_line_to(cr, x + s, y + s);
    cairo_line_to(cr, x, y + s);
    cairo_close_path(cr);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);
    cairo_rectangle(cr, x + s * 0.2, y + s * 0.56, s * 0.6, s * 0.36);
    cairo_fill(cr);
    rgb(cr, 0xC8CCD6);
    cairo_rectangle(cr, x + s * 0.24, y + s * 0.06, s * 0.42, s * 0.28);
    cairo_fill(cr);
}

/* guardar todo: dos disquetes, uno delante del otro */
static void
draw_save_all(cairo_t *cr)
{
    floppy(cr, 1.5, 1.5, 14, INK);
    floppy(cr, 8.5, 8.5, 14, LYNX_BLUE);
}

void
icons_register(void)
{
    static const struct { const char *id; DrawFn fn; } icons[] = {
        { LYNX_STOCK_ROTATE_LEFT,  draw_rotate_left },
        { LYNX_STOCK_ROTATE_RIGHT, draw_rotate_right },
        { LYNX_STOCK_FLIP_H,       draw_flip_h },
        { LYNX_STOCK_FLIP_V,       draw_flip_v },
        { LYNX_STOCK_CROP,         draw_crop },
        { LYNX_STOCK_RESIZE,       draw_resize },
        { LYNX_STOCK_AUTOCOLOR,    draw_autocolor },
        { LYNX_STOCK_AUTOLEVELS,   draw_autolevels },
        { LYNX_STOCK_GRAY,         draw_gray },
        { LYNX_STOCK_NEGATIVE,     draw_negative },
        { LYNX_STOCK_SELECT_ALL,   draw_select_all },
        { LYNX_STOCK_WB_AUTO,      draw_wb_auto },
        { LYNX_STOCK_WB_PICK,      draw_wb_pick },
        { LYNX_STOCK_SHARPEN,      draw_sharpen },
        { LYNX_STOCK_BLUR,         draw_blur },
        { LYNX_STOCK_ADJUST,       draw_adjust },
        { LYNX_STOCK_SAVE_ALL,     draw_save_all },
    };
    static const GtkIconSize sizes[] = {
        GTK_ICON_SIZE_MENU, GTK_ICON_SIZE_SMALL_TOOLBAR, GTK_ICON_SIZE_LARGE_TOOLBAR,
        GTK_ICON_SIZE_BUTTON, GTK_ICON_SIZE_DND, GTK_ICON_SIZE_DIALOG
    };
    GtkIconFactory *fac = gtk_icon_factory_new();
    guint           i, j;

    for (i = 0; i < G_N_ELEMENTS(icons); i++) {
        GtkIconSet    *set = gtk_icon_set_new();
        GtkIconSource *src;
        GdkPixbuf     *pb;
        int            w, h;

        for (j = 0; j < G_N_ELEMENTS(sizes); j++) {
            if (!gtk_icon_size_lookup(sizes[j], &w, &h))
                continue;
            pb = render(icons[i].fn, MIN(w, h));
            src = gtk_icon_source_new();
            gtk_icon_source_set_pixbuf(src, pb);
            gtk_icon_source_set_size(src, sizes[j]);
            gtk_icon_source_set_size_wildcarded(src, FALSE);
            gtk_icon_set_add_source(set, src);
            gtk_icon_source_free(src);
            g_object_unref(pb);
        }
        /* comodín para cualquier otro tamaño */
        pb = render(icons[i].fn, 48);
        src = gtk_icon_source_new();
        gtk_icon_source_set_pixbuf(src, pb);
        gtk_icon_set_add_source(set, src);
        gtk_icon_source_free(src);
        g_object_unref(pb);

        gtk_icon_factory_add(fac, icons[i].id, set);
        gtk_icon_set_unref(set);
    }
    gtk_icon_factory_add_default(fac);
    g_object_unref(fac);
}
