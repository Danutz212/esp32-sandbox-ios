// Esp32 Sandbox Wi-Fi demo for the ESP32, ESP32-S3 and ESP32-C3. It joins a network, shows a web page and
// opens its own access point as well. In the emulator any network name and password work; put yours here for a real board.
#include <WiFi.h>
#include <WebServer.h>
const char *SSID = "MyHomeWiFi", *PASS = "mypassword";
WebServer web(80);
int count = 0;

void page() {
  String h = "<!doctype html><meta name=viewport content='width=device-width'><title>ESP32</title><style>body{font:18px system-ui;max-width:30em;margin:3em auto;padding:0 1em}a{display:inline-block;padding:.6em 1.2em;background:#e9762b;color:#fff;border-radius:.4em;text-decoration:none}</style>";
  h += "<h1>Hello from the " + String(ESP.getChipModel()) + "</h1><p>Running for " + String(millis() / 1000) + " s, " + String(ESP.getFreeHeap() / 1024) + " kB of memory free, signal " + String(WiFi.RSSI()) + " dBm.</p>";
  h += "<p>The button was pressed " + String(count) + " times.</p><a href='/press'>Press</a>";
  web.send(200, "text/html", h);
}
void setup() {
  Serial.begin(115200); delay(300);
  Serial.printf("Joining %s\n", SSID); WiFi.mode(WIFI_AP_STA); WiFi.begin(SSID, PASS);
  while (WiFi.status() != WL_CONNECTED) delay(100);
  Serial.printf("Joined, address %s\n", WiFi.localIP().toString().c_str());
  WiFi.softAP("ESP32-Demo", "12345678"); Serial.printf("Own network ESP32-Demo, address %s\n", WiFi.softAPIP().toString().c_str());
  configTime(0, 0, "pool.ntp.org");
  web.on("/", page); web.on("/press", [] { count++; Serial.printf("Pressed %d times\n", count); web.sendHeader("Location", "/"); web.send(303); }); web.begin();
  Serial.println("Web page ready");
}
void loop() {
  web.handleClient(); delay(2);
  static bool told = false; struct tm t; if (!told && getLocalTime(&t, 0)) { told = true; Serial.println(&t, "Time from the internet: %F %T UTC"); }
}
