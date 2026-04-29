#define TINY_GSM_MODEM_SIM800
#include <TinyGsmClient.h>
#include <ArduinoHttpClient.h>
#include <ArduinoJson.h>

// --- CONFIGURATION MATÉRIELLE (LilyGo T-Call V1.3 Officiel) ---
#define MODEM_RX 26
#define MODEM_TX 27
#define MODEM_PWRKEY 4
#define MODEM_RST 5
#define MODEM_POWER_ON 23
#define SENSOR_PIN 34

// --- CONFIGURATION RÉSEAU & BACKEND ---
const char apn[] = "internet";
const char gprsUser[] = "";
const char gprsPass[] = "";

// URL du tunnel public (Cloudflare quick tunnel créé)
// Remplacez par votre URL si vous relancez un tunnel différent
const char server[] = "guards-attempting-connect-timber.trycloudflare.com";
// Adresses IP publiques du service (utilisées pour test DNS/fallback). Ces IP
// viennent du `nslookup` et peuvent changer.
const char serverIp1[] = "104.16.230.132";
const char serverIp2[] = "104.16.231.132";
const int port = 80;
const int altPort = 8080;
const char resource[] = "/api/ingest/gsm";

// Clé d'API (doit correspondre au backend)
const char apiKey[] = "dev-admin-bootstrap-key";

// Simulation settings (useful for testing without wiring the physical sensor)
// Set SIMULATE_SENSOR to 1 to use the simulated values below.
// Set SIMULATE_TRIGGER to 1 to force a triggered state (will attempt SMS if true).
#define SIMULATE_SENSOR 1
#define SIMULATE_TRIGGER 0
#define SIMULATED_RAW_VALUE 600

// --- INITIALISATION ---
HardwareSerial SerialAT(1);
TinyGsm modem(SerialAT);
TinyGsmClient client(modem);

void setup()
{
  Serial.begin(115200);
  delay(1000);

  // Alimentation SIM800L
  pinMode(MODEM_POWER_ON, OUTPUT);
  digitalWrite(MODEM_POWER_ON, HIGH);

  pinMode(MODEM_PWRKEY, OUTPUT);
  digitalWrite(MODEM_PWRKEY, LOW);
  delay(1000);
  digitalWrite(MODEM_PWRKEY, HIGH);

  SerialAT.begin(115200, SERIAL_8N1, MODEM_RX, MODEM_TX);
  delay(3000);

  // Activer le debug AT (affiche les échanges AT dans le Moniteur Série)
  SerialAT.setDebugOutput(true);

  Serial.println("Initialisation du modem...");
  if (!modem.restart())
  {
    Serial.println("Échec redémarrage modem");
    return;
  }

  Serial.print("Connexion au réseau mobile...");
  if (!modem.waitForNetwork(60000L))
  {
    Serial.println(" Échec réseau");
    return;
  }
  Serial.println(" Connecté !");

  Serial.print("Connexion GPRS...");
  if (!modem.gprsConnect(apn, gprsUser, gprsPass))
  {
    Serial.println(" Échec GPRS");
  }
  else
  {
    Serial.println(" GPRS OK !");
    Serial.print("Modem info: ");
    Serial.println(modem.getModemInfo());
    Serial.print("Signal quality (RSSI): ");
    Serial.println(modem.getSignalQuality());
  }
}

void loop()
{
#if SIMULATE_SENSOR
  int rawValue = SIMULATED_RAW_VALUE; // valeur simulée (change si besoin)
  bool isTriggered = (SIMULATE_TRIGGER != 0) ? true : (rawValue > 500);
#else
  int rawValue = analogRead(SENSOR_PIN);
  bool isTriggered = (rawValue > 500);
#endif

  StaticJsonDocument<300> doc;
  doc["trapId"] = "PIEGE_RODENT_01";
  doc["deviceId"] = "ESP32_WROVER_EYA";
  doc["rssi"] = modem.getSignalQuality();

  JsonObject decoded = doc.createNestedObject("decoded");
  decoded["triggered"] = isTriggered;
  decoded["batteryPct"] = 85;
  decoded["sensorValue"] = rawValue;

  String jsonPayload;
  serializeJson(doc, jsonPayload);

  Serial.println("Envoi HTTP au backend...");
  // Diagnostic: tenter une connexion TCP via TinyGsmClient avant la requête
  auto testTcp = [&](const char *ip, int p) -> bool
  {
    Serial.print("Test TCP ");
    Serial.print(ip);
    Serial.print(":");
    Serial.print(p);
    Serial.println(" ...");
    if (!client.connect(ip, p))
    {
      Serial.println("  -> echec TCP");
      return false;
    }
    else
    {
      Serial.println("  -> TCP OK");
      client.stop();
      return true;
    }
  };

  Serial.println("Tests TCP diagnostics:");
  bool okIp1 = testTcp(serverIp1, port); // tunnel IP 1
  bool okIp2 = testTcp(serverIp2, port); // tunnel IP 2
  testTcp("1.1.1.1", 80);                // Cloudflare DNS anycast (test HTTP port)
  testTcp("93.184.216.34", 80);          // example.com (test HTTP)

  // Test DNS resolution via modem by attempting a connect to hostname
  bool okHost = false;
  Serial.println("Test connect(host) for DNS (modem) ...");
  if (client.connect(server, port))
  {
    Serial.println("  -> connect(host) OK");
    client.stop();
    okHost = true;
  }
  else
  {
    Serial.println("  -> connect(host) echec");
  }

  // Choisir l'hôte/port à utiliser (préférer le nom si DNS fonctionne)
  const char *useHost = server;
  int usePort = port;
  if (!okHost)
  {
    if (okIp1)
      useHost = serverIp1;
    else if (okIp2)
      useHost = serverIp2;
    else
    {
      Serial.println("Aucune route TCP vers le tunnel détectée. Re-essayer plus tard.");
      delay(20000);
      return;
    }
  }

  // Construire et envoyer la requête HTTP avec retries
  int maxAttempts = 3;
  int statusCode = 0;
  String response;
  for (int attempt = 1; attempt <= maxAttempts; ++attempt)
  {
    Serial.print("HTTP attempt ");
    Serial.print(attempt);
    Serial.println("...");
    HttpClient localHttp(client, useHost, usePort);
    localHttp.beginRequest();
    localHttp.post(resource);
    // Si on utilise une IP en lieu du nom, ajouter l'en-tête Host requis
    if (!okHost)
      localHttp.sendHeader("Host", server);
    localHttp.sendHeader("Content-Type", "application/json");
    localHttp.sendHeader("bypass-tunnel-reminder", "true");
    localHttp.sendHeader("x-api-key", apiKey);
    localHttp.sendHeader("Content-Length", String(jsonPayload.length()));
    localHttp.print(jsonPayload);
    localHttp.endRequest();

    statusCode = localHttp.responseStatusCode();
    response = localHttp.responseBody();
    Serial.print("Statut HTTP: ");
    Serial.println(statusCode);
    Serial.print("Reponse: ");
    Serial.println(response);

    if (statusCode == 200)
      break;
    // close and retry
    client.stop();
    if (attempt < maxAttempts)
    {
      Serial.println("HTTP non-200, retrying in 5s...");
      delay(5000);
    }
  }

  // Fermer la connexion TCP proprement
  client.stop();

  if (isTriggered)
  {
    Serial.println("ALERTE ! Envoi SMS...");
    String message = "Alerte : Le piege PIEGE_RODENT_01 a ete declenche !";
    bool smsOk = modem.sendSMS("+21655479646", message);
    Serial.print("sendSMS returned: ");
    Serial.println(smsOk ? "OK" : "FAIL");
  }

  delay(20000);
}
