#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Ticker.h>
#include <time.h>
extern "C" {
#include <user_interface.h>
}
#if __has_include("omniaqua.secrets.h")
#include "omniaqua.secrets.h"
#else
#include "config.example.h"
#endif
#if __has_include("omniaqua.cloud.secrets.h")
#define OMNIAQUA_NUVEM
#include "omniaqua.cloud.secrets.h"
#include <WiFiClientSecureBearSSL.h>
#endif
#include "portal.h"

constexpr uint8_t PIN_BOMBA_CA = D1, PIN_BOMBA_KH = D2, PIN_BOMBA_MG = D5;
const uint8_t pins[] = {PIN_BOMBA_CA, PIN_BOMBA_KH, PIN_BOMBA_MG};
struct Dose { char id[37]; int channel; unsigned duration; };
void ack(const Dose &dose, const char *status);
Dose pending[3], active{};
unsigned count = 0;
struct Seen { char id[37]; time_t expires; };
Seen recent[32]{};
#ifdef OMNIAQUA_NUVEM
BearSSL::WiFiClientSecure transport;
BearSSL::X509List raizBroker(NUVEM_CA);
#else
WiFiClient transport;
#endif
PubSubClient broker(transport);
Ticker cutoff;
volatile bool finished = false;
char session[17];
unsigned long lastAttempt = 0;
unsigned long inicioWifi = 0;
bool wifiConectou = false;

void ack(const Dose &dose, const char *status) {
  StaticJsonDocument<192> doc;
  doc["comando_id"] = dose.id;
  doc["id_bomba"] = dose.channel;
  doc["status"] = status;
  char output[192];
  serializeJson(doc, output, sizeof(output));
  broker.publish(TOPICO_STATUS, output);
}

void stopMotor() {
  digitalWrite(pins[active.channel - 1], LOW);
  if (!strcmp(active.id, "serial")) digitalWrite(PIN_BOMBA_KH, LOW);
  finished = true;
}

void receive(char*, byte* bytes, unsigned length) {
  StaticJsonDocument<512> doc;
  if (deserializeJson(doc, bytes, length)) return;
  const char *id = doc["commandId"] | "";
  if (strlen(id) != 36 || strcmp(doc["session"] | "", session)) return;
  Dose dose{};
  strcpy(dose.id, id);
  dose.channel = doc["id_bomba"] | 0;
  dose.duration = doc["tempo_ms"] | 0U;
  time_t now = time(nullptr), issued = doc["timestamp"] | 0L;
  if (now < 1700000000 || issued > now + 2 || issued < now - 15) return;
  if (dose.channel < 1 || dose.channel > 3 || !dose.duration || dose.duration > TEMPO_MAX_SEGURANCA_MS) {
    ack(dose, "ERRO_PARAMETRO_INVALIDO");
    return;
  }
  Seen *slot = nullptr;
  for (auto &entry : recent) {
    if (entry.expires < now) slot = &entry;
    else if (!strcmp(entry.id, id)) return;
  }
  if (!slot || count == 3) { ack(dose, "ERRO_FILA_CHEIA"); return; }
  strcpy(slot->id, id);
  slot->expires = issued + 15;
  pending[count++] = dose;
}

void setup() {
  for (auto pin : pins) { digitalWrite(pin, LOW); pinMode(pin, OUTPUT); }
  Serial.begin(115200);
  WiFi.persistent(false);
  carregarRede();
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(rede.ssid.c_str(), rede.senha.c_str());
  inicioWifi = millis();
  configTime(0, 0, "pool.ntp.org", "time.google.com");
#ifdef OMNIAQUA_NUVEM
  transport.setTrustAnchors(&raizBroker);
  broker.setServer(NUVEM_HOST, NUVEM_PORTA);
#else
  broker.setServer(rede.host.c_str(), rede.porta);
#endif
  broker.setCallback(receive);
  broker.setBufferSize(512);
}

void loop() {
  if (portalAtivo) {
    dnsPortal.processNextRequest();
    portal.handleClient();
    if (reiniciarEm && (long)(millis() - reiniciarEm) >= 0) ESP.restart();
    return;
  }

  if (!wifiConectou && WiFi.status() == WL_CONNECTED) {
    wifiConectou = true;
    Serial.printf("Wi-Fi conectado. IP: %s\n", WiFi.localIP().toString().c_str());
#ifndef OMNIAQUA_NUVEM
    if (!rede.host.length()) Serial.println("Servidor MQTT ainda nao configurado.");
#endif
  }
  if (!wifiConectou && millis() - inicioWifi >= 25000) {
    if (abrirPortal()) return;
    WiFi.mode(WIFI_STA);
    WiFi.begin(rede.ssid.c_str(), rede.senha.c_str());
    inicioWifi = millis();
  }
  bool connected = WiFi.status() == WL_CONNECTED && broker.connected();
  if (finished) {
    finished = false;
    if (connected && strcmp(active.id, "serial")) ack(active, "CONCLUIDO");
    active.channel = 0;
  }
  while (Serial.available()) {
    int comando = Serial.read();
    if (active.channel || count) continue;
    if (comando == 'C') {
      if (connected && broker.publish(TOPICO_LWT, "offline", true)) broker.disconnect();
      transport.stop();
      if (abrirPortal()) return;
      WiFi.mode(WIFI_STA);
      WiFi.begin(rede.ssid.c_str(), rede.senha.c_str());
      inicioWifi = millis();
      wifiConectou = false;
      return;
    }
    if (comando != 'T') continue;
    active = Dose{"serial", 1, 1000};
    digitalWrite(PIN_BOMBA_CA, HIGH);
    digitalWrite(PIN_BOMBA_KH, HIGH);
    cutoff.once_ms(active.duration, stopMotor);
  }
  if (!connected) {
    count = 0;
    if (active.channel && strcmp(active.id, "serial")) {
      cutoff.detach();
      digitalWrite(pins[active.channel - 1], LOW);
      active.channel = 0;
      finished = false;
    }
    if (WiFi.status() != WL_CONNECTED) transport.stop();
    if (active.channel) return;
#ifdef OMNIAQUA_NUVEM
    const char *usuario = NUVEM_USUARIO, *senha = NUVEM_SENHA;
    const bool servidorConfigurado = true;
#else
    const char *usuario = rede.usuario.c_str(), *senha = rede.senhaMqtt.c_str();
    const bool servidorConfigurado = rede.host.length() > 0;
#endif
    if (servidorConfigurado && WiFi.status() == WL_CONNECTED &&
        time(nullptr) > 1700000000 && millis() - lastAttempt >= 3000) {
      lastAttempt = millis();
      if (broker.connect(MQTT_CLIENT_ID, usuario, senha, TOPICO_LWT, 1, true, "offline")) {
        snprintf(session, sizeof(session), "%08x%08x", (unsigned)os_random(), (unsigned)os_random());
        if (broker.subscribe(TOPICO_COMANDO, 0)) broker.publish(TOPICO_LWT, session, true);
      }
    }
    return;
  }
  if (!broker.loop()) return;
  if (!active.channel && count) {
    active = pending[0];
    for (unsigned i = 1; i < count; i++) pending[i-1] = pending[i];
    count--;
    digitalWrite(pins[active.channel - 1], HIGH);
    cutoff.once_ms(active.duration, stopMotor);
  }
}
