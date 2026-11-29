// Stage alongside the production certificate sources as described in README.md.
#include <ESP8266WiFi.h>
#include "ProviderTrust.h"
#include "ProviderRoots.h"

using model_api::ProviderTrust;

bool CheckRoots(const String& badBundle) {
  {
    ProviderTrust roots;
    if (roots.Load(model_api::DefaultRoots, sizeof(model_api::DefaultRoots) - 1) != ProviderTrust::Result::Ready) {
      return false;
    }
    br_x509_minimal_context* validator = new (std::nothrow) br_x509_minimal_context{};
    if (!validator) {
      return false;
    }
    roots.installCertStore(validator);
    const bool valid = validator->trust_anchors_num == 3;
    delete validator;
    if (!valid) {
      return false;
    }
  }
  ProviderTrust invalid;
  return invalid.Load(badBundle.c_str(), badBundle.length()) == ProviderTrust::Result::Invalid;
}

void setup() {
  Serial.begin(115200);
  WiFi.persistent(false);
  WiFi.mode(WIFI_OFF);
  delay(100);
  String badBundle(FPSTR(model_api::DefaultRoots));
  if (badBundle.length() != sizeof(model_api::DefaultRoots) - 1 ||
      !badBundle.concat(F("-----BEGIN CERTIFICATE-----\nMAMCAQE=\n-----END CERTIFICATE-----\n")) ||
      !CheckRoots(badBundle)) {
    Serial.println(F("FAIL: warm-up"));
    return;
  }
  const auto baseline = ESP.getFreeHeap();
  for (unsigned cycle = 1; cycle <= 1000; ++cycle) {
    if (!CheckRoots(badBundle)) {
      Serial.printf("FAIL: certificate parse at cycle %u\n", cycle);
      return;
    }
    yield();
    const auto available = ESP.getFreeHeap();
    if (available != baseline) {
      Serial.printf("FAIL: cycle=%u baseline=%u free=%u\n", cycle, baseline, available);
      return;
    }
  }
  Serial.printf("PASS: 1000 cycles, free=%u\n", baseline);
}

void loop() { delay(1000); }
