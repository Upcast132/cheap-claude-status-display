#include "framework.h"
#include "snapshot.h"
int main(){
  CHECK_EQ(ageSeconds(1000, 1125), 125L);
  CHECK_EQ(ageSeconds(0, 0), 0L);          // sin snapshot → 0
  CHECK(isFresh(1000, 1050, 60));          // 50 < 60
  CHECK(!isFresh(1000, 1200, 60));         // 200 > 60
  RUN_DONE();
}
