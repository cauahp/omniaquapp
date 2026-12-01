import { createHash, timingSafeEqual } from "node:crypto";

export function validarAmbienteNuvem(env) {
  if (!/^postgres(?:ql)?:$/.test(new URL(env.DATABASE_URL).protocol) ||
      new URL(env.DATABASE_URL).searchParams.get("sslmode") !== "verify-full") {
    throw new Error("Configure DATABASE_URL do Neon com sslmode=verify-full.");
  }
  if (new URL(env.MQTT_BROKER_URL).protocol !== "mqtts:" || !env.MQTT_USERNAME || !env.MQTT_PASSWORD) {
    throw new Error("Configure o broker MQTT com TLS, usuário e senha.");
  }
  if (!env.PAINEL_USUARIO || env.PAINEL_USUARIO.includes(":") || (env.PAINEL_SENHA || "").length < 20) {
    throw new Error("Configure PAINEL_USUARIO e uma senha de pelo menos 20 caracteres.");
  }
}

export function protegerPainel(usuario, senha) {
  const hash = valor => createHash("sha256").update(valor).digest();
  const esperado = hash("Basic " + Buffer.from(usuario + ":" + senha).toString("base64"));
  return (req, res, next) => {
    res.set("Cache-Control", "private, no-store");
    res.set("X-Frame-Options", "DENY");
    if (!timingSafeEqual(hash(req.get("authorization") || ""), esperado)) {
      res.set("WWW-Authenticate", 'Basic realm="OmniAqua", charset="UTF-8"');
      return res.status(401).send("Entre com a conta deste OmniAqua.");
    }
    if (!["GET", "HEAD", "OPTIONS"].includes(req.method)) {
      const origem = req.get("origin");
      if (req.get("sec-fetch-site") === "cross-site" ||
          (origem && origem !== "https://" + req.get("host"))) {
        return res.sendStatus(403);
      }
    }
    next();
  };
}
