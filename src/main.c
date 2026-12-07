/* main.c - LynxView: visor de imágenes liviano en GTK2
 *
 * Copyright (C) 2026 Sculptor Astro Soft
 *
 * Este programa es software libre: podés redistribuirlo y/o modificarlo
 * bajo los términos de la Licencia Pública General GNU publicada por la
 * Free Software Foundation, versión 3 o (a tu elección) cualquier
 * versión posterior. Se distribuye SIN NINGUNA GARANTÍA. Ver COPYING.
 */
#include <locale.h>
#include "lynxview.h"

#ifndef DATADIR
#define DATADIR "/usr/local/share"
#endif

static void
usage(const char *prog)
{
    g_print("Uso: %s [IMAGEN ...]\n\n"
            "Abre cada imagen en su propia ventana.\n"
            "Sin argumentos abre una ventana vacía (O para abrir, o arrastrar una imagen).\n"
            "F1 dentro del programa muestra todos los atajos de teclado.\n", prog);
}

int
main(int argc, char **argv)
{
    int i, shown = 0;

    setlocale(LC_ALL, "");
    gtk_init(&argc, &argv);
    g_set_application_name(LYNX_NAME);
    g_set_prgname("lynxview");

    if (argc > 1 && (g_str_equal(argv[1], "-h") || g_str_equal(argv[1], "--help"))) {
        usage(argv[0]);
        return 0;
    }
    if (argc > 1 && (g_str_equal(argv[1], "-v") || g_str_equal(argv[1], "--version"))) {
        g_print("%s %s\n", LYNX_NAME, LYNX_VERSION);
        return 0;
    }

    /* Ícono: el instalado, o el de ./data/icons si se ejecuta sin instalar */
    gtk_icon_theme_append_search_path(gtk_icon_theme_get_default(), DATADIR "/icons");
    gtk_icon_theme_append_search_path(gtk_icon_theme_get_default(), "data/icons");
    gtk_window_set_default_icon_name("lynxview");

    prefs_load();
    icons_register();

    for (i = 1; i < argc; i++) {
        Viewer *v = viewer_new();
        if (viewer_open(v, argv[i])) {
            viewer_show(v);
            shown++;
        } else {
            gtk_widget_destroy(v->win);
        }
    }
    if (shown == 0)
        viewer_show(viewer_new());
    gtk_main();
    return 0;
}
