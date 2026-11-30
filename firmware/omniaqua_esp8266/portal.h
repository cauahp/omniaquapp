#pragma once

#include <DNSServer.h>
#include <ESP8266WebServer.h>
#include <LittleFS.h>

struct ConfigRede {
  String ssid, senha, host, usuario, senhaMqtt;
  uint16_t porta;
};

ConfigRede rede{WIFI_SSID, WIFI_PASSWORD, MQTT_HOST, MQTT_USER, MQTT_PASS, MQTT_PORT};
ESP8266WebServer portal(80);
DNSServer dnsPortal;
bool portalAtivo = false, armazenamentoDisponivel = false;
unsigned long reiniciarEm = 0;

bool configValida(const ConfigRede &c) {
  return c.ssid.length() && c.ssid.length() <= 32 &&
    c.senha.length() <= 64 && c.host.length() <= 253 &&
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
#ifdef OMNIAQUA_NUVEM
  const char *senhaPortal = NUVEM_SENHA_PORTAL;
#elif defined(SENHA_PORTAL)
  const char *senhaPortal = SENHA_PORTAL;
#else
  const char *senhaPortal = senhaTemporaria;
#endif
  String nome = "OmniAqua-" + String(ESP.getChipId(), HEX);
  if (!WiFi.softAP(nome.c_str(), senhaPortal)) {
    WiFi.setAutoReconnect(true);
    return false;
  }
  const IPAddress ipPortal = WiFi.softAPIP();
  const String enderecoPortal = String("http://") + ipPortal.toString() + "/";
  dnsPortal.start(53, "*", ipPortal);
  Serial.printf("Portal: %s, senha: %s, %s\n", nome.c_str(), senhaPortal,
    enderecoPortal.c_str());
  portal.onNotFound([enderecoPortal] {
    if (portal.method() != HTTP_GET && portal.method() != HTTP_HEAD) {
      portal.send(404, "text/plain", "Pagina nao encontrada.");
      return;
    }
    // Redireciona as checagens HTTP de conectividade do celular para o portal.
    portal.sendHeader("Cache-Control", "no-store");
    portal.sendHeader("Location", enderecoPortal);
    portal.send(302, "text/plain", "");
  });
  portal.on("/", HTTP_GET, [] {
    portal.sendHeader("Cache-Control", "no-store");
    static const char pagina[] PROGMEM = R"HTML(
<!doctype html><html lang="pt-BR"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Conectar OmniAqua</title>
<style>
*{box-sizing:border-box}
body{margin:0;padding:24px 16px;background:#ecf6f5;color:#102e38;font:16px/1.5 system-ui,sans-serif}
main{max-width:440px;margin:auto;padding:clamp(18px,5vw,30px);background:#fff;border:1px solid #cce3e1;border-radius:24px;box-shadow:0 12px 36px #15475412}
.brand{color:#006a66;font-weight:750;margin:0 0 12px}
h1{margin:0;font-size:1.75rem;line-height:1.2}
p{margin:8px 0 18px;color:#48636c}
label{display:block;margin:14px 0;font-weight:650}
input,select,button{width:100%;min-height:46px;font:inherit;border-radius:12px}
input,select{margin-top:5px;border:1px solid #a9c6c5;background:#f7fbfb;color:#102e38;padding:8px 12px}
button{font-weight:700;cursor:pointer;border:0}
button:disabled{opacity:.55;cursor:wait}
.scan{background:#dff2ef;color:#005b56}
.primary{background:#006a66;color:#fff;margin-top:18px}
details{border-top:1px solid #dce9e8;padding-top:14px;margin-top:20px}
summary{cursor:pointer;color:#315b63;font-weight:650}
#busca-status{display:block;margin-top:6px;font-size:.875rem;color:#48636c}
</style>
<body><main>
<p class="brand">OmniAqua</p>
<h1>Conectar ao Wi-Fi</h1>
<p>Escolha uma rede de 2,4 GHz para o seu OmniAqua.</p>
<form method="post" action="/rede" autocomplete="off">
<button class="scan" type="button" id="buscar">Buscar redes</button>
<span id="busca-status" role="status"></span>
<div id="lista-redes" hidden><label>Redes encontradas
<select id="redes"><option value="">Escolha uma rede</option></select>
</label></div>
<label>Nome da rede<input id="ssid" name="ssid" maxlength="32" autocapitalize="none" spellcheck="false" required></label>
<label>Senha do Wi-Fi<input name="senha" type="password" maxlength="64"></label>
)HTML"
#ifndef OMNIAQUA_NUVEM
R"HTML(<details>
<summary>Configurações avançadas</summary>
<p>Para configurar o servidor de dosagem na bancada. Deixe o endereço em branco para manter o servidor atual.</p>
<label>Endereço do Mosquitto<input name="host" maxlength="253" autocapitalize="none" spellcheck="false"></label>
<label>Porta MQTT<input name="porta" inputmode="numeric" placeholder="1883"></label>
<label>Usuário MQTT<input name="usuario" maxlength="128"></label>
<label>Senha MQTT<input name="senhaMqtt" type="password" maxlength="128"></label>
</details>)HTML"
#endif
R"HTML(
<button class="primary">Salvar Wi-Fi</button>
</form></main>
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
</script></body></html>)HTML";
    portal.send_P(200, PSTR("text/html; charset=utf-8"), pagina);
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
    ConfigRede nova = rede;
    nova.ssid = portal.arg("ssid");
    nova.senha = portal.arg("senha");
#ifndef OMNIAQUA_NUVEM
    String host = portal.arg("host");
    host.trim();
    if (host.length()) {
      const String porta = portal.arg("porta");
      const long numero = porta.length() ? porta.toInt() : rede.porta;
      if (numero < 1 || numero > 65535 || (porta.length() && porta != String(numero))) {
        portal.send(400, "text/plain; charset=utf-8", "Informe uma porta MQTT válida.");
        return;
      }
      nova.host = host;
      nova.porta = uint16_t(numero);
      nova.usuario = portal.arg("usuario");
      nova.senhaMqtt = portal.arg("senhaMqtt");
    }
#endif
    if (!configValida(nova)) {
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
