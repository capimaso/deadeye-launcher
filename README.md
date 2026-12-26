# DeadEye Launcher

Launcher para **Red Dead Redemption 2** no PC (Windows), com código aberto.

- **Mods do modo história:** solte o mod baixado (.zip, .7z, .rar, pasta ou .asi) na Pasta de mods e
  instale com um clique. O app mostra antes o que vai para onde, confere dependências e conflitos, e liga,
  desliga ou desinstala sem apagar suas configurações.
- **Jogar o Online sem risco de levar mods junto:** "Salvar dados e desinstalar" tira todos os mods
  gerenciados da pasta do jogo e guarda uma cópia exata. "Restaurar mods" põe tudo de volta igualzinho,
  sem internet e sem os arquivos originais.
- **Sessão privada do Red Dead Online:** cria o `startup.meta` com um código de sessão; só entra quem
  tiver o mesmo código.

O que o app **não** faz: não lê a memória do jogo, não mexe na rede do jogo, não contorna proteção e não
traz mods de terceiros. Arquivos que não foram instalados por ele nunca são apagados.

## Compilar
Precisa do MinGW-w64. No Linux, ou no Windows pelo Git Bash: `./build.sh` → `build/DeadEye Launcher.exe` (um único exe, sem instalador).

## Testes
`bash tests/run.sh` roda os testes do núcleo com um jogo falso e pacotes inofensivos, no Linux e no Windows (Git Bash, com MinGW-w64 e Python).

## Licenças de terceiros
- Fontes Bebas Neue e Arvo: SIL Open Font License (`fonts/OFL*.txt`).
- miniz: MIT (`core/LICENSE-miniz.txt`).

Red Dead Redemption é marca da Rockstar Games. Este projeto não tem ligação com a Rockstar.
