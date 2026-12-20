# AppleTree Pro Gold

Gerenciador de arquivos em árvore para **ProDOS 8**, no estilo dos clássicos gerenciadores
de arquivos do PC dos anos 90, para Apple IIe / IIc / IIgs e Apple II+.

(c) Alexandre Souza - Tabajara Labs - Nov. 2026. Programa gratuito e independente, sem
vínculo com nenhum gerenciador de arquivos comercial.

## O que faz

- Lê o volume inteiro e mostra a **árvore de diretórios**, com uma janela de arquivos e um
  painel de estatísticas (arquivos, bytes, arquivos que casam com o filtro, marcados, espaço livre).
- **Arquivos:** copiar, mover, apagar, renomear, travar/destravar, ver em texto ou hex,
  executar programas SYS/BAS, marcar (tag) e agir sobre todos os marcados.
- **Diretórios:** criar, renomear, apagar, recolher/expandir ramos, "Showall" (todos os arquivos
  do disco numa lista só), filtro com curingas (`*` e `?`), ordenação por nome, tipo, data ou tamanho.
- Imprime a árvore ou a lista de arquivos (impressora no slot 1).
- Tela de entrada com logotipo e **barra de progresso** em porcentagem enquanto o volume é lido.
- Molduras e conectores da árvore em **MouseText** quando a máquina tem (IIe enhanced, IIc, IIgs,
  detectado sozinho); `- | +` nas outras.

## Hardware

| Máquina | Vídeo | Situação |
|---|---|---|
| Apple IIe enhanced (RamWorks) | 80 colunas da placa auxiliar | **testado no hardware real** |
| Apple II+ 64K + Saturn 128K | Videx Videoterm no slot 3 | escrito, ainda não testado |

A tabela de arquivos fica na memória da **RamWorks** (detectada sozinha): 1.024 arquivos por banco
de 64K, até 63.488 arquivos com 4 MB (testado no IIe lendo o Total Replay inteiro: 2.640 arquivos).
A lista de arquivos visível na janela também fica na RamWorks e é ordenada por código 6502 que roda
dentro do próprio banco: até 7.680 arquivos de uma vez (2.218 com RamWorks de até 256K). Sem RamWorks
o limite é de 16 arquivos. Diretórios: até 144 por volume (ver `HANDOFF.md`).

## Como usar

A imagem `build/appletree.po` (140 KB, ordem ProDOS) é **bootável**: traz o ProDOS 8 2.4.3 e o
BASIC.SYSTEM 1.7, e o AppleTree abre sozinho no boot (é o primeiro `.SYSTEM` da raiz). Grave-a num
disquete, num Floppy Emu / CFFA ou abra num emulador. Também dá para copiar só `build/ATPG.SYSTEM`
(tipo `$FF`, aux `$2000`) para qualquer volume ProDOS e executá-lo. `?` mostra a ajuda, `Q` sai.

O ProDOS 8 2.4.3 e o BASIC.SYSTEM 1.7 (pasta `tools/prodos`, com o bootblock) são a versão mantida
pela comunidade ([prodos8.com](https://prodos8.com), John Brooks e colaboradores), derivada do ProDOS
da Apple; não são uma versão oficial da Apple.

## Como compilar

Precisa do [cc65](https://cc65.github.io) e de Python 3.

```
cl65 -t apple2 -C src/atpg.cfg -Os -Cl -Wl -D,__STACKSIZE__=0x300 -m build/atpg.map -o build/ATPG.SYSTEM src/atpg.c src/plat_a2.c src/a2io.s
python tools/mkpo.py -b tools/prodos/BOOTBLOCK build/appletree.po APPLETREE tools/prodos/PRODOS:FF:0000 build/ATPG.SYSTEM:FF:2000 tools/prodos/BASIC.SYSTEM:FF:2000
```

(ou `make`). O tamanho da pilha tem de ir para o **linker** (`-Wl -D,...`).

## Estrutura

- `src/atpg.c` — núcleo: interface, árvore, comandos, visualizador
- `src/a2io.s` — drivers de 80 colunas (IIe e Videx), MouseText, teclado, MLI, impressora, RamWorks
- `src/vlsort.inc` — ordenação da lista visível (roda dentro do banco da RamWorks)
- `src/plat_a2.c` — camada ProDOS (cc65); `src/plat_linux.c` — harness de teste no PC
- `tools/atpg_host.py` — carrega e testa o programa num Apple real pela Super Serial Card
  (envia teclas e captura a tela); `tools/mkloader.py` gera o carregador serial sem cc65
  (v2: espera comandos em `$0308`; um AppleTree rodando no modo de teste volta a ele com `^\`
  e o Ctrl-Reset cai nele, então dá para recarregar o programa sem passar pelo Monitor)
- `HANDOFF.md` — estado detalhado, o que foi testado, armadilhas e próximos passos

## Licença

Conteúdo original sob **CC BY‑NC 4.0**: uso livre, inclusive em outros projetos, **desde que citada a origem (Tabajara Labs)** e **sem fins comerciais**. Detalhes em [`LICENCA.md`](LICENCA.md); texto legal em `LICENSE`. Material de terceiros mantém as licenças originais.
