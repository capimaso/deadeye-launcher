-- Mudanca no banco que ja existe: busca de pessoas pelo comeco do apelido, e codigo novo sempre que alguem sai da sessao.
-- Aplicada no projeto em 26/12/2026. Rodar uma vez no SQL Editor (um banco novo ja recebe isto pelo docs/supabase.sql). Depois, rodar tests/supabase_test.sql.
begin;

-- ================================================================ busca de pessoas
create index profiles_nickname_prefix on public.profiles (lower(nickname) text_pattern_ops);   -- para o "comeca com"
create table private.search_usage (                    -- freio contra quem quiser copiar a lista de apelidos
  user_id uuid primary key references public.profiles(id) on delete cascade,
  since   timestamptz not null default now(),
  n       int not null default 1
);
alter table private.search_usage enable row level security;   -- sem politica: so a funcao de busca mexe aqui
revoke all on private.search_usage from public, anon, authenticated;

-- pessoas cujo apelido comeca com o texto: minimo de 3 letras, no maximo 10 respostas e 30 buscas por minuto.
-- Mostra so apelido, foto e a relacao com quem procura (none, sent, received, friend).
create function private.search_people(prefix text) returns table (user_id uuid, nickname text, avatar_path text, relation text)
language plpgsql security definer set search_path = '' as $$
declare me uuid := auth.uid(); q text := lower(trim(prefix)); used int;
begin
  if not exists (select 1 from public.profiles p where p.id = me) then raise exception 'NO_PROFILE'; end if;
  if q is null or q !~ '^[a-z0-9_]{3,20}$' then return; end if;
  insert into private.search_usage as u (user_id) values (me)
    on conflict on constraint search_usage_pkey do update set
      n = case when u.since < now() - interval '1 minute' then 1 else u.n + 1 end,
      since = case when u.since < now() - interval '1 minute' then now() else u.since end
    returning u.n into used;
  if used > 30 then raise exception 'TOO_MANY_SEARCHES'; end if;
  return query
    select p.id, p.nickname, p.avatar_path,
           case when f.status is null then 'none' when f.status = 'accepted' then 'friend' when f.requester = me then 'sent' else 'received' end
    from public.profiles p
    left join public.friendships f on (f.requester = me and f.addressee = p.id) or (f.requester = p.id and f.addressee = me)
    where lower(p.nickname) like replace(q, '_', '\_') || '%' and p.id <> me   -- "_" e uma letra do apelido, nao um curinga
    order by lower(p.nickname) limit 10;
end;
$$;
create function public.search_people(prefix text) returns table (user_id uuid, nickname text, avatar_path text, relation text)
language sql security invoker set search_path = '' as $$ select * from private.search_people(prefix); $$;
revoke all on function private.search_people(text), public.search_people(text) from public, anon, authenticated;
grant execute on function private.search_people(text), public.search_people(text) to authenticated;

-- ================================================================ saiu da sessao, o codigo muda
-- Vale para quem sai sozinho, abre a propria sessao, vai para a de outro, desfaz a amizade ou apaga a conta: o codigo que ele conhecia deixa de valer.
create function private.member_left() returns trigger
language plpgsql security definer set search_path = '' as $$
begin
  if tg_op = 'UPDATE' and new.session_id = old.session_id then return null; end if;
  update public.sessions set code = replace(gen_random_uuid()::text, '-', '') where id = old.session_id;
  return null;
end;
$$;
revoke all on function private.member_left() from public, anon, authenticated;
create trigger session_members_left after delete or update of session_id on public.session_members for each row execute function private.member_left();

-- a troca do codigo agora e do gatilho de cima
create or replace function private.unfriend() returns trigger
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

commit;
