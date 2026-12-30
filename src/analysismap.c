#include "analysismap.h"

#define EPSILON 0.00000001

struct _AnalysisMap {
  grefcount refcount;
  int width, height;
  guint8 *pixels;
  graphene_point3d_t min;
  graphene_point3d_t max;

  graphene_box_t bounding_box;
};

AnalysisMap *
analysis_map_new (GthreeRenderTarget *target,
                  GthreeRenderer *renderer,
                  const graphene_box_t *bounding_box)
{
  AnalysisMap *map = g_new0 (AnalysisMap, 1);
  GError *error = NULL;
  gsize stride;

  g_ref_count_init (&map->refcount);

  map->width = gthree_render_target_get_width (target);
  map->height = gthree_render_target_get_height (target);

  stride = (gsize) map->width * 4;
  map->pixels = g_malloc_n (map->height, stride);
  if (!gthree_render_target_read_pixels (target, renderer, 0, 0, NULL,
                                         GTHREE_MEMORY_FORMAT_R8G8B8A8, map->pixels,
                                         map->height * stride, stride, TRUE, &error))
    g_error ("Failed to read analysis map: %s", error->message);

  map->bounding_box = *bounding_box;

  graphene_box_get_min (bounding_box, &map->min);
  graphene_box_get_max (bounding_box, &map->max);

  return map;
}

AnalysisMap *
analysis_map_ref (AnalysisMap *map)
{
  g_ref_count_inc (&map->refcount);
  return map;
}

void
analysis_map_unref (AnalysisMap *map)
{
  if (g_ref_count_dec (&map->refcount))
    {
      g_free (map->pixels);
      g_free (map);
    }
}

static gboolean
analysis_map_lookup_pixel (AnalysisMap *map,
                           int x, int y,
                           GdkRGBA *color)
{
  if (x < 0 || y < 0 ||
      x >= map->width ||
      x >= map->height)
    {
      color->red = color->green = color->blue = 0.0;
      color->alpha = 0.0;
      return FALSE;
    }

  const guint8 *pixel = map->pixels + ((gsize) y * map->width + x) * 4;

  color->red = pixel[0] / 255.0;
  color->green = pixel[1] / 255.0;
  color->blue = pixel[2] / 255.0;
  color->alpha = pixel[3] / 255.0;

  return TRUE;
}

static float
decode_depth (GdkRGBA *color)
{
  return
    color->red    * (255.0 / 256.0) +
    color->green  * (255.0 / 256.0) / 256.0 +
    color->blue   * (255.0 / 256.0) / (256.0 * 256.0) +
    color->alpha  / (256.0 * 256.0 * 256.0);
}

static float
lerp (float a, float b, float alpha)
{
  return a * alpha + b * (1.0-alpha);
}

/* Returns height (==y) at x,z */
float
analysis_map_lookup_depthmapped (AnalysisMap *map,
                                 float x,
                                 float z)
{
  float sum1, sum2, depth;
  GdkRGBA c1, c2;

  x = map->width * (x - map->min.x) / (map->max.x - map->min.x);
  z = map->height * (map->max.z - z) / (map->max.z - map->min.z);

  /* y flip */
  z = map->height - z;

  /* Nearest */
  if (0)
    {
      x = floor (x + 0.5);
      z = floor (z + 0.5);
      analysis_map_lookup_pixel (map, x, z, &c1);
      depth = decode_depth (&c1);

      return map->max.y - depth * (map->max.y - map->min.y);
    }

  /* Bilinear */
  analysis_map_lookup_pixel (map, floor (x), floor (z), &c1);
  analysis_map_lookup_pixel (map, ceil (x), floor (z), &c2);
  sum1 = lerp (decode_depth (&c1), decode_depth (&c2), (ceil (x) - x));

  analysis_map_lookup_pixel (map, floor (x), ceil (z), &c1);
  analysis_map_lookup_pixel (map, ceil (x), ceil (z), &c2);
  sum2 = lerp (decode_depth (&c1),
               decode_depth (&c2),
               (ceil (x) - x));

  depth = lerp (sum1, sum2, (ceil (z) - z));
  return map->max.y - depth * (map->max.y - map->min.y);
}

void
analysis_map_lookup_rgba_nearest (AnalysisMap *map,
                                  float x,
                                  float z,
                                  GdkRGBA *color)
{
  x = map->width * (x - map->min.x) / (map->max.x - map->min.x);
  z = map->height * (map->max.z - z) / (map->max.z - map->min.z);

  /* y flip */
  z = map->height - z;

  analysis_map_lookup_pixel (map, floor (x + 0.5), floor (z + 0.5), color);
}

static void
lerp_color (const GdkRGBA *a, const GdkRGBA *b, float alpha, GdkRGBA *dest)
{
  dest->red = lerp (a->red, b->red, alpha);
  dest->green = lerp (a->green, b->green, alpha);
  dest->blue = lerp (a->blue, b->blue, alpha);
  dest->alpha = lerp (a->alpha, b->alpha, alpha);
}

void
analysis_map_lookup_rgba_bilinear (AnalysisMap *map,
                                   float x,
                                   float z,
                                   GdkRGBA *color)
{
  GdkRGBA sum1, sum2;
  GdkRGBA c1, c2;

  x = map->width * (x - map->min.x) / (map->max.x - map->min.x);
  z = map->height * (map->max.z - z) / (map->max.z - map->min.z);

  /* y flip */
  z = map->height - z;


  /* Bilinear */
  analysis_map_lookup_pixel (map, floor (x), floor (z), &c1);
  analysis_map_lookup_pixel (map, ceil (x), floor (z), &c2);
  lerp_color (&c1, &c2, (ceil (x) - x), &sum1);

  analysis_map_lookup_pixel (map, floor (x), ceil (z), &c1);
  analysis_map_lookup_pixel (map, ceil (x), ceil (z), &c2);
  lerp_color (&c1, &c2, (ceil (x) - x), &sum2);

  lerp_color (&sum1, &sum2, (ceil (z) - z), color);
}
