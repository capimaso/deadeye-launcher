# Próximos passos (pedidos do Tiago, em ordem)

## 1. Renomear para DeadEye Launcher (feito)
- Título no cabeçalho "DEADEYE LAUNCHER", título da janela, nome do exe, mutex de instância única.
- Pasta de dados `%LOCALAPPDATA%\DeadEyeLauncher`: se só existir a antiga `RDR2ModManager`, mover.
- Atualizar o caminho da trava no INSTALAR.bat dele (`mods-guardados.txt`).

## 2. Idiomas (feito)
- English, Português (Brasil), Español, Français e Deutsch. Só alfabeto latino (as fontes embutidas não têm cirílico nem CJK).
- O app pergunta antes de tudo, com o inglês destacado; dá para trocar na aba AJUSTES. A escolha fica em `idioma.txt`.
- Traduções em `src/lang.txt`; o catálogo pessoal (`CURATED`) continua em português.
- Falta: revisão por falantes nativos.

## 3. Tela de configuração na primeira vez (feito)
1. Idioma (feito).
2. Conta: explica o que ganha criando conta (perfil com foto e apelido, lista de amigos, convidar amigos
   para a sessão com um clique sem passar código, ver quem está online e em qual sessão).
   Botões: criar conta / continuar como convidado (sem nome). Dá para criar a conta depois pela foto acima das abas.
3. Pasta do jogo (a descoberta e a confirmação já existem em `manager.inc`).

## 4. Administrador só quando precisa
- Hoje: o app abre sem admin e, quando a pasta do jogo está em Program Files, oferece reabrir como
  administrador.
- Pedido: não parecer suspeito. Plano: o app nunca roda elevado; cada operação que grava no jogo é feita
  por uma cópia elevada dele mesmo (`--job arquivo`) que executa só aquela operação e fecha, como os
  instaladores fazem. Avisar que, com o jogo fora de Program Files, nunca pede permissão.
- Nexus: ferramentas que pedem admin em Program Files existem lá (ex.: RDO Lobby Manager). Código aberto no
  GitHub + build reproduzível ajudam na confiança; assinatura de código evita o aviso do SmartScreen (pago).

## 5. Perfis (Supabase)
- Login por e-mail e senha (permite recuperar a senha); apelido único para mostrar. Confirmar com o Tiago.
- Banco (feito em 26/12/2026): `docs/supabase.sql` já rodou no projeto `https://tvnnfqrrpdpudnjdtned.supabase.co`
  (São Paulo). Permissões conferidas com `tests/supabase_test.sql` (84 verificações). Senha mínima de 8 caracteres e
  confirmação de e-mail ligada.
- Chave pública (vai no exe, no cabeçalho `apikey`): `sb_publishable_G_kUYhaAkwnDZV44dpyBbw_3CwA6e9V`. As chaves antigas
  (anon e service_role) saem de uso no começo de 2027; a secreta nunca vai para o app nem para o repositório.
- E-mails: servidor escolhido pelo Tiago, um Gmail só do launcher com senha de app (smtp.gmail.com, porta 465; uns 500 por dia).
  Sem servidor próprio, os e-mails só chegam para a equipe do projeto. A senha fica só no Supabase, nunca no repositório.
  Trocar a senha do Google cancela a senha de app: aí é preciso gerar outra e colar no Supabase.
- Textos em `docs/emails/`, já colocados no Supabase ("Confirm sign up" e "Reset password"; até 30 e-mails por hora), com assunto `DeadEye Launcher: {{ .Token }}`. A pessoa digita
  o código de 8 números no app (não há link: o app não tem site). O app manda o idioma em `data.lang` ao criar a conta (en, pt, es, fr, de).
- O app não usa o tempo real do Supabase (o aviso de linha apagada ignora as políticas): consulta de tempos em tempos.
  Amigos: `my_friends()`. Presença: `heartbeat()` a cada 30 s; sem sinal por 150 s, aparece offline.
- Contas e perfil no app (feito em 26/12/2026): criar, código, entrar, esqueci a senha, apelido, foto, trocar senha, sair e apagar.
  O README já explica o que vai para o servidor.
- Amigos no app (feito em 26/12/2026, versão 0.3.0): abas AMIGOS e PEDIDOS, busca pelo começo do apelido, quem está online.
- Convite para a sessão com um clique (feito em 26/12/2026, versão 0.4.0): aba CONVITES dentro de SESSÃO, quem está na sessão, tirar da sessão,
  código novo gravado sozinho e notificação do Windows. Só avisa com o app aberto, mesmo que só na bandeja.
- Falta testar amigos e convites com duas pessoas de verdade.
- Mudança 1 do banco (`docs/supabase-mudanca-1.sql`) aplicada em 26/12/2026: desfazer a amizade tira da sessão e troca o código.
  Na etapa dos convites, o app precisa gravar no `startup.meta` o código novo que ler do banco.
- Mudança 2 do banco (`docs/supabase-mudanca-2.sql`) aplicada em 26/12/2026: busca de pessoas (3 letras no mínimo, 10 respostas,
  30 buscas por minuto) e código novo sempre que alguém sai da sessão. Testes no `supabase_test.sql`.
- Mudança 3 do banco (`docs/supabase-mudanca-3.sql`) aplicada em 26/12/2026: a busca conta também os pedidos que terminam em erro (um contador por perfil,
  em sequência, que não volta atrás) e devolve um JSON só, para o apelido não sair no texto do erro. Os apps já publicados continuam funcionando.
- O Tiago criou uma conta de verdade pelo app em 26/12/2026. Falta conferir a entrega dos e-mails em outros provedores além do Gmail.
- No app: criar conta, entrar, foto, apelido, apagar conta, amigos (pedir, aceitar, remover),
  convidar para a sessão (o amigo aceita e o app dele grava o startup.meta com o código).
- Depois de criar a sessão: só "Encerrar sessão" e "Quem está na sessão" (foto + apelido).
- Expulsar: tira do grupo no app e troca o código para os outros automaticamente; quem já está no jogo
  fica até sair (não dá para tirar alguém da sessão do jogo sem mexer na memória, o que não fazemos).
- Status dos amigos (bolinha online): online no app; jogando (processo RDR2.exe); sessão privada X ou
  pública (startup.meta); modo história com mods (certo: o ScriptHook fecha o jogo quando entra no
  Online); sem mods não dá para separar história de Online → mostrar "provavelmente no Online".
- A chave pública (anon) do Supabase pode ficar no exe; a segurança vem das políticas RLS.
  A chave service_role nunca vai para o app nem para o repositório.

## 6. Botão para abrir o jogo (feito em 26/12/2026, versão 0.5.0)
- JOGAR embaixo das abas, sempre visível; vira JOGO ABERTO com o jogo aberto. O desenho foi aprovado pelo Tiago.
- Steam: `steam://rungameid/1174180`. Epic: endereço montado com a ficha `.item` da instalação. Rockstar e o resto: `RDR2.exe` direto.
- Falta testar com o jogo de verdade, principalmente em cópias da Steam e da Epic. Há relatos de o launcher da Rockstar abrir a loja no lugar do jogo pela Epic.

## 7. Visual novo e Online automático (feito em 26/12/2026, versão 0.6.0)
- Proposta A, "Dois caminhos", com as fotos do Modo Foto do Tiago: Início com HISTÓRIA e ONLINE, abas no alto, barra do JOGAR em todas as telas.
- PEDIDOS e CONVITES entraram em AMIGOS; a sessão privada virou um painel do Início.
- JOGAR no Online guarda os mods, confere e abre; 1 minuto depois de o jogo fechar, eles voltam.
- Versão 0.6.1: o X esconde a janela e o app continua na bandeja; fechar de verdade é pelo ícone.
- Falta testar com o jogo de verdade.
