# AppleTree Pro Gold - handoff para a sessao local (Windows, COM9)

Projeto: gerenciador de arquivos estilo arvore para ProDOS 8, em C (cc65) + asm 6502.
Alvos: Apple IIe enhanced (RamWorks >= 256K) e Apple II+ 64K + Saturn 128K com
placa Videx de 80 colunas no slot 3.

## Estrutura
- src/atpg.c       nucleo (UI, arvore, comandos, visualizador)
- src/plat.h       interface de plataforma
- src/plat_a2.c    ProDOS (cc65 dirent/open + chamadas MLI)
- src/vlsort.inc   ordenacao da lista visivel (roda dentro do banco da RamWorks, em $BC00)
- src/a2io.s       drivers de 80 col (IIe aux / Videx), teclado, MLI, impressora,
                   buffers ProDOS fixos em $1800/$1C00, modo de teste serial
- src/plat_linux.c harness de teste no Linux (tela falsa + teclas por script)
- tools/loader.s   carregador serial de 194 bytes em $0300 (SSC slot 1)
- tools/atpg_host.py  script do PC (pyserial): boot/upload/run/keys/snap
- tools/mkpo.py    gera imagem .po ProDOS de 140K (-b BOOTBLOCK: bootavel; tools/prodos tem PRODOS/BASIC.SYSTEM)
- build/ATPG.SYSTEM, build/appletree.po, build/loader.bin  (ja compilados)

## Mapa de memoria (Apple)
$0800-$13FF arvore de diretorios (144 x 21 bytes) | $1400 order | $1490 vlist |
$1600 lista de volumes | $1700 checkpoints do visualizador | $1800-$1FFF 2 buffers ProDOS |
$2000-$BEFF programa (cc65, src/atpg.cfg = apple2-system.cfg + segmento HELP; pilha C $300) | LC $D400-$DFFF visualizador.
ATENCAO heap: o opendir do cc65 faz malloc de ~590 bytes, no heap entre o fim do BSS e a pilha. O tamanho
da pilha tem de ir para o LINKER (`-Wl -D,__STACKSIZE__=0x400`); `-D __STACKSIZE__` sozinho vai so para o
compilador e a pilha fica com 2 KB -> heap pequeno -> volumes aparecem vazios (era o "I/O error" de 2026-11-22).
Com $400 sobram ~1,4 KB de heap. Se o BSS crescer, conferir no build/atpg.map.
2026-11-29: pilha baixada para $300 (malloc proprio ja nao depende do heap; maiores locais = 40 bytes; a recursao
do desempate foi para asm). Limite do BSS passou a $BC00. Compilar com `-Wl -D,__STACKSIZE__=0x300`.
Limite atual: 63.488 arquivos com a RamWorks de 4 MB (1024 por banco, o ultimo banco guarda a lista visivel;
16 sem RamWorks) / 144 diretorios.

## Teste no hardware (SSC slot 1, 19200, COM9) -- funcionou em 2026-11-22
**Desde 2026-11-28: pela ponte serial** (Documents/Claude/pontes, `ponte_serial_appletree_v1.bat` = ponte v7,
COM9 19200 2 stop bits). O usuario so abre a ponte (dois cliques) e digita `IN#1`/`PR#1` no IIe; o Claude poe arquivos
`.txt` em `envio/` (primeira linha `#raw`, depois `#atpg all build\ATPG.SYSTEM {DOWN}{RET}`, `#atpg keys ...`,
`#atpg snap`) e le `serial.log`; cada captura vai para `telas/tela_AAAAMMDD_HHMMSS.txt`. A ponte usa as funcoes do
tools/atpg_host.py (boot/upload/run/keys/snap), entao corrigir o protocolo ali vale para os dois jeitos.
Compilar: o Claude tem um cc65 proprio (V2.19 Git 2fa92f9) na VM dele; o binario sai igual ao do Windows a menos de 1 byte.

Jeito antigo (manual, ainda vale):
1. No IIe: bootar ProDOS + BASIC.SYSTEM, digitar `IN#1` e `PR#1` (a tela fica sem cursor: normal).
   (So um programa pode abrir a COM9: feche a ponte do CFFA antes.)
2. `python tools/atpg_host.py COM9 all build/ATPG.SYSTEM "{DOWN}{RET}"`
   - digita o loader no Monitor ($0300-$03C3) e confere; carrega o programa em blocos de 256 com ACK $06
     (um '.' por bloco na ultima linha do Apple); confere `S=xxxx`; manda `J` e captura a tela.
   - depois: `python tools/atpg_host.py COM9 keys "..."` e `... snap`
   - na captura, letras minusculas / '#' = video inverso
   - teclas: {UP} {DOWN} {LEFT} {RIGHT} {RET} {ESC} {^X} {@C}=Open-Apple+C {SNAP} {WAIT}
3. Licoes (sem controle de fluxo na SSC): o PC manda com 2 stop bits e so apos o ACK de cada bloco;
   o Apple manda ASCII com bit 7 ligado; nunca usar COUT depois de carregar sobre $9A00+ (mata o BASIC.SYSTEM,
   dono do gancho PR#1); no pyserial/Windows, mudar o timeout logo apos write() pode perder o byte.
   O loader e gerado por `python tools/mkloader.py` (montador 6502 minimo embutido, sem cc65).
4. Alternativa sem serial: copiar build/ATPG.SYSTEM (tipo $FF, aux $2000) para o CFFA, ou usar build/appletree.po.

Observado no IIe real: tela e teclado IIe (80STORE/PAGE2, ALTCHARSET, inverso) OK, arvore/estatisticas OK,
modo de teste serial OK. A tela aparece deslocada ~2 colunas para a esquerda: e o CPLD modificado da RamWorks
do usuario, nao o programa.

## Testado no IIe enhanced em 2026-11-22 (pela serial)
Arvore, ajuda, Avail, Log (com barra de progresso), janela de arquivos normal/expandida, ^F, Tag/Untag,
Showall, Filespec, ^S, View texto/hex, collapse/expand; no /RAM: Makedir, Copy, Attributes, Rename (arquivo
e diretorio), Move, Delete (arquivo e diretorio); Print (sai pela SSC do slot 1); Execute (BASIC.SYSTEM).
iobuf_alloc/iobuf_free e a troca LC/ROM funcionam (opens e Execute OK).

## Tela de entrada e malloc
- splash(): moldura normal, APPLE/TREE em letras 3x5 (cada pixel = 3 celulas de '_' inverso: cortes
  horizontais), "P R O  G O L D", (c) Alexandre Souza - Tabajara Labs - Nov. 2026, versao; barra de progresso
  na linha 22 e "FREE - Gratuito - ..." na 23. Estatisticas aparecem ao fim do log; ~1,5 s ou tecla.
- malloc/free proprios em plat_a2.c devolvem o iobuf (o unico usuario e o opendir do cc65, so durante o log):
  o heap nao importa mais. Se outro codigo passar a usar malloc, rever isso.
- Visualizador abre binarios em hex (texto so para TXT $04 e SRC $B0).

## Pontos ainda NAO verificados em hardware
- driver Videx (bancos $C0B0+4n, RAM $CC00-$CDFF, bit 7 = inverso) - escrito de memoria
- (2026-11-29: Execute de BAS e comandos em arquivos marcados TESTADOS - ver 'Testes de 2026-11-29 tarde'.) (Quit testado: volta ao BASIC.)
- Modo de teste: teclas pela serial se perdem se chegarem com o AT ocupado (a SSC guarda 1 byte);
  o atpg_host espera 0,6 s entre teclas. No Git Bash use MSYS_NO_PATHCONV=1 ao mandar caminhos "/VOL/...".

## Proximo passo planejado
Mover a tabela de arquivos para memoria de expansao para suportar milhares de arquivos:
- IIe: bancos 1..n da RamWorks via $C073 (banco 0 tem /RAM e a pagina de texto aux).
  Leitura aux exige RAMRD com o codigo rodando no LC (segmento "LC") ou pagina 0/1;
  escrita pode usar RAMWRT de qualquer lugar. SEI durante o acesso.
- II+: perguntar o slot da Saturn 128K na inicializacao; bancos 1..7 em $D000-$FFFF
  (selecao $C084-$C087 / $C08C-$C08F + 16*slot); rotinas de acesso na RAM principal,
  restaurar banco 0 e `$C080` (LC banco 2 para o runtime cc65) depois; SEI.
- arquivos agrupados por diretorio (first/count/cap por no) + cache de registros
  em RAM principal; estatisticas incrementais.

## Etapa 1 da memoria de expansao: CONCLUIDA e testada no IIe em 2026-11-28
Resultado no IIe (RamWorks 4 MB): `XM: 63 banks (4,032K) bank0 OK | recs 1,311 err 0`.
- a2io.s: `xm_init()` (segmento LC) conta os bancos: escreve o numero do banco em aux $0800 dos bancos 127..0
  (descendo: um banco espelhado e sobrescrito pelo de numero menor), le subindo a partir do 1 e para no
  primeiro que nao devolve o proprio numero; salva e restaura o byte do banco 0. Supoe bancos contiguos.
  `xm_get()` (aux->main, nucleo no LC: com RAMRD ligado ate os opcodes de $0200-$BFFF vem do aux) e
  `xm_put()` (main->aux, na RAM principal: RAMWRT so desvia escritas). Parametros nas variaveis
  `xm_bank`, `xm_addr`, `xm_ptr`, `xm_len`, copiados para a pagina 0 antes de ligar RAMRD. SEI/PLP em volta;
  $C073 volta a 0 no fim. ALTZP fica desligado (pagina 0/pilha na RAM principal).
- Formato planejado: registros de 32 bytes (struct file = 30) em aux $0800-$BFFF dos bancos 1..n
  (1472 por banco; $0400-$07FF fica de fora porque com 80STORE o PAGE2 manda nessa faixa).
- Teste: so no build de teste `-DXM_TEST -DMAXFILES=120` (binario apagado em 2026-11-29; o codigo saiu do atpg.c), tecla oculta `!` na
  arvore. Nao cabe junto da tabela de 164 arquivos: a RAM principal tem ~580 bytes livres (BSS ate $B8FD,
  limite $BB00 = $BF00 - pilha $400). Isso acaba na etapa 2, quando files[] sair da RAM principal.
- Velocidade: o teste leva ~30 s (~11 ms por registro), quase tudo no C do teste (multiplicacoes de 16 bits do
  padrao); a copia em asm leva < 0,5 ms. Na etapa 2: cache em RAM principal, nada de chamada por campo.
- Licao (custou 4 testes): `#atpg run` perdia o 'J' porque a ponte mudava o timeout da porta logo depois do
  write() (Windows descarta o byte). Corrigido em tools/atpg_host.py run(): flush + 0,2 s. Sintoma: so os
  pontinhos da carga e nada mais; o Apple fica no loader (nao travado), o snap volta com 0 bytes.
- O SM.BAS do usuario (slot 7, volume ProDOS): `IN#1`, `PR#1`, `BLOAD ATLOADER` (build/atloader_v1.po,
  BIN A$0300), `CALL -151`. Com o loader ja na memoria basta `#atpg upload ...`, `#atpg run`, `#atpg keys ...`
  (sem `boot`). Depois que o AT sai ou trava e preciso dar reset e rodar o SM.BAS de novo.
- cc65 da VM do Claude = snapshot do Windows + 1 commit (2fa92f9, write.s); binarios funcionam no IIe.
  Compilar numa pasta de rascunho (o cl65 deixa temporarios ao lado da saida).

## Etapa 2: tabela de arquivos na RamWorks - FEITA e testada no IIe em 2026-11-28/29
Resultado: /TOTAL.REPLAY (Total Replay v6.1, 33 dirs, 2640 arquivos, 32.256.445 bytes) lido inteiro no IIe em < 40 s;
entrar no X (1878 arquivos) < 17 s. Limite: 1024 arquivos por banco (63 bancos = 64.512); sem RamWorks: 16.
- Registros de 32 bytes em aux $0800-$87FF dos bancos 1..n (indice i: banco 1+(i>>10), endereco $0800+((i&1023)<<5)).
  Cache de 16 registros (mapeamento direto, slot = i & 15, bit de sujo por slot) em F(i) / FW(i) (FW marca sujo).
  Ponteiro de F()/FW() so vale ate o proximo F() que caia no mesmo slot: copiar o que precisar antes.
- Arquivos de cada diretorio contiguos: dfirst[] ($1490) / dcount[] (BSS) como lidos no log; os criados depois
  (copy/move) vao para o fim (>= nlogged); apagados so recebem FF_DEL (nada se move). Iterador it_start(d)/it_next()
  (d = NONE: volume inteiro). FF_SEL saiu: comandos percorrem a lista visivel (is_target/count_targets).
- Estatisticas: do volume em calc_stats() so quando sdirty (log, filespec, tag em grupo, copy/delete);
  do diretorio atual dentro de build_vlist(); T/U num arquivo ajustam os contadores (tag_one).
  Movimento do cursor na arvore so marca vdirty.
- Lista visivel vl[VMAX=512] = {chave u32, indice}; chave de 6 caracteres em base 38 ('.'=1, 0-9=2..11, A-Z=12..37,
  mesma ordem do strcmp), ou tipo/data/tamanho; empate -> compara os registros. Ordenacao: Shell sort proprio
  (vsort). O qsort do cc65 usa o primeiro elemento como pivo: num diretorio ja em ordem (o X do Total Replay vem
  do disco em ordem alfabetica) da n^2/2 = 131.327 comparacoes para 512 itens = minutos no Apple ("travamento").
  Painel mostra "Shown: first 512" quando o diretorio tem mais.
- BUG do ProDOS (achado com build -DLOGDUMP, que manda cada entrada lida pela SSC): ler um diretorio como ARQUIVO
  (cc65 opendir/readdir -> MLI READ) da a volta depois de 128 blocos / 64 KB: o X (147 blocos) relia os blocos 0..18
  (BAD.DIR e BAT.DIR duplicados, arquivos A-B em dobro) e nunca lia os blocos 128..146 (arquivos de T a Z sumiam).
  Correcao: plat_a2.c le os diretorios bloco a bloco (MLI READ_BLOCK $80 em iobuf, seguindo o ponteiro de proximo
  bloco; unidade pelo ON_LINE $C5; bloco-chave dos subdiretorios em dkey[], vindo da entrada do pai; raiz = bloco 2).
  fs_opendir(path, key). opendir/readdir do cc65 nao sao mais usados. Testado no PC com mli() falsa lendo a imagem.
- Harness Linux: simula a RamWorks (ATPG_XM=n bancos, padrao 8; 0 = sem). ~/vol/TOTAL.REPLAY na VM do Claude =
  estrutura extraida da imagem do GitHub (a2-4am/4cade v6.1).
- RAM principal: depois da etapa 3 o BSS vai ate $B3B3 (limite $BB00): ~1,8 KB livres. LC: $D400-$DFA5 (90 bytes livres).
- O build de teste da etapa 1 (tecla '!') saiu do atpg.c (o formato mudou para 1024 registros/banco).

### Memoria de expansao: decisao de 2026-11-28
O programa detecta sozinho a memoria disponivel e usa toda ela. Minimo padrao considerado: Apple IIe com 256K
(RamWorks/aux) e Apple II+ com 128K (Saturn). A RamWorks do usuario tem 4 MB (64 bancos de 64K), entao o
xm_init tem de contar ate 64 bancos (ou mais, ate 128/255 em placas maiores) sem supor tamanho.

### Plano para a proxima sessao (combinado com o usuario: depois de 27/11/2026)
(Etapa 1 feita em 2026-11-28; ver acima.) Escopo 1: so IIe + RamWorks (o II+/Saturn nao da para testar agora). Trabalhar em etapas que deixam o AT
funcionando ao fim de cada uma, porque a cota de uso do usuario e curta.
1. Rotinas em a2io.s (asm, SEI/CLI em volta):
   - `xm_init()`: detecta quantos bancos a RamWorks tem (escreve/le assinatura em cada banco via $C073,
     com cuidado para nao destruir o banco 0 = /RAM + texto aux) -> numero de bancos utilizaveis.
   - `xm_get(u16 idx, struct file *dst)` / `xm_put(u16 idx, const struct file *src)`: registro de 30 bytes.
     Copiar via buffer em pagina 0/1 ou codigo no segmento LC, porque ligar RAMRD troca toda a leitura
     de $0200-$BFFF para aux (o codigo em RAM principal some). RAMWRT basta para escrever.
   - Teste isolado pela serial antes de mexer no atpg.c (ex.: tecla de debug que grava/le 1000 registros).
2. atpg.c: trocar `files[i].campo` por acesso via cache (ex.: `struct file *F(u16 i)` com 1-2 registros
   em cache, marcados sujos e gravados de volta). Pontos de uso: grep `files[`. MAXFILES passa a vir de
   xm_init (64 KB por banco / 30 bytes ~ 2180 arquivos por banco). Sem RamWorks: manter a tabela atual
   na RAM principal (164).
3. vlist (u16 por arquivo visivel, hoje em $1490, 184 entradas) e order tambem limitam: levar vlist para
   um banco aux ou recalcular sob demanda.
4. Testar no IIe com um volume grande (/TOTAL.REPLAY ou /SAN32 do CFFA) pela serial: log, showall,
   sort, tag, copy.
Pendencias menores: tela de entrada fica ~1,5 s (usuario nao conseguiu ver o logotipo 5x5): esperar tecla
ou ~4 s; testar Execute de .BAS e comandos em arquivos marcados.

Uso de cota: esta conversa (2026-11-22) passou de 450 mil tokens de contexto; comecar a proxima numa
sessao NOVA a partir deste HANDOFF sai bem mais barato.

## Compilar
cc65 snapshot "V2.19 - Git eebf54a" instalado em C:/Users/Alexandre/cc65 (bin/cl65). Nesse snapshot a data/hora
do dirent ficam em d_mtime.date / d_mtime.time (plat_a2.c ja ajustado). No Git Bash:
`PATH=/c/Users/Alexandre/cc65/bin:$PATH cl65 -t apple2 -C src/atpg.cfg -Os -Cl -Wl -D,__STACKSIZE__=0x300 -m build/atpg.map -o build/ATPG.SYSTEM src/atpg.c src/plat_a2.c src/a2io.s`
e (imagem BOOTAVEL, pedido do usuario em 2026-11-29: e ela que vai para o GitHub)
`python tools/mkpo.py -b tools/prodos/BOOTBLOCK build/appletree.po APPLETREE tools/prodos/PRODOS:FF:0000 build/ATPG.SYSTEM:FF:2000 tools/prodos/BASIC.SYSTEM:FF:2000`
(ou `make`). tools/prodos = bootblock, PRODOS 2.4.3 e BASIC.SYSTEM 1.7 tirados de Documents/Claude/Apple II/ProDOS_InstBoot/
ProDOS_2_4_3.po. A ordem importa: o ProDOS roda o primeiro *.SYSTEM da raiz -> ATPG.SYSTEM antes do BASIC.SYSTEM.
Boot da imagem TESTADO no IIe em 2026-11-29 (build do log rapido): abre direto no AppleTree, "100%" segundo o usuario.
Harness no Windows (mingw): gcc com um -include que defina `mkdir(a,b)` como `_mkdir(a)`; `ATPG_MT=1` simula MouseText.

## MouseText (2026-11-22, verificado no IIe enhanced)
scr_init le $FBC0 com a ROM ligada ($E0 = IIe enhanced/IIgs, $00 = IIc) e liga scr_mtext. As molduras usam os
glifos G_* de plat.h: topo '_', base $4C, lado esquerdo $5A, lado direito/divisoria $5F, divisorias $53, cantos em
branco (MouseText nao tem cantos nem tes). Sem MouseText (IIe antigo, Videx) saem - | +.
Conectores da arvore com MouseText (escolha do usuario): vertical $5A, galho = $5A + $53, ultimo galho = $54 + $53.
O $54 tem a vertical na borda ESQUERDA e o traco EMBAIXO, por isso o `└` nao emenda perfeito; a variante toda
em $54/$5F com traco '_' foi testada no IIe e o usuario achou feia.

## Etapa 3: lista visivel na RamWorks - FEITA e testada no IIe em 2026-11-29
Objetivo: mostrar todos os arquivos do X (1878) e liberar RAM principal. vl[512] (3 KB) saiu da RAM principal.
- Entrada de 6 bytes: chave u32 + indice do arquivo u16 (struct ve em atpg.c; vget(j)/vput(j) via xm_get/xm_put de 6 bytes).
- Onde fica: com 4+ bancos, o ULTIMO banco so tem a lista: $0800-$BBFF, 7680 entradas (os arquivos usam os bancos
  1..n-1: 63.488 arquivos com 4 MB). Com 1-3 bancos: banco 1 acima dos registros, $8800-$BBFB, 2218 entradas.
  Sem RamWorks: 16 entradas na RAM principal (vl_bank = 0). Passou de vmax: "Shown: first N".
- Ordenacao: Shell sort por chave em asm 6502 (src/vlsort.inc, 604 bytes) que RODA DENTRO do banco: vl_init copia o
  codigo para $BC00 do banco; variaveis em $BF00 do banco; ponteiros ptr1..ptr3 do cc65 (pagina 0 principal).
  vl_sort/vl_dup (a2io.s): SEI, $C073 = banco, RAMWRT on, parametros -> $BF00, salto para o LC (vl_lcsort), RAMRD on,
  JSR $BC00 (+3 = vl_dup). Antes de ordenar, uma passada confere se ja esta em ordem (diretorio do disco em ordem).
- Empates: cada grupo de chaves iguais e reordenado (de novo em asm) pelos proximos 6 caracteres do nome
  (nome: 6-11 e 12-15; tipo/data/tamanho: 0-5, 6-11, 12-15) - vsort_range() recursivo. Nenhuma comparacao de registro.
  (Versao intermediaria com insercao + strcmp nos empates: o sort por tamanho do X levou ~24 s no IIe - descartada.)
- sim65 (cc65): o vlsort.inc foi testado num programa sim6502 (tamanhos 0..3500; aleatorio, empates, ordenado,
  invertido): 1878 entradas = 0,23 s ja em ordem; 5,6 s aleatorio (medido em ciclos, 1 MHz).
- Harness: ATPG_VCHK=1 confere a ordem da lista contra strcmp/campos a cada build_vlist (stderr). Volume de teste
  sintetico ~/vol/BIG (X com 1878 nomes aleatorios com prefixos comuns, Y com 900) - gerado por script na VM.
- No IIe (2026-11-29, 1a versao): /TOTAL.REPLAY/X mostra os 1878 arquivos (ate ZZZZ), sem "Shown: first".
- No IIe (2026-11-29, versao final, S=0636): carga OK; X completo; ^S S (tamanho) no X: ~19 s no total, mas quase tudo e
  montar a lista (build_vlist), nao a ordenacao: entrar no X em ordem de nome tambem leva ~18 s. A versao com
  insercao+strcmp levava ~24 s no mesmo teste (o desempate custava ~6 s; agora ~1 s).
- GARGALO ATUAL: build_vlist ~9,6 ms por arquivo (~10.000 ciclos): F() (xm_get de 30 bytes + C), mkkey/nkey (4
  multiplicacoes por 38 em b3, laco em C), vput (xm_put de 6) e estatisticas em u32. Ideia: rotina asm que percorre
  os registros direto nos bancos e grava as entradas (caso comum *.* sem filtro), com C so para filespec; ou ao menos
  trocar *38 por somas de deslocamentos e tabela de codigos. Teclas mandadas durante esses ~18 s se perdem.
- Build -DTIMING (tmark: '@'+letra via prn_char no SSC) NAO funciona no modo de teste: as marcas saem na TELA do Apple
  e baguncam o roteiro (o log caiu no volume errado). Binario em build/arquivo/ATPG_T.SYSTEM so para registro.
- 2026-11-29: build_vlist com *.* em asm (src/vlbuild.inc: vl_build) e, nos empates, fim do grupo (vs_end, no banco) e
  nova chave (vl_rekey) tambem em asm; buffer de entradas = iobuf (BSS cheio: ate $BA5A, 166 bytes livres).
  Testados no sim65 (98 casos) e no harness. Com so vl_build, entrar no X ainda levava ~16 s.
  IIe (S do upload OK, 2026-11-29 00:50): entrar no X ~11 s (era ~18 s); ^S S no X ~12 s (era ~19 s / 24 s); resultados certos.
  Para achar o resto dos ~11 s: medir no proprio Apple contando quadros de video pelo VBL ($C019, 60 Hz no IIe) em cada
  etapa (montagem, ordenacao, empates, desenho) e mostrar na linha de status - nada pela serial. Suspeitas: custo fixo em
  C por grupo de empate (chamadas vl_dup/vl_end/vsort_range recursivas), e a lista e refeita do zero toda vez que se
  entra no diretorio (cache da lista por diretorio/ordem evitaria refazer).
  MEDIDO (build -DPROFILE, tecla oculta '!' na janela de arquivos: 1 = sem desempate, 2 = sem ordenacao, 3 = tudo;
  cronometro = snap repetido): entrar no X 11,4 s = montagem+desenho 3,3 s + ordenacao 0,4 s + DESEMPATE 7,5 s.
  -> desempate todo em asm (vl_ties em vlbuild.inc: laco + recursao de ate 3 niveis na pilha do 6502, chamando
  vl_dup/vl_end/vl_sort/vl_rekey) e b3 por tabelas (c0*1444 + c1*38 + c2, 152 bytes) no lugar de 4 multiplicacoes.
  sim65: 114 casos OK (inclusive nomes com 10 caracteres iguais). Licao: vl_rekey consome vr_s/vr_n.
  IIe depois disso (S=6210, 2026-11-29 01:08): entrar no X ~6-7 s (era 11,4); sem desempate ~2,4 s; sem ordenacao
  ~2,2 s. Montagem+desenho caiu de 3,3 para ~2,2 s (tabelas). O desempate ainda custa ~4 s: cada entrada empatada
  busca o registro de novo (16 bytes) para a chave seguinte, e cada grupo chama 4 rotinas.
  Ideias para depois: (a) chave de 8 bytes (12 letras) ja na montagem -> quase nenhum empate (entrada 10 bytes:
  vmax 4608 com 4+ bancos, mas so 1330 no caso 1-3 bancos: precisaria de 2 bancos); (b) guardar a lista pronta de cada
  diretorio/ordem (voltar ao X ficaria instantaneo); (c) acelerar o log (~40 s).
- Status 'telas': com o AT ocupado o snap volta com 0 bytes; repetir o snap ate vir a tela serve de cronometro.

## Loader v2, volta por software e Ctrl-Reset (2026-11-29 tarde) - TESTADO no IIe
- tools/mkloader.py gera loader_v2.bin (padrao; `-1` gera o v1 = loader.bin, igual byte a byte). 197 bytes $0300-$03C4.
  $0300 JMP start (300G como no v1) | $0303 "ATL" | $0306 PAGE | $0307 NBLK | $0308 JMP cmdent (entrada NOVA).
  cmdent programa o 6551 (controle $C09B=$1F, comando $C09A=$4B: lidos do IIe do usuario = 19200 8N1, DTR, sem IRQ;
  o reset de hardware zera o ACIA) e espera comando: $1C -> 'K' (ping); 'U' PAGE NBLK -> carrega; 'J' -> roda.
  Fim da carga no v2: 'S' + soma alta + soma baixa (bytes crus; o v1 manda o texto S=xxxx). Progresso: o caractere em
  $07F7 muda a cada bloco (os pontinhos sairam para caber em $0300-$03CF).
- AT: no modo de teste o byte $1C (^\) faz `bit $C082` (ROM; o crt0 do proximo programa chama a ROM do Monitor - sem
  isso o AT recarregado travava na partida) e `jmp $0308`. Construtor tm_reset (segmento ONCE, nao custa RAM): se o
  loader v2 esta residente (AT em $0303, JMP em $0308) aponta o vetor de reset para $0308 - o crt0 do cc65 aponta para
  _exit (ProDOS QUIT -> Bitsy Bye). Fora do modo de teste nada muda.
- atpg_host.py: upload() primeiro faz loader_ping() ($1C ate 6 vezes; um AT rodando salta no 1o e o loader responde 'K'
  no seguinte) -> 'U' + flush + 0,2 s (sem a pausa o Windows perdia os bytes ao mudar o timeout); sem resposta -> caminho
  antigo pelo Monitor (306:PP NN, 300G). got_sum() entende v1 e v2. `atpg_host COM9 monitor` = so o ping.
- Disco do usuario (/SAN32, prefixo do SM): ATLOADER = v2 (original renomeado ATLOADER.V1); SM ganhou a linha
  `26 POKE 1010,8: POKE 1011,3: CALL -1169` (original = SM.V1). Copia do loader: build/atloader_v2.po (BIN A$0300).
- Testado (13:17-13:25): upload pelo Monitor OK; upload com o AT rodando (sem Monitor) OK e o AT novo sobe; Ctrl-Reset com
  o AT rodando cai no loader (tela fica com o AT em 40 colunas: o reset desliga o 80COL) e o upload seguinte entra direto.
- => Fluxo novo: o SM so precisa rodar uma vez por boot. Depois: `#atpg upload` funciona com o AT rodando; se o AT
  travar, o usuario so aperta Ctrl-Reset (nada de SM). Ctrl-OA-Reset continua sendo reboot.
- Ideia (nivel 3, nao feito, depende do usuario): DTR/RTS do cabo -> opto/transistor -> /RESET do barramento (pino 31,
  coletor aberto) para a ponte resetar o Apple sozinha.
- Obs.: depois do ^\ o AT abriu no /PATCH, nao no /ROM (prefixo do ProDOS diferente); investigar se importar.
- Descoberto: o /SAN32 tem NS.CLOCK.SYSTEM (No-Slot-Clock): a data/hora do topo APARECE, mas o relogio esta ~10h48 atrasado
  (02:36 no AT as 13:25). Item "data e hora" da lista: acertar o relogio (nao e bug do AT).

## Para comecar a proxima sessao (2026-11-29)
- Pedir acesso a Documents/Claude/Apple II/appletree e a Documents/Claude/pontes.
- cc65 na VM do Claude (some a cada sessao): `git clone --depth 1 https://github.com/cc65/cc65.git` em $HOME,
  `make -j2 bin` e `make -j2 lib TARGETS=apple2` (~5 min no total, dividir em chamadas < 180 s). Compilar numa pasta
  de rascunho e copiar ATPG.SYSTEM/atpg.map para build/ (o cl65 deixa temporarios ao lado da saida).
- Teste: usuario abre ponte_serial_appletree_v1.bat e roda o SM.BAS (IN#1, PR#1, BLOAD ATLOADER, CALL -151) ate o `*`;
  envio/*.txt com `#raw`, `#atpg upload build\ATPG.SYSTEM`, `#atpg run`, `#pause 8`, `#atpg keys ...`, `#atpg snap`.
  Teclas que chegam com o AT ocupado se perdem (SSC guarda 1 byte): uma tecla por vez com {WAIT} nos passos lentos.
- O volume de boot pode mudar (ex.: /PATCH): conferir a lista do L antes de escolher volume por numero de setas.
- Proximo passo combinado (2026-11-29 tarde): passo 1 = montagem interrompivel (FEITO, ver 'Etapa 4'); passo 2 = guardar a
  lista pronta de cada diretorio/ordem nos bancos livres.
- (desde a tarde de 2026-11-29, loader v2) `#atpg upload` PODE ser mandado com o AT rodando (ver secao do loader v2).
  AT travado: pedir so Ctrl-Reset. SM so depois de boot/Bitsy Bye. NUNCA `#atpg run` sem upload antes.

## Lista de coisas a fazer (pedidos do usuario)
- [ ] Data e hora no topo, a direita (2026-11-29: aparece! ha No-Slot-Clock; o relogio esta ~10h48 atrasado). O codigo ja existe (draw_hdr, colunas 63-79, MLI GET_TIME $82 e $BF90-$BF93),
      mas so aparece se o ProDOS tiver relogio (data != 0); no IIe do usuario a linha fica vazia. Ver qual relogio ele
      tem (No-Slot-Clock / placa de relogio / nenhum) e, sem relogio, decidir o que mostrar.
- [x] (2026-11-29 tarde) Log ~38 s -> ~10 s no /TOTAL.REPLAY (etapa 6).
- [x] Log: contador e barra agora mudam a cada 16 entradas tambem dentro do diretorio (log_progress(0, ...) no laco
      do fs_readdir; 2026-11-29). Log do /TOTAL.REPLAY ~40 s no IIe (2640 arquivos). Otimizar a leitura fica para depois.
- [x] Medido (build -DPROFILE): X = montagem+desenho 2,2 s + ordenacao 0,4 s + desempate ~4 s (ver etapa 3).
- [x] Passar pelo X na arvore nao trava mais (etapa 4, passo 1).
- [x] Passo 2: cache das listas prontas (etapa 5) - voltar ao X e trocar nome<->tamanho e instantaneo.
- [ ] Depois: chave de 12 caracteres ou desempate mais barato (primeira entrada no X ainda ~6 s).
- [x] RAM principal liberada (etapa 5: ajuda no banco 1, sort pequeno). LC continua com 3 bytes livres.
- [ ] ATPG.INDEX persistente na raiz de volumes > 5 MB (sugestao do usuario) - so depois de otimizar o log; precisa
      validar (bloco-chave + file_count de cada diretorio + blocos usados) e opcao de forcar releitura.
- [x] Lista visivel limitada a 512: agora 7680 (4+ bancos) / 2218 (1-3 bancos) na RamWorks (etapa 3).
- [x] Diretorios duplicados no /TOTAL.REPLAY: bug do ProDOS em diretorios > 128 blocos; corrigido (READ_BLOCK).
- [ ] Limite de 144 diretorios (dirs em $0800).

## Etapa 4: montagem da lista interrompivel na arvore (passo 1) - 2026-11-29 tarde
Problema: no modo arvore o painel de estatisticas e a janelinha de arquivos mostram o diretorio SOB O CURSOR, entao so
PASSAR pelo X com a seta montava a lista inteira (~6-7 s) e as teclas se perdiam.
- vlbuild.inc: `vb_chk` (segmento LC) - se `vb_poll` e ha tecla esperando (KBD bit 7; no modo de teste, byte na SSC) marca
  `vb_abort` e devolve C=1. Chamada a cada registro no vl_build e a cada grupo no vl_ties (vt_level); vl_ties guarda o S
  do 6502 na entrada (vt_sp) e o vt_abt restaura a pilha (sai de ate 3 niveis de recursao) e o vl_kb.
- Modo de teste: o byte da SSC precisa ser LIDO para ser visto. vb_chk le: se for ^^ ($1E, pedido de captura) responde
  na hora (dump) e continua montando; outra tecla vai para `key_pend` (bit 7 ligado) e aborta. key_get atende key_pend
  primeiro (entra no despacho serial: $1D = prefixo Open-Apple continua funcionando); key_avail (movido para o LC) tambem
  olha key_pend. 1a versao sem isso: cada snap abortava a montagem e o X ficava "No files!".
- atpg.c: so o laco principal liga vb_poll, e so no modo arvore (vb_poll = !mode). Lista abortada: nv = 0, vdirty fica
  ligado, draw_files/draw_stats nao remontam (vdirty && !vb_abort); a volta seguinte do laco remonta (vb_abort forca
  R_FILES|R_STATS). Tecla que nao e de navegacao (navkeys[]: setas, PgUp/PgDn, Home/End) com a lista abortada -> monta a
  lista inteira (sem poll) ANTES do comando, para nenhum comando ver lista pela metade. O laco em C (filespec diferente
  de *.*) consulta key_avail a cada 16 arquivos.
- IIe (S=32BE, 12:46): 5 setas seguidas a partir da raiz do /TOTAL.REPLAY passam pelo X e param no BAD.DIR, lista do
  BAD.DIR certa, snap responde de primeira. (Versao com a correcao do ^^: ver abaixo.)
- MEMORIA ESGOTADA: RAM principal BSS ate $BBF3 (limite $BC00: 13 bytes); LC ate $DFFC (limite $DFFF: 3 bytes).
  Antes de qualquer recurso novo, abrir espaco (ex.: mover codigo pouco usado para o LC/banco, encolher helptxt, ou
  carregar partes sob demanda).
- Binarios anteriores em build/arquivo (ATPG_S9462_20261129.SYSTEM = versao das 01:20; ATPG_P.SYSTEM = build -DPROFILE).
- 2a versao (S=6036, 12:52): correcao do ^^ OK - passar pelo X OK; parar no X monta a lista completa (13.819.685 bytes,
  ordem certa). ATENCAO cronometro: agora o snap e atendido NO MEIO da montagem e cada tela leva ~1,1 s para sair a 19200,
  entao snaps seguidos atrasam a montagem (6 snaps = +6,6 s). Para cronometrar: um snap so, depois de #pause.
- Volta ao loader por software (2026-11-29): no modo de teste o byte $1C (^\) faz o key_get saltar para $0300 (o loader
  esta residente: o test_mode so liga se a assinatura ATL estiver em $0303). Na ponte: `#ctrl \`. Depois disso mandar
  `#atpg upload` (NUNCA `#atpg run` sozinho: o AT nao reinicia da memoria - o segmento ONCE (inicializacao) fica sobre o
  BSS e e destruido ao rodar; o 1o teste fez ^\ + run e travou o Apple). Teste certo (^\ + upload) ainda pendente.

## Etapa 5: memoria liberada + cache de listas (passo 2) - 2026-11-29 tarde, TESTADO no IIe
### Memoria
- Ajuda fora da RAM principal: helptxt (linhas terminadas em NUL, 22 linhas = HELP_N) vai no segmento HELP
  (src/atpg.cfg = apple2-system.cfg + `HELP: load = MAIN, type = ro, define = yes` DEPOIS do LC). No arquivo ela fica
  apos a imagem do LC, sobre o que vira BSS/pilha. Construtor help_stash (a2io.s, ONCE): copia o LC ele mesmo (igual ao
  crt0, via bltu2 da ROM; o crt0 copia de novo depois), chama xm_init e, havendo RamWorks, copia a ajuda para o banco 1
  em $8800 (HELP_AUX) com laco proprio em pagina zero + RAMWRT. NAO usar xm_put ali: as variaveis dele estao no BSS, que
  nesse momento cobre o ONCE e a imagem do LC (1a versao fez isso e o AT travou na partida, corrompendo a memoria ate
  precisar de reboot). help() le as linhas do banco 1 com xm_get de 81 bytes; sem RamWorks mostra 1 linha.
  Com 1-3 bancos a lista visivel foi para $8E00 (vmax 1962; era $8800/2218).
- vsort_range/vsort_keys/vdup (sort em C, ~900 bytes) so no harness; no Apple sem RamWorks (<= 16 entradas) vsort_small
  (insercao comparando mkkey + stricmp). Testado no harness com uma copia ajustada (5 ordens, 0 erros).
- LIMITE NOVO: o fim do ARQUIVO (codigo + ONCE + imagem do LC + HELP) tem de ficar abaixo de $BF00 (MAIN). Hoje HELP vai
  ate $BD47: ~440 bytes livres. BSS ate $B8DA (limite $BC00: ~800 livres). Conferir os dois no atpg.map.
  Se apertar: comprimir os espacos da ajuda (~290 bytes: byte >= $80 = n espacos).
### Cache de listas (VC_N = 8 slots)
- Com 5+ bancos os vc_n = min(8, nb - 3) bancos do topo guardam listas prontas (slot s = banco xm_nb - s, cada um com
  sua copia do codigo de ordenacao em $BC00, feita por vl_init no inicio). Arquivos: bancos 1..nb-vc_n (4 MB: 55 bancos
  = 56.320 arquivos). 4 bancos: 1 slot (= sem cache). 1-3 bancos: sem cache (vc_n = 0).
- vc[s] = {d (diretorio, NONE = showall, VC_FREE = livre), sk (ordem), age (LRU, u8)}; vc_vs[s] = copia de `vs`
  (struct com nv, vtot, cn, cb: macros nv/vtot/st_cn/st_cb) - salvar/restaurar = memcpy.
- build_vlist: achou (d, sortkey) -> vl_bank = banco do slot, restaura vs, pronto. Senao escolhe slot livre ou o mais
  antigo, marca livre, monta nele; so no fim (sem abort) grava d/sk. Montagem abortada na arvore deixa o slot livre.
- vc_clear() em: log_volume, do_copy (copy/move), do_delete, do_rename_file, do_filespec, do_deldir.
  (Tag/untag nao mudam a ordem: a tela le os flags ao vivo. Makedir/rendir nao mexem nas listas de arquivos.)
- Harness: volume sintetico ~/vol/TST (AAA 271, AAA/SUB 38, BBB 57, CCC 5, raiz 8; gerado por script na VM - some a
  cada sessao). Roteiro com navegacao, ^S S/N, delete e showall: telas IDENTICAS com ATPG_XM=8 (5 slots) e ATPG_XM=4
  (sem cache); 12 montagens contra 19; ATPG_VCHK sem erro.
- IIe (S=9C90, 13:41-13:44): X montado 1 vez (~6 s); BAD.DIR -> X: lista completa 1 s depois (antes ~6 s); RET na janela
  na hora; ^S S monta (~6 s); ^S N e ^S S de novo: instantaneos. Ajuda (?) lida do banco 1 OK.
- Ideia futura: lembrar o cursor (fcur/ftop) por slot.

## Testes de 2026-11-29 tarde (lista de pendencias)
- Commit f94583e (etapas 4/5 + loader v2) antes dos testes.
- Comandos em arquivos marcados (IIe): no /PATCH, T T T (3 marcados, 896 bytes) -> ^A C -> "Copy to:" (vem com o diretorio
  atual; apagar com LEFT) /RAM -> copiados, marcas limpas; no /RAM ^T (todos) -> ^A D -> Y -> N -> 0 arquivos. OK.
  Obs.: a lista do Log tem DOIS /PATCH (o 1o e o 2o itens); /SAN32 = 4 setas, /RAM = 5, /TOTAL.REPLAY = 7.
- Execute de BAS: NAO funcionava ("Incompatible format", $4A): o exec() do cc65 so lanca SYS ($FF) e BIN ($06).
  Corrigido: do_exec procura BASIC.SYSTEM no diretorio do programa, depois na raiz do volume, e lanca
  sys_exec("/VOL/BASIC.SYSTEM", "/VOL/.../PROG") - o cc65 passa o 2o argumento pelo protocolo de partida do ProDOS
  ($2006). Sem BASIC.SYSTEM: erro $46 com o caminho procurado. sys_exec(path, arg) (plat.h).
- O exec() do cc65 copia seu stub para logo abaixo de $03D0 ANTES de checar o tipo: por cima do loader serial ($0300-$03C4).
  Se o exec falhar o AT continua com o loader estragado e o ^\ seguinte trava. sys_exec guarda $0300-$03CF no iobuf e
  restaura depois. (Custou um reboot.)
- IIe (S=C23C): Execute /SAN32/SM -> BASIC.SYSTEM roda o SM -> '*' do Monitor pela serial 0,7 s depois do Y. OK.
- Fim do arquivo agora em $BE17 (HELP): ~230 bytes livres ate $BF00.
- Licao de roteiro: depois de um comando que pode falhar, capturar a tela ANTES de mandar outras teclas (uma mensagem de
  erro foi apagada pelo PRINT 1 de sondagem, que entrou no AT como teclas).

## Etapa 6: log rapido (2026-11-29 tarde) - TESTADO no IIe: /TOTAL.REPLAY ~38 s -> ~10 s
- Perfil (builds -DLOGPROF=1..4, binarios em build/arquivo/ATPG_L?.SYSTEM; codigo LOGPROF ja removido; cronometro =
  snap pendente na SSC, atendido quando o AT fica livre: hora da tela - 1,1 s): log 30,6 s = add_file 13,4 + fs_readdir
  4,9 + barra de progresso 5,7 + leitura dos blocos/percurso ~6,6; depois do log, calc_stats ~7 s.
- src/lgscan.inc (lg_scan, asm): percorre as entradas do bloco no iobuf a partir de dent; ARQUIVO -> registro de 30 bytes
  (nome zerado ate 16, demais campos pela tabela lg_map) gravado direto no banco com xm_put; nfiles++, lg_done += blocos,
  lg_bytes += tamanho; DIRETORIO -> devolve 1 (o C faz add_dir); fim do bloco -> 0. Tabela cheia: overflow |= 2.
  nfiles, maxfiles, overflow (atpg.c) e dent, depb, delen (plat_a2.c) deixaram de ser static (o asm usa).
- fs_readdir: com lg_fast (so com RamWorks) devolve so diretorios; devolve 2 a cada bloco novo (nos dois modos): a barra
  anda a cada 4 blocos. Estatisticas do volume saem do log (lg_bytes) quando lg_fast e filespec *.* (allspec()):
  sem calc_stats. Sem RamWorks: caminho C antigo + calc_stats.
- Memoria: ajuda comprimida (byte $80+n = n espacos; help() expande em tmp, le do banco para iobuf); vsort_small compara
  so a chave (sem stricmp/copia do registro: -438 bytes). Fim do arquivo em $BDB8 (~330 livres), BSS ate $BA71.
- Medido no IIe (S=3477): RET -> tela pronta ~10 s; totais 2.640 / 32.256.445; X igual ao de antes.
- Proximos ganhos possiveis: leitura dos blocos (~6 s: READ_BLOCK do ProDOS/CFFA) e add_dir/dir_path por diretorio.
