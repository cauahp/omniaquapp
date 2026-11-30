#pragma once
// Copie para omniaqua.cloud.secrets.h antes de gravar o equipamento.
// Use o hostname e a CA fornecidos pelo seu deployment EMQX.
constexpr char NUVEM_HOST[] = "";
constexpr unsigned NUVEM_PORTA = 8883;
constexpr char NUVEM_USUARIO[] = "";
constexpr char NUVEM_SENHA[] = "";
constexpr char NUVEM_SENHA_PORTAL[] = ""; // Senha exclusiva, entregue na etiqueta.
static const char NUVEM_CA[] PROGMEM = R"PEM()PEM";
static_assert(sizeof(NUVEM_HOST) > 1 && sizeof(NUVEM_USUARIO) > 1 &&
              sizeof(NUVEM_SENHA) > 1 && sizeof(NUVEM_CA) > 1,
              "Preencha as credenciais e a CA do broker.");
static_assert(sizeof(NUVEM_SENHA_PORTAL) >= 9 && sizeof(NUVEM_SENHA_PORTAL) <= 64,
              "Defina uma senha do portal de 8 a 63 caracteres.");
