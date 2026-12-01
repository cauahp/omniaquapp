# 🌊 OmniAqua — Dosador Automatizado para Aquários (IoT)

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![ESP8266](https://img.shields.io/badge/Hardware-ESP8266%20%7C%20MOSFET%20IRLZ44N-red.svg)](#hardware-e-embarcados)
[![MQTT](https://img.shields.io/badge/Messaging-MQTT%20QoS1-orange.svg)](#arquitetura-do-sistema)
[![PostgreSQL](https://img.shields.io/badge/Database-PostgreSQL%2016-blue.svg)](#banco-de-dados)
[![Tailwind CSS](https://img.shields.io/badge/Styling-Tailwind%20CSS-teal.svg)](#frontend)

**OmniAqua** é uma plataforma IoT completa e de código aberto para automação de dosagem periódica de suplementos líquidos (Cálcio, Reserva Alcalina/KH, Magnésio e Fertilizantes) em aquários marinhos e plantados de água doce.

---

## 📌 Arquitetura do Sistema

O projeto adota o padrão **Publish/Subscribe (Pub/Sub) assíncrono via MQTT**, desacoplando a interface web e a inteligência de negócios do atuador físico.

```mermaid
flowchart LR
    UI["Frontend Web<br>(Vanilla JS / MVC)"] -->|"HTTP REST"| API["Backend Node.js<br>(Express + Cron)"]
    API <-->|"Persistência"| DB[("PostgreSQL 16")]
    API -->|"MQTT: omniaqua/bombas/comando"| Broker{{"Broker MQTT<br>(Eclipse Mosquitto)"}}
    Broker -->|"Subscribe"| ESP["ESP8266 (C++)<br>Controle Não-Bloqueante"]
    ESP -->|"Gate 3.3V"| MOSFET["MOSFET IRLZ44N"]
    MOSFET -->|"12V DC"| Bomba["Bomba Kamoer"]
    ESP -.->|"ACK: omniaqua/bombas/status"| Broker
```

Para uma análise aprofundada de requisitos, contratos de mensageria JSON e To-Do lists de cada time, consulte o **[Documento de Transição Técnica (HANDOFF_OmniAqua.md)](./HANDOFF_OmniAqua.md)**.

---

## 📂 Estrutura do Repositório

```text
omniaquapp/
├── backend/
│   ├── database/
│   │   └── schema.sql                # Script DDL do banco e seeds iniciais
│   ├── scripts/
│   │   └── simulate_esp8266.js       # Simulador MQTT da placa para testes sem hardware
│   ├── src/                          # API REST, agendador cron e cliente MQTT
│   ├── .env.example                  # Variáveis de ambiente
│   └── package.json                  # Dependências do backend
├── firmware/
│   ├── omniaqua_esp8266/
│   │   ├── omniaqua_esp8266.ino      # Firmware C++ completo (MQTT, ArduinoJson, millis)
│   │   └── config.example.h          # Modelo de credenciais Wi-Fi e MQTT
│   └── platformio.ini                # Configuração para desenvolvedores PlatformIO
├── mosquitto/
│   └── config/
│       └── mosquitto.conf            # Configuração do broker local Mosquitto
├── css/
│   └── styles.css                    # Folha de estilos e animações aquáticas
├── js/
│   ├── controllers/
│   │   └── AppController.js          # Orquestrador de eventos e concorrência MVC
│   ├── services/
│   │   └── PumpService.js            # Camada de comunicação com a API REST / Mock
│   ├── views/
│   │   ├── FeedbackView.js           # Feedback visual e toasts acessíveis
│   │   ├── OceanView.js              # Animação marinha interativa em Canvas
│   │   └── PumpView.js               # Renderização dinâmica dos cartões das bombas
│   └── main.js                       # Ponto de entrada do Frontend
├── docker-compose.yml                # Sobe PostgreSQL e Mosquitto com 1 comando
├── index.html                        # Dashboard responsivo com Tailwind CSS
├── HANDOFF_OmniAqua.md               # Documentação técnica e To-Do lists detalhadas
├── LICENSE                           # Licença MIT
└── README.md                         # Documentação principal
```

---

## 🚀 Como Executar Localmente

### 1. Pré-requisitos
- [Git](https://git-scm.com/)
- [Docker](https://www.docker.com/) e Docker Compose
- [Node.js](https://nodejs.org/) (versão 18+)
- [Arduino IDE](https://www.arduino.cc/) ou [PlatformIO](https://platformio.org/) (para quem for programar na placa)

---

### 2. Subir a Infraestrutura Local (Banco + Broker MQTT)
Na raiz do repositório, execute:

```bash
docker compose up -d
```

Isso inicializa automaticamente:
- **Broker MQTT (Eclipse Mosquitto):** Porta `1883`
- **Banco PostgreSQL 16:** Porta local `127.0.0.1:15432` com as tabelas e dados iniciais já populados via [`backend/database/schema.sql`](./backend/database/schema.sql)

---

### 3. Rodar o Frontend (Dashboard)
Como o projeto utiliza **JavaScript Modular nativo (ES Modules com `type="module"`)**, os navegadores modernos bloqueiam a abertura direta por dois cliques no arquivo (`file:///`) por regras de segurança (CORS). É necessário rodar através de um servidor HTTP local:

#### Opção A: VS Code (Recomendada / Mais Fácil - Sem Terminal)
1. Instale a extensão oficial **[Live Server](https://marketplace.visualstudio.com/items?itemName=ritwickdey.LiveServer)** no seu VS Code.
2. Clique com o botão direito sobre o arquivo [`index.html`](./index.html) e selecione **"Open with Live Server"**.
3. O painel abrirá automaticamente em `http://localhost:5500` com recarregamento em tempo real (hot-reload).

#### Opção B: Via Node.js (`npx serve`)
```bash
# Executa na porta 8000 (para não conflitar com a API na porta 3000)
npx serve -l 8000 .
```
Acesse em: [http://localhost:8000](http://localhost:8000)

#### Opção C: Via Python
```bash
# No Windows:
python -m http.server 8000

# No macOS ou Linux:
python3 -m http.server 8000
```
Acesse em: [http://localhost:8000](http://localhost:8000)

---

### 4. Rodar o Backend (API REST + Scheduler MQTT)
```bash
cd backend
npm install
cp .env.example .env
npm run dev
```
A API iniciará na porta `3000` conectando ao banco PostgreSQL e ao Mosquitto.

---

### 5. Testar sem a Placa Física (Simulador ESP8266)
Se você estiver desenvolvendo a API ou a interface e não tiver a placa ESP8266 em mãos, execute o simulador em um terminal separado:

```bash
cd backend
npm run simulate
```
O simulador conecta ao Mosquitto, recebe os comandos de dosagem via MQTT, emula o tempo da bomba ligada e responde com a confirmação (ACK) automaticamente!

---

### 6. Gravar o Firmware no ESP8266 Físico

1. Acesse o diretório `firmware/omniaqua_esp8266/`.
2. Duplique o arquivo `config.example.h` e renomeie a cópia para `omniaqua.secrets.h`:
   ```bash
   cp config.example.h omniaqua.secrets.h
   ```
3. Abra o `omniaqua.secrets.h` e insira o SSID/senha do seu Wi-Fi e o IP da sua máquina com o Broker MQTT (o arquivo `omniaqua.secrets.h` já está protegido pelo `.gitignore`).
4. Abra `omniaqua_esp8266.ino` na Arduino IDE ou abra a pasta `firmware/` no PlatformIO.
5. Bibliotecas necessárias: `PubSubClient` e `ArduinoJson` (já configuradas no `platformio.ini`).
6. Conecte a placa via USB e faça o upload para a porta COM correspondente.

---

## 🛡️ Proteções Elétricas e de Software
- **Isolação e Nível Lógico:** O transistor MOSFET canal N **IRLZ44N** é acionado pelo pino `D1` (GPIO 5) a 3.3V com resistor limitador (220Ω) e resistor pull-down (10kΩ ao GND) para impedir disparos acidentais no boot.
- **Proteção Contra EMF Reversa:** Diodo flyback **1N4007** em paralelo reverso com os terminais do motor da bomba peristáltica.
- **Fail-Safe de Firmware:** Trava máxima de tempo no microcontrolador (`TEMPO_MAX_SEGURANCA_MS = 30000`). Se um comando solicitar dosagem maior que 30 segundos, a placa rejeita e reporta erro imediatamente, impedindo acidentes com os animais aquáticos.

---

## 📄 Licença
Distribuído sob a licença [MIT](LICENSE).
## Trocar a rede Wi-Fi da ESP8266

Grave o sketch `firmware/omniaqua_esp8266/omniaqua_esp8266.ino` uma vez com o
suporte ao portal. Depois, para trocar de rede, abra o Monitor Serial em
115200 e envie `C` com as bombas ociosas. Se o Wi-Fi salvo não conectar
durante os primeiros 25 segundos, a placa também tenta abrir o portal.

Conecte o celular à rede `OmniAqua-…`, usando a senha exibida no Monitor
Serial. Para usar uma senha conhecida em campo, defina `SENHA_PORTAL` como
uma string de 8 a 63 caracteres no `omniaqua.secrets.h` local antes da gravação.
Abra `http://192.168.4.1/` ou use o link em **Configurar Wi-Fi da ESP** no
painel. Escolha o Wi-Fi, informe a senha e toque em **Salvar Wi-Fi**. A placa
grava a configuração e reinicia. Durante o portal, a placa fica fora do MQTT.

Na primeira configuração da bancada, abra **Configurações avançadas** e
informe o IP ou nome do Mosquitto. A porta padrão é 1883. Use usuário e senha
se o servidor exigir. Para trocar só o Wi-Fi, mantenha o endereço em branco
para preservar os dados MQTT já gravados. É possível salvar só o Wi-Fi
antes de definir o servidor, mas a dosagem pelo painel depende do MQTT.

Em cada local, a ESP precisa de Wi-Fi de 2,4 GHz, acesso ao Mosquitto e
sincronização de horário via NTP. Se levar o notebook que roda o Mosquitto,
use o IP dele na rede do local. Redes com login institucional, portal de
acesso ou isolamento entre aparelhos podem exigir uma rede IoT autorizada
pelo campus ou um hotspot para a demonstração.

## Instalação na nuvem para um equipamento

O Dockerfile da raiz publica painel e API no mesmo endereço HTTPS. Uma instância Node mantém a sessão MQTT e o agendador de Recife. Os dados ficam no Neon. O painel pede o login do operador deste equipamento. Para esta instalação, entregue ao operador o endereço do painel, o login e a senha do Wi-Fi de configuração impressa na etiqueta.

1. Crie um projeto PostgreSQL **Free** no Neon. Use um banco destinado ao OmniAqua. Guarde a string de conexão nos segredos do serviço de hospedagem e use `sslmode=verify-full`. O serviço aplica o schema no início e preserva os dados existentes.
2. Crie um broker privado **EMQX Cloud Serverless** com **Spend Limit 0**. Anote o hostname TLS, a porta e baixe o certificado CA. Crie dois usuários distintos com autorização por tópico, negando os demais acessos. A API publica em `omniaqua/bombas/comando` e lê `omniaqua/bombas/status` e `omniaqua/dispositivo/status`. A ESP lê comandos e publica nos dois tópicos de status.
3. Em um projeto **Sandbox** no Northflank, use um serviço combinado com **uma réplica**, o Dockerfile e o contexto de build na raiz deste código. Publique a porta HTTP interna 3000 com HTTPS gerenciado. Configure os segredos abaixo antes de iniciar. Use uma verificação TCP na porta 3000 caso configure uma sonda de saúde. Use estratégia de substituição sem sobreposição das réplicas para manter um único agendador.
4. Copie `firmware/omniaqua_esp8266/nuvem.example.h` para `omniaqua.cloud.secrets.h` na mesma pasta. Preencha os valores do usuário MQTT da ESP e cole a CA em PEM entre os parênteses do literal. Escolha uma senha de portal exclusiva e entregue-a na etiqueta. Grave o sketch uma vez. Essa versão exibe somente os campos Wi-Fi e usa o broker provisionado mesmo que haja um endereço antigo salvo na placa.
5. Ligue o equipamento. Se a rede salva estiver indisponível, o portal abre após cerca de 25 segundos. Conecte-se à rede OmniAqua pelo celular, escolha o Wi-Fi de 2,4 GHz e salve. Em outra rede, abra o painel, entre com o login e confira o indicador Online. Na bancada com água, valide uma dose manual e uma agendada com o painel fechado. Confira a confirmação no histórico e o volume coletado.

| Variável do serviço | Valor |
|---|---|
| DATABASE_URL | URL privada do Neon com verificação TLS |
| MQTT_BROKER_URL | mqtts://HOST:8883 (use a porta informada pelo broker) |
| MQTT_USERNAME e MQTT_PASSWORD | Credenciais exclusivas da API |
| MQTT_CA_PEM | CA do broker em PEM quando necessária, aceita quebras de linha ou a sequência literal de barra invertida e n |
| PAINEL_USUARIO e PAINEL_SENHA | Login do operador e senha aleatória de pelo menos 20 caracteres |
| TZ_AGENDAMENTOS | America/Recife |

O navegador acessa a API na mesma origem, em `/api`. Esta implantação atende um aquário por instalação. O broker e o agendador precisam estar disponíveis no horário da dose. Acompanhe as cotas dos planos gratuitos, principalmente se deixar o painel visível continuamente.
