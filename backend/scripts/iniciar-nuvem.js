import { readFile } from "node:fs/promises";
import { validarAmbienteNuvem } from "../src/config/nuvem.js";
import { pool } from "../src/config/db.js";

if (process.env.NODE_ENV !== "production") throw new Error("Configure NODE_ENV=production.");
validarAmbienteNuvem(process.env);
const esquema = await readFile(new URL("../database/schema.sql", import.meta.url), "utf8");
await pool.query(esquema);
await import("../src/server.js");
