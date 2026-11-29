#pragma once

#include <ESP8266WebServer.h>
#include <LittleFS.h>

struct ConfigRede {
  String ssid, senha, host, usuario, senhaMqtt;
  uint16_t porta;
};

ConfigRede rede{WIFI_SSID, WIFI_PASSWORD, MQTT_HOST, MQTT_USER, MQTT_PASS, MQTT_PORT};
ESP8266WebServer portal(80);
bool portalAtivo = false, armazenamentoDisponivel = false;
unsigned long reiniciarEm = 0;

bool configValida(const ConfigRede &c) {
  return c.ssid.length() && c.ssid.length() <= 32 &&
    c.senha.length() <= 64 && c.host.length() && c.host.length() <= 253 &&
    c.host.indexOf('/') < 0 && c.host.indexOf(':') < 0 && c.host.indexOf(' ') < 0 &&
    c.usuario.length() <= 128 && c.senhaMqtt.length() <= 128 && c.porta;
}

void carregarRede() {
  armazenamentoDisponivel = LittleFS.begin();
  if (!armazenamentoDisponivel) return;
  File arquivo = LittleFS.open("/rede.json", "r");
  if (!arquivo || arquivo.size() > 1024) return;
  StaticJsonDocument<1024> doc;
  if (deserializeJson(doc, arquivo)) return;
  ConfigRede salva{doc["ssid"] | "", doc["senha"] | "", doc["host"] | "",
    doc["usuario"] | "", doc["senhaMqtt"] | "", doc["porta"] | uint16_t(0)};
  if (configValida(salva)) rede = salva;
}

bool salvarRede(const ConfigRede &c) {
  if (!armazenamentoDisponivel) return false;
  File arquivo = LittleFS.open("/rede.tmp", "w");
  if (!arquivo) return false;
  StaticJsonDocument<1024> doc;
  doc["ssid"] = c.ssid;
  doc["senha"] = c.senha;
  doc["host"] = c.host;
  doc["porta"] = c.porta;
  doc["usuario"] = c.usuario;
  doc["senhaMqtt"] = c.senhaMqtt;
  bool gravou = !doc.overflowed() && serializeJson(doc, arquivo) == measureJson(doc);
  arquivo.close();
  return gravou && LittleFS.rename("/rede.tmp", "/rede.json");
}

bool abrirPortal() {
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();
  WiFi.mode(WIFI_AP_STA);
  char senhaTemporaria[17];
  snprintf(senhaTemporaria, sizeof(senhaTemporaria), "%08x%08x",
    (unsigned)os_random(), (unsigned)os_random());
#ifdef SENHA_PORTAL
  const char *senhaPortal = SENHA_PORTAL;
#else
  const char *senhaPortal = senhaTemporaria;
#endif
  String nome = "OmniAqua-" + String(ESP.getChipId(), HEX);
  if (!WiFi.softAP(nome.c_str(), senhaPortal)) {
    WiFi.setAutoReconnect(true);
    return false;
  }
  Serial.printf("Portal: %s, senha: %s, http://192.168.4.1\n", nome.c_str(), senhaPortal);
  portal.on("/", HTTP_GET, [] {
    portal.sendHeader("Cache-Control", "no-store");
    portal.send(200, "text/html; charset=utf-8", R"HTML(
<!doctype html><html lang="pt-BR"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Configurar OmniAqua</title>
<h1>Configurar OmniAqua</h1>
<form method="post" action="/rede" autocomplete="off">
<p><button type="button" id="buscar">Buscar redes</button>
<span id="busca-status" role="status"></span></p>
<p id="lista-redes" hidden><label>Redes encontradas
<select id="redes"><option value="">Escolha uma rede</option></select>
</label></p>
<p><label>Rede Wi-Fi (SSID) <input id="ssid" name="ssid" maxlength="32" required></label></p>
<p><label>Senha do Wi-Fi <input name="senha" type="password" maxlength="64"></label></p>
<p><label>IP ou nome do Mosquitto <input name="host" maxlength="253" required></label></p>
<p><label>Porta MQTT <input name="porta" type="number" value="1883" min="1" max="65535" required></label></p>
<p><label>Usuário MQTT <input name="usuario" maxlength="128"></label></p>
<p><label>Senha MQTT <input name="senhaMqtt" type="password" maxlength="128"></label></p>
<button>Salvar e reiniciar</button>
</form>
<script>
const buscar = document.getElementById('buscar');
const redes = document.getElementById('redes');
const lista = document.getElementById('lista-redes');
const statusBusca = document.getElementById('busca-status');
redes.addEventListener('change', () => {
  if (redes.value) document.getElementById('ssid').value = redes.value;
});
buscar.addEventListener('click', async () => {
  buscar.disabled = true;
  lista.hidden = true;
  redes.length = 1;
  statusBusca.textContent = 'Buscando redes...';
  try {
    let resposta = await fetch('/redes', { method: 'POST' });
    for (let tentativa = 0; resposta.status === 202 && tentativa < 20; tentativa++) {
      await new Promise(resolve => setTimeout(resolve, 500));
      resposta = await fetch('/redes');
    }
    if (resposta.status !== 200) throw new Error();
    const nomes = await resposta.json();
    for (const nome of new Set(nomes)) redes.add(new Option(nome, nome));
    lista.hidden = nomes.length === 0;
    statusBusca.textContent = nomes.length
      ? 'Selecione uma rede ou digite o nome.'
      : 'Nenhuma rede encontrada. Você pode digitar o nome.';
  } catch {
    statusBusca.textContent = 'Busca indisponível. Tente novamente ou digite o nome.';
  } finally {
    buscar.disabled = false;
  }
});
</script></html>)HTML");
  });
  portal.on("/redes", HTTP_POST, [] {
    portal.sendHeader("Cache-Control", "no-store");
    if (WiFi.scanNetworks(true) == WIFI_SCAN_FAILED) {
      portal.send(503);
      return;
    }
    portal.send(202);
  });
  portal.on("/redes", HTTP_GET, [] {
    portal.sendHeader("Cache-Control", "no-store");
    const int total = WiFi.scanComplete();
    if (total < 0) {
      portal.send(total == WIFI_SCAN_RUNNING ? 202 : 503);
      return;
    }
    DynamicJsonDocument nomes(4096);
    for (int indice = 0; indice < total && indice < 64; indice++) {
      String nome = WiFi.SSID(indice);
      if (nome.length()) nomes.add(nome);
    }
    WiFi.scanDelete();
    String resposta;
    serializeJson(nomes, resposta);
    portal.send(200, "application/json", resposta);
  });
  portal.on("/rede", HTTP_POST, [] {
    if (reiniciarEm) {
      portal.send(409, "text/plain", "Reinicio em andamento.");
      return;
    }
    String porta = portal.arg("porta");
    long numero = porta.toInt();
    ConfigRede nova{portal.arg("ssid"), portal.arg("senha"), portal.arg("host"),
      portal.arg("usuario"), portal.arg("senhaMqtt"), uint16_t(numero)};
    if (porta != String(numero) || numero < 1 || numero > 65535 || !configValida(nova)) {
      portal.send(400, "text/plain", "Confira os campos de rede e MQTT.");
      return;
    }
    if (!salvarRede(nova)) {
      portal.send(500, "text/plain", "A placa nao conseguiu gravar a configuracao.");
      return;
    }
    portal.send(200, "text/plain", "Configuracao salva. Reconecte ao Wi-Fi escolhido.");
    reiniciarEm = millis() + 1200;
  });
  portal.begin();
  portalAtivo = true;
  return true;
}
