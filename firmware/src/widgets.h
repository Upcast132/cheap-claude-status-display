#pragma once
#include <vector>
#include "layout.h"
#include "model.h"
// nowEpoch para countdowns/"hace X"; lastEpoch = epoch del último snapshot.
void renderWidgets(const std::vector<Widget>& ws, const ClaudeData& d, long nowEpoch, long lastEpoch);
