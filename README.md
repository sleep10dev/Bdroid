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

## ✨ Novidades da versão 0.4.0-m5

- 🎛️ **Interface reorganizada em abas**: `MODELO`, `TRANS`, `ARQUIVO` e `VISTA`
  no rodapé, cada uma com uma paleta de 2 × 5 botões. Acabaram as páginas
  `P1..P4` sem nome.
- 🎚️ **Painel de contexto com sliders**: a ferramenta ativa mostra os seus
  parâmetros — deslocamento da extrusão, espessura do inset/bevel/treliça,
  ângulo da rotação, fator da escala e número de cortes do subdividir/loop cut.
  O slider vale para o toque curto; arrastar continua analógico.
- 🔤 **Fonte 5x7** no lugar da 3x5, com escala automática por botão: nenhum
  rótulo vaza da caixa, de 720 px a tablet.
- 🧭 **Gizmo de eixos**: canto superior esquerdo mostra X/Y/Z na orientação da
  câmera, com o eixo escolhido em destaque.
- 📊 **Barra de status** com vértices, faces e faces selecionadas, e a pílula do
  eixo ativo.
- 🎨 **Estados visuais**: aba/ferramenta ativa em laranja, interruptores
  (`WIR`, `GRI`) acesos quando ligados, `DEL` em vinho e botões desabilitados
  apagados (`UND`/`RED` sem histórico).
- 🔔 **Notificações** em pílula centralizada, 3 s.
- 🧪 **Prévia no host**: `tools/hud_preview.cpp` rasteriza o HUD sem aparelho e
  valida o layout (botão fora da tela, texto que não cabe, sobreposição).
- 📦 **APK novo**: `0.4.0-m5`, para `arm64-v8a` e `x86_64`.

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

## 📚 Documentação

- [`docs/ARQUITETURA.md`](docs/ARQUITETURA.md) — como o núcleo do Blender foi
  portado.
- [`docs/HUD.md`](docs/HUD.md) — layout da interface, parâmetros e como gerar a
  prévia sem aparelho.
- [`docs/AMBIENTE.md`](docs/AMBIENTE.md) — ferramentas e versões do build.
- [`docs/PLANO.md`](docs/PLANO.md) — plano por etapas e o que já foi cumprido.

## 🛠️ O que ainda está por vir?

O desenvolvimento continua! Estas são algumas das funcionalidades planejadas:

- 📲 Testes em dispositivos Android reais.
- 📂 Seleção de arquivos em qualquer pasta do aparelho (SAF).
- 📐 Escala não-uniforme por eixo combinada (X, Y e Z ao mesmo tempo).
- 💾 Suporte para abrir e salvar arquivos `.blend`.
- 👁️ Materiais e normais de face no viewport.
- 🪞 Simetria em tempo real.
- 🎨 Seleção por vértices, arestas e caixa.
- 📦 Versão de release assinada.
- 🐍 Suporte opcional a Python no Android.

## 📊 Status do desenvolvimento

| Etapa | Status |
| --- | --- |
| Estrutura base | ✅ Concluída |
| Integração do núcleo Blender | ✅ Concluída |
| Visualização de malhas 3D | ✅ Concluída |
| Ferramentas de modelagem tátil | ✅ Concluída |
| Importação e exportação | ✅ Concluída |
| Interface visual avançada | ✅ Concluída |
| Suporte a Python | ⏳ Pendente |

Legenda: ✅ Concluído · 🟡 Em andamento · ⏳ Ainda não iniciado

## 🎯 Objetivo

Tornar a modelagem 3D mais acessível, permitindo que qualquer pessoa possa criar
e editar modelos diretamente pelo celular.

Bdroid — O poder da modelagem 3D na palma da sua mão.

---

Licença GPLv3, por derivar do Blender. Ao distribuir o APK, o código-fonte
correspondente precisa estar disponível.
