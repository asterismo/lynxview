/* sidebar.c - barra lateral con la lista de imágenes de la carpeta
 *
 * Apagada por defecto (F9). Lista compacta: nombre y fecha en una línea,
 * ordenada por las más recientes arriba (o por nombre). Con T se muestran
 * miniaturas, que se piden solo para las filas que están a la vista.
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 * Licencia: GNU GPL v3 o posterior. Ver COPYING.
 */
#include <string.h>
#include "lynxview.h"

/* C_STYLE: cursiva si tiene cambios sin guardar; C_SAVE: su botón de guardar */
enum { C_PIX, C_TEXT, C_DATE, C_NAME, C_STYLE, C_SAVE, C_N };

typedef struct {
    GtkTreeIter iter;
    gint64      mtime;
    int         state;      /* 0 sin miniatura, 1 pedida, 2 lista */
} Row;

static char *
cache_key(const char *name, gint64 mtime)
{
    return g_strdup_printf("%s\n%" G_GINT64_FORMAT, name, mtime);
}

/* fecha corta: hoy "18:32", este año "07 dic", si no "07/12/24" */
static char *
short_date(gint64 t)
{
    GDateTime *d = g_date_time_new_from_unix_local(t), *now = g_date_time_new_now_local();
    char      *s;

    if (g_date_time_get_year(d) == g_date_time_get_year(now) &&
        g_date_time_get_day_of_year(d) == g_date_time_get_day_of_year(now))
        s = g_date_time_format(d, "%H:%M");
    else if (g_date_time_get_year(d) == g_date_time_get_year(now))
        s = g_date_time_format(d, "%d %b");
    else
        s = g_date_time_format(d, "%d/%m/%y");
    g_date_time_unref(d);
    g_date_time_unref(now);
    return s;
}

static void
deliver(gpointer data, const char *path, GdkPixbuf *pix)
{
    Viewer *v = data;
    char   *base, *dir = g_path_get_dirname(path);
    Row    *row;

    if (!v->dir || !g_str_equal(dir, v->dir)) {   /* llegó tarde: otra carpeta */
        g_free(dir);
        return;
    }
    g_free(dir);
    base = g_path_get_basename(path);
    row = g_hash_table_lookup(v->side_rows, base);
    if (row) {
        row->state = 2;
        if (pix) {
            g_hash_table_replace(v->thumb_cache, cache_key(base, row->mtime), g_object_ref(pix));
            gtk_list_store_set(v->side_store, &row->iter, C_PIX, pix, -1);
        }
    }
    g_free(base);
}

/* pide las miniaturas de lo que se ve, más un margen */
static gboolean
update_thumbs_idle(gpointer data)
{
    Viewer      *v = data;
    GtkTreePath *start, *end;
    int          a, b, i, n;

    v->thumb_idle = 0;
    if (!prefs.thumbs || !gtk_widget_get_visible(v->side) || !v->dir)
        return FALSE;
    if (!gtk_tree_view_get_visible_range(GTK_TREE_VIEW(v->side_tree), &start, &end))
        return FALSE;
    a = gtk_tree_path_get_indices(start)[0];
    b = gtk_tree_path_get_indices(end)[0];
    gtk_tree_path_free(start);
    gtk_tree_path_free(end);
    n = gtk_tree_model_iter_n_children(GTK_TREE_MODEL(v->side_store), NULL);
    a = MAX(0, a - 4);
    b = MIN(n - 1, b + 8);

    thumbs_clear(v->thumbs);      /* lo que se dejó de ver ya no se pide */
    for (i = a; i <= b; i++) {
        GtkTreeIter it;
        char       *name;
        Row        *row;
        if (!gtk_tree_model_iter_nth_child(GTK_TREE_MODEL(v->side_store), &it, NULL, i))
            break;
        gtk_tree_model_get(GTK_TREE_MODEL(v->side_store), &it, C_NAME, &name, -1);
        row = g_hash_table_lookup(v->side_rows, name);
        if (row && row->state != 2) {
            char *p = g_build_filename(v->dir, name, NULL);
            row->state = 1;
            thumbs_request(v->thumbs, p, row->mtime);
            g_free(p);
        }
        g_free(name);
    }
    return FALSE;
}

void
sidebar_update_thumbs(Viewer *v)
{
    if (!v->thumb_idle)
        v->thumb_idle = g_timeout_add(60, update_thumbs_idle, v);
}

static void
update_header(Viewer *v)
{
    char *t;
    if (!v->dir) {
        gtk_label_set_text(GTK_LABEL(v->side_label), _("No folder"));
        return;
    }
    {
        char *b = g_path_get_basename(v->dir), *u = g_filename_display_name(b);
        t = g_strdup_printf("%s  ·  %d", u, v->nfiles);
        g_free(u);
        g_free(b);
    }
    gtk_label_set_text(GTK_LABEL(v->side_label), t);
    gtk_widget_set_tooltip_text(v->side_label, v->dir);
    g_free(t);
}

void
sidebar_fill(Viewer *v)
{
    GtkTreeModel *m;
    int           i, pass;
    gboolean      any_mod;

    g_hash_table_remove_all(v->side_rows);
    if (!v->side || !gtk_widget_get_visible(v->side)) {
        gtk_list_store_clear(v->side_store);    /* oculta: no se arma nada */
        return;
    }
    m = GTK_TREE_MODEL(v->side_store);
    g_object_ref(m);
    gtk_tree_view_set_model(GTK_TREE_VIEW(v->side_tree), NULL);   /* llenar sin redibujar */
    gtk_list_store_clear(v->side_store);
    /* las que tienen cambios sin guardar van primero */
    any_mod = g_hash_table_size(v->pending) > 0 || v->side_cur_mod;
    for (pass = any_mod ? 0 : 1; pass < 2; pass++)
    for (i = 0; i < v->nfiles; i++) {
        FileEntry *e = &v->files[i];
        gboolean   mod = any_mod && viewer_entry_modified(v, e->name);
        Row       *row;
        char      *name, *date, *text, *key;
        GdkPixbuf *pix = NULL;

        if (any_mod && mod != (pass == 0))
            continue;
        row = g_new0(Row, 1);
        name = g_filename_display_name(e->name);
        date = short_date(e->mtime);

        if (prefs.thumbs) {
            char *size = g_format_size(e->size);
            text = g_markup_printf_escaped("%s\n<small><span foreground=\"#808080\">%s  ·  %s</span></small>",
                                           name, date, size);
            g_free(size);
            key = cache_key(e->name, e->mtime);
            pix = g_hash_table_lookup(v->thumb_cache, key);
            g_free(key);
        } else {
            text = g_markup_escape_text(name, -1);
        }
        gtk_list_store_insert_with_values(v->side_store, &row->iter, -1,
                                          C_PIX, pix, C_TEXT, text, C_DATE, date,
                                          C_NAME, e->name,
                                          C_STYLE, mod ? PANGO_STYLE_ITALIC : PANGO_STYLE_NORMAL,
                                          C_SAVE, mod ? GTK_STOCK_SAVE : NULL, -1);
        row->mtime = e->mtime;
        row->state = pix ? 2 : 0;
        g_hash_table_replace(v->side_rows, g_strdup(e->name), row);
        g_free(text);
        g_free(date);
        g_free(name);
    }
    gtk_tree_view_set_model(GTK_TREE_VIEW(v->side_tree), m);
    g_object_unref(m);
    update_header(v);
    sidebar_sync(v);
    sidebar_update_thumbs(v);
}

static gboolean
scroll_idle(gpointer data)
{
    Viewer           *v = data;
    GtkTreeSelection *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(v->side_tree));
    GtkTreeIter       it;
    GtkTreePath      *p, *start, *end;

    v->scroll_idle = 0;
    if (!gtk_tree_selection_get_selected(sel, NULL, &it))
        return FALSE;
    p = gtk_tree_model_get_path(GTK_TREE_MODEL(v->side_store), &it);
    if (gtk_tree_view_get_visible_range(GTK_TREE_VIEW(v->side_tree), &start, &end)) {
        /* solo si quedó fuera de la vista, y entonces la deja a un tercio */
        if (gtk_tree_path_compare(p, start) <= 0 || gtk_tree_path_compare(p, end) >= 0)
            gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(v->side_tree), p, NULL, TRUE, 0.3, 0);
        gtk_tree_path_free(start);
        gtk_tree_path_free(end);
    }
    gtk_tree_path_free(p);
    return FALSE;
}

/* marca en la lista la imagen que se está viendo */
void
sidebar_sync(Viewer *v)
{
    GtkTreeSelection *sel;
    Row              *row = NULL;
    char             *base;

    if (!v->side || !gtk_widget_get_visible(v->side))
        return;
    sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(v->side_tree));
    v->side_syncing = TRUE;
    if (v->path) {
        base = g_path_get_basename(v->path);
        row = g_hash_table_lookup(v->side_rows, base);
        g_free(base);
    }
    if (row) {
        GtkTreePath *p = gtk_tree_model_get_path(GTK_TREE_MODEL(v->side_store), &row->iter);
        gtk_tree_view_set_cursor(GTK_TREE_VIEW(v->side_tree), p, NULL, FALSE);
        gtk_tree_selection_select_iter(sel, &row->iter);
        gtk_tree_path_free(p);
        /* desplazar cuando la lista ya tiene su tamaño (recién mostrada no lo tiene) */
        if (!v->scroll_idle)
            v->scroll_idle = g_idle_add_full(G_PRIORITY_LOW, scroll_idle, v, NULL);
    } else {
        gtk_tree_selection_unselect_all(sel);
    }
    v->side_syncing = FALSE;
    update_header(v);
}

static void
on_select(GtkTreeSelection *sel, Viewer *v)
{
    GtkTreeModel *m;
    GtkTreeIter   it;
    char         *name, *base = NULL;

    if (v->side_syncing || !gtk_tree_selection_get_selected(sel, &m, &it))
        return;
    gtk_tree_model_get(m, &it, C_NAME, &name, -1);
    if (v->path)
        base = g_path_get_basename(v->path);
    if (!base || !g_str_equal(base, name))
        viewer_open_entry(v, name);
    g_free(base);
    g_free(name);
}

/* clic en el disquete de una fila: guarda esa imagen sin abrirla */
static gboolean
on_tree_press(GtkWidget *w, GdkEventButton *ev, Viewer *v)
{
    GtkTreePath       *p;
    GtkTreeViewColumn *col;
    GtkTreeIter        it;
    char              *name = NULL, *save = NULL;

    if (ev->button != 1 || ev->type != GDK_BUTTON_PRESS)
        return FALSE;
    if (!gtk_tree_view_get_path_at_pos(GTK_TREE_VIEW(w), (int) ev->x, (int) ev->y, &p, &col,
                                       NULL, NULL))
        return FALSE;
    if (col == v->side_save_col &&
        gtk_tree_model_get_iter(GTK_TREE_MODEL(v->side_store), &it, p)) {
        gtk_tree_model_get(GTK_TREE_MODEL(v->side_store), &it, C_NAME, &name, C_SAVE, &save, -1);
        if (save) {
            gtk_tree_path_free(p);
            viewer_save_entry(v, name);
            g_free(name);
            g_free(save);
            return TRUE;
        }
        g_free(name);
    }
    gtk_tree_path_free(p);
    return FALSE;
}

/* tooltip en el disquete */
static gboolean
on_tree_tooltip(GtkWidget *w, gint x, gint y, gboolean kbd, GtkTooltip *tip, Viewer *v)
{
    GtkTreePath       *p;
    GtkTreeViewColumn *col;
    int                bx, by;
    gboolean           r = FALSE;

    gtk_tree_view_convert_widget_to_bin_window_coords(GTK_TREE_VIEW(w), x, y, &bx, &by);
    if (!gtk_tree_view_get_path_at_pos(GTK_TREE_VIEW(w), bx, by, &p, &col, NULL, NULL))
        return FALSE;
    if (col == v->side_save_col) {
        GtkTreeIter it;
        char       *save = NULL;
        if (gtk_tree_model_get_iter(GTK_TREE_MODEL(v->side_store), &it, p))
            gtk_tree_model_get(GTK_TREE_MODEL(v->side_store), &it, C_SAVE, &save, -1);
        if (save) {
            gtk_tooltip_set_text(tip, _("Save the changes to this image"));
            gtk_tree_view_set_tooltip_cell(GTK_TREE_VIEW(w), tip, p, col, NULL);
            r = TRUE;
        }
        g_free(save);
    }
    gtk_tree_path_free(p);
    return r;
}

static void
on_scroll(GtkAdjustment *a, Viewer *v)
{
    sidebar_update_thumbs(v);
}

static void
on_alloc(GtkWidget *w, GtkAllocation *a, Viewer *v)
{
    sidebar_update_thumbs(v);
}

static void
on_sort(GtkComboBox *c, Viewer *v)
{
    int s = gtk_combo_box_get_active(c) == 1 ? SORT_NAME : SORT_DATE;
    if (!v->side_syncing && s != prefs.sort)
        viewer_set_sort(v, s);
}

/* las columnas cambian según haya miniaturas o no */
static void
setup_columns(Viewer *v)
{
    GtkTreeView       *tv = GTK_TREE_VIEW(v->side_tree);
    GtkTreeViewColumn *col;
    GtkCellRenderer   *r;
    GList             *cols = gtk_tree_view_get_columns(tv), *l;

    for (l = cols; l; l = l->next)
        gtk_tree_view_remove_column(tv, l->data);
    g_list_free(cols);

    col = gtk_tree_view_column_new();
    gtk_tree_view_column_set_sizing(col, GTK_TREE_VIEW_COLUMN_FIXED);
    gtk_tree_view_column_set_expand(col, TRUE);
    if (prefs.thumbs) {
        r = gtk_cell_renderer_pixbuf_new();
        gtk_cell_renderer_set_fixed_size(r, THUMB_SIZE + 6, THUMB_SIZE + 4);
        gtk_tree_view_column_pack_start(col, r, FALSE);
        gtk_tree_view_column_add_attribute(col, r, "pixbuf", C_PIX);
    }
    r = gtk_cell_renderer_text_new();
    g_object_set(r, "ellipsize", PANGO_ELLIPSIZE_MIDDLE, "ypad", prefs.thumbs ? 0 : 1, NULL);
    gtk_tree_view_column_pack_start(col, r, TRUE);
    gtk_tree_view_column_add_attribute(col, r, "markup", C_TEXT);
    gtk_tree_view_column_add_attribute(col, r, "style", C_STYLE);
    gtk_tree_view_append_column(tv, col);

    if (!prefs.thumbs) {
        col = gtk_tree_view_column_new();
        gtk_tree_view_column_set_sizing(col, GTK_TREE_VIEW_COLUMN_FIXED);
        gtk_tree_view_column_set_fixed_width(col, 62);
        r = gtk_cell_renderer_text_new();
        g_object_set(r, "xalign", 1.0, "scale", PANGO_SCALE_SMALL,
                     "foreground", "#808080", "ypad", 1, NULL);
        gtk_tree_view_column_pack_start(col, r, TRUE);
        gtk_tree_view_column_add_attribute(col, r, "text", C_DATE);
        gtk_tree_view_append_column(tv, col);
    }
    /* botón de guardar, solo en las filas con cambios */
    col = gtk_tree_view_column_new();
    gtk_tree_view_column_set_sizing(col, GTK_TREE_VIEW_COLUMN_FIXED);
    gtk_tree_view_column_set_fixed_width(col, 24);
    r = gtk_cell_renderer_pixbuf_new();
    g_object_set(r, "stock-size", GTK_ICON_SIZE_MENU, NULL);
    gtk_tree_view_column_pack_start(col, r, TRUE);
    gtk_tree_view_column_add_attribute(col, r, "stock-id", C_SAVE);
    gtk_tree_view_append_column(tv, col);
    v->side_save_col = col;
    /* altura fija: miles de filas sin medir cada una */
    gtk_tree_view_set_fixed_height_mode(tv, FALSE);
    gtk_tree_view_set_fixed_height_mode(tv, TRUE);
}

void
sidebar_show(Viewer *v, gboolean show)
{
    int w, h;

    if (show == gtk_widget_get_visible(v->side))
        return;
    gtk_window_get_size(GTK_WINDOW(v->win), &w, &h);
    if (!show)
        prefs.side_width = gtk_paned_get_position(GTK_PANED(v->paned));
    gtk_widget_set_visible(v->side, show);
    if (show) {
        setup_columns(v);
        gtk_paned_set_position(GTK_PANED(v->paned), prefs.side_width);
        sidebar_fill(v);
    } else {
        gtk_list_store_clear(v->side_store);
        g_hash_table_remove_all(v->side_rows);
        thumbs_clear(v->thumbs);
    }
    /* la ventana crece o se achica para que la imagen no cambie de lugar */
    if (!v->fullscreen && !(gdk_window_get_state(gtk_widget_get_window(v->win)) &
                            GDK_WINDOW_STATE_MAXIMIZED))
        gtk_window_resize(GTK_WINDOW(v->win), MAX(200, w + (show ? 1 : -1) * (prefs.side_width + 6)), h);
}

void
sidebar_toggle_thumbs(Viewer *v)
{
    if (!gtk_widget_get_visible(v->side))
        return;
    setup_columns(v);
    sidebar_fill(v);
}

GtkWidget *
sidebar_new(Viewer *v)
{
    GtkWidget *box = gtk_vbox_new(FALSE, 2), *head = gtk_hbox_new(FALSE, 4), *sw;

    v->thumb_cache = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_object_unref);
    v->side_rows = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    v->thumbs = thumbs_new(deliver, v);

    v->side_label = gtk_label_new(NULL);
    gtk_misc_set_alignment(GTK_MISC(v->side_label), 0, 0.5);
    gtk_label_set_ellipsize(GTK_LABEL(v->side_label), PANGO_ELLIPSIZE_MIDDLE);
    v->side_sort = gtk_combo_box_new_text();
    gtk_combo_box_append_text(GTK_COMBO_BOX(v->side_sort), _("Recent"));
    gtk_combo_box_append_text(GTK_COMBO_BOX(v->side_sort), _("Name"));
    gtk_combo_box_set_active(GTK_COMBO_BOX(v->side_sort), prefs.sort == SORT_NAME);
    gtk_combo_box_set_focus_on_click(GTK_COMBO_BOX(v->side_sort), FALSE);
    gtk_widget_set_can_focus(v->side_sort, FALSE);
    gtk_widget_set_tooltip_text(v->side_sort, _("Order of the list and of previous/next (Shift+O)"));
    g_signal_connect(v->side_sort, "changed", G_CALLBACK(on_sort), v);
    gtk_box_pack_start(GTK_BOX(head), v->side_label, TRUE, TRUE, 4);
    gtk_box_pack_start(GTK_BOX(head), v->side_sort, FALSE, FALSE, 0);

    v->side_store = gtk_list_store_new(C_N, GDK_TYPE_PIXBUF, G_TYPE_STRING, G_TYPE_STRING,
                                       G_TYPE_STRING, G_TYPE_INT, G_TYPE_STRING);
    v->side_tree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(v->side_store));
    g_object_unref(v->side_store);
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(v->side_tree), FALSE);
    gtk_tree_view_set_enable_search(GTK_TREE_VIEW(v->side_tree), FALSE);
    gtk_tree_view_set_rules_hint(GTK_TREE_VIEW(v->side_tree), TRUE);
    setup_columns(v);
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(v->side_tree)), "changed",
                     G_CALLBACK(on_select), v);
    g_signal_connect(v->side_tree, "size-allocate", G_CALLBACK(on_alloc), v);
    g_signal_connect(v->side_tree, "button-press-event", G_CALLBACK(on_tree_press), v);
    gtk_widget_set_has_tooltip(v->side_tree, TRUE);
    g_signal_connect(v->side_tree, "query-tooltip", G_CALLBACK(on_tree_tooltip), v);

    sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sw), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sw), v->side_tree);
    g_signal_connect(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw)),
                     "value-changed", G_CALLBACK(on_scroll), v);

    gtk_box_pack_start(GTK_BOX(box), head, FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(box), sw, TRUE, TRUE, 0);
    gtk_widget_set_no_show_all(box, TRUE);
    gtk_widget_show_all(head);
    gtk_widget_show_all(sw);
    v->side = box;
    return box;
}

void
sidebar_destroy(Viewer *v)
{
    if (v->thumb_idle)
        g_source_remove(v->thumb_idle);
    if (v->scroll_idle)
        g_source_remove(v->scroll_idle);
    thumbs_free(v->thumbs);
    g_hash_table_destroy(v->side_rows);
    g_hash_table_destroy(v->thumb_cache);
    v->side = NULL;
}
