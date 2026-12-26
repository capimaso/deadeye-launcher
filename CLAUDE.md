# DeadEye Launcher — contexto para o Claude Code

Launcher de Windows para Red Dead Redemption 2: gerencia mods do modo história, guarda e restaura
tudo para jogar o Online e cria sessões privadas do Red Dead Online. Antes se chamava "Mods do RDR2".
O dono é o Tiago (pt-BR). Responda sempre em português do Brasil.

## Regras do dono (não quebrar)
- Nunca mexer na instalação real do jogo para testar. Testes usam jogo falso, pacotes inofensivos e app data isolado.
- Nunca publicar nada (Nexus, GitHub release, push) sem ele pedir.
- Nada que leia a memória do jogo, intercepte a rede do jogo ou contorne proteção: dá ban e não é o objetivo do projeto.
- Não colocar mods de terceiros (zips, .asi) dentro do repositório. Fontes só com licença livre (OFL, MIT ou Apache 2.0).
- Downloads de mods para ele: guardar também em `D:\#Jogos\Mods RDR2`.
- Os textos da interface ficam em PT-BR no código e passam por `T()` (tradução em `src/lang.txt`). Texto novo ou mudado:
  traduzir para en, es, fr e de na mesma mudança e rodar `python tests/check_lang.py`.
- README, CHANGELOG e notas de release em inglês; o README deixa explícito que o projeto é feito com IA.
- Toda versão nova vira uma release no GitHub com o exe e uma descrição detalhada (ver "Lançar uma versão").

## Estrutura
- `src/main.cpp` — janela Win32 + GDI pura (sem navegador, 0% de CPU parada): dados, comandos, modais genéricos (`openModal`), teclado e mouse. Uma fonte só, embutida:
  Special Elite (`FACE`; o arquivo em `fonts/` sai de `tools/make_font.py`, que sobe a altura para o til não ser cortado).
  O array `CURATED` é o catálogo pessoal do Tiago (só aparece se o `INSTALAR.bat` e a pasta `arquivos`
  estiverem ao lado do exe); sem eles, o app mostra só mods baixados.
- `src/anima.inc` — animações. `fade(chave, alvo)` devolve o valor de agora e parte de onde estava quando o alvo muda; `glide` é o mesmo para posição. Cada coisa precisa de uma chave só dela (`kid`): duas com a mesma chave no mesmo quadro
  brigam e o app nunca para de desenhar. `Shift` desloca, `Group` dá opacidade a um grupo, `cross` troca o conteúdo de uma área. O laço do `main.cpp` desenha no ritmo do monitor (`DwmFlush`) só enquanto `smoothNow()`; parado, 0% de CPU.
  AJUSTES > Animações grava `animacoes.txt` (`nao`); não segue o ajuste do Windows, que no PC do Tiago está desligado. No `--shot` tudo sai já no lugar final (`gStill`).
- `src/arte.inc` — peças do desenho: imagens embutidas (`art`, `drawArt`), ícones, botões (`drawBtn`, `drawSwitch`, `drawLink`). Quem desenha um botão registra em `gBtns`, e o mouse procura ali (`btnUnder`).
- `src/telas.inc` — o visual (proposta A, "Dois caminhos", escolhida pelo Tiago): barra de cima, Início (HISTÓRIA ou ONLINE), Mods, Amigos, Ajustes, painel da sessão (`TAB_SESSAO`, em cima do Início)
  e barra do JOGAR (`barSay` diz o que vai acontecer). `layout()` põe cada item no lugar, `rowCtl` decide o botão da linha, `doCmd` executa o clique. Cada tela tem um título só.
- `src/teste.inc` — passos do `--conta`.
- `art/` — fotos do Início (Modo Foto do próprio Tiago; não são MIT) e texturas desenhadas por `tools/make_art.py` (Pillow + numpy).
- `src/manager.inc` — liga a janela ao núcleo: pasta do jogo (descoberta e confirmação), Pasta de mods
  (vigia + análise em segundo plano), itens dinâmicos, diálogos de "Desinstalar todos" (dois modos),
  restauração, permissão de administrador, ferramentas 7-Zip/tar.
- `src/tabs.inc` — troca de tela, modo História/Online (`modo.txt`), estado dos mods, sessão privada (startup.meta com código), convite, arquivo para
  amigo, lista "quem tem o código", bloqueio por cópia pirata.
- `src/jogar.inc` — botão JOGAR: `mm::launchOf` diz a loja (Steam, Epic ou `Launcher.exe -minmodeApp=rdr2` da Rockstar; `RDR2.exe` direto só sem o launcher, porque ele pode cair ao repassar o pedido). App como administrador: `openByDesktop` abre sem herdar essa permissão. Com mods em pasta protegida o launcher precisa ser administrador (sem isso o `RDR2.exe` cai em ~8 s, c0000409): `modsNeedAdmin` e `launcherWithoutAdmin`. O launcher sempre abre pelo Explorer: filho direto do DeadEye, ele foi barrado pelo Acesso Controlado a Pastas, `gameLook` olha a cada 5 s se o jogo está aberto.
  No Online, `storeAndPlay` guarda os mods, confere `onlineBlockers` e só então abre. `online-mods.txt` diz se eles esperam o jogo abrir (`esperando`) ou fechar (`aberto`);
  1 minuto depois de fechar, `backMods` devolve. Só voltam sozinhos os que o JOGAR guardou, nunca os que a pessoa guardou.
  No `--shot` nada abre, só anota (`jogar`, `mouse`, `jogo:1`); o passo `abre` abre de verdade: usar só com jogo falso.
- `src/lang.inc` + `src/lang.txt` — idiomas. `T()` texto fixo, `F()` frase com partes variáveis (`{}`), `TR()`/`C8()` mensagem
  pronta do núcleo (seção `[nucleo]`, reconhecida pelo modelo). `"contexto|TEXTO"` separa sentidos da mesma palavra.
  Nomes de arquivo e caminhos não passam por `T()`. O catálogo pessoal continua em português, menos o que todos veem.
- `src/idioma.inc` — tela de escolha do idioma (bandeiras desenhadas com GDI) e itens dos AJUSTES (idioma e pastas).
- `src/conta.inc` — telas da conta. Cada tela é uma lista (`ctBuild`); campo de texto também é linha.
  `ctGo` troca de tela, `ctOp` executa o comando, `ctRun` faz o pedido em segundo plano, `ctError` traduz o código de erro.
- `src/amigos.inc` — linhas da tela AMIGOS: busca (`K_FIND`), pessoas (`K_PERSON`), avisos (`K_NOTE`), pedidos e convites recebidos na coluna da direita. `friendsBeat` avisa que está online e lê amigos, sessão e convites a cada 30 s; `friendsSync` liga e desliga isso quando a conta muda.
  O perfil abre pela foto no alto, à direita, ou pela tecla P.
- `src/convites.inc` — convite para a sessão (convidar, aceitar, recusar, tirar) e
  notificação do Windows (`notice`, ícone perto do relógio só enquanto há aviso). O código só vai para o servidor no primeiro convite; aceitar grava o `startup.meta`.
  `syncRoom` mantém iguais o código do servidor e o do jogo (`sessao-convite.txt`: conta, sessão e resumo do último código). Código digitado à mão nunca é apagado nem enviado.
- Bandeja (`convites.inc`): X, Alt+F4 e Esc no Início chamam `hideWindow`; `gInTray` = janela escondida, sem desenho nem relógio de animação. `showWindow` volta, `quitApp` (menu do ícone, Fechar) é a única saída.
  Abrir o exe de novo manda `WM_OPEN_APP`. Avisos saem do mesmo ícone (`NT_TRAY`).
- `src/nuvem.inc` — parte do Windows da conta: WinHTTP, sessão cifrada (DPAPI, `conta.dat`) e foto (WIC, `foto.jpg`).
  Sem conta, o app não abre conexão nenhuma: manter assim.
- `tools/make_logo.py` — desenha o logo do zero (olho com X) e grava `src/olho.inc` (contorno, usado no título por `eyeBmp`) e `src/app.ico`.
  Precisa do Pillow. O desenho é próprio: não usar imagem tirada do jogo.
- `src/version.h` — versão do app (propriedades do exe e nome da release).
- `core/mmcore.*` — núcleo portátil (Windows/Linux): análise segura de pacotes (zip via miniz, 7z/rar via
  ferramenta, pasta, .asi solto), plano de instalação, dependências (imports do .asi lidos como dados),
  estado com dono de cada arquivo, instalar/ligar/desligar/desinstalar, inventário, "salvar dados e
  desinstalar" (cópia por hardlink ou cópia verificada), restaurar exato, "desinstalar para sempre",
  diário de operação e recuperação após queda, detecção de cópia pirata, JSON mínimo.
- `core/conta.*` — conta no Supabase sem depender da rede (quem envia é a função `http`). Devolve "" ou um código curto de erro.
- `tests/` — `test_conta.cpp` (142 verificações, roda no `run.sh`) e `test_telas_conta.py` (181, abre o exe em `--shot` com o servidor falso
  `nuvem_falsa.py`; só no Windows, depois do build). `run.sh` compila e roda `test_core.cpp` (185 verificações no Windows: pasta do jogo, importação,
  instalação, guardar/restaurar offline, falhas injetadas, jogo aberto, sessão privada, pirataria, mudança da pasta de dados).
  `supabase_test.sql`: permissões do banco; colar no SQL Editor do Supabase (termina em erro de propósito, com o
  relatório, e desfaz tudo).
- O que trava a sessão do Online é decidido por `mm::onlineBlockers`; "Salvar dados e desinstalar" tira exatamente isso, com ou sem dono conhecido.
  "Para sempre" nunca apaga o que foi instalado fora do app.
- `docs/supabase.sql` — banco das contas, já criado no projeto do Supabase. As mudanças 1, 2 e 3 já foram aplicadas lá (26/12/2026). Mudou o banco: rodar a mudança no SQL Editor,
  atualizar este arquivo e rodar `supabase_test.sql`.

## Build e teste
- `./build.sh` → `build/DeadEye Launcher.exe` (MinGW-w64, estático). Com o app aberto o arquivo fica preso: `SAIDA=outro.exe ./build.sh`, e
  `DEADEYE_EXE=outro.exe` para o `test_telas_conta.py`.
- O exe só conhece os mods da lista do Tiago ao lado do `INSTALAR.bat` e da pasta `arquivos`. Fora dali eles contam como "instalados fora do app".
- `bash tests/run.sh` → testes do núcleo, no Linux e no Windows (Git Bash; precisa de MinGW e Python).
- No PC do Tiago o MinGW veio do Scoop (`scoop install mingw`); os scripts rodam no Git Bash.
- Telas: o exe tem modo de teste `--shot arquivo.bmp` com `--appdata`, `--aba inicio|mods|amigos|ajustes|sessao`, `--lang en|pt|es|fr|de` (não grava), `--tela-idioma`, `--selnome`,
  `--core <op>` (salvar, restaurar, apagar, i@Nome, off@Nome...), `--check-header`, `--scale`,
  `--base <pasta>` (faz o papel do `%LOCALAPPDATA%`, para testar a mudança da pasta de dados).
  Rodar no Wine com `LANG=C.UTF-8` (sem isso o Wine não enxerga pastas com acento).

- Telas da conta: `--conta "passo"` (várias vezes: `abrir`, `abrir:primeira`, `digita:texto`, `tecla:ENTER`, `clica:n`, `foto:arquivo`, `tela:n`; fora das telas da conta: `aba:nome`, `pulso` (lê o servidor), `aviso` (clica no último aviso), `windows` (mostra um aviso de verdade), `numero:n` (número nas abas), `rockstar:pasta` (launcher falso), `adm:1` (finge app como administrador), `protegida:1` (pasta do jogo protegida), `launcher:normal` ou `launcher:admin` (launcher já aberto), `registro:chave|valor` (lê o registro como o app), `modo:online`, `botao:nome` (mods, amigos, ajustes, painel, copiar), `linha` (botão da linha escolhida), `fecha` (X), `icone` (clique no ícone da bandeja), `abre2` (abrir o exe de novo), `sair`, `passou` (o jogo fechou faz tempo), `olha`, `perfil`, `seleciona:nome`, `acao:n`, `colar:texto`, `ctrl:C`, `tempo:ms`, `quadro:ms` (liga as animações, anda o relógio e grava `<foto>.qN.bmp`), `mede:n` (ms por quadro), `move:x,y` (mouse), `varre` (mouse pela janela toda: anota onde o movimento não acaba)) e
  `--nuvem http://127.0.0.1:porta` (servidor falso). Sem `--nuvem`, o `--shot` não usa a internet; `--nuvem real` fala com o servidor de verdade.
- `--check-header` também anota `NAO CABE` para texto que estoura o espaço: conferir nos cinco idiomas.
- `python tests/check_lang.py` confere as traduções (frase faltando, sobrando, `{}` diferente); `--lista` mostra as que faltam.

## Lançar uma versão
1. Mudar `src/version.h` e escrever a seção `## X.Y.Z` no `CHANGELOG.md`: em inglês, com detalhes, separada por assunto.
2. Commit e push na main (com o ok dele).
3. `./release.sh` testa, compila e cria um rascunho com o exe, o zip com as licenças e os SHA-256. No PC do Tiago:
   `CXX=g++ CC=gcc RC=windres ./release.sh`.
4. Com o ok dele, `./release.sh --publicar`.
5. Toda versão estável terminada vai para `D:\#Jogos\Mods RDR2` como `DeadEye Launcher X.Y.Z.exe`, junto com as anteriores (pedido do Tiago), mesmo antes de publicar.

## Dados no PC do usuário
- `%LOCALAPPDATA%\DeadEyeLauncher\` — `config.txt` (pasta do jogo), `idioma.txt` (sem ele, o app pergunta o idioma), `Mods\` (Pasta de mods),
  `dados\<id da instalação>\` (estado, desligados, cópia de restauração, configurações),
  `mods-guardados.txt` (trava lida pelo INSTALAR.bat), `sessao-convidados.txt`,
  `sessao-convite.txt` (sessão com convite em que este PC está), `modo.txt` (História ou Online), `animacoes.txt` (só existe com as animações desligadas), `bandeja.txt` (já explicou que o X não fecha o app), `online-mods.txt` (mods que o JOGAR guardou),
  `conta.dat` (sessão cifrada; só existe com conta), `foto.jpg` e `sem-conta.txt` (escolheu continuar sem conta: não perguntar de novo).
  Antes era `RDR2ModManager`: ao abrir, `mm::appDataRoot` muda o nome dela se a nova não existir (ou estiver vazia);
  se não conseguir, continua usando a antiga e tenta de novo na próxima vez. O app também reserva o mutex do nome
  antigo, para o "Mods do RDR2" antigo e o DeadEye não rodarem juntos.
- O `INSTALAR.bat` do Tiago fica em `D:\#Jogos\Mods RDR2` (não está no repositório: tem caminhos
  pessoais e depende dos zips dele). Ele aceita a pasta do jogo pela variável `RDR2_JOGO` e se recusa
  a instalar quando existe `mods-guardados.txt` (na pasta nova ou na antiga).

## Estado atual (26/12/2026)
- Funciona e foi testado no Wine: mods baixados, os dois modos do "Desinstalar todos", restauração
  exata (testada com 3289 arquivos reais), sessão privada com código, convite, bloqueio por pirataria e
  por mods instalados.
- Versão 0.2.0: contas e perfil, e "Desinstalar todos" que libera a sessão mesmo com mods instalados à mão. O Tiago usou no jogo de verdade:
  guardou 3195 arquivos e criou a sessão privada. "Restaurar mods" só foi testado com jogo falso nesta versão.
- Versão 0.2.1: em "Esqueci a senha", o código sozinho não entra mais na conta; só depois de salvar a senha nova.
- Todas as versões ficam em `D:\#Jogos\Mods RDR2` como `DeadEye Launcher X.Y.Z.exe`, ao lado do `INSTALAR.bat`: é dali que o exe conhece os mods da lista.
- Cinco idiomas, com escolha na primeira vez e troca nos AJUSTES. As traduções são de IA e ninguém nativo revisou.
- Versão 0.3.0: amigos, pedidos, copiar e colar, perfil acima das abas, logo próprio e estado dos mods na aba MODS. Amigos ainda não foi testado com duas pessoas de verdade.
- Versão 0.4.0: convite para a sessão com um clique, número nas abas, notificações do Windows e "Adicionar mods" (`mm::addMod`; as pastas ficam só em AJUSTES).
  Convites ainda não foram testados com duas pessoas de verdade.
- Versão 0.5.0: botão JOGAR, Special Elite em todo o app (escolha do Tiago) e correções de segurança. No PC do Tiago o JOGAR não abriu o jogo: o `RDR2.exe` aberto direto caiu.
- Versão 0.5.1: JOGAR abre pelo launcher da Rockstar, como administrador quando há mods em pasta protegida. O Tiago testou com o jogo de verdade e mods, e abriu. Steam e Epic continuam sem teste.
- Versão 0.6.0: visual novo (aprovado pelo Tiago), animações e Online que guarda e devolve os mods sozinho. O Online só foi testado com jogo falso.
- Versão 0.6.1: o X guarda o app na bandeja (pedido do Tiago). O menu do ícone não foi testado com o app como administrador.
- Próximos passos em `docs/ROADMAP.md`.
