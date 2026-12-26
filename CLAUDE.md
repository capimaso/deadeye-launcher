# DeadEye Launcher — contexto para o Claude Code

Launcher de Windows para Red Dead Redemption 2: gerencia mods do modo história, guarda e restaura
tudo para jogar o Online e cria sessões privadas do Red Dead Online. Antes se chamava "Mods do RDR2".
O dono é o Tiago (pt-BR). Responda sempre em português do Brasil.

## Regras do dono (não quebrar)
- Nunca mexer na instalação real do jogo para testar. Testes usam jogo falso, pacotes inofensivos e app data isolado.
- Nunca publicar nada (Nexus, GitHub release, push) sem ele pedir.
- Nada que leia a memória do jogo, intercepte a rede do jogo ou contorne proteção: dá ban e não é o objetivo do projeto.
- Não colocar mods de terceiros (zips, .asi) dentro do repositório. Fontes só com licença livre (OFL/MIT).
- Downloads de mods para ele: guardar também em `D:\#Jogos\Mods RDR2`.
- Os textos da interface ficam em PT-BR no código e passam por `T()` (tradução, ver docs/ROADMAP.md).

## Estrutura
- `src/main.cpp` — janela Win32 + GDI pura (sem navegador, 0% de CPU parada). Lista + painel de detalhes,
  modais genéricos (`openModal`), barra lateral, rodapé com atalhos, fontes embutidas (Bebas Neue, Arvo).
  O array `CURATED` é o catálogo pessoal do Tiago (só aparece se o `INSTALAR.bat` e a pasta `arquivos`
  estiverem ao lado do exe); sem eles, o app mostra só mods baixados.
- `src/manager.inc` — liga a janela ao núcleo: pasta do jogo (descoberta e confirmação), Pasta de mods
  (vigia + análise em segundo plano), itens dinâmicos, diálogos de "Desinstalar todos" (dois modos),
  restauração, permissão de administrador, ferramentas 7-Zip/tar.
- `src/tabs.inc` — abas SESSÃO e MODS, sessão privada (startup.meta com código), convite, arquivo para
  amigo, lista "quem tem o código", bloqueio da sessão (cópia pirata ou mods na pasta do jogo).
- `core/mmcore.*` — núcleo portátil (Windows/Linux): análise segura de pacotes (zip via miniz, 7z/rar via
  ferramenta, pasta, .asi solto), plano de instalação, dependências (imports do .asi lidos como dados),
  estado com dono de cada arquivo, instalar/ligar/desligar/desinstalar, inventário, "salvar dados e
  desinstalar" (cópia por hardlink ou cópia verificada), restaurar exato, "desinstalar para sempre",
  diário de operação e recuperação após queda, detecção de cópia pirata, JSON mínimo.
- `tests/` — `run.sh` compila e roda `test_core.cpp` (148 verificações no Windows: pasta do jogo, importação,
  instalação, guardar/restaurar offline, falhas injetadas, jogo aberto, sessão privada, pirataria, mudança da pasta de dados).

## Build e teste
- `./build.sh` → `build/DeadEye Launcher.exe` (MinGW-w64, estático).
- `bash tests/run.sh` → testes do núcleo, no Linux e no Windows (Git Bash; precisa de MinGW e Python).
- No PC do Tiago o MinGW veio do Scoop (`scoop install mingw`); os scripts rodam no Git Bash.
- Telas: o exe tem modo de teste `--shot arquivo.bmp` com `--appdata`, `--aba sessao|mods`, `--selnome`,
  `--core <op>` (salvar, restaurar, apagar, i@Nome, off@Nome...), `--check-header`, `--scale`,
  `--base <pasta>` (faz o papel do `%LOCALAPPDATA%`, para testar a mudança da pasta de dados).
  Rodar no Wine com `LANG=C.UTF-8` (sem isso o Wine não enxerga pastas com acento).

## Dados no PC do usuário
- `%LOCALAPPDATA%\DeadEyeLauncher\` — `config.txt` (pasta do jogo), `Mods\` (Pasta de mods),
  `dados\<id da instalação>\` (estado, desligados, cópia de restauração, configurações),
  `mods-guardados.txt` (trava lida pelo INSTALAR.bat), `sessao-convidados.txt`.
  Antes era `RDR2ModManager`: ao abrir, `mm::appDataRoot` muda o nome dela se a nova não existir (ou estiver vazia);
  se não conseguir, continua usando a antiga e tenta de novo na próxima vez. O app também reserva o mutex do nome
  antigo, para o "Mods do RDR2" antigo e o DeadEye não rodarem juntos.
- O `INSTALAR.bat` do Tiago fica em `D:\#Jogos\Mods RDR2` (não está no repositório: tem caminhos
  pessoais e depende dos zips dele). Ele aceita a pasta do jogo pela variável `RDR2_JOGO` e se recusa
  a instalar quando existe `mods-guardados.txt` (na pasta nova ou na antiga).

## Estado atual (25/12/2026)
- Funciona e foi testado no Wine: mods baixados, os dois modos do "Desinstalar todos", restauração
  exata (testada com 3289 arquivos reais), sessão privada com código, convite, bloqueio por pirataria e
  por mods instalados, barra lateral animada.
- O exe mais recente está no HD do Tiago como `D:\#Jogos\Mods RDR2\Mods do RDR2 novo.exe` (ainda com o
  nome antigo). O DeadEye Launcher compila e abre no Windows dele e passa nos testes com jogo falso; ainda não foi
  usado com o jogo de verdade.
- `T()` existe mas ainda devolve o português. Próximos passos em `docs/ROADMAP.md`.
