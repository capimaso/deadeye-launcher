-- Mudanca no banco que ja existe: a busca de pessoas conta tambem os pedidos que terminam em erro, e devolve um JSON so.
-- Aplicada no projeto em 26/12/2026. Rodar uma vez no SQL Editor (um banco novo ja recebe isto pelo docs/supabase.sql). Depois, rodar tests/supabase_test.sql.
-- A resposta da API continua igual para os apps ja publicados (uma lista com user_id, nickname, avatar_path e relation).
begin;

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
revoke all on function private.search_counter() from public, anon, authenticated;
do $$ declare p uuid; begin   -- quem ja tem perfil
  for p in select id from public.profiles loop
    execute format('create sequence private.%I', 'busca_' || replace(p::text, '-', ''));
    execute format('revoke all on sequence private.%I from public, anon, authenticated', 'busca_' || replace(p::text, '-', ''));
  end loop;
end $$;

drop function public.search_people(text);
drop function private.search_people(text);
drop table private.search_usage;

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
create function public.search_people(prefix text) returns json language sql security invoker set search_path = '' as $$ select private.search_people(prefix); $$;
revoke all on function private.search_people(text), public.search_people(text) from public, anon, authenticated;
grant execute on function private.search_people(text), public.search_people(text) to authenticated;
notify pgrst, 'reload schema';

commit;
