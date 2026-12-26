-- Mudanca no banco que ja existe: desfazer a amizade tira a pessoa da sessao e troca o codigo.
-- Ja aplicada no projeto em 26/12/2026: nao rodar de novo (um banco novo ja recebe isto pelo docs/supabase.sql). Depois, rodar tests/supabase_test.sql.
begin;

-- acabou a amizade: os convites entre os dois somem e quem estava na sessao do outro sai. Se alguem saiu, o codigo muda
-- (o antigo ele ja conhece); o app do dono e dos membros le o novo daqui.
create function private.unfriend() returns trigger
language plpgsql security definer set search_path = '' as $$
declare a uuid := old.requester; b uuid := old.addressee;
begin
  perform 1 from public.sessions where owner in (a, b) order by id for update;   -- espera um convite que esteja sendo aceito agora
  delete from public.invites where (from_user = a and to_user = b) or (from_user = b and to_user = a);
  with gone as (
    delete from public.session_members m using public.sessions s
    where m.session_id = s.id and ((s.owner = a and m.user_id = b) or (s.owner = b and m.user_id = a))
    returning s.id)
  update public.sessions set code = replace(gen_random_uuid()::text, '-', '') where id in (select id from gone);
  return null;
end;
$$;
create trigger friendships_unfriend after delete on public.friendships for each row execute function private.unfriend();
revoke all on function private.unfriend() from public, anon, authenticated;

commit;
