"""Torre de blocos — exemplo de script do Bdroid.

Copie este arquivo para o aparelho, em
`Android/data/org.bdroid/files/script.py`, e toque em `PY` (aba ARQUIVO).

O módulo `bdroid` edita a malha que está no viewport: cada chamada é um
operador do bmesh, com o mesmo undo do HUD.
"""

import bdroid

BLOCOS = 6
LADO = 1.4
ALTURA = 0.9
TORCAO = 0.18  # radianos por andar

bdroid.clear()
bdroid.cube(LADO)
bdroid.select_all(True)
bdroid.push_undo()

for andar in range(1, BLOCOS):
    bdroid.extrude(ALTURA)
    bdroid.scale(0.86)
    if TORCAO:
        bdroid.rotate(TORCAO, "Z")

# Uma volta no topo do último bloco, só para fechar a torre.
bdroid.select_all(True)
bdroid.triangulate()

c = bdroid.counts()
lo, hi = bdroid.bounds()
print("torre: %d vertices, %d faces" % (c["verts"], c["faces"]))
print("altura: %.2f  largura: %.2f" % (hi[2] - lo[2], hi[0] - lo[0]))

bdroid.export("torre.obj", "obj")
print("exportado torre.obj")
