# external/

Este diretório guarda dependências externas que não são versionadas no pacote.

## SDL2

O build Android espera o SDL2 em:

```text
external/SDL/
```

O script `preparar.ps1` (na raiz do pacote) cria um link para uma cópia
existente do SDL2 ou você pode clonar manualmente:

```powershell
git clone --branch release-2.30.9 --depth 1 https://github.com/libsdl-org/SDL.git external/SDL
```

A versão usada no desenvolvimento foi a **2.30.9**.
