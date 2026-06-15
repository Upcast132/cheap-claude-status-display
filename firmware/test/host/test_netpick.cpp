#include "framework.h"
#include "netpick.h"
int main(){
  std::vector<std::string> known = {"Casa","Trabajo"};
  std::vector<ScanItem> scan = {{"Vecino",-40},{"Trabajo",-70},{"Casa",-55}};
  CHECK(pickBest(known, scan) == "Casa");        // -55 > -70
  std::vector<ScanItem> none = {{"Vecino",-40}};
  CHECK(pickBest(known, none) == "");            // ninguna conocida
  RUN_DONE();
}
