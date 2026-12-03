Bdroid — Modelador 3D para Android

Bdroid é um modelador 3D desenvolvido para Android, construído sobre o núcleo do Blender e projetado para oferecer uma experiência de modelagem diretamente na tela do celular, sem necessidade de mouse ou teclado.

O projeto utiliza bibliotecas internas do Blender, como Blenlib e BMesh, para aproveitar seus recursos de geometria, manipulação de malhas e operações matemáticas. Em vez de portar toda a interface tradicional do Blender, o Bdroid substitui os componentes dependentes do desktop por uma estrutura própria, otimizada para dispositivos móveis.

🎯 Objetivo do projeto

O Blender não foi originalmente desenvolvido para funcionar nativamente no Android. Por isso, o Bdroid adota uma abordagem diferente: reutiliza os componentes essenciais do núcleo do Blender e substitui a infraestrutura de desktop por tecnologias compatíveis com dispositivos móveis.

O objetivo é permitir que o usuário crie e manipule modelos 3D simples inteiramente pelo celular, utilizando uma interface de toque intuitiva.

⚙️ Arquitetura e tecnologias

O projeto combina componentes do Blender com tecnologias voltadas ao desenvolvimento mobile:

Blenlib: biblioteca central do Blender, utilizada para operações e estruturas de dados.
BMesh: sistema de manipulação e edição de malhas 3D.
SDL2: responsável pela camada de interação e gerenciamento da aplicação.
OpenGL ES 3: utilizado para renderização do viewport 3D.
HUD tátil: interface personalizada para interação por toque, substituindo os controles tradicionais do desktop.
🚀 Atualizações recentes
Exportação de modelos para Wavefront OBJ

Foi implementado um sistema de exportação direta do BMesh para o formato Wavefront OBJ.

A exportação é realizada sem depender do sistema blenloader do Blender, permitindo gerar arquivos OBJ diretamente a partir dos dados da malha.

Atualmente, são exportados:

Vértices (v)
Normais (vn)
Faces (f)
Interface de exportação

Foi adicionado o botão EXP na parte superior do HUD.

Ao acioná-lo, o Bdroid exporta o modelo para:

Android/data/org.bdroid/files/bdroid_model.obj

Após a operação, uma mensagem é exibida na tela:

OBJ SALVO: exportação concluída com sucesso.
FALHA OBJ: ocorreu um erro durante a exportação.
🧪 Testes de validação

O sistema de exportação foi testado no ambiente host utilizando um cubo como modelo de referência.

O teste consiste em:

Criar um cubo no BMesh.
Exportar a geometria para um arquivo OBJ.
Ler novamente o arquivo gerado.
Verificar a quantidade de elementos exportados.

Resultado esperado:

Elemento	Quantidade
Vértices (v)	8
Normais (vn)	8
Faces (f)	6

O resultado confirma que a exportação preserva a estrutura básica da geometria do cubo.

📦 Conteúdo deste repositório

Este repositório contém exclusivamente o código-fonte do Bdroid.

Não estão incluídos:

APK ou outros builds compilados.
Árvore completa de código-fonte do Blender.
Código-fonte e dependências completas do SDL2.
Bibliotecas e dependências externas de grande porte.

Esses componentes devem ser obtidos e configurados separadamente para a compilação do projeto.

🔭 Visão do projeto

O Bdroid busca demonstrar que é possível aproveitar o núcleo de um software 3D profissional como o Blender para construir uma experiência de modelagem adaptada ao Android.

A proposta não é simplesmente reproduzir o Blender em uma tela menor, mas desenvolver uma ferramenta própria, com interface simplificada, interação por toque e recursos essenciais para criação e manipulação de objetos 3D.
