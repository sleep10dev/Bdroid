Bdroid
Modelador 3D para Android, feito sobre o núcleo do Blender com uma interface de toque própria. Usa blenlib/bmesh como biblioteca e troca a janela, a UI e o render do desktop por SDL2, um HUD tátil e um viewport OpenGL ES 3.

Este pacote tem só o código do Bdroid: sem os builds, sem o APK e sem as dependências grandes (árvore do Blender e SDL2).

A ideia
O Blender não roda no Android como está. Em vez de portar tudo, o Bdroid reaproveita o que não depende de janela — malhas, operadores e matemática — e substitui o resto. O objetivo é modelar uma malha simples inteiramente no celular, sem mouse nem teclado.

O que trouxe esta atualização
Exportação Wavefront OBJ direto do BMesh (vértices, normais e faces), sem depender do blenloader.
Botão EXP no topo do HUD: salva o modelo em Android/data/org.bdroid/files/bdroid_model.obj e avisa OBJ SALVO ou FALHA OBJ na tela.
Teste no host que exporta um cubo, relê o arquivo e confere v=8 vn=8 f=6.
APK recompilado para arm64-v8a e x86_64.
