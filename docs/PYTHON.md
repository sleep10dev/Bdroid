# Scripts em Python

O Bdroid embute um interpretador CPython e expõe uma única porta para a malha:
o módulo `bdroid`. Cada função é um invólucro fino sobre `bdroid_api.hh`, então
o script edita a **mesma BMesh** que o HUD desenha, com o mesmo undo.

![Botão PY na aba ARQUIVO](hud-preview.png)

## Como rodar no aparelho

1. Copie o script para
   `Android/data/org.bdroid/files/script.py`.
2. Abra a aba **ARQUIVO** e toque em **PY**.

O app executa o arquivo, redesenha a malha e mostra `PY OK` (ou a linha do erro,
em até 4 s). `print()` vai para o logcat com o prefixo `Bdroid:`.

O botão **PY só aparece quando o build tem o interpretador**; o APK gerado com
`tools/fetch_python_android.py` tem (ver "Build para Android" abaixo).

## API do módulo `bdroid`

### Primitivas

| Função | Descrição |
| --- | --- |
| `clear()` | Remove toda a geometria |
| `cube(size=2.0)` | Cubo |
| `sphere(radius=1.2, u=24, v=12)` | Esfera UV |
| `ico_sphere(radius=1.2, subdivisions=2)` | Icosphere |
| `cone(radius1=1.2, radius2=0.0, depth=2.0, segments=24)` | Cone |
| `circle(radius=1.2, segments=24, cap=1)` | Círculo |
| `grid(x=4, y=4, size=2.0)` | Grade |
| `monkey(size=2.0)` | Suzanne |

### Consulta

| Função | Retorno |
| --- | --- |
| `counts()` | `{'verts', 'edges', 'faces', 'selected'}` |
| `bounds()` | `((minx,miny,minz),(maxx,maxy,maxz))` ou `None` |

### Seleção

| Função | Descrição |
| --- | --- |
| `select_all(on=True)` | Marca ou limpa todas as faces |
| `select(face, on=True)` | Marca a face pelo índice |

### Modelagem

| Função | Descrição |
| --- | --- |
| `extrude(offset=0.4)` | Extruda a seleção ao longo da normal |
| `inset(thickness=0.2, depth=0.0)` | Inset na seleção |
| `bevel(offset=0.1, segments=2)` | Bevel nas arestas da seleção |
| `subdivide(cuts=1)` | Subdivide a seleção |
| `loop_cut(face, x=0, y=0, z=0, cuts=1)` | Loop cut na face, perto do ponto |
| `smooth(factor=0.5)` | Suaviza a seleção |
| `delete()` | Apaga as faces selecionadas |

### Transformações

| Função | Descrição |
| --- | --- |
| `rotate(angle_rad, axis='Z')` | Gira em torno do pivô da seleção |
| `scale(factor, axis=None)` | Escala (uniforme com `axis=None`, ou em um eixo) |
| `mirror(axis='X', merge=1e-4)` | Espelha e solda perto do plano |
| `solidify(thickness=0.15)` | Dá espessura |
| `triangulate()` | Triangula a seleção |
| `wireframe(thickness=0.03)` | Converte em treliça |
| `spin(angle=2π, steps=12, axis='Z')` | Revolução |
| `flatten(factor=1.0)` | Achata a seleção |

`axis` aceita `'X'`/`'Y'`/`'Z'` (maiúsculo ou minúsculo) ou `0`/`1`/`2`.

### Histórico e arquivos

| Função | Descrição |
| --- | --- |
| `push_undo()` | Empilha um snapshot |
| `undo()` / `redo()` | Desfaz / refaz |
| `export(path, fmt='obj', selected_only=False)` | Exporta `obj`, `stl` ou `glb` |
| `import_obj(path)` | Importa OBJ e devolve o número de faces |

Falha de operador (sem seleção, geometria inválida) vira `RuntimeError` com o
nome da função; índice de face inválido vira `IndexError`.

## Exemplo

```python
import bdroid

bdroid.clear()
bdroid.cube(1.4)
bdroid.select_all(True)

for _ in range(6):
    bdroid.extrude(0.9)
    bdroid.scale(0.86)
    bdroid.rotate(0.18, "Z")

print(bdroid.counts())
bdroid.export("torre.obj")
```

Mais completo em [`tools/examples/torre.py`](../tools/examples/torre.py).

## Testar sem aparelho

Com Python ligado no build de host, `py_run` executa o script e imprime a saída
e as contagens finais — o equivalente a `blender -b -P`:

```bash
cmake -S native -B native/build-py -G Ninja -DBDROID_WITH_PYTHON=ON
cmake --build native/build-py
./native/build-py/py_run tools/examples/torre.py
# torre: 48 vertices, 72 faces
# [py_run] ok: v=48 f=72 sel=72
```

No MSYS2/UCRT64 o `find_package(Python3)` acha o Python do próprio ambiente
(pacote `mingw-w64-ucrt-x86_64-python`).

### Conferir o layout do aparelho sem aparelho

`py_run` aceita um `home` como terceiro argumento, então dá para reproduzir o
que o app faz: extrair `assets/python313.zip` no layout de `filesDir` e apontar
para lá. O `sys.path` fica exatamente o do aparelho
(`[home, home/lib-dynload, pai]`) e a stdlib `.pyc` carrega:

```bash
./native/build-py/py_run tools/examples/torre.py cubo /caminho/python313
# PATH: ['.../python313', '.../python313/lib-dynload', '...']
# [py_run] ok: v=48 f=72 sel=72
```

Os `.so` de `lib-dynload` são de Android e não carregam no host; o teste cobre a
inicialização, a stdlib e o módulo `bdroid`.

## Build para Android

No Android não existe Python de sistema. O Bdroid usa o CPython oficial
compilado para Android publicado pelo [Chaquopy](https://chaquo.com/chaquopy/)
no Maven Central (mesma versão 3.13 do interpretador), e o script
`tools/fetch_python_android.py` baixa e organiza tudo:

```bash
python tools/fetch_python_android.py
./android/gradlew -p android assembleDebug
```

Ele deixa no lugar:

| Caminho | Conteúdo |
| --- | --- |
| `android/app/src/main/jniLibs/<abi>/libpython3.13.so` | interpretador (entra no APK) |
| `android/app/src/main/assets/python313.zip` | biblioteca padrão + `lib-dynload` |
| `python-android/include/python3.13/` | headers para compilar a camada |
| `python-android/lib/<abi>/libpython3.13.so` | o mesmo `.so`, para o CMake linkar |

ABIs: `arm64-v8a` e `x86_64` (`--abi` restringe). Nada disso é versionado — o
`.gitignore` ignora as pastas e o zip; rode o script de novo a cada clone.

O Gradle liga a camada Python sozinho: se `python-android/include/python3.13/Python.h`
existir, ele passa `-DBDROID_WITH_PYTHON=ON -DBDROID_PYTHON_DIR=...` ao CMake e
empacota o `libpython`. Sem esses arquivos o app compila com o stub, o botão
**PY** fica oculto e o binário sai igual ao de antes.

### Por que não compilar o CPython aqui

Compilar o CPython cruzado para Android exige um host POSIX (o script antigo
`tools/build-python-android.sh` ainda serve para isso). O Chaquopy já publica
exatamente esse resultado pronto, o que dispensa a etapa no Windows — o
`libpython3.13.so` de lá só depende de `libm`, `libdl`, `liblog` e `libc`, então
carrega junto das outras bibliotecas do app sem nada extra.

### No aparelho

O `MainActivity` extrai `assets/python313.zip` para `files/python313` na
primeira execução (marcador `.ok`, ~1500 arquivos, uma vez só) e o C++ sobe o
interpretador com `home = filesDir/python313`, pondo `lib-dynload` no
`sys.path`. O script do usuário continua em
`Android/data/org.bdroid/files/script.py`.
