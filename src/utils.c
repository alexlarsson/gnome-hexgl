#include "utils.h"

GFile *
get_datadir (void)
{
  const char *path;
  static GFile *datadir = NULL;

  if (datadir == NULL)
    {
      path = g_getenv ("GNOME_HEXGL_DATADIR");
      if (path == NULL)
        path = DATADIR;

      datadir = g_file_new_for_path (path);
    }

  return datadir;
}

char *
get_sound_path (const char *name)
{
  GFile *datadir;
  g_autoptr(GFile) base = NULL;
  g_autoptr(GFile) file = NULL;

  datadir = get_datadir ();
  base = g_file_get_child (datadir, "sounds");
  file = g_file_resolve_relative_path (base, name);
  return g_file_get_path (file);
}

GdkPixbuf *
load_pixbuf (const char *name)
{
  GFile *datadir;
  g_autoptr(GFile) base = NULL;
  g_autoptr(GFile) file = NULL;
  g_autoptr(GFileInputStream) in = NULL;

  datadir = get_datadir ();
  base = g_file_get_child (datadir, "textures");
  file = g_file_resolve_relative_path (base, name);

  in = g_file_read (file, NULL, NULL);
  return gdk_pixbuf_new_from_stream (G_INPUT_STREAM (in), NULL, NULL);
}

GthreeTexture *
load_texture (const char *name)
{
  g_autoptr(GdkPixbuf) pixbuf = load_pixbuf (name);
  return gthree_texture_new_from_pixbuf (pixbuf);
}

GthreeTexture *
load_skybox (const char *name)
{
  const char *files[] = { "px.jpg", "nx.jpg", "py.jpg", "ny.jpg", "pz.jpg", "nz.jpg" };
  GBytes *faces[6];
  GthreeCubeTexture *cube_texture;
  int size = 0, stride = 0;

  for (int i = 0; i < 6; i++)
    {
      g_autofree char *path = g_build_filename ("skybox", name, files[i], NULL);
      g_autoptr(GdkPixbuf) pixbuf = load_pixbuf (path);

      if (pixbuf == NULL)
        g_error ("Failed to load %s", path);
      if (i == 0)
        {
          size = gdk_pixbuf_get_width (pixbuf);
          stride = gdk_pixbuf_get_rowstride (pixbuf);
        }
      if (gdk_pixbuf_get_width (pixbuf) != size || gdk_pixbuf_get_height (pixbuf) != size ||
          gdk_pixbuf_get_rowstride (pixbuf) != stride || gdk_pixbuf_get_has_alpha (pixbuf))
        g_error ("Expected a %dx%d RGB skybox face in %s", size, size, path);

      faces[i] = gdk_pixbuf_read_pixel_bytes (pixbuf);
    }

  cube_texture = gthree_cube_texture_new_from_bytes (faces, size, stride, GTHREE_MEMORY_FORMAT_R8G8B8);
  gthree_texture_set_encoding (GTHREE_TEXTURE (cube_texture), GTHREE_ENCODING_FORMAT_SRGB);
  for (int i = 0; i < 6; i++)
    g_bytes_unref (faces[i]);

  return GTHREE_TEXTURE (cube_texture);
}

GthreeObject *
load_model (const char *name)
{
  GError *error = NULL;
  const char *path;
  g_autoptr(GFile) base = NULL;
  g_autoptr(GFile) file = NULL;
  g_autoptr(GFile) parent = NULL;
  g_autoptr(GBytes) bytes = NULL;
  g_autoptr(GthreeLoader) loader = NULL;

  path = g_getenv ("GNOME_HEXGL_DATADIR");
  if (path == NULL)
    path = DATADIR;
  base = g_file_new_for_path (path);
  base = g_file_get_child (base, "models");
  file = g_file_resolve_relative_path (base, name);
  parent = g_file_get_parent (file);
  bytes = g_file_load_bytes (file, NULL, NULL, &error);
  if (bytes == NULL)
    g_error ("Failed to load %s: %s\n", name, error->message);

  loader = gthree_loader_parse_gltf (bytes, parent, NULL, &error);
  if (loader == NULL)
    g_error ("Failed to %s: %s\n", name, error->message);

  return GTHREE_OBJECT (g_object_ref (gthree_loader_get_scene (loader, 0)));
}
