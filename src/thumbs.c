/* thumbs.c - miniaturas para la barra lateral
 *
 * Un solo hilo de trabajo que atiende primero lo que está a la vista.
 * Usa el caché estándar de freedesktop (~/.cache/thumbnails/normal), el
 * mismo que Thunar, Nautilus o GIMP: lo que ya generaron ellos se reusa
 * sin abrir la imagen, y lo que genera LynxView les sirve a ellos.
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 * Licencia: GNU GPL v3 o posterior. Ver COPYING.
 */
#include <string.h>
#include <glib/gstdio.h>
#include "lynxview.h"

#define CACHE_SIZE 128      /* tamaño "normal" de la especificación */

struct _Thumbs {
    GMutex   lock;
    GCond    cond;
    GQueue   jobs;
    gint     refs;
    gboolean quit;
    GThread *thread;
    void   (*deliver)(gpointer data, const char *path, GdkPixbuf *pix);
    gpointer data;
};

typedef struct {
    char  *path;
    gint64 mtime;
} Job;

typedef struct {
    Thumbs    *t;
    char      *path;
    GdkPixbuf *pix;
} Result;

static void
thumbs_unref(Thumbs *t)
{
    if (!g_atomic_int_dec_and_test(&t->refs))
        return;
    g_mutex_clear(&t->lock);
    g_cond_clear(&t->cond);
    g_free(t);
}

static void
job_free(gpointer p)
{
    Job *j = p;
    g_free(j->path);
    g_free(j);
}

static char *
cache_dir(void)
{
    return g_build_filename(g_get_user_cache_dir(), "thumbnails", "normal", NULL);
}

static void
save_cache(GdkPixbuf *p, const char *file, const char *uri, gint64 mtime)
{
    char *dir = g_path_get_dirname(file);
    char *tmp = g_strdup_printf("%s.lynx-%u", file, g_random_int());
    char *mt = g_strdup_printf("%" G_GINT64_FORMAT, mtime);
    char *keys[] = { "tEXt::Thumb::URI", "tEXt::Thumb::MTime", "tEXt::Software", NULL };
    char *vals[] = { (char *)uri, mt, LYNX_NAME, NULL };

    g_mkdir_with_parents(dir, 0700);
    if (gdk_pixbuf_savev(p, tmp, "png", keys, vals, NULL)) {
        g_chmod(tmp, 0600);
        if (g_rename(tmp, file) != 0)
            g_unlink(tmp);
    } else {
        g_unlink(tmp);
    }
    g_free(mt);
    g_free(tmp);
    g_free(dir);
}

/* Devuelve la miniatura ya achicada a THUMB_SIZE, o NULL. */
static GdkPixbuf *
make_thumb(const char *path, gint64 mtime)
{
    char      *uri = g_filename_to_uri(path, NULL, NULL);
    char      *md5, *name, *cdir, *file;
    GdkPixbuf *big = NULL, *out = NULL;
    int        w, h, tw, th;

    if (!uri)
        return NULL;
    md5 = g_compute_checksum_for_string(G_CHECKSUM_MD5, uri, -1);
    name = g_strconcat(md5, ".png", NULL);
    cdir = cache_dir();
    file = g_build_filename(cdir, name, NULL);

    /* 1. ¿ya la hizo alguien? (y sigue al día) */
    if (g_file_test(file, G_FILE_TEST_EXISTS)) {
        big = gdk_pixbuf_new_from_file(file, NULL);
        if (big) {
            const char *m = gdk_pixbuf_get_option(big, "tEXt::Thumb::MTime");
            if (!m || g_ascii_strtoll(m, NULL, 10) != mtime) {
                g_object_unref(big);
                big = NULL;
            }
        }
    }
    /* 2. generarla. Los JPEG se decodifican directo a escala reducida,
     *    sin cargar la foto entera. */
    if (!big && gdk_pixbuf_get_file_info(path, &w, &h)) {
        GdkPixbuf *raw;
        if (w <= CACHE_SIZE && h <= CACHE_SIZE)
            raw = gdk_pixbuf_new_from_file(path, NULL);
        else
            raw = gdk_pixbuf_new_from_file_at_size(path, CACHE_SIZE, CACHE_SIZE, NULL);
        if (raw) {
            big = gdk_pixbuf_apply_embedded_orientation(raw);
            g_object_unref(raw);
            if (!g_str_has_prefix(path, cdir))   /* no miniaturas de miniaturas */
                save_cache(big, file, uri, mtime);
        }
    }
    if (big) {
        w = gdk_pixbuf_get_width(big);
        h = gdk_pixbuf_get_height(big);
        if (w >= h) {
            tw = MIN(w, THUMB_SIZE);
            th = MAX(1, h * tw / w);
        } else {
            th = MIN(h, THUMB_SIZE);
            tw = MAX(1, w * th / h);
        }
        out = gdk_pixbuf_scale_simple(big, tw, th, GDK_INTERP_BILINEAR);
        g_object_unref(big);
    }
    g_free(file);
    g_free(cdir);
    g_free(name);
    g_free(md5);
    g_free(uri);
    return out;
}

static gboolean
deliver_idle(gpointer data)
{
    Result *r = data;
    if (r->t->deliver)            /* NULL si la ventana ya se cerró */
        r->t->deliver(r->t->data, r->path, r->pix);
    if (r->pix)
        g_object_unref(r->pix);
    g_free(r->path);
    thumbs_unref(r->t);
    g_free(r);
    return FALSE;
}

static gpointer
worker(gpointer data)
{
    Thumbs *t = data;

    for (;;) {
        Job    *j;
        Result *r;

        g_mutex_lock(&t->lock);
        while (!t->quit && g_queue_is_empty(&t->jobs))
            g_cond_wait(&t->cond, &t->lock);
        if (t->quit) {
            g_mutex_unlock(&t->lock);
            break;
        }
        j = g_queue_pop_head(&t->jobs);
        g_mutex_unlock(&t->lock);

        r = g_new0(Result, 1);
        r->pix = make_thumb(j->path, j->mtime);
        r->path = j->path;
        j->path = NULL;
        g_atomic_int_inc(&t->refs);
        r->t = t;
        g_idle_add_full(G_PRIORITY_LOW, deliver_idle, r, NULL);
        job_free(j);
    }
    thumbs_unref(t);
    return NULL;
}

Thumbs *
thumbs_new(void (*deliver)(gpointer data, const char *path, GdkPixbuf *pix), gpointer data)
{
    Thumbs *t = g_new0(Thumbs, 1);
    g_mutex_init(&t->lock);
    g_cond_init(&t->cond);
    g_queue_init(&t->jobs);
    t->refs = 1;
    t->deliver = deliver;
    t->data = data;
    return t;
}

void
thumbs_clear(Thumbs *t)
{
    g_mutex_lock(&t->lock);
    while (!g_queue_is_empty(&t->jobs))
        job_free(g_queue_pop_head(&t->jobs));
    g_mutex_unlock(&t->lock);
}

void
thumbs_request(Thumbs *t, const char *path, gint64 mtime)
{
    Job *j = g_new0(Job, 1);
    j->path = g_strdup(path);
    j->mtime = mtime;
    g_mutex_lock(&t->lock);
    g_queue_push_tail(&t->jobs, j);
    if (!t->thread) {                 /* el hilo arranca recién cuando hace falta */
        g_atomic_int_inc(&t->refs);
        t->thread = g_thread_new("lynx-thumbs", worker, t);
        g_thread_unref(t->thread);
    }
    g_cond_signal(&t->cond);
    g_mutex_unlock(&t->lock);
}

void
thumbs_free(Thumbs *t)
{
    g_mutex_lock(&t->lock);
    t->quit = TRUE;
    t->deliver = NULL;
    while (!g_queue_is_empty(&t->jobs))
        job_free(g_queue_pop_head(&t->jobs));
    g_cond_signal(&t->cond);
    g_mutex_unlock(&t->lock);
    thumbs_unref(t);
}
