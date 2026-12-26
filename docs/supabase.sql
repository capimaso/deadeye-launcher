-- DeadEye Launcher — esquema inicial do Supabase (rascunho para revisar antes de rodar)
-- Rodar no SQL Editor do projeto. Login por e-mail e senha (Supabase Auth); apelido unico no perfil.

create extension if not exists citext;

-- ---------------------------------------------------------------- perfis
create table public.profiles (
  id          uuid primary key references auth.users(id) on delete cascade,
  nickname    citext not null unique check (char_length(nickname) between 3 and 20 and nickname ~ '^[A-Za-z0-9_]+$'),
  avatar_path text,                                -- caminho no bucket "avatars" (ex.: <id>/foto.png)
  created_at  timestamptz not null default now()
);
alter table public.profiles enable row level security;
create policy "perfis visiveis para quem esta logado" on public.profiles for select to authenticated using (true);
create policy "cria o proprio perfil" on public.profiles for insert to authenticated with check (id = auth.uid());
create policy "edita o proprio perfil" on public.profiles for update to authenticated using (id = auth.uid()) with check (id = auth.uid());

-- ---------------------------------------------------------------- amizades
create table public.friendships (
  requester  uuid not null references public.profiles(id) on delete cascade,
  addressee  uuid not null references public.profiles(id) on delete cascade,
  status     text not null default 'pending' check (status in ('pending', 'accepted')),
  created_at timestamptz not null default now(),
  primary key (requester, addressee),
  check (requester <> addressee)
);
-- um pedido so por par, nos dois sentidos
create unique index friendships_par on public.friendships (least(requester, addressee), greatest(requester, addressee));
alter table public.friendships enable row level security;
create policy "ve as proprias amizades" on public.friendships for select to authenticated using (auth.uid() in (requester, addressee));
create policy "pede amizade" on public.friendships for insert to authenticated with check (requester = auth.uid() and status = 'pending');
create policy "aceita pedido recebido" on public.friendships for update to authenticated using (addressee = auth.uid()) with check (addressee = auth.uid() and status = 'accepted');
create policy "desfaz amizade" on public.friendships for delete to authenticated using (auth.uid() in (requester, addressee));

create or replace function public.are_friends(a uuid, b uuid) returns boolean
language sql stable security definer set search_path = public as $$
  select exists (select 1 from friendships where status = 'accepted'
                 and ((requester = a and addressee = b) or (requester = b and addressee = a)));
$$;

-- ---------------------------------------------------------------- sessoes privadas
create table public.sessions (
  id         uuid primary key default gen_random_uuid(),
  owner      uuid not null references public.profiles(id) on delete cascade,
  code       text not null check (code ~ '^[a-z0-9]{4,32}$'),   -- vai no startup.meta; trocar o codigo = expulsar
  created_at timestamptz not null default now(),
  ended_at   timestamptz
);
create unique index sessions_uma_aberta_por_dono on public.sessions (owner) where ended_at is null;

create table public.session_members (
  session_id uuid not null references public.sessions(id) on delete cascade,
  user_id    uuid not null references public.profiles(id) on delete cascade,
  joined_at  timestamptz not null default now(),
  primary key (session_id, user_id)
);

create table public.invites (
  id         uuid primary key default gen_random_uuid(),
  session_id uuid not null references public.sessions(id) on delete cascade,
  from_user  uuid not null references public.profiles(id) on delete cascade,
  to_user    uuid not null references public.profiles(id) on delete cascade,
  status     text not null default 'pending' check (status in ('pending', 'accepted', 'declined')),
  created_at timestamptz not null default now(),
  unique (session_id, to_user)
);

create or replace function public.is_member(s uuid, u uuid) returns boolean
language sql stable security definer set search_path = public as $$
  select exists (select 1 from session_members where session_id = s and user_id = u)
      or exists (select 1 from sessions where id = s and owner = u);
$$;

alter table public.sessions enable row level security;
create policy "dono e membros veem a sessao (e o codigo)" on public.sessions for select to authenticated
  using (owner = auth.uid() or public.is_member(id, auth.uid())
         or exists (select 1 from invites i where i.session_id = id and i.to_user = auth.uid() and i.status = 'pending'));
create policy "cria a propria sessao" on public.sessions for insert to authenticated with check (owner = auth.uid());
create policy "dono troca o codigo ou encerra" on public.sessions for update to authenticated using (owner = auth.uid()) with check (owner = auth.uid());

alter table public.invites enable row level security;
create policy "ve convites enviados e recebidos" on public.invites for select to authenticated using (auth.uid() in (from_user, to_user));
create policy "dono convida amigo" on public.invites for insert to authenticated
  with check (from_user = auth.uid() and public.are_friends(from_user, to_user)
              and exists (select 1 from sessions s where s.id = session_id and s.owner = auth.uid() and s.ended_at is null));
create policy "convidado responde" on public.invites for update to authenticated using (to_user = auth.uid()) with check (to_user = auth.uid());

alter table public.session_members enable row level security;
create policy "membros se veem" on public.session_members for select to authenticated using (public.is_member(session_id, auth.uid()));
create policy "entra com convite aceito" on public.session_members for insert to authenticated
  with check (user_id = auth.uid() and exists (select 1 from invites i where i.session_id = session_members.session_id
              and i.to_user = auth.uid() and i.status = 'accepted'));
create policy "sai ou e expulso pelo dono" on public.session_members for delete to authenticated
  using (user_id = auth.uid() or exists (select 1 from sessions s where s.id = session_id and s.owner = auth.uid()));

-- ---------------------------------------------------------------- presenca (bolinha online e status)
create table public.presence (
  user_id    uuid primary key references public.profiles(id) on delete cascade,
  in_game    boolean not null default false,     -- RDR2.exe aberto
  has_mods   boolean not null default false,     -- carregador/.asi na pasta do jogo
  mode       text not null default 'menu' check (mode in ('menu', 'historia_mods', 'online_provavel', 'jogando')),
  session_id uuid references public.sessions(id) on delete set null,   -- null = sessao publica
  updated_at timestamptz not null default now()   -- "online" = atualizado nos ultimos ~90 s
);
alter table public.presence enable row level security;
create policy "amigos veem a presenca" on public.presence for select to authenticated using (user_id = auth.uid() or public.are_friends(user_id, auth.uid()));
create policy "atualiza a propria presenca" on public.presence for insert to authenticated with check (user_id = auth.uid());
create policy "atualiza a propria presenca 2" on public.presence for update to authenticated using (user_id = auth.uid()) with check (user_id = auth.uid());

-- avisos em tempo real para o app
alter publication supabase_realtime add table public.invites, public.session_members, public.sessions, public.presence, public.friendships;

-- ---------------------------------------------------------------- fotos de perfil
insert into storage.buckets (id, name, public, file_size_limit, allowed_mime_types)
values ('avatars', 'avatars', true, 524288, array['image/png', 'image/jpeg'])
on conflict (id) do nothing;
create policy "cada um envia a propria foto" on storage.objects for insert to authenticated
  with check (bucket_id = 'avatars' and (storage.foldername(name))[1] = auth.uid()::text);
create policy "cada um troca a propria foto" on storage.objects for update to authenticated
  using (bucket_id = 'avatars' and (storage.foldername(name))[1] = auth.uid()::text);
create policy "cada um apaga a propria foto" on storage.objects for delete to authenticated
  using (bucket_id = 'avatars' and (storage.foldername(name))[1] = auth.uid()::text);

-- ---------------------------------------------------------------- apagar a conta (botao no app)
create or replace function public.delete_my_account() returns void
language plpgsql security definer set search_path = public as $$
begin
  delete from storage.objects where bucket_id = 'avatars' and (storage.foldername(name))[1] = auth.uid()::text;
  delete from auth.users where id = auth.uid();   -- perfis, amizades, sessoes, convites e presenca saem em cascata
end;
$$;
revoke all on function public.delete_my_account() from public, anon;
grant execute on function public.delete_my_account() to authenticated;
