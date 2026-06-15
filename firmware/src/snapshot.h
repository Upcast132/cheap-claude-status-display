#pragma once
long ageSeconds(long lastEpoch, long nowEpoch);  // 0 si lastEpoch<=0
bool isFresh(long lastEpoch, long nowEpoch, long maxAgeSec);
