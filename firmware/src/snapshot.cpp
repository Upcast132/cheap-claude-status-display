#include "snapshot.h"
long ageSeconds(long last, long now){ if(last<=0) return 0; long a=now-last; return a<0?0:a; }
bool isFresh(long last, long now, long maxAge){ return last>0 && (now-last)>=0 && (now-last)<=maxAge; }
