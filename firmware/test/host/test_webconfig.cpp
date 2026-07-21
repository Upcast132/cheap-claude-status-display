#include "framework.h"
#include "webconfig.h"
#include <ArduinoJson.h>

static void checkSchemaRejected(const std::string& json) {
  WebConfigResult result = webconfigPrepare(json, "{}");
  CHECK(result.error == WebConfigError::InvalidSchema);
  CHECK(result.json.empty());
}

int main() {
  const std::string bridgeSecret = "token-de-prueba";
  const std::string wifiSecret = "clave-de-prueba";
  const std::string stored =
    R"({"bridge":{"host":"claude-bridge.local","token":")" + bridgeSecret +
    R"("},"wifi":[{"ssid":"casa","pass":")" + wifiSecret +
    R"("},{"ssid":"abierta","pass":""}],"display":{"brightness":80}})";

  WebConfigResult redacted = webconfigRedact(stored);
  CHECK(redacted.ok());
  CHECK(redacted.json.find(bridgeSecret) == std::string::npos);
  CHECK(redacted.json.find(wifiSecret) == std::string::npos);

  JsonDocument doc;
  CHECK(!deserializeJson(doc, redacted.json));
  CHECK(std::string(doc["bridge"]["token"] | "missing") == "");
  CHECK(std::string(doc["wifi"][0]["pass"] | "missing") == "");
  CHECK(std::string(doc["wifi"][1]["pass"] | "missing") == "");
  CHECK_EQ(doc["display"]["brightness"].as<int>(), 80);

  const std::string valid = R"({
    "bridge":{"port":65535,"poll_seconds":5},
    "widgets":[{"id":"full","type":"texto","x":0,"y":0,"w":320,"h":240}]
  })";
  WebConfigResult prepared = webconfigPrepare(valid, "{}");
  CHECK(prepared.ok());
  JsonDocument preparedDoc;
  CHECK(!deserializeJson(preparedDoc, prepared.json));
  CHECK_EQ(preparedDoc["bridge"]["port"].as<int>(), 65535);

  WebConfigResult defaults = webconfigPrepare("{}", "{}");
  CHECK(defaults.ok());

  WebConfigResult upperBounds = webconfigPrepare(
    R"({"bridge":{"port":1,"poll_seconds":3600},"widgets":[]})", "{}");
  CHECK(upperBounds.ok());

  WebConfigResult visibleBoolean = webconfigPrepare(
    R"({"widgets":[{"id":"hidden","type":"texto","x":0,"y":0,"w":1,"h":1,"visible":false}]})",
    "{}");
  CHECK(visibleBoolean.ok());

  WebConfigResult weeklyScale = webconfigPrepare(
    R"({"widgets":[{"id":"weekly","type":"uso_semanal","x":0,"y":0,"w":220,"h":20,"options":{"max_tokens":100000000}}]})",
    "{}");
  CHECK(weeklyScale.ok());

  // GET /api/config migra el reset combinado para que la página muestre dos
  // widgets separados, sin alterar tamaño, visibilidad ni opciones.
  WebConfigResult migratedView = webconfigRedact(R"({"widgets":[
    {"id":"reset","type":"reset_countdown","x":8,"y":120,"w":260,"h":20,
     "visible":false,"options":{"accent":"orange"}}
  ]})");
  CHECK(migratedView.ok());
  JsonDocument migratedViewDoc;
  CHECK(!deserializeJson(migratedViewDoc, migratedView.json));
  JsonArrayConst migratedViewWidgets = migratedViewDoc["widgets"].as<JsonArrayConst>();
  CHECK_EQ((int)migratedViewWidgets.size(), 2);
  if (migratedViewWidgets.size() == 2) {
    CHECK(std::string(migratedViewWidgets[0]["id"] | "") == "reset-diario");
    CHECK(std::string(migratedViewWidgets[0]["type"] | "") == "reset_diario");
    CHECK(std::string(migratedViewWidgets[1]["id"] | "") == "reset-semanal");
    CHECK(std::string(migratedViewWidgets[1]["type"] | "") == "reset_semanal");
    CHECK_EQ(migratedViewWidgets[0]["w"].as<int>(), migratedViewWidgets[1]["w"].as<int>());
    CHECK_EQ(migratedViewWidgets[0]["h"].as<int>(), migratedViewWidgets[1]["h"].as<int>());
    CHECK_EQ(migratedViewWidgets[1]["y"].as<int>(), 144);
    CHECK(!migratedViewWidgets[0]["visible"].as<bool>());
    CHECK(!migratedViewWidgets[1]["visible"].as<bool>());
    CHECK(std::string(migratedViewWidgets[0]["options"]["accent"] | "") == "orange");
    CHECK(std::string(migratedViewWidgets[1]["options"]["accent"] | "") == "orange");
  }

  // Un POST proveniente de una página antigua también queda normalizado.
  WebConfigResult migratedPost = webconfigPrepare(R"({"widgets":[
    {"id":"legacy","type":"reset_countdown","x":8,"y":120,"w":260,"h":20}
  ]})", "{}");
  CHECK(migratedPost.ok());
  JsonDocument migratedPostDoc;
  CHECK(!deserializeJson(migratedPostDoc, migratedPost.json));
  CHECK_EQ((int)migratedPostDoc["widgets"].as<JsonArrayConst>().size(), 2);
  CHECK(std::string(migratedPostDoc["widgets"][0]["type"] | "") == "reset_diario");
  CHECK(std::string(migratedPostDoc["widgets"][1]["type"] | "") == "reset_semanal");

  CHECK(webconfigPrepare("{", "{}").error == WebConfigError::InvalidJson);
  CHECK(webconfigPrepare("[]", "{}").error == WebConfigError::InvalidRoot);
  CHECK(webconfigRedact("{").error == WebConfigError::InvalidJson);
  CHECK(webconfigRedact("[]").error == WebConfigError::InvalidRoot);

  checkSchemaRejected(R"({"bridge":[]})");
  checkSchemaRejected(R"({"bridge":{"poll_seconds":4}})");
  checkSchemaRejected(R"({"bridge":{"poll_seconds":3601}})");
  checkSchemaRejected(R"({"bridge":{"poll_seconds":5.5}})");
  checkSchemaRejected(R"({"bridge":{"poll_seconds":"5"}})");
  checkSchemaRejected(R"({"bridge":{"port":0}})");
  checkSchemaRejected(R"({"bridge":{"port":65536}})");
  checkSchemaRejected(R"({"bridge":{"token":7}})");
  checkSchemaRejected(R"({"wifi":{}})");
  checkSchemaRejected(R"({"wifi":[7]})");
  checkSchemaRejected(R"({"wifi":[{"pass":"clave"}]})");
  checkSchemaRejected(R"({"wifi":[{"ssid":"","pass":"clave"}]})");
  checkSchemaRejected(R"({"wifi":[{"ssid":"casa","pass":7}]})");
  checkSchemaRejected(R"({"widgets":{}})");
  checkSchemaRejected(R"({"widgets":[7]})");
  checkSchemaRejected(R"({"widgets":[{"type":"texto","x":0,"y":0,"w":1,"h":1}]})");
  checkSchemaRejected(R"({"widgets":[{"id":"","type":"texto","x":0,"y":0,"w":1,"h":1}]})");
  checkSchemaRejected(R"({"widgets":[{"id":"a","type":"","x":0,"y":0,"w":1,"h":1}]})");
  checkSchemaRejected(R"({"widgets":[{"id":"a","type":"texto","x":-1,"y":0,"w":1,"h":1}]})");
  checkSchemaRejected(R"({"widgets":[{"id":"a","type":"texto","x":0,"y":0,"w":0,"h":1}]})");
  checkSchemaRejected(R"({"widgets":[{"id":"a","type":"texto","x":319,"y":0,"w":2,"h":1}]})");
  checkSchemaRejected(R"({"widgets":[{"id":"a","type":"texto","x":0,"y":239,"w":1,"h":2}]})");
  checkSchemaRejected(R"({"widgets":[{"id":"a","type":"texto","x":0,"y":0,"w":1,"h":1,"visible":"false"}]})");
  checkSchemaRejected(R"({"widgets":[{"id":"a","type":"texto","x":0,"y":0,"w":1,"h":1,"visible":0}]})");
  checkSchemaRejected(R"({"widgets":[{"id":"a","type":"texto","x":0,"y":0,"w":1,"h":1,"visible":null}]})");
  checkSchemaRejected(R"({"widgets":[{"id":"a","type":"uso_semanal","x":0,"y":0,"w":1,"h":1,"options":{"max_tokens":0}}]})");
  checkSchemaRejected(R"({"widgets":[{"id":"a","type":"uso_semanal","x":0,"y":0,"w":1,"h":1,"options":{"max_tokens":2000000001}}]})");
  checkSchemaRejected(R"({"widgets":[{"id":"a","type":"uso_semanal","x":0,"y":0,"w":1,"h":1,"options":{"max_tokens":"100000000"}}]})");

  std::string tooManyWidgets = R"({"widgets":[)";
  for (int i = 0; i < 33; i++) {
    if (i != 0) tooManyWidgets += ',';
    tooManyWidgets += R"({"id":"a","type":"texto","x":0,"y":0,"w":1,"h":1})";
  }
  tooManyWidgets += "]}";
  checkSchemaRejected(tooManyWidgets);

  const std::string oldToken = "token-anterior";
  const std::string oldHomePass = "clave-casa-anterior";
  const std::string oldOfficePass = "clave-oficina-anterior";
  const std::string current =
    R"({"bridge":{"port":8787,"token":")" + oldToken +
    R"("},"wifi":[{"ssid":"casa","pass":")" + oldHomePass +
    R"("},{"ssid":"oficina","pass":")" + oldOfficePass +
    R"("}],"widgets":[]})";

  WebConfigResult currentView = webconfigRedact(current);
  CHECK(currentView.ok());
  WebConfigResult roundTrip = webconfigPrepare(currentView.json, current);
  CHECK(roundTrip.ok());
  JsonDocument roundTripDoc;
  CHECK(!deserializeJson(roundTripDoc, roundTrip.json));
  CHECK(std::string(roundTripDoc["bridge"]["token"] | "") == oldToken);
  CHECK(std::string(roundTripDoc["wifi"][0]["pass"] | "") == oldHomePass);
  CHECK(std::string(roundTripDoc["wifi"][1]["pass"] | "") == oldOfficePass);

  const std::string formattedCurrent =
    "{\n  \"bridge\": {\"token\": \"token-formateado\"},\n"
    "  \"wifi\": [{\"ssid\": \"casa\", \"pass\": \"clave-formateada\"}],\n"
    "  \"widgets\": []\n}\n";
  WebConfigResult formattedView = webconfigRedact(formattedCurrent);
  CHECK(formattedView.ok());
  WebConfigResult unchanged = webconfigPrepare(formattedView.json, formattedCurrent);
  CHECK(unchanged.ok());
  CHECK(unchanged.json == formattedCurrent);

  WebConfigResult absentSecrets = webconfigPrepare(
    R"({"bridge":{"port":8787},"wifi":[{"ssid":"casa"},{"ssid":"nueva","pass":""}],"widgets":[]})",
    current);
  CHECK(absentSecrets.ok());
  JsonDocument absentDoc;
  CHECK(!deserializeJson(absentDoc, absentSecrets.json));
  CHECK(std::string(absentDoc["bridge"]["token"] | "") == oldToken);
  CHECK(std::string(absentDoc["wifi"][0]["pass"] | "") == oldHomePass);
  CHECK(std::string(absentDoc["wifi"][1]["pass"] | "missing") == "");

  const std::string newToken = "token-nuevo";
  const std::string newOfficePass = "clave-oficina-nueva";
  const std::string replacements =
    R"({"bridge":{"token":")" + newToken +
    R"("},"wifi":[{"ssid":"oficina","pass":")" + newOfficePass + R"("}]})";
  WebConfigResult replaced = webconfigPrepare(replacements, current);
  CHECK(replaced.ok());
  JsonDocument replacedDoc;
  CHECK(!deserializeJson(replacedDoc, replaced.json));
  CHECK(std::string(replacedDoc["bridge"]["token"] | "") == newToken);
  CHECK(std::string(replacedDoc["wifi"][0]["pass"] | "") == newOfficePass);

  const std::string recoveryConfig =
    R"({"bridge":{"port":9000,"poll_seconds":30},"display":{"brightness":55},"widgets":[]})";
  WebConfigResult recoveredTruncated = webconfigPrepare(recoveryConfig, "{");
  CHECK(recoveredTruncated.ok());
  JsonDocument recoveredTruncatedDoc;
  CHECK(!deserializeJson(recoveredTruncatedDoc, recoveredTruncated.json));
  CHECK_EQ(recoveredTruncatedDoc["bridge"]["port"].as<int>(), 9000);
  CHECK_EQ(recoveredTruncatedDoc["bridge"]["poll_seconds"].as<int>(), 30);
  CHECK_EQ(recoveredTruncatedDoc["display"]["brightness"].as<int>(), 55);

  WebConfigResult recoveredEmpty = webconfigPrepare("{}", "{");
  CHECK(recoveredEmpty.ok());
  JsonDocument recoveredEmptyDoc;
  CHECK(!deserializeJson(recoveredEmptyDoc, recoveredEmpty.json));
  CHECK(recoveredEmptyDoc.is<JsonObject>());

  const std::string recoveryToken = "token-de-recuperacion";
  const std::string recoveryPass = "clave-de-recuperacion";
  const std::string recoveryWithSecrets =
    R"({"bridge":{"token":")" + recoveryToken +
    R"("},"wifi":[{"ssid":"nueva","pass":")" + recoveryPass + R"("}]})";
  WebConfigResult recoveredWrongRoot = webconfigPrepare(recoveryWithSecrets, "[]");
  CHECK(recoveredWrongRoot.ok());
  JsonDocument recoveredWrongRootDoc;
  CHECK(!deserializeJson(recoveredWrongRootDoc, recoveredWrongRoot.json));
  CHECK(std::string(recoveredWrongRootDoc["bridge"]["token"] | "") == recoveryToken);
  CHECK(std::string(recoveredWrongRootDoc["wifi"][0]["pass"] | "") == recoveryPass);
  CHECK(webconfigPrepare(R"({"wifi":[{"ssid":"nueva","pass":""}]})", "").ok());

  RUN_DONE();
}
