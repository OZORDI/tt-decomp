/**
 * movie_converter.hpp — turns a Bink movie into one that Apple's systems play
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The same as tools/assets/movies.py.
 */
#pragma once

#include <atomic>
#include <string>

#include "installer/byte_source.hpp"

/** VERSION in tools/assets/movies.py: the folder that the game looks into. */
constexpr int kMovieVersion = 1;

/** Writes a movie. Throws installer::Error if it does not work, and installer::Stopped if `pStop` becomes true. */
void movieConverter_Convert(const installer::SourcePtr& source, const std::string& path, const std::atomic<bool>* pStop);
/** False if the program was built without the decoder. */
bool movieConverter_IsAvailable();
