/* prefs.c - preferencias en ~/.config/lynxview/lynxview.conf
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 * Licencia: GNU GPL v3 o posterior. Ver COPYING.
 */
#include <string.h>
#include "lynxview.h"

Prefs prefs;

const RatioDef lynx_ratios[] = {
    { N_("Image"), 0, 0 },
    { "1:1",   1, 1 },
    { "4:3",   4, 3 },  { "3:4",  3, 4 },
    { "3:2",   3, 2 },  { "2:3",  2, 3 },
    { "16:9", 16, 9 },  { "9:16", 9, 16 },
    { "5:4",   5, 4 },  { "4:5",  4, 5 },
};
const int lynx_n_ratios = G_N_ELEMENTS(lynx_ratios);

static char *
conf_path(void)
{
    return g_build_filename(g_get_user_config_dir(), "lynxview", "lynxview.conf", NULL);
}

static int
get_int(GKeyFile *kf, const char *key, int def)
{
    GError *err = NULL;
    int     val = g_key_file_get_integer(kf, "lynxview", key, &err);
    if (err) {
        g_error_free(err);
        return def;
    }
    return val;
}

void
prefs_load(void)
{
    GKeyFile *kf = g_key_file_new();
    char     *path = conf_path();
    char     *s;

    prefs.jpeg_quality      = 92;
    prefs.confirm_overwrite = FALSE;
    prefs.enlarge           = FALSE;
    prefs.wheel             = WHEEL_ZOOM;
    prefs.ratio_on          = FALSE;
    prefs.ratio_idx         = 0;
    prefs.side_shown        = FALSE;
    prefs.thumbs            = FALSE;
    prefs.sort              = SORT_DATE;
    prefs.side_width        = 240;
    gdk_color_parse("#2B2D42", &prefs.bg);

    if (g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL)) {
        prefs.jpeg_quality      = CLAMP(get_int(kf, "jpeg_quality", 92), 1, 100);
        prefs.confirm_overwrite = get_int(kf, "confirm_overwrite", 0) != 0;
        prefs.enlarge           = get_int(kf, "enlarge_small", 0) != 0;
        prefs.wheel             = get_int(kf, "wheel", WHEEL_ZOOM) == WHEEL_NAV ? WHEEL_NAV : WHEEL_ZOOM;
        prefs.ratio_on          = get_int(kf, "ratio_fixed", 0) != 0;
        prefs.ratio_idx         = CLAMP(get_int(kf, "ratio", 0), 0, lynx_n_ratios - 1);
        prefs.side_shown        = get_int(kf, "sidebar", 0) != 0;
        prefs.thumbs            = get_int(kf, "thumbnails", 0) != 0;
        prefs.sort              = get_int(kf, "sort", SORT_DATE) == SORT_NAME ? SORT_NAME : SORT_DATE;
        prefs.side_width        = CLAMP(get_int(kf, "sidebar_width", 240), 120, 800);
        s = g_key_file_get_string(kf, "lynxview", "background", NULL);
        if (s) {
            gdk_color_parse(s, &prefs.bg);
            g_free(s);
        }
    }
    g_key_file_free(kf);
    g_free(path);
}

void
prefs_save(void)
{
    GKeyFile *kf = g_key_file_new();
    char     *path = conf_path();
    char     *dir = g_path_get_dirname(path);
    char     *data, color[16];
    gsize     len;

    g_key_file_set_integer(kf, "lynxview", "jpeg_quality", prefs.jpeg_quality);
    g_key_file_set_integer(kf, "lynxview", "confirm_overwrite", prefs.confirm_overwrite);
    g_key_file_set_integer(kf, "lynxview", "enlarge_small", prefs.enlarge);
    g_key_file_set_integer(kf, "lynxview", "wheel", prefs.wheel);
    g_key_file_set_integer(kf, "lynxview", "ratio_fixed", prefs.ratio_on);
    g_key_file_set_integer(kf, "lynxview", "ratio", prefs.ratio_idx);
    g_key_file_set_integer(kf, "lynxview", "sidebar", prefs.side_shown);
    g_key_file_set_integer(kf, "lynxview", "thumbnails", prefs.thumbs);
    g_key_file_set_integer(kf, "lynxview", "sort", prefs.sort);
    g_key_file_set_integer(kf, "lynxview", "sidebar_width", prefs.side_width);
    g_snprintf(color, sizeof color, "#%02X%02X%02X", prefs.bg.red >> 8,
               prefs.bg.green >> 8, prefs.bg.blue >> 8);
    g_key_file_set_string(kf, "lynxview", "background", color);

    data = g_key_file_to_data(kf, &len, NULL);
    g_mkdir_with_parents(dir, 0700);
    g_file_set_contents(path, data, len, NULL);
    g_free(data);
    g_free(dir);
    g_free(path);
    g_key_file_free(kf);
}
