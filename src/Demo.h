#pragma once
#include "AgentState.h"
#include "Shell.h"

// Fills the state with made-up sessions and changes it every few seconds.
// Commands over serial, one per line:
//   !0 to !6            hold one state        !a  resume the cycle
//   !s                  send a screenshot     !f  report the frame time
//   !t x0 y0 x1 y1 ms   fake a touch or swipe
void demoLoop(AgentState& state, Shell& shell);

Widget* demoWidget();  // second widget, so there is something to swipe to
