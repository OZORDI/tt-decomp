// The smallest thing that can be called a test framework.
#pragma once

#include <cstdlib>
#include <iostream>

#define CHECK(condition)                                                              \
  do {                                                                                \
    if (!(condition)) {                                                               \
      std::cerr << __FILE__ << ':' << __LINE__ << ": not true: " #condition << '\n'; \
      std::exit(1);                                                                   \
    }                                                                                 \
  } while (false)
