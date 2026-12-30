#include <SDL3_mixer/SDL_mixer.h>

#include "sounds.h"
#include "utils.h"

static MIX_Mixer *mixer;
static SDL_PropertiesID loop_options;

static struct {
  const char *name;
  gboolean stream;
  MIX_Track *track;
} sounds[] = {
  { "bg", TRUE, NULL },
  { "wind", TRUE, NULL },
  { "boost", FALSE, NULL },
  { "crash", FALSE, NULL },
  { "destroyed", FALSE, NULL },
};

static MIX_Track *
load_track (const char *name,
            gboolean    stream)
{
  g_autofree char *filename = g_strconcat (name, ".ogg", NULL);
  g_autofree char *path = get_sound_path (filename);
  MIX_Track *track = MIX_CreateTrack (mixer);

  if (track == NULL)
    return NULL;

  if (stream)
    {
      SDL_IOStream *io = SDL_IOFromFile (path, "rb");
      if (io && MIX_SetTrackIOStream (track, io, true))
        return track;
    }
  else
    {
      MIX_Audio *audio = MIX_LoadAudio (mixer, path, true);
      if (audio)
        {
          gboolean attached = MIX_SetTrackAudio (track, audio);
          MIX_DestroyAudio (audio); // The track holds its own reference.
          if (attached)
            return track;
        }
    }

  MIX_DestroyTrack (track);
  return NULL;
}

void
init_sounds (void)
{
  if (!MIX_Init ())
    {
      g_warning ("Failed to initialize SDL_mixer: %s", SDL_GetError ());
      return;
    }

  mixer = MIX_CreateMixerDevice (SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
  if (mixer == NULL)
    {
      g_warning ("Failed to open audio device: %s", SDL_GetError ());
      MIX_Quit ();
      return;
    }

  loop_options = SDL_CreateProperties ();
  if (!loop_options || !SDL_SetNumberProperty (loop_options, MIX_PROP_PLAY_LOOPS_NUMBER, -1))
    {
      g_warning ("Failed to configure sound looping: %s", SDL_GetError ());
      shutdown_sounds ();
      return;
    }

  for (guint i = 0; i < G_N_ELEMENTS (sounds); i++)
    {
      sounds[i].track = load_track (sounds[i].name, sounds[i].stream);
      if (sounds[i].track == NULL)
        g_warning ("Failed to load %s.ogg: %s", sounds[i].name, SDL_GetError ());
    }
}

void
shutdown_sounds (void)
{
  if (mixer == NULL)
    return;

  for (guint i = 0; i < G_N_ELEMENTS (sounds); i++)
    sounds[i].track = NULL;

  SDL_DestroyProperties (loop_options);
  MIX_DestroyMixer (mixer); // Also destroys its tracks and closes their streams.
  mixer = NULL;
  MIX_Quit ();
}

static MIX_Track *
get_track (const char *name)
{
  for (guint i = 0; i < G_N_ELEMENTS (sounds); i++)
    if (g_str_equal (sounds[i].name, name))
      return sounds[i].track;

  return NULL;
}

void
stop_sound (const char *name)
{
  MIX_Track *track = get_track (name);

  if (track && !MIX_StopTrack (track, 0))
    g_warning ("Failed to stop %s: %s", name, SDL_GetError ());
}

void
play_sound (const char *name,
            gboolean    loop)
{
  MIX_Track *track = get_track (name);

  // A boost pad or a collision can trigger on several consecutive frames.
  if (track && !MIX_TrackPlaying (track) && !MIX_PlayTrack (track, loop ? loop_options : 0))
    g_warning ("Failed to play %s: %s", name, SDL_GetError ());
}
