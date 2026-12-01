# OmniAqua · integração do painel e da bancada

## Estado da bancada

A equipe testou água em uma Kamoer 12 V, acionada pelo Monitor Serial. A apresentação prevê três bombas. O sketch de referência em cauahp/OmniAqua usa MG em D3 e agenda local própria. Para esta integração, grave o sketch deste repositório, em firmware/omniaqua_esp8266. Configure config.h a partir de config.example.h. O firmware inicia Wi-Fi e NTP ao receber alimentação.

| ID da API e MQTT | Canal | Pino |
|---|---|---|
| 1 | CA · Cálcio | D1 / GPIO5 |
| 2 | KH · Reserva alcalina | D2 / GPIO4 |
| 3 | MG · Magnésio | D5 / GPIO14 |

O banco guarda a calibração individual em bombas.vazao_ml_min. Multiplique a vazão medida em mL/s por 60. Os valores iniciais de 60 mL/min são para simulação. Ajuste cada canal antes do uso físico.

## Executar a etapa 1

1. Na raiz, execute `docker compose up -d`. O Compose inicia PostgreSQL e Mosquitto. O schema inicial é aplicado apenas em volume novo. Em banco existente, reaplique o schema e confira os agendamentos ativos antes de iniciar a API.
2. Em backend, instale com `npm install`, copie .env.example para .env e execute `npm start`. Em outro terminal na mesma pasta, execute `npm run simulate`. Use um único consumidor de bancada por vez (simulador ou placa) nos tópicos deste dispositivo.
3. Sirva a raiz em localhost, por exemplo com `python -m http.server 8000`. Abra o painel e envie uma dose por canal. Em GET /api/historico, procure o UUID retornado pelo disparo. ENVIADO registra a tentativa e CONCLUIDO registra o ACK.
4. Na Vercel use a raiz do repositório, o build configurado em vercel.json e a publicação de dist. Configure OMNIAQUA_API_URL com a URL HTTPS do backend terminada em /api e faça o redeploy. O build publica apenas index.html, css e js. A API e o broker precisam de hospedagem persistente acessível ao navegador e à placa, respectivamente.
5. Para a bancada física, encerre o simulador, ligue a placa com água em recipiente de teste e confira as confirmações por UUID. Verifique CA, KH e MG individualmente e depois em sequência. Compare o volume coletado com o solicitado.

## Contrato de dosagem

POST /api/bombas/{id}/dosar recebe volume_ml. A API calcula tempo_ms, grava o UUID e publica em omniaqua/bombas/comando sem retenção, com QoS 0. A mensagem inclui commandId, o alias comando_id, id_bomba, tempo_ms, timestamp Unix e session. A ESP anuncia em omniaqua/dispositivo/status um identificador novo por conexão, com LWT offline. A API recusa disparos sem sessão disponível. Uma conexão nova invalida comandos da anterior. O dispositivo aceita comandos recentes, memoriza os UUIDs pela janela de validade e executa uma bomba por vez, com até três pedidos em espera. A placa precisa sincronizar o relógio para receber doses MQTT.

O ACK em omniaqua/bombas/status contém comando_id, id_bomba e status. Cada conclusão debita o reservatório uma vez. Perda de rede ou de ACK pode deixar o resultado sem confirmação. Confira o histórico e a bancada antes de repetir uma dose.

## Pendências

Validar volume, reinício, perda de rede e os três motores em hardware. O teste serial integrado usa T para um pulso de bancada de um segundo no CA. Para acesso público aos atuadores, provisionar autenticação da API, broker com TLS e controle de acesso por tópico. O Mosquitto deste Compose usa acesso anônimo para bancada. A etapa 2 inclui validar o agendador persistente e implementar provisionamento/fallback Wi-Fi por LittleFS.
