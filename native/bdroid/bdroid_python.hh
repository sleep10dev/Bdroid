/* SPDX-License-Identifier: GPL-3.0-or-later */
/** \file
 * \ingroup bdroid
 *
 * Camada de script do Bdroid: um interpretador Python embutido que enxerga a
 * malha atual através do módulo `bdroid`.
 *
 * O módulo é a única superfície oferecida ao script: cada função é um
 * invólucro fino sobre `bdroid_api.hh`, então o script mexe na mesma malha
 * BMesh que o HUD edita (e as mudanças aparecem no viewport).
 *
 * Quando o app é compilado sem Python (`BDROID_WITH_PYTHON` desligado),
 * `bdroid_python_available()` devolve 0 e as demais funções falham sem
 * derrubar o app.
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef struct BdroidMesh BdroidMesh;

/** 1 se o interpretador foi compilado junto; 0 caso contrário. */
int bdroid_python_available(void);

/**
 * Sobe o interpretador (uma vez) e registra `mesh` como alvo do módulo
 * `bdroid`. Chamadas seguintes só trocam a malha.
 *
 * \param home: instalação do Python (o diretório que tem `encodings/` e
 *              `lib-dynload/`). No Android é `filesDir/python313`, extraído
 *              dos assets na primeira execução. nullptr usa o Python da
 *              máquina (host).
 * \return 1 em caso de sucesso.
 */
int bdroid_python_init(BdroidMesh *mesh, const char *home);

/**
 * Executa `source` no interpretador já inicializado.
 *
 * \param filename: nome usado nas mensagens de erro (pode ser nullptr).
 * \param r_err: recebe a mensagem de erro (uma linha), se houver.
 * \return 1 em caso de sucesso; 0 em caso de exceção Python.
 */
int bdroid_python_run(const char *source, const char *filename, char *r_err, int err_len);

/**
 * Executa um arquivo do disco (o script do usuário).
 *
 * \return 1 em caso de sucesso; 0 se não abrir ou se der exceção.
 */
int bdroid_python_run_file(const char *path, char *r_err, int err_len);

/**
 * Copia a saída do script (stdout/stderr, já capturados) para `buf`.
 *
 * \return o tamanho total da saída (pode ser maior que `len`).
 */
int bdroid_python_output(char *buf, int len);

/** Encerra o interpretador (chamado no fim do app). */
void bdroid_python_shutdown(void);

#ifdef __cplusplus
} /* extern "C" */
#endif
