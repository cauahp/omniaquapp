const { cpSync, mkdirSync, readFileSync, writeFileSync } = require("node:fs");

mkdirSync("dist", { recursive: true });
for (const asset of ["css", "js"]) cpSync(asset, "dist/" + asset, { recursive: true });
let html = readFileSync("index.html", "utf8");
if (process.env.OMNIAQUA_API_URL === "/api") {
  html = html.replace('name="omniaqua-api" content=""', 'name="omniaqua-api" content="/api"');
} else if (process.env.OMNIAQUA_API_URL) {
  const url = new URL(process.env.OMNIAQUA_API_URL);
  if (url.protocol !== "https:" || url.username || url.password || url.search || url.hash)
    throw new Error("OMNIAQUA_API_URL deve ser a URL HTTPS pública da API, incluindo /api.");
  html = html.replace('name="omniaqua-api" content=""', () =>
    'name="omniaqua-api" content="' + url.href.replace(/\/$/, "").replace(/&/g, "&amp;") + '"');
}
writeFileSync("dist/index.html", html);
