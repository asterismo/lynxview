/* fileio.c - cargar y guardar imágenes, listar la carpeta, precarga
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 * Licencia: GNU GPL v3 o posterior. Ver COPYING.
 */
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
#include <glib/gstdio.h>
#include "lynxview.h"

/* ---------- formatos ---------- */

static GHashTable *ext_table;   /* extensión en minúscula -> formato */

static void
init_formats(void)
{
    GSList *list, *l;
    if (ext_table)
        return;
    ext_table = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    list = gdk_pixbuf_get_formats();
    for (l = list; l; l = l->next) {
        GdkPixbufFormat *f = l->data;
        char           **exts = gdk_pixbuf_format_get_extensions(f);
        int              i;
        if (gdk_pixbuf_format_is_disabled(f)) {
            g_strfreev(exts);
            continue;
        }
        for (i = 0; exts && exts[i]; i++)
            g_hash_table_insert(ext_table, g_ascii_strdown(exts[i], -1), f);
        g_strfreev(exts);
    }
    g_slist_free(list);
}

static char *
ext_of(const char *name)
{
    const char *dot = strrchr(name, '.');
    if (!dot || dot == name || strchr(dot, '/'))
        return NULL;
    return g_ascii_strdown(dot + 1, -1);
}

gboolean
is_image_name(const char *name)
{
    char    *e;
    gboolean ok;

    init_formats();
    if (name[0] == '.')
        return FALSE;
    e = ext_of(name);
    ok = e && g_hash_table_lookup(ext_table, e) != NULL;
    g_free(e);
    return ok;
}

static GdkPixbufFormat *
find_format(const char *format)
{
    GSList          *list = gdk_pixbuf_get_formats(), *l;
    GdkPixbufFormat *found = NULL;

    for (l = list; l && format; l = l->next) {
        char *n = gdk_pixbuf_format_get_name(l->data);
        if (g_str_equal(n, format))
            found = l->data;
        g_free(n);
        if (found)
            break;
    }
    g_slist_free(list);
    return found;
}

gboolean
format_is_writable(const char *format)
{
    GdkPixbufFormat *f = find_format(format);
    return f && gdk_pixbuf_format_is_writable(f);
}

const char *
format_for_filename(const char *name)
{
    static char      buf[32];
    GdkPixbufFormat *f;
    char            *e = ext_of(name), *n;

    init_formats();
    f = e ? g_hash_table_lookup(ext_table, e) : NULL;
    g_free(e);
    if (!f || !gdk_pixbuf_format_is_writable(f))
        return NULL;
    n = gdk_pixbuf_format_get_name(f);
    g_strlcpy(buf, n, sizeof buf);
    g_free(n);
    return buf;
}

const char *
format_default_ext(const char *format)
{
    static char      buf[16];
    GdkPixbufFormat *f = find_format(format);
    char           **exts;

    if (!f)
        return "png";
    if (g_str_equal(format, "jpeg"))
        return "jpg";
    exts = gdk_pixbuf_format_get_extensions(f);
    g_strlcpy(buf, exts && exts[0] ? exts[0] : "png", sizeof buf);
    g_strfreev(exts);
    return buf;
}

char *
format_display_name(const char *format)
{
    return format ? g_ascii_strup(format, -1) : g_strdup("—");
}

/* ---------- cargar ---------- */

void
loaded_image_clear(LoadedImage *li)
{
    if (li->pix)
        g_object_unref(li->pix);
    g_free(li->format);
    g_free(li->icc);
    memset(li, 0, sizeof *li);
}

gboolean
image_load(const char *path, LoadedImage *li, GError **err)
{
    GdkPixbuf       *raw, *pix;
    GdkPixbufFormat *f;
    const char      *icc;
    GStatBuf         st;

    memset(li, 0, sizeof *li);
    raw = gdk_pixbuf_new_from_file(path, err);
    if (!raw)
        return FALSE;
    icc = gdk_pixbuf_get_option(raw, "icc-profile");
    li->icc = g_strdup(icc);
    /* respeta la orientación EXIF de las fotos de cámara y celular */
    pix = gdk_pixbuf_apply_embedded_orientation(raw);
    g_object_unref(raw);
    li->pix = pix;
    f = gdk_pixbuf_get_file_info(path, NULL, NULL);
    li->format = f ? gdk_pixbuf_format_get_name(f) : NULL;
    li->size = g_stat(path, &st) == 0 ? (gint64)st.st_size : 0;
    return TRUE;
}

/* ---------- guardar ---------- */

static GdkPixbuf *
flatten(GdkPixbuf *p)
{
    int w = gdk_pixbuf_get_width(p), h = gdk_pixbuf_get_height(p);
    GdkPixbuf *out = gdk_pixbuf_new(GDK_COLORSPACE_RGB, FALSE, 8, w, h);
    gdk_pixbuf_fill(out, 0xffffffff);
    gdk_pixbuf_composite(p, out, 0, 0, w, h, 0, 0, 1, 1, GDK_INTERP_NEAREST, 255);
    return out;
}

/* Escribe en un temporal de la misma carpeta y lo renombra encima:
 * si algo falla a mitad de camino, el original queda intacto. */
gboolean
image_save(GdkPixbuf *p, const char *path, const char *format,
           const char *icc, int quality, GError **err)
{
    char      *dir = g_path_get_dirname(path);
    char      *base = g_path_get_basename(path);
    char      *tmpl = g_strdup_printf("%s/.%s.lynxtmp-XXXXXX", dir, base);
    char      *keys[3], *vals[3], qbuf[8];
    int        nk = 0, fd;
    GdkPixbuf *src = p;
    gboolean   ok = FALSE;
    GStatBuf   st;
    mode_t     mode, um;

    if (gdk_pixbuf_get_has_alpha(p) &&
        (g_str_equal(format, "jpeg") || g_str_equal(format, "bmp")))
        src = flatten(p);
    if (g_str_equal(format, "jpeg")) {
        g_snprintf(qbuf, sizeof qbuf, "%d", CLAMP(quality, 1, 100));
        keys[nk] = "quality";
        vals[nk++] = qbuf;
    }
    if (icc && (g_str_equal(format, "jpeg") || g_str_equal(format, "png") ||
                g_str_equal(format, "tiff"))) {
        keys[nk] = "icc-profile";
        vals[nk++] = (char *)icc;
    }
    keys[nk] = vals[nk] = NULL;

    fd = g_mkstemp(tmpl);
    if (fd < 0) {
        g_set_error(err, G_FILE_ERROR, g_file_error_from_errno(errno),
                    _("Cannot write to %s: %s"), dir, g_strerror(errno));
        goto out;
    }
    close(fd);
    if (!gdk_pixbuf_savev(src, tmpl, format, keys, vals, err)) {
        g_unlink(tmpl);
        goto out;
    }
    if (g_stat(path, &st) == 0) {
        mode = st.st_mode & 07777;
    } else {
        um = umask(0);
        umask(um);
        mode = 0666 & ~um;
    }
    g_chmod(tmpl, mode);
    if (g_rename(tmpl, path) != 0) {
        g_set_error(err, G_FILE_ERROR, g_file_error_from_errno(errno),
                    _("Could not replace %s: %s"), path, g_strerror(errno));
        g_unlink(tmpl);
        goto out;
    }
    ok = TRUE;
out:
    if (src != p)
        g_object_unref(src);
    g_free(tmpl);
    g_free(base);
    g_free(dir);
    return ok;
}

/* ---------- carpeta: solo nombres ---------- */

gint64
dir_mtime(const char *dir)
{
    GStatBuf st;
    return g_stat(dir, &st) == 0 ? (gint64)st.st_mtime : -1;
}

typedef struct { FileEntry e; char *key; } SortItem;

static int
cmp_name(const void *a, const void *b)
{
    return strcmp(((const SortItem *)a)->key, ((const SortItem *)b)->key);
}

static int
cmp_date(const void *a, const void *b)
{
    const SortItem *x = a, *y = b;
    if (x->e.mtime != y->e.mtime)
        return x->e.mtime > y->e.mtime ? -1 : 1;   /* recientes primero */
    return strcmp(x->key, y->key);
}

void
free_entries(FileEntry *e, int n)
{
    int i;
    for (i = 0; e && i < n; i++)
        g_free(e[i].name);
    g_free(e);
}

/* Lee solo nombres, fecha y tamaño: ninguna imagen se abre acá. */
FileEntry *
list_images(const char *dir, int sort, int *n, gint64 *mtime)
{
    GDir       *d = g_dir_open(dir, 0, NULL);
    GArray     *arr = g_array_new(FALSE, FALSE, sizeof(SortItem));
    const char *name;
    FileEntry  *out;
    guint       i;

    *mtime = dir_mtime(dir);
    if (d) {
        while ((name = g_dir_read_name(d))) {
            char    *full, *utf;
            GStatBuf st;
            SortItem it;
            if (!is_image_name(name))
                continue;
            full = g_build_filename(dir, name, NULL);
            if (g_stat(full, &st) != 0 || !S_ISREG(st.st_mode)) {
                g_free(full);
                continue;
            }
            g_free(full);
            utf = g_filename_display_name(name);
            it.e.name = g_strdup(name);
            it.e.mtime = st.st_mtime;
            it.e.size = st.st_size;
            it.key = g_utf8_collate_key_for_filename(utf, -1);
            g_free(utf);
            g_array_append_val(arr, it);
        }
        g_dir_close(d);
    }
    qsort(arr->data, arr->len, sizeof(SortItem), sort == SORT_NAME ? cmp_name : cmp_date);
    out = g_new0(FileEntry, arr->len + 1);
    for (i = 0; i < arr->len; i++) {
        SortItem *it = &g_array_index(arr, SortItem, i);
        out[i] = it->e;
        g_free(it->key);
    }
    *n = arr->len;
    g_array_free(arr, TRUE);
    return out;
}

/* ---------- precarga de la imagen siguiente, en un hilo ---------- */

struct _Preload {
    GMutex      lock;
    gint        refs;
    gboolean    running;
    char       *want;       /* lo que conviene tener listo */
    char       *have_path;  /* lo que ya está cargado en li */
    LoadedImage li;
};

static void
preload_unref(Preload *pre)
{
    if (!g_atomic_int_dec_and_test(&pre->refs))
        return;
    g_free(pre->want);
    g_free(pre->have_path);
    loaded_image_clear(&pre->li);
    g_mutex_clear(&pre->lock);
    g_free(pre);
}

Preload *
preload_new(void)
{
    Preload *pre = g_new0(Preload, 1);
    g_mutex_init(&pre->lock);
    pre->refs = 1;
    return pre;
}

void
preload_free(Preload *pre)
{
    g_mutex_lock(&pre->lock);
    g_free(pre->want);
    pre->want = NULL;
    g_free(pre->have_path);
    pre->have_path = NULL;
    loaded_image_clear(&pre->li);
    g_mutex_unlock(&pre->lock);
    preload_unref(pre);
}

static gpointer
preload_thread(gpointer data)
{
    Preload *pre = data;

    for (;;) {
        LoadedImage li;
        char       *path;
        gboolean    ok;

        g_mutex_lock(&pre->lock);
        if (!pre->want || (pre->have_path && g_str_equal(pre->have_path, pre->want))) {
            pre->running = FALSE;
            g_mutex_unlock(&pre->lock);
            break;
        }
        path = g_strdup(pre->want);
        g_mutex_unlock(&pre->lock);

        ok = image_load(path, &li, NULL);

        g_mutex_lock(&pre->lock);
        if (ok && pre->want && g_str_equal(pre->want, path)) {
            loaded_image_clear(&pre->li);
            g_free(pre->have_path);
            pre->li = li;
            pre->have_path = path;
            path = NULL;
            ok = FALSE;
        } else if (!ok && pre->want && g_str_equal(pre->want, path)) {
            g_free(pre->want);          /* no se pudo: no reintentar */
            pre->want = NULL;
        }
        g_mutex_unlock(&pre->lock);
        if (ok)
            loaded_image_clear(&li);
        g_free(path);
    }
    preload_unref(pre);
    return NULL;
}

void
preload_start(Preload *pre, const char *path)
{
    GThread *t;

    g_mutex_lock(&pre->lock);
    if (pre->want && g_str_equal(pre->want, path)) {
        g_mutex_unlock(&pre->lock);
        return;
    }
    g_free(pre->want);
    pre->want = g_strdup(path);
    if (!pre->running) {
        pre->running = TRUE;
        g_atomic_int_inc(&pre->refs);
        t = g_thread_new("lynx-preload", preload_thread, pre);
        g_thread_unref(t);
    }
    g_mutex_unlock(&pre->lock);
}

gboolean
preload_take(Preload *pre, const char *path, LoadedImage *li)
{
    gboolean ok = FALSE;

    g_mutex_lock(&pre->lock);
    if (pre->have_path && g_str_equal(pre->have_path, path)) {
        *li = pre->li;
        memset(&pre->li, 0, sizeof pre->li);
        g_free(pre->have_path);
        pre->have_path = NULL;
        ok = TRUE;
    }
    if (pre->want && g_str_equal(pre->want, path)) {
        g_free(pre->want);
        pre->want = NULL;
    }
    g_mutex_unlock(&pre->lock);
    return ok;
}

void
preload_forget(Preload *pre, const char *path)
{
    LoadedImage li;
    if (preload_take(pre, path, &li))
        loaded_image_clear(&li);
}
