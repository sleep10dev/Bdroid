# Bdroid

**Bdroid** é um experimento de app Android para **modelagem 3D nativa no celular**, reaproveitando partes do núcleo do [Blender](https://www.blender.org/) — principalmente o **BMesh** — com uma interface tátil própria em **OpenGL ES 3**.

> Status: **protótipo inicial (M2)**. Já roda e permite testes básicos de modelagem, mas ainda **não** é um app de modelagem completo.

## O que já funciona

- Execução nativa no Android (`arm64-v8a`; `x86_64` mantido para emulador).
- Malha real baseada em **BMesh** (núcleo do Blender), não geometria hardcoded.
- Criação/troca de primitivas por operadores BMesh:
  - cubo
  - UV sphere
  - icosphere
  - cone
  - círculo
- Viewport 3D em GLES 3.
- Primeira ferramenta tátil:
  - **tocar em uma face**: seleciona/destaca a face;
  - **arrastar na vertical a partir da face**: extruda a face (altura proporcional ao gesto);
  - **toque curto na face**: extrusão rápida;
  - **arrastar no vazio**: orbita a câmera;
  - **toque curto no vazio**: troca a primitiva.

## O que ainda falta

- Desfazer/refazer.
- Seleção múltipla.
- Mais ferramentas de modelagem: mover vértices/arestas/faces, inset, bevel, loop cut, subdividir, suavizar, excluir etc.
- Salvar/exportar modelo.
- Interface completa de ferramentas.
- Testes e ajustes em mais aparelhos Android.

## APK (build local)

Se você já gerou o build debug localmente, o APK fica em:

```text
C:\Bdroid\android\app\build\outputs\apk\debug\app-debug.apk
