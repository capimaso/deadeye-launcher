-- Testes das permissoes do banco (docs/supabase.sql). Colar no SQL Editor e rodar.
-- Cria quatro contas de mentira numa transacao e termina SEMPRE com um erro de proposito: o erro traz o relatorio e desfaz tudo.
begin;
insert into auth.users (id, aud, role, email) select ('00000000-0000-4000-8000-00000000000' || n)::uuid, 'authenticated', 'authenticated', 'teste' || n || '@example.invalid' from generate_series(1, 4) n;

-- roda q como a conta n (0 = visitante sem login); devolve o primeiro valor, ou "ERR mensagem"
create function pg_temp.run(n int, q text) returns text language plpgsql as $f$
declare r text;
begin
  perform set_config('request.jwt.claims', case when n = 0 then '{"role":"anon"}' else json_build_object('role', 'authenticated', 'sub', '00000000-0000-4000-8000-00000000000' || n)::text end, true);
  execute 'set local role ' || case when n = 0 then 'anon' else 'authenticated' end;
  begin
    if q ~* '^(select|with)|returning' then execute q into r; else execute q; r := 'ok'; end if;
  exception when others then r := 'ERR ' || sqlerrm; end;
  execute 'set local role postgres';
  return coalesce(r, 'null');
end $f$;
create temp table rep (k serial, ok boolean, line text);
create function pg_temp.t(what text, n int, q text, want text) returns void language plpgsql as $f$
declare got text := pg_temp.run(n, replace(replace(replace(replace(q, '$1', '''00000000-0000-4000-8000-000000000001'''), '$2', '''00000000-0000-4000-8000-000000000002'''), '$3', '''00000000-0000-4000-8000-000000000003'''), '$4', '''00000000-0000-4000-8000-000000000004'''));
begin insert into rep (ok, line) values (got like want, what || case when got like want then '' else ' => ' || got || ' (esperado ' || want || ')' end); end $f$;

do $$
declare inv text; s text; c text;
begin
  -- perfis
  perform pg_temp.t('cria perfil', 1, 'insert into public.profiles (nickname) values (''Ana_1'') returning nickname', 'Ana_1');
  perform pg_temp.t('apelido repetido com outra caixa e recusado', 2, 'insert into public.profiles (nickname) values (''ANA_1'')', 'ERR duplicate%');
  perform pg_temp.t('apelido com espaco e recusado', 2, 'insert into public.profiles (nickname) values (''a b c'')', 'ERR %check%');
  perform pg_temp.t('sem perfil nao procura pessoas', 2, 'select public.search_people(''ana'')', 'ERR NO_PROFILE');
  perform pg_temp.run(2, 'insert into public.profiles (nickname) values (''Beto_2'')'); perform pg_temp.run(3, 'insert into public.profiles (nickname) values (''Caio_3'')'); perform pg_temp.run(4, 'insert into public.profiles (nickname) values (''Duda_4'')');
  perform pg_temp.t('nao cria perfil com id de outro', 1, 'insert into public.profiles (id, nickname) values ($2, ''xxx'')', 'ERR permission denied%');
  perform pg_temp.t('nao lista desconhecidos', 1, 'select count(*) from public.profiles', '1');
  perform pg_temp.t('nao edita perfil alheio', 1, 'with x as (update public.profiles set nickname = ''hack'' where id = $2 returning 1) select count(*) from x', '0');
  perform pg_temp.t('foto so no proprio caminho', 1, 'update public.profiles set avatar_path = ''outro/avatar.png'' where id = $1', 'ERR %check%');
  -- visitante
  perform pg_temp.t('visitante nao le perfis', 0, 'select count(*) from public.profiles', 'ERR permission denied%');
  perform pg_temp.t('visitante nao le sessoes', 0, 'select count(*) from public.sessions', 'ERR permission denied%');
  perform pg_temp.t('visitante nao chama funcao', 0, 'select public.request_friend(''Ana_1'')', 'ERR permission denied%');
  -- busca de pessoas
  perform pg_temp.t('acha pelo comeco do apelido', 1, 'select string_agg(x->>''nickname'' || '' '' || (x->>''relation''), '','') from json_array_elements(public.search_people(''BET'')) x', 'Beto_2 none');
  perform pg_temp.t('menos de 3 letras nao procura', 1, 'select json_array_length(public.search_people(''be''))', '0');
  perform pg_temp.t('nao acha pelo meio do apelido', 1, 'select json_array_length(public.search_people(''eto''))', '0');
  perform pg_temp.t('nao mostra a propria pessoa', 1, 'select json_array_length(public.search_people(''ana''))', '0');
  perform pg_temp.t('o _ e uma letra, nao um curinga', 2, 'select json_array_length(public.search_people(''a_a''))', '0');
  perform pg_temp.t('% nao vira curinga', 2, 'select json_array_length(public.search_people(''%%%''))', '0');
  perform pg_temp.t('procurar nao abre o perfil', 1, 'select count(*) from public.profiles', '1');
  perform pg_temp.t('visitante nao procura', 0, 'select json_array_length(public.search_people(''ana''))', 'ERR permission denied%');
  perform pg_temp.t('o contador de buscas e fechado', 1, 'select last_value from private.busca_00000000000040008000000000000001', 'ERR permission denied%');
  insert into auth.users (id, aud, role, email) select ('00000000-0000-4000-8000-0000000001' || lpad(n::text, 2, '0'))::uuid, 'authenticated', 'authenticated', 'zeca' || n || '@example.invalid' from generate_series(1, 12) n;
  insert into public.profiles (id, nickname) select ('00000000-0000-4000-8000-0000000001' || lpad(n::text, 2, '0'))::uuid, 'Zeca_' || n from generate_series(1, 12) n;
  perform pg_temp.t('no maximo 10 respostas', 1, 'select json_array_length(public.search_people(''zeca''))', '10');
  delete from auth.users where email like 'zeca%';
  perform pg_temp.t('apagar a conta leva o contador de buscas', 1, 'select coalesce(to_regclass(''private.busca_00000000000040008000000000000101'')::text, ''nenhum'')', 'nenhum');
  for n in 1..30 loop perform pg_temp.run(4, 'select json_array_length(public.search_people(''ana''))'); end loop;
  perform pg_temp.t('30 buscas por minuto', 4, 'select json_array_length(public.search_people(''ana''))', 'ERR TOO_MANY_SEARCHES');
  perform setval('private.busca_00000000000040008000000000000004', 1);
  perform pg_temp.t('depois de um minuto volta a procurar', 4, 'select json_array_length(public.search_people(''ana''))', '1');
  -- amizade
  perform pg_temp.t('amizade nao entra direto na tabela', 1, 'insert into public.friendships (requester, addressee, status) values ($1, $2, ''accepted'')', 'ERR permission denied%');
  perform pg_temp.t('apelido inexistente', 1, 'select public.request_friend(''ninguem'')', 'ERR NICK_NOT_FOUND');
  perform pg_temp.t('nao pede a si mesmo', 1, 'select public.request_friend(''ana_1'')', 'ERR SELF');
  perform pg_temp.t('pede amizade', 1, 'select public.request_friend(''beto_2'')', 'pending');
  perform pg_temp.t('a busca mostra o pedido enviado', 1, 'select string_agg(x->>''nickname'' || '' '' || (x->>''relation''), '','') from json_array_elements(public.search_people(''beto'')) x', 'Beto_2 sent'); perform pg_temp.t('a busca mostra o pedido recebido', 2, 'select string_agg(x->>''nickname'' || '' '' || (x->>''relation''), '','') from json_array_elements(public.search_people(''ana'')) x', 'Ana_1 received');
  perform pg_temp.t('quem pediu nao aceita sozinho', 1, 'with x as (update public.friendships set status = ''accepted'' returning 1) select count(*) from x', '0');
  perform pg_temp.t('quem responde nao troca as pessoas', 2, 'update public.friendships set requester = $3', 'ERR permission denied%');
  perform pg_temp.t('quem recebeu aceita', 2, 'with x as (update public.friendships set status = ''accepted'' returning 1) select count(*) from x', '1');
  perform pg_temp.t('a busca mostra o amigo', 1, 'select string_agg(x->>''nickname'' || '' '' || (x->>''relation''), '','') from json_array_elements(public.search_people(''beto'')) x', 'Beto_2 friend');
  perform pg_temp.run(1, 'select public.request_friend(''Caio_3'')');
  perform pg_temp.t('pedido cruzado vira amizade', 3, 'select public.request_friend(''Ana_1'')', 'accepted');
  perform pg_temp.t('estranho nao ve amizades', 4, 'select count(*) from public.friendships', '0');
  -- sessao
  perform pg_temp.t('cria sessao', 1, 'insert into public.sessions (code) values (''codigo1'') returning code', 'codigo1');
  perform pg_temp.t('so uma sessao por dono', 1, 'insert into public.sessions (code) values (''codigo2'')', 'ERR duplicate%');
  perform pg_temp.t('codigo invalido', 2, 'insert into public.sessions (code) values (''Tem Espaco'')', 'ERR %check%');
  perform pg_temp.t('nao cria sessao em nome de outro', 2, 'insert into public.sessions (owner, code) values ($1, ''abcd'')', 'ERR permission denied%');
  select id::text into s from public.sessions;
  perform pg_temp.t('amigo sem convite nao ve o codigo', 2, 'select count(*) from public.sessions', '0');
  perform pg_temp.t('nao entra sem convite', 2, 'insert into public.session_members (user_id, session_id) values ($2, ''' || s || ''')', 'ERR permission denied%');
  perform pg_temp.t('nao convida para sessao alheia', 2, 'insert into public.invites (session_id, to_user) values (''' || s || ''', $1)', 'ERR %row-level%');
  perform pg_temp.t('nao convida quem nao e amigo', 1, 'insert into public.invites (session_id, to_user) values (''' || s || ''', $4)', 'ERR %row-level%');
  perform pg_temp.t('convida amigo', 1, 'insert into public.invites (session_id, to_user) values (''' || s || ''', $2) returning status', 'pending');
  perform pg_temp.run(1, format('insert into public.invites (session_id, to_user) values (%L, %L)', s, '00000000-0000-4000-8000-000000000003'));
  select id::text into inv from public.invites where to_user::text like '%2';
  perform pg_temp.t('convite pendente nao mostra o codigo', 2, 'select count(*) from public.sessions', '0');
  perform pg_temp.t('convidado nao altera o convite', 2, 'update public.invites set from_user = $2', 'ERR permission denied%');
  perform pg_temp.t('outro nao responde o convite', 3, 'select public.answer_invite(''' || inv || ''', true)', 'ERR INVITE_NOT_FOUND');
  perform pg_temp.t('aceita e recebe o codigo', 2, 'select public.answer_invite(''' || inv || ''', true)', 'codigo1');
  perform pg_temp.t('membro ve o codigo', 2, 'select code from public.sessions', 'codigo1');
  perform pg_temp.t('membro nao troca o codigo', 2, 'with x as (update public.sessions set code = ''hack1'' returning 1) select count(*) from x', '0');
  perform pg_temp.t('membro nao expulsa', 2, 'select public.kick_member($2, ''hack1'')', 'ERR NO_SESSION');
  select id::text into inv from public.invites where to_user::text like '%3';
  perform pg_temp.run(3, 'select public.answer_invite(''' || inv || ''', true)');
  perform pg_temp.t('membros se veem mesmo sem ser amigos', 2, 'select count(*) from public.profiles', '3');
  perform pg_temp.t('expulsar exige codigo novo', 1, 'select public.kick_member($2, ''codigo1'')', 'ERR SAME_CODE');
  perform pg_temp.t('dono expulsa', 1, 'select public.kick_member($2, ''codigo9'')::text', 'null');
  perform pg_temp.t('expulso nao ve o codigo novo', 2, 'select count(*) from public.sessions', '0');
  perform pg_temp.t('expulso nao volta com o convite antigo', 2, 'select count(*) from public.invites', '0');
  perform pg_temp.t('quem ficou recebe o codigo novo', 3, 'select code from public.sessions', 'codigo9');
  -- desfazer a amizade
  perform pg_temp.run(1, format('insert into public.invites (session_id, to_user) values (%L, %L)', s, '00000000-0000-4000-8000-000000000002'));
  select id::text into inv from public.invites where to_user::text like '%2';
  perform pg_temp.t('expulso volta com convite novo', 2, 'select public.answer_invite(''' || inv || ''', true)', 'codigo9');
  perform pg_temp.run(2, 'delete from public.friendships');
  perform pg_temp.t('sem amizade sai da sessao e nao ve o codigo', 2, 'select count(*) from public.sessions', '0');
  perform pg_temp.t('sem amizade nao ve mais o perfil', 2, 'select count(*) from public.profiles', '1');
  perform pg_temp.t('o codigo que ele conhecia muda', 1, 'select (code <> ''codigo9'' and length(code) = 32)::text from public.sessions', 'true');
  perform pg_temp.t('quem ficou continua na sessao', 3, 'select count(*) from public.sessions where code <> ''codigo9''', '1');
  perform pg_temp.run(1, 'select public.request_friend(''Beto_2'')'); perform pg_temp.run(2, 'select public.request_friend(''Ana_1'')');
  select code into c from public.sessions where id::text = s;
  perform pg_temp.run(3, 'insert into public.sessions (code) values (''minha1'')');
  perform pg_temp.t('quem abre a propria sessao deixa de saber o codigo da outra', 1, 'select (code <> ''' || c || ''')::text from public.sessions', 'true');
  perform pg_temp.t('abrir a propria sessao sai da outra', 1, 'select count(*) from public.session_members', '0');
  -- a conta 2 entra na sessao da 1, muda para a da 3 e depois sai sozinha: os dois codigos mudam
  perform pg_temp.run(1, format('insert into public.invites (session_id, to_user) values (%L, %L)', s, '00000000-0000-4000-8000-000000000002'));
  select id::text into inv from public.invites where to_user::text like '%2';
  select code into c from public.sessions where id::text = s;
  perform pg_temp.t('entrar nao muda o codigo', 2, 'select public.answer_invite(''' || inv || ''', true)', c);
  perform pg_temp.run(2, 'select public.request_friend(''Caio_3'')'); perform pg_temp.run(3, 'select public.request_friend(''Beto_2'')');
  perform pg_temp.run(3, 'insert into public.invites (session_id, to_user) select id, ''00000000-0000-4000-8000-000000000002'' from public.sessions');
  select id::text into inv from public.invites where to_user::text like '%2';
  perform pg_temp.t('muda de sessao', 2, 'select public.answer_invite(''' || inv || ''', true)', 'minha1');
  perform pg_temp.t('quem muda de sessao deixa de saber o codigo da antiga', 1, 'select (code <> ''' || c || ''')::text from public.sessions', 'true');
  perform pg_temp.t('sai sozinho da sessao', 2, 'with x as (delete from public.session_members returning 1) select count(*) from x', '1');
  perform pg_temp.t('quem sai sozinho deixa de saber o codigo', 3, 'select (code <> ''minha1'')::text from public.sessions', 'true');
  perform pg_temp.run(1, format('insert into public.invites (session_id, to_user) values (%L, %L)', s, '00000000-0000-4000-8000-000000000002'));
  select id::text into inv from public.invites where to_user::text like '%2';
  select code into c from public.sessions where id::text = s;
  perform pg_temp.run(2, 'delete from public.friendships');
  perform pg_temp.t('o convite some com a amizade', 2, 'select count(*) from public.invites', '0');
  perform pg_temp.t('se ninguem saiu da sessao, o codigo fica', 1, 'select (code = ''' || c || ''')::text from public.sessions', 'true');
  perform pg_temp.t('sem amizade o convite antigo nao vale', 2, 'select public.answer_invite(''' || inv || ''', true)', 'ERR INVITE_NOT_FOUND');
  -- presenca
  perform pg_temp.t('envia presenca', 3, 'select public.heartbeat(''online'', true)::text', 'null');
  perform pg_temp.t('modo invalido', 3, 'select public.heartbeat(''x'', true)', 'ERR %check%');
  perform pg_temp.t('amigo ve online', 1, 'select online::text || mode || in_private::text from public.my_friends() where nickname = ''Caio_3''', 'trueonlinetrue');
  perform pg_temp.t('estranho nao ve presenca', 4, 'select count(*) from public.presence', '0');
  update public.presence set updated_at = now() - interval '5 minutes';
  perform pg_temp.t('sem sinal fica offline', 1, 'select online::text || coalesce(mode, ''-'') from public.my_friends() where nickname = ''Caio_3''', 'false-');
  -- fotos
  perform pg_temp.t('envia a propria foto', 1, 'insert into storage.objects (bucket_id, name) values (''avatars'', $1 || ''/avatar.png'') returning ''ok''', 'ok');
  perform pg_temp.t('nao envia na pasta de outro', 1, 'insert into storage.objects (bucket_id, name) values (''avatars'', $2 || ''/avatar.png'')', 'ERR %row-level%');
  perform pg_temp.t('nao envia outro nome', 1, 'insert into storage.objects (bucket_id, name) values (''avatars'', $1 || ''/filme.png'')', 'ERR %row-level%');
  perform pg_temp.t('nao lista fotos alheias', 2, 'select count(*) from storage.objects', '0');
  -- apagar conta
  perform pg_temp.t('com foto, pede para apagar a foto antes', 1, 'select public.delete_my_account()', 'ERR DELETE_AVATAR_FIRST');
  perform pg_temp.t('apaga a conta', 3, 'select public.delete_my_account()::text', 'null');
  insert into rep (ok, line) select count(*) = 0, 'apagar a conta leva tudo junto' from (select id from auth.users union all select id from public.profiles union all select owner from public.sessions union all select user_id from public.presence union all select requester from public.friendships union all select addressee from public.friendships) x where id::text = '00000000-0000-4000-8000-000000000003';
end $$;

do $$ declare n int; f int; l text;
begin
  select count(*), count(*) filter (where not ok), coalesce(string_agg(case when not ok then ' | FALHOU ' || line end, ''), '') into n, f, l from rep;
  raise exception 'RELATORIO: % ok, % falha(s)%', n - f, f, l;
end $$;
rollback;
