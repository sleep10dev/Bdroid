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

## ✨ Novidades da versão 0.3.1-m3d

- 🎯 **Eixo de transformação (`AXS`)**: o botão na página 4 alterna X, Y e Z.
  Girar (`ROT`), escalar (`SCL`), espelhar (`MIR`) e revolver (`SPN`) passam a
  usar o eixo escolhido; o eixo atual aparece no canto superior esquerdo.
- 📤 **Exportação individual (`OBJ` / `STL` / `GLB`)**: cada formato tem o seu
  botão na página 3, além do `EXP` que continua gravando os três de uma vez.
- 🔎 **Exportar só a seleção**: havendo faces selecionadas, qualquer exportação
  grava apenas elas — índices, normais e limites são recalculados para a região.
- 👁️ **Grade e wireframe no viewport**: `GRI` (página 4) mostra a grade do chão
  e `WIR` (página 3) sobrepõe as arestas da malha. Ambos são interruptores.
- ✅ **Seleção em massa**: `ALL` e `NON` (página 4) marcam ou limpam todas as
  faces de uma vez.
- 🧱 **Malhas grandes**: os buffers do viewport crescem sob demanda, então
  Suzanne subdividida não desaparece mais por excesso de triângulos.
- ↩️ **Importação com undo**: um OBJ importado agora pode ser desfeito como
  qualquer outra edição, e falhas de leitura não deixam snapshot órfão.
- 🔒 **Câmera estável**: a órbita é limitada para a cena não virar de cabeça
  para baixo.
- 📦 **APK novo**: `0.3.1-m3d`, para `arm64-v8a` e `x86_64`.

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

## 🛠️ O que ainda está por vir?

O desenvolvimento continua! Estas são algumas das funcionalidades planejadas:

- 📲 Testes em dispositivos Android reais.
- 📂 Seleção de arquivos em qualquer pasta do aparelho (SAF).
- 📐 Escala não-uniforme por eixo combinada (X, Y e Z ao mesmo tempo).
- 💾 Suporte para abrir e salvar arquivos `.blend`.
- 👁️ Melhorias no viewport: materiais, normais de face e eixos globais.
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
| Importação e exportação | ✅ Concluída |
| Interface visual avançada | 🟡 Em andamento |
| Suporte a Python | ⏳ Pendente |

Legenda: ✅ Concluído · 🟡 Em andamento · ⏳ Ainda não iniciado

## 🎯 Objetivo

Tornar a modelagem 3D mais acessível, permitindo que qualquer pessoa possa criar
e editar modelos diretamente pelo celular.

Bdroid — O poder da modelagem 3D na palma da sua mão.

---

Licença GPLv3, por derivar do Blender. Ao distribuir o APK, o código-fonte
correspondente precisa estar disponível.
