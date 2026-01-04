#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

// --- WIFI & MQTT CONFIG ---
const char* WIFI_SSID = "CORTADO";
const char* WIFI_PASS = "Cortado24";

const char* MQTT_BROKER = "192.168.0.195"; 
const int MQTT_PORT = 8883;
const char* MQTT_USER = "espuser";
const char* MQTT_PASS = "esppass";
const char* MQTT_TOPIC = "access_control/decision";

// CA certificate
const char* ca_cert = R"EOF(
-----BEGIN CERTIFICATE-----
MIIDETCCAfmgAwIBAgIUJ7Lx427A1Ij2vPt2TkHX/08GxPowDQYJKoZIhvcNAQEL
BQAwGDEWMBQGA1UEAwwNMTkyLjE2OC4wLjE5NTAeFw0yNjAxMDQxNTIyMjlaFw0y
NzAxMDQxNTIyMjlaMBgxFjAUBgNVBAMMDTE5Mi4xNjguMC4xOTUwggEiMA0GCSqG
SIb3DQEBAQUAA4IBDwAwggEKAoIBAQCP60MHOuKKFKbJLuaiupDNb/vxG/3V6np5
u5GGqUnyNA4E2eXjbQsYZub4dsTSBnBlZEs2S84XTkcdFVYDI5n0SiFF912OlsJu
wzeVx+gd5GBOx9VqFavbi90fe3gJh7j350bQq3wDskyNbJKDNStIoCNxtutK91QW
+bZCSbb/YO0H+wbSqE8AY0fJHTooB9FY4Aoi9ZuMK62DN2VuwchSSGDhz/0W6gdF
n4TdqIsDoO1YwakQCeX6OFxPLBNyKhC2sTv3SwfvkGqqT+fmSHB8K/qfQ9RvbFwW
VVyYz1yII089l0wszbtZy3qqPpimjVt4WIRozOiE+K6exqhD9Dz5AgMBAAGjUzBR
MB0GA1UdDgQWBBRPuRSBUlsmbcQD6UbhNJp4lwWClzAfBgNVHSMEGDAWgBRPuRSB
UlsmbcQD6UbhNJp4lwWClzAPBgNVHRMBAf8EBTADAQH/MA0GCSqGSIb3DQEBCwUA
A4IBAQB7n9qhDrsB3hYoovHnmAytg+bnfjzumNS9Z9J8FI/JtPugcE1W4QkPvm/5
mdMsOeTxBJVJdYAHFmuPBBfyalNoDrvKvidd5z43xS0nv2TXCFDhfkx0l/upwq2f
lt9vErlCq1GdvBqL2paiaYgYjBIC+ZPGQAaWND12Y/5DVHgUx/hIc0qSqZAZh2XX
J474uZlS2Ulx37QrIc+IDOnBZyn7Tp6+sUcz3czJ8lp4ODnKTrF0o3fOMRMGI/m5
YG+rW0jXduAg0/9DLL6fvTtTwLDpuSX7i0up1TawtDTWG7PpVe/O6zyyQ2MxBdSA
gNr+nB/Ttw31D/3aW8/GoDmOIf46
-----END CERTIFICATE-----
)EOF";

// --- PINS (Kept your corrected wiring 27=Red, 26=Green) ---
const byte PIN_RGB_R  = 26; 
const byte PIN_RGB_G  = 27; 
const byte PIN_RGB_B  = 14;

// --- STATE MANAGEMENT ---
int systemState = 0; // 0=Blue, 1=Green, 2=Red

WiFiClientSecure wifiClient;
PubSubClient client(wifiClient);

// --- RGB HELPER ---
void setRGB(bool r, bool g, bool b) {
  digitalWrite(PIN_RGB_R, r);
  digitalWrite(PIN_RGB_G, g);
  digitalWrite(PIN_RGB_B, b);
}

#define BLUE  setRGB(0, 0, 1)
#define GREEN setRGB(0, 1, 0)
#define RED   setRGB(1, 0, 0)

// --- MQTT CALLBACK ---
void mqttCallback(char* topic, byte* payload, unsigned int length) {
    String message;
    for (unsigned int i = 0; i < length; i++) message += (char)payload[i];

    StaticJsonDocument<256> doc;
    if (deserializeJson(doc, message) != DeserializationError::Ok) return;

    const char* decision = doc["decision"];

    // 1. ACCESS GRANTED -> Green
    if (strcmp(decision, "GRANTED") == 0) {
        // Only change if not already Green
        if (systemState != 1) {
            Serial.println("STATUS: ACCESS GRANTED (Green)");
            GREEN;
            systemState = 1;
        }
    }
    // 2. ACCESS DENIED -> Red
    else if (strcmp(decision, "DENIED") == 0) {
        // Only change if not already Red
        if (systemState != 2) {
            Serial.println("STATUS: ACCESS DENIED (Red)");
            RED;
            systemState = 2;
        }
    }
    // 3. NO ONE -> Blue
    else if (strcmp(decision, "NO_ONE") == 0) {
        // Only change if not already Blue
        if (systemState != 0) {
            Serial.println("STATUS: IDLE (Blue)");
            BLUE;
            systemState = 0;
        }
    }
}

// --- CONNECT HELPERS ---
void reconnectMQTT() {
  while (!client.connected()) {
    Serial.print("Connecting to MQTT...");
    if (client.connect("ESP32_SmartLock")) {
      Serial.println(" Connected!");
      client.subscribe(MQTT_TOPIC);
    } else {
      Serial.println(" Failed, retrying...");
      delay(2000);
    }
  }
}

void setupWiFi() {
  Serial.println("Connecting WiFi...");
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }
  Serial.println("WiFi Connected!");
}

void setup() {
  Serial.begin(115200);

  pinMode(PIN_RGB_R, OUTPUT);
  pinMode(PIN_RGB_G, OUTPUT);
  pinMode(PIN_RGB_B, OUTPUT);

  // Initial State: Blue
  BLUE; 

  setupWiFi();
  wifiClient.setCACert(ca_cert);

  client.setServer(MQTT_BROKER, MQTT_PORT);
  client.setCallback(mqttCallback);
}

void loop() {
  if (!client.connected()) reconnectMQTT();
  client.loop();

  // 🛑 NO TIMER HERE!
  // The LED will stay the color it is until Python sends a new command.
}