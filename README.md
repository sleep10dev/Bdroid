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

## ✨ Novidades da versão 0.3.0-m3c

- ✂️ **Loop Cut (`CUT`)**: toque em uma face e o app escolhe a aresta mais
  próxima, percorre o anel de quads em volta dela e corta a malha com uma nova
  volta de arestas. Em triângulos e n-gons, onde não existe anel, o corte é
  feito na própria face. Undo automático se o corte falhar.
- 🧪 **Testes de precisão**: o loop cut é verificado no host com contagens
  exatas de vértices, arestas e faces — cubo, grade e n-gon.
- 📱 **HUD atualizado**: o botão `CUT` entrou na página 3, ao lado de `SPN`,
  `FLT` e `IMP`, mantendo os botões grandes e acessíveis.
- 📦 **APK novo**: `0.3.0-m3c`, para `arm64-v8a` e `x86_64`, pronto em
  `Bdroid.apk`.

## 🧰 Ferramentas disponíveis

- 🧊 **Primitivas**: cubo, esfera, cone, círculo, grade e Suzanne.
- 🛠️ **Modelagem**: extrusão, inset, bevel, mover, subdividir, suavizar,
  apagar e loop cut.
- 🔄 **Transformações**: girar, escalar, espelhar, dar espessura (solidify),
  triangular, treliça, revolução e achatar — sempre em torno do pivô da
  seleção.
- 👆 **Seleção**: toque para selecionar, pintar para marcar várias faces e
  destaque visual das faces escolhidas.
- 🎥 **Viewport**: órbita com um dedo, zoom por pinça e câmera orbital.
- 🕘 **Histórico**: desfazer e refazer por snapshots da malha.
- 📦 **Arquivos**: exportação para OBJ, STL binário (impressão 3D) e glTF 2.0
  binário (`.glb`), além de importação de OBJ.

## 🛠️ O que ainda está por vir?

O desenvolvimento continua! Estas são algumas das funcionalidades planejadas:

- 📲 Testes em dispositivos Android reais.
- 📂 Seleção de arquivos em qualquer pasta do aparelho (SAF).
- 🎯 Controles individuais de rotação e escala por eixo.
- 📤 Exportação apenas da seleção, com ajustes de eixo e escala.
- 💾 Suporte para abrir e salvar arquivos `.blend`.
- 👁️ Melhorias no viewport: grade, wireframe e materiais.
- 🪞 Simetria em tempo real.
- 🎨 Seleção por vértices, arestas e caixa.
- 📦 Versão de release assinada e testes no dispositivo.
- 🐍 Suporte opcional a Python no Android.

## 📊 Status do desenvolvimento

| Etapa | Status |
| --- | --- |
| Estrutura base | ✅ Concluída |
| Integração do núcleo Blender | ✅ Concluída |
| Visualização de malhas 3D | ✅ Concluída |
| Ferramentas de modelagem tátil | ✅ Concluída |
| Importação e exportação | 🟡 Parcial |
| Interface visual avançada | ⏳ Pendente |
| Suporte a Python | ⏳ Pendente |

Legenda: ✅ Concluído · 🟡 Em andamento · ⏳ Ainda não iniciado

## 🎯 Objetivo

Tornar a modelagem 3D mais acessível, permitindo que qualquer pessoa possa criar
e editar modelos diretamente pelo celular.

Bdroid — O poder da modelagem 3D na palma da sua mão.

