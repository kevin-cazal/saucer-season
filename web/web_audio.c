/*
 * web_audio.c - Browser port of CSFML: sounds, played through OpenAL.
 */
#include "csfml_web.h"

#include <AL/al.h>
#include <AL/alc.h>
#include <stdlib.h>

#define FULL_VOLUME 100.0f

struct sfSoundBuffer {
    ALuint name;
};

struct sfSound {
    ALuint source;
};

/* Opens the audio output the first time a sound is needed. */
static sfBool ensure_context(void)
{
    ALCdevice *device = NULL;
    ALCcontext *context = alcGetCurrentContext();

    if (context != NULL) {
        return sfTrue;
    }
    device = alcOpenDevice(NULL);
    if (device == NULL) {
        return sfFalse;
    }
    context = alcCreateContext(device, NULL);
    if (context == NULL || !alcMakeContextCurrent(context)) {
        alcCloseDevice(device);
        return sfFalse;
    }
    return sfTrue;
}

sfSoundBuffer *sfSoundBuffer_createFromSamples(const sfInt16 *samples,
                                               uint64_t count,
                                               unsigned channels, unsigned rate)
{
    sfSoundBuffer *buffer = NULL;

    if (!ensure_context()) {
        return NULL;
    }
    buffer = calloc(1, sizeof(*buffer));
    if (buffer != NULL) {
        alGenBuffers(1, &buffer->name);
        alBufferData(buffer->name,
                     (channels == 2) ? AL_FORMAT_STEREO16 : AL_FORMAT_MONO16,
                     samples, (ALsizei)(count * sizeof(*samples)),
                     (ALsizei)rate);
    }
    return buffer;
}

void sfSoundBuffer_destroy(sfSoundBuffer *buffer)
{
    if (buffer != NULL) {
        alDeleteBuffers(1, &buffer->name);
        free(buffer);
    }
}

sfSound *sfSound_create(void)
{
    sfSound *sound = NULL;

    if (!ensure_context()) {
        return NULL;
    }
    sound = calloc(1, sizeof(*sound));
    if (sound != NULL) {
        alGenSources(1, &sound->source);
    }
    return sound;
}

void sfSound_destroy(sfSound *sound)
{
    if (sound != NULL) {
        alSourceStop(sound->source);
        alDeleteSources(1, &sound->source);
        free(sound);
    }
}

void sfSound_setBuffer(sfSound *sound, const sfSoundBuffer *buffer)
{
    alSourcei(sound->source, AL_BUFFER, (ALint)buffer->name);
}

void sfSound_setLoop(sfSound *sound, sfBool loop)
{
    alSourcei(sound->source, AL_LOOPING, loop ? AL_TRUE : AL_FALSE);
}

void sfSound_setPitch(sfSound *sound, float pitch)
{
    alSourcef(sound->source, AL_PITCH, pitch);
}

void sfSound_setVolume(sfSound *sound, float volume)
{
    alSourcef(sound->source, AL_GAIN, volume / FULL_VOLUME);
}

void sfSound_play(sfSound *sound)
{
    alSourcePlay(sound->source);
}

void sfSound_stop(sfSound *sound)
{
    alSourceStop(sound->source);
}

void sfListener_setGlobalVolume(float volume)
{
    if (ensure_context()) {
        alListenerf(AL_GAIN, volume / FULL_VOLUME);
    }
}
