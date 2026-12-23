/**
 * holder.cpp — the holders of rage::atAny whose types need no other header
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The functions at 0x82123478..0x821235C8 load a rage::fragTypeChild, see physics/frag_type_child.cpp.
 */
#include "holder.h"

template class rage::atAny::Holder<float>;
template class rage::atAny::Holder<int>;
