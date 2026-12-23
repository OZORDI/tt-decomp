/**
 * rage_cm.hpp — the rage::cm* operator library.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 *   rage_cm_types.hpp      values, ports, port signatures and helpers       rage_cm.cpp
 *   rage_cm_base.hpp       cmOperator and the generic port handling         rage_cm.cpp
 *   rage_cm_math.hpp       operators that depend only on their inputs       rage_cm_arithmetic.cpp, rage_cm_logic.cpp,
 *                                                                           rage_cm_vector.cpp
 *   rage_cm_state.hpp      selection, state, approaches and probes          rage_cm_branch.cpp, rage_cm_state.cpp,
 *                                                                           rage_cm_approach.cpp, rage_cm_probe.cpp
 *   rage_cm_value_set.hpp  tuning values                                    rage_cm_value_set.cpp
 *
 * The machines that hold and run operators have headers of their own:
 *
 *   rage_cm_tuning_set.hpp     tuning values in files                       rage_cm_tuning_set.cpp
 *   rage_cm_reporter.hpp       values for the game                          rage_cm_reporter.cpp
 *   rage_cm_operator_list.hpp  the operators of a block                     rage_cm_operator_list.cpp
 *   rage_cm_block.hpp          cmBlock and cmBlockBank                      rage_cm_block.cpp
 *   rage_cm_action.hpp         blocks that compute something                rage_cm_action.cpp
 *   rage_cm_machine.hpp        blocks that are state machines               rage_cm_machine.cpp
 */
#pragma once

#include "rage_cm_types.hpp"
#include "rage_cm_base.hpp"
#include "rage_cm_math.hpp"
#include "rage_cm_state.hpp"
#include "rage_cm_value_set.hpp"
