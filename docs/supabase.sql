-- DeadEye Launcher: banco do Supabase (contas, amigos, sessoes privadas, presenca).
-- Rodar inteiro no SQL Editor, uma vez. Testes: tests/supabase_test.sql (desfaz tudo no fim).
--
-- Regras de seguranca:
--   * a chave publica vai dentro do exe: quem protege os dados sao as politicas (RLS) e as permissoes por coluna daqui;
--   * visitante sem login (anon) nao acessa nada;
--   * mudancas com mais de um passo (aceitar convite, expulsar) so por funcao, nunca direto na tabela;
--   * as funcoes com poder de dono ficam no schema "private", que a API nao expoe; as de "public" so as chamam.
-- Os erros das funcoes sao codigos (NICK_NOT_FOUND...), que o app traduz.
-- Sem tempo real de proposito: o aviso de linha apagada ignora o RLS e mostraria quem e amigo de quem. O app consulta de tempos em tempos.

begin;

create schema if not exists private;
revoke all on schema private from public, anon;
grant usage on schema private to authenticated;

-- ================================================================ tabelas
create table public.profiles (
  id          uuid primary key default auth.uid() references auth.users(id) on delete cascade,
  nickname    text not null check (nickname ~ '^[A-Za-z0-9_]{3,20}$'),
  avatar_path text check (avatar_path in (id::text || '/avatar.png', id::text || '/avatar.jpg')),   -- bucket "avatars"
  created_at  timestamptz not null default now()
);
create unique index profiles_nickname on public.profiles (lower(nickname));   -- "Arthur" e "arthur" sao o mesmo apelido
create index profiles_nickname_prefix on public.profiles (lower(nickname) text_pattern_ops);   -- para o "comeca com"

create table public.friendships (
  requester  uuid not null references public.profiles(id) on delete cascade,
  addressee  uuid not null references public.profiles(id) on delete cascade,
  status     text not null default 'pending' check (status in ('pending', 'accepted')),
  created_at timestamptz not null default now(),
  primary key (requester, addressee),
  check (requester <> addressee)
);
create unique index friendships_pair on public.friendships (least(requester, addressee), greatest(requester, addressee));
create index friendships_addressee on public.friendships (addressee);

create table public.sessions (                         -- uma por dono; encerrar = apagar a linha
  id         uuid primary key default gen_random_uuid(),
  owner      uuid not null unique default auth.uid() references public.profiles(id) on delete cascade,
  code       text not null check (code ~ '^[a-z0-9]{4,32}$'),   -- vai no startup.meta
  created_at timestamptz not null default now()
);

create table public.session_members (                  -- uma sessao por pessoa; o dono nao entra aqui
  user_id    uuid primary key references public.profiles(id) on delete cascade,
  session_id uuid not null references public.sessions(id) on delete cascade,
  joined_at  timestamptz not null default now()
);
create index session_members_session on public.session_members (session_id);

create table public.invites (
  id         uuid primary key default gen_random_uuid(),
  session_id uuid not null references public.sessions(id) on delete cascade,
  from_user  uuid not null default auth.uid() references public.profiles(id) on delete cascade,
  to_user    uuid not null references public.profiles(id) on delete cascade,
  status     text not null default 'pending' check (status in ('pending', 'declined')),   -- aceito = vira membro e o convite some
  created_at timestamptz not null default now(),
  unique (session_id, to_user)
);
create index invites_to_user on public.invites (to_user);
create index invites_from_user on public.invites (from_user);

create table public.presence (
  user_id    uuid primary key references public.profiles(id) on delete cascade,
  mode       text not null default 'app' check (mode in ('app', 'jogando', 'historia', 'online')),
  in_private boolean not null default false,           -- esta com sessao privada (o codigo nunca aparece aqui)
  updated_at timestamptz not null default now()        -- hora do servidor
);

-- ================================================================ funcoes de apoio das politicas
create function private.are_friends(a uuid, b uuid) returns boolean
language sql stable security definer set search_path = '' as $$
  select exists (select 1 from public.friendships f where f.status = 'accepted'
                 and ((f.requester = a and f.addressee = b) or (f.requester = b and f.addressee = a)));
$$;
create function private.in_session(s uuid, u uuid) returns boolean
language sql stable security definer set search_path = '' as $$
  select exists (select 1 from public.sessions x where x.id = s and x.owner = u)
      or exists (select 1 from public.session_members m where m.session_id = s and m.user_id = u);
$$;
create function private.can_see_profile(p uuid, u uuid) returns boolean   -- eu, amigos, pedidos e convites em aberto, mesma sessao
language sql stable security definer set search_path = '' as $$
  select p = u
      or exists (select 1 from public.friendships f where (f.requester = p and f.addressee = u) or (f.requester = u and f.addressee = p))
      or exists (select 1 from public.invites i where (i.from_user = p and i.to_user = u) or (i.from_user = u and i.to_user = p))
      or exists (select 1 from (select s.id from public.sessions s where s.owner = u
                                union all select m.session_id from public.session_members m where m.user_id = u) mine
                 where private.in_session(mine.id, p));
$$;

-- ================================================================ acoes
-- Freio da busca: um contador por perfil, guardado numa sequencia porque sequencia nao volta atras quando o pedido termina em erro.
-- O valor e "segundo em que a contagem comecou" x 1000000 + buscas feitas desde entao.
create function private.search_counter() returns trigger
language plpgsql security definer set search_path = '' as $$
begin
  if tg_op = 'DELETE' then execute format('drop sequence if exists private.%I', 'busca_' || replace(old.id::text, '-', '')); return null; end if;
  execute format('create sequence private.%I', 'busca_' || replace(new.id::text, '-', ''));
  execute format('revoke all on sequence private.%I from public, anon, authenticated', 'busca_' || replace(new.id::text, '-', ''));
  return null;
end;
$$;
create trigger profiles_search_counter after insert or delete on public.profiles for each row execute function private.search_counter();

-- pessoas cujo apelido comeca com o texto: minimo de 3 letras, no maximo 10 respostas e 30 buscas por minuto.
-- Mostra so apelido, foto e a relacao com quem procura (none, sent, received, friend).
-- Devolve a lista num JSON so, de proposito: numa tabela, a API deixa converter uma coluna e o apelido volta no texto do erro.
create function private.search_people(prefix text) returns json
language plpgsql security definer set search_path = '' as $$
declare me uuid := auth.uid(); q text := lower(trim(prefix)); seq text; v bigint; s bigint := extract(epoch from now())::bigint; r json;
begin
  if not exists (select 1 from public.profiles p where p.id = me) then raise exception 'NO_PROFILE'; end if;
  if q is null or q !~ '^[a-z0-9_]{3,20}$' then return '[]'; end if;
  perform pg_advisory_xact_lock(hashtextextended('busca ' || me, 0));   -- buscas ao mesmo tempo contam uma por uma
  seq := 'private.busca_' || replace(me::text, '-', ''); v := nextval(seq::regclass);
  if v / 1000000 <= s - 60 then v := setval(seq::regclass, s * 1000000 + 1); end if;
  if v % 1000000 > 30 then raise exception 'TOO_MANY_SEARCHES'; end if;
  select coalesce(json_agg(x), '[]') into r from (
    select p.id as user_id, p.nickname, p.avatar_path,
           case when f.status is null then 'none' when f.status = 'accepted' then 'friend' when f.requester = me then 'sent' else 'received' end as relation
    from public.profiles p
    left join public.friendships f on (f.requester = me and f.addressee = p.id) or (f.requester = p.id and f.addressee = me)
    where lower(p.nickname) like replace(q, '_', '\_') || '%' and p.id <> me   -- "_" e uma letra do apelido, nao um curinga
    order by lower(p.nickname) limit 10) x;
  return r;
end;
$$;

-- pede amizade pelo apelido exato. Se a pessoa ja tinha pedido, aceita.
create function private.request_friend(nick text) returns text
language plpgsql security definer set search_path = '' as $$
declare me uuid := auth.uid(); other uuid; st text;
begin
  if not exists (select 1 from public.profiles where id = me) then raise exception 'NO_PROFILE'; end if;
  select id into other from public.profiles where lower(nickname) = lower(trim(nick));
  if other is null then raise exception 'NICK_NOT_FOUND'; end if;
  if other = me then raise exception 'SELF'; end if;
  update public.friendships set status = 'accepted' where requester = other and addressee = me and status = 'pending';
  if found then return 'accepted'; end if;
  select status into st from public.friendships where (requester = me and addressee = other) or (requester = other and addressee = me);
  if st is not null then return st; end if;
  if (select count(*) from public.friendships where requester = me and status = 'pending') >= 50 then raise exception 'TOO_MANY_REQUESTS'; end if;
  insert into public.friendships (requester, addressee) values (me, other) on conflict do nothing;
  return 'pending';
end;
$$;

-- aceita ou recusa um convite; aceitar entra na sessao e devolve o codigo
create function private.answer_invite(invite uuid, accept boolean) returns text
language plpgsql security definer set search_path = '' as $$
declare me uuid := auth.uid(); s uuid; c text; boss uuid;
begin
  select session_id into s from public.invites where id = invite and to_user = me and status = 'pending' for update;
  if s is null then raise exception 'INVITE_NOT_FOUND'; end if;
  if not accept then update public.invites set status = 'declined' where id = invite; return null; end if;
  if exists (select 1 from public.sessions where owner = me) then raise exception 'END_YOUR_SESSION_FIRST'; end if;
  select code, owner into c, boss from public.sessions where id = s for update;   -- espera uma troca de codigo em andamento
  if c is null or not private.are_friends(boss, me) then raise exception 'INVITE_NOT_FOUND'; end if;   -- encerrada, ou a amizade acabou
  delete from public.invites where id = invite;
  insert into public.session_members (user_id, session_id) values (me, s)
    on conflict (user_id) do update set session_id = excluded.session_id, joined_at = now();
  return c;
end;
$$;

-- expulsa e troca o codigo na mesma operacao: quem saiu nao ve o codigo novo
create function private.kick_member(member uuid, new_code text) returns void
language plpgsql security definer set search_path = '' as $$
declare me uuid := auth.uid(); s uuid; c text;
begin
  select id, code into s, c from public.sessions where owner = me for update;
  if s is null then raise exception 'NO_SESSION'; end if;
  if new_code is null or new_code = c then raise exception 'SAME_CODE'; end if;
  delete from public.session_members where session_id = s and user_id = member;
  if not found then raise exception 'NOT_A_MEMBER'; end if;
  update public.sessions set code = new_code where id = s;
end;
$$;

-- "estou aqui": o app chama a cada 60 s
create function private.heartbeat(new_mode text, is_private boolean) returns void
language sql security definer set search_path = '' as $$
  insert into public.presence (user_id, mode, in_private) values (auth.uid(), new_mode, is_private)
  on conflict (user_id) do update set mode = excluded.mode, in_private = excluded.in_private, updated_at = now();
$$;

-- apaga a conta; o resto sai em cascata. A foto o app apaga antes, pela API de arquivos (o banco nao deixa apagar arquivo direto)
create function private.delete_my_account() returns void
language plpgsql security definer set search_path = '' as $$
declare me uuid := auth.uid();
begin
  if me is null then raise exception 'NOT_LOGGED_IN'; end if;
  if exists (select 1 from storage.objects where bucket_id = 'avatars' and name like me::text || '/%') then raise exception 'DELETE_AVATAR_FIRST'; end if;
  delete from auth.users where id = me;
end;
$$;

-- quem abre a propria sessao sai da sessao em que estava
create function private.leave_on_create() returns trigger
language plpgsql security definer set search_path = '' as $$
begin delete from public.session_members where user_id = new.owner; return new; end;
$$;
create trigger sessions_leave_other before insert on public.sessions for each row execute function private.leave_on_create();

-- Vale para quem sai sozinho, abre a propria sessao, vai para a de outro, desfaz a amizade ou apaga a conta: o codigo que ele conhecia deixa de valer.
create function private.member_left() returns trigger
language plpgsql security definer set search_path = '' as $$
begin
  if tg_op = 'UPDATE' and new.session_id = old.session_id then return null; end if;
  update public.sessions set code = replace(gen_random_uuid()::text, '-', '') where id = old.session_id;
  return null;
end;
$$;
create trigger session_members_left after delete or update of session_id on public.session_members for each row execute function private.member_left();

-- o que a API expoe
create function public.search_people(prefix text) returns json language sql security invoker set search_path = '' as $$ select private.search_people(prefix); $$;
create function public.request_friend(nick text) returns text language sql security invoker set search_path = '' as $$ select private.request_friend(nick); $$;
create function public.answer_invite(invite uuid, accept boolean) returns text language sql security invoker set search_path = '' as $$ select private.answer_invite(invite, accept); $$;
create function public.kick_member(member uuid, new_code text) returns void language sql security invoker set search_path = '' as $$ select private.kick_member(member, new_code); $$;
create function public.heartbeat(new_mode text, is_private boolean) returns void language sql security invoker set search_path = '' as $$ select private.heartbeat(new_mode, is_private); $$;
create function public.delete_my_account() returns void language sql security invoker set search_path = '' as $$ select private.delete_my_account(); $$;
-- amigos e pedidos com o estado de cada um. "online" pelo relogio do servidor: sinal nos ultimos 150 s
create function public.my_friends() returns table (user_id uuid, nickname text, avatar_path text, status text, incoming boolean, online boolean, mode text, in_private boolean)
language sql stable security invoker set search_path = '' as $$
  select p.id, p.nickname, p.avatar_path, f.status, f.addressee = auth.uid(), o.on_now,
         case when o.on_now then r.mode end, o.on_now and r.in_private
  from public.friendships f
  join public.profiles p on p.id = case when f.requester = auth.uid() then f.addressee else f.requester end
  left join public.presence r on r.user_id = p.id
  cross join lateral (select coalesce(r.updated_at > now() - interval '150 seconds', false) as on_now) o
  order by p.nickname;
$$;

-- ================================================================ permissoes (o que nao esta aqui e negado)
revoke all on public.profiles, public.friendships, public.sessions, public.session_members, public.invites, public.presence from public, anon, authenticated;
grant select on public.profiles, public.friendships, public.sessions, public.session_members, public.invites, public.presence to authenticated;
grant insert (nickname, avatar_path), update (nickname, avatar_path) on public.profiles to authenticated;
grant update (status), delete on public.friendships to authenticated;
grant insert (code), update (code), delete on public.sessions to authenticated;
grant delete on public.session_members to authenticated;
grant insert (session_id, to_user), delete on public.invites to authenticated;

-- acabou a amizade: os convites entre os dois somem e quem estava na sessao do outro sai (e o codigo muda, pelo gatilho session_members_left)
create function private.unfriend() returns trigger
language plpgsql security definer set search_path = '' as $$
declare a uuid := old.requester; b uuid := old.addressee;
begin
  perform 1 from public.sessions where owner in (a, b) order by id for update;   -- espera um convite que esteja sendo aceito agora
  delete from public.invites where (from_user = a and to_user = b) or (from_user = b and to_user = a);
  delete from public.session_members m using public.sessions s
    where m.session_id = s.id and ((s.owner = a and m.user_id = b) or (s.owner = b and m.user_id = a));
  return null;
end;
$$;
create trigger friendships_unfriend after delete on public.friendships for each row execute function private.unfriend();

revoke all on all functions in schema private from public, anon, authenticated;
grant execute on all functions in schema private to authenticated;
revoke all on function private.search_counter() from authenticated;   -- so o gatilho usa
revoke all on function public.search_people(text), public.request_friend(text), public.answer_invite(uuid, boolean), public.kick_member(uuid, text), public.heartbeat(text, boolean), public.delete_my_account(), public.my_friends() from public, anon;
grant execute on function public.search_people(text), public.request_friend(text), public.answer_invite(uuid, boolean), public.kick_member(uuid, text), public.heartbeat(text, boolean), public.delete_my_account(), public.my_friends() to authenticated;

-- ================================================================ politicas (RLS)
alter table public.profiles enable row level security;
alter table public.friendships enable row level security;
alter table public.sessions enable row level security;
alter table public.session_members enable row level security;
alter table public.invites enable row level security;
alter table public.presence enable row level security;

create policy "ve o proprio perfil e os de quem conhece" on public.profiles for select to authenticated using (id = (select auth.uid()) or private.can_see_profile(id, (select auth.uid())));
create policy "cria o proprio perfil" on public.profiles for insert to authenticated with check (id = (select auth.uid()));
create policy "edita o proprio perfil" on public.profiles for update to authenticated using (id = (select auth.uid())) with check (id = (select auth.uid()));

create policy "ve as proprias amizades" on public.friendships for select to authenticated using ((select auth.uid()) in (requester, addressee));
create policy "aceita pedido recebido" on public.friendships for update to authenticated using (addressee = (select auth.uid())) with check (addressee = (select auth.uid()) and status = 'accepted');
create policy "recusa ou desfaz" on public.friendships for delete to authenticated using ((select auth.uid()) in (requester, addressee));

create policy "dono e membros veem o codigo" on public.sessions for select to authenticated using (owner = (select auth.uid()) or private.in_session(id, (select auth.uid())));
create policy "cria a propria sessao" on public.sessions for insert to authenticated with check (owner = (select auth.uid()));
create policy "dono troca o codigo" on public.sessions for update to authenticated using (owner = (select auth.uid())) with check (owner = (select auth.uid()));
create policy "dono encerra" on public.sessions for delete to authenticated using (owner = (select auth.uid()));

create policy "quem esta na sessao se ve" on public.session_members for select to authenticated using (private.in_session(session_id, (select auth.uid())));
create policy "sai da sessao" on public.session_members for delete to authenticated using (user_id = (select auth.uid()));   -- expulsar: kick_member

create policy "ve convites enviados e recebidos" on public.invites for select to authenticated using ((select auth.uid()) in (from_user, to_user));
create policy "dono convida amigo" on public.invites for insert to authenticated with check (
  from_user = (select auth.uid()) and private.are_friends(from_user, to_user) and not private.in_session(session_id, to_user)
  and exists (select 1 from public.sessions s where s.id = invites.session_id and s.owner = (select auth.uid())));
create policy "dono cancela o convite" on public.invites for delete to authenticated using (from_user = (select auth.uid()));

create policy "amigos veem a presenca" on public.presence for select to authenticated using (user_id = (select auth.uid()) or private.are_friends(user_id, (select auth.uid())));

-- ================================================================ fotos de perfil
-- bucket publico: quem tem o link ve a foto. Cada conta so grava <id>/avatar.png ou .jpg, ate 512 KB.
insert into storage.buckets (id, name, public, file_size_limit, allowed_mime_types)
values ('avatars', 'avatars', true, 524288, array['image/png', 'image/jpeg']) on conflict (id) do nothing;
create policy "avatar: ve o proprio arquivo" on storage.objects for select to authenticated using (bucket_id = 'avatars' and name in ((select auth.uid())::text || '/avatar.png', (select auth.uid())::text || '/avatar.jpg'));
create policy "avatar: envia" on storage.objects for insert to authenticated with check (bucket_id = 'avatars' and name in ((select auth.uid())::text || '/avatar.png', (select auth.uid())::text || '/avatar.jpg'));
create policy "avatar: troca" on storage.objects for update to authenticated using (bucket_id = 'avatars' and name in ((select auth.uid())::text || '/avatar.png', (select auth.uid())::text || '/avatar.jpg'))
  with check (bucket_id = 'avatars' and name in ((select auth.uid())::text || '/avatar.png', (select auth.uid())::text || '/avatar.jpg'));
create policy "avatar: apaga" on storage.objects for delete to authenticated using (bucket_id = 'avatars' and name in ((select auth.uid())::text || '/avatar.png', (select auth.uid())::text || '/avatar.jpg'));

commit;
