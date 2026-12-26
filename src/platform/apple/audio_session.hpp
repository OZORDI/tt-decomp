/**
 * audio_session.hpp — tells the sound output that the microphone is used, which iOS wants to know
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. In host_audio.mm.
 */
#pragma once

/** Any thread. Does nothing on the Mac. */
void audioSession_SetRecording(bool isRecording);
