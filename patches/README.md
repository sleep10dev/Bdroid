# Patches aplicados à árvore do Blender

Esta pasta guardará **diffs** aplicáveis à árvore fonte do Blender (a que está em
`C:\Users\User\Downloads\blender-main`), em vez de editarmos a árvore "no escuro".

Fluxo:

1. `blender` local (junção para a fonte original).
2. Para cada mudança, gerar um `.patch`:
   `git -C <fonte> diff > patches/0001-alguma-coisa.patch`
3. Aplicar em outra máquina:
   `git -C <fonte> apply patches/0001-alguma-coisa.patch`

## Patches previstos

- `platform_android.cmake` — novo arquivo de plataforma em
  `build_files/cmake/platform/` (espelho de `platform_unix.cmake` com `ANDROID`).
- Ajustes de `GHOST_SystemSDL` / `GHOST_WindowSDL` para ciclo de vida Android.
- Subconjunto de build do `blenlib`/`bmesh` sem `editors`/`draw`.
