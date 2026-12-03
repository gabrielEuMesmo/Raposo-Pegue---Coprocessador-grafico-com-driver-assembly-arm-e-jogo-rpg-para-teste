# Coprocessador Gráfico Programável (DE1-SoC / FPGA) — Arquitetura de Hardware, Expansão para 10 Polígonos e Instrução `000` (`WRMEM`)

Este documento apresenta o desenvolvimento de **hardware**, a atualização da **ISA**, o detalhamento completo do *driver* em ARMv7 Assembly (`driver.S` / `driver.h`) e o **manual de uso e validação** desta etapa do Coprocessador Gráfico na plataforma **Terasic DE1-SoC** (FPGA Intel Cyclone V `5CSEMA5F31C6` + HPS ARM Cortex-A9).

> **Escopo:** Como o funcionamento básico da rasterização de polígonos (produto vetorial de arestas), do *blitter* de *sprites* (`16×16`) e da varredura de *background* (*tilemap* `40×30`) já foi explicado anteriormente, este documento traz apenas uma recapitulação breve desses conceitos e concentra o foco nas **duas grandes evoluções de hardware** desta versão:
> 1. **Expansão do rasterizador de polígonos de 4 para 10 polígonos simultâneos em hardware** (e seu impacto em DSPs, ALMs, temporização e limites `0–9` vs. `10–15`).
> 2. **Implementação completa da instrução `000` (`WRMEM`)**, cobrindo todo o caminho de controle, dados e pipeline do *driver* até as memórias dinâmicas de *tiles* (`ram_padroes`) e *sprites* (`RamDinamicaSprt`), além da atualização da especificação da ISA e de todos os limites das funções do *driver*.

---
## Instalação Rápida do Hardware na FPGA (Quartus Prime)

Antes de compilar ou executar o *driver* no HPS, grave o circuito do coprocessador gráfico na placa **Terasic DE1-SoC** seguindo os passos abaixo:

1. **Abra o menu de projetos:** No **Quartus Prime Lite Edition**, clique em **`File` → `Open Project...`** (ou pressione `Ctrl+J`).
   ![Abrir projeto no Quartus Prime](Imagens/quartus_01_open_project.jpg)

2. **Selecione a pasta do projeto:** Na janela *Open Project*, navegue até o diretório do repositório e entre na pasta **`QuartusProject`**.
   ![Selecionar a pasta QuartusProject](Imagens/quartus_02_selecionar_pasta_projeto.jpg)

3. **Carregue o arquivo do projeto:** Selecione **`soc_system.qpf`** e clique em **`Open`**.
   ![Abrir o arquivo soc_system.qpf](Imagens/quartus_03_abrir_soc_system_qpf.jpg)

4. **Abra o gravador (Programmer):** Com o projeto `soc_system` aberto (o bitstream já vem pré-compilado; só é necessário rodar *Compile Design* se você alterar algum arquivo `.v`), clique no ícone **`Programmer`** na barra de ferramentas superior.
   ![Abrir o Programmer no Quartus Prime](Imagens/quartus_04_abrir_programmer.png)

5. **Programe a FPGA:** Com a placa **DE1-SoC** ligada e conectada via cabo USB-Blaster, selecione a interface em **`Hardware Setup...`** (caso apareça *No Hardware*), confira se **`output_files/soc_system.sof`** está carregado no dispositivo **`5CSEMA5F31`** com **`Program/Configure`** marcado e clique em **`Start`**.
   ![Configurar e gravar soc_system.sof na FPGA](Imagens/quartus_05_programmer_sof.png)

---

## Sumário
- [Instalação Rápida do Hardware na FPGA (Quartus Prime)](#instalação-rápida-do-hardware-na-fpga-quartus-prime)
- [1. Manual do Sistema](#1-manual-do-sistema)
  - [1.1 Visão Geral e Breve Recapitulação dos Motores](#11-visão-geral-e-breve-recapitulação-dos-motores)
  - [1.2 Arquitetura Geral e Fluxo de Dados](#12-arquitetura-geral-e-fluxo-de-dados)
  - [1.3 Expansão do Rasterizador de Polígonos: de 4 para 10 Polígonos](#13-expansão-do-rasterizador-de-polígonos-de-4-para-10-polígonos)
  - [1.4 Nova Instrução `000` (`WRMEM`): Caminho Completo no Hardware](#14-nova-instrução-000-wrmem-caminho-completo-no-hardware)
  - [1.5 Análise de Recursos e Temporização (Cyclone V)](#15-análise-de-recursos-e-temporização-cyclone-v)
  - [1.6 Especificação Atualizada da ISA](#16-especificação-atualizada-da-isa)
  - [1.7 Resumo das Funções do Driver (`driver.S`)](#17-resumo-das-funções-do-driver-drivers)
  - [1.8 Limites Detalhados de Todas as Funções do Driver](#18-limites-detalhados-de-todas-as-funções-do-driver)
- [2. Manual do Usuário e Validação Experimental](#2-manual-do-usuário-e-validação-experimental)
  - [2.1 Requisitos e Fluxo de Programação na FPGA](#21-requisitos-e-fluxo-de-programação-na-fpga)
  - [2.2 Compilação e Execução do Driver e da Aplicação de Teste](#22-compilação-e-execução-do-driver-e-da-aplicação-de-teste)
  - [2.3 Testes Planejados e Resultados Observados](#23-testes-planejados-e-resultados-observados)

---

# 1. Manual do Sistema

## 1.1 Visão Geral e Breve Recapitulação dos Motores

O sistema integra o **HPS** (Linux em ARM Cortex-A9) ao **Coprocessador Gráfico** em Verilog através da ponte *Lightweight HPS-to-FPGA* (`0xFF200000`, janela de `2 MB`), operando com vídeo lógico de **320 × 240** pixels (8 bits/pixel RGB332) escalonado para saída física **VGA 640 × 480 @ 60 Hz**.

Em resumo breve dos três motores gráficos presentes em [motorVideoTop.v](QuartusProject/motorVideoTop.v):

- **Motor de *Background* ([motorBack_Ground.v](QuartusProject/motorBack_Ground.v)):** Mantém um *tilemap* `tileMap[0:1199]` de **40 × 30 células** com rolagem circular (`offset_x`, `offset_y`). Nesta versão, cada célula não guarda mais uma cor sólida, mas sim um **índice de 8 bits (`0–255`)** que seleciona um padrão `8 × 8` pixels na RAM `ram_padroes`.
- **Motor de *Sprites* ([motorSprites_Blitter.v](QuartusProject/motorSprites_Blitter.v)):** Possui uma OAM de **64 camadas (`oam[0:63]`)** de 32 bits cada, desenhando *sprites* `16 × 16` em ordem decrescente (`63 → 0`, onde a camada `0` fica na frente) com espelhamento (`flip_x`, `flip_y`), visibilidade e transparência (`0x00`). Agora lê os padrões da RAM dinâmica `RamDinamicaSprt`.
- **Rasterizador de Polígonos ([motorPol.v](QuartusProject/motorPol.v) e [poligono_gerador.v](QuartusProject/poligono_gerador.v)):** Avalia, para cada pixel `(x, y)` varrido pelo `contadorVid`, se ele está no interior de triângulos (`trapezio = 0`) ou quadriláteros/trapézios (`trapezio = 1`) pelo sinal dos produtos vetoriais das arestas (`e0..e3`). A capacidade passou de **4 para 10 polígonos paralelos**.

---

## 1.2 Arquitetura Geral e Fluxo de Dados

O diagrama abaixo resume o fluxo completo de controle e dados desde a chamada no *driver* ARMv7 até a saída VGA, destacando os caminhos novos adicionados nesta versão:

```mermaid
flowchart LR
    subgraph HPS["HPS (ARM Cortex-A9 / Linux)"]
        C["Aplicação C (graficos.h / jogo.c)"]
        ASM["Driver ARMv7 (driver.S)\nbfi + handshake 4 fases"]
        C --> ASM
    end

    subgraph FPGA_IF["Interface MMIO (ghrd_top / soc_system / top_sistema)"]
        PIOS["5 PIOs (0xFF200000)\ninst, ativa, ready, valid, clear"]
        EDGE["rising_edge_detector\nativa → ativa_pulse"]
        LATCH["pulse_latch\nvalid_pulse / clear → valid"]
        UC["UnidadeDeControle\nFETCH → DECODE → SAVE"]
        PIOS --> EDGE --> UC
        UC --> LATCH --> PIOS
    end

    subgraph MOTORES["motorVideoTop + MEF_geral_layer"]
        BG["motorBack_Ground\ntileMap[40x30] + ram_padroes (16KB)"]
        SPR["motorSprites_Blitter\noam[0:63] + RamDinamicaSprt (16KB)"]
        POL["motorPol (10x poligono_gerador)\nclkP4 (25 MHz) + reg saída"]
        MUX["Mux de Camadas\n+ estágio clkP4 p/ Polígonos"]
        BG --> MUX
        SPR --> MUX
        POL --> MUX
    end

    subgraph VIDEO["Saída de Vídeo (resolucao_logica + vga_driver)"]
        FB["Ping-Pong Dual RAMVIDEO\n(2x 76.800 x 8 bits)"]
        VGA["vga_driver (25 MHz)\n640x480 @ 60 Hz"]
        FB --> VGA
    end

    ASM <-->|"Lightweight AXI Bridge"| PIOS
    UC -->|"Opcode 000 (bit28=0): pat_write/addr/data\n+ BGINF (110)"| BG
    UC -->|"Opcode 000 (bit28=1): w_ram/add_w_ram/data_w_ram\n+ SPRINF/SPRCFG"| SPR
    UC -->|"POLINF (100) / POLCFG (101)"| POL
    MUX -->|"w_address_reg, w_pixel, w_wren"| FB
```

Na placa, a estrutura top-level reside em [ghrd_top.v](QuartusProject/ghrd_top.v), que instancia o PLL `CLOCK_100MGH` (gerando `outclk_0 = 100 MHz` a partir de `CLOCK_50`), o sistema Qsys `soc_system` (expondo `instrucao`, `ativa`, `clear`, `ready`, `valid`) e o módulo [top_sistema.v](QuartusProject/top_sistema.v). O diagrama de alto nível original encontra-se em [Diagrama_de_alto_nivel.svg](Imagens/Diagrama_de_alto_nivel.svg) e o protocolo de *handshake* em [protocolo_handshake.png](Imagens/protocolo_handshake.png).

---

## 1.3 Expansão do Rasterizador de Polígonos: de 4 para 10 Polígonos

Na versão anterior, `motorPol` suportava apenas **4 polígonos** (`polAddress` de 2 bits). Para viabilizar objetos 3D compostos por múltiplas faces e paredes (como a espada 3D com 5 faces e 5 laterais em [graficos.h](Jogo-Raposo-Pegue&Driver/bin/graficos.h#L525-L573)), a arquitetura do motor de polígonos e sua integração no `motorVideoTop` foram expandidas para **10 polígonos simultâneos**.

### 1.3.1 Alterações Estruturais em `UnidadeDeControle.v`, `motorPol.v` e `motorVideoTop.v`

1. **Alargamento do barramento de endereço de polígonos:**
   - Em [UnidadeDeControle.v](QuartusProject/UnidadeDeControle.v#L19), [top_sistema.v](QuartusProject/top_sistema.v#L35) e [motorPol.v](QuartusProject/motorPol.v#L4), `polAddress` passou de 2 bits (`[1:0]`) para **4 bits (`[3:0]`)**.
   - Em `POLINF` (`3'b100`), o índice é extraído de `instrucao_reg[22:19]`; em `POLCFG` (`3'b101`), de `instrucao_reg[13:10]`.
2. **Buffer duplo (*double buffering*) dos descritores (`polBuf` → `pol`):**
   - Cada polígono é armazenado em uma palavra de **78 bits**: `[77]` = `visivel`, `[76]` = `trapezio`, `[75:68]` = `cor[7:0]`, `[67:51]` = vértice 3 `(x3, y3)`, `[50:34]` = vértice 2, `[33:17]` = vértice 1 e `[16:0]` = vértice 0 (`x` de 9 bits + `y` de 8 bits).
   - As instruções do HPS escrevem exclusivamente em `polBuf[polAddress]` no clock de 100 MHz (`salva_info` atualiza apenas o vértice indicado por `cordenada`; `salva_config` atualiza apenas os 10 MSBs `[77:68]`).
   - Quando a `MEF_geral_layer` habilita a camada de polígonos (`posedge enable`), todos os 10 descritores ativos (`u = 0..9`) são transferidos atomicamente de `polBuf[u]` para `pol[u]`, evitando deformações de polígonos no meio da varredura de um quadro (*tearing* geométrico).
3. **Instanciação paralela de 10 geradores e multiplexação de prioridade:**
   - O bloco `generate` (`GEN_POLIGONOS`) em [motorPol.v](QuartusProject/motorPol.v#L61-L75) replica **10 instâncias** (`e = 0` até `9`) de `poligono_gerador`, todas avaliando simultaneamente a coordenada `(next_x, next_y)` gerada pelo `contadorVid`.
   - O multiplexador combinacional de saída (`pixelS`) percorre `u = 0..9`: se `pixel[u] != 8'h00` e `pol[u][77]` (`visivel == 1`), `pixelS` recebe `pixel[u]`. Assim, polígonos de **índice maior têm prioridade visual** sobre índices menores (o polígono `9` sobrepõe todos os anteriores).
4. **Estabilização temporal com `clkP4` (25 MHz) em `motorPol` e `motorVideoTop`:**
   - Como 10 módulos `poligono_gerador` calculam em paralelo até 4 produtos vetoriais com sinal cada (`40` multiplicações combinacionais simultâneas), o caminho crítico é elevado (ver [calculo_aresta_poligono.svg](Imagens/calculo_aresta_poligono.svg) e [estabilizacao_temporizacao_clock.svg](Imagens/estabilizacao_temporizacao_clock.svg)).
   - Por isso, `motorPol` divide o clock de 100 MHz por 4 via `divisor_por_4` (`clkP4 = 25 MHz`, período de `40 ns`), mantendo cada pixel `(next_x, next_y)` estável por 4 ciclos de 100 MHz.
   - Em [motorVideoTop.v](QuartusProject/motorVideoTop.v#L154-L179), foi adicionado um estágio registrador dedicado no mesmo domínio `clkP4`: na borda de subida de `clkP4`, quando `enablePol` está ativo e `pol_pixel > 0`, o módulo registra `pol_address_reg <= pol_address`, `pol_pixel_reg <= pol_pixel` e `wren_pol_reg <= 1` (zerando `wren_pol_reg` caso o pixel seja transparente). O mux final seleciona esses registradores diretamente quando `enablePol == 1`.

### 1.3.2 Por que o limite é 10 (e não 16) e o que acontece com os índices `10` a `15`?

Embora `polAddress` tenha **4 bits (`0–15`)**, o número de instâncias em hardware foi limitado a **10 (`0–9`)** porque **10 geradores consumiram exatamente 100% dos blocos DSP da FPGA Cyclone V (`87 / 87`)** e **87% das ALMs (`27.925 / 32.070`)**, tornando inviável sintetizar 11 ou 16 unidades no dispositivo.

Na implementação atual de [motorPol.v](QuartusProject/motorPol.v#L20-L85), existem **dois comportamentos distintos** quando o índice enviado ultrapassa `9`:

| Índice `polAddress` | Situação no Hardware (`motorPol.v`) | O que acontece na prática |
| :---: | :--- | :--- |
| **`0` a `9`** | Possuem registradores em `polBuf[0:9]` e `pol[0:9]`, instâncias `GEN_POLIGONOS[0..9]` e entrada no mux `pixelS`. | **Funcionamento normal.** Os polígonos são gravados, copiados em `posedge enable` e rasterizados na tela (prioridade crescente `0 → 9`). |
| **`10`** | Os vetores foram declarados como `reg [77:0] pol [0:10]` e `reg [77:0] polBuf [0:10]` (11 posições), mas todos os laços `for` (`reset`, cópia `pol <= polBuf`, `GEN_POLIGONOS` e `pixelS`) usam `u < 10` e `e < 10`. | **Buffer morto (silencioso).** A escrita via `POLINF`/`POLCFG` grava normalmente em `polBuf[10]` (que inclusive não é zerado no `!reset`), porém `polBuf[10]` **nunca é copiado para `pol[10]`**, **não possui `poligono_gerador`** associado e **nunca é lido** no mux de saída `pixelS`. Nada aparece na tela e os polígonos `0–9` não são afetados. |
| **`11` a `15`** | O sinal `polAddress` (`[3:0]`) pode assumir valores `4'd11` a `4'd15`, que estão **além do limite superior** da declaração `polBuf [0:10]`. | **Acesso fora de faixa (*out-of-bounds*).** Em Verilog (síntese e simulação), a escrita em `polBuf[polAddress]` com índice `11..15` é descartada/sem efeito — nenhum registrador válido é alterado, os polígonos `0–9` permanecem intactos e nada é renderizado. |

---

## 1.4 Nova Instrução `000` (`WRMEM`): Caminho Completo no Hardware

Na arquitetura anterior, os gráficos de *sprites* vinham de uma ROM fixa (`sprite_rom_m10k`, comentada em [motorSprites_Blitter.v](QuartusProject/motorSprites_Blitter.v#L57-L61)) e o *background* exibia apenas blocos de cor sólida uniforme (`8 bits` direto no `tileMap`).

Para permitir **carregamento dinâmico de texturas pelo software em execução no HPS** (sem recompilar o bitstream da FPGA), foi criada a instrução **`000` (`WRMEM`)** e todo o caminho de escrita/leitura até duas RAMs dual-port (`RamDinamicaSprt` e `ram_padroes`).

### Diagrama do Caminho da Instrução `000`

```mermaid
flowchart TB
    SW["driver.S: enviar_escrita_mem(data, address, mem)\n[31:29]=000 | [28]=mem | [21:8]=address | [7:0]=data"]
    HS["Handshake 4 fases (PIO_INST / PIO_ATIVA / PIO_READY / PIO_VALID / PIO_CLEAR)"]
    UC_DEC["UnidadeDeControle — DECODE (opcode 000)"]

    subgraph SPR_PATH["Caminho mem = 1 (Sprites)"]
        UC_SPR["DECODE: data_w_ram = [7:0], add_w_ram = [22:8]\nSAVE: w_ram = 1 (pulso de 1 ciclo, zerado em FETCH)"]
        M_SPR["motorSprites_Blitter\nRamDinamicaSprt (16.384 x 8 bits, porta A = escrita)"]
        READ_SPR["Leitura na porta B durante blitting:\nrdaddress = (tile_id[5:0], py_flipped[3:0], px_flipped[3:0])"]
        UC_SPR --> M_SPR --> READ_SPR
    end

    subgraph BG_PATH["Caminho mem = 0 (Tiles de Background)"]
        UC_BG["DECODE: pat_data = [7:0], pat_addr = [22:8]\nSAVE: pat_write = 1"]
        M_BG["motorBack_Ground\nram_padroes (16.384 x 8 bits M10K, porta A = escrita)"]
        READ_BG["Leitura na porta B durante varredura:\npat_rd_addr = (tileMap[enderecoTile], next_y[2:0], next_x[2:0])\n+ atraso de 1 ciclo (address_r, done_r)"]
        UC_BG --> M_BG --> READ_BG
    end

    SW --> HS --> UC_DEC
    UC_DEC -->|"bit 28 = 1"| UC_SPR
    UC_DEC -->|"bit 28 = 0"| UC_BG
```

### Passo a passo da implementação (fora as RAMs em si)

1. **Software e Driver ARMv7 ([driver.h](Jogo-Raposo-Pegue&Driver/bin/driver.h#L18-L33) e [driver.S](Jogo-Raposo-Pegue&Driver/bin/driver.S#L169-L177)):**
   - `driver.h` exporta `MEM_DEST_TILE = 0`, `MEM_DEST_SPRITE = 1` e `enviar_escrita_mem(uint32_t data, uint32_t address, uint32_t mem)`.
   - Em `driver.S`, os argumentos chegam em `r0` (`data`), `r1` (`address`) e `r2` (`mem`). A rotina monta a palavra de 32 bits em `r12` com instruções `bfi`:
     - `mov r12, #(0 << 29)` → *opcode* `000` nos bits `[31:29]`
     - `bfi r12, r2, #28, #1` → `TIPO_MEM` no bit `[28]`
     - `bfi r12, r0, #0, #8` → `DATA` nos bits `[7:0]`
     - `bfi r12, r1, #8, #14` → `ADDRESS` nos bits `[21:8]`
   - Em seguida, carrega `g_virtual_base` e desvia por *tail call* (`b enviar_instrucao`) para transmitir a palavra pelo protocolo de *handshake* de 4 fases via PIOs (`PIO_READY`, `PIO_INST`, `PIO_ATIVA`, `PIO_VALID`, `PIO_CLEAR`).

2. **Captura na Unidade de Controle ([UnidadeDeControle.v](QuartusProject/UnidadeDeControle.v#L43-L178)):**
   - A UC ganhou **6 novas portas de saída** dedicadas à instrução `000`:
     - Banco de *sprites*: `w_ram` (1 bit), `add_w_ram[13:0]`, `data_w_ram[7:0]`.
     - Banco de *tiles*: `pat_write` (1 bit), `pat_addr[13:0]`, `pat_data[7:0]`.
   - No estado **`FETCH`**: ao receber `ativa` (pulso de 1 ciclo do `rising_edge_detector`), registra `instrucao_reg <= instrucao` e zera `w_ram <= 0` (além dos demais pulsos de escrita).
   - No estado **`DECODE`**: ao decodificar `3'b000`, testa o bit seletor `instrucao_reg[28]`:
     - Se `1` (*sprite*): registra `data_w_ram <= instrucao_reg[7:0]` e `add_w_ram <= instrucao_reg[22:8]`.
     - Se `0` (*tile*): registra `pat_data <= instrucao_reg[7:0]` e `pat_addr <= instrucao_reg[22:8]`.
     - *(Detalhe de largura: embora o slice no código seja `[22:8]`, os registradores `add_w_ram` e `pat_addr` são `[13:0]` — 14 bits — portanto o bit `[22]` é descartado no Verilog e somente os bits `[21:8]` formam o endereço `0..16.383`, compatível com o `bfi` de 14 bits do driver.)*
   - No estado **`SAVE`**: com `data_*` e `add_*`/`pat_*` já estabilizados desde o ciclo `DECODE` (eliminando *glitches* de endereço durante a borda de escrita), ativa a habilitação de escrita correspondente:
     - `if (instrucao_reg[28]) w_ram <= 1;`
     - `else pat_write <= 1;`
   - *(Observação de implementação em `UnidadeDeControle.v`: `w_ram` é explicitamente zerado no retorno ao estado `FETCH` na linha 85, gerando um pulso de escrita de exatamente 1 ciclo de clock; já `pat_write` é zerado apenas no reset físico `!rst` ou na instrução `001` `RST`, mantendo-se em `1` após a primeira escrita de tile. Como `pat_addr` e `pat_data` permanecem constantes até o próximo `DECODE` de `3'b000` com `bit[28]==0` — que atualiza endereço e dado simultaneamente no mesmo clock antes da transição para `SAVE` —, a escrita contínua no mesmo endereço é idempotente.)*

3. **Roteamento em `top_sistema.v` e `motorVideoTop.v`:**
   - [top_sistema.v](QuartusProject/top_sistema.v#L23-L179) declara os barramentos internos `w_ram`, `add_w_ram`, `data_w_ram` e `pat_write`, `pat_addr`, `pat_data`, interligando `UnidadeDeControle` (`u_controlador`) a `motorVideoTop` (`u_video`).
   - [motorVideoTop.v](QuartusProject/motorVideoTop.v#L89-L152) roteia `(pat_data, pat_addr, pat_write)` diretamente para `u_bg` (`motorBack_Ground`) e `(w_ram, add_w_ram, data_w_ram)` diretamente para `u_sprt` (`motorSprites_Blitter`). Como as memórias internas são **dual-port** (porta A exclusiva para escrita e porta B exclusiva para leitura), a gravação via instrução `000` não disputa o barramento de saída com a `MEF_geral_layer`.

4. **Integração no Motor de *Sprites* ([motorSprites_Blitter.v](QuartusProject/motorSprites_Blitter.v#L45-L62)):**
   - A antiga `sprite_rom_m10k` foi substituída pelo IP dual-port `RamDinamicaSprt` (`16.384 × 8 bits`, inicializado no *power-up* com `./sprites.mif`).
   - A porta de escrita recebe `.wraddress(add_w_ram)`, `.data(data_w_ram)` e `.wren(w_ram)` no clock de 100 MHz.
   - A porta de leitura permanece controlada pela FSM do *blitter* (`ST_SETUP_ROM → ST_WAIT_ROM → ST_WRITE_BUF`) com `rom_addr <= {tile_id, py_flipped, px_flipped}`, permitindo sobrescrever em tempo real qualquer dos 64 *sprites* (`16 × 16`) sem alterar o circuito de varredura.

5. **Integração e Alinhamento de Pipeline no Motor de *Background* ([motorBack_Ground.v](QuartusProject/motorBack_Ground.v#L149-L189)):**
   - O `tileMap[0:1199]` (`40 × 30` células de 8 bits) agora guarda **IDs de *tiles* (`0–255`)** em vez de cores diretas.
   - Durante a varredura de tela (`contadorVid`), a coordenada `(next_x, next_y)` divide-se em índice de célula `(next_x[8:3], next_y[7:3])` somado aos registradores de *scroll* (`offset_x`, `offset_y`) para ler `tile_id = tileMap[enderecoTile]`, e os 3 bits menos significativos formam o deslocamento dentro do bloco `8 × 8`: `pat_rd_addr = {tile_id, next_y[2:0], next_x[2:0]}`.
   - Esse endereço entra na porta de leitura de `ram_padroes` (IP M10K `16.384 × 8 bits` alimentado na porta de escrita por `pat_write`, `pat_addr` e `pat_data`).
   - **Compensação de latência da RAM:** Como a `ram_padroes` possui 1 ciclo de latência registrada (`pat_q` sai 1 clock após `pat_rd_addr`), `motorBack_Ground` adiciona os registradores `address_r` e `done_r` para atrasar `address_cnt` e `done_cnt` em exatamente **1 ciclo de clock**, garantindo que o pixel lido (`colorOut = pat_q`) chegue alinhado ao endereço de destino (`address`) no `RAMVIDEO` (com um último registro de endereço `w_address_reg` em [top_sistema.v](QuartusProject/top_sistema.v#L187-L193)).

---

## 1.5 Análise de Recursos e Temporização (Cyclone V)

Comparando a compilação atual ([soc_system.fit.summary](QuartusProject/output_files/soc_system.fit.summary) — Quartus Prime `25.1std.0`, FPGA `5CSEMA5F31C6`) com a fase anterior (4 polígonos e ROM estática):

| Recurso da FPGA (`5CSEMA5F31C6`) | Fase Anterior (4 polígonos) | Versão Atual (10 polígonos + `WRMEM`) | Variação / Motivo Principal |
| :--- | :---: | :---: | :--- |
| **Utilização Lógica (ALMs)** | `11.606 / 32.070` (`36%`) | **`27.925 / 32.070` (`87%`)** | **`+140,6%`** — replicação de `4 → 10` instâncias combinacionais de `poligono_gerador`. |
| **Total de Registradores** | `16.390` | **`17.893`** | **`+1.503`** — expansão de `polBuf`/`pol` (`78 bits` × 11), `clkP4` regs e barramentos de `WRMEM`. |
| **Blocos DSP** | `80 / 87` (`92%`) | **`87 / 87` (`100%`)** | **Teto físico atingido** pelos multiplicadores dos 10 geradores de polígono em paralelo. |
| **Bits de Memória de Bloco** | `1.886.208 / 4.065.280` (`46%`) | **`2.017.280 / 4.065.280` (`50%`)** | **`+131.072 bits` (`16 KB`)** — adição de `ram_padroes` (`16.384 × 8`) ao lado de `RamDinamicaSprt`. |
| **Blocos RAM (`M10K`)** | — | **`252 / 397` (`63%`)** | Dual-port `RAMVIDEO` (ping-pong) + `RamDinamicaSprt` + `ram_padroes` + buffers HPS. |
| **Pinos / PLLs / DLLs** | `382 (84%)` / `1 (17%)` / `1 (25%)` | `382 (84%)` / `1 (17%)` / `1 (25%)` | Mantidos inalterados. |

Em relação à análise de temporização ([soc_system.sta.summary](QuartusProject/output_files/soc_system.sta.summary)):
- Os domínios `clock_50_1` (slack `+2,680 ns`) e SDRAM do HPS (`+1,730 ns`) fecharam com folga positiva.
- No clock de `100 MHz` da PLL (`outclk_0`), o *Timing Analyzer* reporta slack negativo de setup (`-3,987 ns`, `TNS = -705,753 ns` no modelo Slow 1100mV 85C) porque as cadeias combinacionais de `poligono_gerador` são avaliadas como caminho de ciclo único de `10 ns`. Na operação real em hardware, tanto o `contadorVid` do `motorPol` quanto o estágio de saída em `motorVideoTop` são amostrados por **`clkP4` (25 MHz = período de `40 ns`)**, dando margem física de 4 ciclos do clock base para estabilização antes da captura no *framebuffer*.

---

## 1.6 Especificação Atualizada da ISA

> A especificação completa também foi atualizada em `especifica_o_da_isa_do_coprocessador_gr_fico.md`.

Todas as instruções possuem **32 bits (`[31:0]`)**, com *opcode* nos bits `[31:29]` e transmissão via *handshake* de 4 fases sobre a ponte MMIO (`0xFF200000`):

| Opcode | Mnemônico | Rotina no Driver (`driver.S`) | Formato dos Bits (`[31:0]`) | Resumo Funcional |
| :---: | :--- | :--- | :--- | :--- |
| **`000`** | **`WRMEM`** | `enviar_escrita_mem(data, addr, mem)` | `[31:29]=000` \| `[28]=TIPO_MEM` \| `[27:22]=0` \| `[21:8]=ADDRESS` \| `[7:0]=DATA` | **Escreve 1 byte na RAM de Tiles (`mem=0`, `ram_padroes`) ou Sprites (`mem=1`, `RamDinamicaSprt`).** |
| `001` | `RST` | `enviar_reset()` | `[31:29]=001` \| `[28:0]=0` | Limpa registradores na UC (`DECODE`) e pulsa `reset_inst = 0` (`SAVE`). |
| `010` | `SPRINF` | `enviar_sprite_info(cam, id, x, y)` | `[31:29]=010` \| `[28:23]=CAMADA` \| `[22:17]=ID` \| `[16:8]=X` \| `[7:0]=Y` | Define padrão e posição `(X, Y)` de uma camada de sprite na OAM. |
| `011` | `SPRCFG` | `enviar_sprite_config(cam, vis, fx, fy)` | `[31:29]=011` \| `[28:9]=0` \| `[8:3]=CAMADA` \| `[2]=VIS` \| `[1]=FX` \| `[0]=FY` | Define visibilidade e espelhamento X/Y preservando `(X, Y, ID)`. |
| `100` | `POLINF` | `enviar_pol_info(cam, vert, x, y)` | `[31:29]=100` \| `[28:23]=0` \| `[22:19]=CAMADA` \| `[18:17]=VERT` \| `[16:8]=X` \| `[7:0]=Y` | Define coordenada `(X, Y)` de um dos 4 vértices do polígono. |
| `101` | `POLCFG` | `enviar_pol_config(cam, vis, trap, cor)` | `[31:29]=101` \| `[28:14]=0` \| `[13:10]=CAMADA` \| `[9]=VIS` \| `[8]=TRAP` \| `[7:0]=COR` | Configura visibilidade, modo triângulo/trapézio e cor RGB332. |
| `110` | `BGINF` | `enviar_bg_info(fn, roll, x, y, cor)` | `[31:29]=110` \| `[28:22]=0` \| `[21]=FN` \| `[20:19]=ROLL` \| `[18:13]=X` \| `[12:8]=Y` \| `[7:0]=COR` | Escreve **ID do tile (`0–255`)** na grade `40×30` (`fn=0`) ou faz *scroll* (`fn=1`). |
| `111` | `TGLAY` | `enviar_toggle_layer(layer)` | `[31:29]=111` \| `[28:1]=0` \| `[0]=LAYER` | Alterna prioridade: `0` (`BG→POL→SPRT`) ou `1` (`BG→SPRT→POL`). |

### Detalhamento da Instrução `000` (`WRMEM`)

- **`TIPO_MEM` (`[28]`):**
  - **`0` (`MEM_DEST_TILE`):** Grava em `ram_padroes` (`256` *tiles* de `8 × 8` pixels). Endereço: `address = id_tile * 64 + y * 8 + x` (`{id_tile[7:0], y[2:0], x[2:0]}`). O byte `0x00` é renderizado normalmente como cor preta.
  - **`1` (`MEM_DEST_SPRITE`):** Grava em `RamDinamicaSprt` (`64` *sprites* de `16 × 16` pixels). Endereço: `address = id_sprite * 256 + y * 16 + x` (`{id_sprite[5:0], y[3:0], x[3:0]}`). O byte `0x00` é tratado como pixel **transparente** no compositor.
- **Exemplo de codificação:** `enviar_escrita_mem(0xE0, 291, MEM_DEST_SPRITE)` grava vermelho (`0xE0`) no pixel `(3, 2)` do sprite `1` (`1*256 + 2*16 + 3 = 291 = 0x0123`), gerando a palavra `0x100123E0`.

---

## 1.7 Resumo das Funções do Driver (`driver.S`)

O *driver* em ARMv7 Assembly (`driver.S`) gerencia o acesso físico à ponte HPS-FPGA via `/dev/mem` e abstrai a codificação das instruções de 32 bits. Todas as rotinas de comando montam a palavra de instrução com instruções `bfi` (*Bit Field Insert*), carregam `g_virtual_base` e desviam por *tail call* (`b enviar_instrucao`) preservando o `lr` do chamador.

### Controle de Memória e Barramento

| Função | O que faz |
| :--- | :--- |
| `abrir_memoria()` | Abre `/dev/mem` (`sys_open`) e mapeia `2 MB` a partir de `0xFF200000` (`sys_mmap2`), salvando o descritor em `g_fd` e o endereço virtual em `g_virtual_base` (retorna o ponteiro ou `-1` em erro). |
| `fechar_memoria()` | Libera o mapeamento (`sys_munmap`), fecha `/dev/mem` (`sys_close`) e reinicia `g_virtual_base = 0` e `g_fd = -1`. |
| `enviar_instrucao(inst, base)` | Executa o protocolo de *handshake* de 4 fases nos PIOs MMIO (`READY`, `INST`, `ATIVA`, `VALID`, `CLEAR`) para transmitir uma palavra de 32 bits à FPGA. |

### Funções de Instrução da ISA

| Função | Opcode | O que faz |
| :--- | :---: | :--- |
| `enviar_escrita_mem(data, addr, mem)` | `000` | Grava 1 byte (`data`) no endereço (`addr`) da RAM dinâmica de *tiles* (`mem = 0`) ou de *sprites* (`mem = 1`). |
| `enviar_reset()` | `001` | Envia `0x20000000` para limpar os registradores da Unidade de Controle e reiniciar os motores de vídeo. |
| `enviar_sprite_info(cam, id, x, y)` | `010` | Define o padrão (`id`, `0–63`) e a posição `(x, y)` de uma camada de *sprite* (`0–63`) na OAM. |
| `enviar_sprite_config(cam, vis, fx, fy)` | `011` | Configura visibilidade e espelhamento horizontal/vertical (`fx`, `fy`) do *sprite* sem alterar posição ou ID. |
| `enviar_pol_info(cam, vert, x, y)` | `100` | Define as coordenadas `(x, y)` de um dos quatro vértices (`0–3`) de um polígono (`0–9` efetivos). |
| `enviar_pol_config(cam, vis, trap, cor)` | `101` | Configura visibilidade, tipo de forma (`0` = triângulo, `1` = trapézio/quadrilátero) e cor RGB332 do polígono. |
| `enviar_bg_info(fn, roll, x, y, cor)` | `110` | Escreve o índice do *tile* (`cor`, `0–255`) na posição `(x, y)` do *tilemap* `40×30` (`fn = 0`) ou executa *scroll* (`fn = 1`, direção `roll`). Recebe `cor` pela pilha (`[sp]`). |
| `enviar_toggle_layer(layer)` | `111` | Alterna a prioridade de exibição entre camadas (`0` = *sprites* na frente; `1` = polígonos na frente). |

## 1.8 Limites Detalhados de Todas as Funções do Driver

Em [driver.S](Jogo-Raposo-Pegue&Driver/bin/driver.S), a montagem das instruções usa a instrução ARM **`bfi`** (*Bit Field Insert*). Isso significa que **o driver não valida faixas nem retorna erro** quando um parâmetro ultrapassa a largura do campo: os bits excedentes são simplesmente truncados pela máscara de bits de `bfi`.

Abaixo estão descritos **ambos os limites** (o **limite da palavra/campo no `driver.S`** e o **limite efetivo no hardware/tela**), além do comportamento exato fora de faixa para todas as funções declaradas em [driver.h](Jogo-Raposo-Pegue&Driver/bin/driver.h):

### 1.7.1 Funções de Infraestrutura e Barramento
1. **`void *abrir_memoria(void)`**
   - Abre `/dev/mem` (`O_RDWR | O_SYNC`, syscall `sys_open = 5`) e mapeia via `sys_mmap2` (`192`) a janela física **`0xFF200000`** com tamanho fixo **`HW_REGS_SPAN = 0x00200000` (2 MB)**.
   - Atualiza `g_fd` e `g_virtual_base`. Em caso de falha (`open` ou `mmap2` retornando erro Linux), imprime mensagem via `puts` e retorna **`(void *)-1`** (`0xFFFFFFFF`). *(Requer execução como `root`/`sudo`.)*
2. **`void fechar_memoria(void)`**
   - Executa `sys_munmap` (`91`) sobre `g_virtual_base` com tamanho `2 MB`, zera `g_virtual_base = 0`, fecha `g_fd` (`sys_close = 6`) e define `g_fd = -1`.
3. **`void enviar_instrucao(uint32_t instrucao, void *virtual_base)`**
   - Aceita qualquer palavra de **32 bits** (`0x00000000–0xFFFFFFFF`) e um ponteiro base válido (`g_virtual_base`).
   - Fica em *polling* bloqueante nos offsets `PIO_READY_BASE` (`0x20`) e `PIO_VALID_BASE` (`0x30`), escrevendo em `PIO_INST_BASE` (`0x00`), `PIO_ATIVA_BASE` (`0x10`) e `PIO_CLEAR_BASE` (`0x40`). Se `virtual_base` for nulo/inválido ocorrerá *segmentation fault*; se a FPGA não estiver programada com o circuito, ficará presa em `wait_ready`.

### 1.7.2 Funções de Instrução da ISA
4. **`void enviar_escrita_mem(uint32_t data, uint32_t address, uint32_t mem)`** *(Opcode `000`)*
   - **`data`**: campo de **8 bits (`0–255` / `0x00–0xFF`)** tanto no `bfi` quanto na largura das duas RAMs. Em **`mem = 1` (`MEM_DEST_SPRITE`)**, `0x00` é **transparente** (`spr_pixel > 0` no `motorVideoTop`), restando `0x01–0xFF` como cores visíveis; em **`mem = 0` (`MEM_DEST_TILE`)**, toda a faixa `0x00–0xFF` é cor RGB332 opaca (incluindo `0x00` = preto).
   - **`address`**: campo de **14 bits (`0–16.383` / `0x0000–0x3FFF`)** tanto no `bfi` (`[21:8]`) quanto nas RAMs (`numwords = 16384`).
     - Quando `mem = 0` (`ram_padroes`): divide-se em `256` *tiles* (`0–255`) × `64` bytes (`8×8`), ou seja `{id_tile[7:0], linha[2:0], coluna[2:0]}`.
     - Quando `mem = 1` (`RamDinamicaSprt`): divide-se em `64` *sprites* (`0–63`) × `256` bytes (`16×16`), ou seja `{id_sprite[5:0], py[3:0], px[3:0]}`.
   - **`mem`**: **1 bit (`0` ou `1`)** no bit `[28]`: `0` seleciona *Tiles* (`pat_write`), `1` seleciona *Sprites* (`w_ram`). Valores `>= 2` têm apenas o LSB considerado pelo `bfi`.

5. **`void enviar_reset(void)`** *(Opcode `001`)*
   - Não possui parâmetros; envia `0x20000000` (`[31:29] = 001`). Reinicia os registradores da UC e pulsa `reset_inst = 0` por 1 ciclo de 100 MHz para os motores de vídeo.

6. **`void enviar_sprite_info(uint32_t camada, uint32_t id, uint32_t x, uint32_t y)`** *(Opcode `010`)*
   - **`camada`**: **6 bits (`0–63`)** no `bfi` e na OAM (`oam[0:63]`). Camada `0` possui a maior prioridade visual.
   - **`id`**: **6 bits (`0–63`)** no `bfi` e na `RamDinamicaSprt` (`64` padrões de `16×16`).
   - **`x`**:
     - *Limite do campo (`bfi` / ISA):* **9 bits (`0–511`)**.
     - *Limite efetivo da tela:* **`0–319`** (`320 px` de largura; **`0–304`** para manter o sprite `16×16` inteiro dentro da tela). Em `motorSprites_Blitter`, `offscreen = (pos_x + px >= 320) || (pos_y + py >= 240)`: valores entre `305` e `319` sofrem recorte (*clipping*) na borda direita, e valores entre `320` e `511` tornam todos os pixels *offscreen* (nada é desenhado).
   - **`y`**:
     - *Limite do campo (`bfi` / ISA):* **8 bits (`0–255`)**.
     - *Limite efetivo da tela:* **`0–239`** (`240 px` de altura; **`0–224`** para o sprite inteiro). Entre `225` e `239` há recorte na borda inferior; entre `240` e `255` nada é desenhado.

7. **`void enviar_sprite_config(uint32_t camada, uint32_t visivel, uint32_t flipx, uint32_t flipy)`** *(Opcode `011`)*
   - **`camada`**: **6 bits (`0–63`)** no `bfi` e na OAM.
   - **`visivel`**, **`flipx`**, **`flipy`**: **1 bit (`0` ou `1`)** cada; valores acima de `1` têm apenas o bit 0 capturado pelo `bfi`.

8. **`void enviar_pol_info(uint32_t camada, uint32_t vertice, uint32_t x, uint32_t y)`** *(Opcode `100`)*
   - **`camada`**:
     - *Limite do campo (`bfi` / ISA):* **4 bits (`0–15`)**.
     - *Limite efetivo do hardware:* **`0–9`** (`10` polígonos sintetizados em `motorPol.v`).
     - *Comportamento para `10–15`:* índice **`10`** grava no registrador inerte `polBuf[10]` sem ser copiado para `pol` nem rasterizado; índices **`11–15`** ficam fora dos limites de `polBuf[0:10]` e são ignorados.
   - **`vertice`**: **2 bits (`0–3`)** tanto no campo quanto no hardware (`4` vértices por polígono; em modo triângulo usam-se `0–2`, em trapézio/quadrilátero `0–3`).
   - **`x`**:
     - *Limite do campo (`bfi` / ISA):* **9 bits (`0–511`)**.
     - *Limite efetivo da tela:* **`0–319`** (área visível do `contadorVid`). Coordenadas entre `320` e `511` são aceitas matematicamente por `poligono_gerador` (`sx` com 10 bits com sinal) para permitir vértices fora da borda direita com recorte automático no *viewport* `320×240`.
   - **`y`**:
     - *Limite do campo (`bfi` / ISA):* **8 bits (`0–255`)**.
     - *Limite efetivo da tela:* **`0–239`**. Coordenadas entre `240` e `255` funcionam da mesma forma para formas que ultrapassem a borda inferior.

9. **`void enviar_pol_config(uint32_t camada, uint32_t visivel, uint32_t trapezio, uint32_t cor)`** *(Opcode `101`)*
   - **`camada`**: **4 bits (`0–15`)** no `bfi`, com **`0–9`** efetivos em hardware (mesmo comportamento de `10` e `11–15` descrito acima).
   - **`visivel`**: **1 bit (`0` ou `1`)**.
   - **`trapezio`**: **1 bit (`0` ou `1`)**: `0` = triângulo (3 arestas), `1` = quadrilátero/trapézio (4 arestas).
   - **`cor`**:
     - *Limite do campo (`bfi` / ISA):* **8 bits (`0–255` / `0x00–0xFF`)**.
     - *Limite efetivo visível:* **`1–255` (`0x01–0xFF`)**, pois tanto `motorPol` (`pixel[u] != 8'h00`) quanto `motorVideoTop` (`pol_pixel > 0`) utilizam **`0x00` como transparente** — configurar `cor = 0` torna o polígono invisível mesmo com `visivel = 1`.

10. **`void enviar_bg_info(uint32_t funcao, uint32_t roll, uint32_t x, uint32_t y, uint32_t cor)`** *(Opcode `110`)*
    - **`funcao`**: **1 bit (`0` ou `1`)**: `0` grava `cor` (índice do *tile*) no `tileMap`; `1` executa deslocamento (*scroll*) segundo `roll`.
    - **`roll`**: **2 bits (`0–3`)**: `0` = +X (direita), `1` = -X (esquerda), `2` = +Y (baixo), `3` = -Y (cima).
    - **`x`**:
      - *Limite do campo (`bfi` / ISA):* **6 bits (`0–63`)**.
      - *Limite efetivo do hardware:* **`0–39`** (`40` colunas no `tileMap[0:1199]`). Se `x ∈ [40, 63]` for enviado com `funcao = 0`, `calc_x_w = (x_tile + offset_x > 39) ? (x_tile + offset_x - 40) : ...` faz *wrap* quando `offset_x = 0` (`40 → 0`), mas com `offset_x > 0` pode gerar `calc_x_w ≥ 40` (até `62`), gravando na linha seguinte ou além de `tileMap[1199]`.
    - **`y`**:
      - *Limite do campo (`bfi` / ISA):* **5 bits (`0–31`)**.
      - *Limite efetivo do hardware:* **`0–29`** (`30` linhas no `tileMap[0:1199]`). Se `y ∈ [30, 31]` com `offset_y > 0` (`calc_y_w ≥ 30`), `(calc_y_w * 40) + calc_x_w` ultrapassa o limite `1199` da memória `tileMap`.
    - **`cor`**: **8 bits (`0–255`)** no `bfi` e no `tileMap`. Representa o **índice do *tile* (`0–255`)** na `ram_padroes` (e não cor sólida direta); todo o intervalo `0–255` é válido e exibido sem transparência. *(Na convenção AAPCS do `driver.S`, `cor` é o 5º argumento, lido da pilha em `[sp]`.)*

11. **`void enviar_toggle_layer(uint32_t layer)`** *(Opcode `111`)*
    - **`layer`**: **1 bit (`0` ou `1`)**: `0` desenha `BG → POL → SPRT` (*sprites* na frente); `1` desenha `BG → SPRT → POL` (polígonos na frente).

---

# 2. Manual do Usuário e Validação Experimental

## 2.1 Requisitos e Fluxo de Programação na FPGA

- **Hardware:** Placa **DE1-SoC** (Cyclone V `5CSEMA5F31C6`) com Linux embarcado no HPS, cabo USB-Blaster conectado ao PC e monitor VGA conectado à placa.
- **Software:** **Quartus Prime** (compilado com a versão `25.1std.0`) para síntese/gravação do hardware e compilador `gcc` (nativo no ARM/Linux da placa ou *cross-compiler* `arm-linux-gnueabihf-gcc`).
- **Passos no Quartus Prime:**
  1. Abra o projeto [soc_system.qsf](QuartusProject/soc_system.qsf) (entidade *top-level* `ghrd_top`).
  2. Caso altere algum arquivo `.v`, execute **Compile Design** (o projeto utiliza [sprites.mif](QuartusProject/sprites.mif) para carga inicial de `RamDinamicaSprt`).
  3. Abra o **Programmer**, selecione o arquivo gerado [soc_system.sof](QuartusProject/output_files/soc_system.sof) e clique em **Start** para programar a FPGA.

## 2.2 Compilação e Execução do Driver e da Aplicação de Teste

Na pasta [Jogo-Raposo-Pegue&Driver/bin](Jogo-Raposo-Pegue&Driver/bin) na placa DE1-SoC (com Linux rodando no HPS):

```bash
cd Jogo-Raposo-Pegue&Driver/bin
gcc -O2 -o jogo jogo.c driver.S -lm
sudo ./jogo
```

> É necessário executar com `sudo` porque `abrir_memoria()` em [driver.S](Jogo-Raposo-Pegue&Driver/bin/driver.S) abre `/dev/mem` para mapear os `2 MB` da ponte HPS-FPGA (`0xFF200000`). Caso queira linkar o *driver* a qualquer outra aplicação C própria, basta incluir [driver.h](Jogo-Raposo-Pegue&Driver/bin/driver.h) e compilar junto com `driver.S`.

## 2.3 Testes Planejados e Resultados Observados

Para comprovar em hardware o funcionamento das duas novidades desta versão — a **instrução `000` (`WRMEM`)** e a **expansão para 10 polígonos** — além dos recursos base da ISA, foram executados testes integrados diretamente pelo sistema completo ([jogo.c](Jogo-Raposo-Pegue&Driver/bin/jogo.c) + [graficos.h](Jogo-Raposo-Pegue&Driver/bin/graficos.h)) e testes visuais de camada/geometria:

1. **Validação da Instrução `000` (`WRMEM`) para Tiles (`mem = 0`) e Sprites (`mem = 1`):**
   - Na inicialização (`inicializar_hardware_graficos`), `carregar_tiles_do_tsx` lê o arquivo de tileset e envia cada pixel de cada bloco `8 × 8` (`64` envios por *tile*) via `enviar_escrita_mem(..., MEM_DEST_TILE)` para preencher `ram_padroes`.
   - Em seguida, `carregar_todos_sprites` carrega dezenas de arquivos PNG `16 × 16` (`256` envios por *sprite*, convertendo alfa `< 128` para `0x00`) via `enviar_escrita_mem(..., MEM_DEST_SPRITE)` para atualizar `RamDinamicaSprt` dinamicamente, sobrescrevendo o conteúdo inicial de `sprites.mif`.
   - **Resultado:** Tanto os cenários compostos por *tiles* detalhados de `8 × 8` quanto todos os personagens, itens, inimigos e glifos de pontuação em *sprites* `16 × 16` passaram a ser exibidos corretamente na saída VGA sem necessidade de recompilação do hardware.

2. **Validação dos 10 Polígonos Simultâneos (`0–9`):**
   - A função `desenhar_espada3d` (executada em `animar_espada_3d_rapida`, por 65 quadros em rotação contínua) projeta **5 faces frontais/traseiras** (camadas `0–4`) e **5 paredes laterais** (camadas `5–9`), utilizando **todas as 10 instâncias** simultâneas do `motorPol` no modo trapézio (`trapezio = 1`).
   - De forma complementar, `desenhar_coracao3d` utiliza **7 camadas simultâneas** (`0–3` para faces e `4–6` para laterais).
   - **Resultado:** Com o divisor `clkP4` (`25 MHz`) e o estágio registrador de polígonos em `motorVideoTop`, todos os 10 quadriláteros foram rasterizados simultaneamente a ~60 FPS sem cintilações ou falhas de preenchimento, validando o funcionamento do buffer duplo `polBuf → pol` e da prioridade `0 → 9`.

3. **Validação de Alternância de Camadas e Modo Trapézio (Registros Fotográficos):**
   - Os testes de sobreposição com `TGLAY` (`111`) e seleção de modo quadrilátero (`trapezio = 1`) comprovam a composição correta entre os três motores no *framebuffer* ping-pong:
     - *Sprites* sobre polígonos (`layer = 0`): [toggle_layer_sprite_cima.jpg](Imagens/toggle_layer_sprite_cima.jpg)
     - Polígonos sobre *sprites* (`layer = 1`): [toggle_layer_sprite_embaixo.jpg](Imagens/toggle_layer_sprite_embaixo.jpg)
     - Modo trapézio ativo (`trapezio = 1`): [trapezio_ligado.jpg](Imagens/trapezio_ligado.jpg)
     - Cenas combinadas de teste: [teste1.jpg](Imagens/teste1.jpg), [teste2.jpg](Imagens/teste2.jpg) e [teste3.jpg](Imagens/teste3.jpg).
