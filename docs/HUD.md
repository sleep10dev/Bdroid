# HUD do Bdroid

A interface é desenhada em OpenGL ES 3 por cima do viewport, em
`android/app/src/main/cpp/touch_hud.hh`. Não usa `View` do Android: tudo vira
triângulo colorido num único buffer, desenhado com blending.

![Prévia do HUD](hud-preview.png)

## Estrutura

```
┌──────────────────────────────────────────────┐
│ V482  F480  S12                        [ Z ] │  barra de status + eixo
│                                              │
│  ◯ gizmo                          ┌────────┐ │
│                                   │EXTRUDAR│ │  painel de contexto
│                                   │ ▬▬▬▬◯─ │ │  (só na ferramenta ativa)
│                                   └────────┘ │
│                                              │
│               (viewport 3D)                  │
│                                              │
│  ┌────────┬────────┬────────┬────────┬─────┐ │
│  │  SEL   │  EXT   │  INS   │  BEV   │ MOV │ │  paleta: 2 x 5
│  ├────────┼────────┼────────┼────────┼─────┤ │
│  │  SUB   │  SMO   │  CUT   │  DEL   │     │ │
│  ├────────┴────────┴────────┴────────┴─────┤ │
│  │ MODELO │ TRANS  │ ARQUIVO│ VISTA        │ │  abas
│  └─────────────────────────────────────────┘ │
└──────────────────────────────────────────────┘
```

Todas as medidas derivam de `min_dim = min(largura, altura)`, então o layout
vale em retrato, paisagem e tablets.

## Abas e ferramentas

| Aba | Ferramentas |
| --- | --- |
| MODELO | `SEL` selecionar, `EXT` extrudar, `INS` inset, `BEV` bevel, `MOV` mover, `SUB` subdividir, `SMO` suavizar, `CUT` loop cut, `DEL` apagar |
| TRANS | `ROT` girar, `SCL` escalar, `MIR` espelhar, `SOL` solidificar, `TRI` triangular, `NET` treliça, `SPN` revolução, `FLT` achatar |
| ARQUIVO | `PRM` trocar primitiva, `GRD` grade, `MON` Suzanne, `IMP` importar OBJ, `OBJ`/`STL`/`GLB` exportar um formato, `EXP` exportar os três |
| VISTA | `WIR` wireframe, `GRI` grade do chão, `AXS` eixo (X/Y/Z), `ALL`/`NON` seleção, `UND`/`RED` desfazer/refazer |

## Parâmetros

O painel de contexto mostra os parâmetros da ferramenta ativa em sliders:

| Ferramenta | Parâmetro | Faixa |
| --- | --- | --- |
| `EXT` | deslocamento | 0,05 – 1,20 |
| `INS` | espessura | 0,02 – 0,60 |
| `BEV` | offset | 0,01 – 0,40 |
| `MOV` | deslocamento | 0,02 – 1,00 |
| `ROT` | ângulo | 0,05 – 3,14 rad |
| `SCL` | fator | 0,20 – 3,00 |
| `SOL` | espessura | 0,02 – 0,50 |
| `NET` | espessura | 0,005 – 0,10 |
| `SMO` | fator | 0,05 – 1,00 |
| `SUB`, `CUT` | cortes | inteiro 1 – 4 |

O slider vale para o toque curto; arrastar na malha continua sendo analógico (a
altura do dedo define a intensidade).

## Estados visuais

| Estado | Aparência |
| --- | --- |
| Ferramenta ativa / aba ativa | laranja `#E58029` com texto escuro |
| Interruptor ligado (`WIR`, `GRI`) | mesmo laranja |
| Perigo (`DEL`) | vinho `#4D2129` |
| Desabilitado (`UND`/`RED` sem histórico) | cinza apagado |
| Notificação | pílula centralizada, 3 s |

O eixo ativo aparece na pílula do topo e no gizmo, onde a seta do eixo escolhido
fica mais grossa e clara.

## Fonte

Fonte bitmap 5x7 (`glyph()`), uma por linha de 5 bits, desenhada como retângulos
de `scale` pixels. `Canvas::text_scale_to_fit()` calcula a maior escala que faz
o rótulo caber no botão, então nenhum texto vaza da caixa em telas pequenas.

## Conferir o layout sem aparelho

`tools/hud_preview.cpp` compila o mesmo `touch_hud.hh` no host (com
`-DBDROID_HUD_NO_GL`), rasteriza em software e valida a geometria:

```bash
g++ -std=c++20 -O2 -I android/app/src/main/cpp tools/hud_preview.cpp -o hud_preview
./hud_preview 0 hud.ppm 0 1080 2244
```

Ele falha com código de saída 1 se algum botão sair da tela, se o texto não
couber ou se houver sobreposição entre botões e painel. A imagem acima foi
gerada assim.

## Limitações conhecidas

- Sem antialiasing: as curvas são aproximadas por poucos segmentos.
- O traço das linhas é um quadrilátero com 0,5 px de espessura; em telas de
  densidade muito baixa ele some.
- Sem `draw()` do Blender (GPU do desktop): o HUD é independente do núcleo.
