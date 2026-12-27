#pragma once
#include "AgentState.h"
#include "PageManager.h"

// Fills the state with made-up sessions and changes it every few seconds.
// Over serial: 0-6 holds one state, a resumes the cycle, s sends a screenshot.
void demoLoop(AgentState& state, PageManager& pages);
