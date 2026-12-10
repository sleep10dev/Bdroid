# 📱 Bdroid — Modelagem 3D na palma da mão

Bdroid é um modelador 3D para Android construído sobre o núcleo do Blender. Ele
aproveita a malha (BMesh), os operadores de modelagem e a matemática do Blender,
mas troca a janela, os menus e o mouse por um viewport OpenGL ES 3 e um HUD de
toque.

A proposta é simples: levar a modelagem 3D para o celular, sem precisar de mouse
ou teclado.

## 🚀 Sobre o projeto

O Bdroid não pretende ser um Blender completo para Android. Seu objetivo é
oferecer as principais ferramentas de modelagem em uma experiência simples,
rápida e intuitiva.

Com ele, você pode criar objetos, editar malhas, extrudar faces, aplicar
transformações e exportar seus modelos diretamente pelo celular. Toda a
geometria nasce e é editada em BMesh, com os mesmos operadores que o Blender usa
por baixo.

## ✨ Novidades da versão 0.5.0-m6

- 🐍 **Camada de script em Python**: interpretador embutido e o módulo
  `bdroid` com 32 funções — primitivas, seleção, extrude/inset/bevel/subdivide/
  loop cut, transformações por eixo, espelho, espessura, treliça, revolução,
  undo/redo e exportação/importação. O script edita a mesma malha que o HUD
  desenha.
- 🖨️ **`stdout`/`stderr` capturados**: `print()` do script vira linha de log e
  a mensagem de erro aparece na notificação, sem derrubar o app.
- ▶️ **Botão `PY`** na aba ARQUIVO executa `script.py` do armazenamento do app.
  O botão só aparece quando o build tem o interpretador.
- 🧪 **`tools/py_run`**: executa um script no host, sem aparelho (o equivalente
  a `blender -b -P`), e imprime a saída e as contagens finais.
- 📄 **`tools/examples/torre.py`**: exemplo que empilha e gira blocos e exporta
  OBJ — usado como teste de ponta a ponta.
- 🛠️ **`tools/build-python-android.sh`**: compila o CPython para `arm64-v8a` e
  `x86_64` e deixa o prefixo pronto para o CMake (`-DBDROID_WITH_PYTHON=ON
  -DBDROID_PYTHON_DIR=...`). Precisa de host Linux/macOS.
- 📚 **`docs/PYTHON.md`**: referência do módulo, exemplo e o passo a passo do
  build para Android.
- 📦 **APK novo**: `0.5.0-m6`, para `arm64-v8a` e `x86_64`.

> O APK publicado sai **sem** `libpython`: o CPython para Android precisa ser
> compilado cruzado em host POSIX e ainda não foi empacotado. A camada, o
> módulo e os testes estão prontos e verificados no host — no aparelho o botão
> `PY` fica oculto até o `libpython` entrar no APK.

## 🧰 Ferramentas disponíveis

- 🧊 **Primitivas**: cubo, esfera, cone, círculo, grade e Suzanne.
- 🛠️ **Modelagem**: extrusão, inset, bevel, mover, subdividir, suavizar,
  apagar e loop cut.
- 🔄 **Transformações**: girar, escalar, espelhar, dar espessura (solidify),
  triangular, treliça, revolução e achatar — em torno do pivô da seleção e no
  eixo escolhido em `AXS`.
- 👆 **Seleção**: toque para selecionar, pintar para marcar várias faces,
  destaque visual das faces escolhidas, além de `ALL`/`NON`.
- 🎥 **Viewport**: órbita com um dedo, zoom por pinça, câmera orbital limitada,
  grade do chão (`GRI`) e wireframe (`WIR`).
- 🕘 **Histórico**: desfazer e refazer por snapshots da malha.
- 📦 **Arquivos**: exportação para OBJ, STL binário (impressão 3D) e glTF 2.0
  binário (`.glb`) — por formato ou de uma vez, da malha inteira ou só da
  seleção — e importação de OBJ.
- 🐍 **Scripts**: interpretador Python embutido com o módulo `bdroid` (ver
  [`docs/PYTHON.md`](docs/PYTHON.md)).

## 📚 Documentação

- [`docs/ARQUITETURA.md`](docs/ARQUITETURA.md) — como o núcleo do Blender foi
  portado.
- [`docs/HUD.md`](docs/HUD.md) — layout da interface, parâmetros e como gerar a
  prévia sem aparelho.
- [`docs/PYTHON.md`](docs/PYTHON.md) — módulo `bdroid`, exemplos e build do
  CPython para Android.
- [`docs/AMBIENTE.md`](docs/AMBIENTE.md) — ferramentas e versões do build.
- [`docs/PLANO.md`](docs/PLANO.md) — plano por etapas e o que já foi cumprido.

## 🛠️ O que ainda está por vir?

O desenvolvimento continua! Estas são as funcionalidades planejadas:

- 📲 Testes em dispositivos Android reais.
- 🐍 **Empacotar o CPython no APK** (`libpython` + biblioteca padrão) para o
  botão `PY` funcionar no aparelho.
- 📂 Seleção de arquivos em qualquer pasta do aparelho (SAF).
- 📐 Escala não-uniforme por eixo combinada (X, Y e Z ao mesmo tempo).
- 💾 Suporte para abrir e salvar arquivos `.blend`.
- 👁️ Materiais e normais de face no viewport.
- 🪞 Simetria em tempo real.
- 🎨 Seleção por vértices, arestas e caixa.
- 📦 Versão de release assinada.

## 📊 Status do desenvolvimento

| Etapa | Status |
| --- | --- |
| Estrutura base | ✅ Concluída |
| Integração do núcleo Blender | ✅ Concluída |
| Visualização de malhas 3D | ✅ Concluída |
| Ferramentas de modelagem tátil | ✅ Concluída |
| Importação e exportação | ✅ Concluída |
| Interface visual avançada | ✅ Concluída |
| Suporte a Python | 🟡 Camada pronta; falta empacotar o `libpython` |

Legenda: ✅ Concluído · 🟡 Em andamento · ⏳ Ainda não iniciado

## 🎯 Objetivo

Tornar a modelagem 3D mais acessível, permitindo que qualquer pessoa possa criar
e editar modelos diretamente pelo celular.

Bdroid — O poder da modelagem 3D na palma da sua mão.

---

Licença GPLv3, por derivar do Blender. Ao distribuir o APK, o código-fonte
correspondente precisa estar disponível.
