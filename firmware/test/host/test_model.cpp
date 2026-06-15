#include "framework.h"
#include "model.h"
int main() {
  const char* json = R"({
    "generated_at":"2026-06-14T13:00:00.000Z",
    "daily":{"tokens":1200000,"input":1000000,"output":200000,"cost_usd":5.2},
    "weekly":{"tokens":1920000,"cost_usd":9.3},
    "top_model":{"id":"claude-opus-4-8","display":"Opus 4.8","share":0.875},
    "sessions_today":2,
    "reset":{"block5h":{"ends_at":"2026-06-14T15:00:00.000Z","source":"ccusage","available":true},
             "weekly":{"ends_at":null,"source":"official","available":false}},
    "limit":{"weekly_pct":null,"source":"official","available":false}
  })";
  ClaudeData d;
  CHECK(parseData(json, d));
  CHECK_EQ(d.dailyTokens, 1200000L);
  CHECK_EQ(d.weeklyTokens, 1920000L);
  CHECK(d.topModelDisplay == "Opus 4.8");
  CHECK_EQ(d.sessionsToday, 2);
  CHECK(d.block5hAvailable);
  CHECK(d.block5hEndsAt == "2026-06-14T15:00:00.000Z");
  CHECK(!d.weeklyAvailable);
  CHECK(!d.limitAvailable);

  ClaudeData bad;
  CHECK(!parseData("no es json", bad));
  RUN_DONE();
}
