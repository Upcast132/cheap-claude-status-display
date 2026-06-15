#include "framework.h"
#include "layout.h"
int main(){
  const char* cfg = R"({"widgets":[
    {"id":"w1","type":"uso_semanal","x":0,"y":24,"w":220,"h":20},
    {"id":"w2","type":"reloj","x":260,"y":0,"w":60,"h":16},
    {"id":"bad","type":"texto","x":300,"y":0,"w":100,"h":16}
  ]})";
  std::vector<Widget> ws;
  CHECK(parseLayout(cfg, ws));
  CHECK_EQ((int)ws.size(), 3);
  CHECK(ws[0].type=="uso_semanal");
  CHECK(inBounds(ws[1]));         // 260+60=320 ok
  CHECK(!inBounds(ws[2]));        // 300+100=400 se sale de 320
  RUN_DONE();
}
