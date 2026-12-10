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

O botão **PY só aparece quando o build tem o interpretador** — a release atual
sai sem ele (ver "Build para Android" abaixo).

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

## Build para Android

No Android não existe Python de sistema: é preciso um CPython compilado
cruzado. O script `tools/build-python-android.sh` faz isso em um host POSIX
(Linux/macOS — o CPython não compila cruzado a partir do Windows) e deixa os
prefixos prontos:

```bash
export ANDROID_NDK_ROOT=~/Android/Sdk/ndk/28.2.13676358
tools/build-python-android.sh ./python-android
```

O resultado tem `include/`, `lib/libpython3.*.so` e a biblioteca padrão em zip.
O CMake do app consome esse prefixo:

```bash
cmake -DANDROID_ABI=arm64-v8a \
      -DBDROID_WITH_PYTHON=ON \
      -DBDROID_PYTHON_DIR=/caminho/python-android/arm64-v8a ...
```

O `libpython` é copiado para o APK junto com as outras bibliotecas nativas.

### O que ainda falta para o APK de release

- Empacotar `libpython3.*.so` e o zip da biblioteca padrão nas ABIs do app e
  extrair o zip no primeiro uso (o `PYTHONPATH` precisa apontar para ele antes
  de `Py_Initialize`).
- Rodar `tools/build-python-android.sh` em uma máquina Linux/macOS; o ambiente
  de desenvolvimento atual é Windows, onde o build cruzado do CPython não é
  suportado.

Enquanto isso não acontece, o código da camada, o módulo `bdroid`, os testes e
o executor `py_run` funcionam e são verificados no host.
