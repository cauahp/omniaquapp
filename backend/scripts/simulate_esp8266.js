import "dotenv/config";
import mqtt from "mqtt";
import { randomBytes } from "node:crypto";

const command = process.env.MQTT_TOPIC_COMMAND || "omniaqua/bombas/comando";
const status = process.env.MQTT_TOPIC_STATUS || "omniaqua/bombas/status";
const presence = process.env.MQTT_TOPIC_LWT || "omniaqua/dispositivo/status";
const client = mqtt.connect(process.env.MQTT_BROKER_URL || "mqtt://localhost:1883", {
  clean: true, queueQoSZero: false, username: process.env.MQTT_USERNAME,
  password: process.env.MQTT_PASSWORD,
  will: { topic: presence, payload: "offline", qos: 1, retain: true }
});
let session, timer;
const queue = [];
const recent = new Map();
function ack(dose, result) {
  client.publish(status, JSON.stringify({ comando_id: dose.commandId, id_bomba: dose.id_bomba, status: result }));
}
function run() {
  if (timer || !queue.length) return;
  const dose = queue.shift();
  console.log("Ligada", ["CA", "KH", "MG"][dose.id_bomba - 1], dose.commandId);
  timer = setTimeout(() => {
    timer = undefined;
    ack(dose, "CONCLUIDO");
    run();
  }, dose.tempo_ms);
}
client.on("connect", () => {
  session = randomBytes(8).toString("hex");
  client.subscribe(command, { qos: 0 }, err => {
    if (!err) client.publish(presence, session, { retain: true });
  });
});
client.on("close", () => {
  session = undefined;
  clearTimeout(timer);
  timer = undefined;
  queue.length = 0;
  recent.clear();
});
client.on("message", (topic, bytes) => {
  let dose;
  try { dose = JSON.parse(bytes); } catch { return; }
  if (!dose || !session || dose.session !== session || typeof dose.commandId !== "string" || dose.commandId.length !== 36) return;
  const now = Math.floor(Date.now()/1000);
  if (!Number.isInteger(dose.timestamp) || dose.timestamp < now - 15 || dose.timestamp > now + 2) return;
  for (const [id, expiry] of recent) if (expiry < now) recent.delete(id);
  if (recent.has(dose.commandId)) return;
  if (![1,2,3].includes(dose.id_bomba) || !Number.isInteger(dose.tempo_ms) ||
      dose.tempo_ms < 1 || dose.tempo_ms > 30000) return ack(dose, "ERRO_PARAMETRO_INVALIDO");
  if (queue.length >= 3 || recent.size >= 32) return ack(dose, "ERRO_FILA_CHEIA");
  recent.set(dose.commandId, dose.timestamp + 15);
  queue.push(dose);
  run();
});

let encerrando = false;

function desligarSimulador() {
  if (encerrando) return;
  encerrando = true;

  console.log(
    "[SIMULADOR ESP8266] Encerrando dispositivo..."
  );

  const limite = setTimeout(() => {
    process.exit(1);
  }, 3000);

  client.publish(
    presence,
    "offline",
    { qos: 1, retain: true },
    (erro) => {
      if (erro) {
        console.error(
          "[SIMULADOR ESP8266] Erro ao informar desligamento:",
          erro.message
        );

        process.exit(1);
        return;
      }

      client.end(false, () => {
        clearTimeout(limite);
        process.exit(0);
      });
    }
  );
}

process.on("SIGINT", desligarSimulador);
process.on("SIGTERM", desligarSimulador);

