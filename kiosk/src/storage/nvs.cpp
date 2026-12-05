#include "storage/nvs.h"

#include <Preferences.h>
#include <cstring>

#include "domain/text.h"

#ifndef KIOSK_DEFAULT_ID
#define KIOSK_DEFAULT_ID "kiosk"
#endif
#ifndef KIOSK_DEFAULT_BROKER_HOST
#define KIOSK_DEFAULT_BROKER_HOST "192.168.1.10"
#endif
#ifndef KIOSK_DEFAULT_BROKER_PORT
#define KIOSK_DEFAULT_BROKER_PORT 1883
#endif
#ifndef KIOSK_WIFI_SSID
#define KIOSK_WIFI_SSID ""
#endif
#ifndef KIOSK_WIFI_PASSWORD
#define KIOSK_WIFI_PASSWORD ""
#endif

namespace storage {
namespace {

// siteConfigured is true when scripts/load_site_env.py ran for this build. A build
// without it compiles against the fallbacks below, which look correct and are not.
constexpr bool kSiteConfigured =
#ifdef KIOSK_SITE_CONFIGURED
    true;
#else
    false;
#endif

constexpr const char* kNamespace = "kiosk";

}  // namespace

bool load(Settings& out) {
  std::memset(&out, 0, sizeof(out));
  domain::copyText(out.kioskId, KIOSK_DEFAULT_ID);
  domain::copyText(out.brokerHost, KIOSK_DEFAULT_BROKER_HOST);
  out.brokerPort = KIOSK_DEFAULT_BROKER_PORT;
  domain::copyText(out.wifiSsid, KIOSK_WIFI_SSID);
  domain::copyText(out.wifiPassword, KIOSK_WIFI_PASSWORD);

  Preferences prefs;
  if (!prefs.begin(kNamespace, true)) {
    return false;
  }

  String id = prefs.getString("kiosk_id", "");
  String host = prefs.getString("broker_host", "");
  const uint16_t port = prefs.getUShort("broker_port", 0);
  String ssid = prefs.getString("wifi_ssid", "");
  String password = prefs.getString("wifi_password", "");
  prefs.end();

  if (id.length() > 0) {
    domain::copyText(out.kioskId, id.c_str());
  }
  if (host.length() > 0) {
    domain::copyText(out.brokerHost, host.c_str());
  }
  if (port != 0) {
    out.brokerPort = port;
  }
  // NVS wins over the build flags, so a device that has been provisioned keeps its
  // own network even if the firmware was built for a different one.
  if (ssid.length() > 0) {
    domain::copyTextInto(out.wifiSsid, sizeof(out.wifiSsid), ssid.c_str());
    domain::copyTextInto(out.wifiPassword, sizeof(out.wifiPassword), password.c_str());
  }

  return out.kioskId[0] != '\0' && out.brokerHost[0] != '\0';
}

bool hasWifi(const Settings& settings) { return settings.wifiSsid[0] != '\0'; }

bool siteConfigured() { return kSiteConfigured; }

bool saveWifi(const char* ssid, const char* password) {
  if (ssid == nullptr || ssid[0] == '\0') {
    return false;
  }
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) {
    return false;
  }
  // An empty password is a valid open network, so only the ssid has to land.
  prefs.putString("wifi_password", password == nullptr ? "" : password);
  const bool ok = prefs.putString("wifi_ssid", ssid) > 0;
  prefs.end();
  return ok;
}

bool saveKioskId(const char* kioskId) {
  if (kioskId == nullptr || kioskId[0] == '\0') {
    return false;
  }
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) {
    return false;
  }
  const bool ok = prefs.putString("kiosk_id", kioskId) > 0;
  prefs.end();
  return ok;
}

}  // namespace storage
