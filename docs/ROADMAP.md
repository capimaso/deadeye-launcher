# Próximos passos (pedidos do Tiago, em ordem)

## 1. Renomear para DeadEye Launcher (feito)
- Título no cabeçalho "DEADEYE LAUNCHER", título da janela, nome do exe, mutex de instância única.
- Pasta de dados `%LOCALAPPDATA%\DeadEyeLauncher`: se só existir a antiga `RDR2ModManager`, mover.
- Atualizar o caminho da trava no INSTALAR.bat dele (`mods-guardados.txt`).

## 2. Idiomas
- Começa em inglês. Antes de tudo, o app pergunta o idioma: quadradinhos com a bandeira desenhada
  (GDI, sem imagens) e o nome do idioma na própria língua: English, Português (Brasil), Español,
  Français, Deutsch. Só idiomas de alfabeto latino (as fontes embutidas não têm cirílico nem CJK).
- Dá para trocar depois (aba AJUSTES).
- Implementação: `T()` já envolve os textos. Falta a tabela (ex.: `src/lang.tsv` embutido como RCDATA,
  colunas pt | en | es | fr | de, chave = texto em português) e traduzir as mensagens do núcleo, que vêm
  em português com partes variáveis (casar por padrão com `{}`).
- O catálogo pessoal (`CURATED`) pode ficar só em português.

## 3. Tela de configuração na primeira vez
1. Idioma.
2. Conta: explica o que ganha criando conta (perfil com foto e apelido, lista de amigos, convidar amigos
   para a sessão com um clique sem passar código, ver quem está online e em qual sessão).
   Botões: criar conta / continuar como convidado (sem nome). Dá para criar a conta depois em AJUSTES.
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
- Antes de rodar o SQL, corrigir as permissões: quem é expulso consegue voltar com o convite já aceito, e em
  `friendships` e `invites` quem responde pode mudar as outras colunas (de quem, para quem, qual sessão), não só o status.
- Esquema inicial em `docs/supabase.sql` (tabelas, RLS, bucket de fotos, apagar conta).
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
