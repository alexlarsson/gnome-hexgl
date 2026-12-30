#include <glib.h>

void init_sounds     (void);
void shutdown_sounds (void);
void play_sound      (const char *name,
                      gboolean    loop);
void stop_sound      (const char *name);
